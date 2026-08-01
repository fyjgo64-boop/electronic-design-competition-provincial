from pathlib import Path
import re
import sys

import pdfplumber


KEYWORDS = (
    "MG513X",
    "MG513",
    "GMR",
    "编码器",
    "减速比",
    "线数",
    "脉冲",
    "PPR",
    "CPR",
)


def main() -> None:
    for raw_path in sys.argv[1:]:
        path = Path(raw_path)
        print(f"\n===== {path.name} =====")
        with pdfplumber.open(path) as pdf:
            print(f"PAGES={len(pdf.pages)}")
            for index, page in enumerate(pdf.pages, start=1):
                text = page.extract_text() or ""
                normalized = re.sub(r"\s+", " ", text)
                hits = [word for word in KEYWORDS if word.lower() in normalized.lower()]
                if hits:
                    print(f"\n--- PAGE {index} HITS={','.join(hits)} ---")
                    print(text[:12000])


if __name__ == "__main__":
    main()
