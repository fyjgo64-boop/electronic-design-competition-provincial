"""MaixCAM2 live YOLO26 confidence probe.

Run from the installed app directory while no other camera app is active::

    /usr/local/bin/python3 tools/live_detection_probe.py

The script intentionally uses ``dual_buff=False`` so every result belongs to
the frame that is saved with it.  It never changes camera exposure settings.
"""

from maix import camera, image, nn, sys, time


MODEL = "models/yolo26_all_maixcam2_yolo26_640_160/yolo26_all.mud"
CONFIDENCE = 0.03
FRAME_COUNT = 60
SAVE_EVERY = 15


def main():
    if sys.device_name().strip().lower() != "maixcam2":
        raise RuntimeError("this probe targets MaixCAM2")

    detector = nn.YOLO26(model=MODEL, dual_buff=False)
    cam = camera.Camera(
        detector.input_width(),
        detector.input_height(),
        detector.input_format(),
        fps=60,
        buff_num=2,
    )
    cam.skip_frames(30)
    print(
        "PROBE_START,width={},height={},exposure_us={},gain={}".format(
            detector.input_width(),
            detector.input_height(),
            cam.exposure(),
            cam.gain(),
        )
    )

    detected_frames = 0
    scores = []
    started_ms = time.ticks_ms()
    try:
        for index in range(FRAME_COUNT):
            frame = cam.read()
            objs = detector.detect(frame, conf_th=CONFIDENCE, iou_th=0.45)
            best = max(objs, key=lambda obj: obj.score) if objs else None
            if best is not None:
                detected_frames += 1
                scores.append(float(best.score))
                print(
                    "DET,{},{:.4f},{},{},{},{},{}".format(
                        index,
                        best.score,
                        best.x,
                        best.y,
                        best.w,
                        best.h,
                        len(objs),
                    )
                )
                frame.draw_rect(
                    best.x,
                    best.y,
                    best.w,
                    best.h,
                    image.Color.from_rgb(0, 255, 0),
                    2,
                )
            if index % SAVE_EVERY == 0:
                frame.save("/tmp/hprobe_{:03d}.jpg".format(index))
    finally:
        cam.close()

    elapsed_ms = max(1, time.ticks_ms() - started_ms)
    if scores:
        print(
            "PROBE_DONE,detected={}/{},min={:.4f},mean={:.4f},max={:.4f},fps={:.1f}".format(
                detected_frames,
                FRAME_COUNT,
                min(scores),
                sum(scores) / len(scores),
                max(scores),
                FRAME_COUNT * 1000.0 / elapsed_ms,
            )
        )
    else:
        print(
            "PROBE_DONE,detected=0/{},min=0,mean=0,max=0,fps={:.1f}".format(
                FRAME_COUNT, FRAME_COUNT * 1000.0 / elapsed_ms
            )
        )


if __name__ == "__main__":
    main()
