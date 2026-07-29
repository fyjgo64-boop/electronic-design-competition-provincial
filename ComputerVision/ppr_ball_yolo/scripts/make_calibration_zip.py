#!/usr/bin/env python3
"""Build a balanced 20-100 image INT8 calibration archive."""

from __future__ import annotations

import argparse
import random
import zipfile
from collections import defaultdict
from pathlib import Path


IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp"}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--count", type=int, default=100)
    parser.add_argument("--seed", type=int, default=2026)
    return parser.parse_args()


def has_ball(image_path: Path) -> bool:
    label_path = image_path.with_suffix(".txt")
    if not label_path.exists():
        return False
    return any(
        line.strip().split(maxsplit=1)[0] == "1"
        for line in label_path.read_text(encoding="utf-8").splitlines()
        if line.strip()
    )


def category(image_path: Path) -> str:
    condition = image_path.stem.split("__", maxsplit=1)[0].lower()
    if condition not in {"bright", "dark"}:
        condition = "other"
    return f"{condition}_{'ball' if has_ball(image_path) else 'no_ball'}"


def main() -> None:
    args = parse_args()
    if not 20 <= args.count <= 100:
        raise SystemExit("--count must be between 20 and 100 for the converter")

    source = args.source.resolve()
    output = args.output.resolve()
    images = sorted(
        path
        for path in source.iterdir()
        if path.is_file() and path.suffix.lower() in IMAGE_EXTENSIONS
    )
    if len(images) < args.count:
        raise SystemExit(
            f"Need {args.count} images, but only found {len(images)} in {source}"
        )

    rng = random.Random(args.seed)
    buckets: dict[str, list[Path]] = defaultdict(list)
    for image in images:
        buckets[category(image)].append(image)
    for bucket in buckets.values():
        rng.shuffle(bucket)

    selected: list[Path] = []
    bucket_names = sorted(buckets)
    while len(selected) < args.count:
        made_progress = False
        for name in bucket_names:
            if buckets[name] and len(selected) < args.count:
                selected.append(buckets[name].pop())
                made_progress = True
        if not made_progress:
            break

    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(
        output,
        "w",
        compression=zipfile.ZIP_DEFLATED,
        compresslevel=6,
    ) as archive:
        for index, image in enumerate(selected):
            archive.write(
                image,
                arcname=f"{index:03d}_{image.name}",
            )

    selected_categories: dict[str, int] = defaultdict(int)
    for image in selected:
        selected_categories[category(image)] += 1
    print(f"[OK] Wrote {len(selected)} images to {output}")
    print(f"[INFO] Categories: {dict(sorted(selected_categories.items()))}")


if __name__ == "__main__":
    main()
