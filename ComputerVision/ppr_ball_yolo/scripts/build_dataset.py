#!/usr/bin/env python3
"""Validate LabelImg YOLO labels and build leakage-resistant dataset splits."""

from __future__ import annotations

import argparse
import random
import re
import shutil
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path


IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp"}
TIME_PATTERN = re.compile(r"^(?P<source>.+)__t(?P<time>\d+)$")
CLASS_NAMES = ("ppr_pipe", "steel_ball")


@dataclass(frozen=True)
class Sample:
    image: Path
    label: Path
    condition: str
    source: str
    timestamp_ms: int
    block: str


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--seed", type=int, default=2026)
    parser.add_argument("--train-ratio", type=float, default=0.70)
    parser.add_argument("--val-ratio", type=float, default=0.20)
    parser.add_argument(
        "--block-seconds",
        type=float,
        default=10.0,
        help="Frames in the same source video/time block stay in one split.",
    )
    parser.add_argument(
        "--force",
        action="store_true",
        help="Replace an existing generated dataset directory.",
    )
    return parser.parse_args()


def parse_label(label_path: Path) -> Counter[int]:
    counts: Counter[int] = Counter()
    for line_number, raw_line in enumerate(
        label_path.read_text(encoding="utf-8").splitlines(),
        start=1,
    ):
        line = raw_line.strip()
        if not line:
            continue
        fields = line.split()
        if len(fields) != 5:
            raise ValueError(
                f"{label_path}:{line_number}: expected 5 fields, got {len(fields)}"
            )
        try:
            class_id = int(fields[0])
            values = [float(value) for value in fields[1:]]
        except ValueError as error:
            raise ValueError(
                f"{label_path}:{line_number}: non-numeric YOLO label"
            ) from error
        if class_id not in range(len(CLASS_NAMES)):
            raise ValueError(
                f"{label_path}:{line_number}: class id must be 0 or 1"
            )
        if not all(0.0 <= value <= 1.0 for value in values):
            raise ValueError(
                f"{label_path}:{line_number}: normalized values must be in [0, 1]"
            )
        if values[2] <= 0.0 or values[3] <= 0.0:
            raise ValueError(
                f"{label_path}:{line_number}: width and height must be > 0"
            )
        counts[class_id] += 1
    return counts


def sample_from_image(image: Path, block_ms: int) -> Sample:
    label = image.with_suffix(".txt")
    if not label.exists():
        raise ValueError(
            f"Missing label: {label}. Finish annotation or create an explicit "
            "empty txt file for a true negative."
        )

    stem_without_frame = re.sub(r"__f\d+$", "", image.stem)
    match = TIME_PATTERN.match(stem_without_frame)
    if match:
        source = re.sub(r"__f\d+$", "", match.group("source"))
        timestamp_ms = int(match.group("time"))
    else:
        source = image.stem.split("__f", maxsplit=1)[0]
        timestamp_ms = 0

    condition = source.split("__", maxsplit=1)[0].lower()
    block_index = timestamp_ms // block_ms
    block = f"{source}__block{block_index:06d}"
    return Sample(image, label, condition, source, timestamp_ms, block)


def allocate_blocks(
    blocks: list[str],
    rng: random.Random,
    train_ratio: float,
    val_ratio: float,
) -> dict[str, str]:
    blocks = sorted(set(blocks))
    rng.shuffle(blocks)
    count = len(blocks)
    if count < 3:
        raise ValueError(
            "At least 3 independent time blocks are required. Record longer or "
            "additional videos, or reduce --block-seconds."
        )

    test_ratio = 1.0 - train_ratio - val_ratio
    n_val = max(1, int(round(count * val_ratio)))
    n_test = max(1, int(round(count * test_ratio)))
    if n_val + n_test >= count:
        n_val = 1
        n_test = 1
    n_train = count - n_val - n_test

    assignment: dict[str, str] = {}
    for block in blocks[:n_train]:
        assignment[block] = "train"
    for block in blocks[n_train : n_train + n_val]:
        assignment[block] = "val"
    for block in blocks[n_train + n_val :]:
        assignment[block] = "test"
    return assignment


def main() -> None:
    args = parse_args()
    if not 0.0 < args.train_ratio < 1.0:
        raise SystemExit("--train-ratio must be between 0 and 1")
    if not 0.0 < args.val_ratio < 1.0:
        raise SystemExit("--val-ratio must be between 0 and 1")
    if args.train_ratio + args.val_ratio >= 1.0:
        raise SystemExit("train-ratio + val-ratio must be < 1")
    if args.block_seconds <= 0:
        raise SystemExit("--block-seconds must be > 0")

    source = args.source.resolve()
    output = args.output.resolve()
    labelimg_classes = source / "classes.txt"
    if labelimg_classes.exists():
        actual_classes = tuple(
            line.strip()
            for line in labelimg_classes.read_text(encoding="utf-8").splitlines()
            if line.strip()
        )
        if actual_classes != CLASS_NAMES:
            raise SystemExit(
                "LabelImg classes.txt order is wrong. Expected "
                f"{CLASS_NAMES}, got {actual_classes}."
            )
    images = sorted(
        path
        for path in source.iterdir()
        if path.is_file() and path.suffix.lower() in IMAGE_EXTENSIONS
    )
    if not images:
        raise SystemExit(f"No images found in {source}")

    block_ms = int(round(args.block_seconds * 1000.0))
    samples: list[Sample] = []
    object_counts: Counter[int] = Counter()
    errors: list[str] = []
    for image in images:
        try:
            sample = sample_from_image(image, block_ms)
            object_counts.update(parse_label(sample.label))
            samples.append(sample)
        except ValueError as error:
            errors.append(str(error))
    if errors:
        print("\n".join(f"[ERROR] {error}" for error in errors[:100]))
        raise SystemExit(f"Dataset has {len(errors)} annotation error(s)")

    blocks_by_condition: dict[str, list[str]] = defaultdict(list)
    for sample in samples:
        blocks_by_condition[sample.condition].append(sample.block)

    assignment: dict[str, str] = {}
    for index, (condition, blocks) in enumerate(sorted(blocks_by_condition.items())):
        condition_rng = random.Random(args.seed + index * 1009)
        condition_assignment = allocate_blocks(
            blocks,
            condition_rng,
            args.train_ratio,
            args.val_ratio,
        )
        assignment.update(condition_assignment)
        summary = Counter(condition_assignment.values())
        print(f"[SPLIT] {condition}: blocks={dict(summary)}")

    if output.exists():
        existing = [path for path in output.iterdir() if path.name != ".gitkeep"]
        if existing and not args.force:
            raise SystemExit(
                f"{output} is not empty. Re-run with --force to rebuild it."
            )
        if args.force:
            shutil.rmtree(output)

    for split in ("train", "val", "test"):
        (output / "images" / split).mkdir(parents=True, exist_ok=True)
        (output / "labels" / split).mkdir(parents=True, exist_ok=True)

    split_counts: Counter[str] = Counter()
    for sample in samples:
        split = assignment[sample.block]
        shutil.copy2(sample.image, output / "images" / split / sample.image.name)
        shutil.copy2(sample.label, output / "labels" / split / sample.label.name)
        split_counts[split] += 1

    print(f"[DONE] Images: {dict(split_counts)}")
    print(
        "[DONE] Objects: "
        + ", ".join(
            f"{CLASS_NAMES[class_id]}={object_counts[class_id]}"
            for class_id in range(len(CLASS_NAMES))
        )
    )
    if object_counts[1] < 300:
        print(
            "[WARN] Fewer than 300 steel_ball boxes. This is only suitable for "
            "a first pipeline check, not a robust competition model."
        )


if __name__ == "__main__":
    main()
