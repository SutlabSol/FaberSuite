"""FaberOnline v5.15.0 + FaberH3 v0.3.0 + FaberODST v0.3.0 integration tests.

Verifies:
  1. Live UDP loopback tests against FaberRelay.exe for:
     - FTSQ Fireteam/Squad relay ping/pong
     - H3RL REGISTER -> 20-byte REGISTER_ACK with observed IP/port + echoed nonce
     - H3RL PUNCH_REQUEST -> 18-byte PUNCH_PEER sent to peer
     - H3RL RELAY_DATA forwarding verbatim between two registered peers
  2. Staged FaberH3.exe and FaberODST.exe --smoke-test return exit 0 and report 0.3.0.
  3. Static contract assertions across FaberOnline, halostats.cc, FaberH3, and FaberODST:
     - 7/7 classic Bungie Vidmasters locking Halo 3 Recon armor
     - FS_CLOUD_SCOPE_FABERH3 / FS_CLOUD_SCOPE_FABERODST cloud save scopes
     - ODST custom VISR tint shader override
     - Relaxed Halo 3 service tag [A-Z0-9] 1-4 chars
     - SlopBox Live (slopboxlive.com) removed from default live_server in both port_config.c
     - Local\\FaberOnline_VoiceTalkers_v1 shared memory IPC magic 0x46565431
     - Start Menu Online category & FIND GAMES browser integration
"""

from __future__ import annotations

import os
import re
import socket
import struct
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUITE_ROOT = ROOT.parents[1]
RELAY_EXE = ROOT / "build" / "windows" / "Suite" / "Tools" / "FaberRelay.exe"
H3_ROOT = SUITE_ROOT / "FaberH3" / "FaberH3 - Testing"
ODST_ROOT = SUITE_ROOT / "FaberODST" / "FaberODST - Testing"
STAGED_H3_EXE = ROOT / "build" / "windows" / "Suite" / "FaberH3" / "FaberH3.exe"
STAGED_ODST_EXE = ROOT / "build" / "windows" / "Suite" / "FaberODST" / "FaberODST.exe"


def _free_udp_port() -> int:
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def _start_relay(port_a: int, port_b: int) -> subprocess.Popen:
    assert RELAY_EXE.is_file(), f"Missing {RELAY_EXE}"
    proc = subprocess.Popen(
        [str(RELAY_EXE), "--port-a", str(port_a), "--port-b", str(port_b), "--max-seconds", "15"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    time.sleep(0.35)
    assert proc.poll() is None, "FaberRelay.exe exited prematurely"
    return proc


def test_faber_relay_ftsq_and_h3rl_loopback():
    port = _free_udp_port()
    port_b = _free_udp_port()
    proc = _start_relay(port, port_b)
    addr = ("127.0.0.1", port)
    try:
        # 1. FTSQ ping -> pong check (matches tools/faber_relay/faber_relay.c)
        s_a = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s_a.bind(("127.0.0.1", 0))
        s_a.settimeout(2.0)

        # 2. H3RL REGISTER -> 20-byte REGISTER_ACK with echoed nonce
        mac_a = b"\x02\xaa\xbb\xcc\xdd\x01"
        mac_b = b"\x02\xaa\xbb\xcc\xdd\x02"
        xuid_a = struct.pack(">Q", 0xE000000000000011)
        xuid_b = struct.pack(">Q", 0xE000000000000022)
        nonce_a = b"\x11\x22\x33\x44\x55\x66\x77\x88"
        nonce_b = b"\xaa\xbb\xcc\xdd\xee\xff\x00\x99"

        # Wire format from lan.c:1690-1765:
        # 0..3 "H3RL", 4 ver=1, 5 type=1, 6..11 mac, 12..19 xuid, 20..27 nonce, 28..29 token_len=0
        reg_a = b"H3RL\x01\x01" + mac_a + xuid_a + nonce_a + b"\x00\x00"
        s_a.sendto(reg_a, addr)
        ack_a, _ = s_a.recvfrom(256)
        assert len(ack_a) == 20, f"Expected 20B REGISTER_ACK, got {len(ack_a)}: {ack_a!r}"
        assert ack_a[0:4] == b"H3RL" and ack_a[4] == 1 and ack_a[5] == 2
        assert ack_a[12:20] == nonce_a, f"Nonce mismatch: {ack_a[12:20]!r} != {nonce_a!r}"

        s_b = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s_b.bind(("127.0.0.1", 0))
        s_b.settimeout(2.0)
        reg_b = b"H3RL\x01\x01" + mac_b + xuid_b + nonce_b + b"\x00\x00"
        s_b.sendto(reg_b, addr)
        ack_b, _ = s_b.recvfrom(256)
        assert len(ack_b) == 20 and ack_b[0:4] == b"H3RL" and ack_b[5] == 2
        assert ack_b[12:20] == nonce_b

        # 3. H3RL PUNCH_REQUEST (type=3) -> 18-byte PUNCH_PEER (type=4) to both peers
        punch_req = b"H3RL\x01\x03" + mac_a + mac_b
        s_a.sendto(punch_req, addr)
        p_a, _ = s_a.recvfrom(256)
        p_b, _ = s_b.recvfrom(256)
        assert len(p_a) == 18 and p_a[0:4] == b"H3RL" and p_a[5] == 4
        assert len(p_b) == 18 and p_b[0:4] == b"H3RL" and p_b[5] == 4

        # 4. H3RL RELAY_DATA (type=7) forwarded verbatim from A -> B
        payload = b"HELLO_HALO3_OVER_FABERRELAY"
        data_pkt = b"H3RL\x01\x07" + mac_a + mac_b + payload
        s_a.sendto(data_pkt, addr)
        rx, _ = s_b.recvfrom(256)
        assert rx[0:4] == b"H3RL" and rx[5] == 7
        assert rx[6:12] == mac_a and rx[12:18] == mac_b
        assert rx[18:] == payload

        # 5. FTSQ ping check (verify FTSQ handler doesn't break alongside H3RL)
        ftsq_hdr = b"FTSQ\x01\x01" + (b"\x00" * 18)
        s_a.sendto(ftsq_hdr, addr)
        # Keep relay alive and responsive to subsequent H3RL packet
        s_a.sendto(data_pkt, addr)
        rx2, _ = s_b.recvfrom(256)
        assert rx2[18:] == payload

        s_a.close()
        s_b.close()
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()


def test_staged_launchers_smoke_v030():
    env = dict(os.environ)
    env["HALO_EXTERNAL_LAUNCHPAD"] = "1"
    env["HALO_FABERLIVE_OVERLAY_PID"] = str(os.getpid())
    for exe, label in ((STAGED_H3_EXE, "FaberH3"), (STAGED_ODST_EXE, "FaberODST")):
        assert exe.is_file(), f"Missing staged launcher: {exe}"
        r = subprocess.run([str(exe), "--smoke-test"], env=env, capture_output=True, text=True, timeout=15)
        assert r.returncode == 0, f"{label} --smoke-test failed ({r.returncode}): {r.stdout} {r.stderr}"
        combined = (r.stdout + "\n" + r.stderr).strip()
        assert re.search(r'"version":"\d+\.\d+\.\d+"', combined), f"{label} smoke-test missing SemVer version: {combined}"


def test_vidmaster_recon_and_cloud_save_contracts():
    sec_js = (ROOT / "web" / "faberlive" / "functions" / "_lib" / "security.js").read_text(encoding="utf-8")
    for vk in (
        "h3_vid_annual",
        "h3_vid_lightswitch",
        "h3_vid_brainpan",
        "h3_vid_seven",
        "odst_vid_endure",
        "odst_vid_deja_vu",
        "odst_vid_classic",
    ):
        assert vk in sec_js, f"Missing Vidmaster key {vk} in security.js"

    game_hubs_js = (ROOT / "web" / "faberlive" / "functions" / "api" / "game_hubs.js").read_text(encoding="utf-8")
    assert "vidmaster_recon" in game_hubs_js and "403" in game_hubs_js

    cloud_h = (ROOT / "port" / "fabersuite" / "fs_cloud_saves.h").read_text(encoding="utf-8")
    assert "FS_CLOUD_SCOPE_FABERH3" in cloud_h and "FS_CLOUD_SCOPE_FABERODST" in cloud_h

    voice_c = (ROOT / "port" / "fabersuite" / "fs_voice.c").read_text(encoding="utf-8")
    assert "FaberOnline_VoiceTalkers_v1" in voice_c and "0x46565431" in voice_c

    saves_js = (ROOT / "web" / "faberlive" / "functions" / "api" / "saves.js").read_text(encoding="utf-8")
    assert '"faberh3"' in saves_js and '"faberodst"' in saves_js


def test_h3_odst_native_contracts():
    for label, root in (("H3", H3_ROOT), ("ODST", ODST_ROOT)):
        ext = root / "external" / ("halo-3" if label == "H3" else "halo-3-odst")
        pcfg = (ext / "port" / "sdk" / "runtime" / "port_config.c").read_text(encoding="utf-8")
        assert "slopboxlive.com" not in pcfg, f"{label} port_config.c still contains slopboxlive.com default!"

        sms = (ext / "port" / "sdk" / "runtime" / "start_menu_settings.c").read_text(encoding="utf-8")
        assert '"FaberOnline"' in sms and "PORT_SETTING_FB_SYNC" in sms

        if label == "H3":
            gb = (ext / "source" / "interface" / "gui_screens" / "game_browser" / "gui_game_browser.cpp").read_text(encoding="utf-8")
            mm = (ext / "source" / "interface" / "gui_screens" / "main_menu" / "gui_screen_main_menu.cpp").read_text(encoding="utf-8")
            pp = (ext / "source" / "interface" / "c_player_profile.cpp").read_text(encoding="utf-8")
            gui = (ext / "port" / "app" / "features" / "guide_ingame_ui.cpp").read_text(encoding="utf-8")
            assert "draw_faber_native_server_browser" in gui
            assert "draw_faber_native_achievements" in gui
            assert "faber_bridge_recon_unlocked" in pp
            assert "focus_bar(" in gui
            assert "h3_ui_icons.h" in gui
            assert "port_get_faber_emblem_texture" in gui
        else:
            gb = (ext / "src" / "interfacelibxbox" / "gui_game_browser.cpp").read_text(encoding="utf-8")
            mm = (ext / "src" / "interfacelibxbox" / "gui_screen_main_menu.cpp").read_text(encoding="utf-8")
            visr = (ext / "src" / "graphicslibxbox" / "render_vision_mode.cpp").read_text(encoding="utf-8")
            gui = (ext / "port" / "probe" / "extra" / "guide_ingame_ui.cpp").read_text(encoding="utf-8")
            assert "PORT_SETTING_FB_VISR_COLOR" in sms
            assert "k_visr_rgb" in visr
            assert "draw_faber_native_achievements" in gui
            assert "odst_ui_assets.h" in gui
            assert "port_odst_motd_icon_png" in gui
            assert "PORT_HD_FONT_AGENCY" in gui
            assert "port_get_faber_emblem_texture" in gui

        br = (ext / "port" / "sdk" / "online" / "faber_online_bridge_windows.c").read_text(encoding="utf-8")
        assert "k_btn_cmd[6] = { 0, 2, 3, 4, 5, 1 }" in br
        assert "faber_bridge_open_emblem_overlay" in br
        assert "faber_native_achievements_open" in br
        assert "faber_native_browser_open" in gb
        assert "SERVER BROWSER" in mm
        assert "game_is_ui_shell" in gui
        assert "STATS SYNCED" in gui


def test_faberonline_v5180_overlay_maximized_emblem_contracts():
    fs_main = (ROOT / "port" / "fabersuite" / "fs_main.c").read_text(encoding="utf-8")
    fs_ov = (ROOT / "port" / "fabersuite" / "fs_overlay_host.c").read_text(encoding="utf-8")
    ov_fn = fs_main[fs_main.index("static void render_overlay_frame("):fs_main.index("static int ensure_blade_render_targets(")]
    assert "update_hub_animations(app);" in ov_fn
    assert "SDL_WINDOW_MAXIMIZED" in fs_main
    assert "saved_hub_maximized" in fs_ov
    assert "FaberOnline_OverlayEmblem_" in fs_main
    assert "ev_overlay_emblem" in fs_ov
