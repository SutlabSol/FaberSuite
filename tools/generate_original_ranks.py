#!/usr/bin/env python3
"""
Clean-Room Original Rank Insignia Generator for FaberOnline / FaberCE / halostats.cc.

Generates:
- 42 distinct Skill Rank badges (128x128) -> web/faberlive/h3_ranked_sheet.png (5376x128)
- 11x30 distinct Tour Rank shields (128x128) -> web/faberlive/mcc_ranks_sheet.png (3840x1408)
- Quantized 32x32 indexed C header -> port/linux/game/mcc_rank_icons_data.h
  (writes to FaberSuite only unless --ce-root is explicitly supplied)
"""

from __future__ import annotations

import argparse
import base64
import http.server
import json
import math
import socketserver
import subprocess
import threading
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
EDGE_PATH = Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")


def _star(cx: float, cy: float, r_out: float, r_in: float, pts: int = 5, rot_deg: float = -90.0) -> str:
    coords = []
    for i in range(pts * 2):
        ang = math.radians(rot_deg + i * (180.0 / pts))
        r = r_out if (i % 2 == 0) else r_in
        coords.append(f"{cx + r * math.cos(ang):.2f},{cy + r * math.sin(ang):.2f}")
    return " ".join(coords)


def _poly(cx: float, cy: float, r: float, sides: int, rot_deg: float = -90.0) -> str:
    return " ".join(
        f"{cx + r * math.cos(math.radians(rot_deg + i * (360.0 / sides))):.2f},"
        f"{cy + r * math.sin(math.radians(rot_deg + i * (360.0 / sides))):.2f}"
        for i in range(sides)
    )


def _chev(cx: float, cy: float, w: float, h: float, thick: float, fill: str,
          stroke: str = "#090d16", sw: float = 2.6, up: bool = False) -> str:
    """Bold military chevron. up=True points upward (classic enlisted stripe); up=False points down."""
    hw = w * 0.5
    if up:
        return (
            f'<polygon points="{cx-hw:.2f},{cy+h*0.42:.2f} {cx:.2f},{cy-h*0.48:.2f} {cx+hw:.2f},{cy+h*0.42:.2f} '
            f'{cx+hw:.2f},{cy+h*0.42+thick:.2f} {cx:.2f},{cy-h*0.48+thick:.2f} {cx-hw:.2f},{cy+h*0.42+thick:.2f}" '
            f'fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>'
        )
    return (
        f'<polygon points="{cx-hw:.2f},{cy-h*0.42:.2f} {cx:.2f},{cy+h*0.48:.2f} {cx+hw:.2f},{cy-h*0.42:.2f} '
        f'{cx+hw:.2f},{cy-h*0.42+thick:.2f} {cx:.2f},{cy+h*0.48+thick:.2f} {cx-hw:.2f},{cy-h*0.42+thick:.2f}" '
        f'fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>'
    )


def _rocker(cx: float, cy: float, w: float, drop: float, thick: float, fill: str,
            stroke: str = "#090d16", sw: float = 2.2) -> str:
    """Curved enlisted bottom rocker arc."""
    hw = w * 0.5
    return (
        f'<path d="M{cx-hw:.2f},{cy:.2f} Q{cx:.2f},{cy+drop:.2f} {cx+hw:.2f},{cy:.2f} '
        f'L{cx+hw-2:.2f},{cy+thick:.2f} Q{cx:.2f},{cy+drop+thick:.2f} {cx-hw+2:.2f},{cy+thick:.2f} Z" '
        f'fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>'
    )


def _eagle_crest(cx: float, cy: float, scale: float, fill: str, accent: str, stroke: str = "#090d16") -> str:
    """Crisp geometric spread-wings tactical eagle crest."""
    def p(x: float, y: float) -> str:
        return f"{cx + x * scale:.2f},{cy + y * scale:.2f}"

    left = f"{p(0,-2)} {p(-10,-8)} {p(-26,-18)} {p(-22,-6)} {p(-32,-4)} {p(-24,4)} {p(-30,9)} {p(-18,10)} {p(-10,14)} {p(0,10)}"
    right = f"{p(0,-2)} {p(10,-8)} {p(26,-18)} {p(22,-6)} {p(32,-4)} {p(24,4)} {p(30,9)} {p(18,10)} {p(10,14)} {p(0,10)}"
    return (
        f'<polygon points="{left}" fill="{fill}" stroke="{stroke}" stroke-width="2.2" stroke-linejoin="round"/>'
        f'<polygon points="{right}" fill="{fill}" stroke="{stroke}" stroke-width="2.2" stroke-linejoin="round"/>'
        f'<polygon points="{p(0,-14)} {p(6,-4)} {p(5,8)} {p(0,16)} {p(-5,8)} {p(-6,-4)}" fill="{accent}" stroke="{stroke}" stroke-width="2.0" stroke-linejoin="round"/>'
        f'<polygon points="{p(0,-9)} {p(3,-3)} {p(0,4)} {p(-3,-3)}" fill="#ffffff"/>'
    )


def _oak_leaf(cx: float, cy: float, scale: float, fill: str, stroke: str = "#090d16") -> str:
    """Bold heraldic starburst / leaf emblem for Major & Lt Col."""
    def p(x: float, y: float) -> str:
        return f"{cx + x * scale:.2f},{cy + y * scale:.2f}"

    pts = (
        f"{p(0,-24)} {p(7,-13)} {p(19,-17)} {p(14,-4)} {p(24,4)} "
        f"{p(12,10)} {p(15,22)} {p(4,16)} {p(0,26)} {p(-4,16)} "
        f"{p(-15,22)} {p(-12,10)} {p(-24,4)} {p(-14,-4)} {p(-19,-17)} {p(-7,-13)}"
    )
    return (
        f'<polygon points="{pts}" fill="{fill}" stroke="{stroke}" stroke-width="2.4" stroke-linejoin="round"/>'
        f'<polygon points="{_poly(cx, cy, 7 * scale, 4)}" fill="#ffffff" opacity="0.85"/>'
    )


def _wreath(cx: float, cy: float, r: float, color: str, stroke: str = "#090d16") -> str:
    """Symmetrical twin laurel arc flanking a central star."""
    parts = []
    for side in (-1, 1):
        for ang_deg in (128, 152, 176, 200, 224):
            a = math.radians(ang_deg if side == -1 else (180 - ang_deg))
            lx = cx + math.cos(a) * r
            ly = cy + math.sin(a) * r
            rot = ang_deg + (40 if side == -1 else -40)
            parts.append(
                f'<ellipse cx="{lx:.2f}" cy="{ly:.2f}" rx="6.2" ry="3.2" '
                f'transform="rotate({rot:.1f} {lx:.2f} {ly:.2f})" fill="{color}" stroke="{stroke}" stroke-width="1.3"/>'
            )
    return "".join(parts)


def _h3_defs() -> str:
    return (
        '<defs>'
        '<linearGradient id="bronze" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#f7cfa0"/><stop offset="48%" stop-color="#cd8242"/><stop offset="100%" stop-color="#6e3a12"/>'
        '</linearGradient>'
        '<linearGradient id="silver" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#ffffff"/><stop offset="45%" stop-color="#cbd5e1"/><stop offset="100%" stop-color="#475569"/>'
        '</linearGradient>'
        '<linearGradient id="gold" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#fef3a8"/><stop offset="45%" stop-color="#f5b027"/><stop offset="100%" stop-color="#8a5206"/>'
        '</linearGradient>'
        '<linearGradient id="cobalt" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#bae6fd"/><stop offset="48%" stop-color="#0284c7"/><stop offset="100%" stop-color="#0c2d57"/>'
        '</linearGradient>'
        '<linearGradient id="emerald" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#bbf7d0"/><stop offset="48%" stop-color="#059669"/><stop offset="100%" stop-color="#063e2e"/>'
        '</linearGradient>'
        '<linearGradient id="crimson" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#fecaca"/><stop offset="48%" stop-color="#dc2626"/><stop offset="100%" stop-color="#4c0a0a"/>'
        '</linearGradient>'
        '<linearGradient id="obsidian" x1="0" y1="0" x2="0.8" y2="1">'
        '<stop offset="0%" stop-color="#e0f2fe"/><stop offset="42%" stop-color="#0ea5e9"/><stop offset="100%" stop-color="#0b1f3a"/>'
        '</linearGradient>'
        '<linearGradient id="plate" x1="0" y1="0" x2="0" y2="1">'
        '<stop offset="0%" stop-color="#1e293b"/><stop offset="100%" stop-color="#090e18"/>'
        '</linearGradient>'
        '</defs>'
    )


def _wing_pair(fill: str, accent: str = "", y_top: float = 34, y_bot: float = 84, spread: float = 10) -> str:
    """Clean layered metallic tactical wings."""
    w = (
        f'<polygon points="{spread:.1f},{y_top:.1f} 46,{y_top+14:.1f} 46,{y_bot:.1f} {spread+8:.1f},{y_bot-12:.1f}" '
        f'fill="{fill}" stroke="#090d16" stroke-width="3" stroke-linejoin="round"/>'
        f'<polygon points="{128-spread:.1f},{y_top:.1f} 82,{y_top+14:.1f} 82,{y_bot:.1f} {128-spread-8:.1f},{y_bot-12:.1f}" '
        f'fill="{fill}" stroke="#090d16" stroke-width="3" stroke-linejoin="round"/>'
    )
    if accent:
        w += (
            f'<polygon points="{spread+6:.1f},{y_top+14:.1f} 44,{y_top+24:.1f} 44,{y_bot-14:.1f} {spread+12:.1f},{y_bot-22:.1f}" '
            f'fill="{accent}" stroke="#090d16" stroke-width="1.8" stroke-linejoin="round"/>'
            f'<polygon points="{128-spread-6:.1f},{y_top+14:.1f} 84,{y_top+24:.1f} 84,{y_bot-14:.1f} {128-spread-12:.1f},{y_bot-22:.1f}" '
            f'fill="{accent}" stroke="#090d16" stroke-width="1.8" stroke-linejoin="round"/>'
        )
    return w


def build_h3_rank_svgs() -> list[str]:
    """42 completely distinct, high-contrast military skill rank insignia (128x128 viewBox)."""
    defs = _h3_defs()
    svgs = []
    for r in range(42):
        inner: list[str] = []

        if r == 0:
            # Recruit: Bronze tactical diamond inside dark bezel (distinct from Apprentice!)
            inner.append(f'<polygon points="{_poly(64, 64, 42, 4)}" fill="url(#plate)" stroke="#cd8242" stroke-width="5" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="{_poly(64, 64, 24, 4)}" fill="url(#bronze)" stroke="#090d16" stroke-width="2.6"/>')
            inner.append(f'<polygon points="{_poly(64, 64, 9, 4)}" fill="#fef3c7"/>')

        elif r in (1, 2):
            # Apprentice / Gr. 2: Bronze chevron bezel (+ gold diamond for Gr. 2)
            inner.append(f'<polygon points="64,18 106,42 100,88 64,110 28,88 22,42" fill="url(#plate)" stroke="url(#bronze)" stroke-width="4.5" stroke-linejoin="round"/>')
            inner.append(_chev(64, 64 if r == 1 else 70, 62, 24, 14, "url(#bronze)", "#090d16", 2.8, up=True))
            if r == 2:
                inner.append(f'<polygon points="{_poly(64, 38, 12, 4)}" fill="url(#gold)" stroke="#090d16" stroke-width="2.5"/>')

        elif r in (3, 4):
            # Private / Gr. 2: Twin bronze chevrons (+ rocker & gold pip)
            inner.append(f'<polygon points="64,16 108,42 102,90 64,112 26,90 20,42" fill="url(#plate)" stroke="url(#bronze)" stroke-width="4.5" stroke-linejoin="round"/>')
            inner.append(_chev(64, 46, 62, 20, 12, "url(#bronze)", "#090d16", 2.6, up=True))
            inner.append(_chev(64, 68, 62, 20, 12, "url(#bronze)", "#090d16", 2.6, up=True))
            if r == 4:
                inner.append(_rocker(64, 88, 60, 14, 9, "url(#gold)", "#090d16", 2.2))

        elif r in (5, 6):
            # Corporal / Gr. 2: Armored silver shield + 2 bold silver chevrons (+ cobalt diamond & rocker)
            inner.append(f'<polygon points="64,14 108,38 102,90 64,114 26,90 20,38" fill="url(#plate)" stroke="url(#silver)" stroke-width="4.8" stroke-linejoin="round"/>')
            inner.append(_chev(64, 46, 62, 20, 12, "url(#silver)", "#090d16", 2.6, up=True))
            inner.append(_chev(64, 68, 62, 20, 12, "url(#silver)", "#090d16", 2.6, up=True))
            if r == 6:
                inner.append(f'<polygon points="{_poly(64, 30, 9, 4)}" fill="#38bdf8" stroke="#090d16" stroke-width="2"/>')
                inner.append(_rocker(64, 88, 62, 14, 9, "url(#silver)", "#090d16", 2.2))

        elif r in (7, 8, 9):
            # Sergeant / Gr. 2 / Gr. 3: 3 silver chevrons + 0/1/2 rockers + gold star on Gr. 3
            grade = r - 7
            inner.append(f'<polygon points="64,12 110,36 104,92 64,116 24,92 18,36" fill="url(#plate)" stroke="url(#silver)" stroke-width="5" stroke-linejoin="round"/>')
            for i in range(3):
                inner.append(_chev(64, 34 + i * 16, 64, 18, 10, "url(#silver)", "#090d16", 2.4, up=True))
            if grade >= 1:
                inner.append(_rocker(64, 80, 62, 14, 8, "url(#silver)", "#090d16", 2.1))
            if grade >= 2:
                inner.append(_rocker(64, 92, 54, 12, 7.5, "url(#gold)", "#090d16", 2.0))
                inner.append(f'<polygon points="{_star(64, 72, 11, 4.8, 5)}" fill="url(#gold)" stroke="#090d16" stroke-width="1.8"/>')

        elif r < 14:
            # Gunnery Sgt .. Master Sgt (10..13): Armored hex + 3 gold chevrons + 1..3 cyan pips; Master Sgt adds crown star & wings
            grade = r - 10
            if grade == 3:
                inner.append(_wing_pair("url(#gold)", "url(#cobalt)", 38, 86, 6))
            inner.append(f'<polygon points="{_poly(64, 62, 50, 6)}" fill="url(#plate)" stroke="url(#gold)" stroke-width="5" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="{_poly(64, 62, 42, 6)}" fill="none" stroke="rgba(255,255,255,0.22)" stroke-width="2"/>')
            for i in range(3):
                inner.append(_chev(64, 36 + i * 15, 58, 16, 9, "url(#gold)", "#090d16", 2.3, up=True))
            if grade == 3:
                inner.append(f'<polygon points="{_star(64, 89, 13, 5.6, 5)}" fill="#fef08a" stroke="#090d16" stroke-width="2.2"/>')
            else:
                cnt = grade + 1
                for p in range(cnt):
                    px = 64 + (p - (cnt - 1) * 0.5) * 18
                    inner.append(f'<polygon points="{_poly(px, 88, 7.5, 4)}" fill="#38bdf8" stroke="#090d16" stroke-width="2"/>')

        elif r < 22:
            # Lieutenant..First Lt (14..17, cobalt) & Captain..Staff Captain (18..21, emerald)
            tier = r - 14
            is_capt = tier >= 4
            grade = tier % 4
            shield_grad = "url(#emerald)" if is_capt else "url(#cobalt)"
            bar_grad = "url(#gold)" if grade < 2 else "url(#silver)"
            if grade in (1, 3):
                inner.append(_wing_pair("url(#gold)" if grade == 3 else "url(#silver)", "", 40, 82, 8))
            inner.append(f'<polygon points="64,10 108,34 98,92 64,116 30,92 20,34" fill="{shield_grad}" stroke="#f1f5f9" stroke-width="4" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="64,20 96,40 88,86 64,105 40,86 32,40" fill="#090f1d" stroke="rgba(255,255,255,0.35)" stroke-width="2"/>')
            bars = 2 if is_capt else 1
            for b in range(bars):
                bx = 64 + (b - (bars - 1) * 0.5) * 20
                inner.append(f'<rect x="{bx-7:.1f}" y="38" width="14" height="44" rx="2.5" fill="{bar_grad}" stroke="#090d16" stroke-width="2.6"/>')
                inner.append(f'<rect x="{bx-4:.1f}" y="42" width="4" height="36" rx="1" fill="#ffffff" opacity="0.45"/>')
            if grade == 3:
                inner.append(f'<polygon points="{_star(64, 94, 11, 4.8, 5)}" fill="#fef08a" stroke="#090d16" stroke-width="1.8"/>')
            elif grade >= 1:
                inner.append(f'<circle cx="64" cy="94" r="5" fill="#f8fafc" stroke="#090d16" stroke-width="1.6"/>')

        elif r < 30:
            # Major..Field Major (22..25, gold) & Commander..Strike Commander (26..29, cobalt/silver)
            tier = r - 22
            is_cmd = tier >= 4
            grade = tier % 4
            if is_cmd:
                inner.append(_wing_pair("url(#cobalt)", "url(#silver)", 28, 90, 6))
                inner.append(f'<polygon points="{_poly(64, 60, 42, 6)}" fill="url(#silver)" stroke="#090d16" stroke-width="3.5" stroke-linejoin="round"/>')
                inner.append(f'<polygon points="{_poly(64, 60, 32, 6)}" fill="#081326" stroke="#7dd3fc" stroke-width="2"/>')
                inner.append(f'<polygon points="{_star(64, 60, 22, 9, 6)}" fill="url(#cobalt)" stroke="#f8fafc" stroke-width="2"/>')
                pip_col = "#38bdf8"
            else:
                inner.append(_wing_pair("url(#gold)", "", 30, 88, 6))
                inner.append(f'<polygon points="{_poly(64, 60, 40, 6)}" fill="url(#gold)" stroke="#090d16" stroke-width="3.5" stroke-linejoin="round"/>')
                inner.append(f'<polygon points="{_poly(64, 60, 30, 6)}" fill="#0b1220"/>')
                inner.append(_oak_leaf(64, 60, 0.92, "url(#gold)"))
                pip_col = "#fef08a"
            cnt = grade + 1
            for g in range(cnt):
                gx = 64 + (g - (cnt - 1) * 0.5) * 16
                inner.append(f'<polygon points="{_poly(gx, 108, 6.5, 4)}" fill="{pip_col}" stroke="#090d16" stroke-width="2"/>')

        elif r < 38:
            # Colonel..Force Colonel (30..33, crimson eagle) & Brigadier..Brigadier General (34..37, gold star)
            tier = r - 30
            is_brig = tier >= 4
            grade = tier % 4
            frame_fill = "url(#gold)" if is_brig else "url(#crimson)"
            inner.append(_wing_pair("url(#gold)", "url(#crimson)" if not is_brig else "url(#obsidian)", 26, 90, 5))
            inner.append(f'<polygon points="{_poly(64, 58, 42, 8, -67.5)}" fill="{frame_fill}" stroke="#f8fafc" stroke-width="3.2" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="{_poly(64, 58, 31, 8, -67.5)}" fill="#0a0f1a" stroke="#090d16" stroke-width="2"/>')
            if is_brig:
                inner.append(_wreath(64, 60, 21, "#fde047"))
                inner.append(f'<polygon points="{_star(64, 58, 20, 8.5, 5)}" fill="#ffffff" stroke="#090d16" stroke-width="2"/>')
                pip_col = "#38bdf8"
            else:
                inner.append(_eagle_crest(64, 59, 0.85, "url(#silver)", "url(#gold)"))
                pip_col = "#fde047"
            cnt = grade + 1
            for g in range(cnt):
                gx = 64 + (g - (cnt - 1) * 0.5) * 16
                inner.append(f'<polygon points="{_poly(gx, 108, 6.8, 4)}" fill="{pip_col}" stroke="#090d16" stroke-width="2"/>')

        else:
            # General Grades 1..4 (38..41): Apex Obsidian & Gold Radiant Starburst Crest with 1..4 big gold stars
            grade = r - 38
            inner.append(f'<polygon points="{_star(64, 56, 56, 39, 8, -67.5)}" fill="url(#gold)" stroke="#090d16" stroke-width="3" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="{_poly(64, 56, 40, 6)}" fill="url(#obsidian)" stroke="#f8fafc" stroke-width="3" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="{_poly(64, 56, 29, 6)}" fill="#060c18"/>')
            inner.append(f'<polygon points="{_star(64, 56, 24, 9, 4)}" fill="#7dd3fc" stroke="#ffffff" stroke-width="2"/>')
            inner.append(f'<circle cx="64" cy="56" r="6" fill="#ffffff"/>')
            # 1..4 bold General Stars underneath in a clean dark pill bar
            n_stars = grade + 1
            bw = 26 + n_stars * 18
            inner.append(f'<rect x="{64 - bw*0.5:.1f}" y="97" width="{bw:.1f}" height="22" rx="11" fill="#090e18" stroke="url(#gold)" stroke-width="2.5"/>')
            for g in range(n_stars):
                gx = 64 + (g - (n_stars - 1) * 0.5) * 18
                inner.append(f'<polygon points="{_star(gx, 108, 8.2, 3.5, 5)}" fill="#fde047" stroke="#090d16" stroke-width="1.4"/>')

        svgs.append(
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="256" height="256" '
            f'shape-rendering="geometricPrecision">{defs}{"".join(inner)}</svg>'
        )
    assert len(svgs) == 42
    return svgs


def _mcc_rank_emblem(r: int, hi: str, mid: str, accent: str) -> str:
    """
    30 completely distinct, bold, readable MCC Career Rank insignia (r = 0..29).
    Designed to sit crisply inside normalized cavity (cx=64, cy=61, w~56, h~70).
    """
    cx, cy = 64.0, 61.0
    st = "#070b14"

    if r == 0:
        # Rookie: bold diamond
        return (
            f'<polygon points="{_poly(cx, cy, 16, 4)}" fill="{hi}" stroke="{st}" stroke-width="2.8" stroke-linejoin="round"/>'
            f'<polygon points="{_poly(cx, cy, 7, 4)}" fill="#ffffff"/>'
        )
    if r == 1:
        # Recruit: 1 bold chevron
        return _chev(cx, cy, 46, 20, 12, hi, st, 2.6, up=True)
    if r == 2:
        # Private: 1 chevron + 1 straight bottom bar
        return (
            _chev(cx, cy - 8, 46, 18, 10.5, hi, st, 2.4, up=True)
            + f'<rect x="{cx-21:.1f}" y="{cy+12:.1f}" width="42" height="9" rx="2" fill="{hi}" stroke="{st}" stroke-width="2.2"/>'
        )
    if r == 3:
        # Private 2nd Class: 1 chevron + 1 rocker
        return (
            _chev(cx, cy - 10, 46, 18, 10.5, hi, st, 2.4, up=True)
            + _rocker(cx, cy + 8, 46, 14, 8.5, hi, st, 2.2)
        )
    if r == 4:
        # Private 1st Class: 1 chevron + rocker + center diamond
        return (
            _chev(cx, cy - 13, 46, 18, 10, hi, st, 2.4, up=True)
            + f'<polygon points="{_poly(cx, cy+5, 8.5, 4)}" fill="{accent}" stroke="{st}" stroke-width="2"/>'
            + _rocker(cx, cy + 12, 46, 13, 8, hi, st, 2.2)
        )
    if r == 5:
        # Lance Corporal: 2 bold chevrons
        return (
            _chev(cx, cy - 11, 48, 16, 9.5, hi, st, 2.4, up=True)
            + _chev(cx, cy + 7, 48, 16, 9.5, hi, st, 2.4, up=True)
        )
    if r == 6:
        # Corporal: 2 bold chevrons + center diamond
        return (
            _chev(cx, cy - 15, 48, 16, 9.2, hi, st, 2.3, up=True)
            + _chev(cx, cy + 1, 48, 16, 9.2, hi, st, 2.3, up=True)
            + f'<polygon points="{_poly(cx, cy+21, 8.5, 4)}" fill="{accent}" stroke="{st}" stroke-width="2"/>'
        )
    if r == 7:
        # Sergeant: 3 bold chevrons
        return "".join(_chev(cx, cy - 17 + i * 14, 48, 14, 8.2, hi, st, 2.2, up=True) for i in range(3))
    if r == 8:
        # Sergeant 2nd Class: 3 chevrons + straight bar
        return (
            "".join(_chev(cx, cy - 21 + i * 12, 48, 13, 7.6, hi, st, 2.1, up=True) for i in range(3))
            + f'<rect x="{cx-21:.1f}" y="{cy+19:.1f}" width="42" height="8" rx="2" fill="{hi}" stroke="{st}" stroke-width="2.0"/>'
        )
    if r == 9:
        # Sergeant 1st Class: 3 chevrons + 1 rocker
        return (
            "".join(_chev(cx, cy - 22 + i * 12, 48, 13, 7.5, hi, st, 2.1, up=True) for i in range(3))
            + _rocker(cx, cy + 14, 46, 14, 7.5, hi, st, 2.1)
        )
    if r == 10:
        # Staff Sergeant: 3 chevrons + 2 rockers
        return (
            "".join(_chev(cx, cy - 25 + i * 11, 48, 12, 7.0, hi, st, 2.0, up=True) for i in range(3))
            + _rocker(cx, cy + 10, 46, 12, 6.8, hi, st, 1.9)
            + _rocker(cx, cy + 20, 42, 11, 6.5, hi, st, 1.9)
        )
    if r == 11:
        # Gunnery Sergeant: 3 chevrons + 2 rockers + bright star
        return (
            "".join(_chev(cx, cy - 26 + i * 11, 48, 12, 6.8, hi, st, 2.0, up=True) for i in range(3))
            + f'<polygon points="{_star(cx, cy+7, 9.5, 4.2, 5)}" fill="{accent}" stroke="{st}" stroke-width="1.8"/>'
            + _rocker(cx, cy + 14, 46, 11, 6.2, hi, st, 1.8)
            + _rocker(cx, cy + 23, 40, 10, 5.8, hi, st, 1.8)
        )
    if r == 12:
        # First Sergeant: 3 chevrons + 3 rockers + center diamond
        return (
            "".join(_chev(cx, cy - 27 + i * 10, 48, 11, 6.4, hi, st, 1.9, up=True) for i in range(3))
            + f'<polygon points="{_poly(cx, cy+5, 8.2, 4)}" fill="{accent}" stroke="{st}" stroke-width="1.8"/>'
            + _rocker(cx, cy + 10, 48, 10, 5.6, hi, st, 1.7)
            + _rocker(cx, cy + 18, 42, 9.5, 5.4, hi, st, 1.7)
            + _rocker(cx, cy + 25.5, 34, 8.5, 5.2, hi, st, 1.7)
        )
    if r == 13:
        # Sergeant Major: 3 chevrons + 3 rockers + center star
        return (
            "".join(_chev(cx, cy - 27 + i * 10, 48, 11, 6.4, hi, st, 1.9, up=True) for i in range(3))
            + f'<polygon points="{_star(cx, cy+5, 9.0, 4.0, 5)}" fill="{accent}" stroke="{st}" stroke-width="1.7"/>'
            + _rocker(cx, cy + 10, 48, 10, 5.6, hi, st, 1.7)
            + _rocker(cx, cy + 18, 42, 9.5, 5.4, hi, st, 1.7)
            + _rocker(cx, cy + 25.5, 34, 8.5, 5.2, hi, st, 1.7)
        )
    if r == 14:
        # Command Sergeant Major: 3 chevrons + 3 rockers + wreathed star
        return (
            "".join(_chev(cx, cy - 27 + i * 10, 48, 11, 6.4, hi, st, 1.9, up=True) for i in range(3))
            + f'<circle cx="{cx:.1f}" cy="{cy+5:.1f}" r="10.5" fill="none" stroke="{accent}" stroke-width="2.4"/>'
            + f'<polygon points="{_star(cx, cy+5, 8.0, 3.5, 5)}" fill="#ffffff" stroke="{st}" stroke-width="1.4"/>'
            + _rocker(cx, cy + 13, 48, 9.5, 5.4, hi, st, 1.7)
            + _rocker(cx, cy + 20.5, 41, 9.0, 5.2, hi, st, 1.7)
            + _rocker(cx, cy + 27.5, 33, 8.0, 4.8, hi, st, 1.6)
        )
    if 15 <= r <= 18:
        # Warrant Officer .. WO1: vertical bar with 1..4 bold enamel pips
        n = r - 14
        bar = f'<rect x="{cx-10:.1f}" y="{cy-26:.1f}" width="20" height="54" rx="4" fill="#f8fafc" stroke="{st}" stroke-width="2.6"/>'
        step = 44.0 / n
        pips = ""
        for i in range(n):
            py = cy - 21 + i * step
            ph = max(6.5, step - 4.0)
            pips += f'<rect x="{cx-6.5:.1f}" y="{py:.1f}" width="13" height="{ph:.1f}" rx="1.5" fill="{mid}" stroke="{st}" stroke-width="1.4"/>'
        return bar + pips
    if r == 19:
        # Chief Warrant Officer: vertical bar + radiant top star
        return (
            f'<rect x="{cx-10:.1f}" y="{cy-14:.1f}" width="20" height="44" rx="4" fill="#fef08a" stroke="{st}" stroke-width="2.6"/>'
            f'<rect x="{cx-6:.1f}" y="{cy-8:.1f}" width="12" height="10" rx="1.5" fill="{mid}" stroke="{st}" stroke-width="1.2"/>'
            f'<rect x="{cx-6:.1f}" y="{cy+6:.1f}" width="12" height="10" rx="1.5" fill="{mid}" stroke="{st}" stroke-width="1.2"/>'
            f'<polygon points="{_star(cx, cy-25, 11.5, 5, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2"/>'
        )
    if r == 20:
        # Second Lieutenant: 1 radiant gold officer bar
        return (
            f'<rect x="{cx-11:.1f}" y="{cy-25:.1f}" width="22" height="50" rx="3.5" fill="#facc15" stroke="{st}" stroke-width="2.8"/>'
            f'<rect x="{cx-7:.1f}" y="{cy-21:.1f}" width="6" height="42" rx="1.5" fill="#fef9c3" opacity="0.8"/>'
        )
    if r == 21:
        # First Lieutenant: 1 radiant silver/platinum officer bar
        return (
            f'<rect x="{cx-11:.1f}" y="{cy-25:.1f}" width="22" height="50" rx="3.5" fill="#e2e8f0" stroke="{st}" stroke-width="2.8"/>'
            f'<rect x="{cx-7:.1f}" y="{cy-21:.1f}" width="6" height="42" rx="1.5" fill="#ffffff" opacity="0.9"/>'
        )
    if r == 22:
        # Captain: 2 parallel bridged silver bars
        return (
            f'<rect x="{cx-18:.1f}" y="{cy-11:.1f}" width="36" height="6" fill="#94a3b8" stroke="{st}" stroke-width="1.4"/>'
            f'<rect x="{cx-18:.1f}" y="{cy+6:.1f}" width="36" height="6" fill="#94a3b8" stroke="{st}" stroke-width="1.4"/>'
            f'<rect x="{cx-21:.1f}" y="{cy-24:.1f}" width="15" height="48" rx="3" fill="#f1f5f9" stroke="{st}" stroke-width="2.6"/>'
            f'<rect x="{cx+6:.1f}" y="{cy-24:.1f}" width="15" height="48" rx="3" fill="#f1f5f9" stroke="{st}" stroke-width="2.6"/>'
        )
    if r == 23:
        # Major: bold gold oak-leaf / sunburst crest
        return _oak_leaf(cx, cy, 0.96, "#facc15", st)
    if r == 24:
        # Lieutenant Colonel: bold silver/platinum crest
        return _oak_leaf(cx, cy, 1.0, "#f1f5f9", st)
    if r == 25:
        # Colonel: spread tactical eagle crest
        return _eagle_crest(cx, cy, 0.92, "#f8fafc", hi, st)
    if r == 26:
        # Brigadier General: 1 large general star
        return f'<polygon points="{_star(cx, cy, 22, 9.5, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2.8" stroke-linejoin="round"/>'
    if r == 27:
        # Major General: 2 large general stars
        return (
            f'<polygon points="{_star(cx, cy-14, 15.5, 6.8, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2.4" stroke-linejoin="round"/>'
            f'<polygon points="{_star(cx, cy+15, 15.5, 6.8, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2.4" stroke-linejoin="round"/>'
        )
    if r == 28:
        # Lieutenant General: 3 general stars in triangle
        return (
            f'<polygon points="{_star(cx, cy-14, 14, 6.2, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2.2" stroke-linejoin="round"/>'
            f'<polygon points="{_star(cx-15, cy+12, 13.5, 6.0, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2.2" stroke-linejoin="round"/>'
            f'<polygon points="{_star(cx+15, cy+12, 13.5, 6.0, 5)}" fill="#ffffff" stroke="{st}" stroke-width="2.2" stroke-linejoin="round"/>'
        )
    # r == 29: General — 4 bold general stars in radiant diamond
    return (
        f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="25" fill="none" stroke="{accent}" stroke-width="2.2" opacity="0.85"/>'
        f'<polygon points="{_star(cx, cy-16, 11.5, 5.0, 5)}" fill="#fef08a" stroke="{st}" stroke-width="2.0"/>'
        f'<polygon points="{_star(cx-16, cy+2, 11.5, 5.0, 5)}" fill="#fef08a" stroke="{st}" stroke-width="2.0"/>'
        f'<polygon points="{_star(cx+16, cy+2, 11.5, 5.0, 5)}" fill="#fef08a" stroke="{st}" stroke-width="2.0"/>'
        f'<polygon points="{_star(cx, cy+18, 11.5, 5.0, 5)}" fill="#fef08a" stroke="{st}" stroke-width="2.0"/>'
    )


def build_mcc_tour_shield_svgs() -> list[tuple[str, str]]:
    """
    Generates 11x30 distinct original geometric Tour shields.
    r == 0 keeps a clean dark cavity in c_svg for C's firefight_draw_mcc_rank_icon().
    Web sheet (mcc_ranks_sheet.png) renders all 30 distinct, bold insignia per Tour.
    """
    tour_palettes = [
        ("#e09952", "#8b4513", "#271c15", "#140e0a", "#fde68a"),  # Tour 1: Bronze
        ("#e2e8f0", "#475569", "#1e293b", "#0f172a", "#38bdf8"),  # Tour 2: Steel
        ("#fde047", "#a16207", "#27200a", "#141005", "#ffffff"),  # Tour 3: Gold
        ("#38bdf8", "#0369a1", "#0c2238", "#061120", "#fde047"),  # Tour 4: Cobalt
        ("#34d399", "#047857", "#0b2920", "#05140f", "#fef08a"),  # Tour 5: Emerald
        ("#f472b6", "#9d174d", "#2d0c1c", "#16060e", "#fef08a"),  # Tour 6: Plasma Pink
        ("#fb923c", "#c2410c", "#2d1408", "#160a04", "#fef08a"),  # Tour 7: Amber Forge
        ("#c4b5fd", "#5b21b6", "#1e1038", "#0e071c", "#fde047"),  # Tour 8: Indigo
        ("#fca5a5", "#991b1b", "#2e0c0c", "#170505", "#fde047"),  # Tour 9: Crimson
        ("#f1f5f9", "#0ea5e9", "#0f1c2e", "#070e18", "#fde047"),  # Tour 10: Platinum Cyan
        ("#fef08a", "#0ea5e9", "#090f1e", "#04070e", "#7dd3fc"),  # Tour 11: Apex Obsidian
    ]
    svgs: list[tuple[str, str]] = []
    for t in range(11):
        hi, lo, ctop, cbot, accent = tour_palettes[t]
        defs = (
            f'<defs>'
            f'<linearGradient id="sh_{t}" x1="0" y1="0" x2="0.8" y2="1"><stop offset="0%" stop-color="{hi}"/><stop offset="100%" stop-color="{lo}"/></linearGradient>'
            f'<linearGradient id="cav_{t}" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="{ctop}"/><stop offset="100%" stop-color="{cbot}"/></linearGradient>'
            f'</defs>'
        )
        if t in (0, 3, 6):
            outer = '<polygon points="64,6 114,28 106,88 64,122 22,88 14,28"'
        elif t in (1, 4, 7):
            outer = '<polygon points="64,6 116,42 98,116 30,116 12,42"'
        elif t in (2, 5, 8):
            outer = f'<polygon points="{_poly(64, 64, 56, 6)}"'
        else:
            outer = f'<polygon points="{_poly(64, 64, 58, 8, -67.5)}"'

        wings = ""
        if t >= 3:
            wings = (
                f'<polygon points="4,42 26,32 26,76 10,68" fill="url(#sh_{t})" stroke="#090d16" stroke-width="2.6" stroke-linejoin="round"/>'
                f'<polygon points="124,42 102,32 102,76 118,68" fill="url(#sh_{t})" stroke="#090d16" stroke-width="2.6" stroke-linejoin="round"/>'
            )
        if t >= 7:
            wings += f'<polygon points="{_star(64, 64, 62, 48, 8, -67.5)}" fill="url(#sh_{t})" stroke="#090d16" stroke-width="1.8" stroke-linejoin="round"/>'

        base_shield = (
            wings
            + f'{outer} fill="url(#sh_{t})" stroke="#090d16" stroke-width="3.6" stroke-linejoin="round"/>'
            + f'<polygon points="64,16 102,34 95,84 64,110 33,84 26,34" fill="url(#cav_{t})" stroke="{hi}" stroke-width="2.2" stroke-linejoin="round"/>'
        )
        for r in range(30):
            em = _mcc_rank_emblem(r, hi, lo, accent)
            web_svg = (
                f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="256" height="256" '
                f'shape-rendering="geometricPrecision">{defs}{base_shield}{em}</svg>'
            )
            c_svg = (
                f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="256" height="256" '
                f'shape-rendering="geometricPrecision">{defs}{base_shield}</svg>'
                if r == 0 else web_svg
            )
            svgs.append((web_svg, c_svg))
    assert len(svgs) == 330
    return svgs


def quantize_sheet_shared_palette(tiles_32: list[Image.Image]) -> tuple[list[int], list[list[int]]]:
    """Build one shared 256-entry ARGB palette across a list of 32x32 RGBA images."""
    n = len(tiles_32)
    strip = Image.new("RGBA", (32 * n, 32), (0, 0, 0, 0))
    for i, t in enumerate(tiles_32):
        strip.paste(t, (i * 32, 0))
    q = strip.quantize(colors=254, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    pal_raw = q.getpalette()[: 254 * 3]
    pal = [0x00000000]
    for i in range(254):
        if i * 3 + 2 < len(pal_raw):
            r, g, b = pal_raw[i * 3 : i * 3 + 3]
            pal.append((0xFF << 24) | (r << 16) | (g << 8) | b)
        else:
            pal.append(0xFF000000)
    while len(pal) < 256:
        pal.append(0xFF000000)
    q_arr = np.asarray(q, dtype=np.uint8)
    a_arr = np.asarray(strip)[..., 3]
    idx_lists = []
    for i in range(n):
        sub_q = q_arr[:, i * 32 : (i + 1) * 32]
        sub_a = a_arr[:, i * 32 : (i + 1) * 32]
        flat = [0 if sub_a[y, x] < 48 else int(sub_q[y, x]) + 1 for y in range(32) for x in range(32)]
        idx_lists.append(flat)
    return pal, idx_lists


def rasterize_svgs_edge(svgs: list[str], render_size: int = 256, out_size: int = 128) -> list[Image.Image]:
    """Supersampled headless Edge SVG rasterization downsampled with Lanczos for crisp anti-aliased edges."""
    received: dict = {}

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(html_bytes)))
            self.end_headers()
            self.wfile.write(html_bytes)

        def do_POST(self):
            ln = int(self.headers.get("Content-Length", "0"))
            body = self.rfile.read(ln)
            received["data"] = json.loads(body.decode("utf-8"))
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"ok")

        def log_message(self, *a):
            pass

    srv = socketserver.TCPServer(("127.0.0.1", 0), Handler)
    port = srv.server_address[1]
    html = f"""<!DOCTYPE html><html><head><meta charset="utf-8"></head><body><script>
const POST_URL = {json.dumps(f"http://127.0.0.1:{port}/upload")};
const SVGS = {json.dumps(svgs)};
const S = {render_size};
function loadImg(u){{return new Promise((res,rej)=>{{const i=new Image();i.onload=()=>res(i);i.onerror=rej;i.src=u;}});}}
(async function(){{
  const out = [];
  const cv = document.createElement('canvas'); cv.width = S; cv.height = S;
  const ctx = cv.getContext('2d');
  for (const s of SVGS) {{
    const img = await loadImg('data:image/svg+xml;charset=utf-8,' + encodeURIComponent(s));
    ctx.clearRect(0, 0, S, S);
    ctx.drawImage(img, 0, 0, S, S);
    const dataUrl = cv.toDataURL('image/png');
    out.push(dataUrl.split(',')[1]);
  }}
  await fetch(POST_URL, {{method:'POST', headers:{{'Content-Type':'application/json'}}, body:JSON.stringify({{out}})}});
}})();
</script></body></html>"""
    html_bytes = html.encode("utf-8")
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()
    subprocess.run(
        [str(EDGE_PATH), "--headless=new", "--disable-gpu", "--no-first-run", "--window-size=256,256",
         "--virtual-time-budget=30000", "--dump-dom", f"http://127.0.0.1:{port}/"],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    srv.shutdown()
    srv.server_close()

    import io
    imgs = []
    for b64 in received["data"]["out"]:
        im = Image.open(io.BytesIO(base64.b64decode(b64))).convert("RGBA")
        if im.size != (out_size, out_size):
            im = im.resize((out_size, out_size), Image.LANCZOS)
        imgs.append(im)
    return imgs


def write_rank_header(path: Path, tour_pals: list[list[int]], tour_idx: list[list[list[int]]],
                      h3_pal: list[int], h3_idx: list[list[int]]) -> None:
    lines = [
        "/* Auto-generated Original Clean-Room Tour Progression (11x30) & Skill Ranked Emblems (42) */",
        "/* Generated by tools/generate_original_ranks.py - DO NOT EDIT BY HAND */",
        "#ifndef MCC_RANK_ICONS_DATA_H",
        "#define MCC_RANK_ICONS_DATA_H",
        "",
        "static const unsigned long s_mcc_tour_palettes[11][256] = {",
    ]
    for t, pal in enumerate(tour_pals):
        lines.append("    {")
        for off in range(0, 256, 8):
            row = ", ".join(f"0x{pal[off+k]:08X}u" for k in range(8))
            lines.append(f"        {row}{',' if off + 8 < 256 else ''}")
        lines.append(f"    }}{',' if t < 10 else ''}")
    lines += ["};", "", "static const unsigned char s_mcc_rank_icon_indices[11][30][1024] = {"]
    for t in range(11):
        lines.append("    {")
        for r in range(30):
            flat = tour_idx[t][r]
            hexes = ", ".join(str(v) for v in flat)
            lines.append(f"        {{ {hexes} }}{',' if r < 29 else ''}")
        lines.append(f"    }}{',' if t < 10 else ''}")
    lines += ["};", "", "static const unsigned long s_h3_ranked_palette[256] = {"]
    for off in range(0, 256, 8):
        row = ", ".join(f"0x{h3_pal[off+k]:08X}u" for k in range(8))
        lines.append(f"    {row}{',' if off + 8 < 256 else ''}")
    lines += ["};", "", "static const unsigned char s_h3_ranked_icon_indices[42][1024] = {"]
    for r in range(42):
        hexes = ", ".join(str(v) for v in h3_idx[r])
        lines.append(f"    {{ {hexes} }}{',' if r < 41 else ''}")
    lines += ["};", "", "#endif /* MCC_RANK_ICONS_DATA_H */", ""]
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--ce-root", default="", help="Optional external FaberCE repo path to also write mcc_rank_icons_data.h")
    args = ap.parse_args()

    h3_svgs = build_h3_rank_svgs()
    mcc_pairs = build_mcc_tour_shield_svgs()
    mcc_web_svgs = [p[0] for p in mcc_pairs]
    mcc_c_svgs = [p[1] for p in mcc_pairs]

    print("Rasterizing 42 Skill Rank badges via Edge (256->128 Lanczos)...")
    h3_imgs = rasterize_svgs_edge(h3_svgs, 256, 128)
    print("Rasterizing 330 Tour Rank badges via Edge (256->128 Lanczos)...")
    mcc_web_imgs = rasterize_svgs_edge(mcc_web_svgs, 256, 128)
    clean_r0_imgs = rasterize_svgs_edge([mcc_c_svgs[t * 30] for t in range(11)], 256, 128)

    web_dir = ROOT / "web" / "faberlive"
    h3_sheet = Image.new("RGBA", (42 * 128, 128), (0, 0, 0, 0))
    for i, im in enumerate(h3_imgs):
        h3_sheet.paste(im, (i * 128, 0))
    h3_sheet.save(web_dir / "h3_ranked_sheet.png", optimize=True)

    mcc_sheet = Image.new("RGBA", (30 * 128, 11 * 128), (0, 0, 0, 0))
    for idx, im in enumerate(mcc_web_imgs):
        t, r = idx // 30, idx % 30
        mcc_sheet.paste(im, (r * 128, t * 128))
    mcc_sheet.save(web_dir / "mcc_ranks_sheet.png", optimize=True)

    h3_32 = [im.resize((32, 32), Image.LANCZOS) for im in h3_imgs]
    h3_pal, h3_idx = quantize_sheet_shared_palette(h3_32)

    tour_pals, tour_idx = [], []
    for t in range(11):
        t_32 = [clean_r0_imgs[t].resize((32, 32), Image.LANCZOS)] + [
            mcc_web_imgs[t * 30 + r].resize((32, 32), Image.LANCZOS) for r in range(1, 30)
        ]
        t_pal, t_indices = quantize_sheet_shared_palette(t_32)
        tour_pals.append(t_pal)
        tour_idx.append(t_indices)

    targets = [ROOT]
    if args.ce_root:
        targets.append(Path(args.ce_root))
    for repo in targets:
        hdr = repo / "port" / "linux" / "game" / "mcc_rank_icons_data.h"
        write_rank_header(hdr, tour_pals, tour_idx, h3_pal, h3_idx)
        print(f"Wrote {hdr}")


if __name__ == "__main__":
    main()
