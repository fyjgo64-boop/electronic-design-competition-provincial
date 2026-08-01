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
    AdaptiveAlphaBetaFilter,
    axis_point,
    position_from_pixel,
    validate_calibration,
)


DEBUG_LOG = False
LOW_LATENCY_MODE = True
USE_RTSP = True
LENS_CORR_ENABLE = False
LENS_CORR_STRENGTH = 0.6

# 固定相机后用两个已知刻度重新标定。当前默认把模型画面的左右边缘定义为 0~25 cm。
AXIS_START_CM = 0.0
AXIS_END_CM = 25.0
DETECTION_CONFIDENCE = 0.50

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
    """Return six task buttons plus separate RUN and STOP controls."""
    gap = 5
    task_y = screen_height - 92
    task_h = 40
    task_w = (screen_width - gap * 7) // 6
    tasks = []
    for index in range(6):
        tasks.append((gap + index * (task_w + gap), task_y, task_w, task_h))
    run_rect = (8, screen_height - 46, screen_width // 2 - 12, 40)
    stop_rect = (screen_width // 2 + 4, screen_height - 46, screen_width // 2 - 12, 40)
    return tasks, run_rect, stop_rect


def button_at(x, y, task_buttons, run_rect, stop_rect):
    for index, rect in enumerate(task_buttons):
        if point_in_rect(x, y, rect):
            return "TASK{}".format(index + 1)
    if point_in_rect(x, y, run_rect):
        return "RUN"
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
    run_rect,
    stop_rect,
    selected_task,
    running,
    uart_link,
    ball_valid,
    position_cm,
    fps,
):
    width = screen.width()
    height = screen.height()
    screen.draw_rect(0, 0, width, 73, COLOR_BLACK, -1)
    screen.draw_rect(0, height - 98, width, 98, COLOR_BLACK, -1)

    screen.draw_string(8, 6, "H DEMO / RTSP :8554/live", COLOR_WHITE, scale=1.15, thickness=2)
    state_color = COLOR_GREEN if running else COLOR_YELLOW
    state_text = "RUN Q{}".format(selected_task) if running else "READY Q{}".format(selected_task)
    screen.draw_string(8, 38, state_text, state_color, scale=1.05, thickness=2)
    serial_text = "UART LINK" if uart_link else "UART WAIT"
    screen.draw_string(195, 38, serial_text, COLOR_GREEN if uart_link else COLOR_YELLOW, scale=1.0)
    ball_text = "BALL {:+.2f}cm".format(position_cm) if ball_valid else "BALL LOST"
    screen.draw_string(345, 38, ball_text, COLOR_GREEN if ball_valid else COLOR_RED, scale=1.0)
    screen.draw_string(width - 82, 8, "{}FPS".format(fps), COLOR_GREEN, scale=1.0)

    for index, rect in enumerate(task_buttons):
        task = index + 1
        draw_button(screen, rect, str(task), COLOR_BLUE, selected=(task == selected_task))
    draw_button(screen, run_rect, "RUN", COLOR_GREEN, selected=running)
    draw_button(screen, stop_rect, "STOP", COLOR_RED, selected=False)


def main():
    detector = nn.YOLO26(
        model=model_path_for_device(sys.device_name()),
        dual_buff=not LOW_LATENCY_MODE,
    )
    axis_start = (5, detector.input_height() // 2)
    axis_end = (detector.input_width() - 5, detector.input_height() // 2)
    validate_calibration(
        axis_start,
        axis_end,
        AXIS_START_CM,
        AXIS_END_CM,
        detector.input_width(),
        detector.input_height(),
    )

    cam = camera.Camera(
        detector.input_width(), detector.input_height(), detector.input_format()
    )
    disp = display.Display()
    touch = touchscreen.TouchScreen()
    serial_port = init_uart4()
    position_filter = AdaptiveAlphaBetaFilter()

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

    task_buttons, run_rect, stop_rect = build_buttons(disp.width(), disp.height())
    selected_task = 1
    running = False
    touch_was_pressed = False
    pressed_control = None
    last_ms = time.ticks_ms()
    last_ball_tx_ms = 0
    ball_valid = False
    position_cm = 0.0
    uart_link = False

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
                        print("UART4 RX:", received)
                except Exception as exc:
                    print("UART4 read failed:", exc)

            frame = cam.read()
            if LENS_CORR_ENABLE:
                frame = frame.lens_corr(strength=LENS_CORR_STRENGTH)

            objs = detector.detect(frame, conf_th=DETECTION_CONFIDENCE, iou_th=0.45)
            draw_calibration_axis(frame, axis_start, axis_end)
            ball = max(objs, key=lambda obj: obj.score) if objs else None

            if ball is not None:
                raw_x = ball.x + ball.w * 0.5
                raw_y = ball.y + ball.h * 0.5
                filtered_x, filtered_y = position_filter.update(raw_x, raw_y, now_ms)
                position_cm, axis_ratio, _axis_distance = position_from_pixel(
                    (filtered_x, filtered_y),
                    axis_start,
                    axis_end,
                    AXIS_START_CM,
                    AXIS_END_CM,
                )
                projected_x, projected_y = axis_point(axis_ratio, axis_start, axis_end)
                frame.draw_rect(ball.x, ball.y, ball.w, ball.h, COLOR_GREEN, 2)
                frame.draw_cross(int(filtered_x), int(filtered_y), COLOR_GREEN, 10, 2)
                frame.draw_cross(int(projected_x), int(projected_y), COLOR_YELLOW, 6, 2)
                ball_valid = True

                if now_ms - last_ball_tx_ms >= BALL_TX_INTERVAL_MS:
                    serial_send(
                        serial_port,
                        "$BALL,1,{:.2f},{:.1f},{:.2f},{}*\n".format(
                            position_cm, position_filter.vx, ball.score, now_ms
                        ),
                    )
                    last_ball_tx_ms = now_ms
            else:
                position_filter.mark_missing(now_ms)
                ball_valid = False
                if now_ms - last_ball_tx_ms >= BALL_TX_INTERVAL_MS:
                    serial_send(serial_port, "$BALL,0,0,0,0,{}*\n".format(now_ms))
                    last_ball_tx_ms = now_ms

            tx, ty, pressed = touch.read()
            if pressed and not touch_was_pressed:
                pressed_control = button_at(tx, ty, task_buttons, run_rect, stop_rect)
                touch_was_pressed = True
            elif not pressed and touch_was_pressed:
                released_control = button_at(tx, ty, task_buttons, run_rect, stop_rect)
                if pressed_control == released_control and released_control is not None:
                    if released_control.startswith("TASK"):
                        selected_task = int(released_control[4:])
                        running = False
                        serial_send(serial_port, "$TASK,{}*\n".format(selected_task))
                    elif released_control == "RUN":
                        running = True
                        serial_send(serial_port, "$RUN,{}*\n".format(selected_task))
                    elif released_control == "STOP":
                        running = False
                        serial_send(serial_port, "$STOP*\n")
                pressed_control = None
                touch_was_pressed = False

            screen = frame.resize(disp.width(), disp.height(), fit=image.Fit.FIT_CONTAIN)
            fps = 1000 // loop_ms
            draw_screen_ui(
                screen,
                task_buttons,
                run_rect,
                stop_rect,
                selected_task,
                running,
                uart_link,
                ball_valid,
                position_cm,
                fps,
            )
            disp.show(screen, fit=image.Fit.FIT_FILL)
            print_debug("loop={}ms task={} run={}".format(loop_ms, selected_task, running))
    finally:
        serial_send(serial_port, "$STOP*\n")
        try:
            cam.close()
        except Exception:
            pass


if __name__ == "__main__":
    main()
