from __future__ import annotations

import re
import sys
from collections import defaultdict
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


PAGE_RE = re.compile(r"^(.*)-(\d+)\.png$")


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit("usage: make_contact_sheets.py RENDERED_DIR OUTPUT_DIR")

    rendered_dir = Path(sys.argv[1])
    output_dir = Path(sys.argv[2])
    output_dir.mkdir(parents=True, exist_ok=True)

    groups: dict[str, list[tuple[int, Path]]] = defaultdict(list)
    for image_path in rendered_dir.glob("*.png"):
        match = PAGE_RE.match(image_path.name)
        if match:
            groups[match.group(1)].append((int(match.group(2)), image_path))

    font_path = Path(r"C:\Windows\Fonts\msyh.ttc")
    font = ImageFont.truetype(str(font_path), 24) if font_path.exists() else ImageFont.load_default()

    thumb_width = 620
    margin = 24
    title_height = 64
    for name, page_paths in sorted(groups.items()):
        pages: list[tuple[int, Image.Image]] = []
        for page_number, page_path in sorted(page_paths):
            image = Image.open(page_path).convert("RGB")
            height = round(image.height * thumb_width / image.width)
            pages.append((page_number, image.resize((thumb_width, height))))

        columns = 2
        rows = (len(pages) + columns - 1) // columns
        cell_height = max(image.height for _, image in pages) + 42
        sheet = Image.new(
            "RGB",
            (
                columns * thumb_width + (columns + 1) * margin,
                title_height + rows * cell_height + (rows + 1) * margin,
            ),
            "white",
        )
        draw = ImageDraw.Draw(sheet)
        draw.text((margin, 18), name, fill="black", font=font)

        for index, (page_number, image) in enumerate(pages):
            row, column = divmod(index, columns)
            x = margin + column * (thumb_width + margin)
            y = title_height + margin + row * (cell_height + margin)
            draw.text((x, y), f"第 {page_number} 页", fill="black", font=font)
            sheet.paste(image, (x, y + 36))

        sheet.save(output_dir / f"{name}.jpg", quality=88, optimize=True)


if __name__ == "__main__":
    main()
