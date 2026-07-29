#!/usr/bin/env python3
"""Validate image/label pairing, YOLO ranges and small-object statistics."""

from __future__ import annotations

import argparse
from collections import Counter
from pathlib import Path

import cv2


IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp"}
CLASS_NAMES = ("ppr_pipe", "steel_ball")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dataset", type=Path, required=True)
    return parser.parse_args()


def main() -> None:
    root = parse_args().dataset.resolve()
    total_images = 0
    class_counts: Counter[int] = Counter()
    ball_widths: list[float] = []
    errors: list[str] = []

    for split in ("train", "val", "test"):
        image_dir = root / "images" / split
        label_dir = root / "labels" / split
        images = sorted(
            path
            for path in image_dir.glob("*")
            if path.suffix.lower() in IMAGE_EXTENSIONS
        )
        split_counts: Counter[int] = Counter()

        for image_path in images:
            total_images += 1
            label_path = label_dir / f"{image_path.stem}.txt"
            if not label_path.exists():
                errors.append(f"Missing label for {image_path}")
                continue
            image = cv2.imread(str(image_path))
            if image is None:
                errors.append(f"Unreadable image: {image_path}")
                continue
            height, width = image.shape[:2]

            for line_number, raw_line in enumerate(
                label_path.read_text(encoding="utf-8").splitlines(),
                start=1,
            ):
                line = raw_line.strip()
                if not line:
                    continue
                fields = line.split()
                if len(fields) != 5:
                    errors.append(
                        f"{label_path}:{line_number}: expected 5 fields"
                    )
                    continue
                try:
                    class_id = int(fields[0])
                    x, y, box_w, box_h = map(float, fields[1:])
                except ValueError:
                    errors.append(
                        f"{label_path}:{line_number}: invalid numeric value"
                    )
                    continue
                if class_id not in range(len(CLASS_NAMES)):
                    errors.append(
                        f"{label_path}:{line_number}: invalid class {class_id}"
                    )
                    continue
                if not all(0.0 <= value <= 1.0 for value in (x, y, box_w, box_h)):
                    errors.append(
                        f"{label_path}:{line_number}: value outside [0, 1]"
                    )
                    continue
                if box_w <= 0 or box_h <= 0:
                    errors.append(
                        f"{label_path}:{line_number}: empty bounding box"
                    )
                    continue
                if (
                    x - box_w / 2 < -1e-6
                    or x + box_w / 2 > 1.0 + 1e-6
                    or y - box_h / 2 < -1e-6
                    or y + box_h / 2 > 1.0 + 1e-6
                ):
                    errors.append(
                        f"{label_path}:{line_number}: box crosses image boundary"
                    )
                    continue

                class_counts[class_id] += 1
                split_counts[class_id] += 1
                if class_id == 1:
                    ball_widths.append(box_w * width)

        print(
            f"[{split}] images={len(images)}, "
            + ", ".join(
                f"{CLASS_NAMES[index]}={split_counts[index]}"
                for index in range(len(CLASS_NAMES))
            )
        )
        for class_id, class_name in enumerate(CLASS_NAMES):
            if split_counts[class_id] == 0:
                errors.append(
                    f"{split} contains no {class_name} objects; adjust the "
                    "split or collect more labeled time blocks"
                )

    if errors:
        print("\n".join(f"[ERROR] {error}" for error in errors[:100]))
        raise SystemExit(f"Validation failed with {len(errors)} error(s)")

    print(f"[OK] images={total_images}, objects={sum(class_counts.values())}")
    if ball_widths:
        ball_widths.sort()
        median = ball_widths[len(ball_widths) // 2]
        p10 = ball_widths[max(0, int(len(ball_widths) * 0.1) - 1)]
        print(
            f"[INFO] steel_ball width at source resolution: "
            f"p10={p10:.1f}px, median={median:.1f}px"
        )
        if median < 8:
            print(
                "[WARN] Median steel-ball width is below 8 px. Move/zoom the "
                "camera closer or keep 640x480; 320x240 is not appropriate."
            )
    else:
        raise SystemExit("No steel_ball labels found")


if __name__ == "__main__":
    main()
