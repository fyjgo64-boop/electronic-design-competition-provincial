"""
MaixCAM2 full-frame touch recorder (MaixPy 4.12.x).

Features
--------
1. Records a clean 1280x720/30 fps MP4 (the touch UI is not burned in).
2. Shows the complete 16:9 camera frame on the 640x480 display without crop.
3. Tap the bottom red button to start/stop recording.
4. Tap EXIT at the top-right to finish the current MP4 safely and leave.
5. Saves into the same shared video directory as the factory Camera app:
       /maixapp/share/video

Important
---------
Always stop recording with the on-screen button (or EXIT) before powering off.
The Encoder must be released to close the MP4 container; sudden power loss can
leave the last file unplayable.
"""

import datetime
import gc
import os

from maix import app, camera, display, image, time, touchscreen, video


# Recording parameters. 1280x720 keeps the camera's complete 16:9 field of view.
REC_WIDTH = 1280
REC_HEIGHT = 720
REC_FPS = 30

# UI geometry is expressed in physical screen pixels after the preview has
# already been letterboxed to the display size.
TOP_BAR_HEIGHT = 60
BOTTOM_BAR_HEIGHT = 60
REC_BUTTON_RADIUS = 25
EXIT_BUTTON_WIDTH = 92
EXIT_BUTTON_HEIGHT = 42

COLOR_RED = image.Color.from_rgb(235, 45, 45)
COLOR_DARK_RED = image.Color.from_rgb(130, 18, 18)
COLOR_GREEN = image.Color.from_rgb(35, 220, 95)
COLOR_WHITE = image.Color.from_rgb(255, 255, 255)
COLOR_BLACK = image.Color.from_rgb(0, 0, 0)
COLOR_GRAY = image.Color.from_rgb(120, 120, 120)


def unique_video_path(video_dir):
    """Return a timestamped MP4 path without overwriting an existing file."""
    stem = datetime.datetime.now().strftime("VID_%Y%m%d_%H%M%S")
    path = os.path.join(video_dir, stem + ".mp4")
    suffix = 1
    while os.path.exists(path):
        path = os.path.join(video_dir, "{}_{:02d}.mp4".format(stem, suffix))
        suffix += 1
    return path


def free_space_mb(path):
    """Return remaining filesystem capacity in MiB, or -1 if unavailable."""
    try:
        stat = os.statvfs(path)
        return int(stat.f_bavail * stat.f_frsize / (1024 * 1024))
    except Exception:
        return -1


def point_in_rect(x, y, rect):
    rx, ry, rw, rh = rect
    return rx <= x < rx + rw and ry <= y < ry + rh


def point_in_circle(x, y, circle):
    cx, cy, radius = circle
    dx = x - cx
    dy = y - cy
    return dx * dx + dy * dy <= radius * radius


def format_duration(milliseconds):
    seconds = max(0, int(milliseconds // 1000))
    return "{:02d}:{:02d}".format(seconds // 60, seconds % 60)


def make_screen_preview(preview_frame, screen_width, screen_height):
    """
    Letterbox the RGB preview channel to a screen-sized image.

    FIT_CONTAIN preserves all four edges of the 16:9 frame. On MaixCAM2's
    640x480 screen this creates black bars above and below the 640x360 preview.

    Do not call to_format(RGB888) on the recording channel here. MaixCAM2
    4.12.x cannot convert FMT_YVU420SP/NV21 to RGB through Image.to_format().
    The camera's second hardware channel already supplies RGB888.
    """
    return preview_frame.resize(
        screen_width,
        screen_height,
        fit=image.Fit.FIT_CONTAIN,
    )


def draw_ui(
    screen,
    recording,
    record_started_ms,
    record_button,
    exit_button,
    last_filename,
    free_mb,
):
    screen_width = screen.width()
    screen_height = screen.height()

    # Explicitly repaint the letterbox bands so the controls remain readable.
    screen.draw_rect(0, 0, screen_width, TOP_BAR_HEIGHT, COLOR_BLACK, -1)
    screen.draw_rect(
        0,
        screen_height - BOTTOM_BAR_HEIGHT,
        screen_width,
        BOTTOM_BAR_HEIGHT,
        COLOR_BLACK,
        -1,
    )

    if recording:
        elapsed = time.ticks_ms() - record_started_ms
        screen.draw_circle(20, 28, 8, COLOR_RED, -1)
        screen.draw_string(
            36,
            14,
            "REC " + format_duration(elapsed),
            COLOR_WHITE,
            scale=1.5,
        )
    else:
        screen.draw_circle(20, 28, 8, COLOR_GREEN, -1)
        screen.draw_string(36, 14, "READY", COLOR_WHITE, scale=1.5)

    if free_mb >= 0:
        free_text = "FREE {} MB".format(free_mb)
        text_size = image.string_size(free_text, scale=1.0)
        text_width = text_size.width()
        screen.draw_string(
            max(150, exit_button[0] - text_width - 12),
            20,
            free_text,
            COLOR_GRAY,
            scale=1.0,
        )

    ex, ey, ew, eh = exit_button
    screen.draw_rect(ex, ey, ew, eh, COLOR_WHITE, 2)
    screen.draw_string(ex + 18, ey + 10, "EXIT", COLOR_WHITE, scale=1.2)

    bx, by, br = record_button
    if recording:
        # A white outer ring plus red square follows the usual "stop" symbol.
        screen.draw_circle(bx, by, br, COLOR_WHITE, 3)
        side = int(br * 1.05)
        screen.draw_rect(
            bx - side // 2,
            by - side // 2,
            side,
            side,
            COLOR_RED,
            -1,
        )
        screen.draw_string(bx + br + 13, by - 8, "STOP", COLOR_WHITE, scale=1.0)
    else:
        screen.draw_circle(bx, by, br, COLOR_WHITE, 3)
        screen.draw_circle(bx, by, br - 5, COLOR_RED, -1)
        screen.draw_string(bx + br + 13, by - 8, "REC", COLOR_WHITE, scale=1.0)

    if not recording and last_filename:
        label = "SAVED " + last_filename
        screen.draw_string(8, screen_height - 20, label, COLOR_GREEN, scale=0.8)


def main():
    video_dir = app.get_video_path()
    os.makedirs(video_dir, exist_ok=True)

    disp = display.Display()
    touch = touchscreen.TouchScreen()
    screen_width = disp.width()
    screen_height = disp.height()

    # Main channel: NV21 is accepted directly by the hardware video encoder.
    cam = camera.Camera(
        width=REC_WIDTH,
        height=REC_HEIGHT,
        format=image.Format.FMT_YVU420SP,
        fps=REC_FPS,
        buff_num=3,
    )

    # Preview channel: ask the ISP for RGB directly. This avoids the unsupported
    # FMT_YVU420SP -> FMT_RGB888 Image.to_format() conversion on MaixCAM2.
    preview_height = int(screen_width * REC_HEIGHT / REC_WIDTH)
    preview_height -= preview_height % 2
    preview_cam = cam.add_channel(
        width=screen_width,
        height=preview_height,
        format=image.Format.FMT_RGB888,
        fps=REC_FPS,
        buff_num=2,
        open=True,
    )
    cam.skip_frames(30)

    record_button = (
        screen_width // 2,
        screen_height - BOTTOM_BAR_HEIGHT // 2,
        REC_BUTTON_RADIUS,
    )
    exit_button = (
        screen_width - EXIT_BUTTON_WIDTH - 8,
        (TOP_BAR_HEIGHT - EXIT_BUTTON_HEIGHT) // 2,
        EXIT_BUTTON_WIDTH,
        EXIT_BUTTON_HEIGHT,
    )

    recorder = None
    recording = False
    record_started_ms = 0
    current_path = ""
    last_filename = ""
    cached_free_mb = free_space_mb(video_dir)
    free_space_checked_ms = time.ticks_ms()

    # A click is accepted only after a press-and-release on the same control.
    touch_was_pressed = False
    pressed_control = None

    print("MaixCAM2 touch recorder ready")
    print("Factory/shared video directory:", video_dir)
    print("Tap the red button to start or stop recording.")

    def start_recording():
        nonlocal recorder, recording, record_started_ms, current_path
        current_path = unique_video_path(video_dir)
        # This matches the official MaixPy v4.12.5 encode.py example.
        # The .mp4 suffix makes Encoder write an MP4 container directly.
        recorder = video.Encoder(
            current_path,
            REC_WIDTH,
            REC_HEIGHT,
            image.Format.FMT_YVU420SP,
            framerate=REC_FPS,
        )
        recording = True
        record_started_ms = time.ticks_ms()
        print("RECORD START:", current_path)

    def stop_recording():
        nonlocal recorder, recording, current_path, last_filename
        if recorder is None:
            recording = False
            return

        # Encoder has no public close()/finish() in MaixPy v4.12.5. Dropping
        # the final reference invokes its native destructor and closes MP4.
        recorder = None
        gc.collect()
        try:
            os.sync()
        except Exception:
            pass

        recording = False
        try:
            file_size = os.path.getsize(current_path)
        except Exception:
            file_size = 0

        if file_size > 0:
            last_filename = os.path.basename(current_path)
            print("RECORD SAVED: {} ({} bytes)".format(current_path, file_size))
        else:
            last_filename = ""
            print("RECORD FAILED: file missing or empty:", current_path)
        current_path = ""

    try:
        while not app.need_exit():
            now_ms = time.ticks_ms()
            if now_ms - free_space_checked_ms >= 1000:
                cached_free_mb = free_space_mb(video_dir)
                free_space_checked_ms = now_ms

            try:
                frame = cam.read()
            except Exception as exc:
                print("camera read failed:", exc)
                time.sleep_ms(10)
                continue

            # Encode the untouched NV21 frame, then make a separate RGB preview.
            # This keeps all UI graphics out of the saved competition video.
            if recording:
                try:
                    recorder.encode(frame)
                except Exception as exc:
                    print("record encode failed:", exc)
                    stop_recording()

            try:
                preview_frame = preview_cam.read()
            except Exception as exc:
                print("preview read failed:", exc)
                time.sleep_ms(10)
                continue

            tx, ty, pressed = touch.read()
            if pressed and not touch_was_pressed:
                if point_in_circle(tx, ty, record_button):
                    pressed_control = "record"
                elif point_in_rect(tx, ty, exit_button):
                    pressed_control = "exit"
                else:
                    pressed_control = None
                touch_was_pressed = True
            elif not pressed and touch_was_pressed:
                released_control = None
                if point_in_circle(tx, ty, record_button):
                    released_control = "record"
                elif point_in_rect(tx, ty, exit_button):
                    released_control = "exit"

                if pressed_control == released_control == "record":
                    if recording:
                        stop_recording()
                    else:
                        start_recording()
                elif pressed_control == released_control == "exit":
                    if recording:
                        stop_recording()
                    app.set_exit_flag(True)

                pressed_control = None
                touch_was_pressed = False

            screen = make_screen_preview(
                preview_frame,
                screen_width,
                screen_height,
            )
            draw_ui(
                screen,
                recording,
                record_started_ms,
                record_button,
                exit_button,
                last_filename,
                cached_free_mb,
            )
            disp.show(screen, fit=image.Fit.FIT_FILL)
    finally:
        # MaixVision's Stop button or the hardware exit key also lands here.
        if recording or recorder is not None:
            stop_recording()
        try:
            preview_cam.close()
        except Exception:
            pass
        try:
            cam.close()
        except Exception:
            pass


if __name__ == "__main__":
    main()
