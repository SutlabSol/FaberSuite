"""Clean-room asset & provenance verification for FaberOnline / FaberSuite v3.3.0+."""

from __future__ import annotations

import json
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
    assert prov["version"] == "3.3.0"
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
    assert _png_dims(web / "emblems_fg_atlas.png") == (1024, 704)
    assert _png_dims(web / "emblems_bg_atlas.png") == (256, 256)
    assert _png_dims(web / "h3_ranked_sheet.png") == (5376, 128)
    assert _png_dims(web / "mcc_ranks_sheet.png") == (3840, 1408)

    np_dir = web / "nameplates"
    expected_ids = list(range(0, 84)) + list(range(100, 157))
    assert len(expected_ids) == 141
    for nid in expected_ids:
        p = np_dir / f"np_{nid:02d}.png"
        assert p.is_file(), f"Missing clean-room nameplate {p}"
        w, h = _png_dims(p)
        assert w > 0 and h > 0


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


def test_version_synchronized_330() -> None:
    assert '#define FABERONLINE_VERSION_STRING "3.3.0"' in (ROOT / "port/fabersuite/fs_version.h").read_text(encoding="utf-8")
    assert '#define FL_VERSION_STR "3.3.0"' in (ROOT / "port/faberlite/faber_lite_internal.h").read_text(encoding="utf-8")
    assert '"3.3.0"' in (ROOT / "web/faberlive/functions/api/lite-manifest.js").read_text(encoding="utf-8")
