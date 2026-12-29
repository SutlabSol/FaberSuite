#!/usr/bin/env python3
"""Standalone C89 (-Wall -Wextra) test for fs_game_asset_cache and minimal placeholder assets."""

import os
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def make_png(w: int, h: int, r: int, g: int, b: int) -> bytes:
    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    raw = b"".join(b"\x00" + bytes([r, g, b, 255]) * w for _ in range(h))
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


def test_placeholders_present() -> None:
    icons = ROOT / "port" / "fabersuite" / "ui" / "assets" / "icons"
    assert not (icons / "avatar_spartan.png").exists(), "AI avatar_spartan.png must be removed"
    assert (icons / "emblem_default.png").exists(), "emblem_default.png must exist"
    for i in range(6):
        assert (icons / f"ach_unlocked_{i}.png").exists()
        assert (icons / f"ach_locked_{i}.png").exists()
    assert (ROOT / "port" / "fabersuite" / "ui" / "assets" / "ranks" / "sr" / "sr_crest.png").exists()


def test_xdbf_png_extractor_c89() -> None:
    good_png = make_png(8, 8, 60, 180, 220)
    bad_png = b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR" + b"\x00" * 20
    blob = b"XDBF_HDR" + good_png + b"GARBAGE" + bad_png + b"TAIL"

    c_src = r"""
#include "fs_game_asset_cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
	FILE *f;
	long sz;
	unsigned char *buf;
	int n;
	char p[512];
	if (argc < 3) return 2;
	f = fopen(argv[1], "rb");
	if (!f) return 3;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	buf = (unsigned char *)malloc((size_t)sz);
	if (!buf) { fclose(f); return 4; }
	if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return 5; }
	fclose(f);
	n = fs_game_assets_extract_xdbf_pngs_mem(buf, (size_t)sz, argv[2], 8);
	free(buf);
	if (n != 1) {
		fprintf(stderr, "Expected 1 extracted PNG, got %d\n", n);
		return 10;
	}
	snprintf(p, sizeof(p), "%s\\ach_0.png", argv[2]);
	f = fopen(p, "rb");
	if (!f) {
		fprintf(stderr, "Missing %s\n", p);
		return 11;
	}
	fclose(f);
	return 0;
}
"""
    with tempfile.TemporaryDirectory() as td:
        td_p = Path(td)
        blob_p = td_p / "fake.spa"
        out_p = td_p / "extracted"
        c_p = td_p / "harness.c"
        exe_p = td_p / "harness.exe"
        blob_p.write_bytes(blob)
        c_p.write_text(c_src, encoding="utf-8")

        env = os.environ.copy()
        llvm = r"C:\Program Files\LLVM\bin"
        if os.path.isdir(llvm):
            env["PATH"] = llvm + os.pathsep + env.get("PATH", "")

        cmd = [
            "clang",
            "-std=gnu89",
            "-Wall",
            "-Wextra",
            "-DFS_GAME_ASSET_CACHE_STANDALONE",
            f"-I{ROOT / 'port' / 'fabersuite'}",
            str(c_p),
            str(ROOT / "port" / "fabersuite" / "fs_game_asset_cache.c"),
            str(ROOT / "port" / "fabersuite" / "fs_platform_win32.c"),
            "-luser32",
            "-lshell32",
            "-ladvapi32",
            "-o",
            str(exe_p),
        ]
        res = subprocess.run(cmd, env=env, capture_output=True, text=True)
        assert res.returncode == 0, f"clang failed:\n{res.stdout}\n{res.stderr}"
        run_res = subprocess.run([str(exe_p), str(blob_p), str(out_p)], env=env, capture_output=True, text=True)
        assert run_res.returncode == 0, f"harness failed ({run_res.returncode}):\n{run_res.stdout}\n{run_res.stderr}"
        assert (out_p / "ach_0.png").read_bytes() == good_png


def main() -> None:
    test_placeholders_present()
    test_xdbf_png_extractor_c89()
    print("PASS: test_game_asset_cache_and_emblem")


if __name__ == "__main__":
    main()
