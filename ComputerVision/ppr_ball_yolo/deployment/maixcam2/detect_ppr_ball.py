"""YOLO11n PPR-pipe and steel-ball inference for MaixCAM2 / MaixPy 4."""

from maix import app, camera, display, image, nn
import time


MODEL_PATH = "/root/my_models/ppr_ball_yolo11n/ppr_ball_yolo11n.mud"
EXPECTED_LABELS = ("ppr_pipe", "steel_ball")

CONFIDENCE_THRESHOLD = 0.35
IOU_THRESHOLD = 0.45

# This relative-mm estimate is for display and target recovery only. For closed-loop
# control, use the three-point calibration in maixpy-cv.py.
GROOVE_LENGTH_MM = 600.0
POSITION_EMA_ALPHA = 0.45
PRINT_INTERVAL_MS = 50
DUAL_BUFFER = False


def best_by_class(objects):
    best = {}
    for obj in objects:
        previous = best.get(obj.class_id)
        if previous is None or obj.score > previous.score:
            best[obj.class_id] = obj
    return best


# False keeps each result synchronized with the current frame. True is faster but
# returns a buffered result, which makes a fast ball appear one frame behind.
detector = nn.YOLO11(model=MODEL_PATH, dual_buff=DUAL_BUFFER)
labels = tuple(detector.labels)
print("MODEL_LABELS={}".format(labels))
if labels != EXPECTED_LABELS:
    print(
        "WARNING: expected labels {} but model has {}. "
        "Check classes.txt and labels in the MUD file.".format(
            EXPECTED_LABELS,
            labels,
        )
    )

cam = camera.Camera(
    detector.input_width(),
    detector.input_height(),
    detector.input_format(),
)
disp = display.Display()

filtered_relative_x = None
last_print_ms = 0
frame_count = 0
fps_start = time.monotonic()
fps = 0.0

while not app.need_exit():
    frame = cam.read()
    objects = detector.detect(
        frame,
        conf_th=CONFIDENCE_THRESHOLD,
        iou_th=IOU_THRESHOLD,
    )
    best = best_by_class(objects)

    for obj in objects:
        label = (
            labels[obj.class_id]
            if 0 <= obj.class_id < len(labels)
            else str(obj.class_id)
        )
        color = image.COLOR_RED if obj.class_id == 0 else image.COLOR_YELLOW
        frame.draw_rect(obj.x, obj.y, obj.w, obj.h, color=color, thickness=2)
        frame.draw_string(
            obj.x,
            max(0, obj.y - 18),
            "{} {:.2f}".format(label, obj.score),
            color=color,
            scale=1.0,
        )

    pipe = best.get(0)
    ball = best.get(1)
    if ball is not None:
        ball_cx = ball.x + ball.w / 2.0
        ball_cy = ball.y + ball.h / 2.0
        frame.draw_circle(
            int(round(ball_cx)),
            int(round(ball_cy)),
            3,
            color=image.COLOR_YELLOW,
            thickness=-1,
        )

        if pipe is not None and pipe.w > 1:
            relative_x = (ball_cx - pipe.x) / float(pipe.w)
            relative_x = max(0.0, min(1.0, relative_x))
            if filtered_relative_x is None:
                filtered_relative_x = relative_x
            else:
                filtered_relative_x += POSITION_EMA_ALPHA * (
                    relative_x - filtered_relative_x
                )
            position_mm = (
                filtered_relative_x - 0.5
            ) * GROOVE_LENGTH_MM
            frame.draw_string(
                8,
                8,
                "BALL x={:+.1f}mm".format(position_mm),
                color=image.COLOR_YELLOW,
                scale=1.2,
            )

            now_ms = int(time.monotonic() * 1000)
            if now_ms - last_print_ms >= PRINT_INTERVAL_MS:
                print(
                    "BALL,x_rel={:.5f},x_mm={:.2f},score={:.3f}".format(
                        filtered_relative_x,
                        position_mm,
                        ball.score,
                    )
                )
                last_print_ms = now_ms
        else:
            frame.draw_string(
                8,
                8,
                "BALL FOUND / PIPE LOST",
                color=image.COLOR_YELLOW,
                scale=1.1,
            )
    else:
        frame.draw_string(
            8,
            8,
            "BALL LOST",
            color=image.COLOR_RED,
            scale=1.1,
        )

    frame_count += 1
    elapsed = time.monotonic() - fps_start
    if elapsed >= 1.0:
        fps = frame_count / elapsed
        frame_count = 0
        fps_start = time.monotonic()
    frame.draw_string(
        max(0, frame.width() - 110),
        8,
        "FPS {:.1f}".format(fps),
        color=image.COLOR_GREEN,
        scale=1.0,
    )
    disp.show(frame)
