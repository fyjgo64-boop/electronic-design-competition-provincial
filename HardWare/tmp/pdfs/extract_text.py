from __future__ import annotations

import json
import sys
from pathlib import Path

import pdfplumber


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit("usage: extract_text.py PDF_DIR OUTPUT_DIR")

    pdf_dir = Path(sys.argv[1])
    output_dir = Path(sys.argv[2])
    output_dir.mkdir(parents=True, exist_ok=True)

    summary: list[dict[str, object]] = []
    for pdf_path in sorted(pdf_dir.glob("*.pdf")):
        pages: list[str] = []
        with pdfplumber.open(pdf_path) as pdf:
            for page_number, page in enumerate(pdf.pages, start=1):
                text = page.extract_text(x_tolerance=2, y_tolerance=2) or ""
                pages.append(f"===== PAGE {page_number} =====\n{text}")
            summary.append(
                {
                    "file": pdf_path.name,
                    "pages": len(pdf.pages),
                    "characters": sum(len(page) for page in pages),
                }
            )

        output_path = output_dir / f"{pdf_path.stem}.txt"
        output_path.write_text("\n\n".join(pages), encoding="utf-8")

    print(json.dumps(summary, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
