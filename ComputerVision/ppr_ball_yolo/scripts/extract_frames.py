#!/usr/bin/env python3
"""Extract diverse LabelImg-ready frames from bright/dark MaixCAM2 videos."""

from __future__ import annotations

import argparse
import csv
import re
from pathlib import Path

import cv2
import numpy as np


VIDEO_EXTENSIONS = {".mp4", ".avi", ".mov", ".mkv", ".m4v", ".ts"}


def safe_name(text: str) -> str:
    text = re.sub(r"[^0-9A-Za-z_-]+", "_", text.strip())
    return text.strip("_") or "video"


def find_videos(input_path: Path) -> list[Path]:
    if input_path.is_file():
        return [input_path]
    return sorted(
        path
        for path in input_path.rglob("*")
        if path.is_file() and path.suffix.lower() in VIDEO_EXTENSIONS
    )


def condition_for(video: Path, input_root: Path) -> str:
    if input_root.is_dir():
        try:
            relative = video.relative_to(input_root)
            if len(relative.parts) > 1:
                return safe_name(relative.parts[0].lower())
        except ValueError:
            pass
    return safe_name(video.parent.name.lower())


def mean_frame_difference(a: np.ndarray, b: np.ndarray) -> float:
    a_small = cv2.resize(a, (160, 120), interpolation=cv2.INTER_AREA)
    b_small = cv2.resize(b, (160, 120), interpolation=cv2.INTER_AREA)
    return float(cv2.absdiff(a_small, b_small).mean())


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument(
        "--fps",
        type=float,
        default=5.0,
        help="Target sampling rate per video.",
    )
    parser.add_argument(
        "--min-difference",
        type=float,
        default=1.5,
        help="Skip a candidate when mean gray difference from last saved frame is smaller.",
    )
    parser.add_argument("--jpeg-quality", type=int, default=95)
    parser.add_argument(
        "--max-per-video",
        type=int,
        default=0,
        help="0 means unlimited.",
    )
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    input_path = args.input.resolve()
    output_path = args.output.resolve()
    if args.fps <= 0:
        raise SystemExit("--fps must be > 0")
    if not input_path.exists():
        raise SystemExit(f"Input does not exist: {input_path}")

    output_path.mkdir(parents=True, exist_ok=True)
    videos = find_videos(input_path)
    if not videos:
        raise SystemExit(f"No supported videos found under: {input_path}")

    manifest_rows: list[dict[str, object]] = []
    total_saved = 0

    for video in videos:
        capture = cv2.VideoCapture(str(video))
        if not capture.isOpened():
            print(f"[WARN] Cannot open: {video}")
            continue

        source_fps = float(capture.get(cv2.CAP_PROP_FPS))
        if not np.isfinite(source_fps) or source_fps <= 0:
            source_fps = 30.0
        stride = max(1, int(round(source_fps / args.fps)))
        condition = condition_for(video, input_path)
        stem = safe_name(video.stem)
        source_id = f"{condition}__{stem}"
        last_saved_gray: np.ndarray | None = None
        saved_for_video = 0
        frame_index = -1

        while True:
            ok, frame = capture.read()
            if not ok:
                break
            frame_index += 1
            if frame_index % stride:
                continue

            gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
            difference = (
                999.0
                if last_saved_gray is None
                else mean_frame_difference(gray, last_saved_gray)
            )
            if last_saved_gray is not None and difference < args.min_difference:
                continue

            timestamp_ms = int(round(1000.0 * frame_index / source_fps))
            filename = (
                f"{source_id}__f{frame_index:08d}__t{timestamp_ms:09d}.jpg"
            )
            destination = output_path / filename
            encoded_ok, encoded = cv2.imencode(
                ".jpg",
                frame,
                [cv2.IMWRITE_JPEG_QUALITY, args.jpeg_quality],
            )
            if not encoded_ok:
                raise RuntimeError(f"Failed to write: {destination}")
            # cv2.imwrite() cannot reliably handle non-ASCII Windows paths.
            # Python's pathlib can, so encode in memory and write the bytes.
            destination.write_bytes(encoded.tobytes())

            sharpness = float(cv2.Laplacian(gray, cv2.CV_64F).var())
            manifest_rows.append(
                {
                    "image": filename,
                    "condition": condition,
                    "source_video": str(video),
                    "source_id": source_id,
                    "frame_index": frame_index,
                    "timestamp_ms": timestamp_ms,
                    "difference": f"{difference:.3f}",
                    "sharpness": f"{sharpness:.3f}",
                }
            )
            last_saved_gray = gray
            saved_for_video += 1
            total_saved += 1

            if args.max_per_video and saved_for_video >= args.max_per_video:
                break

        capture.release()
        print(
            f"[OK] {video.name}: source_fps={source_fps:.2f}, "
            f"stride={stride}, saved={saved_for_video}"
        )

    manifest_path = output_path / "_frames.csv"
    with manifest_path.open("w", newline="", encoding="utf-8-sig") as file:
        writer = csv.DictWriter(
            file,
            fieldnames=[
                "image",
                "condition",
                "source_video",
                "source_id",
                "frame_index",
                "timestamp_ms",
                "difference",
                "sharpness",
            ],
        )
        writer.writeheader()
        writer.writerows(manifest_rows)

    print(f"[DONE] Saved {total_saved} frames to {output_path}")
    print(f"[DONE] Manifest: {manifest_path}")


if __name__ == "__main__":
    main()
