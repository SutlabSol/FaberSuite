#!/usr/bin/env python3
"""Automated unit and headless smoke tests for FaberOnline v5.7.0."""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / "build" / "windows"
FABER_EXE = BUILD_DIR / "FaberOnline.exe"
FS_DIR = ROOT / "port" / "fabersuite"


def _find_clang() -> str | None:
    found = shutil.which("clang")
    if found:
        return found
    win_llvm = Path(r"C:\Program Files\LLVM\bin\clang.exe")
    if win_llvm.is_file():
        return str(win_llvm)
    return None


def test_version_sync_check() -> None:
    proc = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "bump_version.py"), "--check"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, f"bump_version check failed:\n{proc.stdout}\n{proc.stderr}"


def test_big_picture_chrome_and_scale(tmp_path: Path) -> None:
    clang = _find_clang()
    if not clang:
        pytest.skip("clang not available")

    harness = tmp_path / "test_bp_chrome.c"
    exe = tmp_path / ("test_bp_chrome.exe" if sys.platform == "win32" else "test_bp_chrome")
    harness.write_text(
        r"""
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "fs_hub_chrome.h"

int main(void)
{
    struct fs_chrome_metrics M_desk, M_bp;
    float s_desk, s_bp;

    /* Default desktop scale */
    fs_hub_set_big_picture_scale(0);
    assert(fs_hub_is_big_picture_scale() == 0);
    s_desk = fs_compute_ui_scale(1920.0f, 1080.0f);
    assert(fs_sc_px(8.0f, 1.0f) >= 12.0f);

    /* Big Picture scale boost & floor */
    fs_hub_set_big_picture_scale(1);
    assert(fs_hub_is_big_picture_scale() == 1);
    s_bp = fs_compute_ui_scale(1920.0f, 1080.0f);
    assert(s_bp > s_desk);
    assert(s_bp <= 2.3501f);
    assert(fs_sc_px(8.0f, 1.0f) >= 14.0f);

    /* Downloads drawer widened to 740*s clamped */
    fs_hub_set_big_picture_scale(0);
    fs_compute_chrome_metrics_raw(1, 1.0f, 1920.0f, 1080.0f, 1, &M_desk);
    assert(M_desk.drawer_rect.w >= floorf(739.0f * M_desk.s));

    /* Top bar non-overlap and wide enough gamercard at 1920x1080 Big Picture */
    fs_hub_set_big_picture_scale(1);
    fs_compute_chrome_metrics_raw(0, 0.0f, 1920.0f, 1080.0f, 1, &M_bp);
    assert(M_bp.id_card.x >= 255.0f * M_bp.s);
    assert(M_bp.id_card.w >= 197.0f * M_bp.s);
    assert(M_bp.id_card.x + M_bp.id_card.w <= M_bp.btn_search.x + 0.5f);
    assert(M_bp.btn_search.x + M_bp.btn_search.w <= M_bp.btn_dl.x + 0.5f);
    assert(M_bp.btn_dl.x + M_bp.btn_dl.w <= M_bp.btn_audio.x + 0.5f);
    assert(M_bp.btn_audio.x + M_bp.btn_audio.w <= M_bp.btn_settings.x + 0.5f);
    assert(M_bp.btn_settings.x + M_bp.btn_settings.w <= M_bp.btn_fireteam.x + 0.5f);

    printf("BP_CHROME_OK s_desk=%.3f s_bp=%.3f id_w=%.1f\n", s_desk, s_bp, M_bp.id_card.w);
    return 0;
}
""",
        encoding="utf-8",
    )
    cmd = [
        clang,
        "--target=i686-pc-windows-msvc",
        "-fms-extensions",
        "-DFS_HUB_CHROME_TEST_ONLY",
        "-D_CRT_SECURE_NO_WARNINGS",
        f"-I{FS_DIR}",
        str(harness),
        str(FS_DIR / "fs_hub_chrome.c"),
        "-o",
        str(exe),
    ]
    comp = subprocess.run(cmd, capture_output=True, text=True, check=False)
    assert comp.returncode == 0, f"compile failed:\n{comp.stderr}"
    run = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
    assert run.returncode == 0, f"run failed:\n{run.stdout}\n{run.stderr}"
    assert "BP_CHROME_OK" in run.stdout


@pytest.mark.parametrize("size", ["1920x1080", "1280x720"])
@pytest.mark.parametrize(
    "extra_args",
    [
        ["--panel", "1", "--big-picture", "--preview-gamepad"],
        ["--panel", "4", "--live-tab", "0"],
        ["--panel", "5", "--preview-talking"],
        ["--drawer", "1"],
        ["--drawer", "2", "--setup-view", "0"],
    ],
)
def test_headless_v570_frames_smoke(tmp_path: Path, size: str, extra_args: list[str]) -> None:
    if not FABER_EXE.is_file():
        pytest.skip("FaberOnline.exe not built yet")
    bmp = tmp_path / "smoke.bmp"
    try:
        proc = subprocess.run(
            [str(FABER_EXE), "--size", size, *extra_args, "--dump-frame", str(bmp)],
            cwd=BUILD_DIR,
            capture_output=True,
            text=True,
            timeout=25,
            check=False,
        )
        assert proc.returncode == 0, f"dump failed ({size}, {extra_args}): {proc.stderr}"
        assert bmp.is_file() and bmp.stat().st_size > 100_000
    finally:
        if bmp.exists():
            bmp.unlink()


@pytest.mark.parametrize("elite", [False, True])
def test_model3d_loads_from_external_cwd(tmp_path: Path, elite: bool) -> None:
    if not FABER_EXE.is_file():
        pytest.skip("FaberOnline.exe not built yet")
    maps_bg = BUILD_DIR / "GAME MAPS" / "maps" / "bloodgulch.map"
    if not maps_bg.is_file():
        pytest.skip("Local bloodgulch.map not present")

    bmp = tmp_path / ("ext_elite.bmp" if elite else "ext_spartan.bmp")
    args = [
        str(FABER_EXE),
        "--size",
        "1280x720",
        "--preview-overlay",
        "faberce",
        "--preview-overlay-subtab",
        "3",
        "--live-subtab",
        "3",
        *(["--preview-elite"] if elite else []),
        "--dump-frame",
        str(bmp),
    ]
    try:
        proc = subprocess.run(
            args,
            cwd=tmp_path,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        assert proc.returncode == 0, f"external-cwd dump failed: {proc.stderr}"
        assert bmp.is_file() and bmp.stat().st_size > 100_000
        # Verify the 3D viewport region rendered rich shaded/textured geometry, not empty flat fallback
        from PIL import Image

        with Image.open(bmp) as im:
            im = im.convert("RGB")
            w, h = im.size
            # Sample right-lower 3D showcase box (~58%..80% X, ~56%..86% Y)
            crop = im.crop((int(w * 0.58), int(h * 0.56), int(w * 0.78), int(h * 0.85)))
            uniq = len(set(crop.getdata()))
            assert uniq > 150, f"Expected textured 3D model (>150 colors) from external CWD, got {uniq}"
    finally:
        if bmp.exists():
            bmp.unlink()


def test_overlay_f1_never_opens_webview_and_guide_unclipped() -> None:
    fs_main = (FS_DIR / "fs_main.c").read_text(encoding="utf-8")
    fs_ov = (FS_DIR / "fs_overlay_host.c").read_text(encoding="utf-8")
    fs_guide = (FS_DIR / "fs_live_ui_guide.c").read_text(encoding="utf-8")
    fl_ov = (ROOT / "port" / "faberlite" / "faber_lite_overlay.c").read_text(encoding="utf-8")

    assert "else if (!app->overlay_mode) fs_guide_open_or_sync(app, 1);" in fs_main
    assert "overlay_expand_for_webview(app);" in fs_main
    assert "overlay_update_curved_rgn(app);" in fs_main
    assert "overlay_show(app, 1);" not in fs_ov
    assert "Web Guide [F1]" not in fs_guide
    assert "hub_dir[0] ? hub_dir : NULL" in fl_ov


def test_v572_elite_armor_and_lite_sync() -> None:
    fl_dll = (ROOT / "port" / "faberlite" / "faber_lite_dll.c").read_text(encoding="utf-8")
    fs_ed = (FS_DIR / "fs_editions.c").read_text(encoding="utf-8")
    units_c = (ROOT / "source" / "units" / "units.c").read_text(encoding="utf-8")
    armor_c = (ROOT / "port" / "linux" / "game" / "faber_armor.c").read_text(encoding="utf-8")
    render_obj = (ROOT / "source" / "render" / "render_objects.c").read_text(encoding="utf-8")

    poll_idx = fl_dll.index("static void fl_impl_poll(void)")
    poll_body = fl_dll[poll_idx : poll_idx + 1200]
    assert "fl_load_cosmetics_local(&cos_changed)" in poll_body
    assert 'snprintf(out_val, cap, "ARMOR:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d"' in fl_dll

    assert 'else if (ed_idx == FS_ED_OPENFORGE) SetEnvironmentVariableA("HALO_SUITE_MODE", "openforge");' in fs_ed
    assert "unit->object.owner_player_index = unit->unit.player_index;" in units_c
    assert "obj->object.owner_player_index" in armor_c
    assert "if (object->object.type == _object_type_biped && draw_model != NONE)" in render_obj


def test_v573_elite_retargeting_and_fp_arms() -> None:
    armor_c = (ROOT / "port" / "linux" / "game" / "faber_armor.c").read_text(encoding="utf-8")
    fp_c = (ROOT / "source" / "interface" / "first_person_weapons.c").read_text(encoding="utf-8")

    assert "s_elite_rel_mat" in armor_c
    assert "matrix4x3_inverse(&enodes[i].runtime_default_inverse_matrix, &elite_rest);" in armor_c
    assert "matrix4x3_multiply(&src_mats[cb], &s_elite_rel_mat[which][i], &tmp);" in armor_c
    assert "matrix4x3_transform_point(" in armor_c
    assert "0.045f" not in armor_c
    assert "faber_armor_get_custom_fp_hands_model" in armor_c
    assert "faber_armor_apply_unit_colors" in armor_c
    assert "faber_armor_fp_hands_override" in armor_c
    assert "1000.0f" in armor_c
    assert "0.77f" in armor_c
    assert "(char)NONE" in armor_c

    assert "faber_armor_get_custom_fp_hands_model(unit_index)" in fp_c
    assert "faber_armor_fp_hands_override(" in fp_c
    assert "draw_hands_lod" in fp_c
    assert "draw_hands_regions" in fp_c
    assert "draw_hands_colors" in fp_c
    assert "draw_hands_nodes" in fp_c



