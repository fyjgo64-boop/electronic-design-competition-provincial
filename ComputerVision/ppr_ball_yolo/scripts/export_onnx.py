#!/usr/bin/env python3
"""Export best.pt to the static 640x480 ONNX expected by MaixCAM2."""

from __future__ import annotations

import argparse
import shutil
from pathlib import Path

import onnx
from ultralytics import YOLO


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--weights", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--name", default="ppr_ball_yolo11n.onnx")
    return parser.parse_args()


def dimension_value(dimension: onnx.TensorShapeProto.Dimension) -> object:
    if dimension.HasField("dim_value"):
        return dimension.dim_value
    if dimension.HasField("dim_param"):
        return dimension.dim_param
    return "?"


def main() -> None:
    args = parse_args()
    weights = args.weights.resolve()
    output_dir = args.output.resolve()
    if not weights.exists():
        raise SystemExit(f"Weights not found: {weights}")
    output_dir.mkdir(parents=True, exist_ok=True)

    model = YOLO(str(weights))
    exported = Path(
        model.export(
            format="onnx",
            imgsz=(480, 640),  # Ultralytics order is height, width.
            opset=17,
            simplify=True,
            dynamic=False,
            batch=1,
        )
    ).resolve()

    destination = output_dir / args.name
    if exported != destination:
        shutil.copy2(exported, destination)

    graph = onnx.load(str(destination))
    onnx.checker.check_model(graph)
    input_info = graph.graph.input[0]
    shape = [dimension_value(d) for d in input_info.type.tensor_type.shape.dim]
    print(f"[OK] ONNX: {destination}")
    print(f"[OK] input={input_info.name}, shape={shape}")
    print(f"[INFO] graph outputs={[item.name for item in graph.graph.output]}")
    if shape != [1, 3, 480, 640]:
        raise SystemExit(
            "Unexpected input shape. Expected static [1, 3, 480, 640]."
        )


if __name__ == "__main__":
    main()
