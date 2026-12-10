#!/usr/bin/env python3
"""
Clean-Room Original Rank Insignia Generator for FaberOnline / FaberCE / halostats.cc.

Generates:
- 42 original Skill Rank badges (128x128) -> web/faberlive/h3_ranked_sheet.png (5376x128)
- 11x30 original Tour Rank shields (128x128) -> web/faberlive/mcc_ranks_sheet.png (3840x1408)
- Quantized 32x32 indexed C header -> port/linux/game/mcc_rank_icons_data.h (both FaberSuite & FaberCE)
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
        coords.append(f"{cx + r * math.cos(ang):.1f},{cy + r * math.sin(ang):.1f}")
    return " ".join(coords)


def _poly(cx: float, cy: float, r: float, sides: int, rot_deg: float = -90.0) -> str:
    return " ".join(
        f"{cx + r * math.cos(math.radians(rot_deg + i * (360.0 / sides))):.1f},"
        f"{cy + r * math.sin(math.radians(rot_deg + i * (360.0 / sides))):.1f}"
        for i in range(sides)
    )


def _chev(cx: float, cy: float, w: float, h: float, thick: float, fill: str, stroke: str = "#111827") -> str:
    hw = w * 0.5
    return (
        f'<polygon points="{cx-hw:.1f},{cy-h*0.4:.1f} {cx:.1f},{cy+h*0.45:.1f} {cx+hw:.1f},{cy-h*0.4:.1f} '
        f'{cx+hw:.1f},{cy-h*0.4+thick:.1f} {cx:.1f},{cy+h*0.45+thick:.1f} {cx-hw:.1f},{cy-h*0.4+thick:.1f}" '
        f'fill="{fill}" stroke="{stroke}" stroke-width="2.5" stroke-linejoin="round"/>'
    )


def build_h3_rank_svgs() -> list[str]:
    """42 distinct original sci-fi military skill rank insignia (128x128 SVGs)."""
    defs = (
        '<defs>'
        '<linearGradient id="bronze" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#f5c28c"/><stop offset="50%" stop-color="#c47a3b"/><stop offset="100%" stop-color="#7c4519"/></linearGradient>'
        '<linearGradient id="silver" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#f8fafc"/><stop offset="50%" stop-color="#94a3b8"/><stop offset="100%" stop-color="#475569"/></linearGradient>'
        '<linearGradient id="gold" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#fef08a"/><stop offset="50%" stop-color="#eab308"/><stop offset="100%" stop-color="#854d0e"/></linearGradient>'
        '<linearGradient id="cobalt" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#7dd3fc"/><stop offset="50%" stop-color="#0284c7"/><stop offset="100%" stop-color="#0f172a"/></linearGradient>'
        '<linearGradient id="emerald" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#86efac"/><stop offset="50%" stop-color="#10b981"/><stop offset="100%" stop-color="#064e3b"/></linearGradient>'
        '<linearGradient id="crimson" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#fca5a5"/><stop offset="50%" stop-color="#dc2626"/><stop offset="100%" stop-color="#450a0a"/></linearGradient>'
        '<linearGradient id="obsidian" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#e0f2fe"/><stop offset="45%" stop-color="#38bdf8"/><stop offset="100%" stop-color="#0f172a"/></linearGradient>'
        '</defs>'
    )
    svgs = []
    for r in range(42):
        inner = []
        if r == 0:
            inner.append(_chev(64, 58, 66, 26, 14, "url(#bronze)"))
        elif r < 5:
            cnt = 1 if r <= 2 else 2
            grad = "url(#silver)" if (r % 2 == 0) else "url(#bronze)"
            for i in range(cnt):
                inner.append(_chev(64, 48 + i * 20, 70, 22, 12, grad))
            if r in (2, 4):
                inner.append(f'<polygon points="{_poly(64, 28, 10, 4)}" fill="url(#gold)" stroke="#111827" stroke-width="2.5"/>')
        elif r < 10:
            base = r - 4
            chevs = min(3, 1 + (base - 1) // 2)
            for i in range(chevs):
                inner.append(_chev(64, 34 + i * 16, 74, 20, 11, "url(#silver)"))
            rockers = 1 if base in (2, 4, 5) else 0
            if rockers:
                inner.append('<path d="M28,84 Q64,104 100,84 L96,96 Q64,114 32,96 Z" fill="url(#silver)" stroke="#111827" stroke-width="2.5"/>')
            if base == 5:
                inner.append(f'<polygon points="{_star(64, 72, 11, 5, 5)}" fill="url(#gold)" stroke="#111827" stroke-width="2"/>')
        elif r < 14:
            # Gunnery -> Master Sgt: hex backing + chevrons + pips
            grade = r - 10
            inner.append(f'<polygon points="{_poly(64, 64, 52, 6)}" fill="#1e293b" stroke="url(#silver)" stroke-width="4"/>')
            for i in range(3):
                inner.append(_chev(64, 32 + i * 14, 62, 18, 9, "url(#gold)"))
            for p in range(grade + 1):
                px = 64 + (p - grade * 0.5) * 16
                inner.append(f'<polygon points="{_poly(px, 92, 6.5, 4)}" fill="#38bdf8" stroke="#0f172a" stroke-width="2"/>')
        elif r < 22:
            # Lt / Captain: Kite / Diamond shield with vertical/diagonal bars & wings
            tier = r - 14
            is_capt = tier >= 4
            grade = tier % 4
            shield_col = "url(#cobalt)" if not is_capt else "url(#emerald)"
            inner.append(f'<polygon points="64,12 110,48 94,110 34,110 18,48" fill="{shield_col}" stroke="#e2e8f0" stroke-width="3.5"/>')
            inner.append(f'<polygon points="64,20 100,50 87,102 41,102 28,50" fill="#0f172a" opacity="0.55"/>')
            bars = 1 + (grade // 2)
            for b in range(bars):
                bx = 64 + (b - (bars - 1) * 0.5) * 18
                inner.append(f'<rect x="{bx-6:.1f}" y="36" width="12" height="44" rx="2" fill="url(#gold)" stroke="#111827" stroke-width="2.5"/>')
            if grade % 2 == 1:
                inner.append(f'<polygon points="10,56 30,44 30,74" fill="url(#gold)" stroke="#111827" stroke-width="2"/>')
                inner.append(f'<polygon points="118,56 98,44 98,74" fill="url(#gold)" stroke="#111827" stroke-width="2"/>')
            inner.append(f'<polygon points="{_star(64, 94, 9, 4, 5)}" fill="#f8fafc"/>')
        elif r < 30:
            # Major / Commander: Gold wings + faceted shield
            tier = r - 22
            is_cmd = tier >= 4
            grade = tier % 4
            wing_col = "url(#gold)" if not is_cmd else "url(#cobalt)"
            inner.append(f'<path d="M12,38 L44,50 L44,86 L18,68 Z M116,38 L84,50 L84,86 L110,68 Z" fill="{wing_col}" stroke="#111827" stroke-width="3" stroke-linejoin="round"/>')
            inner.append(f'<polygon points="{_poly(64, 62, 34, 6)}" fill="url(#gold)" stroke="#111827" stroke-width="3.5"/>')
            inner.append(f'<polygon points="{_poly(64, 62, 24, 6)}" fill="#0f172a"/>')
            inner.append(f'<polygon points="{_star(64, 62, 16, 7, 5 if not is_cmd else 6)}" fill="url(#cobalt)" stroke="#f8fafc" stroke-width="2"/>')
            for g in range(grade):
                gx = 64 + (g - (grade - 1) * 0.5) * 16
                inner.append(f'<circle cx="{gx:.1f}" cy="106" r="5" fill="url(#gold)" stroke="#111827" stroke-width="2"/>')
        elif r < 38:
            # Colonel / Brigadier: Crimson & Gold octagonal eagle-shield crest
            tier = r - 30
            is_brig = tier >= 4
            grade = tier % 4
            fill_col = "url(#crimson)" if not is_brig else "url(#gold)"
            inner.append(f'<path d="M10,32 L42,46 L42,88 L16,74 Z M118,32 L86,46 L86,88 L112,74 Z" fill="url(#gold)" stroke="#111827" stroke-width="3"/>')
            inner.append(f'<polygon points="{_poly(64, 62, 38, 8, -67.5)}" fill="{fill_col}" stroke="#f8fafc" stroke-width="3"/>')
            inner.append(f'<polygon points="{_poly(64, 62, 26, 8, -67.5)}" fill="#111827"/>')
            inner.append(f'<polygon points="{_star(64, 62, 18, 7, 8)}" fill="url(#silver)" stroke="#f8fafc" stroke-width="1.5"/>')
            for g in range(grade + 1):
                gx = 64 + (g - grade * 0.5) * 15
                inner.append(f'<polygon points="{_poly(gx, 108, 6, 4)}" fill="#38bdf8" stroke="#0f172a" stroke-width="1.8"/>')
        else:
            # General Grades 1..4: Radiant Obsidian & Cyan Apex Star Crest
            grade = r - 38
            inner.append(f'<polygon points="{_star(64, 64, 58, 42, 8)}" fill="url(#gold)" stroke="#0f172a" stroke-width="3"/>')
            inner.append(f'<polygon points="{_poly(64, 64, 42, 6)}" fill="url(#obsidian)" stroke="#e0f2fe" stroke-width="3"/>')
            inner.append(f'<polygon points="{_poly(64, 64, 28, 6)}" fill="#090f1d"/>')
            inner.append(f'<polygon points="{_star(64, 64, 22, 8, 4)}" fill="#7dd3fc" stroke="#ffffff" stroke-width="2"/>')
            for g in range(grade + 1):
                gx = 64 + (g - grade * 0.5) * 16
                inner.append(f'<polygon points="{_star(gx, 110, 6.5, 2.8, 5)}" fill="#fde047" stroke="#0f172a" stroke-width="1.5"/>')
        svgs.append(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">{defs}{"".join(inner)}</svg>')
    assert len(svgs) == 42
    return svgs


def build_mcc_tour_shield_svgs() -> list[str]:
    """
    Generates 11x30 distinct original geometric Tour shields.
    IMPORTANT: Dark interior cavity sits cleanly around normalized (40..88, 32..82)
    so C's firefight_draw_mcc_rank_icon() reads cav_top/cav_bot cleanly and overlays crisp rank stars!
    For the Web sheet (mcc_ranks_sheet.png), we also render subtle tier bars/stars around/in the badge.
    """
    tour_palettes = [
        ("#cd7f32", "#78350f", "#271c15", "#140e0a"),  # Tour 1: Bronze
        ("#cbd5e1", "#475569", "#1e293b", "#0f172a"),  # Tour 2: Steel
        ("#facc15", "#a16207", "#27200a", "#141005"),  # Tour 3: Gold
        ("#38bdf8", "#0369a1", "#0c2238", "#061120"),  # Tour 4: Cobalt
        ("#34d399", "#047857", "#0b2920", "#05140f"),  # Tour 5: Emerald
        ("#f472b6", "#9d174d", "#2d0c1c", "#16060e"),  # Tour 6: Plasma Pink
        ("#fb923c", "#c2410c", "#2d1408", "#160a04"),  # Tour 7: Amber Forge
        ("#a78bfa", "#5b21b6", "#1e1038", "#0e071c"),  # Tour 8: Indigo
        ("#f87171", "#991b1b", "#2e0c0c", "#170505"),  # Tour 9: Crimson
        ("#e2e8f0", "#0ea5e9", "#0f1c2e", "#070e18"),  # Tour 10: Platinum Cyan
        ("#fde047", "#38bdf8", "#090f1e", "#04070e"),  # Tour 11: Apex Obsidian
    ]
    svgs = []
    for t in range(11):
        hi, lo, ctop, cbot = tour_palettes[t]
        defs = (
            f'<defs>'
            f'<linearGradient id="sh_{t}" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="{hi}"/><stop offset="100%" stop-color="{lo}"/></linearGradient>'
            f'<linearGradient id="cav_{t}" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="{ctop}"/><stop offset="100%" stop-color="{cbot}"/></linearGradient>'
            f'</defs>'
        )
        # Distinct outer shield silhouette per Tour
        if t in (0, 3, 6):
            outer = '<polygon points="64,8 112,30 104,88 64,120 24,88 16,30"'
        elif t in (1, 4, 7):
            outer = '<polygon points="64,6 116,44 96,114 32,114 12,44"'
        elif t in (2, 5, 8):
            outer = f'<polygon points="{_poly(64, 64, 54, 6)}"'
        else:
            outer = f'<polygon points="{_poly(64, 64, 56, 8, -67.5)}"'

        wings = ""
        if t >= 3:
            wings = (
                f'<polygon points="6,42 26,34 26,76 12,68" fill="url(#sh_{t})" stroke="#090d16" stroke-width="2.5"/>'
                f'<polygon points="122,42 102,34 102,76 116,68" fill="url(#sh_{t})" stroke="#090d16" stroke-width="2.5"/>'
            )
        if t >= 7:
            wings += f'<polygon points="{_star(64, 64, 62, 48, 8)}" fill="url(#sh_{t})" opacity="0.55"/>'

        base_shield = (
            wings
            + f'{outer} fill="url(#sh_{t})" stroke="#090d16" stroke-width="3.5" stroke-linejoin="round"/>'
            + f'<polygon points="64,18 98,36 92,82 64,106 36,82 30,36" fill="url(#cav_{t})" stroke="{hi}" stroke-width="2"/>'
        )
        for r in range(30):
            # Subtle inner rank progression pip/chevron/star inside cavity for the web sheet
            tier_grp = r // 5  # 0..5
            sub = (r % 5) + 1
            em = ""
            for i in range(tier_grp + 1):
                y_off = 52 + (i - tier_grp * 0.5) * 10
                em += _chev(64, y_off, 42, 10, 4.5, hi, "#090d16")
            if r >= 15:
                em += f'<polygon points="{_star(64, 34, 8, 3.5, 5)}" fill="#f8fafc"/>'
            for s in range(sub):
                sx = 64 + (s - (sub - 1) * 0.5) * 9
                em += f'<circle cx="{sx:.1f}" cy="92" r="2.6" fill="{hi}"/>'
            # Index r=0 has clean cavity around (40..88, 32..80) for C extraction, while web sheet gets crisp emblem!
            web_svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">{defs}{base_shield}{em}</svg>'
            c_svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">{defs}{base_shield}</svg>' if r == 0 else web_svg
            svgs.append((web_svg, c_svg))
    assert len(svgs) == 330
    return svgs


def quantize_to_argb_indices(im_32: Image.Image) -> tuple[list[int], list[int]]:
    """Quantize a 32x32 RGBA tile into a <=256 ARGB palette + 1024 uint8 indices (index 0 = transparent)."""
    arr = np.asarray(im_32.convert("RGBA"))
    # Preserve transparent pixels as index 0
    rgb_im = im_32.convert("RGBA")
    q = rgb_im.quantize(colors=254, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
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
    q_idx = np.asarray(q, dtype=np.uint8)
    alpha = arr[..., 3]
    out_idx = []
    for y in range(32):
        for x in range(32):
            if alpha[y, x] < 48:
                out_idx.append(0)
            else:
                out_idx.append(int(q_idx[y, x]) + 1)
    return pal, out_idx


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


def rasterize_svgs_edge(svgs: list[str], size: int = 128) -> list[Image.Image]:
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
const S = {size};
function loadImg(u){{return new Promise((res,rej)=>{{const i=new Image();i.onload=()=>res(i);i.onerror=rej;i.src=u;}});}}
(async function(){{
  const out = [];
  const cv = document.createElement('canvas'); cv.width = S; cv.height = S;
  const ctx = cv.getContext('2d');
  for (const s of SVGS) {{
    const img = await loadImg('data:image/svg+xml;charset=utf-8,' + encodeURIComponent(s));
    ctx.clearRect(0, 0, S, S);
    ctx.drawImage(img, 0, 0, S, S);
    const px = ctx.getImageData(0, 0, S, S).data;
    let str = '';
    const u8 = new Uint8Array(px.buffer);
    for (let k=0;k<u8.length;k+=8192) str += String.fromCharCode.apply(null, u8.subarray(k, Math.min(u8.length, k+8192)));
    out.push(btoa(str));
  }}
  await fetch(POST_URL, {{method:'POST', headers:{{'Content-Type':'application/json'}}, body:JSON.stringify({{out}})}});
}})();
</script></body></html>"""
    html_bytes = html.encode("utf-8")
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()
    subprocess.run(
        [str(EDGE_PATH), "--headless=new", "--disable-gpu", "--no-first-run", "--window-size=256,256",
         "--virtual-time-budget=20000", "--dump-dom", f"http://127.0.0.1:{port}/"],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    srv.shutdown()
    srv.server_close()

    imgs = []
    for b64 in received["data"]["out"]:
        raw = base64.b64decode(b64)
        imgs.append(Image.frombytes("RGBA", (size, size), raw))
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
    ap.add_argument("--ce-root", default=str(Path(r"C:\Users\LeviB\Projects\FaberCE\FaberCE - Testing")))
    args = ap.parse_args()

    h3_svgs = build_h3_rank_svgs()
    mcc_pairs = build_mcc_tour_shield_svgs()
    mcc_web_svgs = [p[0] for p in mcc_pairs]
    # Collect unique c_svgs (at r==0 we have clean shield)
    mcc_c_svgs = [p[1] for p in mcc_pairs]

    print("Rasterizing 42 Skill Rank badges via Edge...")
    h3_imgs = rasterize_svgs_edge(h3_svgs, 128)
    print("Rasterizing 330 Tour Rank badges via Edge...")
    mcc_web_imgs = rasterize_svgs_edge(mcc_web_svgs, 128)
    # Also rasterize clean r=0 C cavity shields
    clean_r0_imgs = rasterize_svgs_edge([mcc_c_svgs[t * 30] for t in range(11)], 128)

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

    # Downsample to 32x32 for C fallback header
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

    for repo in [ROOT, Path(args.ce_root)]:
        hdr = repo / "port" / "linux" / "game" / "mcc_rank_icons_data.h"
        write_rank_header(hdr, tour_pals, tour_idx, h3_pal, h3_idx)
        print(f"Wrote {hdr}")


if __name__ == "__main__":
    main()
