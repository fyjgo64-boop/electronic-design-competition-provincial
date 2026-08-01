from pathlib import Path

from pypdf import PdfReader


pdf_path = Path(
    r"E:\photo\PID\电子设计大赛校赛\电子设计大赛省赛"
    r"\HardWare\2026河北省电赛赛题\PDF\H题_车载平衡滚球运动控制系统.pdf"
)
reader = PdfReader(pdf_path)
print(f"PAGES={len(reader.pages)}")
for number, page in enumerate(reader.pages, start=1):
    print(f"\n===== PAGE {number} =====\n")
    print(page.extract_text() or "")
