#!/usr/bin/env python3
"""Automated static and compiled C behavioral tests for FaberOnline v5.13.0.

Verifies theme-linked custom ui.map bundling, streaming ZIP export, stock ui.map
exclusion, config.toml apply/read round-trips, and halostats.cc API invariants.
"""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
FS_DIR = ROOT / "port" / "fabersuite"
THIRD_PARTY = ROOT / "port" / "third_party"
SDL3_INC = ROOT / "build" / "windows_work" / "third_party" / "SDL3-3.4.16" / "include"


def _find_clang() -> str | None:
    found = shutil.which("clang")
    if found:
        return found
    win_llvm = Path(r"C:\Program Files\LLVM\bin\clang.exe")
    if win_llvm.is_file():
        return str(win_llvm)
    return None


def _compile_overlay_theme_harness(tmp_path: Path, c_source: str, name: str) -> Path:
    clang = _find_clang()
    if not clang:
        pytest.skip("clang not available")
    if not SDL3_INC.is_dir():
        pytest.skip(f"SDL3 include directory not found: {SDL3_INC}")

    harness = tmp_path / f"{name}.c"
    exe = tmp_path / (f"{name}.exe" if sys.platform == "win32" else name)
    harness.write_text(c_source, encoding="utf-8")

    cmd = [
        clang,
        "--target=i686-pc-windows-msvc",
        "-fms-extensions",
        "-D_CRT_SECURE_NO_WARNINGS",
        "-Wall",
        "-Wextra",
        f"-I{FS_DIR}",
        f"-I{THIRD_PARTY / 'stb'}",
        f"-I{THIRD_PARTY / 'tomlc17'}",
        f"-I{SDL3_INC}",
        str(harness),
        str(FS_DIR / "fs_overlay_theme.c"),
        str(THIRD_PARTY / "tomlc17" / "tomlc17.c"),
        "-lshell32",
        "-o",
        str(exe),
    ]
    comp = subprocess.run(cmd, capture_output=True, text=True, check=False)
    assert comp.returncode == 0, f"compile failed:\n{comp.stdout}\n{comp.stderr}"
    return exe


_COMMON_STUBS = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs_overlay_theme.h"
#include "fs_updater.h"
#include "stb_truetype.h"

/* Minimal stubs so fs_overlay_theme.c links standalone without SDL3.dll or fs_art.c */
static struct fs_theme_palette g_stub_pal;
const struct fs_theme_palette *fs_art_theme_palette_by_id(int id)
{
    (void)id;
    memset(&g_stub_pal, 0, sizeof(g_stub_pal));
    g_stub_pal.name = "Stub";
    g_stub_pal.short_name = "Stub";
    return &g_stub_pal;
}
unsigned char *fs_art_load_image_rgba(const char *path, int *w, int *h)
{
    (void)path; (void)w; (void)h;
    return NULL;
}
void fs_art_draw_rounded_outline(struct fs_art_ctx *art, float x, float y, float w, float h, float r,
    unsigned char cr, unsigned char cg, unsigned char cb, unsigned char ca)
{
    (void)art; (void)x; (void)y; (void)w; (void)h; (void)r;
    (void)cr; (void)cg; (void)cb; (void)ca;
}
void fs_art_draw_glass_panel(struct fs_art_ctx *art, float x, float y, float w, float h, float r,
    unsigned char br, unsigned char bg, unsigned char bb, unsigned char ba,
    unsigned char or_, unsigned char og, unsigned char ob, unsigned char oa, int glow)
{
    (void)art; (void)x; (void)y; (void)w; (void)h; (void)r;
    (void)br; (void)bg; (void)bb; (void)ba;
    (void)or_; (void)og; (void)ob; (void)oa; (void)glow;
}
int fs_updater_verify_file_sha256(const char *path, const char *expected_hex, char *actual_hex_out, size_t actual_cap)
{
    FILE *f = fopen(path, "rb");
    (void)expected_hex;
    if (!f) return 0;
    fclose(f);
    if (actual_hex_out && actual_cap >= 65u)
        snprintf(actual_hex_out, actual_cap, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    return 1;
}
void SDL_DestroyTexture(SDL_Texture *texture) { (void)texture; }
SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, SDL_PixelFormat fmt, SDL_TextureAccess acc, int w, int h)
{
    (void)r; (void)fmt; (void)acc; (void)w; (void)h;
    return NULL;
}
bool SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *rect, const void *pixels, int pitch)
{
    (void)t; (void)rect; (void)pixels; (void)pitch;
    return false;
}
bool SDL_SetTextureBlendMode(SDL_Texture *t, SDL_BlendMode bm) { (void)t; (void)bm; return false; }
bool SDL_SetTextureScaleMode(SDL_Texture *t, SDL_ScaleMode sm) { (void)t; (void)sm; return false; }
bool SDL_SetTextureAlphaMod(SDL_Texture *t, Uint8 a) { (void)t; (void)a; return false; }
bool SDL_RenderTexture9Grid(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src,
    float l, float ri, float tp, float bt, float sc, const SDL_FRect *dst)
{
    (void)r; (void)t; (void)src; (void)l; (void)ri; (void)tp; (void)bt; (void)sc; (void)dst;
    return false;
}
int stbtt_GetFontOffsetForIndex(const unsigned char *data, int index) { (void)data; (void)index; return -1; }
int stbtt_InitFont(stbtt_fontinfo *info, const unsigned char *data, int offset)
{
    (void)info; (void)data; (void)offset;
    return 0;
}
"""


def test_version_sync_5130() -> None:
    proc = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "bump_version.py"), "--check"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, f"bump_version check failed:\n{proc.stdout}\n{proc.stderr}"
    ov_h = (FS_DIR / "fs_overlay_theme.h").read_text(encoding="utf-8")
    assert "FS_MAX_FABERCE_THEME_ZIP_BYTES (128ULL * 1024ULL * 1024ULL)" in ov_h


def test_static_invariants_v5130() -> None:
    ov_h = (FS_DIR / "fs_overlay_theme.h").read_text(encoding="utf-8")
    ov_c = (FS_DIR / "fs_overlay_theme.c").read_text(encoding="utf-8")
    dl_h = (FS_DIR / "fs_downloads.h").read_text(encoding="utf-8")
    dl_c = (FS_DIR / "fs_downloads.c").read_text(encoding="utf-8")
    tw_h = (FS_DIR / "fs_theme_workshop.h").read_text(encoding="utf-8")
    tw_c = (FS_DIR / "fs_theme_workshop.c").read_text(encoding="utf-8")
    main_c = (FS_DIR / "fs_main.c").read_text(encoding="utf-8")
    themes_js = (ROOT / "web" / "faberlive" / "functions" / "api" / "themes.js").read_text(encoding="utf-8")

    for sym in (
        "fs_faberce_theme_export_zip",
        "fs_faberce_theme_is_installed",
        "fs_faberce_read_active_theme",
        "fs_faberce_apply_ui_theme",
    ):
        assert sym in ov_h, f"missing {sym} in fs_overlay_theme.h"
        assert sym in ov_c, f"missing {sym} in fs_overlay_theme.c"

    assert "FS_DL_FABERCE_UI_THEME = 6" in dl_h
    assert "fs_downloads_queue_faberce_theme" in dl_h
    assert "FS_DL_FABERCE_UI_THEME" in dl_c
    assert "fs_downloads_queue_faberce_theme" in dl_c

    assert "FS_TW_ACT_APPLY_FABERCE_THEME = 5" in tw_h
    assert "FS_TW_ACT_QUEUE_FABERCE_INSTALL = 6" in tw_h
    assert "fs_faberce_theme_export_zip(" in tw_c
    assert "FS_TW_ACT_APPLY_FABERCE_THEME" in tw_c
    assert "FS_TW_ACT_QUEUE_FABERCE_INSTALL" in tw_c
    assert "FS_TW_ACT_APPLY_FABERCE_THEME" in main_c
    assert "FS_TW_ACT_QUEUE_FABERCE_INSTALL" in main_c

    assert "MAX_FABERCE_UI_THEME_BYTES" in themes_js
    assert "theme_kind" in themes_js
    assert "ui_map_name" in themes_js


def test_faberce_theme_export_zip_bundles_custom_map_and_roundtrips(tmp_path: Path) -> None:
    if sys.platform != "win32":
        pytest.skip("Windows path layout test")

    suite_root = tmp_path / "suite"
    theme_dir = suite_root / "External" / "FaberCE" / "Faber_data" / "themes" / "h3_pack"
    theme_dir.mkdir(parents=True)
    custom_maps_dir = suite_root / "External" / "FaberCE" / "custom_maps"
    custom_maps_dir.mkdir(parents=True)

    # Generate >64 KiB synthetic payload so the 64 KiB streaming CRC32 & write loop runs multiple chunks.
    map_bytes = (b"DAEH" + bytes(range(256)) * 600 + b"TOOF")
    (custom_maps_dir / "halo3_ui.map").write_bytes(map_bytes)

    theme_toml = (
        'name = "Halo 3 Pack"\n'
        'author = "Tester"\n'
        'ui_map = "custom_maps/halo3_ui"\n'
        "\n[colors]\n"
        'primary = "#38BDF8"\n'
    )
    (theme_dir / "theme.toml").write_text(theme_toml, encoding="utf-8")
    (theme_dir / "notes.txt").write_text("hello theme\n", encoding="utf-8")

    # Stock ui.map test theme (must NEVER bundle stock maps/ui.map)
    stock_theme_dir = suite_root / "External" / "FaberCE" / "Faber_data" / "themes" / "stock_ref"
    stock_theme_dir.mkdir(parents=True)
    stock_maps_dir = suite_root / "External" / "FaberCE" / "maps"
    stock_maps_dir.mkdir(parents=True)
    (stock_maps_dir / "ui.map").write_bytes(b"STOCK_UI_DO_NOT_BUNDLE" * 100)
    (stock_theme_dir / "theme.toml").write_text(
        'name = "Stock Ref"\nui_map = "maps/ui"\n',
        encoding="utf-8",
    )

    # Existing config.toml with another section and an old ui_theme inside [display]
    cfg_path = suite_root / "External" / "FaberCE" / "config.toml"
    cfg_path.write_text(
        "[audio]\nvolume = 80\n\n[display]\nwidth = 1280\nui_theme = \"default\"\nheight = 720\n",
        encoding="utf-8",
    )

    out_zip = tmp_path / "h3_pack.zip"
    stock_zip = tmp_path / "stock_ref.zip"

    c_src = _COMMON_STUBS + r"""
int main(int argc, char **argv)
{
    const char *suite_root = argv[1];
    const char *h3_dir = argv[2];
    const char *h3_zip = argv[3];
    const char *stock_dir = argv[4];
    const char *stock_zip = argv[5];
    char ui_map_out[128] = "";
    char sha[68] = "";
    char err[256] = "";
    char active_id[64] = "";
    char msg[256] = "";
    uint64_t zsz = 0;

    if (argc != 6) return 2;

    if (!fs_faberce_theme_export_zip(suite_root, h3_dir, h3_zip, ui_map_out, sizeof(ui_map_out), sha, sizeof(sha), &zsz, err, sizeof(err)))
    {
        fprintf(stderr, "h3 export failed: %s\n", err);
        return 10;
    }
    if (strcmp(ui_map_out, "maps/halo3_ui.map") != 0)
    {
        fprintf(stderr, "unexpected ui_map_out: '%s'\n", ui_map_out);
        return 11;
    }
    if (zsz == 0 || strlen(sha) != 64u) return 12;

    ui_map_out[0] = '\0';
    err[0] = '\0';
    if (!fs_faberce_theme_export_zip(suite_root, stock_dir, stock_zip, ui_map_out, sizeof(ui_map_out), sha, sizeof(sha), &zsz, err, sizeof(err)))
    {
        fprintf(stderr, "stock export failed: %s\n", err);
        return 20;
    }
    if (ui_map_out[0] != '\0')
    {
        fprintf(stderr, "stock ui.map must not report ui_map_out, got '%s'\n", ui_map_out);
        return 21;
    }

    if (fs_faberce_theme_is_installed(suite_root, "default") != 0) return 30;
    if (fs_faberce_theme_is_installed(suite_root, "nonexistent_theme") != 0) return 31;
    if (fs_faberce_theme_is_installed(suite_root, "h3_pack") != 1) return 32;

    if (!fs_faberce_apply_ui_theme(suite_root, "h3_pack", msg, sizeof(msg)))
    {
        fprintf(stderr, "apply failed: %s\n", msg);
        return 33;
    }
    if (!fs_faberce_read_active_theme(suite_root, active_id, sizeof(active_id)))
    {
        fprintf(stderr, "read active theme failed\n");
        return 34;
    }
    if (strcmp(active_id, "h3_pack") != 0)
    {
        fprintf(stderr, "unexpected active theme: '%s'\n", active_id);
        return 35;
    }

    printf("V5130_OK\n");
    return 0;
}
"""
    exe = _compile_overlay_theme_harness(tmp_path, c_src, "test_v5130_export")
    run = subprocess.run(
        [
            str(exe),
            str(suite_root),
            str(theme_dir),
            str(out_zip),
            str(stock_theme_dir),
            str(stock_zip),
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    assert run.returncode == 0, f"harness failed ({run.returncode}):\n{run.stdout}\n{run.stderr}"
    assert "V5130_OK" in run.stdout

    # Verify custom map ZIP integrity, streaming CRC32, byte equality, and normalized theme.toml
    with zipfile.ZipFile(out_zip, "r") as zf:
        bad = zf.testzip()
        assert bad is None, f"CRC/integrity failure on ZIP entry: {bad}"
        names = set(zf.namelist())
        assert "theme.toml" in names
        assert "notes.txt" in names
        assert "maps/halo3_ui.map" in names
        zipped_map = zf.read("maps/halo3_ui.map")
        assert len(zipped_map) == len(map_bytes)
        assert hashlib.sha256(zipped_map).digest() == hashlib.sha256(map_bytes).digest()
        zipped_toml = zf.read("theme.toml").decode("utf-8")
        assert 'ui_map = "maps/halo3_ui.map"' in zipped_toml
        assert "custom_maps/halo3_ui" not in zipped_toml
        assert 'primary = "#38BDF8"' in zipped_toml

    # Verify stock ui.map was never bundled
    with zipfile.ZipFile(stock_zip, "r") as zf:
        assert zf.testzip() is None
        names = {n.lower() for n in zf.namelist()}
        assert "theme.toml" in names
        assert "maps/ui.map" not in names

    # Verify config.toml preserved other sections and .reload_trigger was written
    cfg_after = cfg_path.read_text(encoding="utf-8")
    assert "volume = 80" in cfg_after
    assert "width = 1280" in cfg_after
    assert 'ui_theme = "h3_pack"' in cfg_after
    assert "height = 720" in cfg_after
    trig_path = suite_root / "External" / "FaberCE" / "Faber_data" / "themes" / ".reload_trigger"
    assert trig_path.is_file() and trig_path.read_text(encoding="utf-8").strip().isdigit()
