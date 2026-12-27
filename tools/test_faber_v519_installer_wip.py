"""Regression checks for FaberOnline v5.20.x:
- FaberH2, FaberH3 & FaberODST wired to public GitHub releases
- FaberHR remains unlinked on GitHub (private) and its Native Decomp option is WIP-locked
- fs_edition_is_wip() returns 0 while card/menu WIP guards remain wired
- Onboarding Step 2 offers the curated downloadable editions
- lite-manifest.js version & SHA-256 format match fs_version.h
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def _read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8")


def _find_clang() -> str:
    found = shutil.which("clang")
    if found:
        return found
    llvm_clang = Path(r"C:\Program Files\LLVM\bin\clang.exe")
    if llvm_clang.is_file():
        return str(llvm_clang)
    raise AssertionError("clang not found on PATH or C:\\Program Files\\LLVM\\bin")


def test_h2_h3_odst_linked_and_hr_private_in_editions() -> None:
    ed_h = _read("port/fabersuite/fs_editions.h")
    ed_c = _read("port/fabersuite/fs_editions.c")

    assert "int fs_edition_is_wip(int index);" in ed_h
    assert re.search(
        r'FS_ED_FABERH2,\s*"faberh2".*?"SutlabSol/FaberH2",\s*"-windows-x86\.zip"',
        ed_c,
        re.DOTALL,
    ), "FaberH2 must link to SutlabSol/FaberH2 with -windows-x86.zip"
    assert re.search(
        r'FS_ED_FABERH3,\s*"faberh3".*?"SutlabSol/FaberH3",\s*"-windows-x64\.zip"',
        ed_c,
        re.DOTALL,
    ), "FaberH3 must link to SutlabSol/FaberH3 with -windows-x64.zip"
    assert re.search(
        r'FS_ED_FABERODST,\s*"faberodst".*?"SutlabSol/FaberODST",\s*"-windows-x64\.zip"',
        ed_c,
        re.DOTALL,
    ), "FaberODST must link to SutlabSol/FaberODST with -windows-x64.zip"

    m_hr = re.search(r"\{\s*FS_ED_FABERHR,.*?\n\t\}", ed_c, re.DOTALL)
    assert m_hr
    assert "NULL, NULL, NULL" in m_hr.group(0), "FaberHR must remain unlinked (private repo)"
    assert re.search(r"int\s+fs_edition_is_wip\(int\s+index\)\s*\{[^}]*return\s+0;", ed_c, re.DOTALL)


def test_fs_main_wip_guards_present() -> None:
    main_c = _read("port/fabersuite/fs_main.c")
    assert "if (fs_edition_is_wip(ed_idx))" in main_c
    assert "play_row_is_wip(" in main_c
    assert "step_selectable_play_row(" in main_c
    assert "find_first_selectable_play_row(" in main_c
    assert '"WIP"' in main_c
    assert '"INSTALL EDITION"' in main_c

    fn_idx = main_c.find("get_game_build_options(")
    assert fn_idx != -1
    m_hr_opts = re.search(r"case\s+FS_ED_FABERHR:.*?break;", main_c[fn_idx:], re.DOTALL)
    assert m_hr_opts
    assert "out_opts[0].is_wip = 1;" in m_hr_opts.group(0)
    assert "out_opts[1].is_wip = 0;" in m_hr_opts.group(0)

    pal_c = _read("port/fabersuite/fs_palette.c")
    assert "fs_edition_is_wip(i)" in pal_c


def test_onboarding_uses_curated_downloadables() -> None:
    onb_c = _read("port/fabersuite/fs_onboarding.c")
    assert "FS_ED_FABERCE" in onb_c
    assert "FS_ED_OPENFORGE" in onb_c
    assert "FS_ED_FABERH3" in onb_c
    assert "FS_ED_FABERODST" in onb_c
    assert "k_onb_editions" in onb_c
    assert "fs_edition_is_wip" in onb_c


def test_wip_predicate_compiled() -> None:
    clang = _find_clang()
    ed_c = _read("port/fabersuite/fs_editions.c")
    m = re.search(r"(int\s+fs_edition_is_wip\(int\s+index\)\s*\{[^}]*\})", ed_c, re.DOTALL)
    assert m, "Could not extract fs_edition_is_wip from fs_editions.c"
    src = f"""
#include <stdio.h>
enum {{
    FS_ED_XBOX = 0, FS_ED_FABERCE = 1, FS_ED_OPENFORGE = 2,
    FS_ED_SPV3 = 3, FS_ED_STUBBS = 4, FS_ED_OPENCE = 5,
    FS_ED_CONTENT_EVOLVED = 6, FS_ED_CHUPATHINGY = 7, FS_ED_MANTLECS = 8,
    FS_ED_FABERH2 = 9, FS_ED_FABERH3 = 10, FS_ED_FABERODST = 11,
    FS_ED_FABERHR = 12, FS_ED_OPENH2 = 13, FS_EDITION_COUNT = 14
}};
{m.group(1)}
int main(void) {{
    int i;
    for (i = 0; i < FS_EDITION_COUNT; i++) {{
        if (fs_edition_is_wip(i) != 0) return i + 1;
    }}
    return 0;
}}
"""
    env = os.environ.copy()
    env["PATH"] = r"C:\Program Files\LLVM\bin;" + env.get("PATH", "")
    with tempfile.TemporaryDirectory() as td:
        cfile = Path(td) / "wip_test.c"
        exe = Path(td) / "wip_test.exe"
        cfile.write_text(src, encoding="utf-8")
        res = subprocess.run(
            [clang, "-target", "x86_64-pc-windows-msvc", "-Wall", "-Wextra", "-Werror", str(cfile), "-o", str(exe)],
            capture_output=True, text=True, env=env,
        )
        assert res.returncode == 0, res.stderr
        run_res = subprocess.run([str(exe)], capture_output=True, text=True, env=env)
        assert run_res.returncode == 0, f"Unexpected WIP result code: {run_res.returncode}"


def test_lite_manifest_matches_version_and_digests() -> None:
    ver_h = _read("port/fabersuite/fs_version.h")
    m = re.search(r'#define\s+FABERONLINE_VERSION_STRING\s+"(\d+\.\d+\.\d+)"', ver_h)
    assert m
    ver = m.group(1)

    mf = _read("web/faberlive/functions/api/lite-manifest.js")
    assert f'hub_version: "{ver}"' in mf
    assert f'lite_dll_version: "{ver}"' in mf
    assert f'cosmetics_version: "{ver}"' in mf
    digests = re.findall(r'sha256:\s*"([0-9a-f]{64})"', mf)
    assert len(digests) >= 4, f"Expected >=4 64-hex SHA-256 digests in lite-manifest.js, found {len(digests)}"
