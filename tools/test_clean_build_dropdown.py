"""Verify unified 02 PLAY layout, 5 split Build dropdowns, FaberH2 v0.2.0, and Clean Build (BETA) launchers."""

from __future__ import annotations

import json
import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUITE_DIR = ROOT / "build" / "windows" / "Suite"
SRC_DIR = ROOT / "port" / "fabersuite"


def test_staged_clean_beta_launchers() -> None:
    """Verify Suite\\FaberH3\\Clean and Suite\\FaberODST\\Clean enforce gate 78 and pass --smoke-test."""
    clean_env = {k: v for k, v in os.environ.items() if k not in ("HALO_EXTERNAL_LAUNCHPAD", "HALO_FABERLIVE_OVERLAY_PID")}
    gate_env = dict(clean_env)
    gate_env["HALO_EXTERNAL_LAUNCHPAD"] = "1"
    gate_env["HALO_FABERLIVE_OVERLAY_PID"] = str(os.getpid())

    h3_exe = SUITE_DIR / "FaberH3" / "Clean" / "FaberH3.exe"
    od_exe = SUITE_DIR / "FaberODST" / "Clean" / "FaberODST.exe"
    assert h3_exe.is_file(), f"Missing {h3_exe}"
    assert od_exe.is_file(), f"Missing {od_exe}"
    assert not (SUITE_DIR / "FaberODST" / "Clean" / "odst_probe.exe").exists(), "odst_probe.exe must not be staged in Clean"

    assert subprocess.run([str(h3_exe), "--check-gate"], env=clean_env, capture_output=True, timeout=15).returncode == 78
    assert subprocess.run([str(od_exe), "--check-gate"], env=clean_env, capture_output=True, timeout=15).returncode == 78

    r_h3 = subprocess.run([str(h3_exe), "--smoke-test"], env=gate_env, capture_output=True, text=True, timeout=15)
    assert r_h3.returncode == 0, r_h3.stderr
    d_h3 = json.loads(r_h3.stdout.strip())
    assert d_h3["ok"] is True
    assert d_h3["engine"] == "faberh3-rexglue-vulkan"
    assert d_h3["halo3_exe_ready"] is True
    assert d_h3["rexglue_dlls_ready"] is True

    r_od = subprocess.run([str(od_exe), "--engine=clean", "--smoke-test"], env=gate_env, capture_output=True, text=True, timeout=15)
    assert r_od.returncode == 0, r_od.stderr
    d_od = json.loads(r_od.stdout.strip())
    assert d_od["ok"] is True
    assert d_od["engine"] == "odst-rexglue-vulkan"
    assert d_od["engine_exe_ready"] is True
    assert d_od["selected_engine"] == "odst.exe"
    assert d_od["lite64_ready"] is True


def test_staged_faberh2_launcher() -> None:
    """Verify Suite\\FaberH2\\FaberH2.exe enforces gate 78 and supports both faberh2 and xbox modes."""
    clean_env = {k: v for k, v in os.environ.items() if k not in ("HALO_EXTERNAL_LAUNCHPAD", "HALO_FABERLIVE_OVERLAY_PID", "HALO_XBOX_MODE")}
    gate_env = dict(clean_env)
    gate_env["HALO_EXTERNAL_LAUNCHPAD"] = "1"
    gate_env["HALO_FABERLIVE_OVERLAY_PID"] = str(os.getpid())
    gate_env["HALO_FABER_XBOX_DIR"] = str(ROOT / "build" / "windows" / "GAME MAPS" / "halo2_xbox")

    h2_exe = SUITE_DIR / "FaberH2" / "FaberH2.exe"
    assert h2_exe.is_file(), f"Missing {h2_exe}"
    assert (SUITE_DIR / "FaberH2" / "faberh2_engine.exe").is_file()
    assert (SUITE_DIR / "FaberH2" / "FaberOnlineLite.dll").is_file()

    assert subprocess.run([str(h2_exe), "--check-gate"], env=clean_env, capture_output=True, timeout=15).returncode == 78
    assert subprocess.run([str(h2_exe), "--check-gate"], env=gate_env, capture_output=True, timeout=15).returncode == 0

    for extra, mode in (([], "faberh2"), (["--xbox-authentic"], "xbox")):
        r = subprocess.run([str(h2_exe)] + extra + ["--smoke-test"], env=gate_env, capture_output=True, text=True, timeout=15)
        assert r.returncode == 0, r.stderr
        d = json.loads(r.stdout.strip())
        assert d["ok"] is True
        expected_h2_ver = (SUITE_DIR / "FaberH2" / "version.txt").read_text(encoding="utf-8").strip()
        assert d["version"] == expected_h2_ver
        assert d["mode"] == mode
        assert d["faberh2_engine_ready"] is True
        assert d["xbox_xbe_ready"] is True


def test_split_play_dropdown_contracts() -> None:
    """Verify config persistence, unified 5-game split dropdowns, WIP locking, and + MORE segregation."""
    cfg_h = (SRC_DIR / "fs_config.h").read_text(encoding="utf-8")
    cfg_c = (SRC_DIR / "fs_config.c").read_text(encoding="utf-8")
    ed_h = (SRC_DIR / "fs_editions.h").read_text(encoding="utf-8")
    ed_c = (SRC_DIR / "fs_editions.c").read_text(encoding="utf-8")
    art_c = (SRC_DIR / "fs_art.c").read_text(encoding="utf-8")
    main_c = (SRC_DIR / "fs_main.c").read_text(encoding="utf-8")

    assert "FS_EDITION_COUNT = 10" in ed_h
    for removed in ("FS_ED_OPENCE", "FS_ED_OPENH2", "FS_ED_CONTENT_EVOLVED", "FS_ED_CHUPATHINGY"):
        assert removed not in ed_h, f"{removed} must be removed"
        assert removed not in main_c, f"{removed} must be removed"
    assert "h2_play_variant" in cfg_h and "hr_play_variant" in cfg_h and "show_openh2" not in cfg_h
    assert "h3_clean_beta" in cfg_h and "odst_clean_beta" in cfg_h
    assert "play.h2_variant" in cfg_c and "play.hr_variant" in cfg_c and "visibility.openh2" not in cfg_c
    assert "play.h3_clean_beta" in cfg_c and "play.odst_clean_beta" in cfg_c
    assert "fs_edition_clean_beta_available" in ed_c
    assert "HALO_XBOX_MODE" in ed_c and "--xbox-authentic" in ed_c
    assert "FABERODST_CLEAN_ENGINE" in ed_c and "--engine=clean" in ed_c
    assert "fs_art_split_button_half" in art_c
    assert "get_game_build_options" in main_c
    assert "compute_unified_play_split" in main_c
    assert "compute_play_row_rects" in main_c
    assert "is_external_more_edition" not in main_c
    assert "SELECT BUILD" in main_c and "+ MORE EXTERNAL" not in main_c
    assert "--preview-play-menu" in main_c
    assert "FS_ED_FABERCE, FS_ED_FABERH2, FS_ED_FABERH3, FS_ED_FABERODST, FS_ED_FABERHR" in main_c
