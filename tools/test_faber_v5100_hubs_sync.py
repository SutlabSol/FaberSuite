"""Integration test for Track 2: FaberOnline.exe <-> /api/game_hubs sync & suite_hubs.ini."""

from __future__ import annotations

import json
import subprocess
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "windows"
EXE = BUILD / "FaberOnline.exe"
HUBS_INI = BUILD / "Suite" / "FaberLive_data" / "suite_hubs.ini"

MOCK_HUBS = {
    "ok": True,
    "game": "all",
    "combined_gamerscore": 4310,
    "online_by_game": {
        "faberce": 42,
        "faberh2": 18,
        "faberh3": 25,
        "faberodst": 9,
        "faberhr": 14,
    },
    "lobbies_by_game": {
        "faberce": 4,
        "faberh2": 2,
        "faberh3": 3,
        "faberodst": 1,
        "faberhr": 2,
    },
    "global_identity": {
        "nameplate": 12,
        "emblem_fg": 5,
        "emblem_bg": 2,
        "emblem_toggle": 1,
        "emblem_c1": 3,
        "emblem_c2": 5,
        "emblem_c3": 10,
        "service_tag": "S117",
    },
    "armor_loadouts": {
        "faberce": {"variant": "SPV3 Mark V", "color": "#4d7c0f", "trim": "#f5b041", "visor": "#f5b041"},
        "faberh2": {"species": "Elite", "primary": "#2563eb", "secondary": "#e2e8f0", "visor": "#f5b041"},
        "faberh3": {
            "species": "Spartan",
            "helmet": "Recon",
            "chest": "Katana",
            "leftShoulder": "Hayabusa",
            "rightShoulder": "EVA",
            "primary": "#475569",
            "secondary": "#38bdf8",
            "visor": "#f5b041",
        },
        "faberodst": {"character": "Buck", "primary": "#475569", "trim": "#f5c430", "visor": "#38bdf8"},
        "faberhr": {
            "species": "Spartan",
            "helmet": "Emile",
            "attachment": "CNM",
            "chest": "HP/Halo",
            "leftShoulder": "Security",
            "rightShoulder": "Kukri",
            "visor": "Gold",
            "effect": "Blue Flames",
            "voice": "Carter",
            "primary": "#0f172a",
            "secondary": "#78c6e0",
        },
    },
    "player_profiles": {
        "faberce": {"gamerscore": 920, "achievements": {"camp_a10": 1, "camp_a30": 1}},
        "faberh2": {"gamerscore": 840, "achievements": {"h2_legendary": 1, "h2_skill_40": 1, "h2_bxr": 1}},
        "faberh3": {"gamerscore": 910, "achievements": {"h3_vid_annual": 1, "h3_perfection": 1}},
        "faberodst": {"gamerscore": 860, "achievements": {"odst_vid_endure": 1, "odst_audiophile": 1}},
        "faberhr": {"gamerscore": 780, "achievements": {"hr_monument": 1, "hr_ff_1m": 1}},
    },
}


def test_desktop_hub_syncs_game_hubs_and_writes_ini(tmp_path: Path) -> None:
    assert EXE.is_file(), f"Missing {EXE}"
    seen_paths: list[str] = []

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self) -> None:
            seen_paths.append(self.path)
            if self.path.startswith("/api/game_hubs"):
                payload = json.dumps(MOCK_HUBS).encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(payload)))
                self.end_headers()
                self.wfile.write(payload)
            else:
                body = b'{"ok":true}'
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

        def do_POST(self) -> None:
            length = int(self.headers.get("Content-Length") or "0")
            _ = self.rfile.read(length)
            body = b'{"ok":true}'
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, format: str, *args: object) -> None:
            return

    server = HTTPServer(("127.0.0.1", 0), Handler)
    port = server.server_address[1]
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()

    had_ini = HUBS_INI.is_file()
    prev_ini = HUBS_INI.read_bytes() if had_ini else b""
    tmp_bmp = tmp_path / "stats_check.bmp"

    try:
        proc = subprocess.run(
            [
                str(EXE),
                "--api-base",
                f"http://127.0.0.1:{port}",
                "--open-social",
                "--live-tab",
                "4",
                "--size",
                "1280x720",
                "--dump-frame",
                str(tmp_bmp),
            ],
            cwd=str(BUILD),
            timeout=25,
            check=False,
        )
        assert proc.returncode == 0, f"FaberOnline exited with {proc.returncode}"
        assert tmp_bmp.is_file() and tmp_bmp.stat().st_size > 10000
        assert any(p.startswith("/api/game_hubs?game=all&player_id=") for p in seen_paths), (
            f"Expected /api/game_hubs GET, saw: {seen_paths}"
        )
        assert HUBS_INI.is_file(), "Expected Suite\\FaberLive_data\\suite_hubs.ini to be written"
        ini_txt = HUBS_INI.read_text(encoding="utf-8")
        assert "service_tag=S117" in ini_txt
        assert "combined_gamerscore=4310" in ini_txt
        assert "[faberh3]" in ini_txt and "helmet=Recon" in ini_txt and "chest=Katana" in ini_txt
        assert "[faberh2]" in ini_txt and "species=Elite" in ini_txt and "gamerscore=840" in ini_txt
        assert "[faberodst]" in ini_txt and "character=Buck" in ini_txt
        assert "[faberhr]" in ini_txt and "effect=Blue Flames" in ini_txt
    finally:
        server.shutdown()
        server.server_close()
        if tmp_bmp.exists():
            tmp_bmp.unlink()
        if had_ini:
            HUBS_INI.write_bytes(prev_ini)
        elif HUBS_INI.exists():
            HUBS_INI.unlink()
