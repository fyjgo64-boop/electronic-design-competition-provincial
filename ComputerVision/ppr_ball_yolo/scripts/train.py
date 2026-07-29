#!/usr/bin/env python3
"""Train the two-class YOLO11n detector on an RTX laptop GPU."""

from __future__ import annotations

import argparse
from pathlib import Path

import yaml
from ultralytics import YOLO


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", type=Path, default=None)
    parser.add_argument("--model", default="yolo11n.pt")
    parser.add_argument("--epochs", type=int, default=160)
    parser.add_argument("--batch", type=int, default=16)
    parser.add_argument("--device", default="0")
    parser.add_argument("--workers", type=int, default=8)
    parser.add_argument("--name", default="ppr_ball_yolo11n")
    parser.add_argument("--resume", action="store_true")
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    project_root = Path(__file__).resolve().parents[1]
    data_yaml = (
        args.data.resolve()
        if args.data is not None
        else project_root / "configs" / "dataset.yaml"
    )
    runs_dir = project_root / "runs"

    if not data_yaml.exists():
        raise SystemExit(f"Dataset config not found: {data_yaml}")

    # Ultralytics normally resolves a relative `path` through its global datasets
    # directory. Resolve it here against this YAML file instead, then write a
    # generated absolute config so the project works from any current directory.
    dataset_config = yaml.safe_load(data_yaml.read_text(encoding="utf-8"))
    dataset_root = Path(dataset_config["path"])
    if not dataset_root.is_absolute():
        dataset_root = (data_yaml.parent / dataset_root).resolve()
    dataset_config["path"] = dataset_root.as_posix()
    runtime_yaml = project_root / "artifacts" / "_runtime_dataset.yaml"
    runtime_yaml.parent.mkdir(parents=True, exist_ok=True)
    runtime_yaml.write_text(
        yaml.safe_dump(
            dataset_config,
            allow_unicode=True,
            sort_keys=False,
        ),
        encoding="utf-8",
    )

    model = YOLO(args.model)
    model.train(
        data=str(runtime_yaml),
        imgsz=640,
        epochs=args.epochs,
        batch=args.batch,
        device=args.device,
        workers=args.workers,
        project=str(runs_dir),
        name=args.name,
        exist_ok=False,
        resume=args.resume,
        seed=2026,
        deterministic=True,
        patience=35,
        cache="disk",
        amp=True,
        plots=True,
        close_mosaic=20,
        # Conservative geometry augmentation: the real groove remains horizontal.
        degrees=3.0,
        translate=0.05,
        scale=0.20,
        shear=0.0,
        perspective=0.0002,
        flipud=0.0,
        fliplr=0.5,
        # Exposure and color variation are useful for bright/dark deployment.
        hsv_h=0.01,
        hsv_s=0.35,
        hsv_v=0.35,
        mosaic=0.60,
        mixup=0.0,
    )


if __name__ == "__main__":
    main()
