from __future__ import annotations

from pathlib import Path

from reportlab.lib.colors import HexColor, black, grey, white
from reportlab.lib.pagesizes import A4, landscape
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas


PAGE_WIDTH, PAGE_HEIGHT = landscape(A4)
TEMPLATE_LENGTH_MM = 250.0
GROOVE_WIDTH_MM = 13.0
STRIP_WIDTHS_MM = (3.5, 4.0, 5.0)


def draw_centered_text(
    pdf: canvas.Canvas,
    text: str,
    x: float,
    y: float,
    font: str,
    size: float,
    color=black,
) -> None:
    pdf.setFillColor(color)
    pdf.setFont(font, size)
    pdf.drawCentredString(x, y, text)


def draw_scale(
    pdf: canvas.Canvas,
    x0: float,
    edge_y: float,
    direction: int,
    strip_width_mm: float,
    label_font: str,
) -> None:
    """Draw a true-size 1 mm scale inside one narrow PPR edge strip."""
    major_tick_mm = min(2.2, strip_width_mm * 0.52)
    medium_tick_mm = min(1.45, strip_width_mm * 0.36)
    minor_tick_mm = min(0.85, strip_width_mm * 0.22)

    pdf.setStrokeColor(black)
    pdf.setFillColor(black)
    for index_mm in range(int(TEMPLATE_LENGTH_MM) + 1):
        relative_mm = index_mm - TEMPLATE_LENGTH_MM / 2
        if relative_mm % 10 == 0:
            tick_mm = major_tick_mm
            line_width = 0.48
        elif relative_mm % 5 == 0:
            tick_mm = medium_tick_mm
            line_width = 0.36
        else:
            tick_mm = minor_tick_mm
            line_width = 0.24

        x = x0 + index_mm * mm
        pdf.setLineWidth(line_width)
        pdf.line(x, edge_y, x, edge_y + direction * tick_mm * mm)

        if relative_mm % 10 == 0:
            label = f"{int(relative_mm / 10)}"
            if direction > 0:
                label_y = edge_y + (strip_width_mm - 1.25) * mm
            else:
                label_y = edge_y - (strip_width_mm - 0.45) * mm
            draw_centered_text(pdf, label, x, label_y, label_font, 4.2)


def draw_dimension_arrow(
    pdf: canvas.Canvas,
    x: float,
    y0: float,
    y1: float,
    label: str,
    font: str,
) -> None:
    pdf.setStrokeColor(grey)
    pdf.setFillColor(HexColor("#444444"))
    pdf.setLineWidth(0.35)
    pdf.line(x, y0, x, y1)
    pdf.line(x - 1.4 * mm, y0, x + 1.4 * mm, y0)
    pdf.line(x - 1.4 * mm, y1, x + 1.4 * mm, y1)
    pdf.setFont(font, 6.2)
    pdf.drawString(x + 2.2 * mm, (y0 + y1) / 2 - 1.0 * mm, label)


def draw_template(
    pdf: canvas.Canvas,
    x0: float,
    center_y: float,
    strip_width_mm: float,
    font: str,
) -> None:
    total_height_mm = 2 * strip_width_mm + GROOVE_WIDTH_MM
    x1 = x0 + TEMPLATE_LENGTH_MM * mm
    y0 = center_y - total_height_mm * mm / 2
    y1 = center_y + total_height_mm * mm / 2
    groove_y0 = center_y - GROOVE_WIDTH_MM * mm / 2
    groove_y1 = center_y + GROOVE_WIDTH_MM * mm / 2
    center_x = (x0 + x1) / 2

    # The blue bands are the two usable strips on the PPR cut edges.
    pdf.setFillColor(HexColor("#EDF5FF"))
    pdf.rect(x0, y0, TEMPLATE_LENGTH_MM * mm, strip_width_mm * mm, fill=1, stroke=0)
    pdf.rect(x0, groove_y1, TEMPLATE_LENGTH_MM * mm, strip_width_mm * mm, fill=1, stroke=0)

    pdf.setStrokeColor(black)
    pdf.setLineWidth(0.65)
    pdf.rect(x0, y0, TEMPLATE_LENGTH_MM * mm, total_height_mm * mm, fill=0, stroke=1)

    # Cut lines separate the printable strips from the 13 mm groove gap.
    pdf.setStrokeColor(HexColor("#CC3366"))
    pdf.setLineWidth(0.55)
    pdf.setDash(3, 1.5)
    pdf.line(x0, groove_y0, x1, groove_y0)
    pdf.line(x0, groove_y1, x1, groove_y1)
    pdf.setDash()

    draw_scale(pdf, x0, y0, 1, strip_width_mm, font)
    draw_scale(pdf, x0, y1, -1, strip_width_mm, font)

    # Zero reference line.
    pdf.setStrokeColor(HexColor("#0057B8"))
    pdf.setLineWidth(0.75)
    pdf.line(center_x, y0, center_x, y1)
    pdf.setFillColor(HexColor("#0057B8"))
    pdf.circle(center_x, center_y, 0.8 * mm, fill=0, stroke=1)
    draw_centered_text(
        pdf,
        "O",
        center_x + 3.0 * mm,
        center_y - 1.3 * mm,
        font,
        6.2,
        HexColor("#0057B8"),
    )

    # Labels live in the groove gap and are removed when the two bands are cut out.
    draw_centered_text(
        pdf,
        f"刻度带宽 {strip_width_mm:.1f} mm  |  中间凹槽间隔 {GROOVE_WIDTH_MM:.0f} mm",
        center_x,
        center_y - 1.2 * mm,
        font,
        7.0,
        HexColor("#8B1647"),
    )
    pdf.setFont(font, 6.0)
    pdf.setFillColor(HexColor("#555555"))
    pdf.drawString(x0, y1 + 2.5 * mm, f"方案：{strip_width_mm:.1f} mm")
    pdf.drawRightString(x1, y1 + 2.5 * mm, "实长 250 mm")

    draw_dimension_arrow(
        pdf,
        x1 + 3.2 * mm,
        y0,
        groove_y0,
        f"{strip_width_mm:.1f} mm",
        font,
    )


def draw_page(pdf: canvas.Canvas, font: str) -> None:
    pdf.setFillColor(white)
    pdf.rect(0, 0, PAGE_WIDTH, PAGE_HEIGHT, fill=1, stroke=0)

    draw_centered_text(
        pdf,
        "H题 PPR 刻度线 1:1 打印模板",
        PAGE_WIDTH / 2,
        PAGE_HEIGHT - 12 * mm,
        font,
        14,
    )
    draw_centered_text(
        pdf,
        "同页包含 3.5 / 4.0 / 5.0 mm 三种刻度带宽；打印请选择“实际大小/100%”，禁止缩放",
        PAGE_WIDTH / 2,
        PAGE_HEIGHT - 19 * mm,
        font,
        8.2,
        HexColor("#333333"),
    )

    x0 = 18 * mm
    centers_y = (157 * mm, 108 * mm, 57 * mm)
    for center_y, strip_width_mm in zip(centers_y, STRIP_WIDTHS_MM):
        draw_template(pdf, x0, center_y, strip_width_mm, font)

    # Print calibration tools.
    calibration_y = 10 * mm
    calibration_x = 24 * mm
    pdf.setStrokeColor(black)
    pdf.setLineWidth(0.65)
    pdf.rect(calibration_x, calibration_y, 10 * mm, 10 * mm, fill=0, stroke=1)
    pdf.setFillColor(black)
    pdf.setFont(font, 7.0)
    pdf.drawString(
        calibration_x + 13 * mm,
        calibration_y + 3.3 * mm,
        "校准方框：打印后应为 10 mm × 10 mm",
    )

    line_x0 = PAGE_WIDTH - 128 * mm
    line_y = calibration_y + 5 * mm
    pdf.line(line_x0, line_y, line_x0 + 100 * mm, line_y)
    pdf.line(line_x0, line_y - 2 * mm, line_x0, line_y + 2 * mm)
    pdf.line(line_x0 + 100 * mm, line_y - 2 * mm, line_x0 + 100 * mm, line_y + 2 * mm)
    draw_centered_text(
        pdf,
        "100 mm 校准线",
        line_x0 + 50 * mm,
        line_y + 3 * mm,
        font,
        7.0,
    )

    pdf.setFillColor(HexColor("#666666"))
    pdf.setFont(font, 6.5)
    pdf.drawRightString(PAGE_WIDTH - 9 * mm, 5 * mm, "A4 横向 | 第 1/1 页")
    pdf.showPage()


def main() -> None:
    repo_root = Path(__file__).resolve().parents[2]
    output_dir = repo_root / "output" / "pdf"
    output_dir.mkdir(parents=True, exist_ok=True)
    output_path = output_dir / "H题_PPR刻度线_A4_1比1打印.pdf"

    font_path = Path(r"C:\Windows\Fonts\simhei.ttf")
    pdfmetrics.registerFont(TTFont("SimHei", str(font_path)))

    pdf = canvas.Canvas(str(output_path), pagesize=landscape(A4), pageCompression=1)
    pdf.setTitle("H题 PPR刻度线 A4 1比1打印模板")
    pdf.setAuthor("Codex")
    pdf.setSubject("250 mm PPR摆杆，1 mm刻度，3.5/4.0/5.0 mm刻度带宽")

    draw_page(pdf, "SimHei")
    pdf.save()
    print(output_path)


if __name__ == "__main__":
    main()
