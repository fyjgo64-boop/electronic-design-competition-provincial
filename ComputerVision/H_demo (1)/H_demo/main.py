"""H 题 MaixCAM2 视觉、无线图传与任务控制端。

硬件接口（3.3 V TTL，115200 8N1）：
    MaixCAM2 A21 / UART4_TX -> STM32 PA10 / USART1_RX
    MaixCAM2 A22 / UART4_RX <- STM32 PA9  / USART1_TX
    MaixCAM2 GND             -- STM32 GND

触屏先选择 1~6 问，再按 RUN；STOP 始终具有最高优先级。
RTSP 默认地址为 rtsp://<MaixCAM2-IP>:8554/live 。
"""

from maix import app, camera, display, err, image, nn, pinmap, sys, time, touchscreen, uart

from ball_position import (
    BallTrackManager,
    SOURCE_CIRCLE,
    SOURCE_FLOW,
    SOURCE_PREDICTED,
    SOURCE_YOLO,
    axis_point,
    clamp,
    position_from_pixel,
    validate_calibration,
)
from hybrid_ball_detector import HybridCvFallback


DEBUG_LOG = False
LOW_LATENCY_MODE = True
USE_RTSP = True
LENS_CORR_ENABLE = False
LENS_CORR_STRENGTH = 0.6

# H题以管道中点 O 为零，左右端分别约为 -12.5 cm 与 +12.5 cm。
# 当前安装的管轴实测约为 y=89；重新固定相机后只需改这两个像素点。
AXIS_START_PIXEL = (2, 89)
AXIS_END_PIXEL = (637, 89)
AXIS_START_CM = -12.5
AXIS_END_CM = 12.5

# 低阈值只用于产生候选；真正是否接受由管轴、尺寸、时序门控决定。
RAW_DETECTION_CONFIDENCE = 0.03
CAMERA_FPS = 60
CAMERA_BUFFER_COUNT = 2
CAMERA_EXPOSURE_CAP_US = 6000
VISION_STATS_INTERVAL_MS = 1000
TARGET_STEP_CM = 0.5
TARGET_MIN_CM = -11.5
TARGET_MAX_CM = 11.5

# 位置数据最多以 20 Hz 发往 STM32，避免文本串口占用主循环。
BALL_TX_INTERVAL_MS = 50
UART_BAUD = 115200
UART_DEVICE = "/dev/ttyS4"

MAIXCAM_MODEL_PATH = "models/yolo26_all_maixcam_yolo26_480_160/yolo26_all.mud"
MAIXCAM2_MODEL_PATH = "models/yolo26_all_maixcam2_yolo26_640_160/yolo26_all.mud"

COLOR_BLACK = image.Color.from_rgb(0, 0, 0)
COLOR_WHITE = image.Color.from_rgb(255, 255, 255)
COLOR_GRAY = image.Color.from_rgb(115, 115, 115)
COLOR_CYAN = image.Color.from_rgb(0, 220, 255)
COLOR_YELLOW = image.Color.from_rgb(255, 220, 0)
COLOR_GREEN = image.Color.from_rgb(30, 220, 90)
COLOR_RED = image.Color.from_rgb(235, 45, 45)
COLOR_BLUE = image.Color.from_rgb(40, 115, 235)


def print_debug(text):
    if DEBUG_LOG:
        print(text)


def model_path_for_device(device_name):
    normalized_name = device_name.strip().lower()
    if normalized_name == "maixcam2":
        return MAIXCAM2_MODEL_PATH
    if normalized_name in ("maixcam", "maixcam-pro", "maixcam_pro"):
        return MAIXCAM_MODEL_PATH
    raise ValueError("unsupported device: {}".format(device_name))


def init_uart4():
    """Map MaixCAM2 A21/A22 to UART4 and return a non-blocking UART."""
    if sys.device_id().strip().lower() != "maixcam2":
        print("UART4 disabled: this task-control build targets MaixCAM2")
        return None
    try:
        err.check_raise(
            pinmap.set_pin_function("A21", "UART4_TX"),
            "failed to map A21 to UART4_TX",
        )
        err.check_raise(
            pinmap.set_pin_function("A22", "UART4_RX"),
            "failed to map A22 to UART4_RX",
        )
        port = uart.UART(UART_DEVICE, UART_BAUD)
        port.write_str("$HELLO,HDEMO,3*\n")
        print("UART4 ready: A21=TX, A22=RX, 115200 8N1")
        return port
    except Exception as exc:
        print("UART4 init failed:", exc)
        return None


def serial_send(port, payload):
    if port is None:
        return False
    try:
        port.write_str(payload)
        return True
    except Exception as exc:
        print("UART4 write failed:", exc)
        return False


def serial_extract_frames(rx_buffer, received):
    """Return (remaining_buffer, complete '$...*' frames)."""
    try:
        chunk = received.decode()
    except Exception:
        chunk = str(received)
    rx_buffer = (rx_buffer + chunk)[-512:]
    frames = []
    while True:
        start = rx_buffer.find("$")
        if start < 0:
            return "", frames
        end = rx_buffer.find("*", start)
        if end < 0:
            return rx_buffer[start:], frames
        frames.append(rx_buffer[start : end + 1])
        rx_buffer = rx_buffer[end + 1 :]


def parse_stm32_state(frame):
    """Parse $STATE,task,state,elapsed_ms,ball_valid,+position* or return None."""
    if not frame.startswith("$STATE,") or not frame.endswith("*"):
        return None
    fields = frame[7:-1].split(",")
    if len(fields) != 5:
        return None
    try:
        return (
            int(fields[0]),
            int(fields[1]),
            int(fields[2]),
            int(fields[3]),
            float(fields[4]),
        )
    except Exception:
        return None


def point_in_rect(x, y, rect):
    rx, ry, rw, rh = rect
    return rx <= x < rx + rw and ry <= y < ry + rh


def draw_calibration_axis(frame, axis_start, axis_end):
    frame.draw_line(
        axis_start[0], axis_start[1], axis_end[0], axis_end[1], COLOR_CYAN, 2
    )
    frame.draw_cross(axis_start[0], axis_start[1], COLOR_CYAN, 7, 2)
    frame.draw_cross(axis_end[0], axis_end[1], COLOR_CYAN, 7, 2)
    zero_ratio = (0.0 - AXIS_START_CM) / (AXIS_END_CM - AXIS_START_CM)
    zero_x, zero_y = axis_point(zero_ratio, axis_start, axis_end)
    frame.draw_cross(int(zero_x), int(zero_y), COLOR_YELLOW, 9, 2)


def build_buttons(screen_width, screen_height):
    """Return six task buttons plus target, arm and stop controls."""
    gap = 5
    task_y = screen_height - 92
    task_h = 40
    task_w = (screen_width - gap * 7) // 6
    tasks = []
    for index in range(6):
        tasks.append((gap + index * (task_w + gap), task_y, task_w, task_h))
    control_y = screen_height - 46
    target_minus_rect = (5, control_y, 92, 40)
    target_plus_rect = (102, control_y, 92, 40)
    arm_rect = (199, control_y, 210, 40)
    stop_rect = (414, control_y, screen_width - 419, 40)
    return tasks, target_minus_rect, target_plus_rect, arm_rect, stop_rect


def button_at(
    x,
    y,
    task_buttons,
    target_minus_rect,
    target_plus_rect,
    arm_rect,
    stop_rect,
):
    for index, rect in enumerate(task_buttons):
        if point_in_rect(x, y, rect):
            return "TASK{}".format(index + 1)
    if point_in_rect(x, y, target_minus_rect):
        return "TARGET_MINUS"
    if point_in_rect(x, y, target_plus_rect):
        return "TARGET_PLUS"
    if point_in_rect(x, y, arm_rect):
        return "ARM"
    if point_in_rect(x, y, stop_rect):
        return "STOP"
    return None


def draw_button(screen, rect, label, fill, selected=False):
    x, y, w, h = rect
    screen.draw_rect(x, y, w, h, fill, -1)
    screen.draw_rect(x, y, w, h, COLOR_WHITE if selected else COLOR_GRAY, 3 if selected else 1)
    size = image.string_size(label, scale=1.1, thickness=2)
    screen.draw_string(
        x + max(2, (w - size.width()) // 2),
        y + max(2, (h - size.height()) // 2),
        label,
        COLOR_WHITE,
        scale=1.1,
        thickness=2,
    )


def draw_screen_ui(
    screen,
    task_buttons,
    target_minus_rect,
    target_plus_rect,
    arm_rect,
    stop_rect,
    selected_task,
    armed,
    target_cm,
    uart_link,
    ball_valid,
    position_cm,
    ball_source,
    ball_score,
    fps,
    stm32_state,
    stm32_elapsed_ms,
):
    width = screen.width()
    height = screen.height()
    screen.draw_rect(0, 0, width, 73, COLOR_BLACK, -1)
    screen.draw_rect(0, height - 98, width, 98, COLOR_BLACK, -1)

    screen.draw_string(8, 6, "H DEMO / RTSP :8554/live", COLOR_WHITE, scale=1.15, thickness=2)
    state_names = (
        "READY", "ARMED", "RUN", "DONE", "STOP",
        "V-ERR", "M-ERR", "T-ERR", "L-ERR",
    )
    if 0 <= stm32_state < len(state_names):
        state_text = "{} Q{} {:05.2f}s".format(
            state_names[stm32_state], selected_task, stm32_elapsed_ms / 1000.0
        )
        state_color = COLOR_RED if stm32_state >= 5 else (
            COLOR_GREEN if stm32_state in (2, 3) else COLOR_YELLOW
        )
    else:
        state_color = COLOR_GREEN if armed else COLOR_YELLOW
        state_text = (
            "ARMED Q{} T{:+.1f}".format(selected_task, target_cm)
            if armed
            else "READY Q{} T{:+.1f}".format(selected_task, target_cm)
        )
    screen.draw_string(8, 38, state_text, state_color, scale=1.05, thickness=2)
    serial_text = "UART LINK" if uart_link else "UART WAIT"
    screen.draw_string(
        int(width * 0.36),
        38,
        serial_text,
        COLOR_GREEN if uart_link else COLOR_YELLOW,
        scale=1.0,
    )
    ball_text = (
        "{} {:+.2f} {:.2f}".format(ball_source, position_cm, ball_score)
        if ball_valid
        else "BALL LOST"
    )
    screen.draw_string(
        int(width * 0.63),
        38,
        ball_text,
        COLOR_GREEN if ball_valid else COLOR_RED,
        scale=0.90,
    )
    screen.draw_string(width - 82, 8, "{}FPS".format(fps), COLOR_GREEN, scale=1.0)

    for index, rect in enumerate(task_buttons):
        task = index + 1
        draw_button(screen, rect, str(task), COLOR_BLUE, selected=(task == selected_task))
    draw_button(screen, target_minus_rect, "T-", COLOR_BLUE, selected=False)
    draw_button(screen, target_plus_rect, "T+", COLOR_BLUE, selected=False)
    draw_button(screen, arm_rect, "ARM / PE4 START", COLOR_GREEN, selected=armed)
    draw_button(screen, stop_rect, "STOP", COLOR_RED, selected=False)


def main():
    detector = nn.YOLO26(
        model=model_path_for_device(sys.device_name()),
        dual_buff=not LOW_LATENCY_MODE,
    )
    axis_start = AXIS_START_PIXEL
    axis_end = AXIS_END_PIXEL
    validate_calibration(
        axis_start,
        axis_end,
        AXIS_START_CM,
        AXIS_END_CM,
        detector.input_width(),
        detector.input_height(),
    )

    cam = camera.Camera(
        detector.input_width(),
        detector.input_height(),
        detector.input_format(),
        fps=CAMERA_FPS,
        buff_num=CAMERA_BUFFER_COUNT,
    )
    cam.skip_frames(30)
    automatic_exposure_us = cam.exposure()
    if automatic_exposure_us > CAMERA_EXPOSURE_CAP_US:
        cam.exposure(CAMERA_EXPOSURE_CAP_US)
    print(
        "CAMERA READY: fps={} exposure={}us (auto was {}us) gain={}".format(
            CAMERA_FPS,
            cam.exposure(),
            automatic_exposure_us,
            cam.gain(),
        )
    )
    disp = display.Display()
    touch = touchscreen.TouchScreen()
    serial_port = init_uart4()
    tracker = BallTrackManager(
        axis_start,
        axis_end,
        detector.input_width(),
        detector.input_height(),
    )
    cv_fallback = HybridCvFallback(
        detector.input_width(),
        detector.input_height(),
        axis_start,
        axis_end,
    )

    rtsp_server = None
    stream_cam = None
    if USE_RTSP:
        from maix import rtsp

        # 独立的 16:9 NV21 硬件通道用于无线图传，检测通道仍保持 640x160。
        stream_cam = cam.add_channel(640, 360, image.Format.FMT_YVU420SP)
        rtsp_server = rtsp.Rtsp()
        rtsp_server.bind_camera(stream_cam)
        rtsp_server.start()
        print("RTSP READY:", rtsp_server.get_url())

    (
        task_buttons,
        target_minus_rect,
        target_plus_rect,
        arm_rect,
        stop_rect,
    ) = build_buttons(disp.width(), disp.height())
    selected_task = 1
    armed = False
    target_cm = 0.0
    touch_was_pressed = False
    pressed_control = None
    last_ms = time.ticks_ms()
    last_ball_tx_ms = 0
    ball_valid = False
    position_cm = 0.0
    ball_source = "LOST"
    ball_score = 0.0
    uart_link = False
    serial_rx_buffer = ""
    stm32_state = -1
    stm32_elapsed_ms = 0
    last_stats_ms = 0
    measured_count = 0
    fallback_count = 0
    lost_count = 0

    try:
        while not app.need_exit():
            now_ms = time.ticks_ms()
            loop_ms = max(1, now_ms - last_ms)
            last_ms = now_ms

            if serial_port is not None:
                try:
                    received = serial_port.read()
                    if received:
                        uart_link = True
                        serial_rx_buffer, serial_frames = serial_extract_frames(
                            serial_rx_buffer, received
                        )
                        for serial_frame in serial_frames:
                            parsed_state = parse_stm32_state(serial_frame)
                            if parsed_state is not None:
                                state_task, stm32_state, stm32_elapsed_ms, _valid, _pos = parsed_state
                                selected_task = state_task
                                armed = stm32_state == 1
                            print("UART4 RX:", serial_frame)
                except Exception as exc:
                    print("UART4 read failed:", exc)

            frame = cam.read()
            if LENS_CORR_ENABLE:
                frame = frame.lens_corr(strength=LENS_CORR_STRENGTH)

            objs = detector.detect(
                frame,
                conf_th=RAW_DETECTION_CONFIDENCE,
                iou_th=0.45,
            )
            draw_calibration_axis(frame, axis_start, axis_end)
            yolo_measurement = tracker.select_yolo(objs, now_ms)
            measurement = cv_fallback.process(
                frame,
                yolo_measurement,
                tracker.expected_point(now_ms),
            )
            track = tracker.update(measurement, now_ms)

            if track.validity != 0:
                position_cm, axis_ratio, _axis_distance = position_from_pixel(
                    (track.x, track.y),
                    axis_start,
                    axis_end,
                    AXIS_START_CM,
                    AXIS_END_CM,
                )
                position_cm = clamp(position_cm, AXIS_START_CM, AXIS_END_CM)
                axis_ratio = clamp(axis_ratio, 0.0, 1.0)
                projected_x, projected_y = axis_point(axis_ratio, axis_start, axis_end)
                if track.bbox is not None and track.source == SOURCE_YOLO:
                    bx, by, bw, bh = track.bbox
                    frame.draw_rect(bx, by, bw, bh, COLOR_GREEN, 2)
                elif track.radius > 0.0:
                    frame.draw_circle(
                        int(track.x),
                        int(track.y),
                        int(track.radius),
                        COLOR_YELLOW if track.validity == 2 else COLOR_GREEN,
                        2,
                    )
                track_color = COLOR_GREEN if track.validity == 1 else COLOR_YELLOW
                frame.draw_cross(int(track.x), int(track.y), track_color, 10, 2)
                frame.draw_cross(int(projected_x), int(projected_y), COLOR_YELLOW, 6, 2)
                ball_valid = True
                ball_source = track.source
                ball_score = track.score
                if track.validity == 1:
                    measured_count += 1
                else:
                    fallback_count += 1

                if now_ms - last_ball_tx_ms >= BALL_TX_INTERVAL_MS:
                    axis_length_px = max(
                        1.0,
                        ((axis_end[0] - axis_start[0]) ** 2 +
                         (axis_end[1] - axis_start[1]) ** 2) ** 0.5,
                    )
                    velocity_cm_s = (
                        track.vx * (AXIS_END_CM - AXIS_START_CM) / axis_length_px
                    )
                    serial_send(
                        serial_port,
                        "$BALL,{},{:.2f},{:.2f},{:.3f},{}*\n".format(
                            track.validity,
                            position_cm,
                            velocity_cm_s,
                            track.score,
                            now_ms,
                        ),
                    )
                    last_ball_tx_ms = now_ms
            else:
                ball_valid = False
                ball_source = "LOST"
                ball_score = 0.0
                lost_count += 1
                if now_ms - last_ball_tx_ms >= BALL_TX_INTERVAL_MS:
                    serial_send(serial_port, "$BALL,0,0,0,0,{}*\n".format(now_ms))
                    last_ball_tx_ms = now_ms

            if now_ms - last_stats_ms >= VISION_STATS_INTERVAL_MS:
                print(
                    "VISION,state={},x_cm={:+.2f},score={:.3f},"
                    "measured={},fallback={},lost={},raw_candidates={}".format(
                        ball_source,
                        position_cm,
                        ball_score,
                        measured_count,
                        fallback_count,
                        lost_count,
                        len(objs),
                    )
                )
                last_stats_ms = now_ms
                measured_count = 0
                fallback_count = 0
                lost_count = 0

            tx, ty, pressed = touch.read()
            if pressed and not touch_was_pressed:
                pressed_control = button_at(
                    tx,
                    ty,
                    task_buttons,
                    target_minus_rect,
                    target_plus_rect,
                    arm_rect,
                    stop_rect,
                )
                touch_was_pressed = True
            elif not pressed and touch_was_pressed:
                released_control = button_at(
                    tx,
                    ty,
                    task_buttons,
                    target_minus_rect,
                    target_plus_rect,
                    arm_rect,
                    stop_rect,
                )
                if pressed_control == released_control and released_control is not None:
                    if released_control.startswith("TASK"):
                        selected_task = int(released_control[4:])
                        armed = False
                        serial_send(serial_port, "$TASK,{}*\n".format(selected_task))
                        if selected_task == 6:
                            serial_send(serial_port, "$TARGET,{:+.1f}*\n".format(target_cm))
                    elif released_control == "TARGET_MINUS" and not armed:
                        target_cm = clamp(
                            target_cm - TARGET_STEP_CM, TARGET_MIN_CM, TARGET_MAX_CM
                        )
                        serial_send(serial_port, "$TARGET,{:+.1f}*\n".format(target_cm))
                    elif released_control == "TARGET_PLUS" and not armed:
                        target_cm = clamp(
                            target_cm + TARGET_STEP_CM, TARGET_MIN_CM, TARGET_MAX_CM
                        )
                        serial_send(serial_port, "$TARGET,{:+.1f}*\n".format(target_cm))
                    elif released_control == "ARM":
                        armed = True
                        if selected_task == 6:
                            serial_send(serial_port, "$TARGET,{:+.1f}*\n".format(target_cm))
                        serial_send(serial_port, "$RUN,{}*\n".format(selected_task))
                    elif released_control == "STOP":
                        armed = False
                        serial_send(serial_port, "$STOP*\n")
                pressed_control = None
                touch_was_pressed = False

            screen = frame.resize(disp.width(), disp.height(), fit=image.Fit.FIT_CONTAIN)
            fps = 1000 // loop_ms
            draw_screen_ui(
                screen,
                task_buttons,
                target_minus_rect,
                target_plus_rect,
                arm_rect,
                stop_rect,
                selected_task,
                armed,
                target_cm,
                uart_link,
                ball_valid,
                position_cm,
                ball_source,
                ball_score,
                fps,
                stm32_state,
                stm32_elapsed_ms,
            )
            disp.show(screen, fit=image.Fit.FIT_FILL)
            print_debug("loop={}ms task={} armed={}".format(loop_ms, selected_task, armed))
    finally:
        serial_send(serial_port, "$STOP*\n")
        try:
            cam.close()
        except Exception:
            pass


if __name__ == "__main__":
    main()
