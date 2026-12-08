#!/usr/bin/env python3
"""
Pack external nameplate artwork (.tif / .png) into:
  1. Faber_data/cosmetics/packs/<pack_id>/np_<id>.fnp (FNP1 512x128 zlib BGRA)
  2. Faber_data/cosmetics/packs/<pack_id>/manifest.txt  (zero-dependency C parser)
  3. Faber_data/cosmetics/packs/<pack_id>/manifest.json (structured metadata)
  4. web/faberlive/nameplates/np_<id>.png               (optimized 512x128 web PNG)
  5. web/faberlive/functions/_lib/seasons_catalog.js    (D1/API + web catalog)

Usage:
  python tools/pack_nameplates.py --src <path-to-art-folder>
"""

import argparse
import json
import struct
import zlib
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent

# Deterministic Tier & Display Name mappings for Season 1: Combat Evolved Archives
# IDs 100..146: Library (47), IDs 147..156: Terminals (10)
LIB_DEFS = [
    # Tier 1 (50 cR, 13 items) — UNSC & Arsenal
    ("lib_assault_rifle", "MA5B Assault Rifle", "Library", 1, 50),
    ("lib_pistol", "M6D Magnum", "Library", 1, 50),
    ("lib_shotgun", "M90 Shotgun", "Library", 1, 50),
    ("lib_sniper_rifle", "S2 AM Sniper", "Library", 1, 50),
    ("lib_rocket_launcher", "M19 Rocket Launcher", "Library", 1, 50),
    ("lib_frag_grenade", "M9 Frag Grenade", "Library", 1, 50),
    ("lib_cryo_tube", "Cryo Tube", "Library", 1, 50),
    ("lib_bumblebee", "Bumblebee Escape Pod", "Library", 1, 50),
    ("lib_marine", "UNSC Marine", "Library", 1, 50),
    ("lib_marine_armored", "Armored Marine", "Library", 1, 50),
    ("lib_johnson", "Sgt. Avery Johnson", "Library", 1, 50),
    ("lib_keyes", "Capt. Jacob Keyes", "Library", 1, 50),
    ("lib_poa", "Pillar of Autumn", "Library", 1, 50),
    # Tier 2 (75 cR, 10 items) — Vehicles & Craft
    ("lib_warthog", "M12 Warthog", "Library", 2, 75),
    ("lib_scorpion", "M808B Scorpion", "Library", 2, 75),
    ("lib_pelican", "D77-TC Pelican", "Library", 2, 75),
    ("lib_longsword", "GA-TL1 Longsword", "Library", 2, 75),
    ("lib_ghost", "Type-32 Ghost", "Library", 2, 75),
    ("lib_banshee", "Type-26 Banshee", "Library", 2, 75),
    ("lib_wraith", "Type-25 Wraith", "Library", 2, 75),
    ("lib_spirit_dropship", "Spirit Dropship", "Library", 2, 75),
    ("lib_shade_turret", "Shade Turret", "Library", 2, 75),
    ("lib_cov_cruiser", "Covenant Cruiser", "Library", 2, 75),
    # Tier 3 (100 cR, 16 items) — Covenant Forces
    ("lib_plasma_pistol", "Plasma Pistol", "Library", 3, 100),
    ("lib_plasma_rifle", "Plasma Rifle", "Library", 3, 100),
    ("lib_needler", "Type-33 Needler", "Library", 3, 100),
    ("lib_plasma_grenade", "Plasma Grenade", "Library", 3, 100),
    ("lib_energy_sword", "Energy Sword", "Library", 3, 100),
    ("lib_grunt_minor", "Grunt Minor", "Library", 3, 100),
    ("lib_grunt_major", "Grunt Major", "Library", 3, 100),
    ("lib_grunt_specops", "Spec-Ops Grunt", "Library", 3, 100),
    ("lib_jackal_minor", "Jackal Minor", "Library", 3, 100),
    ("lib_jackal_major", "Jackal Major", "Library", 3, 100),
    ("lib_elite_minor", "Elite Minor", "Library", 3, 100),
    ("lib_elite_major", "Elite Major", "Library", 3, 100),
    ("lib_elite_specops", "Spec-Ops Elite", "Library", 3, 100),
    ("lib_elite_stealth", "Stealth Elite", "Library", 3, 100),
    ("lib_elite_commander", "Elite Commander", "Library", 3, 100),
    ("lib_hunter", "Mgalekgolo Hunter", "Library", 3, 100),
    # Tier 4 (150 cR, 8 items) — Flood & Forerunner
    ("lib_flood_infection", "Flood Infection Form", "Library", 4, 150),
    ("lib_flood_carrier", "Flood Carrier Form", "Library", 4, 150),
    ("lib_flood_marine", "Flood Combat Marine", "Library", 4, 150),
    ("lib_flood_elite", "Flood Combat Elite", "Library", 4, 150),
    ("lib_flood_keyes", "Proto-Gravemind Keyes", "Library", 4, 150),
    ("lib_sentinel", "Aggressor Sentinel", "Library", 4, 150),
    ("lib_guilty_spark", "343 Guilty Spark", "Library", 4, 150),
    ("lib_index", "Sacred Index", "Library", 4, 150),
]

TERMINAL_ORDER = [
    "terminals_screen_i1",
    "terminals_screen_i4",
    "terminals_screen_i7",
    "terminals_screen_ia",
    "terminals_screen_id",
    "terminals_screen_i10",
    "terminals_screen_i13",
    "terminals_screen_i16",
    "terminals_screen_i19",
    "terminals_screen_i1c",
]


def rgba_to_fnp1_bytes(im: Image.Image) -> bytes:
    """Convert RGBA 512x128 image to FNP1 compressed little-endian ARGB ([B,G,R,A])."""
    rgba = im.tobytes("raw", "RGBA")
    # Convert RGBA -> BGRA in fast byte slicing
    bgra = bytearray(len(rgba))
    bgra[0::4] = rgba[2::4]
    bgra[1::4] = rgba[1::4]
    bgra[2::4] = rgba[0::4]
    bgra[3::4] = rgba[3::4]
    raw = bytes(bgra)
    comp = zlib.compress(raw, 9)
    hdr = struct.pack("<4sHHII", b"FNP1", im.width, im.height, len(comp), len(raw))
    return hdr + comp


def main() -> int:
    parser = argparse.ArgumentParser(description="Pack Season 1 CE Archives nameplates")
    parser.add_argument("--src", required=True, help="Source folder containing .tif or .png banners")
    parser.add_argument("--pack-id", default="s1_ce_archives")
    parser.add_argument("--pack-name", default="S1: CE Archives")
    parser.add_argument("--season", type=int, default=1)
    parser.add_argument("--season-title", default="Season 1: Combat Evolved Archives")
    parser.add_argument("--start-id", type=int, default=100)
    args = parser.parse_args()

    src_dir = Path(args.src)
    if not src_dir.is_dir():
        raise SystemExit(f"Source directory not found: {src_dir}")

    files_by_stem = {}
    for p in sorted(src_dir.iterdir()):
        if p.is_file() and p.suffix.lower() in (".tif", ".tiff", ".png"):
            files_by_stem[p.stem.lower()] = p

    pack_dir = ROOT / "Faber_data" / "cosmetics" / "packs" / args.pack_id
    pack_dir.mkdir(parents=True, exist_ok=True)
    web_np_dir = ROOT / "web" / "faberlive" / "nameplates"
    web_np_dir.mkdir(parents=True, exist_ok=True)

    items = []
    cur_id = args.start_id

    for slug, name, category, tier, cost_cr in LIB_DEFS:
        src_p = files_by_stem.pop(slug.lower(), None)
        if not src_p:
            raise SystemExit(f"Missing expected Library asset: {slug}")
        items.append((cur_id, slug, name, category, tier, cost_cr, src_p))
        cur_id += 1

    for idx, slug in enumerate(TERMINAL_ORDER, start=1):
        src_p = files_by_stem.pop(slug.lower(), None)
        if not src_p:
            raise SystemExit(f"Missing expected Terminal asset: {slug}")
        items.append((cur_id, slug, f"CE Terminal {idx:02d}", "Terminals", 5, 200, src_p))
        cur_id += 1

    # Append any remaining unexpected images alphabetically as extra Library Tier 1 items
    for slug, src_p in sorted(files_by_stem.items()):
        nice = slug.replace("lib_", "").replace("_", " ").title()
        items.append((cur_id, slug, nice, "Library", 1, 50, src_p))
        cur_id += 1

    manifest_lines = [
        f"PACK_ID:{args.pack_id}",
        f"PACK_NAME:{args.pack_name}",
        f"SEASON:{args.season}",
        f"SEASON_TITLE:{args.season_title}",
    ]
    json_items = []

    for np_id, slug, name, category, tier, cost_cr, src_p in items:
        with Image.open(src_p) as im:
            im_rgba = im.convert("RGBA")
            if im_rgba.size != (512, 128):
                im_rgba = im_rgba.resize((512, 128), Image.Resampling.LANCZOS)
            fnp_name = f"np_{np_id}.fnp"
            png_name = f"np_{np_id}.png"
            (pack_dir / fnp_name).write_bytes(rgba_to_fnp1_bytes(im_rgba))
            im_rgba.save(web_np_dir / png_name, optimize=True)

        manifest_lines.append(f"ITEM:{np_id}|{slug}|{name}|{category}|{tier}|{cost_cr}|{fnp_name}")
        json_items.append({
            "item_id": f"s{args.season}_np_{np_id}",
            "np_id": np_id,
            "slug": slug,
            "name": name,
            "category": category,
            "tier": tier,
            "cost_cr": cost_cr,
            "season": args.season,
            "pack_id": args.pack_id,
            "fnp": fnp_name,
            "png": f"nameplates/{png_name}",
        })

    (pack_dir / "manifest.txt").write_text("\n".join(manifest_lines) + "\n", encoding="utf-8")
    (pack_dir / "manifest.json").write_text(
        json.dumps({
            "pack_id": args.pack_id,
            "pack_name": args.pack_name,
            "season": args.season,
            "season_title": args.season_title,
            "items": json_items,
        }, indent=2) + "\n",
        encoding="utf-8",
    )

    seasons_js_path = ROOT / "web" / "faberlive" / "functions" / "_lib" / "seasons_catalog.js"
    seasons_obj = [
        {
            "season": args.season,
            "pack_id": args.pack_id,
            "title": args.season_title,
            "subtitle": "Halo: Combat Evolved Library & Anniversary Terminal Nameplates",
            "expires": False,
            "item_count": len(json_items),
        }
    ]
    js_src = (
        "// Auto-generated by tools/pack_nameplates.py - DO NOT EDIT HAND-WRITTEN ENTRIES\n"
        f"export const SEASONS = {json.dumps(seasons_obj, indent=2)};\n\n"
        f"export const SEASON_ITEMS = {json.dumps(json_items, indent=2)};\n\n"
        "export const SEASON_ITEMS_BY_ID = new Map(SEASON_ITEMS.map((it) => [it.item_id, it]));\n"
        "export const SEASON_ITEMS_BY_NP_ID = new Map(SEASON_ITEMS.map((it) => [it.np_id, it]));\n"
    )
    seasons_js_path.write_text(js_src, encoding="utf-8")

    print(f"Packed {len(items)} nameplates ({items[0][0]}..{items[-1][0]}) into {pack_dir.relative_to(ROOT)}")
    print(f"Updated {web_np_dir.relative_to(ROOT)} and {seasons_js_path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
