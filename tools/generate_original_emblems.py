#!/usr/bin/env python3
"""
Clean-Room Original Emblem Generator for FaberOnline / FaberCE / halostats.cc.

Generates:
- 164 original two-tone vector heraldic & sci-fi emblems (0..163)
- 16 original beveled emblem background plates (0..15; 0 = none)
Outputs:
- web/faberlive/emblems_fg_atlas.png (1024x704 RGBA, exact Faber/halostats channel encoding)
- web/faberlive/emblems_bg_atlas.png (256x256 RGBA)
- FaberCE slim header: port/linux/game/mcc_emblem_nameplate_data.h (when --ce-root supplied)
- Intermediate compressed fg/bg pickle/json for FaberSuite's full header assembly.

Channel encoding matches firefight_hud.c & app.js 1:1:
  fg atlas cell (64x64): R = (cls << 6) | a6  [cls 1=primary, 2=secondary, 3=dark outline], G = lum, B = 0, A = 255
  bg atlas cell (64x64): R = alpha, G = lum (<=24 border, 25..165 shade, >165 spec), B = 0, A = 255
  C blobs: zlib-compressed 128x128x2 arrays matching identical 2-byte layout.
"""

from __future__ import annotations

import argparse
import base64
import http.server
import json
import math
import socketserver
import struct
import subprocess
import sys
import threading
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EDGE_PATH = Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")

# Colors inside SVG to tag layer class unambiguously:
# Primary = #FF1010 (R dominant -> cls=1)
# Secondary = #10FF10 (G dominant -> cls=2)
# Outline/Dark Detail = #1010FF (B dominant -> cls=3)
PRI = "#FF1818"
SEC = "#18FF18"
DRK = "#1828FF"


def _star(cx: float, cy: float, r_out: float, r_in: float, pts: int = 5, rot_deg: float = -90.0) -> str:
    coords = []
    for i in range(pts * 2):
        ang = math.radians(rot_deg + i * (180.0 / pts))
        r = r_out if (i % 2 == 0) else r_in
        coords.append(f"{cx + r * math.cos(ang):.1f},{cy + r * math.sin(ang):.1f}")
    return " ".join(coords)


def _poly(cx: float, cy: float, r: float, sides: int, rot_deg: float = -90.0) -> str:
    coords = []
    for i in range(sides):
        ang = math.radians(rot_deg + i * (360.0 / sides))
        coords.append(f"{cx + r * math.cos(ang):.1f},{cy + r * math.sin(ang):.1f}")
    return " ".join(coords)


def _wrap_svg(inner: str) -> str:
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">{inner}</svg>'


# 24 handcrafted original centerpiece cores (all fit cleanly inside ~24..104 box, 2-tone + dark outline)
def core_wolf() -> str:
    return (
        f'<polygon points="64,22 40,42 28,24 34,58 24,70 46,96 64,106 82,96 104,70 94,58 100,24 88,42" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="64,36 46,56 54,82 64,94 74,82 82,56" fill="{SEC}"/>'
        f'<polygon points="44,54 55,60 48,66" fill="{DRK}"/><polygon points="84,54 73,60 80,66" fill="{DRK}"/>'
        f'<polygon points="58,82 64,90 70,82" fill="{DRK}"/>'
    )


def core_falcon() -> str:
    return (
        f'<path d="M64,20 L78,36 L108,32 L92,58 L104,74 L76,84 L64,108 L52,84 L24,74 L36,58 L20,32 L50,36 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<path d="M64,30 L72,48 L96,46 L76,68 L64,92 L52,68 L32,46 L56,48 Z" fill="{SEC}"/>'
        f'<polygon points="64,22 57,38 64,45 71,38" fill="{DRK}"/>'
    )


def core_anvil() -> str:
    return (
        f'<path d="M22,42 H98 L108,52 L88,60 V82 L102,94 H26 L40,82 V60 L18,48 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<rect x="44" y="54" width="40" height="12" rx="3" fill="{SEC}"/>'
        f'<polygon points="56,22 72,22 68,40 60,40" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
    )


def core_orbital_compass() -> str:
    return (
        f'<ellipse cx="64" cy="64" rx="44" ry="18" transform="rotate(-28 64 64)" fill="none" stroke="{SEC}" stroke-width="7"/>'
        f'<polygon points="{_star(64, 64, 40, 12, 4, -90)}" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<circle cx="64" cy="64" r="10" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
    )


def core_crossed_sabers() -> str:
    return (
        f'<g stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round">'
        f'<polygon points="28,96 36,104 98,36 96,24 84,26 26,88" fill="{PRI}"/>'
        f'<polygon points="100,96 92,104 30,36 32,24 44,26 102,88" fill="{SEC}"/>'
        f'<rect x="26" y="76" width="22" height="7" rx="2" transform="rotate(45 37 79)" fill="{SEC}"/>'
        f'<rect x="80" y="76" width="22" height="7" rx="2" transform="rotate(-45 91 79)" fill="{PRI}"/>'
        f'</g>'
    )


def core_sentinel_eye() -> str:
    return (
        f'<path d="M18,64 Q64,20 110,64 Q64,108 18,64 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<circle cx="64" cy="64" r="22" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="{_poly(64, 64, 11, 6)}" fill="{DRK}"/>'
        f'<circle cx="64" cy="64" r="4" fill="{SEC}"/>'
    )


def core_crown() -> str:
    return (
        f'<path d="M22,88 L18,40 L44,58 L64,26 L84,58 L110,40 L106,88 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<rect x="24" y="88" width="80" height="14" rx="4" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<circle cx="64" cy="62" r="8" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
    )


def core_nova_star() -> str:
    return (
        f'<polygon points="{_star(64, 64, 46, 17, 8, -90)}" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="{_star(64, 64, 24, 9, 4, -45)}" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
    )


def core_dragon() -> str:
    return (
        f'<path d="M30,96 C24,70 36,36 66,22 L84,34 L72,42 L96,46 L82,58 L104,68 L74,76 L88,96 L64,88 L46,104 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<path d="M44,82 C44,58 56,42 74,36 L68,54 L86,64 L62,74 Z" fill="{SEC}"/>'
        f'<circle cx="68" cy="40" r="4" fill="{DRK}"/>'
    )


def core_lion() -> str:
    return (
        f'<polygon points="{_star(64, 62, 44, 30, 12)}" fill="{SEC}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="{_poly(64, 64, 25, 6)}" fill="{PRI}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<polygon points="52,58 60,62 54,67" fill="{DRK}"/><polygon points="76,58 68,62 74,67" fill="{DRK}"/>'
        f'<polygon points="58,74 64,82 70,74" fill="{DRK}"/>'
    )


def core_owl() -> str:
    return (
        f'<path d="M32,26 L48,38 H80 L96,26 L94,72 L64,104 L34,72 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<circle cx="50" cy="54" r="12" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<circle cx="78" cy="54" r="12" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<circle cx="50" cy="54" r="4.5" fill="{DRK}"/><circle cx="78" cy="54" r="4.5" fill="{DRK}"/>'
        f'<polygon points="58,64 70,64 64,78" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
    )


def core_shark() -> str:
    return (
        f'<path d="M22,74 Q48,44 62,22 L68,48 Q90,52 108,68 Q84,88 54,90 L38,104 L42,84 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<path d="M54,68 L94,68 L74,80 Z" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
        f'<circle cx="80" cy="58" r="4" fill="{DRK}"/>'
    )


def core_scorpion() -> str:
    return (
        f'<path d="M64,102 C92,102 104,78 96,50 C92,34 78,24 64,22 C74,30 82,42 82,58 C82,76 74,86 64,88 C54,86 46,76 46,58 L30,42 L22,52 L34,72 L24,84 L38,94 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="56,42 72,42 68,84 60,84" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
    )


def core_lightning() -> str:
    return (
        f'<polygon points="72,18 32,68 58,68 48,110 96,54 68,54" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="68,30 46,62 64,62 56,92 84,60 66,60" fill="{SEC}"/>'
    )


def core_anchor() -> str:
    return (
        f'<circle cx="64" cy="28" r="9" fill="none" stroke="{SEC}" stroke-width="5"/>'
        f'<rect x="59" y="34" width="10" height="58" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>'
        f'<rect x="42" y="46" width="44" height="9" rx="3" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<path d="M26,72 C30,98 48,106 64,106 C80,106 98,98 102,72 L90,68 C86,88 74,94 64,94 C54,94 42,88 38,68 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5"/>'
    )


def core_rocket() -> str:
    return (
        f'<path d="M64,18 C80,36 82,68 74,88 H54 C46,68 48,36 64,18 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="50,68 34,92 52,86" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<polygon points="78,68 94,92 76,86" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<circle cx="64" cy="50" r="9" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<polygon points="56,92 72,92 64,110" fill="{SEC}"/>'
    )


def core_shield_crest() -> str:
    return (
        f'<path d="M26,24 H102 V62 C102,88 64,108 64,108 C64,108 26,88 26,62 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<path d="M38,36 H90 V60 C90,78 64,93 64,93 C64,93 38,78 38,60 Z" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<polygon points="64,44 74,64 64,82 54,64" fill="{PRI}" stroke="{DRK}" stroke-width="2.5"/>'
    )


def core_bio_atom() -> str:
    return (
        f'<ellipse cx="64" cy="64" rx="42" ry="16" fill="none" stroke="{PRI}" stroke-width="6"/>'
        f'<ellipse cx="64" cy="64" rx="42" ry="16" transform="rotate(60 64 64)" fill="none" stroke="{SEC}" stroke-width="6"/>'
        f'<ellipse cx="64" cy="64" rx="42" ry="16" transform="rotate(-60 64 64)" fill="none" stroke="{PRI}" stroke-width="6"/>'
        f'<circle cx="64" cy="64" r="11" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
    )


def core_skull_cyber() -> str:
    return (
        f'<polygon points="44,24 84,24 98,46 92,74 78,84 78,100 50,100 50,84 36,74 30,46" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="40,50 56,54 54,66 40,62" fill="{DRK}"/>'
        f'<polygon points="88,50 72,54 74,66 88,62" fill="{DRK}"/>'
        f'<polygon points="64,66 58,78 70,78" fill="{SEC}"/>'
        f'<rect x="54" y="88" width="20" height="8" rx="2" fill="{SEC}"/>'
    )


def core_card_suit(kind: int) -> str:
    k = kind % 4
    if k == 0:  # Spade
        return (
            f'<path d="M64,20 C84,42 100,56 100,72 C100,86 86,92 74,84 L82,106 H46 L54,84 C42,92 28,86 28,72 C28,56 44,42 64,20 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
            f'<polygon points="{_poly(64, 62, 14, 4)}" fill="{SEC}"/>'
        )
    if k == 1:  # Diamond
        return (
            f'<polygon points="64,18 102,64 64,110 26,64" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
            f'<polygon points="64,36 84,64 64,92 44,64" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        )
    if k == 2:  # Trident
        return (
            f'<path d="M36,36 V66 Q36,80 58,80 V106 H70 V80 Q92,80 92,66 V36 L80,46 V64 H70 V22 L64,16 L58,22 V64 H48 V46 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
            f'<circle cx="64" cy="48" r="8" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
        )
    # Winged Blade
    return (
        f'<polygon points="64,18 74,40 106,36 86,58 98,74 72,76 64,108 56,76 30,74 42,58 22,36 54,40" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="64,26 70,66 64,98 58,66" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
    )


CORES = [
    core_wolf, core_falcon, core_anvil, core_orbital_compass,
    core_crossed_sabers, core_sentinel_eye, core_crown, core_nova_star,
    core_dragon, core_lion, core_owl, core_shark,
    core_scorpion, core_lightning, core_anchor, core_rocket,
    core_shield_crest, core_bio_atom, core_skull_cyber,
    lambda: core_card_suit(0), lambda: core_card_suit(1),
    lambda: core_card_suit(2), lambda: core_card_suit(3),
    lambda: (
        f'<polygon points="{_poly(64, 64, 40, 6)}" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="{_star(64, 64, 24, 10, 6)}" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
    ),
]


# Outer structural accents so every combination of (core, frame, overlay) is visually distinct
def _outer_frame(idx: int) -> str:
    if idx == 0:
        return ""
    if idx == 1:
        return f'<circle cx="64" cy="64" r="54" fill="none" stroke="{SEC}" stroke-width="5"/>'
    if idx == 2:
        return f'<polygon points="{_poly(64, 64, 56, 6)}" fill="none" stroke="{SEC}" stroke-width="5"/>'
    if idx == 3:
        return f'<polygon points="{_poly(64, 64, 56, 8, -67.5)}" fill="none" stroke="{PRI}" stroke-width="5"/>'
    if idx == 4:
        return (
            f'<path d="M22,40 A48,48 0 0,1 106,40" fill="none" stroke="{SEC}" stroke-width="6" stroke-linecap="round"/>'
            f'<path d="M22,88 A48,48 0 0,0 106,88" fill="none" stroke="{SEC}" stroke-width="6" stroke-linecap="round"/>'
        )
    if idx == 5:
        return (
            f'<polygon points="14,64 26,34 26,94" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
            f'<polygon points="114,64 102,34 102,94" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
        )
    return (
        f'<polygon points="{_poly(64, 64, 56, 4)}" fill="none" stroke="{SEC}" stroke-width="4.5"/>'
        f'<circle cx="64" cy="12" r="5" fill="{PRI}"/><circle cx="64" cy="116" r="5" fill="{PRI}"/>'
    )


def _rank_chevrons_or_pips(variant: int) -> str:
    if variant == 0:
        return ""
    if variant == 1:
        return f'<circle cx="64" cy="14" r="5" fill="{SEC}" stroke="{DRK}" stroke-width="2"/>'
    if variant == 2:
        return f'<polygon points="48,18 64,8 80,18 64,14" fill="{PRI}" stroke="{DRK}" stroke-width="2"/>'
    return f'<polygon points="{_star(64, 14, 7, 3, 4)}" fill="{SEC}" stroke="{DRK}" stroke-width="1.5"/>'


def build_emblem_svgs() -> list[str]:
    svgs: list[str] = []
    # First 24 are pure clean iconic silhouettes without extra outer clutter (matches Board 2 top row)
    for i in range(24):
        svgs.append(_wrap_svg(CORES[i]()))
    # Remaining 140 slots (24..163) systematically vary core x frame x top pip + subtle scale
    for slot in range(24, 164):
        idx = slot - 24
        c_idx = idx % len(CORES)
        f_idx = 1 + ((idx // len(CORES)) % 6)
        v_idx = (idx // (len(CORES) * 6)) % 4
        # Slight scale down of core so outer frame never crowds
        inner = (
            _outer_frame(f_idx)
            + _rank_chevrons_or_pips(v_idx)
            + f'<g transform="translate(64,64) scale(0.76) translate(-64,-64)">{CORES[c_idx]()}</g>'
        )
        svgs.append(_wrap_svg(inner))
    assert len(svgs) == 164
    return svgs


def build_background_svgs() -> list[str]:
    # Index 0 is empty ("None")
    bgs: list[str] = [""]
    shapes = [
        '<circle cx="64" cy="64" r="56" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        f'<polygon points="{_poly(64, 64, 58, 6)}" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        f'<polygon points="{_poly(64, 64, 58, 8, -67.5)}" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        f'<polygon points="{_poly(64, 64, 58, 4)}" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        '<path d="M18,20 H110 V72 C110,100 64,118 64,118 C64,118 18,100 18,72 Z" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        '<rect x="14" y="14" width="100" height="100" rx="18" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        f'<polygon points="{_star(64, 64, 60, 44, 10)}" fill="#CCCCCC" stroke="#181818" stroke-width="5"/>',
        f'<polygon points="{_star(64, 64, 60, 28, 4)}" fill="#CCCCCC" stroke="#181818" stroke-width="5"/>',
        '<circle cx="64" cy="64" r="56" fill="#AAAAAA" stroke="#181818" stroke-width="6"/><circle cx="64" cy="64" r="40" fill="#EEEEEE"/>',
        f'<polygon points="{_poly(64, 64, 58, 6)}" fill="#999999" stroke="#181818" stroke-width="6"/><polygon points="{_poly(64, 64, 42, 6)}" fill="#EEEEEE"/>',
        '<rect x="14" y="24" width="100" height="80" rx="10" fill="#BBBBBB" stroke="#181818" stroke-width="6"/><rect x="14" y="48" width="100" height="32" fill="#FFFFFF"/>',
        '<ellipse cx="64" cy="64" rx="58" ry="44" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        '<polygon points="14,16 114,16 114,88 64,116 14,88" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        '<path d="M64,10 L114,44 L96,110 H32 L14,44 Z" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
        f'<polygon points="{_star(64, 64, 60, 46, 6)}" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>',
    ]
    for s in shapes:
        bgs.append(_wrap_svg(s))
    assert len(bgs) == 16
    return bgs


def make_png_rgba(w: int, h: int, rgba_bytes: bytes) -> bytes:
    def chunk(tag: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)

    raw_rows = bytearray()
    stride = w * 4
    for y in range(h):
        raw_rows.append(0)
        raw_rows.extend(rgba_bytes[y * stride : (y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), 9)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")


def build_html(post_url: str, fg_svgs: list[str], bg_svgs: list[str]) -> str:
    return f"""<!DOCTYPE html><html><head><meta charset="utf-8"></head><body><script>
const POST_URL = {json.dumps(post_url)};
const FG_SVGS = {json.dumps(fg_svgs)};
const BG_SVGS = {json.dumps(bg_svgs)};

function loadImg(url) {{
  return new Promise((resolve, reject) => {{
    const img = new Image();
    img.onload = () => resolve(img);
    img.onerror = e => reject(e);
    img.src = url;
  }});
}}
function b64FromBytes(u8) {{
  let s = '';
  for (let i = 0; i < u8.length; i += 8192)
    s += String.fromCharCode.apply(null, u8.subarray(i, Math.min(u8.length, i + 8192)));
  return btoa(s);
}}

async function bakeFg(svgStr) {{
  const OUT = 128;
  const img = await loadImg('data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svgStr));
  const cv = document.createElement('canvas');
  cv.width = OUT; cv.height = OUT;
  const ctx = cv.getContext('2d');
  ctx.clearRect(0, 0, OUT, OUT);
  ctx.drawImage(img, 0, 0, OUT, OUT);
  const od = ctx.getImageData(0, 0, OUT, OUT).data;
  const packed = new Uint8Array(OUT * OUT * 2);
  for (let y = 0; y < OUT; y++) {{
    const bevelY = 1.0 - (y / (OUT - 1)) * 0.24;
    for (let x = 0; x < OUT; x++) {{
      const o = (y * OUT + x) * 4;
      const r = od[o], g = od[o+1], b = od[o+2], a = od[o+3];
      if (a < 18) {{ packed[(y*OUT+x)*2] = 0; packed[(y*OUT+x)*2+1] = 0; continue; }}
      let cls = 1;
      if (b > r && b > g) cls = 3;
      else if (g > r) cls = 2;
      const a6 = Math.min(63, Math.max(1, Math.round((a / 255.0) * 63)));
      const lum = (cls === 3) ? 18 : Math.min(255, Math.max(150, Math.round(252 * bevelY)));
      packed[(y*OUT+x)*2] = (cls << 6) | a6;
      packed[(y*OUT+x)*2+1] = lum;
    }}
  }}
  return b64FromBytes(packed);
}}

async function bakeBg(svgStr) {{
  const OUT = 128;
  if (!svgStr) return '';
  const img = await loadImg('data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svgStr));
  const cv = document.createElement('canvas');
  cv.width = OUT; cv.height = OUT;
  const ctx = cv.getContext('2d');
  ctx.clearRect(0, 0, OUT, OUT);
  ctx.drawImage(img, 0, 0, OUT, OUT);
  const od = ctx.getImageData(0, 0, OUT, OUT).data;
  const packed = new Uint8Array(OUT * OUT * 2);
  for (let y = 0; y < OUT; y++) {{
    const bevelY = 1.0 - (y / (OUT - 1)) * 0.18;
    for (let x = 0; x < OUT; x++) {{
      const o = (y * OUT + x) * 4;
      const r = od[o], g = od[o+1], b = od[o+2], a = od[o+3];
      const rawLum = Math.round((r*0.3 + g*0.59 + b*0.11));
      const lum = (rawLum <= 40) ? 16 : Math.min(255, Math.round(rawLum * bevelY));
      packed[(y*OUT+x)*2] = a;
      packed[(y*OUT+x)*2+1] = lum;
    }}
  }}
  return b64FromBytes(packed);
}}

(async function main() {{
  const fgList = [], bgList = [];
  for (const s of FG_SVGS) fgList.push(await bakeFg(s));
  for (const s of BG_SVGS) bgList.push(await bakeBg(s));
  await fetch(POST_URL, {{
    method: 'POST',
    headers: {{ 'Content-Type': 'application/json' }},
    body: JSON.stringify({{ fgList, bgList }})
  }});
}})().catch(err => {{
  fetch(POST_URL + '?err=1', {{ method: 'POST', body: String(err && err.stack || err) }});
}});
</script></body></html>"""


def write_ce_slim_header(out_header: Path, fg_blobs: list[tuple[bytes, int]], bg_blobs: list[tuple[bytes, int] | None]) -> None:
    lines = [
        f"/* Auto-generated Original Clean-Room Multi-Layer Emblems ({len(fg_blobs)}) & Backgrounds ({len(bg_blobs)}) */",
        "/* Generated by tools/generate_original_emblems.py - DO NOT EDIT BY HAND */",
        "#ifndef MCC_EMBLEM_NAMEPLATE_DATA_H",
        "#define MCC_EMBLEM_NAMEPLATE_DATA_H",
        "",
        "struct mcc_compressed_blob {",
        "    unsigned char const *data;",
        "    unsigned long comp_size;",
        "    unsigned long raw_size;",
        "};",
        "",
    ]

    def emit(arr_name: str, items: list[tuple[bytes, int] | None]) -> None:
        entries = []
        for idx, item in enumerate(items):
            if item is None:
                entries.append("    { NULL, 0UL, 0UL }")
                continue
            comp, raw_len = item
            sym = f"s_{arr_name}_blob_{idx}"
            lines.append(f"static unsigned char const {sym}[{len(comp)}] = {{")
            for off in range(0, len(comp), 16):
                chunk = ", ".join(f"0x{b:02X}u" for b in comp[off : off + 16])
                comma = "," if off + 16 < len(comp) else ""
                lines.append(f"    {chunk}{comma}")
            lines.append("};")
            entries.append(f"    {{ {sym}, {len(comp)}UL, {raw_len}UL }}")
        lines.append("")
        lines.append(f"static struct mcc_compressed_blob const {arr_name}[{len(items)}] = {{")
        lines.append(",\n".join(entries))
        lines.append("};")
        lines.append("")

    emit("mcc_emblem_fg", fg_blobs)
    emit("mcc_emblem_bg", bg_blobs)
    lines.append("#endif /* MCC_EMBLEM_NAMEPLATE_DATA_H */")
    lines.append("")
    out_header.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--ce-root", default=str(Path(r"C:\Users\LeviB\Projects\FaberCE\FaberCE - Testing")))
    ap.add_argument("--cache-json", default="")
    args = ap.parse_args()

    fg_svgs = build_emblem_svgs()
    bg_svgs = build_background_svgs()

    received: dict = {}

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            payload = html_bytes
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)

        def do_POST(self):
            ln = int(self.headers.get("Content-Length", "0"))
            body = self.rfile.read(ln)
            if "err=1" in self.path:
                received["error"] = body.decode("utf-8", errors="replace")
            else:
                received["data"] = json.loads(body.decode("utf-8"))
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"ok")

        def log_message(self, *a):
            pass

    srv = socketserver.TCPServer(("127.0.0.1", 0), Handler)
    port = srv.server_address[1]
    html_bytes = build_html(f"http://127.0.0.1:{port}/upload", fg_svgs, bg_svgs).encode("utf-8")
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()

    subprocess.run(
        [
            str(EDGE_PATH), "--headless=new", "--disable-gpu", "--no-first-run",
            "--window-size=256,256", "--virtual-time-budget=12000", "--dump-dom",
            f"http://127.0.0.1:{port}/",
        ],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    srv.shutdown()
    srv.server_close()

    if "error" in received:
        raise RuntimeError(received["error"])
    data = received["data"]

    web_dir = ROOT / "web" / "faberlive"
    web_dir.mkdir(parents=True, exist_ok=True)

    # Export 1024x704 fg atlas & 256x256 bg atlas
    tile = 64
    fg_cols = 16
    fg_rows = (len(data["fgList"]) + fg_cols - 1) // fg_cols
    fg_w, fg_h = fg_cols * tile, fg_rows * tile
    fg_rgba = bytearray(fg_w * fg_h * 4)
    fg_blobs: list[tuple[bytes, int]] = []
    for idx, b64 in enumerate(data["fgList"]):
        raw = base64.b64decode(b64)
        fg_blobs.append((zlib.compress(raw, 9), len(raw)))
        tx, ty = (idx % fg_cols) * tile, (idx // fg_cols) * tile
        for y in range(tile):
            sy = y * 2
            for x in range(tile):
                sx = x * 2
                si = (sy * 128 + sx) * 2
                di = ((ty + y) * fg_w + (tx + x)) * 4
                fg_rgba[di] = raw[si]
                fg_rgba[di + 1] = raw[si + 1]
                fg_rgba[di + 2] = 0
                fg_rgba[di + 3] = 255
    (web_dir / "emblems_fg_atlas.png").write_bytes(make_png_rgba(fg_w, fg_h, bytes(fg_rgba)))

    bg_w, bg_h = 4 * tile, 4 * tile
    bg_rgba = bytearray(bg_w * bg_h * 4)
    bg_blobs: list[tuple[bytes, int] | None] = []
    for idx, b64 in enumerate(data["bgList"]):
        tx, ty = (idx % 4) * tile, (idx // 4) * tile
        if not b64:
            bg_blobs.append(None)
            for y in range(tile):
                for x in range(tile):
                    bg_rgba[((ty + y) * bg_w + (tx + x)) * 4 + 3] = 255
            continue
        raw = base64.b64decode(b64)
        bg_blobs.append((zlib.compress(raw, 9), len(raw)))
        for y in range(tile):
            sy = y * 2
            for x in range(tile):
                sx = x * 2
                si = (sy * 128 + sx) * 2
                di = ((ty + y) * bg_w + (tx + x)) * 4
                bg_rgba[di] = raw[si]
                bg_rgba[di + 1] = raw[si + 1]
                bg_rgba[di + 2] = 0
                bg_rgba[di + 3] = 255
    (web_dir / "emblems_bg_atlas.png").write_bytes(make_png_rgba(bg_w, bg_h, bytes(bg_rgba)))

    ce_hdr = Path(args.ce_root) / "port" / "linux" / "game" / "mcc_emblem_nameplate_data.h"
    write_ce_slim_header(ce_hdr, fg_blobs, bg_blobs)

    if args.cache_json:
        Path(args.cache_json).write_text(json.dumps(data), encoding="utf-8")

    print(f"Generated 164 clean-room emblems + 16 backgrounds -> {web_dir} and {ce_hdr}")


if __name__ == "__main__":
    main()
