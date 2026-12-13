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
import math
import socketserver
import subprocess
import threading
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parent.parent
EDGE_PATH = Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")
WEAPON_RENDER_DIR = ROOT / "tools" / "assets" / "weapon_renders"

WEAPON_RENDER_SPECS = [
    ("00_magnum.png", "M6D", 205, 86, 0),
    ("01_assault_rifle.png", "MA5B", 292, 92, 0),
    ("02_shotgun.png", "M90", 308, 86, 0),
    ("03_sniper_rifle.png", "S2 AM", 312, 88, 0),
    ("04_rocket_launcher.png", "M19", 306, 92, 0),
    ("05_plasma_pistol.png", "T-25 PP", 200, 86, 0),
    ("06_plasma_rifle.png", "T-25 PR", 268, 92, 0),
    ("07_needler.png", "T-33 NDL", 238, 92, 0),
    ("08_flamethrower.png", "M7057", 296, 92, 0),
    ("09_fuel_rod.png", "T-33 FRG", 296, 92, 0),
]

WEAPON_TIERS = [
    {
        "tier": "Bronze",
        "accent": "#d98a3c",
        "bg_mid": "#110e0c",
        "bg_glow": "#4a270d",
        "alloy_hi": "#f8dec2",
        "alloy_mid": "#d48d46",
        "alloy_lo": "#7a4419",
        "dark_hi": "#4a3324",
        "dark_lo": "#1a110b",
        "rim": "#f6bc7c",
    },
    {
        "tier": "Silver",
        "accent": "#d5e0ec",
        "bg_mid": "#0d121b",
        "bg_glow": "#334357",
        "alloy_hi": "#ffffff",
        "alloy_mid": "#c2cedc",
        "alloy_lo": "#68778c",
        "dark_hi": "#394454",
        "dark_lo": "#151c26",
        "rim": "#eef4fb",
    },
    {
        "tier": "Gold",
        "accent": "#facc15",
        "bg_mid": "#13100a",
        "bg_glow": "#5a4208",
        "alloy_hi": "#fff6c4",
        "alloy_mid": "#eab308",
        "alloy_lo": "#8a5c05",
        "dark_hi": "#45371a",
        "dark_lo": "#181308",
        "rim": "#fde68a",
    },
    {
        "tier": "Platinum",
        "accent": "#38bdf8",
        "bg_mid": "#08121d",
        "bg_glow": "#0d3b5e",
        "alloy_hi": "#f0fbff",
        "alloy_mid": "#8cd9fa",
        "alloy_lo": "#2779a8",
        "dark_hi": "#1e3a52",
        "dark_lo": "#0a1724",
        "rim": "#bae6fd",
    },
]


def _build_halo_ce_weapon_svg(w_idx: int) -> tuple[str, str, str]:
    """Return (multi_layer_detail_svg, combined_mask_svg, short_code) in local coords x=0..340, y=0..112 (placed inside right armory bay)."""
    a = 'url(#alloy)'
    d = 'url(#dark)'
    r = 'stroke="url(#rim)" stroke-width="1.2" stroke-linejoin="round"'
    s = 'stroke="#060a12" stroke-width="1.1" stroke-linejoin="round"'

    if w_idx == 0:
        # 0: M6D Magnum - heavy tall blocky slide, raised 2x Smart-Link scope box, slanted grip, oversized forward knuckle guard
        serr = "".join(f'<line x1="{105 + k*5}" y1="31" x2="{102 + k*5}" y2="43" stroke="#0b1220" stroke-width="1.8" opacity="0.7"/>' for k in range(5))
        detail = (
            # Grip & extended floorplate + trigger + oversized knuckle guard
            f'<polygon points="104,52 132,52 118,96 86,96 92,84 86,84" fill="{d}" {s}/>'
            f'<polygon points="82,95 122,95 120,101 84,101" fill="{a}" {r}/>'
            # Grip diamond stipple panels
            f'<polygon points="99,59 119,59 112,86 93,86" fill="#0d131c" opacity="0.72"/>'
            # Full Halo CE boxy knuckle-guard wrapping front-to-grip
            f'<path fill-rule="evenodd" d="M126,52 L198,52 L196,60 L182,84 L120,84 L126,76 L174,76 L184,59 L126,59 Z" fill="{d}" {s}/>'
            # Trigger inside guard
            f'<path d="M138,57 C139,65 135,70 130,72" fill="none" stroke="{a}" stroke-width="3" stroke-linecap="round"/>'
            # Underbarrel recoil assembly / frame
            f'<polygon points="100,45 232,45 228,54 128,54 102,56" fill="{d}" {s}/>'
            # Main tall chamfered M6D alloy slide
            f'<polygon points="96,29 224,29 235,37 235,46 98,46 93,38" fill="{a}" {r}/>'
            # Chamfered slide bevel line & ejection port & rear serrations
            f'<line x1="100" y1="35" x2="226" y2="35" stroke="#08101c" stroke-width="1.1" opacity="0.45"/>'
            f'<polygon points="148,29 182,29 182,36 148,36" fill="#101824" opacity="0.85"/>'
            f'{serr}'
            # Iconic blocky raised 2x Smart-Link optical sight on top
            f'<polygon points="122,20 176,20 183,26 183,31 120,31 118,24" fill="{d}" {s}/>'
            f'<polygon points="128,22 172,22 176,26 126,26" fill="{a}" opacity="0.85"/>'
            f'<circle cx="177" cy="25" r="2.6" fill="#38bdf8"/><circle cx="177" cy="25" r="1.2" fill="#e0f7ff"/>'
            # Muzzle bore & hammer spur
            f'<polygon points="90,32 98,30 96,38" fill="{d}" {s}/>'
            f'<rect x="232" y="37" width="4" height="6" fill="#090e18"/>'
        )
        mask = (
            '<polygon points="96,29 120,29 122,20 176,20 183,26 183,30 224,29 235,37 235,52 198,52 196,60 182,84 123,84 120,101 84,101 92,84 100,52 93,38"/>'
        )
        return detail, mask, "M6D"

    if w_idx == 1:
        # 1: MA5B Assault Rifle - curved nose climbing to flat ammo counter, bullpup thumbhole stock & rear mag
        hg_ribs = "".join(f'<line x1="{168 + k*7}" y1="60" x2="{165 + k*7}" y2="67" stroke="{a}" stroke-width="1.4" opacity="0.55"/>' for k in range(6))
        detail = (
            # Rear curved bullpup stock + thumbhole + rubber buttpad + lower rear mag well
            f'<path fill-rule="evenodd" d="M36,42 L106,36 L142,36 L154,64 L118,64 L104,88 L76,88 L88,64 L40,74 L32,74 L32,45 Z M52,47 H90 V58 L50,62 Z" fill="{d}" {s}/>'
            f'<rect x="30" y="43" width="6" height="32" rx="2" fill="#0d141f" {s}/>'
            # Curved 60-round magazine seated behind pistol grip
            f'<path d="M84,64 L106,64 Q103,80 94,94 L72,92 Q81,78 84,64 Z" fill="{d}" {s}/>'
            f'<line x1="89" y1="68" x2="80" y2="89" stroke="{a}" stroke-width="1.2" opacity="0.48"/>'
            # Pistol grip & forward angled bullpup handguard + trigger guard
            f'<path fill-rule="evenodd" d="M126,61 L148,61 L166,86 L120,86 L128,74 L145,74 L140,66 L126,66 Z" fill="{d}" {s}/>'
            f'<polygon points="154,59 224,59 214,68 158,68" fill="{d}" {s}/>'
            # Ribbed lines on lower handguard
            f'{hg_ribs}'
            # Barrel & lower flashlight tube projecting right
            f'<rect x="228" y="51" width="52" height="5" fill="#182230" {s}/>'
            f'<polygon points="274,50 294,50 294,56 274,56" fill="{a}" {r}/>'
            f'<polygon points="222,57 268,57 268,62 222,62" fill="{d}" {s}/>'
            f'<circle cx="268" cy="59.5" r="2.2" fill="#9be7ff"/>'
            # Signature MA5B sweeping upper electronics shroud climbing smoothly to the tall ammo counter
            f'<path d="M96,36 C112,26 128,23 144,23 H196 C214,23 228,36 274,45 L284,48 V52 L222,58 L142,60 L102,48 Z" fill="{a}" {r}/>'
            # Dark side shroud vent & ejection port detail
            f'<polygon points="118,41 182,39 182,49 116,49" fill="{d}" opacity="0.82"/>'
            f'<polygon points="204,40 248,44 246,50 202,48" fill="{d}" opacity="0.78"/>'
            # Iconic glowing cyan top ammo-counter OLED readout
            f'<polygon points="146,24 190,24 198,29 144,29" fill="#061826" {s}/>'
            f'<rect x="150" y="25.5" width="32" height="2.6" rx="1" fill="#38bdf8"/>'
            f'<rect x="184" y="25.5" width="7" height="2.6" rx="1" fill="#a5f3fc"/>'
        )
        mask = (
            '<path d="M30,43 L106,36 C120,25 132,23 144,23 H196 C214,23 228,36 274,45 L294,50 V56 L268,57 V62 L220,62 L214,68 L160,68 L166,86 L120,86 L126,64 L104,66 L96,92 L75,92 L84,66 L40,74 L30,74 Z"/>'
        )
        return detail, mask, "MA5B"

    if w_idx == 2:
        # 2: M90 Shotgun - long heavy barrel over full tubular mag, ribbed pump, armored receiver, dual emerald tritium sights, swept stock
        pump_ribs = "".join(f'<line x1="{163 + k*6}" y1="48" x2="{163 + k*6}" y2="58" stroke="{a}" stroke-width="1.6" opacity="0.65"/>' for k in range(9))
        detail = (
            # Swept combat stock + angled buttpad
            f'<polygon points="30,68 92,43 116,43 116,58 76,66 42,84 28,84" fill="{d}" {s}/>'
            f'<rect x="27" y="67" width="6" height="18" rx="2" fill="#0b1018" {s}/>'
            # Pistol grip + trigger guard
            f'<path fill-rule="evenodd" d="M108,54 L132,54 L126,86 L102,86 L112,68 L138,68 L138,59 L108,59 Z" fill="{d}" {s}/>'
            # Heavy upper barrel + clamped lower mag tube
            f'<rect x="148" y="39" width="144" height="7" fill="{a}" {r}/>'
            f'<rect x="148" y="48" width="136" height="6.5" fill="{d}" {s}/>'
            # Barrel clamps
            f'<rect x="218" y="38" width="8" height="17.5" fill="{a}" {s}/>'
            f'<rect x="266" y="38" width="8" height="17.5" fill="{a}" {s}/>'
            # Bulky ribbed pump forend wrapping lower tube
            f'<polygon points="154,47 224,47 220,59 158,59" fill="{d}" {s}/>'
            f'{pump_ribs}'
            # Chunky M90 armored receiver
            f'<polygon points="94,38 118,34 156,34 162,40 162,56 106,56" fill="{a}" {r}/>'
            f'<polygon points="118,41 148,41 148,48 118,48" fill="#101824" opacity="0.88"/>'
            # Dual glowing green tritium iron sights (rear block + front blade)
            f'<rect x="116" y="30" width="10" height="4" fill="{d}" {s}/>'
            f'<circle cx="119" cy="31.8" r="1.4" fill="#4ade80"/><circle cx="123" cy="31.8" r="1.4" fill="#4ade80"/>'
            f'<polygon points="282,33 288,33 289,39 281,39" fill="{d}" {s}/>'
            f'<circle cx="285" cy="35.3" r="1.6" fill="#4ade80"/>'
        )
        mask = (
            '<polygon points="27,68 92,43 116,34 156,34 162,39 282,39 282,33 289,33 289,39 292,39 292,46 284,48 284,55 222,55 220,59 158,59 138,68 126,86 102,86 112,62 76,66 42,84 27,84"/>'
        )
        return detail, mask, "M90"

    if w_idx == 3:
        # 3: S2 AM Sniper Rifle - extra long barrel, tall slotted muzzle brake, Oracle scope on struts, folded bipod, box mag, skeletal stock
        mb_slots = "".join(f'<rect x="{298 + k*6}" y="39" width="3" height="9" fill="#05080f"/>' for k in range(3))
        detail = (
            # Skeletal buttstock + cheek riser + rear buttpad
            f'<path fill-rule="evenodd" d="M22,49 L86,44 L98,44 L98,57 L74,57 L64,74 L22,74 Z M32,54 H72 L66,66 H32 Z" fill="{d}" {s}/>'
            f'<rect x="20" y="48" width="6" height="27" fill="#0b1018" {s}/>'
            # Slim vertical grip & trigger guard + narrow tall 4-rd box mag
            f'<polygon points="88,56 106,56 100,82 82,82" fill="{d}" {s}/>'
            f'<polygon points="116,56 138,56 138,88 118,88" fill="{a}" {r}/>'
            f'<rect x="122" y="61" width="10" height="20" fill="{d}" opacity="0.75"/>'
            # Long fluted heavy barrel & tall slotted rectangular muzzle brake
            f'<rect x="164" y="41" width="134" height="5" fill="{a}" {r}/>'
            f'<rect x="158" y="47" width="76" height="4.5" fill="{d}" {s}/>'
            # Iconic slotted muzzle brake at right tip
            f'<polygon points="294,37 316,37 316,50 294,50" fill="{d}" {s}/>'
            f'{mb_slots}'
            # Folded front bipod tucked neatly below gas tube
            f'<polygon points="196,50 248,57 246,62 192,54" fill="{d}" {s}/>'
            f'<circle cx="195" cy="51.5" r="2.6" fill="{a}" {s}/>'
            # Upper receiver + Oracle optics rail & angled scope struts
            f'<polygon points="84,41 174,41 182,47 182,56 88,56" fill="{a}" {r}/>'
            f'<polygon points="118,32 126,32 122,41 114,41" fill="{d}" {s}/>'
            f'<polygon points="154,32 162,32 158,41 150,41" fill="{d}" {s}/>'
            # Tall hooded Oracle scope with cyan/amber lens reflection
            f'<polygon points="104,22 174,22 180,26 176,34 106,34 100,28" fill="{d}" {s}/>'
            f'<rect x="114" y="24" width="52" height="5" fill="{a}" opacity="0.85"/>'
            f'<ellipse cx="176" cy="28" rx="2.3" ry="4.5" fill="#38bdf8"/>'
        )
        mask = (
            '<polygon points="20,48 84,44 106,41 114,41 118,32 106,32 100,28 104,22 174,22 180,26 176,34 162,34 158,41 294,41 294,37 316,37 316,50 294,50 294,46 248,57 246,62 192,54 182,56 138,56 138,88 118,88 116,56 106,56 100,82 82,82 88,58 74,58 64,74 20,74"/>'
        )
        return detail, mask, "S2 AM"

    if w_idx == 4:
        # 4: M19 SPNKr Rocket Launcher - flared rear blast cones, twin parallel barrels, center rotary drum, top scope, dual grips
        detail = (
            # Underslung dual grips (rear pistol grip + front support grip) + curved shoulder cradle
            f'<polygon points="94,58 116,58 106,86 84,86" fill="{d}" {s}/>'
            f'<polygon points="168,58 190,58 182,88 160,88" fill="{d}" {s}/>'
            f'<path d="M44,58 C50,67 66,68 78,58" fill="none" stroke="{d}" stroke-width="5" stroke-linecap="round"/>'
            # Twin stacked rocket launch tubes with flared left exhaust bells & right stepped muzzles
            # Upper tube
            f'<polygon points="26,31 46,37 268,37 288,33 288,47 268,45 46,45 26,48" fill="{a}" {r}/>'
            # Lower tube
            f'<polygon points="26,49 46,50 268,50 288,48 288,61 268,58 46,58 26,64" fill="{d}" {s}/>'
            # Crisp dark divider seam between twin barrels + aluminum retention bands
            f'<line x1="46" y1="47.5" x2="268" y2="47.5" stroke="#04070d" stroke-width="2.2"/>'
            f'<rect x="64" y="36" width="8" height="23" fill="{a}" {s}/>'
            f'<rect x="236" y="36" width="9" height="23" fill="{a}" {s}/>'
            # Chunky center rotary drum / breech block
            f'<polygon points="104,33 176,33 182,40 182,56 176,61 104,61 98,56 98,40" fill="{a}" {r}/>'
            f'<rect x="112" y="38" width="56" height="18" rx="3" fill="{d}" {s}/>'
            f'<line x1="140" y1="38" x2="140" y2="56" stroke="{a}" stroke-width="1.5" opacity="0.6"/>'
            # Top-mounted SPNKr targeting scope pod
            f'<polygon points="118,18 164,18 168,24 166,33 116,33" fill="{d}" {s}/>'
            f'<rect x="122" y="21" width="34" height="5" fill="{a}" opacity="0.85"/>'
            f'<circle cx="161" cy="24" r="2.6" fill="#4ade80"/><circle cx="161" cy="24" r="1.1" fill="#dcfce7"/>'
        )
        mask = (
            '<polygon points="26,31 46,37 116,37 118,18 164,18 166,37 268,37 288,33 288,61 268,58 190,58 182,88 160,88 168,58 116,58 106,86 84,86 94,58 46,58 26,64"/>'
        )
        return detail, mask, "M19"

    if w_idx == 5:
        # 5: Plasma Pistol - smooth bulbous Covenant shell, deep open emerald C-jaws, side charge dial, sculpted Covenant handle
        detail = (
            # Sculpted ergonomic Covenant grip curving into rear belly
            f'<path d="M114,58 C126,64 128,74 114,94 L138,94 C150,78 156,64 164,58 Z" fill="{d}" {s}/>'
            # Glowing interior emitter rails & emerald plasma core inside C-channel
            f'<ellipse cx="182" cy="48" rx="22" ry="7" fill="#062e18"/>'
            f'<ellipse cx="179" cy="48" rx="11" ry="4.2" fill="#22ff66"/>'
            f'<ellipse cx="177" cy="48" rx="5.5" ry="2" fill="#d9ffe6"/>'
            f'<rect x="184" y="45.5" width="38" height="2" rx="1" fill="#4ade80" opacity="0.85"/>'
            f'<rect x="184" y="49.5" width="38" height="2" rx="1" fill="#4ade80" opacity="0.85"/>'
            # Bulbous Covenant carapace splitting gracefully into upper and lower C-jaw tips
            f'<path d="M98,49 C98,24 138,19 184,21 C216,23 236,32 246,42 C226,42 204,40 182,42 C170,43 166,46 166,48 C166,50 170,53 182,54 C204,56 226,54 242,54 C232,64 210,70 178,70 C136,70 98,64 98,49 Z" fill="{a}" {r}/>'
            # Dark Covenant ventral underplate & dorsal ridge grooves & side green charge meter
            f'<path d="M112,55 C132,64 168,66 206,62 L192,67 C154,68 122,64 112,55 Z" fill="{d}" opacity="0.85"/>'
            f'<path d="M128,30 H172" stroke="#08121f" stroke-width="2.6" stroke-linecap="round"/>'
            f'<circle cx="136" cy="46" r="6" fill="{d}" {s}/><circle cx="136" cy="46" r="3" fill="#22ff66"/>'
        )
        mask = (
            '<path d="M98,49 C98,24 138,19 184,21 C216,23 236,32 246,42 L180,45 L176,48 L180,51 L242,54 C232,64 210,70 178,70 L156,70 L138,94 L114,94 C126,74 124,65 110,60 C102,57 98,53 98,49 Z"/>'
        )
        return detail, mask, "T-25 PP"

    if w_idx == 6:
        # 6: Plasma Rifle - iconic tall split twin crescent carapace arcing around glowing electric cyan core & swept organic handle
        pr_vents = "".join(
            f'<line x1="{104 + k*12}" y1="29" x2="{112 + k*12}" y2="35" stroke="#08111c" stroke-width="2.4" stroke-linecap="round"/>'
            f'<line x1="{104 + k*12}" y1="69" x2="{112 + k*12}" y2="63" stroke="#08111c" stroke-width="2.4" stroke-linecap="round"/>'
            for k in range(3)
        )
        detail = (
            # Sculpted Covenant pistol grip flowing smoothly from ventral spine
            f'<path d="M98,61 C110,66 112,76 98,96 L124,96 C136,80 144,68 156,64 Z" fill="{d}" {s}/>'
            # Inner dark mechanical core + bright electric cyan plasma accelerator channel & vertical emitter ribs
            f'<polygon points="108,39 170,39 184,49 170,59 108,59" fill="{d}" {s}/>'
            f'<line x1="158" y1="49" x2="228" y2="49" stroke="#38bdf8" stroke-width="3" opacity="0.8" stroke-linecap="round"/>'
            f'<line x1="196" y1="42" x2="196" y2="56" stroke="#7dd3fc" stroke-width="1.8" opacity="0.7"/>'
            f'<line x1="210" y1="43" x2="210" y2="55" stroke="#7dd3fc" stroke-width="1.8" opacity="0.7"/>'
            # Iconic swept upper and lower split carapace wings curving around open channel
            f'<path d="M74,49 C78,23 122,18 182,21 C224,24 250,33 266,43 C232,42 198,38 176,41 C166,43 162,46 162,49 C162,52 166,55 176,57 C198,60 232,56 262,55 C242,68 214,75 176,75 C120,76 78,70 74,49 Z" fill="{a}" {r}/>'
            # Inner blue core window cutout & signature 3 angled vents on upper & lower shells
            f'<ellipse cx="136" cy="49" rx="20" ry="6.5" fill="#071e32" stroke="#38bdf8" stroke-width="1.5"/>'
            f'<ellipse cx="136" cy="49" rx="11" ry="3.4" fill="#38bdf8"/>'
            f'<ellipse cx="136" cy="49" rx="5" ry="1.6" fill="#e0f7ff"/>'
            f'{pr_vents}'
        )
        mask = (
            '<path d="M74,49 C78,23 122,18 182,21 C224,24 250,33 266,43 L194,45 L178,49 L194,53 L262,55 C242,68 214,75 176,75 L146,74 L124,96 L98,96 C110,77 108,68 94,65 C81,61 76,55 74,49 Z"/>'
        )
        return detail, mask, "T-25 PR"

    if w_idx == 7:
        # 7: Needler - domed Covenant casing, swept curved grip & 10 crisp radial Blamite magenta crystal shards
        needles = []
        angles_pos = [
            (116, 40, -38, 23), (127, 36, -30, 26), (139, 34, -22, 28),
            (151, 33, -13, 28), (163, 34, -4, 26), (175, 36, 5, 24),
            (187, 39, 15, 22), (197, 43, 25, 19),
        ]
        for nx, ny, ang, ln in angles_pos:
            needles.append(
                f'<g transform="translate({nx},{ny}) rotate({ang})">'
                f'<polygon points="-3.4,2 0,-{ln} 3.4,2" fill="#ec4899" stroke="#f9a8d4" stroke-width="0.9"/>'
                f'<polygon points="-1.2,0 0,-{ln-2} 1.4,0" fill="#fdf2f8" opacity="0.78"/>'
                f'</g>'
            )
        ndl_shards = "".join(needles)
        detail = (
            # Sculpted Covenant grip with arched curve
            f'<path d="M126,60 C138,66 138,76 122,95 L148,95 C160,78 168,66 178,61 Z" fill="{d}" {s}/>'
            # Rounded domed Covenant shell tapering gracefully to pointed front nose
            f'<path d="M96,52 C104,33 144,29 190,36 C218,41 240,46 258,52 C244,61 210,66 168,66 C138,66 108,63 96,52 Z" fill="{a}" {r}/>'
            # Dorsal needle well dark slot + Blamite energy underglow
            f'<path d="M110,42 Q154,27 204,44 L198,49 Q154,35 114,47 Z" fill="#180a1d" stroke="#f472b6" stroke-width="1"/>'
            f'{ndl_shards}'
            # Curved lower vent recess & glowing magenta Blamite window
            f'<path d="M106,54 C132,53 166,52 190,53 L184,59 C158,60 128,59 108,58 Z" fill="{d}" {s}/>'
            f'<ellipse cx="148" cy="56" rx="19" ry="2.2" fill="#f472b6"/>'
        )
        mask = (
            '<path d="M96,52 L116,40 L100,19 L112,17 L126,35 L118,12 L130,11 L138,34 L142,9 L154,10 L152,34 L162,12 L172,14 L166,35 L182,16 L191,20 L180,38 L204,24 L212,30 L196,44 L258,52 L244,61 L168,65 L148,95 L122,95 C136,76 134,67 120,64 C106,62 99,57 96,52 Z"/>'
        )
        return detail, mask, "T-33 NDL"

    if w_idx == 8:
        # 8: M7057 Flamethrower - heavy perforated barrel shroud, glowing orange pilot igniter tip, upper carry rail, underslung fuel drum
        vents = "".join(f'<rect x="{174 + k*12}" y="42" width="7" height="5" rx="2" fill="#060910"/>' for k in range(7))
        detail = (
            # Rear grip & forward vertical assist handle
            f'<polygon points="62,56 84,56 76,84 54,84" fill="{d}" {s}/>'
            f'<polygon points="104,58 118,58 114,76 100,76" fill="{d}" {s}/>'
            # Underslung cylindrical pressurized fuel canister + steel straps + feed line
            f'<rect x="114" y="60" width="78" height="32" rx="15" fill="{a}" {r}/>'
            f'<rect x="130" y="60" width="6" height="32" fill="{d}" {s}/>'
            f'<rect x="170" y="60" width="6" height="32" fill="{d}" {s}/>'
            f'<circle cx="152" cy="76" r="5" fill="{d}" {s}/><circle cx="152" cy="76" r="2.2" fill="#fb923c"/>'
            # Top carry rail frame
            f'<path fill-rule="evenodd" d="M84,26 H184 V40 H174 V33 H94 V40 H84 Z" fill="{d}" {s}/>'
            # Main industrial receiver + long perforated cylindrical flame shroud
            f'<polygon points="52,40 172,40 172,58 58,58 48,50" fill="{a}" {r}/>'
            f'<rect x="168" y="39" width="98" height="12" rx="3" fill="{d}" {s}/>'
            f'{vents}'
            # Front nozzle & signature underslung pilot igniter hook + glowing orange pilot flame
            f'<polygon points="264,41 286,41 286,49 264,49" fill="{a}" {r}/>'
            f'<path d="M254,51 V62 H276" fill="none" stroke="{d}" stroke-width="3.2" stroke-linecap="round"/>'
            f'<ellipse cx="282" cy="56" rx="6" ry="3.4" fill="#ff7b1c"/>'
            f'<ellipse cx="281" cy="56" rx="3" ry="1.6" fill="#fef08a"/>'
        )
        mask = (
            '<polygon points="48,40 84,40 84,26 184,26 184,39 266,39 286,41 286,49 266,51 260,62 192,62 192,76 176,92 128,92 114,76 114,62 102,76 84,76 76,84 54,84 62,58 48,50"/>'
        )
        return detail, mask, "M7057"

    # 9: Fuel Rod Gun - curved Covenant shoulder launcher, wide flared cannon bell, steep top-mounted glowing green rod clip
    frg_cells = "".join(
        f'<rect x="{104 + k*3}" y="{16 + k*5.5}" width="18" height="3.2" rx="1" fill="#4ade80" transform="rotate(-12 {112 + k*3} {18 + k*5.5})"/>'
        for k in range(4)
    )
    detail = (
        # Steep 55-deg top-loading Fuel Rod magazine protruding upward-left from breech
        f'<path d="M108,42 L134,42 L123,11 C116,9 102,10 96,13 Z" fill="{a}" {r}/>'
        f'{frg_cells}'
        # Twin sculpted organic Covenant grips & curved rear shoulder arch
        f'<path d="M88,56 C98,62 98,72 84,86 L108,86 C118,74 122,63 128,56 Z" fill="{d}" {s}/>'
        f'<path d="M158,56 C168,62 168,72 154,86 L178,86 C188,74 192,63 198,56 Z" fill="{d}" {s}/>'
        # Main contoured organic Covenant launcher hull flaring smoothly into wide cannon bell
        f'<path d="M36,46 C44,38 78,36 138,37 C184,38 228,32 272,25 C280,38 280,60 272,73 C228,64 184,58 138,59 C78,60 44,58 36,50 Z" fill="{a}" {r}/>'
        # Dark organic dorsal/side panel seams + recessed glowing lime-green plasma chamber & front bell core
        f'<path d="M58,45 H114 V51 H58 Z" fill="{d}" {s}/>'
        f'<rect x="150" y="43" width="68" height="9" rx="4" fill="{d}" {s}/>'
        f'<rect x="156" y="46" width="56" height="3.2" rx="1.6" fill="#4ade80"/>'
        f'<ellipse cx="272" cy="49" rx="6" ry="18" fill="#07220d" stroke="#4ade80" stroke-width="1.6"/>'
        f'<ellipse cx="272" cy="49" rx="3" ry="11" fill="#6dff2e"/>'
    )
    mask = (
        '<path d="M40,42 L106,39 L96,12 L122,10 L134,38 L198,38 L272,26 L278,49 L272,72 L198,58 L186,58 L176,86 L154,86 L164,58 L118,58 L106,86 L84,86 L94,58 L40,56 Z"/>'
    )
    return detail, mask, "T-33 FRG"


def _scenic_crop(im: Image.Image, seed: int) -> Image.Image:
    """Create a varied, balanced 512x128 crop + optional mirror/grade from a 16:9 panoramic source."""
    w, h = im.size
    if seed % 2 == 1:
        im = ImageOps.mirror(im)
    crop_w = int(w * (0.72 + (seed % 5) * 0.06))
    crop_h = max(64, crop_w // 4)
    if crop_h > h:
        crop_h = h
        crop_w = min(w, crop_h * 4)
    max_x = max(0, w - crop_w)
    max_y = max(0, h - crop_h)
    ox = (max_x * ((seed * 37) % 100)) // 100
    oy = (max_y * ((seed * 53 + 17) % 100)) // 100
    return im.crop((ox, oy, ox + crop_w, oy + crop_h)).resize((512, 128), Image.LANCZOS)


def _tint_and_vignette(im: Image.Image, border_hex: str, hue_shift: float = 0.0, sat_mul: float = 1.0, idx: int = 0) -> Image.Image:
    arr = np.asarray(im.convert("RGB"), dtype=np.float32) / 255.0
    if abs(hue_shift) > 0.01 or abs(sat_mul - 1.0) > 0.01:
        lum = 0.299 * arr[..., 0] + 0.587 * arr[..., 1] + 0.114 * arr[..., 2]
        r_tint = ((int(border_hex[1:3], 16)) / 255.0)
        g_tint = ((int(border_hex[3:5], 16)) / 255.0)
        b_tint = ((int(border_hex[5:7], 16)) / 255.0)
        tint_col = np.array([r_tint, g_tint, b_tint], dtype=np.float32)
        arr = arr * (1.0 - abs(hue_shift) * 0.45) + (lum[..., None] * tint_col * 1.35) * (abs(hue_shift) * 0.45)
        arr = np.clip(arr * sat_mul, 0.0, 1.0)
    xs = np.linspace(0.0, 1.0, 512, dtype=np.float32)[None, :, None]
    left_scrim = np.clip(0.84 - xs * 1.12, 0.0, 0.84)
    bg_navy = np.array([6 / 255.0, 12 / 255.0, 24 / 255.0], dtype=np.float32)
    arr = arr * (1.0 - left_scrim) + bg_navy * left_scrim
    ys = np.arange(128, dtype=np.float32)[:, None, None]
    arr *= np.where((ys % 3) == 0, 0.94, 1.0)
    out = Image.fromarray(np.clip(arr * 255.0, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    draw = ImageDraw.Draw(out)
    r, g, b = int(border_hex[1:3], 16), int(border_hex[3:5], 16), int(border_hex[5:7], 16)
    draw.rectangle([0, 0, 511, 127], outline=(r, g, b, 210), width=2)
    draw.line([(16, 6), (180 + (idx % 6) * 18, 6)], fill=(r, g, b, 235), width=2)
    draw.line([(16, 121), (130 + (idx % 5) * 14, 121)], fill=(r, g, b, 170), width=1)
    for s in range(3):
        x0 = 492 - s * 11
        draw.polygon([(x0, 10), (x0 + 6, 10), (x0 + 2, 20), (x0 - 4, 20)], fill=(r, g, b, 190))
    return out


def _all_weapon_renders_present() -> bool:
    return all((WEAPON_RENDER_DIR / spec[0]).is_file() for spec in WEAPON_RENDER_SPECS)


def _hex_rgb(hex_str: str) -> tuple[int, int, int]:
    return int(hex_str[1:3], 16), int(hex_str[3:5], 16), int(hex_str[5:7], 16)


def _place_weapon_render(render_im: Image.Image, max_w: int, max_h: int, y_offset: int) -> tuple[Image.Image, int, int]:
    im = render_im.convert("RGBA")
    scale = min(max_w / im.width, max_h / im.height)
    nw = max(1, round(im.width * scale))
    nh = max(1, round(im.height * scale))
    scaled = im.resize((nw, nh), Image.Resampling.LANCZOS)
    r_ch, g_ch, b_ch, a_ch = scaled.split()
    rgb_sharp = Image.merge("RGB", (r_ch, g_ch, b_ch)).filter(
        ImageFilter.UnsharpMask(radius=0.8, percent=95, threshold=2)
    )
    r2, g2, b2 = rgb_sharp.split()
    scaled = Image.merge("RGBA", (r2, g2, b2, a_ch))
    px = max(170, min(488 - nw, 330 - nw // 2))
    py = max(10, min(118 - nh, 64 + y_offset - nh // 2))
    return scaled, px, py


def _grade_weapon_for_tier(im_rgba: Image.Image, pal: dict[str, str]) -> Image.Image:
    arr = np.asarray(im_rgba, dtype=np.float32)
    rgb = arr[..., :3] / 255.0
    alpha = arr[..., 3]

    cmax = np.max(rgb, axis=2)
    cmin = np.min(rgb, axis=2)
    sat = np.where(cmax > 1e-4, (cmax - cmin) / np.maximum(cmax, 1e-4), 0.0)
    lum = 0.299 * rgb[..., 0] + 0.587 * rgb[..., 1] + 0.114 * rgb[..., 2]

    emissive = np.clip((sat - 0.34) / 0.25, 0.0, 1.0) * np.clip((cmax - 0.32) / 0.25, 0.0, 1.0)

    # Smooth S-curve + slight highlight lift for crisp metallic specular separation
    lum_s = lum * lum * (3.0 - 2.0 * lum)
    lum_c = np.clip(0.55 * lum + 0.45 * lum_s + 0.03, 0.0, 1.0)

    stops_x = np.array([0.0, 0.34, 0.68, 1.0], dtype=np.float32)
    stops_rgb = np.array(
        [
            _hex_rgb(pal["dark_lo"]),
            _hex_rgb(pal["alloy_lo"]),
            _hex_rgb(pal["alloy_mid"]),
            _hex_rgb(pal["alloy_hi"]),
        ],
        dtype=np.float32,
    ) / 255.0

    ramp_rgb = np.empty_like(rgb)
    flat_lum = lum_c.ravel()
    for c in range(3):
        ramp_rgb[..., c] = np.interp(flat_lum, stops_x, stops_rgb[:, c]).reshape(lum_c.shape)

    chassis_rgb = 0.76 * ramp_rgb + 0.24 * rgb
    emissive_rgb = np.clip(rgb * 1.12, 0.0, 1.0)
    em_w = emissive[..., None]
    out_rgb = chassis_rgb * (1.0 - em_w) + emissive_rgb * em_w

    out = np.empty_like(arr, dtype=np.uint8)
    out[..., :3] = np.clip(out_rgb * 255.0, 0.0, 255.0).astype(np.uint8)
    out[..., 3] = np.clip(alpha, 0.0, 255.0).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def _build_armory_backdrop(pal: dict[str, str], t_idx: int) -> Image.Image:
    w, h = 512, 128
    xs = np.linspace(0.0, 1.0, w, dtype=np.float32)[None, :]
    ys = np.arange(h, dtype=np.float32)[:, None]

    c0 = np.array(_hex_rgb("#050a14"), dtype=np.float32)
    c1 = np.array(_hex_rgb(pal["bg_mid"]), dtype=np.float32)
    c2 = np.array(_hex_rgb(pal["bg_glow"]), dtype=np.float32)
    acc = np.array(_hex_rgb(pal["accent"]), dtype=np.float32)
    ahi = np.array(_hex_rgb(pal["alloy_hi"]), dtype=np.float32)

    t_left = np.clip(xs / 0.46, 0.0, 1.0)[..., None]
    t_right = np.clip((xs - 0.46) / 0.54, 0.0, 1.0)[..., None]
    base = np.where(xs[..., None] < 0.46, c0 * (1.0 - t_left) + c1 * t_left, c1 * (1.0 - t_right) + c2 * t_right)

    # Radial spotlight centered behind right armory bay
    px_grid = np.arange(w, dtype=np.float32)[None, :]
    py_grid = ys
    d2 = ((px_grid - 332.0) / 165.0) ** 2 + ((py_grid - 64.0) / 60.0) ** 2
    spot = np.clip(1.0 - d2, 0.0, 1.0) ** 1.6
    bg = base + (c2 * 0.45 + acc * 0.16) * spot[..., None]
    bg_im = Image.fromarray(np.clip(bg, 0.0, 255.0).astype(np.uint8), "RGB").convert("RGBA")

    # Supersampled 2x vector grid overlay (hex blueprint + divider + centerline + reticles + platinum sheen)
    ov = Image.new("RGBA", (w * 2, h * 2), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    ar, ag, ab = int(acc[0]), int(acc[1]), int(acc[2])
    hr, hg, hb = int(ahi[0]), int(ahi[1]), int(ahi[2])

    # Hex tile 48x40 in 2x space -> 24x20
    hex_col = (ar, ag, ab, 36)
    for hy in range(-40, h * 2 + 40, 40):
        for hx in range(-48, w * 2 + 48, 48):
            pts = [
                (hx + 12, hy),
                (hx + 36, hy),
                (hx + 48, hy + 20),
                (hx + 36, hy + 40),
                (hx + 12, hy + 40),
                (hx, hy + 20),
            ]
            od.line(pts + [pts[0]], fill=hex_col, width=2)

    if t_idx == 3:
        for k in range(7):
            x0 = (376 + k * 18) * 2
            od.line([(x0, h * 2), (x0 + 120, 0)], fill=(hr, hg, hb, 42), width=3)

    # Vertical technical divider at x=162 and dashed centerline at y=64
    od.line([(162 * 2, 0), (162 * 2, h * 2)], fill=(ar, ag, ab, 64), width=2)
    for dx in range(0, w * 2, 20):
        od.line([(dx, 64 * 2), (dx + 12, 64 * 2)], fill=(ar, ag, ab, 44), width=2)

    # Faint corner tactical reticle ticks in the right armory bay
    tick_col = (ar, ag, ab, 72)
    od.line([(174 * 2, 12 * 2), (186 * 2, 12 * 2)], fill=tick_col, width=2)
    od.line([(174 * 2, 12 * 2), (174 * 2, 22 * 2)], fill=tick_col, width=2)
    od.line([(488 * 2, 116 * 2), (500 * 2, 116 * 2)], fill=tick_col, width=2)
    od.line([(500 * 2, 106 * 2), (500 * 2, 116 * 2)], fill=tick_col, width=2)

    ov_sm = ov.resize((w, h), Image.Resampling.LANCZOS)
    return Image.alpha_composite(bg_im, ov_sm)


def _render_weapon_plate_from_render(
    render_im: Image.Image,
    w_code: str,
    pal: dict[str, str],
    t_idx: int,
    max_w: int,
    max_h: int,
    y_offset: int,
) -> Image.Image:
    w, h = 512, 128
    canvas = _build_armory_backdrop(pal, t_idx)
    scaled, px, py = _place_weapon_render(render_im, max_w, max_h, y_offset)
    graded = _grade_weapon_for_tier(scaled, pal)

    # Full-canvas weapon alpha for rim glow + drop shadow
    alpha_full = Image.new("L", (w, h), 0)
    alpha_full.paste(graded.getchannel("A"), (px, py))

    # 1. Soft tier-accent rim backlight behind weapon
    ar, ag, ab = _hex_rgb(pal["accent"])
    rim_alpha = alpha_full.filter(ImageFilter.GaussianBlur(radius=7)).point(lambda v: int(v * 0.34))
    rim_layer = Image.new("RGBA", (w, h), (ar, ag, ab, 0))
    rim_layer.putalpha(rim_alpha)
    canvas = Image.alpha_composite(canvas, rim_layer)

    # 2. Crisp dark drop shadow
    shad_mask = Image.new("L", (w, h), 0)
    shad_mask.paste(graded.getchannel("A"), (px + 3, py + 4))
    shad_mask = shad_mask.filter(ImageFilter.GaussianBlur(radius=3.5)).point(lambda v: int(v * 0.72))
    shad_layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    shad_layer.putalpha(shad_mask)
    canvas = Image.alpha_composite(canvas, shad_layer)

    # 3. Graded 3D weapon render
    weapon_layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    weapon_layer.paste(graded, (px, py), graded)
    canvas = Image.alpha_composite(canvas, weapon_layer)

    # 4. Smooth dark left legibility scrim (x=0..162) for emblem & gamertag overlays
    scrim = np.zeros((h, w, 4), dtype=np.uint8)
    xs_scrim = np.arange(162, dtype=np.float32)
    scrim_a = np.clip((1.0 - xs_scrim / 162.0) ** 1.35 * 195.0, 0.0, 255.0).astype(np.uint8)
    scrim[:, :162, 0] = 5
    scrim[:, :162, 1] = 10
    scrim[:, :162, 2] = 20
    scrim[:, :162, 3] = scrim_a[None, :]
    canvas = Image.alpha_composite(canvas, Image.fromarray(scrim, "RGBA"))

    # 5. Top-right tier pips, bottom-right weapon designation, and crisp 2px border
    chrome = Image.new("RGBA", (w * 2, h * 2), (0, 0, 0, 0))
    cd = ImageDraw.Draw(chrome)
    for p in range(t_idx + 1):
        ox = (434 + p * 15) * 2
        cd.polygon(
            [(ox, 26), (ox + 20, 26), (ox + 12, 44), (ox - 8, 44)],
            fill=(ar, ag, ab, 245),
        )
    try:
        font = ImageFont.truetype(r"C:\Windows\Fonts\segoeuib.ttf", 22)
    except Exception:
        font = ImageFont.load_default()
    cd.text((496 * 2, 117 * 2), w_code, fill=(ar, ag, ab, 200), font=font, anchor="rs")
    cd.rectangle([1, 1, w * 2 - 2, h * 2 - 2], outline=(ar, ag, ab, 224), width=4)
    canvas = Image.alpha_composite(canvas, chrome.resize((w, h), Image.Resampling.LANCZOS))
    return canvas


def render_weapon_mastery_plates(out_dir: Path) -> list[Image.Image]:
    """Render 40 armory mastery plates (np_16..np_55) from clean-room 3D weapon renders (with SVG fallback)."""
    if _all_weapon_renders_present():
        plates: list[Image.Image] = []
        idx = 0
        for fname, w_code, max_w, max_h, y_off in WEAPON_RENDER_SPECS:
            with Image.open(WEAPON_RENDER_DIR / fname) as raw_im:
                render_im = raw_im.convert("RGBA")
                for t_idx, pal in enumerate(WEAPON_TIERS):
                    im = _render_weapon_plate_from_render(render_im, w_code, pal, t_idx, max_w, max_h, y_off)
                    im.save(out_dir / f"np_{16 + idx:02d}.png", optimize=True)
                    plates.append(im)
                    idx += 1
        return plates

    svgs = []
    for w_idx in range(10):
        detail_svg, _, w_code = _build_halo_ce_weapon_svg(w_idx)
        for t_idx, pal in enumerate(WEAPON_TIERS):
            accent = pal["accent"]
            pips = "".join(
                f'<polygon points="{434 + p*15},13 {444 + p*15},13 {440 + p*15},22 {430 + p*15},22" fill="{accent}"/>'
                for p in range(t_idx + 1)
            )
            shimmer_lines = "".join(f'<line x1="{380 + k*16}" y1="128" x2="{440 + k*16}" y2="0"/>' for k in range(6))
            shimmer = (
                f'<g opacity="0.16" stroke="{pal["alloy_hi"]}" stroke-width="1.2">{shimmer_lines}</g>'
                if t_idx == 3 else ""
            )
            svg = (
                f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 128" width="512" height="128">'
                f'<defs>'
                f'<linearGradient id="bg" x1="0" y1="0" x2="1" y2="0">'
                f'<stop offset="0%" stop-color="#050a14"/><stop offset="48%" stop-color="{pal["bg_mid"]}"/><stop offset="100%" stop-color="{pal["bg_glow"]}"/>'
                f'</linearGradient>'
                f'<pattern id="hex" width="24" height="20" patternUnits="userSpaceOnUse">'
                f'<path d="M6,0 L18,0 L24,10 L18,20 L6,20 L0,10 Z" fill="none" stroke="{accent}" stroke-width="0.65" opacity="0.16"/>'
                f'</pattern>'
                f'<linearGradient id="alloy" x1="0" y1="0" x2="0.2" y2="1">'
                f'<stop offset="0%" stop-color="{pal["alloy_hi"]}"/><stop offset="52%" stop-color="{pal["alloy_mid"]}"/><stop offset="100%" stop-color="{pal["alloy_lo"]}"/>'
                f'</linearGradient>'
                f'<linearGradient id="dark" x1="0" y1="0" x2="0" y2="1">'
                f'<stop offset="0%" stop-color="{pal["dark_hi"]}"/><stop offset="100%" stop-color="{pal["dark_lo"]}"/>'
                f'</linearGradient>'
                f'<linearGradient id="rim" x1="0" y1="0" x2="1" y2="1">'
                f'<stop offset="0%" stop-color="{pal["rim"]}"/><stop offset="100%" stop-color="{accent}"/>'
                f'</linearGradient>'
                f'<filter id="drop" x="-10%" y="-10%" width="125%" height="125%">'
                f'<feDropShadow dx="3" dy="4" stdDeviation="2.5" flood-color="#000000" flood-opacity="0.72"/>'
                f'</filter>'
                f'</defs>'
                f'<rect width="512" height="128" fill="url(#bg)"/>'
                f'<rect width="512" height="128" fill="url(#hex)"/>'
                f'{shimmer}'
                f'<line x1="162" y1="0" x2="162" y2="128" stroke="{accent}" stroke-width="1" opacity="0.24"/>'
                f'<line x1="0" y1="64" x2="512" y2="64" stroke="{accent}" stroke-width="0.8" stroke-dasharray="6 4" opacity="0.18"/>'
                f'<g transform="translate(158, 9) scale(1.03)" filter="url(#drop)">{detail_svg}</g>'
                f'{pips}'
                f'<text x="496" y="116" text-anchor="end" font-family="Segoe UI, Arial, sans-serif" font-weight="700" font-size="10" letter-spacing="1.5" fill="{accent}" opacity="0.72">{w_code}</text>'
                f'<rect x="1" y="1" width="510" height="126" fill="none" stroke="{accent}" stroke-width="2" opacity="0.88"/>'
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
    """Render 10 weapon silhouette [glow_u8, core_u8] masks (512x128x2) from 3D weapon renders (with SVG fallback)."""
    if _all_weapon_renders_present():
        blobs: list[tuple[bytes, int]] = []
        for fname, _, max_w, max_h, y_off in WEAPON_RENDER_SPECS:
            with Image.open(WEAPON_RENDER_DIR / fname) as raw_im:
                scaled, px, py = _place_weapon_render(raw_im.convert("RGBA"), max_w, max_h, y_off)
            core_alpha = Image.new("L", (512, 128), 0)
            core_alpha.paste(scaled.getchannel("A"), (px, py))
            glow_alpha = core_alpha.filter(ImageFilter.GaussianBlur(radius=5))
            c_arr = np.asarray(core_alpha, dtype=np.uint8)
            g_arr = np.asarray(glow_alpha, dtype=np.uint8)
            packed = np.empty((128, 512, 2), dtype=np.uint8)
            packed[..., 0] = g_arr
            packed[..., 1] = c_arr
            raw = packed.tobytes()
            blobs.append((zlib.compress(raw, 9), len(raw)))
        return blobs

    svgs = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 128" width="512" height="128">'
        f'<g transform="translate(158, 9) scale(1.03)" fill="#FFFFFF">{_build_halo_ce_weapon_svg(w_idx)[1]}</g></svg>'
        for w_idx in range(10)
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
    fg_count = (fg_atlas.width // 64) * (fg_atlas.height // 64)
    fg_count = min(fg_count, 196)
    fg_blobs: list[tuple[bytes, int]] = []
    for i in range(fg_count):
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


# Season 2: Installation 04 Reclaimer — 24 Nameplates (IDs 157..180)
SEASON2_NP_DEFS: list[tuple[int, str, str, str, int, int, str, str, str]] = [
    # Battlefronts (157..164)
    (157, "s2_autumn_orbit",     "Autumn Orbit",           "Battlefronts", 1,  50, "#0b1e36", "#38bdf8", "orbit"),
    (158, "s2_blood_gulch",      "Blood Gulch Canyon",     "Battlefronts", 1,  50, "#3a1c0e", "#f59e0b", "canyon"),
    (159, "s2_sidewinder",       "Sidewinder Glacier",     "Battlefronts", 1,  50, "#0b2538", "#7dd3fc", "glacier"),
    (160, "s2_cartographer",     "Silent Cartographer",    "Battlefronts", 1,  50, "#0a2a36", "#2dd4bf", "island"),
    (161, "s2_truth_rec",        "Truth & Reconciliation", "Battlefronts", 2,  75, "#240f3b", "#c084fc", "grav"),
    (162, "s2_two_betrayals",    "Two Betrayals Snowfall", "Battlefronts", 2,  75, "#11243a", "#93c5fd", "pulse"),
    (163, "s2_chill_out",        "Chill Out Reactor",      "Battlefronts", 2,  75, "#0d2633", "#22d3ee", "reactor"),
    (164, "s2_hang_em_high",     "Hang 'Em High Catwalks", "Battlefronts", 2,  75, "#1c2430", "#fbbf24", "catwalk"),
    # Factions (165..172)
    (165, "s2_pillar_crew",      "UNSC Pillar Crew",       "Factions",     2,  75, "#152538", "#60a5fa", "unsc"),
    (166, "s2_odst_drop",        "ODST Helljumpers",       "Factions",     2,  75, "#161b26", "#94a3b8", "odst"),
    (167, "s2_mjolnir_mk5",      "MJOLNIR Mk.V Foundry",   "Factions",     3, 100, "#1c2b16", "#eab308", "mk5"),
    (168, "s2_sangheili_zealot", "Sangheili Zealot",       "Factions",     3, 100, "#33170b", "#facc15", "zealot"),
    (169, "s2_specops_stealth",  "Spec-Ops Stealth",       "Factions",     3, 100, "#19152c", "#a855f7", "stealth"),
    (170, "s2_mgalekgolo",       "Mgalekgolo Bond",        "Factions",     3, 100, "#0c2238", "#4ade80", "hunter"),
    (171, "s2_quarantine",       "Quarantine Zone",        "Factions",     3, 100, "#1e2a10", "#a3e635", "flood"),
    (172, "s2_sentinels",        "Forerunner Sentinels",   "Factions",     3, 100, "#122436", "#f97316", "sentinel"),
    # Mythic (173..180)
    (173, "s2_slipspace",        "Slipspace Transit",      "Mythic",       4, 150, "#180d3a", "#38bdf8", "slipspace"),
    (174, "s2_control_room",     "Control Room Spire",     "Mythic",       4, 150, "#0b2434", "#22d3ee", "spire"),
    (175, "s2_maw_run",          "Maw Reactor Run",        "Mythic",       4, 150, "#38120a", "#fb7185", "maw"),
    (176, "s2_library_vault",    "Library Index Vault",    "Mythic",       4, 150, "#102826", "#34d399", "index"),
    (177, "s2_laso_veteran",     "LASO Veteran",           "Mythic",       5, 200, "#291016", "#f43f5e", "laso"),
    (178, "s2_killtacular",      "Killtacular Surge",      "Mythic",       5, 200, "#241908", "#fde047", "stars"),
    (179, "s2_cartographer_pr",  "Cartographer Prime",     "Mythic",       5, 200, "#0b273b", "#67e8f9", "ring"),
    (180, "s2_reclaimer_asc",    "Reclaimer Ascendant",    "Mythic",       5, 200, "#1d1438", "#facc15", "reclaimer"),
]


def _s2_motif_svg(motif: str, acc: str) -> str:
    if motif == "orbit":
        return (
            f'<path d="M290,128 Q350,20 420,-10" fill="none" stroke="{acc}" stroke-width="16" opacity="0.28"/>'
            f'<path d="M294,128 Q354,20 424,-10" fill="none" stroke="#e0f2fe" stroke-width="3" opacity="0.65"/>'
            f'<polygon points="220,66 340,56 364,62 346,74 226,76" fill="#1e293b" stroke="{acc}" stroke-width="1.5"/>'
            f'<polygon points="232,76 268,75 260,86 226,86" fill="#0f172a" stroke="{acc}" stroke-width="1.2"/>'
            f'<circle cx="218" cy="70" r="3" fill="#38bdf8"/><circle cx="222" cy="80" r="2.5" fill="#7dd3fc"/>'
        )
    if motif == "canyon":
        return (
            f'<polygon points="165,128 220,52 276,78 336,42 396,76 458,34 512,68 512,128" fill="#431d0c" opacity="0.88"/>'
            f'<polygon points="240,128 310,82 372,102 440,68 512,96 512,128" fill="#7c2d12" opacity="0.72"/>'
            f'<polygon points="418,86 462,80 472,96 414,96" fill="#0f172a" stroke="{acc}" stroke-width="1.4"/>'
            f'<circle cx="442" cy="88" r="3.5" fill="#38bdf8"/>'
        )
    if motif == "glacier":
        return (
            f'<polygon points="175,128 245,32 308,82 372,24 446,74 512,28 512,128" fill="#0f344d" opacity="0.85"/>'
            f'<polygon points="245,32 274,62 232,84 198,96" fill="#bae6fd" opacity="0.28"/>'
            f'<polygon points="372,24 410,60 366,76 336,56" fill="#e0f2fe" opacity="0.32"/>'
        )
    if motif == "island":
        return (
            f'<rect x="170" y="92" width="342" height="36" fill="#082f49" opacity="0.85"/>'
            f'<polygon points="260,92 315,36 378,36 420,92" fill="#134e4a" stroke="{acc}" stroke-width="1.4"/>'
            f'<polygon points="334,42 358,42 352,86 340,86" fill="{acc}" opacity="0.55"/>'
            f'<circle cx="445" cy="40" r="18" fill="{acc}" opacity="0.24"/>'
        )
    if motif == "grav":
        return (
            f'<ellipse cx="356" cy="28" rx="95" ry="15" fill="#3b0764" stroke="{acc}" stroke-width="2"/>'
            f'<polygon points="330,41 382,41 402,128 310,128" fill="url(#beam)" opacity="0.72"/>'
            f'<circle cx="356" cy="68" r="14" fill="{acc}" opacity="0.38"/>'
        )
    if motif == "pulse":
        return (
            f'<polygon points="280,128 332,20 356,20 408,128" fill="#1e3a5f" stroke="{acc}" stroke-width="1.6"/>'
            f'<rect x="339" y="0" width="10" height="128" fill="{acc}" opacity="0.72"/>'
            f'<circle cx="344" cy="42" r="24" fill="none" stroke="#e0f2fe" stroke-width="1.5" opacity="0.55"/>'
        )
    if motif == "reactor":
        return (
            f'<circle cx="370" cy="64" r="46" fill="none" stroke="{acc}" stroke-width="4" stroke-dasharray="18 8" opacity="0.65"/>'
            f'<circle cx="370" cy="64" r="24" fill="#083344" stroke="{acc}" stroke-width="2.5"/>'
            f'<circle cx="370" cy="64" r="10" fill="#a5f3fc"/>'
        )
    if motif == "catwalk":
        return (
            f'<line x1="180" y1="86" x2="500" y2="86" stroke="{acc}" stroke-width="5" opacity="0.8"/>'
            f'<line x1="210" y1="44" x2="480" y2="44" stroke="#64748b" stroke-width="4" opacity="0.75"/>'
            + "".join(f'<line x1="{220 + k*46}" y1="44" x2="{220 + k*46}" y2="128" stroke="#94a3b8" stroke-width="2.5" opacity="0.55"/>' for k in range(6))
        )
    if motif == "unsc":
        return (
            f'<path d="M235,54 L310,44 L365,64 L310,84 L235,74 Z" fill="#1e3a5f" stroke="{acc}" stroke-width="1.8"/>'
            f'<polygon points="365,64 468,30 436,64 468,98" fill="{acc}" opacity="0.68"/>'
            f'<circle cx="332" cy="64" r="14" fill="none" stroke="#e0f2fe" stroke-width="2"/>'
        )
    if motif == "odst":
        return (
            "".join(
                f'<g transform="translate({250 + k*66},{30 + (k%2)*22}) rotate(22)">'
                f'<line x1="0" y1="-55" x2="0" y2="0" stroke="#fb923c" stroke-width="3" opacity="0.7"/>'
                f'<polygon points="-8,0 8,0 10,22 0,34 -10,22" fill="#1e293b" stroke="{acc}" stroke-width="1.5"/>'
                f'</g>'
                for k in range(4)
            )
        )
    if motif == "mk5":
        return (
            f'<polygon points="290,18 418,18 446,56 426,110 282,110 264,56" fill="#2d4222" stroke="{acc}" stroke-width="2"/>'
            f'<polygon points="304,48 408,48 396,82 316,82" fill="{acc}" stroke="#fef08a" stroke-width="1.5"/>'
            f'<polygon points="326,20 386,20 380,34 332,34" fill="#4b6b37"/>'
        )
    if motif == "zealot":
        return (
            f'<g transform="translate(-16,-4) scale(0.92)">'
            f'<path d="M292,16 C262,56 266,94 294,116 C306,86 318,52 320,24 Z" fill="#38bdf8" stroke="#e0f2fe" stroke-width="1.8" opacity="0.9"/>'
            f'<path d="M416,16 C446,56 442,94 414,116 C402,86 390,52 388,24 Z" fill="#38bdf8" stroke="#e0f2fe" stroke-width="1.8" opacity="0.9"/>'
            f'<polygon points="334,42 374,42 390,74 354,102 318,74" fill="#78350f" stroke="{acc}" stroke-width="2.2"/>'
            f'</g>'
        )
    if motif == "stealth":
        return (
            f'<polygon points="250,96 355,20 462,96 355,68" fill="#2e1065" stroke="{acc}" stroke-width="2"/>'
            f'<ellipse cx="355" cy="54" rx="22" ry="9" fill="{acc}" opacity="0.72"/>'
        )
    if motif == "hunter":
        return (
            f'<polygon points="274,24 388,16 440,56 400,114 292,108" fill="#0f2942" stroke="#38bdf8" stroke-width="2"/>'
            f'<rect x="338" y="48" width="68" height="22" rx="6" fill="#062e18" stroke="{acc}" stroke-width="2"/>'
            f'<circle cx="384" cy="59" r="9" fill="{acc}"/>'
        )
    if motif == "flood":
        return (
            f'<ellipse cx="356" cy="58" rx="48" ry="26" fill="#365314" stroke="{acc}" stroke-width="2"/>'
            f'<circle cx="290" cy="40" r="10" fill="{acc}" opacity="0.45"/><circle cx="430" cy="84" r="14" fill="{acc}" opacity="0.38"/>'
            f'<path d="M316,74 Q290,104 274,124 M346,80 Q340,106 334,126 M378,80 Q388,108 400,126 M400,72 Q428,98 446,120" stroke="{acc}" stroke-width="4" stroke-linecap="round" fill="none"/>'
        )
    if motif == "sentinel":
        return (
            f'<polygon points="260,64 336,24 412,64 336,104" fill="#1e293b" stroke="#94a3b8" stroke-width="2"/>'
            f'<circle cx="336" cy="64" r="18" fill="#0f172a" stroke="{acc}" stroke-width="2.5"/>'
            f'<rect x="352" y="60" width="160" height="8" fill="{acc}" opacity="0.85"/>'
        )
    if motif == "slipspace":
        return (
            f'<polygon points="366,10 420,64 366,118 312,64" fill="none" stroke="{acc}" stroke-width="4"/>'
            f'<polygon points="366,24 406,64 366,104 326,64" fill="none" stroke="#c084fc" stroke-width="3"/>'
            f'<circle cx="366" cy="64" r="16" fill="#e0f2fe" opacity="0.88"/>'
        )
    if motif == "spire":
        return (
            f'<polygon points="316,128 346,12 374,12 404,128" fill="#164e63" stroke="{acc}" stroke-width="2"/>'
            f'<polygon points="248,128 286,44 304,44 278,128" fill="#0e7490" opacity="0.72"/>'
            f'<polygon points="442,128 416,44 434,44 472,128" fill="#0e7490" opacity="0.72"/>'
        )
    if motif == "maw":
        return (
            f'<rect x="210" y="24" width="290" height="16" fill="#450a0a" stroke="{acc}" stroke-width="1.5"/>'
            f'<rect x="210" y="92" width="290" height="16" fill="#450a0a" stroke="{acc}" stroke-width="1.5"/>'
            f'<ellipse cx="368" cy="64" rx="56" ry="22" fill="#f97316" opacity="0.85"/><ellipse cx="368" cy="64" rx="28" ry="10" fill="#fef08a"/>'
        )
    if motif == "index":
        return (
            f'<polygon points="326,20 406,20 406,108 326,108" fill="#064e3b" stroke="{acc}" stroke-width="2"/>'
            f'<circle cx="366" cy="64" r="24" fill="#022c22" stroke="{acc}" stroke-width="3"/>'
            f'<circle cx="366" cy="64" r="9" fill="#6ee7b7"/>'
        )
    if motif == "laso":
        return (
            f'<polygon points="328,22 404,22 416,58 394,82 394,106 338,106 338,82 316,58" fill="#4c0519" stroke="{acc}" stroke-width="2.5"/>'
            f'<line x1="286" y1="22" x2="446" y2="108" stroke="{acc}" stroke-width="5" opacity="0.82"/>'
            f'<line x1="446" y1="22" x2="286" y2="108" stroke="{acc}" stroke-width="5" opacity="0.82"/>'
        )
    if motif == "stars":
        return (
            f'<polygon points="366,14 380,46 414,48 386,70 396,104 366,84 336,104 346,70 318,48 352,46" fill="{acc}" stroke="#fffbeb" stroke-width="2"/>'
            f'<circle cx="290" cy="64" r="10" fill="{acc}" opacity="0.65"/><circle cx="442" cy="64" r="10" fill="{acc}" opacity="0.65"/>'
        )
    if motif == "ring":
        return (
            f'<circle cx="366" cy="64" r="46" fill="none" stroke="{acc}" stroke-width="10"/>'
            f'<circle cx="366" cy="64" r="24" fill="none" stroke="#e0f2fe" stroke-width="3"/>'
            f'<rect x="360" y="10" width="12" height="108" fill="{acc}" opacity="0.4"/>'
        )
    # reclaimer mythic crest
    return (
        f'<polygon points="366,12 430,44 410,110 322,110 302,44" fill="#312e81" stroke="{acc}" stroke-width="2.8"/>'
        f'<polygon points="366,24 410,50 396,96 336,96 322,50" fill="{acc}" opacity="0.34"/>'
        f'<circle cx="366" cy="64" r="16" fill="{acc}"/>'
    )


def render_season2_plates(out_dir: Path) -> list[Image.Image]:
    """Render 24 bespoke Season 2 Reclaimer nameplates (np_157..np_180) + write pack manifest.txt."""
    svgs: list[str] = []
    for np_id, slug, name, category, tier, cost_cr, bg_mid, acc, motif in SEASON2_NP_DEFS:
        pips = "".join(
            f'<polygon points="{430 + p*15},13 {440 + p*15},13 {436 + p*15},22 {426 + p*15},22" fill="{acc}"/>'
            for p in range(tier)
        )
        art = _s2_motif_svg(motif, acc)
        svg = (
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 128" width="512" height="128">'
            f'<defs>'
            f'<linearGradient id="bg" x1="0" y1="0" x2="1" y2="0">'
            f'<stop offset="0%" stop-color="#050a14"/><stop offset="46%" stop-color="{bg_mid}"/><stop offset="100%" stop-color="#091322"/>'
            f'</linearGradient>'
            f'<linearGradient id="beam" x1="0" y1="0" x2="0" y2="1">'
            f'<stop offset="0%" stop-color="{acc}" stop-opacity="0.9"/><stop offset="100%" stop-color="{acc}" stop-opacity="0.1"/>'
            f'</linearGradient>'
            f'<pattern id="grid" width="20" height="20" patternUnits="userSpaceOnUse">'
            f'<path d="M20,0 L0,0 L0,20" fill="none" stroke="{acc}" stroke-width="0.6" opacity="0.14"/>'
            f'</pattern>'
            f'</defs>'
            f'<rect width="512" height="128" fill="url(#bg)"/>'
            f'<rect width="512" height="128" fill="url(#grid)"/>'
            f'{art}'
            f'<linearGradient id="scrim" x1="0" y1="0" x2="1" y2="0">'
            f'<stop offset="0%" stop-color="#050a14" stop-opacity="0.92"/><stop offset="42%" stop-color="#050a14" stop-opacity="0.65"/><stop offset="70%" stop-color="#050a14" stop-opacity="0"/>'
            f'</linearGradient>'
            f'<rect width="512" height="128" fill="url(#scrim)"/>'
            f'{pips}'
            f'<text x="496" y="116" text-anchor="end" font-family="Segoe UI, Arial, sans-serif" font-weight="700" font-size="9.5" letter-spacing="1.4" fill="{acc}" opacity="0.72">S2 // {category.upper()}</text>'
            f'<rect x="1" y="1" width="510" height="126" fill="none" stroke="{acc}" stroke-width="2" opacity="0.88"/>'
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
    pack_dir = ROOT / "Faber_data" / "cosmetics" / "packs" / "s2_reclaimer"
    pack_dir.mkdir(parents=True, exist_ok=True)
    man_lines = [
        "PACK_ID:s2_reclaimer",
        "PACK_NAME:S2: Reclaimer",
        "SEASON:2",
        "SEASON_TITLE:Season 2: Installation 04 Reclaimer",
    ]
    for idx, b64 in enumerate(received["data"]["out"]):
        np_id, slug, name, category, tier, cost_cr, _, _, _ = SEASON2_NP_DEFS[idx]
        im = Image.frombytes("RGBA", (512, 128), base64.b64decode(b64))
        im.save(out_dir / f"np_{np_id}.png", optimize=True)
        man_lines.append(f"ITEM:{np_id}|{slug}|{name}|{category}|{tier}|{cost_cr}|np_{np_id}.png")
        plates.append(im)
    (pack_dir / "manifest.txt").write_text("\n".join(man_lines) + "\n", encoding="utf-8", newline="\n")
    return plates


def write_fabersuite_full_header(
    out_header: Path,
    fg_blobs: list[tuple[bytes, int]],
    bg_blobs: list[tuple[bytes, int] | None],
    np_core_items: list[tuple[bytes, int]],
    extra_items: list[tuple[bytes, int]],
    wp_items: list[tuple[bytes, int]],
) -> None:
    lines = [
        f"/* Auto-generated Clean-Room Emblems ({len(fg_blobs)}), Backgrounds ({len(bg_blobs)}), Nameplates (44 fallback) & Armory Masks ({len(wp_items)}) */",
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
    ap.add_argument("--weapons-only", action="store_true")
    ap.add_argument("--season2-only", action="store_true")
    args = ap.parse_args()

    out_dir = ROOT / "web" / "faberlive" / "nameplates"
    out_dir.mkdir(parents=True, exist_ok=True)

    if args.weapons_only:
        render_weapon_mastery_plates(out_dir)
        print(f"Regenerated 40 Halo CE weapon mastery plates (np_16..np_55) in {out_dir}")
        return

    if args.season2_only:
        render_season2_plates(out_dir)
        print(f"Generated 24 Season 2 Reclaimer plates (np_157..np_180) in {out_dir} and Faber_data/cosmetics/packs/s2_reclaimer/manifest.txt")
        return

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
