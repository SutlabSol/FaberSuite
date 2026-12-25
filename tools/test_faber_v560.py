#!/usr/bin/env python3
"""Automated unit, codec, crypto, and headless smoke tests for FaberOnline v5.6.0."""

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
MONOCYPHER_DIR = ROOT / "port" / "third_party" / "monocypher"
OPUS_DIR = ROOT / "port" / "third_party" / "opus"


def _find_clang() -> str | None:
    found = shutil.which("clang")
    if found:
        return found
    win_llvm = Path(r"C:\Program Files\LLVM\bin\clang.exe")
    if win_llvm.is_file():
        return str(win_llvm)
    return None


def _opus_sources() -> list[Path]:
    txt = (OPUS_DIR / "sources.txt").read_text(encoding="utf-8")
    out: list[Path] = []
    for raw in txt.splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        out.append(OPUS_DIR / line)
    return out


def test_version_sync_check() -> None:
    proc = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "bump_version.py"), "--check"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, f"bump_version check failed:\n{proc.stdout}\n{proc.stderr}"


def test_voice_packet_aead_roundtrip_and_tamper(tmp_path: Path) -> None:
    clang = _find_clang()
    if not clang:
        pytest.skip("clang not available")

    harness = tmp_path / "test_voice_pkt.c"
    exe = tmp_path / ("test_voice_pkt.exe" if sys.platform == "win32" else "test_voice_pkt")
    harness.write_text(
        r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs_voice.h"

int main(void)
{
    unsigned char key[32], wrong_key[32];
    unsigned char opus[40], pkt[512], out[128];
    unsigned char type = 0, sender = 0, target = 0;
    unsigned short seq = 0;
    unsigned int ts = 0;
    int plen, dlen, i;

    for (i = 0; i < 32; i++) { key[i] = (unsigned char)(i * 7 + 3); wrong_key[i] = (unsigned char)(i * 7 + 4); }
    for (i = 0; i < 40; i++) opus[i] = (unsigned char)(i ^ 0xA5);

    plen = fs_voice_pack_packet(key, FS_VOICE_PKT_AUDIO, 2, 0xFF, 1234, 987654, opus, 40, pkt, (int)sizeof(pkt));
    if (plen <= 0) { fprintf(stderr, "pack failed\n"); return 1; }

    dlen = fs_voice_unpack_packet(key, pkt, plen, &type, &sender, &target, &seq, &ts, out, (int)sizeof(out));
    if (dlen != 40 || type != FS_VOICE_PKT_AUDIO || sender != 2 || target != 0xFF || seq != 1234 || ts != 987654 || memcmp(out, opus, 40) != 0) {
        fprintf(stderr, "roundtrip mismatch dlen=%d\n", dlen);
        return 2;
    }

    if (fs_voice_unpack_packet(wrong_key, pkt, plen, &type, &sender, &target, &seq, &ts, out, (int)sizeof(out)) >= 0) {
        fprintf(stderr, "wrong key accepted\n");
        return 3;
    }

    pkt[plen - 1] ^= 0x01;
    if (fs_voice_unpack_packet(key, pkt, plen, &type, &sender, &target, &seq, &ts, out, (int)sizeof(out)) >= 0) {
        fprintf(stderr, "tampered MAC accepted\n");
        return 4;
    }
    pkt[plen - 1] ^= 0x01;

    pkt[12] ^= 0x80;
    if (fs_voice_unpack_packet(key, pkt, plen, &type, &sender, &target, &seq, &ts, out, (int)sizeof(out)) >= 0) {
        fprintf(stderr, "tampered ciphertext accepted\n");
        return 5;
    }

    printf("AEAD_OK plen=%d\n", plen);
    return 0;
}
""",
        encoding="utf-8",
    )
    cmd = [
        clang,
        "-DFS_VOICE_PACKET_TEST_ONLY",
        f"-I{FS_DIR}",
        f"-I{MONOCYPHER_DIR}",
        str(harness),
        str(FS_DIR / "fs_voice.c"),
        str(MONOCYPHER_DIR / "monocypher.c"),
        "-o",
        str(exe),
    ]
    comp = subprocess.run(cmd, capture_output=True, text=True, check=False)
    assert comp.returncode == 0, f"compile failed:\n{comp.stderr}"
    run = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
    assert run.returncode == 0, f"run failed:\n{run.stdout}\n{run.stderr}"
    assert "AEAD_OK" in run.stdout


def test_ogg_opus_encode_decode_roundtrip(tmp_path: Path) -> None:
    clang = _find_clang()
    if not clang:
        pytest.skip("clang not available")
    opus_objs_dir = ROOT / "build" / "windows_work" / "fabersuite_obj"
    opus_objs = [opus_objs_dir / f"opus_{s.stem}.o" for s in _opus_sources()]
    if not all(p.is_file() for p in opus_objs):
        pytest.skip("precompiled Opus objects not present")

    harness = tmp_path / "test_ogg_opus.c"
    exe = tmp_path / ("test_ogg_opus.exe" if sys.platform == "win32" else "test_ogg_opus")
    harness.write_text(
        r"""
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs_ogg_opus.h"

static unsigned int ogg_crc32_check(const unsigned char *data, size_t len)
{
    unsigned int crc = 0;
    size_t i;
    int b;
    for (i = 0; i < len; i++) {
        crc ^= ((unsigned int)data[i]) << 24;
        for (b = 0; b < 8; b++)
            crc = (crc & 0x80000000u) ? ((crc << 1) ^ 0x04C11DB7u) : (crc << 1);
    }
    return crc;
}

int main(void)
{
    const int n = 48000 + 24000; /* 1.5s @ 48 kHz */
    float *pcm = (float *)malloc((size_t)n * sizeof(float));
    unsigned char *ogg = NULL;
    size_t ogg_len = 0, off = 0;
    float *dec = NULL;
    int dec_n = 0, dur_ms = 0, i, saw_head = 0, saw_tags = 0;
    double rms = 0.0;
    char *b64;
    size_t b64_len = 0;
    unsigned char *b64_dec;
    size_t b64_dec_len = 0;

    if (!pcm) return 1;
    for (i = 0; i < n; i++)
        pcm[i] = 0.35f * sinf(2.0f * 3.14159265f * 440.0f * (float)i / 48000.0f);

    if (!fs_ogg_opus_encode_clip(pcm, n, 16000, &ogg, &ogg_len) || !ogg || ogg_len < 64 || ogg_len >= 6000) {
        fprintf(stderr, "encode failed len=%u\n", (unsigned)ogg_len);
        free(pcm);
        return 2;
    }
    if (memcmp(ogg, "OggS", 4) != 0) {
        fprintf(stderr, "missing OggS magic\n");
        return 3;
    }

    /* Validate every Ogg page CRC-32 and presence of OpusHead/OpusTags */
    while (off + 27 <= ogg_len) {
        unsigned int segs, body_len = 0, k, got_crc, calc_crc;
        unsigned char *page_copy;
        size_t page_len;
        if (memcmp(ogg + off, "OggS", 4) != 0) { fprintf(stderr, "bad page magic\n"); return 4; }
        segs = ogg[off + 26];
        if (off + 27 + segs > ogg_len) return 5;
        for (k = 0; k < segs; k++) body_len += ogg[off + 27 + k];
        page_len = 27 + segs + body_len;
        if (off + page_len > ogg_len) return 6;
        got_crc = (unsigned int)ogg[off + 22] | ((unsigned int)ogg[off + 23] << 8) |
                  ((unsigned int)ogg[off + 24] << 16) | ((unsigned int)ogg[off + 25] << 24);
        page_copy = (unsigned char *)malloc(page_len);
        memcpy(page_copy, ogg + off, page_len);
        page_copy[22] = page_copy[23] = page_copy[24] = page_copy[25] = 0;
        calc_crc = ogg_crc32_check(page_copy, page_len);
        free(page_copy);
        if (got_crc != calc_crc) { fprintf(stderr, "CRC mismatch got=%08x calc=%08x\n", got_crc, calc_crc); return 7; }
        if (body_len >= 8 && memcmp(ogg + off + 27 + segs, "OpusHead", 8) == 0) saw_head = 1;
        if (body_len >= 8 && memcmp(ogg + off + 27 + segs, "OpusTags", 8) == 0) saw_tags = 1;
        off += page_len;
    }
    if (!saw_head || !saw_tags) { fprintf(stderr, "missing OpusHead/OpusTags\n"); return 8; }

    /* Base64 roundtrip */
    b64 = fs_b64_encode(ogg, ogg_len, &b64_len);
    if (!b64 || strncmp(b64, "T2dnUw", 6) != 0) { fprintf(stderr, "bad b64 prefix\n"); return 9; }
    b64_dec = fs_b64_decode(b64, b64_len, &b64_dec_len);
    if (!b64_dec || b64_dec_len != ogg_len || memcmp(b64_dec, ogg, ogg_len) != 0) { fprintf(stderr, "b64 mismatch\n"); return 10; }
    free(b64);
    free(b64_dec);

    if (!fs_ogg_opus_decode_clip(ogg, ogg_len, &dec, &dec_n, &dur_ms) || !dec || dec_n < 40000) {
        fprintf(stderr, "decode failed dec_n=%d dur=%d\n", dec_n, dur_ms);
        return 11;
    }
    for (i = 4800; i < dec_n - 4800; i++) rms += (double)dec[i] * (double)dec[i];
    rms = sqrt(rms / (double)(dec_n - 9600));
    if (rms < 0.08) {
        fprintf(stderr, "decoded RMS too low: %f\n", rms);
        return 12;
    }
    printf("OGG_OPUS_OK bytes=%u samples=%d dur_ms=%d rms=%.3f\n", (unsigned)ogg_len, dec_n, dur_ms, rms);
    free(pcm);
    free(ogg);
    free(dec);
    return 0;
}
""",
        encoding="utf-8",
    )
    cmd = [
        clang,
        "--target=i686-pc-windows-msvc",
        "-fms-extensions",
        "-D_CRT_SECURE_NO_WARNINGS",
        f"-I{FS_DIR}",
        f"-I{OPUS_DIR / 'include'}",
        str(harness),
        str(FS_DIR / "fs_ogg_opus.c"),
        *[str(p) for p in opus_objs],
        "-o",
        str(exe),
    ]
    comp = subprocess.run(cmd, capture_output=True, text=True, check=False)
    assert comp.returncode == 0, f"compile failed:\n{comp.stderr}"
    run = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
    assert run.returncode == 0, f"run failed:\n{run.stdout}\n{run.stderr}"
    assert "OGG_OPUS_OK" in run.stdout


@pytest.mark.parametrize("size", ["1920x1080", "1280x720"])
@pytest.mark.parametrize(
    "extra_args",
    [
        ["--preview-overlay", "faberce", "--preview-overlay-subtab", "0", "--preview-messages"],
        ["--preview-overlay", "faberce", "--preview-overlay-subtab", "0", "--preview-recent"],
        ["--panel", "5", "--preview-talking", "--preview-bloop"],
        ["--drawer", "2", "--setup-view", "2"],
    ],
)
def test_headless_v560_frames_smoke(tmp_path: Path, size: str, extra_args: list[str]) -> None:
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
