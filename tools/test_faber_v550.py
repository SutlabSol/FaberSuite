#!/usr/bin/env python3
"""Automated smoke and regression tests for FaberOnline v5.5.0."""

from __future__ import annotations

import hashlib
import math
import shutil
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / "build" / "windows"
FABER_EXE = BUILD_DIR / "FaberOnline.exe"
DIST_DIR = ROOT / "dist"
RELEASE_ZIP = DIST_DIR / "FaberOnline-windows-release.zip"
SHA256SUMS = DIST_DIR / "SHA256SUMS.txt"


def _find_clang() -> str | None:
    found = shutil.which("clang")
    if found:
        return found
    win_llvm = Path(r"C:\Program Files\LLVM\bin\clang.exe")
    if win_llvm.is_file():
        return str(win_llvm)
    return None


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest().lower()


def _parse_bmp_stats(bmp_path: Path) -> tuple[int, int, int]:
    """Return (width, height, unique_sampled_colors) from an uncompressed BMP."""
    data = bmp_path.read_bytes()
    assert data[:2] == b"BM", f"Invalid BMP signature in {bmp_path}"
    pix_off = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    abs_h = abs(h)
    assert w > 0 and abs_h > 0
    assert bpp in (24, 32), f"Unexpected BMP bpp={bpp}"
    stride = bpp // 8
    row_size = ((w * stride + 3) // 4) * 4
    colors: set[tuple[int, int, int]] = set()
    step_x = max(1, w // 48)
    step_y = max(1, abs_h // 32)
    for y in range(0, abs_h, step_y):
        row_off = pix_off + y * row_size
        for x in range(0, w, step_x):
            off = row_off + x * stride
            if off + 3 <= len(data):
                b, g, r = data[off], data[off + 1], data[off + 2]
                colors.add((r, g, b))
    return w, abs_h, len(colors)


def test_bump_version_check():
    proc = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "bump_version.py"), "--check"],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    assert proc.returncode == 0, f"bump_version --check failed:\n{proc.stdout}\n{proc.stderr}"


def test_curved_blade_hit_testing(tmp_path: Path):
    clang = _find_clang()
    if not clang:
        pytest.skip("clang not available")

    harness = tmp_path / "test_blade_hit.c"
    exe = tmp_path / ("test_blade_hit.exe" if sys.platform == "win32" else "test_blade_hit")
    harness.write_text(
        r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "fs_hub_chrome.h"

static void verify_res(float w, float h)
{
    int panel, i;
    for (panel = 0; panel < FS_HUB_PANEL_COUNT; panel++)
    {
        struct fs_chrome_metrics M;
        float bow, ear_w, mid_y, t, ear;
        fs_compute_chrome_metrics(w, h, panel, &M);
        bow = floorf(18.0f * M.s);
        ear_w = floorf(9.0f * M.s);
        mid_y = M.top_h + M.body_h * 0.50f;
        t = (mid_y - M.top_h) / M.body_h;
        ear = fs_blade_tab_ear(t) * ear_w;

        /* Active blade body center must return -1 */
        assert(fs_hit_test_hub_blade_spine(&M, panel, w, M.hub_active.x + M.hub_active.w * 0.5f, mid_y) == -1);

        /* Above top bar and below bottom bar must return -1 */
        assert(fs_hit_test_hub_blade_spine(&M, panel, w, 10.0f, M.top_h - 1.0f) == -1);
        assert(fs_hit_test_hub_blade_spine(&M, panel, w, 10.0f, M.top_h + M.body_h + 1.0f) == -1);

        /* Each non-active blade spine midpoint must map to its exact index */
        for (i = 0; i < FS_HUB_PANEL_COUNT; i++)
        {
            float cx, tx;
            int got;
            if (i == panel) continue;
            if (i < panel)
            {
                cx = fs_blade_curve_x(t, bow, 0);
                tx = M.hub_spine[i].x + M.hub_spine[i].w * 0.5f + cx + ear;
            }
            else
            {
                cx = fs_blade_curve_x(t, bow, 1);
                tx = M.hub_spine[i].x + M.hub_spine[i].w * 0.5f + cx - ear;
            }
            got = fs_hit_test_hub_blade_spine(&M, panel, w, tx, mid_y);
            if (got != i)
            {
                fprintf(stderr, "FAIL %.0fx%.0f panel=%d target=%d tx=%.2f got=%d\n", w, h, panel, i, tx, got);
                assert(0);
            }
        }
    }
}

int main(void)
{
    verify_res(1280.0f, 720.0f);
    verify_res(1920.0f, 1080.0f);
    verify_res(2560.0f, 1440.0f);
    printf("blade hit-test OK\n");
    return 0;
}
''',
        encoding="utf-8",
    )

    cmd = [
        clang,
        "-DFS_HUB_CHROME_TEST_ONLY",
        f"-I{ROOT / 'port' / 'fabersuite'}",
        str(ROOT / "port" / "fabersuite" / "fs_hub_chrome.c"),
        str(harness),
        "-o",
        str(exe),
    ]
    comp = subprocess.run(cmd, capture_output=True, text=True)
    assert comp.returncode == 0, f"clang failed:\n{comp.stdout}\n{comp.stderr}"
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    assert run.returncode == 0, f"test_blade_hit failed:\n{run.stdout}\n{run.stderr}"


def test_self_friend_filtering_logic(tmp_path: Path):
    clang = _find_clang()
    if not clang:
        pytest.skip("clang not available")

    src_text = (ROOT / "port" / "fabersuite" / "fs_faberlive.c").read_text(encoding="utf-8")
    start = src_text.index("int fs_faberlive_is_self_id(")
    end = src_text.index("void fs_faberlive_friend_add(")
    extracted = src_text[start:end]

    harness = tmp_path / "test_self_filter.c"
    exe = tmp_path / ("test_self_filter.exe" if sys.platform == "win32" else "test_self_filter")
    harness.write_text(
        r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

#define FS_MAX_FRIENDS 32
#define FS_PRES_ONLINE 0
#define FS_PRES_OFFLINE 2

struct fs_friend_entry
{
    char player_id[24];
    char gamertag[40];
    char friend_code[24];
};

struct fs_faberlive_state
{
    char player_id[24];
    char account_primary_device_id[24];
    char friend_code[24];
    char gamertag[40];
    char account_profile_name[40];
    int presence_mode;
    int online_count;
    int online_player_count;
    struct fs_friend_entry online_players[FS_MAX_FRIENDS];
};

static const char *fs_faberlive_active_profile_id(const struct fs_faberlive_state *st)
{
    return st->account_primary_device_id[0] ? st->account_primary_device_id : st->player_id;
}

''' + extracted + r'''
int main(void)
{
    struct fs_faberlive_state st;
    memset(&st, 0, sizeof(st));
    strcpy(st.player_id, "DEV-AAA111");
    strcpy(st.account_primary_device_id, "PRIM-999");
    strcpy(st.friend_code, "FBR-CDEF");
    strcpy(st.gamertag, "Mota-Lev");
    strcpy(st.account_profile_name, "Mota-Lev");
    st.presence_mode = FS_PRES_ONLINE;

    assert(fs_faberlive_is_self_id(&st, "dev-aaa111", "", "") == 1);
    assert(fs_faberlive_is_self_id(&st, "PRIM-999", "", "") == 1);
    assert(fs_faberlive_is_self_id(&st, "", "fbr-cdef", "") == 1);
    assert(fs_faberlive_is_self_id(&st, "", "", "mota-lev") == 1);
    assert(fs_faberlive_is_self_id(&st, "DEV-OTHER", "FBR-9999", "Chief117") == 0);

    st.online_player_count = 3;
    strcpy(st.online_players[0].player_id, "DEV-AAA111");
    strcpy(st.online_players[0].friend_code, "FBR-CDEF");
    strcpy(st.online_players[0].gamertag, "Mota-Lev");
    strcpy(st.online_players[1].player_id, "DEV-BBB222");
    strcpy(st.online_players[1].friend_code, "FBR-1234");
    strcpy(st.online_players[1].gamertag, "Johnson");
    strcpy(st.online_players[2].player_id, "DEV-CCC333");
    strcpy(st.online_players[2].friend_code, "FBR-5678");
    strcpy(st.online_players[2].gamertag, "Arbiter");
    assert(fs_faberlive_other_online_count(&st) == 2);

    /* Fallback count path when online_player_count == 0 */
    st.online_player_count = 0;
    st.online_count = 1;
    assert(fs_faberlive_other_online_count(&st) == 0);
    st.online_count = 4;
    assert(fs_faberlive_other_online_count(&st) == 3);
    st.presence_mode = FS_PRES_OFFLINE;
    assert(fs_faberlive_other_online_count(&st) == 4);

    printf("self-friend filter OK\n");
    return 0;
}
''',
        encoding="utf-8",
    )

    comp = subprocess.run([clang, str(harness), "-o", str(exe)], capture_output=True, text=True)
    assert comp.returncode == 0, f"clang failed:\n{comp.stdout}\n{comp.stderr}"
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    assert run.returncode == 0, f"test_self_filter failed:\n{run.stdout}\n{run.stderr}"


@pytest.mark.parametrize(
    "label,res,extra_args",
    [
        ("ov_chat_720", (1280, 720), ["--preview-overlay", "faberce", "--preview-overlay-subtab", "1"]),
        ("ov_chat_1080", (1920, 1080), ["--preview-overlay", "faberce", "--preview-overlay-subtab", "1"]),
        ("ov_spartan_1080", (1920, 1080), ["--preview-overlay", "faberce", "--preview-overlay-subtab", "3", "--live-subtab", "3"]),
        ("ov_elite_1080", (1920, 1080), ["--preview-overlay", "faberce", "--preview-overlay-subtab", "3", "--live-subtab", "3", "--preview-elite"]),
        ("hub_play_720", (1280, 720), []),
        ("hub_play_1080", (1920, 1080), []),
    ],
)
def test_headless_overlay_and_hub_multi_res(tmp_path: Path, label: str, res: tuple[int, int], extra_args: list[str]):
    if not FABER_EXE.is_file():
        pytest.skip("build/windows/FaberOnline.exe not built")

    bmp = tmp_path / f"{label}.bmp"
    try:
        proc = subprocess.run(
            [str(FABER_EXE), "--dump-frame", str(bmp), "--size", f"{res[0]}x{res[1]}"] + extra_args,
            cwd=BUILD_DIR,
            capture_output=True,
            text=True,
            timeout=30,
        )
        assert proc.returncode == 0, f"{label} exit={proc.returncode}\n{proc.stderr}"
        assert bmp.is_file(), f"{label} did not emit BMP"
        w, h, uniq = _parse_bmp_stats(bmp)
        assert (w, h) == res, f"{label} expected {res}, got {(w, h)}"
        assert uniq >= 16, f"{label} frame looks blank (only {uniq} sampled colors)"
    finally:
        if bmp.exists():
            bmp.unlink()


def test_release_zip_completeness():
    if not RELEASE_ZIP.is_file():
        pytest.skip("dist/FaberOnline-windows-release.zip not built")

    required = {
        "FaberOnline.exe",
        "FaberOnlineLite.dll",
        "Suite/HubAssets/SDL3.dll",
        "Suite/HubAssets/WebView2Loader.dll",
        "Suite/FaberCore/FaberCore.exe",
        "Suite/Stubbs/Stubbs.exe",
        "Documentation/README.md",
        "Documentation/CREDITS.MD",
        "GAME MAPS/README.txt",
    }
    with zipfile.ZipFile(RELEASE_ZIP, "r") as zf:
        names = set(zf.namelist())

    missing = sorted(required - names)
    assert not missing, f"Release zip missing required files: {missing}"

    leaked_maps = sorted(n for n in names if n.lower().endswith(".map"))
    assert not leaked_maps, f"Release zip must not contain .map files: {leaked_maps[:10]}"

    assert SHA256SUMS.is_file(), "dist/SHA256SUMS.txt missing"
    actual_zip_sha = _sha256_file(RELEASE_ZIP)
    sums_text = SHA256SUMS.read_text(encoding="utf-8")
    assert f"{actual_zip_sha}  {RELEASE_ZIP.name}" in sums_text, (
        f"SHA256SUMS.txt does not match {RELEASE_ZIP.name} ({actual_zip_sha})"
    )
