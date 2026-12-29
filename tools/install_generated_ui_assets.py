#!/usr/bin/env python3
"""Slice & install real AI-generated UI image assets into port/fabersuite/ui/.

STRICTLY NO ImageDraw / procedural shape drawing: only crop, resize, color-key
alpha removal (from flat #000000 sprite sheets), tonal tinting, and PNG export.
"""

from __future__ import annotations

from collections import deque
from pathlib import Path
from typing import Tuple

from PIL import Image, ImageEnhance, ImageOps

ROOT = Path(__file__).resolve().parent.parent
UI_DIR = ROOT / "port" / "fabersuite" / "ui"
ART_DIR = ROOT / "port" / "fabersuite" / "art"
GEN_DIR = Path(r"C:\Users\LeviB\.gemini\antigravity\brain\d0dcd761-44c8-4ebc-848e-25c2e38b29a7")

BACKDROPS = {
    "classic_blades_dark": "v6_asset_bg_classic_dark_v2_1798513068797.jpg",
    "classic_blades_light": "v6_asset_bg_classic_light_1798513038684.jpg",
    "halo_ce": "v6_asset_bg_halo_ce_1798513047195.jpg",
    "halo_2": "v6_asset_bg_halo_2_1798513047164.jpg",
    "halo_3": "v6_asset_bg_halo3_twilight_1798513045625.jpg",
    "odst": "v6_asset_bg_odst_visr_1798513040290.jpg",
    "reach": "v6_asset_bg_reach_highlands_1798513048878.jpg",
}

AVATAR_SRC = "v6_asset_spartan_avatar_1798513157038.jpg"
RANK_SHEET = "v6_asset_rank_emblems_sheet_1798513163034.jpg"
H2_SHEET = "v6_asset_h2_skill_badges_1798513588318.jpg"
ACH_SHEET = "v6_asset_achievement_icons_1798513365315.jpg"
SPINE_SHEET = "v6_asset_blade_spines_sheet_1798513494187.jpg"


def flood_black_alpha(im: Image.Image, thresh: int = 20, soft: int = 24) -> Image.Image:
    """Remove connected exterior #000000 background cleanly while preserving dark interiors."""
    rgba = im.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()
    visited = [[False] * w for _ in range(h)]
    q: deque[Tuple[int, int]] = deque()

    def is_bg(r: int, g: int, b: int) -> bool:
        return max(r, g, b) <= thresh

    for x in range(w):
        for y in (0, h - 1):
            r, g, b, _ = px[x, y]
            if is_bg(r, g, b) and not visited[y][x]:
                visited[y][x] = True
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            r, g, b, _ = px[x, y]
            if is_bg(r, g, b) and not visited[y][x]:
                visited[y][x] = True
                q.append((x, y))

    while q:
        x, y = q.popleft()
        px[x, y] = (0, 0, 0, 0)
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not visited[ny][nx]:
                r, g, b, _ = px[nx, ny]
                if is_bg(r, g, b):
                    visited[ny][nx] = True
                    q.append((nx, ny))

    # Feather 1-2px outer anti-aliased fringe pixels adjacent to transparent background
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            near_bg = (
                px[x - 1, y][3] == 0
                or px[x + 1, y][3] == 0
                or px[x, y - 1][3] == 0
                or px[x, y + 1][3] == 0
            )
            if near_bg:
                mx = max(r, g, b)
                if mx < thresh + soft:
                    na = max(0, min(255, int((mx - thresh) * 255 / max(1, soft))))
                    px[x, y] = (r, g, b, na)
    return rgba


def trim_and_fit(im: Image.Image, size: int, pad: int = 4) -> Image.Image:
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)
    w, h = im.size
    inner = max(8, size - pad * 2)
    scale = inner / float(max(w, h))
    nw, nh = max(1, int(w * scale)), max(1, int(h * scale))
    resized = im.resize((nw, nh), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.paste(resized, ((size - nw) // 2, (size - nh) // 2), resized)
    return canvas


def tint_rgba(im: Image.Image, target_hex: str) -> Image.Image:
    target_hex = target_hex.lstrip("#")
    tr, tg, tb = int(target_hex[0:2], 16), int(target_hex[2:4], 16), int(target_hex[4:6], 16)
    alpha = im.split()[3]
    gray = ImageOps.grayscale(im.convert("RGB"))
    tinted = ImageOps.colorize(gray, black=(tr // 6, tg // 6, tb // 6), white=(min(255, tr + 75), min(255, tg + 75), min(255, tb + 75)))
    out = tinted.convert("RGBA")
    out.putalpha(alpha)
    return out


def install_backdrops() -> None:
    for slug, fname in BACKDROPS.items():
        src = GEN_DIR / fname
        dst = UI_DIR / "themes" / slug / "backdrop.png"
        dst.parent.mkdir(parents=True, exist_ok=True)
        im = Image.open(src).convert("RGB").resize((1280, 720), Image.Resampling.LANCZOS)
        im.save(dst, "PNG", optimize=True)
        print(f"BACKDROP {slug} -> {dst.name}")


def install_avatar() -> None:
    src = GEN_DIR / AVATAR_SRC
    dst = UI_DIR / "assets" / "icons" / "avatar_spartan.png"
    dst.parent.mkdir(parents=True, exist_ok=True)
    im = Image.open(src).convert("RGB").resize((192, 192), Image.Resampling.LANCZOS)
    im.save(dst, "PNG", optimize=True)
    print(f"AVATAR -> {dst.name}")


def slice_grid(sheet_path: Path, cols: int, rows: int, thresh: int = 22) -> list[Image.Image]:
    im = Image.open(sheet_path).convert("RGB")
    w, h = im.size
    cw, ch = w // cols, h // rows
    out = []
    for r in range(rows):
        for c in range(cols):
            cell = im.crop((c * cw, r * ch, (c + 1) * cw, (r + 1) * ch))
            out.append(flood_black_alpha(cell, thresh=thresh, soft=26))
    return out


def install_ranks() -> None:
    cells = slice_grid(GEN_DIR / RANK_SHEET, 3, 2, thresh=22)
    ce_crest, h3_crest, odst_crest, reach_crest, sr_crest, h2_38_crest = cells

    # CE (12 tiers use real generated triple-chevron metallic crest, subtle brightness progression)
    ce_dir = UI_DIR / "assets" / "ranks" / "ce"
    ce_dir.mkdir(parents=True, exist_ok=True)
    ce_base = trim_and_fit(ce_crest, 128, 6)
    for t in range(12):
        bright = 0.78 + (t / 11.0) * 0.34
        im = ce_base.copy()
        rgb = ImageEnhance.Brightness(im.convert("RGB")).enhance(bright)
        rgb.putalpha(im.split()[3])
        rgb.save(ce_dir / f"ce_{t}.png", "PNG")

    # H3 (7 tiers use real generated gold winged 3-star shield crest)
    h3_dir = UI_DIR / "assets" / "ranks" / "h3"
    h3_dir.mkdir(parents=True, exist_ok=True)
    h3_base = trim_and_fit(h3_crest, 128, 6)
    for t in range(7):
        im = h3_base.copy()
        if t < 4:
            rgb = ImageEnhance.Color(im.convert("RGB")).enhance(0.45 + t * 0.14)
        else:
            rgb = ImageEnhance.Brightness(im.convert("RGB")).enhance(0.95 + (t - 4) * 0.08)
        rgb.putalpha(im.split()[3])
        rgb.save(h3_dir / f"h3_{t}.png", "PNG")

    # ODST (5 tiers use real generated VISR amber drop-pod crest)
    od_dir = UI_DIR / "assets" / "ranks" / "odst"
    od_dir.mkdir(parents=True, exist_ok=True)
    od_base = trim_and_fit(odst_crest, 128, 6)
    for t in range(1, 6):
        im = od_base.copy()
        rgb = ImageEnhance.Brightness(im.convert("RGB")).enhance(0.75 + (t - 1) * 0.10)
        rgb.putalpha(im.split()[3])
        rgb.save(od_dir / f"odst_{t}.png", "PNG")

    # Reach (10 tiers use real generated gunmetal & gold winged crest)
    rh_dir = UI_DIR / "assets" / "ranks" / "reach"
    rh_dir.mkdir(parents=True, exist_ok=True)
    rh_base = trim_and_fit(reach_crest, 128, 6)
    for t in range(10):
        im = rh_base.copy()
        rgb = ImageEnhance.Brightness(im.convert("RGB")).enhance(0.78 + (t / 9.0) * 0.32)
        rgb.putalpha(im.split()[3])
        rgb.save(rh_dir / f"reach_{t}.png", "PNG")

    # Unified SR crest
    sr_dir = UI_DIR / "assets" / "ranks" / "sr"
    sr_dir.mkdir(parents=True, exist_ok=True)
    trim_and_fit(sr_crest, 128, 6).save(sr_dir / "sr_crest.png", "PNG")

    # Halo 2 (1..50 mapped from real generated metallic skill badge sheet + 38 hero badge)
    h2_cells = slice_grid(GEN_DIR / H2_SHEET, 3, 2, thresh=22)
    b10, b20, b30, b38, b45, b50 = [trim_and_fit(c, 128, 6) for c in h2_cells]
    b38_hero = trim_and_fit(h2_38_crest, 128, 6)
    h2_dir = UI_DIR / "assets" / "ranks" / "h2"
    h2_dir.mkdir(parents=True, exist_ok=True)
    for lv in range(1, 51):
        if lv <= 14:
            im = b10
        elif lv <= 24:
            im = b20
        elif lv <= 34:
            im = b30
        elif lv <= 41:
            im = b38_hero
        elif lv <= 48:
            im = b45
        else:
            im = b50
        im.save(h2_dir / f"h2_{lv:02d}.png", "PNG")
    print("RANKS installed (CE, H2, H3, ODST, Reach, SR)")


def install_achievements() -> None:
    cells = slice_grid(GEN_DIR / ACH_SHEET, 3, 2, thresh=20)
    out = UI_DIR / "assets" / "icons"
    out.mkdir(parents=True, exist_ok=True)
    for i, cell in enumerate(cells):
        med = trim_and_fit(cell, 96, 4)
        med.save(out / f"ach_unlocked_{i}.png", "PNG")
        # Locked = clean desaturated dark metallic variant of the same real generated medallion
        gray = ImageEnhance.Color(med.convert("RGB")).enhance(0.08)
        dark = ImageEnhance.Brightness(gray).enhance(0.45)
        locked = dark.convert("RGBA")
        locked.putalpha(med.split()[3].point(lambda a: int(a * 0.65)))
        locked.save(out / f"ach_locked_{i}.png", "PNG")
    print("ACHIEVEMENTS installed (6 unlocked + 6 locked real medallions)")


def install_blade_spines() -> None:
    im = Image.open(GEN_DIR / SPINE_SHEET).convert("RGB")
    w, h = im.size
    col_w = w // 6
    bars = []
    for i in range(6):
        cell = im.crop((i * col_w, 0, (i + 1) * col_w, h))
        cut = flood_black_alpha(cell, thresh=20, soft=24)
        bbox = cut.getbbox()
        if bbox:
            cut = cut.crop(bbox)
        bars.append(cut.resize((64, 520), Image.Resampling.LANCZOS))
    silver, green, orange, purple, blue, teal = bars

    for slug in ("classic_blades_dark", "classic_blades_light"):
        tdir = UI_DIR / "themes" / slug
        tdir.mkdir(parents=True, exist_ok=True)
        silver.save(tdir / "spine_left.png", "PNG")
        green.save(tdir / "spine_play.png", "PNG")
        orange.save(tdir / "spine_lobbies.png", "PNG")
        purple.save(tdir / "spine_workshop.png", "PNG")
        blue.save(tdir / "spine_spartan.png", "PNG")
        teal.save(tdir / "spine_fireteam.png", "PNG")
        orange.save(tdir / "spine_right.png", "PNG")

    halo_tints = {
        "halo_ce": ("#1D4A82", "#3B95F0", "#173A68"),
        "halo_2": ("#183254", "#2B6DA8", "#152B48"),
        "halo_3": ("#1D3554", "#4682C4", "#1A2F4B"),
        "odst": ("#2C3038", "#D98A1A", "#262A32"),
        "reach": ("#38404B", "#C87D28", "#303640"),
    }
    for slug, (l_hex, p_hex, r_hex) in halo_tints.items():
        tdir = UI_DIR / "themes" / slug
        tdir.mkdir(parents=True, exist_ok=True)
        tint_rgba(silver, l_hex).save(tdir / "spine_left.png", "PNG")
        tint_rgba(green, p_hex).save(tdir / "spine_play.png", "PNG")
        tint_rgba(blue, r_hex).save(tdir / "spine_right.png", "PNG")
    print("BLADE SPINES installed across all 7 themes")


def main() -> None:
    install_backdrops()
    install_avatar()
    install_ranks()
    install_achievements()
    install_blade_spines()
    print("ALL real generated UI assets installed successfully (zero ImageDraw).")


if __name__ == "__main__":
    main()
