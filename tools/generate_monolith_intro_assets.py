#!/usr/bin/env python3
"""Generate lean AAA Monolith Architect v3 intro assets into port/fabersuite/art/."""

from __future__ import annotations

import colorsys
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
ART_SRC = Path(r"C:\Users\LeviB\.gemini\antigravity\brain\3cd60102-c41e-47cd-b49b-29f15f72ad3e")
OUT_DIR = ROOT / "port" / "fabersuite" / "art"

BG_SRC = ART_SRC / "monolith_bg_aaa_v2_1797991125339.jpg"
CYAN_SRC = ART_SRC / "orb_cyan_aaa_1797991104122.jpg"
GOLD_SRC = ART_SRC / "orb_gold_aaa_1797991104629.jpg"
ICON_SRC = ROOT / "port" / "assets" / "icon" / "opence-icon-render.png"
FONT_BOLD = ROOT / "port" / "assets" / "fonts" / "Overpass-900.ttf"
FONT_MED = ROOT / "port" / "assets" / "fonts" / "Overpass-750.ttf"


def clean_orb(src_path: Path, size: int = 256, hue_shift: float = 0.0, sat_mul: float = 1.0) -> Image.Image:
    im = Image.open(src_path).convert("RGB").resize((size, size), Image.Resampling.LANCZOS)
    px = im.load()
    cx = cy = (size - 1) * 0.5
    max_r = size * 0.46
    for y in range(size):
        for x in range(size):
            r, g, b = px[x, y]
            d = math.hypot(x - cx, y - cy) / max_r
            if d >= 1.0:
                px[x, y] = (0, 0, 0)
                continue
            rad_mul = 1.0 if d < 0.72 else max(0.0, 1.0 - (d - 0.72) / 0.28)
            rad_mul = rad_mul * rad_mul * (3.0 - 2.0 * rad_mul)
            lum = max(r, g, b)
            if lum <= 8:
                px[x, y] = (0, 0, 0)
                continue
            floor_mul = min(1.0, (lum - 8) / 14.0)
            m = rad_mul * floor_mul
            if hue_shift != 0.0 or sat_mul != 1.0:
                h, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
                h = (h + hue_shift) % 1.0
                s = min(1.0, s * sat_mul)
                rr, gg, bb = colorsys.hsv_to_rgb(h, s, v)
                px[x, y] = (int(rr * 255 * m), int(gg * 255 * m), int(bb * 255 * m))
            else:
                px[x, y] = (int(r * m), int(g * m), int(b * m))
    return im


def clean_icon(src_path: Path, size: int = 512) -> Image.Image:
    im = Image.open(src_path).convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
    px = im.load()
    for y in range(size):
        for x in range(size):
            r, g, b, a = px[x, y]
            if a < 18:
                px[x, y] = (0, 0, 0, 0)
            elif a < 90:
                bright = max(r, g, b)
                if bright < 65:
                    na = int(a * (bright / 65.0) * 0.45)
                    px[x, y] = (r, g, b, na)
    return im


def sample_gradient(stops: list[tuple[float, tuple[int, int, int]]], u: float) -> tuple[int, int, int]:
    u = max(0.0, min(1.0, u))
    for i in range(len(stops) - 1):
        t0, c0 = stops[i]
        t1, c1 = stops[i + 1]
        if u <= t1:
            f = 0.0 if t1 <= t0 else (u - t0) / (t1 - t0)
            return (
                int(c0[0] + (c1[0] - c0[0]) * f),
                int(c0[1] + (c1[1] - c0[1]) * f),
                int(c0[2] + (c1[2] - c0[2]) * f),
            )
    return stops[-1][1]


def make_vgrad_rgba(w: int, h: int, y0: int, y1: int, stops: list[tuple[float, tuple[int, int, int]]]) -> Image.Image:
    col = Image.new("RGBA", (1, h), (0, 0, 0, 0))
    span = max(1, y1 - y0)
    for y in range(h):
        u = (y - y0) / span
        r, g, b = sample_gradient(stops, u)
        col.putpixel((0, y), (r, g, b, 255))
    return col.resize((w, h), Image.Resampling.NEAREST)


def make_hgrad_rgba(w: int, h: int, x0: int, x1: int, stops: list[tuple[float, tuple[int, int, int]]]) -> Image.Image:
    row = Image.new("RGBA", (w, 1), (0, 0, 0, 0))
    span = max(1, x1 - x0)
    for x in range(w):
        u = (x - x0) / span
        r, g, b = sample_gradient(stops, u)
        row.putpixel((x, 0), (r, g, b, 255))
    return row.resize((w, h), Image.Resampling.NEAREST)


def letter_polys(ch: str, x: float, y: float, h: float, w: float) -> tuple[list[tuple[float, float]], list[list[tuple[float, float]]]]:
    """Exact 45-degree chamfered letter geometry mirroring opence-icon-render.png's F."""
    t = h * 0.235
    c = h * 0.145
    mid_y = y + h * 0.41
    mt = t * 0.86

    if ch == "F":
        outer = [
            (x + c * 1.35, y), (x + w, y), (x + w - c * 0.85, y + t),
            (x + t, y + t), (x + t, mid_y), (x + w * 0.82, mid_y),
            (x + w * 0.70, mid_y + mt), (x + t, mid_y + mt),
            (x + t, y + h - c * 0.45), (x, y + h), (x, y + c * 1.35),
        ]
        return outer, []
    if ch == "A":
        bar_y = y + h * 0.54
        dx_top = w * 0.26
        outer = [
            (x + dx_top, y), (x + w - dx_top, y), (x + w, y + h),
            (x + w - t * 1.05, y + h), (x + w - t * 1.35, bar_y + mt),
            (x + t * 1.35, bar_y + mt), (x + t * 1.05, y + h), (x, y + h),
        ]
        hole = [
            (x + w * 0.34, bar_y), (x + w * 0.66, bar_y),
            (x + w * 0.58, y + t * 1.02), (x + w * 0.42, y + t * 1.02),
        ]
        return outer, [hole]
    if ch == "B":
        notch = c * 0.65
        outer = [
            (x, y), (x + w - c, y), (x + w, y + c),
            (x + w, mid_y + mt * 0.15 - notch * 0.5),
            (x + w - notch, mid_y + mt * 0.5),
            (x + w, mid_y + mt * 0.85 + notch * 0.5),
            (x + w, y + h - c), (x + w - c, y + h), (x, y + h),
        ]
        h1 = [
            (x + t, y + t * 0.86), (x + t, mid_y + mt * 0.06),
            (x + w - t * 0.92, mid_y + mt * 0.06), (x + w - t * 0.92, y + t * 0.86),
        ]
        h2 = [
            (x + t, mid_y + mt * 0.94), (x + t, y + h - t * 0.86),
            (x + w - t * 0.92, y + h - t * 0.86), (x + w - t * 0.92, mid_y + mt * 0.94),
        ]
        return outer, [h1, h2]
    if ch == "E":
        outer = [
            (x + c * 1.15, y), (x + w, y), (x + w - c * 0.8, y + t),
            (x + t, y + t), (x + t, mid_y), (x + w * 0.84, mid_y),
            (x + w * 0.72, mid_y + mt), (x + t, mid_y + mt), (x + t, y + h - t),
            (x + w - c * 0.8, y + h - t), (x + w, y + h), (x + c * 1.15, y + h),
            (x, y + h - c * 1.15), (x, y + c * 1.15),
        ]
        return outer, []
    # 'R'
    outer = [
        (x, y), (x + w - c, y), (x + w, y + c),
        (x + w, mid_y + mt * 0.5 - c * 0.25),
        (x + w - c * 0.85, mid_y + mt * 0.95),
        (x + w * 0.68, mid_y + mt * 0.95), (x + w, y + h),
        (x + w - t * 1.12, y + h), (x + w * 0.44, mid_y + mt * 0.95),
        (x + t, mid_y + mt * 0.95), (x + t, y + h), (x, y + h),
    ]
    hole = [
        (x + t, y + t * 0.86), (x + t, mid_y + mt * 0.12),
        (x + w - t * 0.95, mid_y + mt * 0.12), (x + w - t * 0.95, y + t * 0.86),
    ]
    return outer, [hole]


def make_pure_glow_layer(sw: int, sh: int, mask_l: Image.Image, rgb: tuple[int, int, int], radius: float, strength: float = 1.0) -> Image.Image:
    """Blur alpha mask alone so outer glow stays pure luminous color with zero dark RGB bleed."""
    blurred = mask_l.filter(ImageFilter.GaussianBlur(radius=radius))
    if strength != 1.0:
        blurred = blurred.point(lambda a: min(255, int(a * strength)))
    layer = Image.new("RGBA", (sw, sh), (rgb[0], rgb[1], rgb[2], 0))
    layer.putalpha(blurred)
    return layer


def build_wordmark_png(out_path: Path) -> None:
    """Render approved Style A stacked FABER / right-aligned 75%-height LIVE at 2x -> 1280x420 RGBA."""
    SW, SH = 2560, 840
    canvas = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))

    # Match v3 proportions: height ~244px at 2x (122px * 2 * 1.75 scale inside 1280x420)
    # Use clean horizontal margins so cyan glow never clips.
    faber_h = 310.0
    specs = [("F", 0.86), ("A", 0.94), ("B", 0.88), ("E", 0.82), ("R", 0.90)]
    gap = faber_h * 0.16
    total_f = sum(faber_h * frac for _, frac in specs) + gap * (len(specs) - 1)

    word_x = (SW - total_f) * 0.5
    word_right = word_x + total_f
    faber_top = 128.0
    faber_bot = faber_top + faber_h

    # Build FABER fill mask + stroke mask
    mask_fill = Image.new("L", (SW, SH), 0)
    d_fill = ImageDraw.Draw(mask_fill)
    mask_stroke = Image.new("L", (SW, SH), 0)
    d_stroke = ImageDraw.Draw(mask_stroke)

    cursor = word_x
    stroke_w = max(4, int(round(faber_h * 0.046)))
    inner_w = max(2, int(round(faber_h * 0.016)))
    mask_inner = Image.new("L", (SW, SH), 0)
    d_inner = ImageDraw.Draw(mask_inner)

    for ch, frac in specs:
        lw = faber_h * frac
        outer, holes = letter_polys(ch, cursor, faber_top, faber_h, lw)
        d_fill.polygon(outer, fill=255)
        for hpoly in holes:
            d_fill.polygon(hpoly, fill=0)
        d_stroke.line(outer + [outer[0]], fill=255, width=stroke_w, joint="curve")
        for hpoly in holes:
            d_stroke.line(hpoly + [hpoly[0]], fill=255, width=max(2, stroke_w - 2), joint="curve")
        d_inner.line(outer + [outer[0]], fill=255, width=inner_w, joint="curve")
        for hpoly in holes:
            d_inner.line(hpoly + [hpoly[0]], fill=255, width=inner_w, joint="curve")
        cursor += lw + gap

    # Pure luminous electric cyan outer glow (no dark RGB bleed!)
    canvas = Image.alpha_composite(canvas, make_pure_glow_layer(SW, SH, mask_stroke, (56, 217, 255), 34, 0.90))
    canvas = Image.alpha_composite(canvas, make_pure_glow_layer(SW, SH, mask_stroke, (82, 228, 255), 14, 0.95))

    # Sharp cyan rim outline
    rim = Image.new("RGBA", (SW, SH), (82, 228, 255, 0))
    rim.putalpha(mask_stroke)
    canvas = Image.alpha_composite(canvas, rim)

    # 6-stop brushed gunmetal-chrome metallic gradient fill
    chrome_stops = [
        (0.00, (240, 247, 254)),
        (0.28, (194, 213, 230)),
        (0.48, (99, 121, 144)),
        (0.54, (59, 78, 99)),
        (0.76, (144, 169, 192)),
        (1.00, (220, 235, 250)),
    ]
    metal_grad = make_vgrad_rgba(SW, SH, int(faber_top), int(faber_bot), chrome_stops)
    metal_layer = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
    metal_layer.paste(metal_grad, (0, 0), mask_fill)
    canvas = Image.alpha_composite(canvas, metal_layer)

    # Subtle crisp white specular edge highlight
    spec_edge = Image.new("RGBA", (SW, SH), (255, 255, 255, 0))
    spec_edge.putalpha(mask_inner.point(lambda a: int(a * 0.43)))
    canvas = Image.alpha_composite(canvas, spec_edge)

    # LIVE positioned directly below FABER, right-justified flush with right edge of R, at 75% height
    live_px = int(round(faber_h * 0.96 * 0.75 * 0.88))
    live_font = ImageFont.truetype(str(FONT_BOLD), live_px)
    live_chars = list("LIVE")
    live_gap = int(round(live_px * 0.24))
    tmp_draw = ImageDraw.Draw(Image.new("L", (10, 10), 0))
    char_boxes = [tmp_draw.textbbox((0, 0), ch, font=live_font) for ch in live_chars]
    char_ws = [b[2] - b[0] for b in char_boxes]
    live_total_w = sum(char_ws) + live_gap * (len(live_chars) - 1)
    live_h = max(b[3] - b[1] for b in char_boxes)
    live_top_offset = min(b[1] for b in char_boxes)

    live_start_x = word_right - live_total_w
    live_y_top = faber_bot + 44.0
    live_center_y = live_y_top + live_h * 0.5

    live_mask = Image.new("L", (SW, SH), 0)
    d_live = ImageDraw.Draw(live_mask)
    lx = live_start_x
    for ch, b, cw in zip(live_chars, char_boxes, char_ws):
        d_live.text((lx - b[0], live_y_top - live_top_offset), ch, font=live_font, fill=255)
        lx += cw + live_gap

    # Pure luminous cyan glow behind LIVE
    canvas = Image.alpha_composite(canvas, make_pure_glow_layer(SW, SH, live_mask, (56, 217, 255), 28, 0.92))
    canvas = Image.alpha_composite(canvas, make_pure_glow_layer(SW, SH, live_mask, (126, 240, 255), 10, 0.88))

    # Ice-cyan -> electric-blue horizontal gradient fill for LIVE
    live_grad = make_hgrad_rgba(
        SW, SH, int(live_start_x), int(word_right),
        [(0.0, (174, 245, 255)), (0.55, (56, 217, 255)), (1.0, (14, 165, 233))],
    )
    live_layer = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
    live_layer.paste(live_grad, (0, 0), live_mask)
    canvas = Image.alpha_composite(canvas, live_layer)

    # Forerunner hairline rule + diamond node anchoring left edge of FABER to LIVE
    bar_end_x = live_start_x - 58.0
    if bar_end_x > word_x + 80.0:
        bar_h = 6
        bar_y0 = int(round(live_center_y - bar_h * 0.5))
        bar_mask = Image.new("L", (SW, SH), 0)
        d_bm = ImageDraw.Draw(bar_mask)
        # Tapered alpha bar from word_x -> bar_end_x
        bspan = max(1.0, bar_end_x - word_x)
        for x in range(int(word_x), int(bar_end_x) + 1):
            t = (x - word_x) / bspan
            a = int(255 * (0.12 + 0.88 * t))
            d_bm.line((x, bar_y0, x, bar_y0 + bar_h), fill=a)
        rad = 13.0
        diamond = [
            (bar_end_x, live_center_y - rad),
            (bar_end_x + rad, live_center_y),
            (bar_end_x, live_center_y + rad),
            (bar_end_x - rad, live_center_y),
        ]
        d_bm.polygon(diamond, fill=255)
        canvas = Image.alpha_composite(canvas, make_pure_glow_layer(SW, SH, bar_mask, (56, 217, 255), 11, 0.90))
        bar_layer = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
        bar_grad = make_hgrad_rgba(
            SW, SH, int(word_x), int(bar_end_x + rad),
            [(0.0, (56, 217, 255)), (0.6, (138, 180, 210)), (1.0, (166, 242, 255))],
        )
        bar_layer.paste(bar_grad, (0, 0), bar_mask)
        canvas = Image.alpha_composite(canvas, bar_layer)

    # Right-justified suite caption below LIVE
    cap_text = "FABERCE   •   SPV3   •   OPENFORGE   •   STUBBS"
    cap_font = ImageFont.truetype(str(FONT_MED), 44)
    cap_mask = Image.new("L", (SW, SH), 0)
    d_cap = ImageDraw.Draw(cap_mask)
    cb = d_cap.textbbox((0, 0), cap_text, font=cap_font)
    cw_cap = cb[2] - cb[0]
    cap_y = live_y_top + live_h + 52.0
    d_cap.text((word_right - cw_cap - cb[0], cap_y - cb[1]), cap_text, font=cap_font, fill=205)
    cap_layer = Image.new("RGBA", (SW, SH), (190, 228, 248, 0))
    cap_layer.putalpha(cap_mask)
    canvas = Image.alpha_composite(canvas, cap_layer)

    out = canvas.resize((1280, 420), Image.Resampling.LANCZOS)
    out.save(out_path, format="PNG", optimize=True)


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for src in (BG_SRC, CYAN_SRC, GOLD_SRC, ICON_SRC, FONT_BOLD, FONT_MED):
        if not src.is_file():
            raise SystemExit(f"Missing required source asset: {src}")

    bg = Image.open(BG_SRC).convert("RGB").resize((1920, 1080), Image.Resampling.LANCZOS)
    bg.save(OUT_DIR / "intro_monolith_bg.jpg", format="JPEG", quality=92, optimize=True)

    icon = clean_icon(ICON_SRC, 512)
    icon.save(OUT_DIR / "intro_icon.png", format="PNG", optimize=True)

    clean_orb(CYAN_SRC, 256, hue_shift=0.0, sat_mul=1.0).save(OUT_DIR / "intro_orb_cyan.png", format="PNG", optimize=True)
    clean_orb(CYAN_SRC, 256, hue_shift=0.085, sat_mul=1.18).save(OUT_DIR / "intro_orb_sapphire.png", format="PNG", optimize=True)
    clean_orb(CYAN_SRC, 256, hue_shift=-0.095, sat_mul=1.12).save(OUT_DIR / "intro_orb_teal.png", format="PNG", optimize=True)
    clean_orb(GOLD_SRC, 256, hue_shift=0.0, sat_mul=1.0).save(OUT_DIR / "intro_orb_gold.png", format="PNG", optimize=True)

    build_wordmark_png(OUT_DIR / "intro_wordmark.png")

    for name in (
        "intro_monolith_bg.jpg",
        "intro_icon.png",
        "intro_orb_cyan.png",
        "intro_orb_sapphire.png",
        "intro_orb_teal.png",
        "intro_orb_gold.png",
        "intro_wordmark.png",
    ):
        p = OUT_DIR / name
        print(f"{name}: {p.stat().st_size:,} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
