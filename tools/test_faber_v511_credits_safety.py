"""Regression checks for FaberOnline v5.11.0 (Credits/Git Lineage/Licenses) & v5.12.0 (Safety/Moderation)."""

from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUITE_ROOT = ROOT.parents[1]


def test_credits_manifest_and_docs():
    manifest_path = ROOT / "port" / "fabersuite" / "credits_manifest.json"
    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    assert data.get("schema_version") == 2
    tabs = data.get("tabs", [])
    assert len(tabs) == 7
    raw = json.dumps(data)
    for sha in ("e830efbd", "7cacd085", "bd833a2a", "329148b"):
        assert sha in raw, f"Missing upstream commit {sha} in credits_manifest.json"
    assert (ROOT / "CREDITS.MD").is_file()
    assert (ROOT / "THIRD_PARTY_NOTICES.md").is_file()
    assert (ROOT / "LICENSE").is_file()


def test_sister_repo_licenses():
    checks = [
        SUITE_ROOT / "FaberH2" / "FaberH2 - Testing" / "LICENSE",
        SUITE_ROOT / "FaberH3" / "FaberH3 - Testing" / "LICENSE",
        SUITE_ROOT / "FaberODST" / "FaberODST - Testing" / "LICENSE",
        SUITE_ROOT / "FaberHR" / "FaberHR - Testing" / "THIRD_PARTY_NOTICES.md",
    ]
    for p in checks:
        assert p.is_file() and p.stat().st_size > 200, f"Missing or empty compliance file: {p}"


def test_safety_desktop_and_web_hooks():
    live_h = (ROOT / "port" / "fabersuite" / "fs_faberlive.h").read_text(encoding="utf-8")
    assert "fs_faberlive_set_safety(" in live_h
    assert "fs_faberlive_submit_report(" in live_h
    assert "fs_faberlive_is_voice_muted(" in live_h
    assert "fs_faberlive_is_chat_muted(" in live_h

    ui_c = (ROOT / "port" / "fabersuite" / "fs_live_ui.c").read_text(encoding="utf-8")
    assert "fs_live_ui_render_report_modal(" in ui_c
    assert "fs_live_ui_click_report_modal(" in ui_c

    soc_c = (ROOT / "port" / "fabersuite" / "fs_live_ui_social.c").read_text(encoding="utf-8")
    assert "PEEK MUTED" in soc_c
    assert "V-MUTE" in soc_c
    assert "C-MUTE" in soc_c

    html = (ROOT / "web" / "faberlive" / "index.html").read_text(encoding="utf-8")
    assert 'id="reportModal"' in html
    assert 'id="viewModeration"' in html
    assert 'id="navAdminModBtn"' in html
    assert 'id="creditsModal"' in html
    assert 'class="modal-backdrop hidden" id="creditsModal"' in html

    assert (ROOT / "web" / "faberlive" / "functions" / "_lib" / "safety.js").is_file()
    assert (ROOT / "web" / "faberlive" / "functions" / "api" / "reports.js").is_file()
