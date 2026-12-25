#!/usr/bin/env python3
"""Verification suite for FaberOnline v5.8.0 Next-Gen Suite Foundation (Phases 1-4)."""

from __future__ import annotations

import json
import os
import re
import socket
import struct
import subprocess
import time
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SUITE_ROOT = ROOT.parent.parent
BUILD = ROOT / "build" / "windows"
WORK = ROOT / "build" / "windows_work"

GAME_FILES = Path(r"C:\Users\LeviB\Desktop\Game Files")
H2_ISO = GAME_FILES / "Halo 2 (XBCLASSICRP).iso"
H3_ISO = GAME_FILES / "Halo 3 (USA, Europe) (En,Ja,Fr,De,Es,It,Pt,Zh,Ko).iso"

BANNERS = ("card_faberh2.jpg", "card_faberh3.jpg", "card_faberodst.jpg", "card_faberhr.jpg")
NEXTGEN = (
    ("FaberH2", "FaberH2.exe", "faberh2", 2, "halo2_xbox"),
    ("FaberH3", "FaberH3.exe", "faberh3", 3, "halo3_xbox360"),
    ("FaberODST", "FaberODST.exe", "faberodst", 4, "halo3_odst_xbox360"),
    ("FaberHR", "FaberHR.exe", "faberhr", 5, "halo_reach_xbox360"),
)


def test_real_banners_staged():
    for name in BANNERS:
        for base in (ROOT / "port" / "fabersuite" / "art", BUILD / "Suite" / "HubAssets" / "art"):
            p = base / name
            assert p.is_file(), f"Missing banner: {p}"
            with Image.open(p) as im:
                assert im.size == (1024, 576), f"{p}: expected 1024x576, got {im.size}"
                assert im.mode == "RGB", f"{p}: expected RGB, got {im.mode}"


def test_sister_repo_layout_and_banners():
    for dir_name, exe_name, _slug, _gid, _xsub in NEXTGEN:
        for ch_label, branch in (("Main", "main"), ("Testing", "testing")):
            rdir = SUITE_ROOT / dir_name / f"{dir_name} - {ch_label}"
            assert (rdir / ".git").is_dir(), f"Missing independent .git in {rdir}"
            assert (rdir / "assets" / "banner.jpg").is_file(), f"Missing banner in {rdir}"
            assert (rdir / "src" / "launcher_main.c").is_file(), f"Missing launcher source in {rdir}"
            br = subprocess.check_output(["git", "-C", str(rdir), "branch", "--show-current"], text=True).strip()
            assert br == branch, f"{rdir}: expected branch {branch}, got {br}"
        assert (BUILD / "Suite" / dir_name / exe_name).is_file(), f"Missing staged {exe_name}"
        assert (BUILD / "Suite" / dir_name / "banner.jpg").is_file(), f"Missing staged banner for {dir_name}"


def test_placeholder_launchers_gate_and_smoke():
    my_pid = str(os.getpid())
    for dir_name, exe_name, slug, gid, xsub in NEXTGEN:
        exe = BUILD / "Suite" / dir_name / exe_name
        assert exe.is_file(), f"Missing {exe}"

        # 1. Standalone execution MUST be blocked with exit code 78
        clean_env = os.environ.copy()
        clean_env.pop("HALO_EXTERNAL_LAUNCHPAD", None)
        clean_env.pop("HALO_FABERLIVE_OVERLAY_PID", None)
        r_block = subprocess.run([str(exe), "--check-gate"], env=clean_env, capture_output=True, text=True, timeout=10)
        assert r_block.returncode == 78, f"{exe_name} standalone returned {r_block.returncode}, expected 78"

        # 2. Suite-gated smoke test MUST succeed with banner loaded
        suite_env = clean_env.copy()
        suite_env["HALO_EXTERNAL_LAUNCHPAD"] = "1"
        suite_env["HALO_FABERLIVE_OVERLAY_PID"] = my_pid
        suite_env["HALO_FABER_CONTENT_SOURCE"] = "xbox"
        suite_env["HALO_FABER_DATA_DIR"] = str(BUILD / "GAME MAPS" / xsub)
        suite_env["HALO_FABER_XBOX_DIR"] = str(BUILD / "GAME MAPS" / xsub)
        suite_env["HALO_FABER_MCC_DIR"] = ""
        suite_env["HALO_FABER_RELAY_ADDR"] = "127.0.0.1:47800"
        r_ok = subprocess.run([str(exe), "--smoke-test"], env=suite_env, capture_output=True, text=True, timeout=10)
        assert r_ok.returncode == 0, f"{exe_name} smoke test failed ({r_ok.returncode}): {r_ok.stderr}"
        data = json.loads(r_ok.stdout.strip())
        assert data["ok"] is True
        assert data["slug"] == slug
        assert data["game_id"] == gid
        assert data["banner_loaded"] is True, f"{exe_name} did not load banner.jpg"
        assert data["banner_w"] == 1024 and data["banner_h"] == 576


def test_faber_relay_stun_and_ftr1_forwarding():
    relay_exe = BUILD / "Suite" / "Tools" / "FaberRelay.exe"
    assert relay_exe.is_file(), f"Missing {relay_exe}"
    proc = subprocess.Popen(
        [str(relay_exe), "--port-a", "0", "--port-b", "0", "--max-seconds", "10"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        line = proc.stdout.readline().strip()
        m = re.match(r"FABER_RELAY_READY port_a=(\d+) port_b=(\d+)", line)
        assert m, f"Unexpected relay startup line: {line!r}"
        port_a, port_b = int(m.group(1)), int(m.group(2))

        # Dual-port STUN-lite reflexive probe
        s1 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s1.settimeout(2.0)
        s1.bind(("127.0.0.1", 0))
        nonce_a = struct.pack("<I", 0x11223344)
        nonce_b = struct.pack("<I", 0x55667788)
        s1.sendto(b"FTSQ" + nonce_a + b"\x00\x00\x00\x00", ("127.0.0.1", port_a))
        rsp_a, _ = s1.recvfrom(64)
        assert rsp_a[:4] == b"FTSR" and rsp_a[4:8] == nonce_a
        mapped_a = struct.unpack(">H", rsp_a[12:14])[0]
        assert mapped_a == s1.getsockname()[1]

        s1.sendto(b"FTSQ" + nonce_b + b"\x00\x00\x00\x00", ("127.0.0.1", port_b))
        rsp_b, _ = s1.recvfrom(64)
        assert rsp_b[:4] == b"FTSR" and rsp_b[4:8] == nonce_b
        mapped_b = struct.unpack(">H", rsp_b[12:14])[0]
        assert mapped_b == mapped_a

        # Two simulated CGNAT peers exchanging FTR1 opaque encrypted payload
        s2 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s2.settimeout(2.0)
        s2.bind(("127.0.0.1", 0))

        sid = b"\xAA" * 16
        tok1 = b"\x01" * 8
        tok2 = b"\x02" * 8
        payload1 = b"FTR1" + sid + tok1 + b"HELLO_FROM_PEER1_CIPHERTEXT"
        payload2 = b"FTR1" + sid + tok2 + b"HELLO_FROM_PEER2_CIPHERTEXT"

        # Register both peers with relay
        s1.sendto(b"FTR1" + sid + tok1 + b"REG1", ("127.0.0.1", port_a))
        s2.sendto(b"FTR1" + sid + tok2 + b"REG2", ("127.0.0.1", port_a))
        time.sleep(0.05)

        s1.sendto(payload1, ("127.0.0.1", port_a))
        got2, _ = s2.recvfrom(2048)
        assert got2 == payload1

        s2.sendto(payload2, ("127.0.0.1", port_a))
        got1, _ = s1.recvfrom(2048)
        # Drain optional REG2 echo from earlier registration
        while got1 != payload2:
            got1, _ = s1.recvfrom(2048)
        assert got1 == payload2

        s1.close()
        s2.close()
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()


def test_master_server_and_contract_artifacts():
    assert (ROOT / "docs" / "OPENCE_MASTER_MULTIGAME_PR.md").is_file()
    assert (ROOT / "tools" / "opence_master_game_id.patch").is_file()
    assert (ROOT / "FABER_SUITE_GAMES_CONTRACT.md").is_file()

    spec = json.loads((ROOT / "tools" / "opence_master_multigame_spec.json").read_text(encoding="utf-8"))
    assert spec["dedicated_only"] is True
    assert spec["default_game_id"] == 1
    assert [g["game_id"] for g in spec["games"]] == [1, 2, 3, 4, 5]

    lobbies_js = (ROOT / "web" / "faberlive" / "functions" / "api" / "lobbies.js").read_text(encoding="utf-8")
    security_js = (ROOT / "web" / "faberlive" / "functions" / "_lib" / "security.js").read_text(encoding="utf-8")
    assert "nat_mode" in lobbies_js and "relay_hint" in lobbies_js
    for slug in ("faberh2", "faberh3", "faberodst", "faberhr"):
        assert f'"{slug}"' in security_js


def test_real_xbox_iso_probe_readonly():
    if not H2_ISO.is_file() or not H3_ISO.is_file():
        return
    probe_c = WORK / "xiso_probe_test.c"
    probe_exe = WORK / "xiso_probe_test.exe"
    probe_c.write_text(
        r'''
#include <stdio.h>
#include <stdarg.h>
#include "xiso.h"
void platform_log(const char *fmt, ...) { (void)fmt; }
int main(int argc, char **argv) {
    char hint[64] = "", exe[64] = "", err[256] = "";
    int maps = 0;
    if (argc < 2) return 2;
    if (!xiso_probe_disc(argv[1], hint, sizeof(hint), exe, sizeof(exe), &maps, err, (int)sizeof(err))) {
        fprintf(stderr, "PROBE_ERR: %s\n", err);
        return 1;
    }
    printf("{\"hint\":\"%s\",\"exe\":\"%s\",\"maps\":%d}\n", hint, exe, maps);
    return 0;
}
''',
        encoding="utf-8",
    )
    cmd = [
        "clang",
        "--target=i686-pc-windows-msvc",
        "-O2",
        "-DHALO_EXTRACTOR_STANDALONE",
        "-D_CRT_SECURE_NO_WARNINGS",
        f"-I{ROOT / 'port/linux/src'}",
        str(probe_c),
        str(WORK / "fabersuite_obj" / "xiso.o"),
        str(WORK / "fabersuite_obj" / "win32_files.o"),
        "-o", str(probe_exe),
        "-fuse-ld=lld",
        "-luser32", "-lshell32", "-lole32",
    ]
    env = os.environ.copy()
    env["PATH"] = r"C:\Program Files\LLVM\bin;" + env.get("PATH", "")
    rc = subprocess.run(cmd, env=env, capture_output=True, text=True)
    assert rc.returncode == 0, f"Probe compile failed:\n{rc.stderr}"

    r2 = subprocess.run([str(probe_exe), str(H2_ISO)], capture_output=True, text=True, timeout=30)
    assert r2.returncode == 0, f"H2 probe failed: {r2.stderr}"
    d2 = json.loads(r2.stdout.strip())
    assert d2["exe"].lower() == "default.xbe", d2
    assert d2["maps"] > 10, d2
    assert d2["hint"] == "halo2_xbox", d2

    r3 = subprocess.run([str(probe_exe), str(H3_ISO)], capture_output=True, text=True, timeout=30)
    assert r3.returncode == 0, f"H3 probe failed: {r3.stderr}"
    d3 = json.loads(r3.stdout.strip())
    assert d3["exe"].lower() == "default.xex", d3
    assert d3["maps"] > 10, d3
    assert d3["hint"] == "halo3_xbox360", d3
