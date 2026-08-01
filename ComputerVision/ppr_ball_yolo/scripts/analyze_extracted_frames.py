#!/usr/bin/env python3
"""Analyze extracted bright/dark frames and create representative contact sheets."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

import cv2
import numpy as np


IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp"}


def read_image(path: Path) -> np.ndarray:
    """Read an image from a Unicode Windows path."""
    data = np.fromfile(path, dtype=np.uint8)
    image = cv2.imdecode(data, cv2.IMREAD_COLOR)
    if image is None:
        raise RuntimeError(f"Cannot decode image: {path}")
    return image


def write_jpeg(path: Path, image: np.ndarray, quality: int = 94) -> None:
    ok, encoded = cv2.imencode(
        ".jpg",
        image,
        [cv2.IMWRITE_JPEG_QUALITY, quality],
    )
    if not ok:
        raise RuntimeError(f"Cannot encode image: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(encoded.tobytes())


def percentile(values: list[float], value: float) -> float:
    return float(np.percentile(np.asarray(values, dtype=np.float64), value))


def summarize(values: list[float]) -> dict[str, float]:
    return {
        "min": min(values),
        "p10": percentile(values, 10),
        "median": percentile(values, 50),
        "p90": percentile(values, 90),
        "max": max(values),
        "mean": float(np.mean(values)),
    }


def make_contact_sheet(
    paths: list[Path],
    destination: Path,
    columns: int = 4,
    rows: int = 3,
) -> None:
    count = columns * rows
    indices = np.linspace(0, len(paths) - 1, count, dtype=int)
    tile_width = 320
    image_height = 180
    label_height = 34
    tile_height = image_height + label_height
    sheet = np.zeros(
        (rows * tile_height, columns * tile_width, 3),
        dtype=np.uint8,
    )

    for tile_index, frame_index in enumerate(indices):
        path = paths[int(frame_index)]
        frame = read_image(path)
        frame = cv2.resize(
            frame,
            (tile_width, image_height),
            interpolation=cv2.INTER_AREA,
        )
        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        luma = float(gray.mean())
        sharpness = float(cv2.Laplacian(gray, cv2.CV_64F).var())

        row = tile_index // columns
        column = tile_index % columns
        x = column * tile_width
        y = row * tile_height
        sheet[y : y + image_height, x : x + tile_width] = frame
        label = "{}  L={:.0f} S={:.0f}".format(path.stem[-21:], luma, sharpness)
        cv2.putText(
            sheet,
            label,
            (x + 6, y + image_height + 22),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.48,
            (235, 235, 235),
            1,
            cv2.LINE_AA,
        )

    write_jpeg(destination, sheet)


def analyze_condition(directory: Path) -> dict[str, object]:
    paths = sorted(
        path
        for path in directory.rglob("*")
        if path.is_file() and path.suffix.lower() in IMAGE_EXTENSIONS
    )
    if not paths:
        raise RuntimeError(f"No images found under: {directory}")

    luma_values: list[float] = []
    contrast_values: list[float] = []
    sharpness_values: list[float] = []
    saturation_values: list[float] = []
    dark_clip_values: list[float] = []
    bright_clip_values: list[float] = []
    adjacent_differences: list[float] = []
    previous_small: np.ndarray | None = None
    widths: list[int] = []
    heights: list[int] = []

    for path in paths:
        frame = read_image(path)
        heights.append(frame.shape[0])
        widths.append(frame.shape[1])
        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)

        luma_values.append(float(gray.mean()))
        contrast_values.append(float(gray.std()))
        sharpness_values.append(float(cv2.Laplacian(gray, cv2.CV_64F).var()))
        saturation_values.append(float(hsv[:, :, 1].mean()))
        dark_clip_values.append(float(np.mean(gray <= 10) * 100.0))
        bright_clip_values.append(float(np.mean(gray >= 245) * 100.0))

        small = cv2.resize(gray, (160, 90), interpolation=cv2.INTER_AREA)
        if previous_small is not None:
            adjacent_differences.append(
                float(cv2.absdiff(small, previous_small).mean())
            )
        previous_small = small

    near_duplicate_ratio = (
        float(np.mean(np.asarray(adjacent_differences) < 0.5) * 100.0)
        if adjacent_differences
        else 0.0
    )
    return {
        "count": len(paths),
        "resolution": "{}x{}".format(
            int(np.median(widths)),
            int(np.median(heights)),
        ),
        "luma": summarize(luma_values),
        "contrast": summarize(contrast_values),
        "sharpness": summarize(sharpness_values),
        "saturation": summarize(saturation_values),
        "dark_clipped_percent": summarize(dark_clip_values),
        "bright_clipped_percent": summarize(bright_clip_values),
        "adjacent_difference": summarize(adjacent_differences),
        "near_duplicate_percent_diff_lt_0_5": near_duplicate_ratio,
        "first_image": str(paths[0]),
        "last_image": str(paths[-1]),
    }


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    input_root = args.input.resolve()
    output_root = args.output.resolve()
    output_root.mkdir(parents=True, exist_ok=True)

    result: dict[str, object] = {}
    for condition in ("bright", "dark"):
        directory = input_root / condition
        stats = analyze_condition(directory)
        result[condition] = stats
        paths = sorted(
            path
            for path in directory.rglob("*")
            if path.is_file() and path.suffix.lower() in IMAGE_EXTENSIONS
        )
        make_contact_sheet(
            paths,
            output_root / f"{condition}_contact_sheet.jpg",
        )
        print(
            "[OK] {}: count={}, resolution={}, luma={:.1f}, sharpness={:.1f}".format(
                condition,
                stats["count"],
                stats["resolution"],
                stats["luma"]["mean"],
                stats["sharpness"]["median"],
            )
        )

    result["total_count"] = sum(
        int(result[condition]["count"]) for condition in ("bright", "dark")
    )
    result["python"] = "3.13.2"
    report_path = output_root / "frame_analysis.json"
    report_path.write_text(
        json.dumps(result, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print("[DONE]", report_path)


if __name__ == "__main__":
    main()
