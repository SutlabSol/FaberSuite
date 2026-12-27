"""Clean-room asset & provenance verification for FaberOnline / FaberSuite v3.3.0+."""

from __future__ import annotations

import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def _png_dims(path: Path) -> tuple[int, int]:
    raw = path.read_bytes()
    assert raw[:8] == b"\x89PNG\r\n\x1a\n", f"Invalid PNG header: {path}"
    w, h = struct.unpack(">II", raw[16:24])
    return w, h


def test_provenance_manifest_valid() -> None:
    prov = json.loads((ROOT / "ASSET_PROVENANCE.json").read_text(encoding="utf-8"))
    assert re.match(r"^\d+\.\d+\.\d+$", prov["version"]), f"Invalid SemVer: {prov['version']}"
    assert len(prov["assets"]) >= 6


def test_zero_fnp_files_or_ripped_emblem_sheets() -> None:
    fnp_files = [
        p for p in ROOT.rglob("*.fnp")
        if "build" not in p.parts and "dist" not in p.parts
    ]
    assert fnp_files == [], f"Legacy .fnp files must not remain: {fnp_files}"
    ripped = list(ROOT.rglob("emblems_halo3_sheet.*")) + list(ROOT.rglob("emblems_halo4_sheet.*"))
    assert ripped == [], f"Legacy Halo 3/4 sheets must not remain: {ripped}"


def test_centralized_web_atlases_and_nameplates() -> None:
    web = ROOT / "web" / "faberlive"
    assert _png_dims(web / "emblems_fg_atlas.png") == (1024, 832)
    assert _png_dims(web / "emblems_bg_atlas.png") == (256, 256)
    assert _png_dims(web / "h3_ranked_sheet.png") == (5376, 128)
    assert _png_dims(web / "mcc_ranks_sheet.png") == (3840, 1408)

    np_dir = web / "nameplates"
    expected_ids = list(range(0, 84)) + list(range(100, 181))
    assert len(expected_ids) == 165
    for nid in expected_ids:
        p = np_dir / f"np_{nid:02d}.png"
        assert p.is_file(), f"Missing clean-room nameplate {p}"
        w, h = _png_dims(p)
        assert w > 0 and h > 0

    s2_manifest = ROOT / "Faber_data" / "cosmetics" / "packs" / "s2_reclaimer" / "manifest.txt"
    assert s2_manifest.is_file(), f"Missing Season 2 manifest {s2_manifest}"
    s2_items = [ln for ln in s2_manifest.read_text(encoding="utf-8").splitlines() if ln.startswith("ITEM:")]
    assert len(s2_items) == 24, f"Expected 24 Season 2 manifest items, got {len(s2_items)}"


def test_hub_art_assets_present() -> None:
    art = ROOT / "port" / "fabersuite" / "art"
    assert (art / "bg_forerunner.jpg").is_file()
    assert (art / "presets" / "preset_forerunner.jpg").is_file()
    for card in (
        "card_faberce.jpg", "card_xbox.jpg", "card_spv3.jpg",
        "card_openforge.jpg", "card_chupathingy.jpg", "card_opence.jpg",
        "card_content_evolved.jpg", "card_stubbs.jpg", "card_mantlecs.jpg",
    ):
        assert (art / card).is_file(), f"Missing Hub art card {card}"


def test_version_synchronized() -> None:
    fs_ver_txt = (ROOT / "port/fabersuite/fs_version.h").read_text(encoding="utf-8")
    m = re.search(r'#define\s+FABERONLINE_VERSION_STRING\s+"(\d+\.\d+\.\d+)"', fs_ver_txt)
    assert m, "Missing FABERONLINE_VERSION_STRING in port/fabersuite/fs_version.h"
    ver = m.group(1)
    assert f'#define FL_VERSION_STR "{ver}"' in (ROOT / "port/faberlite/faber_lite_internal.h").read_text(encoding="utf-8")
    rc_txt = (ROOT / "port/fabersuite/fabersuite.rc").read_text(encoding="utf-8")
    assert f'VALUE "FileVersion", "{ver}"' in rc_txt
    assert f'VALUE "ProductVersion", "{ver}"' in rc_txt
    assert f'version="{ver}.0"' in (ROOT / "port/fabersuite/fabersuite.manifest").read_text(encoding="utf-8")
    credits = json.loads((ROOT / "port/fabersuite/credits_manifest.json").read_text(encoding="utf-8"))
    assert credits["version"] == ver
    manifest_txt = (ROOT / "web/faberlive/functions/api/lite-manifest.js").read_text(encoding="utf-8")
    assert f'lite_dll_version: "{ver}"' in manifest_txt
    assert f'cosmetics_version: "{ver}"' in manifest_txt


def test_emblem_names_match_generator() -> None:
    import sys

    sys.path.insert(0, str(ROOT / "tools"))
    from generate_original_emblems import BG_NAMES, FG_NAMES

    cos_txt = (ROOT / "port/fabersuite/fs_cosmetics.c").read_text(encoding="utf-8")
    m_fg = re.search(r"k_fg_names\[FS_EMBLEM_FG_COUNT\]\s*=\s*\{(.*?)\};", cos_txt, re.DOTALL)
    m_bg = re.search(r"k_bg_names\[FS_EMBLEM_BG_COUNT\]\s*=\s*\{(.*?)\};", cos_txt, re.DOTALL)
    assert m_fg and m_bg
    assert len(FG_NAMES) == 196
    assert re.findall(r'"([^"]+)"', m_fg.group(1)) == FG_NAMES
    assert re.findall(r'"([^"]+)"', m_bg.group(1)) == BG_NAMES

    menu_txt = (ROOT / "port/linux/game/menu_functions.c").read_text(encoding="utf-8")
    mg_fg = re.search(r"g_emblem_fg_names\[FIREFIGHT_EMBLEM_FOREGROUND_COUNT\]\s*=\s*\{(.*?)\};", menu_txt, re.DOTALL)
    mg_bg = re.search(r"g_emblem_bg_names\[FIREFIGHT_EMBLEM_BACKGROUND_COUNT\]\s*=\s*\{(.*?)\};", menu_txt, re.DOTALL)
    assert mg_fg and mg_bg
    assert re.findall(r'L"([^"]+)"', mg_fg.group(1)) == FG_NAMES
    assert re.findall(r'L"([^"]+)"', mg_bg.group(1)) == BG_NAMES
