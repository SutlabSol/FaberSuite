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

CORE_NAMES: list[str] = [
    "Wolf", "Falcon", "Anvil", "Orbital Compass",
    "Crossed Sabers", "Sentinel Eye", "Crown", "Nova Star",
    "Dragon", "Lion", "Owl", "Shark",
    "Scorpion", "Lightning", "Anchor", "Rocket",
    "Shield Crest", "Atomic", "Cyber Skull",
    "Ace of Spades", "Prism Diamond", "Trident", "Winged Blade",
    "Hex Star",
]

FRAME_SUFFIXES: list[str] = ["", "Ring", "Hex", "Octa", "Arc", "Wings", "Crest"]

BG_NAMES: list[str] = [
    "None", "Circle", "Shield", "Diamond", "Hexagon", "Octagon", "Cross", "Square",
    "Star", "Banner", "Chevron", "Oval", "Cog Gear", "Winged Crest", "Forerunner Ring", "Mythic Laurel",
]

# Season 2: Installation 04 Reclaimer — 32 bespoke unlockable emblems (IDs 164..195)
SEASON2_EMBLEM_DEFS: list[tuple[int, str, str, str, int, int]] = [
    # Tier 1 (50 cR, 8 emblems: 164..171)
    (164, "s2_em_164", "s2_spartan_visor",  "Spartan Visor",     1,  50),
    (165, "s2_em_165", "s2_energy_blade",   "Energy Blade",      1,  50),
    (166, "s2_em_166", "s2_orbital_ring",   "Orbital Ring",      1,  50),
    (167, "s2_em_167", "s2_drop_pod",       "Drop Pod",          1,  50),
    (168, "s2_em_168", "s2_warthog_wheel",  "Warthog Wheel",     1,  50),
    (169, "s2_em_169", "s2_plasma_core",    "Plasma Core",       1,  50),
    (170, "s2_em_170", "s2_biohazard",      "Biohazard",         1,  50),
    (171, "s2_em_171", "s2_radiation",      "Radiation",         1,  50),
    # Tier 2 (75 cR, 8 emblems: 172..179)
    (172, "s2_em_172", "s2_crosshairs",     "Crosshairs",        2,  75),
    (173, "s2_em_173", "s2_flaming_skull",  "Flaming Skull",     2,  75),
    (174, "s2_em_174", "s2_valkyrie_helm",  "Valkyrie Helm",     2,  75),
    (175, "s2_em_175", "s2_twin_axes",      "Twin Axes",         2,  75),
    (176, "s2_em_176", "s2_phoenix_rising", "Phoenix Rising",    2,  75),
    (177, "s2_em_177", "s2_cobra_strike",   "Cobra Strike",      2,  75),
    (178, "s2_em_178", "s2_bear_claw",      "Bear Claw",         2,  75),
    (179, "s2_em_179", "s2_hornet",         "Hornet",            2,  75),
    # Tier 3 (100 cR, 8 emblems: 180..187)
    (180, "s2_em_180", "s2_spartan_spear",  "Spartan Spear",     3, 100),
    (181, "s2_em_181", "s2_killstreak_star","Killstreak Star",   3, 100),
    (182, "s2_em_182", "s2_flag_runner",    "Flag Runner",       3, 100),
    (183, "s2_em_183", "s2_crown_skull",    "Crown Skull",       3, 100),
    (184, "s2_em_184", "s2_forerunner_glyph","Forerunner Glyph", 3, 100),
    (185, "s2_em_185", "s2_sentinel_beam",  "Sentinel Beam",     3, 100),
    (186, "s2_em_186", "s2_flood_spore",    "Flood Spore",       3, 100),
    (187, "s2_em_187", "s2_aegis_gate",     "Aegis Gate",        3, 100),
    # Tier 4 (150 cR, 4 emblems: 188..191)
    (188, "s2_em_188", "s2_slipspace_portal","Slipspace Portal", 4, 150),
    (189, "s2_em_189", "s2_supernova",      "Supernova",         4, 150),
    (190, "s2_em_190", "s2_tactical_compass","Tactical Compass", 4, 150),
    (191, "s2_em_191", "s2_winged_chevron", "Winged Chevron",    4, 150),
    # Tier 5 (200 cR, 4 emblems: 192..195)
    (192, "s2_em_192", "s2_iron_fist",      "Iron Fist",         5, 200),
    (193, "s2_em_193", "s2_manta",          "Manta",             5, 200),
    (194, "s2_em_194", "s2_juggernaut",     "Juggernaut",        5, 200),
    (195, "s2_em_195", "s2_reclaimer_crest","Reclaimer Crest",   5, 200),
]

FG_NAMES: list[str] = list(CORE_NAMES) + [
    f"{CORE_NAMES[(slot - 24) % len(CORE_NAMES)]} ({FRAME_SUFFIXES[1 + (((slot - 24) // len(CORE_NAMES)) % 6)]})"
    for slot in range(24, 164)
] + [row[3] for row in SEASON2_EMBLEM_DEFS]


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


def build_season2_emblem_svgs() -> list[str]:
    items = [
        # 164: Spartan Visor
        f'<polygon points="36,24 92,24 104,50 94,96 76,106 52,106 34,96 24,50" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="36,46 92,46 86,70 42,70" fill="{SEC}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="50,24 78,24 74,36 54,36" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
        f'<rect x="50" y="84" width="28" height="10" rx="3" fill="{DRK}"/>',
        # 165: Energy Blade
        f'<path d="M40,22 C24,50 26,82 42,108 C48,82 54,54 54,30 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<path d="M88,22 C104,50 102,82 86,108 C80,82 74,54 74,30 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<rect x="44" y="54" width="40" height="14" rx="4" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<circle cx="64" cy="61" r="5" fill="{DRK}"/>',
        # 166: Orbital Ring
        f'<circle cx="64" cy="64" r="24" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<ellipse cx="64" cy="64" rx="54" ry="20" transform="rotate(-24 64 64)" fill="none" stroke="{PRI}" stroke-width="9"/>'
        f'<ellipse cx="64" cy="64" rx="54" ry="20" transform="rotate(-24 64 64)" fill="none" stroke="{DRK}" stroke-width="3"/>'
        f'<circle cx="102" cy="46" r="6" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>',
        # 167: Drop Pod
        f'<polygon points="52,20 76,20 90,46 94,88 74,108 54,108 34,88 38,46" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="48,44 80,44 76,74 52,74" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<polygon points="22,86 38,68 42,96" fill="{SEC}" stroke="{DRK}" stroke-width="3"/><polygon points="106,86 90,68 86,96" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>',
        # 168: Warthog Wheel
        f'<circle cx="64" cy="64" r="46" fill="{PRI}" stroke="{DRK}" stroke-width="5"/>'
        f'<circle cx="64" cy="64" r="28" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>'
        f'<rect x="59" y="34" width="10" height="60" fill="{DRK}"/><rect x="34" y="59" width="60" height="10" fill="{DRK}"/>'
        f'<circle cx="64" cy="64" r="10" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>',
        # 169: Plasma Core
        f'<circle cx="64" cy="64" r="44" fill="none" stroke="{PRI}" stroke-width="8" stroke-dasharray="28 12"/>'
        f'<polygon points="{_star(64, 64, 34, 15, 6)}" fill="{SEC}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<circle cx="64" cy="64" r="10" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>',
        # 170: Biohazard
        f'<g fill="none" stroke="{PRI}" stroke-width="9"><circle cx="64" cy="40" r="20"/><circle cx="43" cy="76" r="20"/><circle cx="85" cy="76" r="20"/></g>'
        f'<circle cx="64" cy="64" r="14" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>'
        f'<circle cx="64" cy="64" r="5" fill="{DRK}"/>',
        # 171: Radiation
        f'<circle cx="64" cy="64" r="46" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>'
        f'<path d="M64,64 L44,24 A44,44 0 0,1 84,24 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>'
        f'<path d="M64,64 L104,76 A44,44 0 0,1 80,104 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>'
        f'<path d="M64,64 L48,104 A44,44 0 0,1 24,76 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>'
        f'<circle cx="64" cy="64" r="11" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>',
        # 172: Crosshairs
        f'<circle cx="64" cy="64" r="42" fill="none" stroke="{PRI}" stroke-width="7"/>'
        f'<circle cx="64" cy="64" r="22" fill="none" stroke="{SEC}" stroke-width="5"/>'
        f'<rect x="60" y="10" width="8" height="28" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/><rect x="60" y="90" width="8" height="28" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
        f'<rect x="10" y="60" width="28" height="8" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/><rect x="90" y="60" width="28" height="8" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>'
        f'<circle cx="64" cy="64" r="6" fill="{PRI}"/>',
        # 173: Flaming Skull
        f'<path d="M26,56 C24,34 44,14 64,14 C72,26 88,18 96,38 C108,50 104,72 86,80 L84,104 H44 L42,80 C24,72 22,64 26,56 Z" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<polygon points="44,40 84,40 90,64 78,78 78,96 50,96 50,78 38,64" fill="{PRI}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<circle cx="52" cy="62" r="7" fill="{DRK}"/><circle cx="76" cy="62" r="7" fill="{DRK}"/>',
        # 174: Valkyrie Helm
        f'<polygon points="16,32 42,48 44,28 64,18 84,28 86,48 112,32 100,66 86,102 64,110 42,102 28,66" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="44,54 84,54 78,86 64,96 50,86" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<rect x="58" y="34" width="12" height="36" fill="{DRK}"/>',
        # 175: Twin Axes
        f'<path d="M28,26 L98,96 L90,104 L20,34 Z" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<path d="M100,26 L30,96 L38,104 L108,34 Z" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<path d="M18,46 C14,26 28,16 48,22 L38,44 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<path d="M110,46 C114,26 100,16 80,22 L90,44 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5"/>',
        # 176: Phoenix Rising
        f'<path d="M64,18 L74,40 L114,28 L94,58 L108,76 L76,78 L64,112 L52,78 L20,76 L34,58 L14,28 L54,40 Z" fill="{PRI}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="64,32 76,58 64,96 52,58" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>',
        # 177: Cobra Strike
        f'<path d="M64,18 C92,18 104,40 94,64 C84,82 72,82 72,108 H56 C56,82 44,82 34,64 C24,40 36,18 64,18 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="64,32 82,52 70,84 58,84 46,52" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<polygon points="50,42 58,48 48,50" fill="{DRK}"/><polygon points="78,42 70,48 80,50" fill="{DRK}"/>',
        # 178: Bear Claw
        f'<ellipse cx="64" cy="78" rx="30" ry="24" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<ellipse cx="32" cy="40" rx="8" ry="16" transform="rotate(-18 32 40)" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<ellipse cx="52" cy="28" rx="8" ry="16" transform="rotate(-6 52 28)" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<ellipse cx="76" cy="28" rx="8" ry="16" transform="rotate(6 76 28)" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<ellipse cx="96" cy="40" rx="8" ry="16" transform="rotate(18 96 40)" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>',
        # 179: Hornet
        f'<polygon points="64,18 76,42 110,36 88,62 74,108 54,108 40,62 18,36 52,42" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="48,54 80,54 74,78 54,78" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<rect x="54" y="64" width="20" height="6" fill="{DRK}"/>',
        # 180: Spartan Spear
        f'<rect x="58" y="42" width="12" height="70" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<polygon points="64,12 86,52 64,44 42,52" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<rect x="44" y="54" width="40" height="8" rx="3" fill="{PRI}" stroke="{DRK}" stroke-width="2.5"/>',
        # 181: Killstreak Star
        f'<polygon points="{_star(64, 64, 52, 22, 5)}" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="{_star(64, 64, 28, 12, 5, -54)}" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>',
        # 182: Flag Runner
        f'<rect x="28" y="18" width="10" height="94" rx="3" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<path d="M38,24 H104 L88,48 L104,72 H38 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="66,34 78,48 66,62 54,48" fill="{SEC}" stroke="{DRK}" stroke-width="2.5"/>',
        # 183: Crown Skull
        f'<path d="M34,42 L40,18 L54,32 L64,14 L74,32 L88,18 L94,42 Z" fill="{SEC}" stroke="{DRK}" stroke-width="3.5" stroke-linejoin="round"/>'
        f'<polygon points="36,44 92,44 98,68 82,84 82,106 46,106 46,84 30,68" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<circle cx="52" cy="64" r="8" fill="{DRK}"/><circle cx="76" cy="64" r="8" fill="{DRK}"/><rect x="54" y="92" width="20" height="8" fill="{SEC}"/>',
        # 184: Forerunner Glyph
        f'<circle cx="64" cy="64" r="46" fill="none" stroke="{PRI}" stroke-width="9"/>'
        f'<polygon points="{_poly(64, 64, 30, 3)}" fill="none" stroke="{SEC}" stroke-width="7"/>'
        f'<circle cx="64" cy="64" r="9" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>',
        # 185: Sentinel Beam
        f'<polygon points="64,16 106,64 64,112 22,64" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<circle cx="64" cy="64" r="18" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>'
        f'<rect x="14" y="60" width="100" height="8" fill="{SEC}" opacity="0.9"/>'
        f'<circle cx="64" cy="64" r="7" fill="{DRK}"/>',
        # 186: Flood Spore
        f'<ellipse cx="64" cy="62" rx="34" ry="26" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<path d="M36,78 L20,104 M52,84 L46,110 M76,84 L82,110 M92,78 L108,104" stroke="{SEC}" stroke-width="7" stroke-linecap="round"/>'
        f'<circle cx="52" cy="56" r="7" fill="{SEC}"/><circle cx="74" cy="54" r="5" fill="{SEC}"/><circle cx="64" cy="68" r="4" fill="{DRK}"/>',
        # 187: Aegis Gate
        f'<path d="M24,22 H104 V68 C104,96 64,112 64,112 C64,112 24,96 24,68 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="44,38 84,38 84,84 44,84" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<rect x="58" y="22" width="12" height="86" fill="{DRK}"/>',
        # 188: Slipspace Portal
        f'<polygon points="{_poly(64, 64, 50, 8, -67.5)}" fill="{PRI}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="{_poly(64, 64, 34, 8, -45)}" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<polygon points="{_star(64, 64, 22, 8, 4)}" fill="{PRI}" stroke="{DRK}" stroke-width="2.5"/>',
        # 189: Supernova
        f'<polygon points="{_star(64, 64, 54, 14, 12)}" fill="{PRI}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<circle cx="64" cy="64" r="18" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>',
        # 190: Tactical Compass
        f'<polygon points="{_star(64, 64, 52, 16, 4)}" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="{_star(64, 64, 34, 10, 4, -45)}" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<circle cx="64" cy="64" r="8" fill="{PRI}" stroke="{DRK}" stroke-width="2.5"/>',
        # 191: Winged Chevron
        f'<polygon points="14,30 48,46 64,22 80,46 114,30 98,66 64,50 30,66" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<polygon points="26,72 64,46 102,72 102,94 64,68 26,94" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>',
        # 192: Iron Fist
        f'<polygon points="34,34 94,34 98,74 82,92 82,108 46,108 46,92 30,74" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<rect x="38" y="34" width="12" height="28" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<rect x="52" y="32" width="12" height="30" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<rect x="66" y="32" width="12" height="30" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>'
        f'<rect x="80" y="34" width="12" height="28" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>',
        # 193: Manta
        f'<path d="M64,18 L92,50 L114,62 L84,82 L70,110 L64,92 L58,110 L44,82 L14,62 L36,50 Z" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="64,34 80,62 64,84 48,62" fill="{SEC}" stroke="{DRK}" stroke-width="3"/>',
        # 194: Juggernaut
        f'<polygon points="24,40 48,22 80,22 104,40 94,88 64,108 34,88" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<polygon points="40,48 88,48 80,82 64,92 48,82" fill="{SEC}" stroke="{DRK}" stroke-width="3.5"/>'
        f'<polygon points="48,58 60,64 48,70" fill="{DRK}"/><polygon points="80,58 68,64 80,70" fill="{DRK}"/>',
        # 195: Reclaimer Crest
        f'<polygon points="64,12 108,36 96,92 64,114 32,92 20,36" fill="{PRI}" stroke="{DRK}" stroke-width="4" stroke-linejoin="round"/>'
        f'<circle cx="64" cy="56" r="22" fill="{SEC}" stroke="{DRK}" stroke-width="4"/>'
        f'<polygon points="64,22 76,56 64,96 52,56" fill="{PRI}" stroke="{DRK}" stroke-width="3"/>',
    ]
    assert len(items) == 32
    return [_wrap_svg(s) for s in items]


def build_emblem_svgs() -> list[str]:
    svgs: list[str] = []
    # First 24 are pure clean iconic silhouettes without extra outer clutter
    for i in range(24):
        svgs.append(_wrap_svg(CORES[i]()))
    # Slots 24..163 systematically vary core x frame x top pip + subtle scale
    for slot in range(24, 164):
        idx = slot - 24
        c_idx = idx % len(CORES)
        f_idx = 1 + ((idx // len(CORES)) % 6)
        v_idx = (idx // (len(CORES) * 6)) % 4
        inner = (
            _outer_frame(f_idx)
            + _rank_chevrons_or_pips(v_idx)
            + f'<g transform="translate(64,64) scale(0.76) translate(-64,-64)">{CORES[c_idx]()}</g>'
        )
        svgs.append(_wrap_svg(inner))
    # Slots 164..195: 32 bespoke Season 2 Reclaimer emblems
    svgs.extend(build_season2_emblem_svgs())
    assert len(svgs) == 196
    return svgs


def build_background_svgs() -> list[str]:
    # Index 0 is empty ("None"); indices 1..15 match BG_NAMES 1:1
    cog_pts = " ".join(
        f"{64 + (58 if (i % 4) in (0, 1) else 45) * math.cos(math.radians(-90 + (i // 2) * 22.5 + (-7 if i % 2 == 0 else 7))):.1f},"
        f"{64 + (58 if (i % 4) in (0, 1) else 45) * math.sin(math.radians(-90 + (i // 2) * 22.5 + (-7 if i % 2 == 0 else 7))):.1f}"
        for i in range(32)
    )
    bgs: list[str] = [""]
    shapes = [
        # 1: Circle
        '<circle cx="64" cy="64" r="56" fill="#CCCCCC" stroke="#181818" stroke-width="6"/><circle cx="64" cy="64" r="42" fill="#E6E6E6"/>',
        # 2: Shield
        '<path d="M18,18 H110 V66 C110,96 64,116 64,116 C64,116 18,96 18,66 Z" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        '<path d="M28,28 H100 V64 C100,87 64,104 64,104 C64,104 28,87 28,64 Z" fill="#E6E6E6"/>',
        # 3: Diamond
        f'<polygon points="{_poly(64, 64, 58, 4, -90)}" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        f'<polygon points="{_poly(64, 64, 42, 4, -90)}" fill="#E6E6E6"/>',
        # 4: Hexagon
        f'<polygon points="{_poly(64, 64, 58, 6, -90)}" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        f'<polygon points="{_poly(64, 64, 42, 6, -90)}" fill="#E6E6E6"/>',
        # 5: Octagon
        f'<polygon points="{_poly(64, 64, 58, 8, -67.5)}" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        f'<polygon points="{_poly(64, 64, 43, 8, -67.5)}" fill="#E6E6E6"/>',
        # 6: Cross (heraldic flared cross)
        '<path d="M42,12 H86 L80,44 L116,42 V86 L80,82 L86,116 H42 L48,82 L12,86 V42 L48,44 Z" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        '<rect x="46" y="46" width="36" height="36" rx="4" fill="#E6E6E6"/>',
        # 7: Square
        '<rect x="14" y="14" width="100" height="100" rx="14" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>'
        '<rect x="26" y="26" width="76" height="76" rx="8" fill="#E6E6E6"/>',
        # 8: Star
        f'<polygon points="{_star(64, 64, 60, 26, 5, -90)}" fill="#CCCCCC" stroke="#181818" stroke-width="5.5" stroke-linejoin="round"/>'
        f'<polygon points="{_star(64, 64, 41, 18, 5, -90)}" fill="#E6E6E6"/>',
        # 9: Banner (swallowtail military banner)
        '<path d="M22,12 H106 V114 L64,90 L22,114 Z" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        '<path d="M32,22 H96 V94 L64,76 L32,94 Z" fill="#E6E6E6"/>',
        # 10: Chevron (tactical chevron crest)
        '<path d="M14,22 L64,46 L114,22 V82 L64,114 L14,82 Z" fill="#CCCCCC" stroke="#181818" stroke-width="6" stroke-linejoin="round"/>'
        '<path d="M24,36 L64,56 L104,36 V75 L64,101 L24,75 Z" fill="#E6E6E6"/>',
        # 11: Oval
        '<ellipse cx="64" cy="64" rx="58" ry="44" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>'
        '<ellipse cx="64" cy="64" rx="44" ry="31" fill="#E6E6E6"/>',
        # 12: Cog Gear
        f'<polygon points="{cog_pts}" fill="#CCCCCC" stroke="#181818" stroke-width="5.5" stroke-linejoin="round"/>'
        '<circle cx="64" cy="64" r="32" fill="#EAEAEA" stroke="#181818" stroke-width="4"/>',
        # 13: Winged Crest
        '<path d="M10,36 L44,44 L50,24 L64,16 L78,24 L84,44 L118,36 L108,54 L88,58 L104,68 L84,74 L64,108 L44,74 L24,68 L40,58 L20,54 Z" fill="#CCCCCC" stroke="#181818" stroke-width="5.5" stroke-linejoin="round"/>'
        '<path d="M40,34 H88 V66 C88,86 64,98 64,98 C64,98 40,86 40,66 Z" fill="#E8E8E8" stroke="#181818" stroke-width="4"/>',
        # 14: Forerunner Ring
        '<circle cx="64" cy="64" r="56" fill="#CCCCCC" stroke="#181818" stroke-width="6"/>'
        '<circle cx="64" cy="64" r="39" fill="#EAEAEA" stroke="#181818" stroke-width="4"/>'
        '<rect x="57" y="8" width="14" height="16" fill="#181818"/><rect x="57" y="104" width="14" height="16" fill="#181818"/>'
        '<rect x="8" y="57" width="16" height="14" fill="#181818"/><rect x="104" y="57" width="16" height="14" fill="#181818"/>',
        # 15: Mythic Laurel
        '<path d="M20,40 C10,64 16,96 48,110 L54,100 C30,88 26,64 32,46 Z" fill="#CCCCCC" stroke="#181818" stroke-width="4.5" stroke-linejoin="round"/>'
        '<path d="M108,40 C118,64 112,96 80,110 L74,100 C98,88 102,64 96,46 Z" fill="#CCCCCC" stroke="#181818" stroke-width="4.5" stroke-linejoin="round"/>'
        '<circle cx="64" cy="62" r="40" fill="#E6E6E6" stroke="#181818" stroke-width="5.5"/>'
        '<polygon points="52,20 64,10 76,20 64,26" fill="#EEEEEE" stroke="#181818" stroke-width="3.5"/>',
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
    ap.add_argument("--ce-root", default="")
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

    if args.ce_root:
        ce_hdr = Path(args.ce_root) / "port" / "linux" / "game" / "mcc_emblem_nameplate_data.h"
        write_ce_slim_header(ce_hdr, fg_blobs, bg_blobs)
        print(f"Generated 164 clean-room emblems + 16 backgrounds -> {web_dir} and {ce_hdr}")
    print(f"Generated {len(fg_blobs)} clean-room emblems + {len(bg_blobs)} backgrounds -> {web_dir}")

    if args.cache_json:
        Path(args.cache_json).write_text(json.dumps(data), encoding="utf-8")


if __name__ == "__main__":
    main()
