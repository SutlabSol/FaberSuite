#!/usr/bin/env python3
"""
Deterministic minimal monochrome geometric placeholder icon generator for FaberOnline.
Replaces AI-generated rank, achievement, and avatar PNGs with crisp vector-style
geometric fallbacks shown ONLY until real assets are cached from the user's local
game install via fs_game_asset_cache.{h,c}.

Zero external dependencies (pure Python stdlib zlib + struct).
"""
from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "port" / "fabersuite" / "ui" / "assets"


def _png_chunk(tag: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def write_png(path: Path, width: int, height: int, pixels: list[tuple[int, int, int, int]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter type 0
        row = pixels[y * width : (y + 1) * width]
        for r, g, b, a in row:
            raw.extend((r, g, b, a))
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), 9)
    png = b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", idat) + _png_chunk(b"IEND", b"")
    path.write_bytes(png)


def render_aa(size: int, sample_fn) -> list[tuple[int, int, int, int]]:
    out: list[tuple[int, int, int, int]] = []
    sub = 2
    for y in range(size):
        for x in range(size):
            ar = ag = ab = aa = 0.0
            for sy in range(sub):
                for sx in range(sub):
                    u = (x + (sx + 0.5) / sub) / size * 2.0 - 1.0
                    v = (y + (sy + 0.5) / sub) / size * 2.0 - 1.0
                    r, g, b, a = sample_fn(u, v)
                    ar += r * a
                    ag += g * a
                    ab += b * a
                    aa += a
            n = float(sub * sub)
            aa /= n
            if aa <= 1e-4:
                out.append((0, 0, 0, 0))
            else:
                out.append((
                    max(0, min(255, int(round(ar / (aa * n))))),
                    max(0, min(255, int(round(ag / (aa * n))))),
                    max(0, min(255, int(round(ab / (aa * n))))),
                    max(0, min(255, int(round(aa * 255.0)))),
                ))
    return out


def _blend(dst, src):
    dr, dg, db, da = dst
    sr, sg, sb, sa = src
    oa = sa + da * (1.0 - sa)
    if oa <= 1e-5:
        return (0.0, 0.0, 0.0, 0.0)
    return (
        (sr * sa + dr * da * (1.0 - sa)) / oa,
        (sg * sa + dg * da * (1.0 - sa)) / oa,
        (sb * sa + db * da * (1.0 - sa)) / oa,
        oa,
    )


def _shield_sd(u: float, v: float, scale: float = 0.78) -> float:
    x = abs(u) / scale
    y = v / scale
    if y < -0.15:
        return max(x - 0.85, -0.92 - y)
    t = (y + 0.15) / 1.1
    if t > 1.0:
        return (y - 0.95)
    half_w = 0.85 * (1.0 - t * t * 0.98)
    return x - half_w


def _hex_sd(u: float, v: float, r: float = 0.78) -> float:
    px = abs(u)
    py = abs(v)
    return max(px * 0.866025 + py * 0.5, py) - r * 0.866025


def make_neutral_emblem() -> list[tuple[int, int, int, int]]:
    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        d = _hex_sd(u, v, 0.92)
        if d <= 0.0:
            c = _blend(c, (32, 38, 46, 0.96))
        if abs(d + 0.05) <= 0.045:
            c = _blend(c, (150, 164, 182, 0.72))
        # Minimal diamond + ring emblem silhouette (NO generated Spartan)
        rd = math.hypot(u, v)
        if abs(rd - 0.42) <= 0.055:
            c = _blend(c, (215, 224, 236, 0.85))
        dm = abs(u) + abs(v)
        if dm <= 0.24:
            c = _blend(c, (215, 224, 236, 0.85))
        return c
    return render_aa(64, fn)


def make_ach_icon(variant: int, unlocked: bool) -> list[tuple[int, int, int, int]]:
    fg = (226, 234, 244) if unlocked else (112, 122, 134)
    bg = (42, 50, 62) if unlocked else (24, 28, 34)
    ring = (165, 182, 204) if unlocked else (72, 80, 92)

    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        d = _hex_sd(u, v, 0.90) if (variant % 2 == 0) else _shield_sd(u, v, 0.86)
        if d <= 0.0:
            c = _blend(c, (*bg, 0.96))
        if abs(d + 0.04) <= 0.045:
            c = _blend(c, (*ring, 0.90))
        if not unlocked:
            # Clean minimal padlock silhouette
            body = (abs(u) <= 0.24 and 0.0 <= v <= 0.34)
            shackle_r = math.hypot(u, v + 0.02)
            shackle = (v <= 0.02 and 0.12 <= shackle_r <= 0.21)
            if body or shackle:
                c = _blend(c, (*fg, 0.82))
        else:
            # Clean minimal geometric glyph per slot
            k = variant % 6
            if k == 0:
                ang = math.atan2(v, u)
                r = math.hypot(u, v)
                if r <= 0.34 + 0.12 * math.cos(5.0 * ang - math.pi / 2.0):
                    c = _blend(c, (*fg, 0.95))
            elif k == 1:
                if abs(u) + abs(v) <= 0.42 and abs(u) + abs(v) >= 0.22:
                    c = _blend(c, (*fg, 0.95))
                if abs(u) + abs(v) <= 0.14:
                    c = _blend(c, (*fg, 0.95))
            elif k == 2:
                if abs(v - (abs(u) - 0.16)) <= 0.085 and abs(u) <= 0.42:
                    c = _blend(c, (*fg, 0.95))
                if abs(v - (abs(u) + 0.09)) <= 0.085 and abs(u) <= 0.42:
                    c = _blend(c, (*fg, 0.95))
            elif k == 3:
                if abs(math.hypot(u, v) - 0.34) <= 0.07:
                    c = _blend(c, (*fg, 0.95))
                if math.hypot(u, v) <= 0.11:
                    c = _blend(c, (*fg, 0.95))
            elif k == 4:
                if (abs(u) <= 0.10 and abs(v) <= 0.38) or (abs(v) <= 0.10 and abs(u) <= 0.38):
                    c = _blend(c, (*fg, 0.95))
            else:
                if abs(u) <= 0.36 and -0.02 <= v <= 0.34 and abs(v + 0.02) >= 0.22 * (1.0 - abs(u) / 0.38):
                    c = _blend(c, (*fg, 0.95))
                if abs(u) + abs(v + 0.12) <= 0.24:
                    c = _blend(c, (*fg, 0.95))
        return c

    return render_aa(64, fn)


def make_rank_badge(tier: int, max_tier: int, accent: tuple[int, int, int]) -> list[tuple[int, int, int, int]]:
    frac = tier / max(1, max_tier)
    chevrons = 1 + int(round(frac * 3.0))
    stars = 1 if frac >= 0.72 else 0
    if frac >= 0.95:
        stars = 2

    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        d = _shield_sd(u, v, 0.86)
        if d <= 0.0:
            c = _blend(c, (26, 32, 40, 0.95))
        if abs(d + 0.045) <= 0.05:
            c = _blend(c, (*accent, 0.82))
        for i in range(chevrons):
            yc = 0.28 - i * 0.20
            if abs(u) <= 0.42 and abs(v - (yc + abs(u) * 0.48)) <= 0.065:
                c = _blend(c, (226, 234, 244, 0.95))
        if stars == 1 and math.hypot(u, v + 0.44) <= 0.11:
            c = _blend(c, (*accent, 0.96))
        elif stars == 2:
            if math.hypot(u - 0.16, v + 0.44) <= 0.095 or math.hypot(u + 0.16, v + 0.44) <= 0.095:
                c = _blend(c, (*accent, 0.96))
        return c

    return render_aa(64, fn)


def make_sr_crest() -> list[tuple[int, int, int, int]]:
    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        d = _hex_sd(u, v, 0.92)
        if d <= 0.0:
            c = _blend(c, (28, 34, 42, 0.96))
        if abs(d + 0.05) <= 0.05:
            c = _blend(c, (176, 192, 210, 0.88))
        if abs(u) + abs(v) <= 0.48 and abs(u) + abs(v) >= 0.30:
            c = _blend(c, (226, 234, 244, 0.92))
        if math.hypot(u, v) <= 0.14:
            c = _blend(c, (226, 234, 244, 0.92))
        return c
    return render_aa(64, fn)


def _dist_seg(px: float, py: float, ax: float, ay: float, bx: float, by: float) -> float:
    dx, dy = bx - ax, by - ay
    l2 = dx * dx + dy * dy
    if l2 <= 1e-8:
        return math.hypot(px - ax, py - ay)
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / l2))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def _in_tri(u: float, v: float, ax: float, ay: float, bx: float, by: float, cx: float, cy: float) -> bool:
    d1 = (u - bx) * (ay - by) - (ax - bx) * (v - by)
    d2 = (u - cx) * (by - cy) - (bx - cx) * (v - cy)
    d3 = (u - ax) * (cy - ay) - (cx - ax) * (v - ay)
    has_neg = (d1 < 0) or (d2 < 0) or (d3 < 0)
    has_pos = (d1 > 0) or (d2 > 0) or (d3 > 0)
    return not (has_neg and has_pos)


def make_theme_icon_blades(is_light: bool) -> list[tuple[int, int, int, int]]:
    base = (218, 226, 235) if is_light else (24, 30, 38)
    rim = (130, 148, 165) if is_light else (90, 128, 86)
    green = (34, 197, 94) if not is_light else (22, 163, 74)
    glow = (134, 239, 172)

    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        r = math.hypot(u, v)
        if r <= 0.88:
            # Subtle vertical sheen on sphere
            sh = 1.0 - 0.25 * (v + 0.35)
            c = _blend(c, (min(255, base[0] * sh), min(255, base[1] * sh), min(255, base[2] * sh), 0.98))
        if abs(r - 0.84) <= 0.06:
            c = _blend(c, (*rim, 0.90))
        # Iconic Xbox curved X arcs
        if r <= 0.78:
            d1 = abs(u - 0.55 * (v * v) - 0.08 * v)
            d2 = abs(u + 0.55 * (v * v) + 0.08 * v)
            # Symmetric curved diagonal blades crossing near center
            a1 = abs(u - v * (0.72 + 0.22 * v * v))
            a2 = abs(u + v * (0.72 + 0.22 * v * v))
            if v < 0.0:
                if abs(a1 - 0.0) <= 0.14 or abs(a2 - 0.0) <= 0.14:
                    c = _blend(c, (*green, 0.96))
            else:
                if a1 <= 0.15 or a2 <= 0.15:
                    c = _blend(c, (*green, 0.96))
            if (d1 < 0.05 and d2 < 0.05) or (abs(v + 0.12) < 0.08 and abs(u) < 0.20):
                c = _blend(c, (*glow, 0.45))
        if abs(r - 0.18) <= 0.05 and v < 0.05:
            c = _blend(c, (*glow, 0.30))
        return c

    return render_aa(64, fn)


def make_theme_icon_halo_ring(numeral: int, bg_col, ring_col, acc_col) -> list[tuple[int, int, int, int]]:
    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        r = math.hypot(u, v)
        if r <= 0.90:
            c = _blend(c, (*bg_col, 0.98))
        if abs(r - 0.85) <= 0.055:
            c = _blend(c, (*ring_col, 0.88))
        # Subtle tilted Halo ring arc across center
        er = math.hypot(u * 0.92, (v - 0.22) * 3.1)
        if abs(er - 0.62) <= 0.085 and v > 0.02:
            c = _blend(c, (*ring_col, 0.55))
        # Crisp Roman numeral I / II / III
        bar_h = 0.44
        bar_w = 0.075
        if numeral == 1:
            xs = [0.0]
        elif numeral == 2:
            xs = [-0.16, 0.16]
        else:
            xs = [-0.28, 0.0, 0.28]
        for bx in xs:
            if abs(u - bx) <= bar_w and abs(v + 0.06) <= bar_h:
                c = _blend(c, (*acc_col, 0.98))
        # Top/bottom serif caps
        cap_w = 0.18 if numeral == 1 else (0.34 if numeral == 2 else 0.44)
        if abs(u) <= cap_w and (abs(v + 0.48) <= 0.055 or abs(v - 0.36) <= 0.055):
            c = _blend(c, (*acc_col, 0.92))
        return c

    return render_aa(64, fn)


def make_theme_icon_odst() -> list[tuple[int, int, int, int]]:
    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        d = _hex_sd(u, v, 0.92)
        if d <= 0.0:
            c = _blend(c, (16, 22, 34, 0.98))
        if abs(d + 0.05) <= 0.055:
            c = _blend(c, (245, 196, 66, 0.90))
        # Iconic ODST domed VISR visor silhouette
        vr = math.hypot(u * 0.92, (v + 0.05) * 1.15)
        if vr <= 0.48 and v <= 0.18:
            c = _blend(c, (245, 196, 66, 0.92))
        if vr <= 0.40 and v <= 0.12:
            c = _blend(c, (254, 240, 138, 0.65))
        # Chin vent
        if abs(u) <= 0.20 and 0.22 <= v <= 0.42:
            c = _blend(c, (148, 163, 184, 0.85))
        return c

    return render_aa(64, fn)


def make_theme_icon_reach() -> list[tuple[int, int, int, int]]:
    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        d = _shield_sd(u, v, 0.88)
        if d <= 0.0:
            c = _blend(c, (34, 40, 48, 0.98))
        if abs(d + 0.05) <= 0.055:
            c = _blend(c, (212, 168, 86, 0.92))
        # Noble Team 5-point star + chevron
        ang = math.atan2(v + 0.10, u)
        r = math.hypot(u, v + 0.10)
        if r <= 0.30 + 0.14 * math.cos(5.0 * ang + math.pi / 2.0):
            c = _blend(c, (236, 224, 196, 0.96))
        if abs(u) <= 0.42 and abs(v - (0.44 - abs(u) * 0.42)) <= 0.065:
            c = _blend(c, (212, 168, 86, 0.92))
        return c

    return render_aa(64, fn)


def make_menu_play_icon(active: bool) -> list[tuple[int, int, int, int]]:
    tri_col = (125, 211, 252) if active else (188, 198, 212)
    tri_alpha = 0.98 if active else 0.78

    def fn(u: float, v: float):
        c = (0.0, 0.0, 0.0, 0.0)
        if active:
            # Subtle soft halo ring behind active Play icon
            r = math.hypot(u, v)
            if abs(r - 0.82) <= 0.055:
                c = _blend(c, (56, 189, 248, 0.75))
            elif r < 0.80:
                c = _blend(c, (14, 116, 144, 0.28))
        # Crisp centered right-pointing Play triangle
        if _in_tri(u, v, -0.34, -0.48, -0.34, 0.48, 0.50, 0.0):
            c = _blend(c, (*tri_col, tri_alpha))
        if not active:
            # Bold red diagonal slash across the play button
            ds = _dist_seg(u, v, -0.68, 0.68, 0.68, -0.68)
            if ds <= 0.14:
                c = _blend(c, (20, 20, 26, 0.72))
            if ds <= 0.095:
                c = _blend(c, (239, 68, 68, 0.98))
        return c

    return render_aa(64, fn)


def main() -> None:
    # Remove generated Spartan avatar PNG and replace with neutral minimal emblem
    spartan_png = ASSETS / "icons" / "avatar_spartan.png"
    if spartan_png.exists():
        spartan_png.unlink()
    write_png(ASSETS / "icons" / "emblem_default.png", 64, 64, make_neutral_emblem())

    # Theme logo icons + live menu ambience play/slash icons
    write_png(ASSETS / "icons" / "themes" / "classic_blades_dark.png", 64, 64, make_theme_icon_blades(False))
    write_png(ASSETS / "icons" / "themes" / "classic_blades_light.png", 64, 64, make_theme_icon_blades(True))
    write_png(ASSETS / "icons" / "themes" / "halo_ce.png", 64, 64, make_theme_icon_halo_ring(1, (10, 28, 56), (77, 168, 255), (218, 240, 255)))
    write_png(ASSETS / "icons" / "themes" / "halo_2.png", 64, 64, make_theme_icon_halo_ring(2, (16, 30, 44), (96, 178, 214), (226, 238, 248)))
    write_png(ASSETS / "icons" / "themes" / "halo_3.png", 64, 64, make_theme_icon_halo_ring(3, (24, 30, 40), (218, 178, 92), (255, 244, 214)))
    write_png(ASSETS / "icons" / "themes" / "odst.png", 64, 64, make_theme_icon_odst())
    write_png(ASSETS / "icons" / "themes" / "reach.png", 64, 64, make_theme_icon_reach())
    write_png(ASSETS / "icons" / "menu_play_on.png", 64, 64, make_menu_play_icon(True))
    write_png(ASSETS / "icons" / "menu_play_off.png", 64, 64, make_menu_play_icon(False))

    for i in range(6):
        write_png(ASSETS / "icons" / f"ach_unlocked_{i}.png", 64, 64, make_ach_icon(i, True))
        write_png(ASSETS / "icons" / f"ach_locked_{i}.png", 64, 64, make_ach_icon(i, False))

    for i in range(12):
        write_png(ASSETS / "ranks" / "ce" / f"ce_{i}.png", 64, 64, make_rank_badge(i, 11, (148, 178, 210)))
    for i in range(1, 51):
        write_png(ASSETS / "ranks" / "h2" / f"h2_{i:02d}.png", 64, 64, make_rank_badge(i - 1, 49, (132, 184, 224)))
    for i in range(7):
        write_png(ASSETS / "ranks" / "h3" / f"h3_{i}.png", 64, 64, make_rank_badge(i, 6, (150, 194, 230)))
    for i in range(1, 6):
        write_png(ASSETS / "ranks" / "odst" / f"odst_{i}.png", 64, 64, make_rank_badge(i - 1, 4, (206, 172, 116)))
    for i in range(10):
        write_png(ASSETS / "ranks" / "reach" / f"reach_{i}.png", 64, 64, make_rank_badge(i, 9, (194, 162, 118)))
    write_png(ASSETS / "ranks" / "sr" / "sr_crest.png", 64, 64, make_sr_crest())
    print("Generated clean minimal geometric placeholder PNGs + theme/play icons.")


if __name__ == "__main__":
    main()
