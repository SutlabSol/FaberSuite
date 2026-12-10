#!/usr/bin/env python3
"""
Clean-Room Original Nameplate Banner Generator for FaberOnline / halostats.cc.

Preserves clean procedural SVG national flags (np_60..np_83) and replaces all
117 remaining plates (np_00..59 and np_100..156) with original sci-fi scenic
banners and carbon-hex armory blueprint silhouettes (512x128 RGBA PNGs), plus
writes FaberSuite's full clean-room mcc_emblem_nameplate_data.h.
"""

from __future__ import annotations

import argparse
import base64
import colorsys
import http.server
import json
import socketserver
import subprocess
import threading
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageOps

ROOT = Path(__file__).resolve().parent.parent
EDGE_PATH = Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")

# 10 original futuristic weapon-class SVG silhouettes (clearly distinct from Bungie/Halo rifles)
WEAPON_SILHOUETTES = [
    # 0: Kinetic Sidearm (angular rail pistol)
    '<path d="M165,42 H315 L330,52 V64 H270 L252,96 H220 L232,68 H165 Z M286,47 H324 V54 H286 Z" />',
    # 1: Pulse Carbine (bullpup vented rail carbine)
    '<path d="M140,46 H375 L386,58 H340 V68 H282 L268,94 H238 L244,72 H200 L184,96 H154 L162,70 H136 Z" />',
    # 2: Scatter Breacher (heavy twin-tube tachyon scattergun)
    '<path d="M132,48 H382 L390,56 H356 V68 H266 L254,88 H212 L222,70 H132 Z M260,52 H350 V58 H260 Z" />',
    # 3: Rail Sniper (long fluted coil-barrel precision lance)
    '<path d="M110,50 H448 V57 H340 V68 H248 L234,92 H206 L216,70 H110 Z M240,38 H312 V48 H240 Z" />',
    # 4: Hydra Missile Pod (twin-cell heavy shoulder launcher)
    '<path d="M128,36 H364 L382,46 V74 L364,84 H284 L272,102 H242 L250,84 H128 Z M156,46 H342 V56 H156 Z" />',
    # 5: Arc Pistol (compact split-emitter plasma sidearm)
    '<path d="M185,42 H298 L334,54 L298,66 H258 L242,96 H212 L224,68 H185 Z" />',
    # 6: Volt Repeater (curved capacitor SMG / rifle)
    '<path d="M148,44 H352 L368,56 L340,70 H264 L250,94 H218 L228,70 H158 Z M210,50 H330 V58 H210 Z" />',
    # 7: Crystal Shard Caster (crystalline multi-spine launcher)
    '<path d="M150,48 L210,32 L265,24 L315,38 L372,56 L310,72 H260 L246,96 H216 L226,72 H150 Z" />',
    # 8: Thermal Lance (pressurized canister flamethrower / melta)
    '<path d="M134,42 H376 L396,52 V64 H270 L256,92 H222 L232,70 H144 Z M162,74 H214 V96 H162 Z" />',
    # 9: Orbital Siege Cannon (heavy shoulder ion cannon)
    '<path d="M118,34 H386 L402,52 L386,70 H278 L266,98 H232 L242,74 H118 Z M144,44 H360 V60 H144 Z" />',
]


def _scenic_crop(im: Image.Image, seed: int) -> Image.Image:
    """Create a varied, balanced 512x128 crop + optional mirror/grade from a 16:9 panoramic source."""
    w, h = im.size
    if seed % 2 == 1:
        im = ImageOps.mirror(im)
    # Crop strip with aspect 4:1
    crop_w = int(w * (0.72 + (seed % 5) * 0.06))
    crop_h = max(64, crop_w // 4)
    if crop_h > h:
        crop_h = h
        crop_w = min(w, crop_h * 4)
    max_x = max(0, w - crop_w)
    max_y = max(0, h - crop_h)
    ox = (max_x * ((seed * 37) % 100)) // 100
    oy = (max_y * ((seed * 53 + 17) % 100)) // 100
    cropped = im.crop((ox, oy, ox + crop_w, oy + crop_h)).resize((512, 128), Image.LANCZOS)
    return cropped


def _tint_and_vignette(im: Image.Image, border_hex: str, hue_shift: float = 0.0, sat_mul: float = 1.0, idx: int = 0) -> Image.Image:
    arr = np.asarray(im.convert("RGB"), dtype=np.float32) / 255.0
    if abs(hue_shift) > 0.01 or abs(sat_mul - 1.0) > 0.01:
        # Vectorized RGB tint shift
        lum = 0.299 * arr[..., 0] + 0.587 * arr[..., 1] + 0.114 * arr[..., 2]
        r_tint = ((int(border_hex[1:3], 16)) / 255.0)
        g_tint = ((int(border_hex[3:5], 16)) / 255.0)
        b_tint = ((int(border_hex[5:7], 16)) / 255.0)
        tint_col = np.array([r_tint, g_tint, b_tint], dtype=np.float32)
        arr = arr * (1.0 - abs(hue_shift) * 0.45) + (lum[..., None] * tint_col * 1.35) * (abs(hue_shift) * 0.45)
        arr = np.clip(arr * sat_mul, 0.0, 1.0)

    # Left dark readable margin for emblem + rank + player gamertag
    xs = np.linspace(0.0, 1.0, 512, dtype=np.float32)[None, :, None]
    left_scrim = np.clip(0.84 - xs * 1.12, 0.0, 0.84)
    bg_navy = np.array([6 / 255.0, 12 / 255.0, 24 / 255.0], dtype=np.float32)
    arr = arr * (1.0 - left_scrim) + bg_navy * left_scrim

    # Subtle scanlines & bevel frame
    ys = np.arange(128, dtype=np.float32)[:, None, None]
    scan = np.where((ys % 3) == 0, 0.94, 1.0)
    arr *= scan

    out = Image.fromarray(np.clip(arr * 255.0, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    draw = ImageDraw.Draw(out)
    r, g, b = int(border_hex[1:3], 16), int(border_hex[3:5], 16), int(border_hex[5:7], 16)
    # Crisp architectural accent stripes matching Board 2 Row 5
    draw.rectangle([0, 0, 511, 127], outline=(r, g, b, 210), width=2)
    draw.line([(16, 6), (180 + (idx % 6) * 18, 6)], fill=(r, g, b, 235), width=2)
    draw.line([(16, 121), (130 + (idx % 5) * 14, 121)], fill=(r, g, b, 170), width=1)
    # Geometric tactical slashes on right border
    for s in range(3):
        x0 = 492 - s * 11
        draw.polygon([(x0, 10), (x0 + 6, 10), (x0 + 2, 20), (x0 - 4, 20)], fill=(r, g, b, 190))
    return out


def render_weapon_mastery_plates(out_dir: Path) -> list[Image.Image]:
    """Render 40 armory mastery plates (np_16..np_55) via Edge SVG + hex blueprint pattern."""
    tiers = [
        ("Bronze", "#cd7f32", "#42250e", "#0c0f16"),
        ("Silver", "#cbd5e1", "#334155", "#0c111a"),
        ("Gold", "#facc15", "#574009", "#101016"),
        ("Platinum", "#38bdf8", "#0c3554", "#08121f"),
    ]
    svgs = []
    for w_idx in range(10):
        sil = WEAPON_SILHOUETTES[w_idx]
        for t_idx in range(4):
            _, stroke_c, glow_c, bg_c = tiers[t_idx]
            pips = "".join(
                f'<polygon points="{430 + p*16},18 {440 + p*16},18 {436 + p*16},28 {426 + p*16},28" fill="{stroke_c}"/>'
                for p in range(t_idx + 1)
            )
            svg = (
                f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 128" width="512" height="128">'
                f'<defs>'
                f'<linearGradient id="bg" x1="0" y1="0" x2="1" y2="0">'
                f'<stop offset="0%" stop-color="#050a14"/><stop offset="55%" stop-color="{bg_c}"/><stop offset="100%" stop-color="{glow_c}"/>'
                f'</linearGradient>'
                f'<pattern id="hex" width="24" height="20" patternUnits="userSpaceOnUse">'
                f'<path d="M6,0 L18,0 L24,10 L18,20 L6,20 L0,10 Z" fill="none" stroke="{stroke_c}" stroke-width="0.6" opacity="0.18"/>'
                f'</pattern>'
                f'<linearGradient id="wep" x1="0" y1="0" x2="1" y2="1">'
                f'<stop offset="0%" stop-color="#f8fafc" stop-opacity="0.92"/><stop offset="100%" stop-color="{stroke_c}" stop-opacity="0.72"/>'
                f'</linearGradient>'
                f'</defs>'
                f'<rect width="512" height="128" fill="url(#bg)"/>'
                f'<rect width="512" height="128" fill="url(#hex)"/>'
                f'<line x1="160" y1="0" x2="160" y2="128" stroke="{stroke_c}" stroke-width="1" opacity="0.25"/>'
                f'<line x1="0" y1="64" x2="512" y2="64" stroke="{stroke_c}" stroke-width="0.8" stroke-dasharray="6 4" opacity="0.22"/>'
                f'<g transform="translate(88,0)" fill="url(#wep)" stroke="{stroke_c}" stroke-width="2" stroke-linejoin="round">{sil}</g>'
                f'{pips}'
                f'<rect x="1" y="1" width="510" height="126" fill="none" stroke="{stroke_c}" stroke-width="2" opacity="0.85"/>'
                f'</svg>'
            )
            svgs.append(svg)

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
            received["data"] = json.loads(self.rfile.read(ln).decode("utf-8"))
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
function loadImg(u){{return new Promise((res,rej)=>{{const i=new Image();i.onload=()=>res(i);i.onerror=rej;i.src=u;}});}}
(async function(){{
  const out = [];
  const cv = document.createElement('canvas'); cv.width = 512; cv.height = 128;
  const ctx = cv.getContext('2d');
  for (const s of SVGS) {{
    const img = await loadImg('data:image/svg+xml;charset=utf-8,' + encodeURIComponent(s));
    ctx.clearRect(0, 0, 512, 128);
    ctx.drawImage(img, 0, 0, 512, 128);
    const u8 = new Uint8Array(ctx.getImageData(0, 0, 512, 128).data.buffer);
    let str = '';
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
        [str(EDGE_PATH), "--headless=new", "--disable-gpu", "--no-first-run", "--window-size=640,200",
         "--virtual-time-budget=15000", "--dump-dom", f"http://127.0.0.1:{port}/"],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    srv.shutdown()
    srv.server_close()

    plates: list[Image.Image] = []
    for idx, b64 in enumerate(received["data"]["out"]):
        im = Image.frombytes("RGBA", (512, 128), base64.b64decode(b64))
        im.save(out_dir / f"np_{16 + idx:02d}.png", optimize=True)
        plates.append(im)
    return plates


def to_rgb565_blob(im: Image.Image) -> tuple[bytes, int]:
    arr = np.asarray(im.convert("RGB"), dtype=np.uint16)
    r, g, b = arr[..., 0], arr[..., 1], arr[..., 2]
    px = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    raw = px.astype("<u2").tobytes()
    return zlib.compress(raw, 9), len(raw)


def render_weapon_mask_blobs() -> list[tuple[bytes, int]]:
    """Render 10 weapon silhouette [glow_u8, core_u8] masks (512x128x2) via Edge."""
    svgs = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 128" width="512" height="128">'
        f'<g transform="translate(88,0)" fill="#FFFFFF">{sil}</g></svg>'
        for sil in WEAPON_SILHOUETTES
    ]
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
            received["data"] = json.loads(self.rfile.read(ln).decode("utf-8"))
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
function loadImg(u){{return new Promise((res,rej)=>{{const i=new Image();i.onload=()=>res(i);i.onerror=rej;i.src=u;}});}}
(async function(){{
  const out = [];
  const cv = document.createElement('canvas'); cv.width = 512; cv.height = 128;
  const ctx = cv.getContext('2d');
  for (const s of SVGS) {{
    const img = await loadImg('data:image/svg+xml;charset=utf-8,' + encodeURIComponent(s));
    ctx.clearRect(0, 0, 512, 128);
    ctx.drawImage(img, 0, 0, 512, 128);
    const u8 = new Uint8Array(ctx.getImageData(0, 0, 512, 128).data.buffer);
    let str = '';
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
        [str(EDGE_PATH), "--headless=new", "--disable-gpu", "--no-first-run", "--window-size=640,200",
         "--virtual-time-budget=12000", "--dump-dom", f"http://127.0.0.1:{port}/"],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    srv.shutdown()
    srv.server_close()

    blobs: list[tuple[bytes, int]] = []
    for b64 in received["data"]["out"]:
        im = Image.frombytes("RGBA", (512, 128), base64.b64decode(b64))
        core_alpha = im.getchannel("A")
        glow_alpha = core_alpha.filter(ImageFilter.GaussianBlur(radius=6))
        c_arr = np.asarray(core_alpha, dtype=np.uint8)
        g_arr = np.asarray(glow_alpha, dtype=np.uint8)
        packed = np.empty((128, 512, 2), dtype=np.uint8)
        packed[..., 0] = g_arr
        packed[..., 1] = c_arr
        raw = packed.tobytes()
        blobs.append((zlib.compress(raw, 9), len(raw)))
    return blobs


def load_emblem_blobs_from_atlases(web_dir: Path) -> tuple[list[tuple[bytes, int]], list[tuple[bytes, int] | None]]:
    fg_atlas = Image.open(web_dir / "emblems_fg_atlas.png").convert("RGBA")
    bg_atlas = Image.open(web_dir / "emblems_bg_atlas.png").convert("RGBA")
    fg_blobs: list[tuple[bytes, int]] = []
    for i in range(164):
        tx, ty = (i % 16) * 64, (i // 16) * 64
        tile = fg_atlas.crop((tx, ty, tx + 64, ty + 64)).resize((128, 128), Image.NEAREST)
        arr = np.asarray(tile, dtype=np.uint8)[..., :2].tobytes()
        fg_blobs.append((zlib.compress(arr, 9), len(arr)))
    bg_blobs: list[tuple[bytes, int] | None] = [None]
    for i in range(1, 16):
        tx, ty = (i % 4) * 64, (i // 4) * 64
        tile = bg_atlas.crop((tx, ty, tx + 64, ty + 64)).resize((128, 128), Image.NEAREST)
        arr = np.asarray(tile, dtype=np.uint8)[..., :2].tobytes()
        bg_blobs.append((zlib.compress(arr, 9), len(arr)))
    return fg_blobs, bg_blobs


def write_fabersuite_full_header(
    out_header: Path,
    fg_blobs: list[tuple[bytes, int]],
    bg_blobs: list[tuple[bytes, int] | None],
    np_core_items: list[tuple[bytes, int]],
    extra_items: list[tuple[bytes, int]],
    wp_items: list[tuple[bytes, int]],
) -> None:
    lines = [
        "/* Auto-generated Clean-Room Emblems (164), Backgrounds (16), Nameplates (44 fallback) & Armory Masks (10) */",
        "/* Generated by tools/generate_original_nameplates.py - DO NOT EDIT BY HAND */",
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
    emit("mcc_nameplate_art", np_core_items)
    emit("mcc_extra_nameplate_art", extra_items)
    emit("mcc_weapon_mask", wp_items)
    lines.append("#endif /* MCC_EMBLEM_NAMEPLATE_DATA_H */")
    lines.append("")
    out_header.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--sources-dir", default="")
    ap.add_argument("--emblem-cache", default="")
    ap.add_argument("--rebuild-header-only", action="store_true")
    args = ap.parse_args()

    out_dir = ROOT / "web" / "faberlive" / "nameplates"
    out_dir.mkdir(parents=True, exist_ok=True)

    if args.rebuild_header_only:
        fg_blobs, bg_blobs = load_emblem_blobs_from_atlases(ROOT / "web" / "faberlive")
        core_plates = [Image.open(out_dir / f"np_{i:02d}.png").convert("RGB") for i in range(16)]
        event_plates = [Image.open(out_dir / f"np_{i:02d}.png").convert("RGB") for i in range(56, 60)]
        flag_plates = [Image.open(out_dir / f"np_{i:02d}.png").convert("RGB") for i in range(60, 84)]
        np_core_items = [to_rgb565_blob(im) for im in core_plates]
        extra_items = [to_rgb565_blob(im) for im in event_plates] + [to_rgb565_blob(im) for im in flag_plates]
        wp_items = render_weapon_mask_blobs()
        fs_hdr = ROOT / "port" / "linux" / "game" / "mcc_emblem_nameplate_data.h"
        write_fabersuite_full_header(fs_hdr, fg_blobs, bg_blobs, np_core_items, extra_items, wp_items)
        print(f"Rebuilt {fs_hdr} with proper [glow_u8, core_u8] weapon masks ({len(wp_items)} masks)")
        return

    src_dir = Path(args.sources_dir)

    # Load all clean-room panoramic base vistas
    vistas = {p.stem: Image.open(p).convert("RGB") for p in sorted(src_dir.glob("*.jpg"))}
    vista_keys = list(vistas.keys())
    assert len(vista_keys) >= 8, f"Expected scenic bases in {src_dir}, found {vista_keys}"

    core_specs = [
        ("bg_forerunner", "#2896ff", 0.15, 1.05),
        ("card_faberce", "#68b8ff", 0.05, 1.05),
        ("card_openforge", "#f09824", 0.25, 1.08),
        ("card_opence", "#e8c242", 0.10, 1.05),
        ("card_content_evolved", "#c058ff", 0.20, 1.10),
        ("preset_forerunner", "#3ce8d8", 0.05, 1.05),
        ("card_xbox", "#ffd868", -0.10, 1.08),
        ("vista_foundry", "#ff682c", 0.15, 1.10),
        ("card_chupathingy", "#f2c038", 0.12, 1.08),
        ("vista_glacial", "#ffdf60", 0.10, 1.08),
        ("vista_foundry", "#ffd040", 0.30, 1.15),
        ("card_spv3", "#ff7a30", 0.25, 1.10),
        ("card_content_evolved", "#d068ff", 0.35, 1.12),
        ("card_chupathingy", "#68c8ff", 0.18, 1.10),
        ("preset_forerunner", "#72f0e8", 0.20, 1.10),
        ("bg_forerunner", "#88ecff", 0.22, 1.15),
    ]
    core_plates = []
    for idx, (vkey, bhex, hshift, smul) in enumerate(core_specs):
        base = vistas.get(vkey, vistas[vista_keys[idx % len(vista_keys)]])
        plate = _tint_and_vignette(_scenic_crop(base, idx * 3 + 1), bhex, hshift, smul, idx)
        plate.save(out_dir / f"np_{idx:02d}.png", optimize=True)
        core_plates.append(plate)

    # Weapons 16..55 (40 plates)
    weapon_plates = render_weapon_mastery_plates(out_dir)

    # Seasonal / Event 56..59
    ev_specs = [
        ("vista_glacial", "#8ae8ff", 0.12, 1.08),
        ("card_stubbs", "#ff90e8", 0.30, 1.12),
        ("card_spv3", "#7ee840", 0.25, 1.10),
        ("preset_forerunner", "#ffd850", 0.28, 1.12),
    ]
    event_plates = []
    for i, (vkey, bhex, hshift, smul) in enumerate(ev_specs):
        base = vistas.get(vkey, vistas[vista_keys[i % len(vista_keys)]])
        plate = _tint_and_vignette(_scenic_crop(base, 50 + i * 7), bhex, hshift, smul, 56 + i)
        plate.save(out_dir / f"np_{56 + i:02d}.png", optimize=True)
        event_plates.append(plate)

    # Verify flags 60..83 untouched & valid PNGs
    flag_plates = []
    for fid in range(60, 84):
        fp = out_dir / f"np_{fid:02d}.png"
        assert fp.is_file(), f"Missing national flag nameplate: {fp}"
        flag_plates.append(Image.open(fp).convert("RGBA"))

    # Operations / Frontier Archive 100..156 (57 plates)
    s1_borders = ["#f5a623", "#38bdf8", "#a855f7", "#34d399", "#fb7185", "#eab308"]
    for np_id in range(100, 157):
        idx = np_id - 100
        vkey = vista_keys[(idx * 5 + idx // 3) % len(vista_keys)]
        bhex = s1_borders[idx % len(s1_borders)] if np_id < 147 else ("#38bdf8" if idx % 2 == 0 else "#22d3ee")
        plate = _tint_and_vignette(_scenic_crop(vistas[vkey], 100 + idx * 11), bhex, 0.12 + (idx % 4) * 0.08, 1.02 + (idx % 3) * 0.05, np_id)
        plate.save(out_dir / f"np_{np_id}.png", optimize=True)

    # Build FaberSuite's complete clean-room mcc_emblem_nameplate_data.h
    em_data = json.loads(Path(args.emblem_cache).read_text(encoding="utf-8"))
    fg_blobs = [(zlib.compress(base64.b64decode(b), 9), len(base64.b64decode(b))) for b in em_data["fgList"]]
    bg_blobs = [
        None if not b else (zlib.compress(base64.b64decode(b), 9), len(base64.b64decode(b)))
        for b in em_data["bgList"]
    ]
    np_core_items = [to_rgb565_blob(im) for im in core_plates]
    extra_items = [to_rgb565_blob(im) for im in event_plates] + [to_rgb565_blob(im) for im in flag_plates]
    wp_items = render_weapon_mask_blobs()

    fs_hdr = ROOT / "port" / "linux" / "game" / "mcc_emblem_nameplate_data.h"
    write_fabersuite_full_header(fs_hdr, fg_blobs, bg_blobs, np_core_items, extra_items, wp_items)
    print(f"Generated 117 clean-room nameplates (keeping 24 clean flags = 141 total) + wrote {fs_hdr}")


if __name__ == "__main__":
    main()
