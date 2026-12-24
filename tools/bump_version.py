#!/usr/bin/env python3
"""Synchronize and validate FaberOnline SemVer 2.0.0 version strings across the repository."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

SEMVER_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")

FS_VERSION_H = ROOT / "port" / "fabersuite" / "fs_version.h"
FL_INTERNAL_H = ROOT / "port" / "faberlite" / "faber_lite_internal.h"
FABERSUITE_RC = ROOT / "port" / "fabersuite" / "fabersuite.rc"
FABERSUITE_MANIFEST = ROOT / "port" / "fabersuite" / "fabersuite.manifest"
CREDITS_JSON = ROOT / "port" / "fabersuite" / "credits_manifest.json"
FS_UPDATER_C = ROOT / "port" / "fabersuite" / "fs_updater.c"
LITE_MANIFEST_JS = ROOT / "web" / "faberlive" / "functions" / "api" / "lite-manifest.js"
WEB_INDEX_HTML = ROOT / "web" / "faberlive" / "index.html"
WEB_APP_JS = ROOT / "web" / "faberlive" / "app.js"
README_MD = ROOT / "README.md"
CREDITS_MD = ROOT / "CREDITS.MD"
CHANGELOG_MD = ROOT / "CHANGELOG.md"


def parse_semver(ver: str) -> tuple[int, int, int]:
    m = SEMVER_RE.match(ver.strip())
    if not m:
        raise ValueError(f"Invalid SemVer string: {ver!r} (expected MAJOR.MINOR.PATCH)")
    return int(m.group(1)), int(m.group(2)), int(m.group(3))


def detect_current_version() -> str:
    txt = FS_VERSION_H.read_text(encoding="utf-8")
    m = re.search(r'#define\s+FABERONLINE_VERSION_STRING\s+"(\d+\.\d+\.\d+)"', txt)
    if not m:
        raise RuntimeError(f"Cannot find FABERONLINE_VERSION_STRING in {FS_VERSION_H}")
    return m.group(1)


def _sub_required(text: str, pattern: str, repl: str, label: str, expected_min: int = 1) -> str:
    new_text, count = re.subn(pattern, repl, text)
    if count < expected_min:
        raise RuntimeError(f"Expected >= {expected_min} match(es) for {label}, got {count}")
    return new_text


def set_version(ver: str) -> None:
    maj, min_, pat = parse_semver(ver)

    # 1. port/fabersuite/fs_version.h
    t = FS_VERSION_H.read_text(encoding="utf-8")
    t = _sub_required(t, r'(#define\s+FABERONLINE_VERSION_STRING\s+")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "fs_version.h STRING")
    t = _sub_required(t, r'(#define\s+FABERONLINE_VERSION_MAJOR\s+)\d+', rf"\g<1>{maj}", "fs_version.h MAJOR")
    t = _sub_required(t, r'(#define\s+FABERONLINE_VERSION_MINOR\s+)\d+', rf"\g<1>{min_}", "fs_version.h MINOR")
    t = _sub_required(t, r'(#define\s+FABERONLINE_VERSION_PATCH\s+)\d+', rf"\g<1>{pat}", "fs_version.h PATCH")
    FS_VERSION_H.write_text(t, encoding="utf-8")

    # 2. port/faberlite/faber_lite_internal.h
    t = FL_INTERNAL_H.read_text(encoding="utf-8")
    t = _sub_required(t, r'(#define\s+FL_VERSION_STR\s+")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "faber_lite_internal.h FL_VERSION_STR")
    FL_INTERNAL_H.write_text(t, encoding="utf-8")

    # 3. port/fabersuite/fabersuite.rc
    t = FABERSUITE_RC.read_text(encoding="utf-8")
    t = _sub_required(t, r'(FILEVERSION\s+)\d+,\d+,\d+,\d+', rf"\g<1>{maj},{min_},{pat},0", "fabersuite.rc FILEVERSION")
    t = _sub_required(t, r'(PRODUCTVERSION\s+)\d+,\d+,\d+,\d+', rf"\g<1>{maj},{min_},{pat},0", "fabersuite.rc PRODUCTVERSION")
    t = _sub_required(t, r'(VALUE\s+"FileVersion",\s+")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "fabersuite.rc FileVersion")
    t = _sub_required(t, r'(VALUE\s+"ProductVersion",\s+")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "fabersuite.rc ProductVersion")
    FABERSUITE_RC.write_text(t, encoding="utf-8")

    # 4. port/fabersuite/fabersuite.manifest
    t = FABERSUITE_MANIFEST.read_text(encoding="utf-8")
    t = _sub_required(t, r'(<assemblyIdentity\s+version=")\d+\.\d+\.\d+\.\d+(")', rf"\g<1>{ver}.0\2", "fabersuite.manifest version")
    FABERSUITE_MANIFEST.write_text(t, encoding="utf-8")

    # 5. port/fabersuite/credits_manifest.json
    t = CREDITS_JSON.read_text(encoding="utf-8")
    t = _sub_required(t, r'("version"\s*:\s*")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "credits_manifest.json version")
    t = _sub_required(t, r'(FaberOnline\s*/\s*FaberSuite\s*\(v)\d+\.\d+\.\d+(\))', rf"\g<1>{ver}\2", "credits_manifest.json chain")
    CREDITS_JSON.write_text(t, encoding="utf-8")

    # 6. port/fabersuite/fs_updater.c (all User-Agent literals)
    t = FS_UPDATER_C.read_text(encoding="utf-8")
    t = _sub_required(t, r'FaberOnline/\d+\.\d+\.\d+', f"FaberOnline/{ver}", "fs_updater.c User-Agent", expected_min=5)
    FS_UPDATER_C.write_text(t, encoding="utf-8")

    # 7. web/faberlive/functions/api/lite-manifest.js
    t = LITE_MANIFEST_JS.read_text(encoding="utf-8")
    t = _sub_required(t, r'(cosmetics_version\s*:\s*")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "lite-manifest.js cosmetics_version")
    LITE_MANIFEST_JS.write_text(t, encoding="utf-8")

    # 8. README.md
    t = README_MD.read_text(encoding="utf-8")
    t = _sub_required(t, r'(# FaberOnline — v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "README.md title")
    t = _sub_required(t, r'(\*\*FaberOnline \(`v)\d+\.\d+\.\d+(`\)\*\*)', rf"\g<1>{ver}\2", "README.md intro Hub")
    t = _sub_required(t, r'(`FaberOnlineLite\.dll` \(`v)\d+\.\d+\.\d+(`\))', rf"\g<1>{ver}\2", "README.md intro Lite")
    README_MD.write_text(t, encoding="utf-8")

    # 9. CREDITS.MD
    t = CREDITS_MD.read_text(encoding="utf-8")
    t = _sub_required(t, r'(FaberSuite v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "CREDITS.MD header")
    t = _sub_required(t, r'(FaberOnline\s*/\s*FaberSuite\s*\(v)\d+\.\d+\.\d+(\))', rf"\g<1>{ver}\2", "CREDITS.MD table row")
    CREDITS_MD.write_text(t, encoding="utf-8")

    # 10. web/faberlive/index.html
    t = WEB_INDEX_HTML.read_text(encoding="utf-8")
    t = _sub_required(t, r'(styles\.css\?v=)\d+\.\d+\.\d+(?:-[A-Za-z0-9]+)?', rf"\g<1>{ver}", "index.html styles.css")
    t = _sub_required(t, r'(HALOSTATS\.CC &bull; v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "index.html brand-sub")
    t = _sub_required(t, r'(FaberOnline v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "index.html rail-dl-title")
    t = _sub_required(t, r'(FABERONLINE v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "index.html hero/kicker", expected_min=3)
    t = _sub_required(t, r'(UNSC Waypoint Command v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "index.html footer")
    t = _sub_required(t, r'(Releases v)\d+\.\d+\.\d+', rf"\g<1>{ver}", "index.html releases link")
    t = _sub_required(t, r'(app\.js\?v=)\d+\.\d+\.\d+(?:-[A-Za-z0-9]+)?', rf"\g<1>{ver}", "index.html app.js")
    WEB_INDEX_HTML.write_text(t, encoding="utf-8")

    # 11. web/faberlive/app.js
    t = WEB_APP_JS.read_text(encoding="utf-8")
    t = _sub_required(t, r'(const COSMETICS_CACHE_VER = ")\d+\.\d+\.\d+(?:-[A-Za-z0-9]+)?(")', rf"\g<1>{ver}\2", "app.js COSMETICS_CACHE_VER")
    t = _sub_required(t, r'(mcc_ranks_sheet\.png\?v=)\d+\.\d+\.\d+(?:-[A-Za-z0-9]+)?', rf"\g<1>{ver}", "app.js mcc_ranks_sheet")
    t = _sub_required(t, r'(h3_ranked_sheet\.png\?v=)\d+\.\d+\.\d+(?:-[A-Za-z0-9]+)?', rf"\g<1>{ver}", "app.js h3_ranked_sheet")
    t = _sub_required(t, r'(m\.hub_version \|\| ")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "app.js hub_version fallback")
    t = _sub_required(t, r'(m\.lite_dll_version \|\| ")\d+\.\d+\.\d+(")', rf"\g<1>{ver}\2", "app.js lite_dll_version fallback")
    WEB_APP_JS.write_text(t, encoding="utf-8")


def check_version(expected: str | None = None) -> list[str]:
    ver = expected or detect_current_version()
    maj, min_, pat = parse_semver(ver)
    mismatches: list[str] = []

    def _expect(path: Path, pattern: str, want: str, label: str, min_hits: int = 1) -> None:
        t = path.read_text(encoding="utf-8")
        found = re.findall(pattern, t)
        if len(found) < min_hits:
            mismatches.append(f"{path.relative_to(ROOT)} [{label}]: pattern not found (need >= {min_hits}, got {len(found)})")
            return
        for val in found:
            got = val if isinstance(val, str) else ",".join(val)
            if got != want:
                mismatches.append(f"{path.relative_to(ROOT)} [{label}]: got {got!r}, want {want!r}")

    _expect(FS_VERSION_H, r'#define\s+FABERONLINE_VERSION_STRING\s+"([^"]+)"', ver, "FABERONLINE_VERSION_STRING")
    _expect(FS_VERSION_H, r'#define\s+FABERONLINE_VERSION_MAJOR\s+(\d+)', str(maj), "FABERONLINE_VERSION_MAJOR")
    _expect(FS_VERSION_H, r'#define\s+FABERONLINE_VERSION_MINOR\s+(\d+)', str(min_), "FABERONLINE_VERSION_MINOR")
    _expect(FS_VERSION_H, r'#define\s+FABERONLINE_VERSION_PATCH\s+(\d+)', str(pat), "FABERONLINE_VERSION_PATCH")
    _expect(FL_INTERNAL_H, r'#define\s+FL_VERSION_STR\s+"([^"]+)"', ver, "FL_VERSION_STR")
    _expect(FABERSUITE_RC, r'FILEVERSION\s+(\d+,\d+,\d+,\d+)', f"{maj},{min_},{pat},0", "FILEVERSION")
    _expect(FABERSUITE_RC, r'PRODUCTVERSION\s+(\d+,\d+,\d+,\d+)', f"{maj},{min_},{pat},0", "PRODUCTVERSION")
    _expect(FABERSUITE_RC, r'VALUE\s+"FileVersion",\s+"([^"]+)"', ver, "FileVersion")
    _expect(FABERSUITE_RC, r'VALUE\s+"ProductVersion",\s+"([^"]+)"', ver, "ProductVersion")
    _expect(FABERSUITE_MANIFEST, r'<assemblyIdentity\s+version="([^"]+)"', f"{ver}.0", "assemblyIdentity.version")
    _expect(CREDITS_JSON, r'"version"\s*:\s*"([^"]+)"', ver, "version")
    _expect(CREDITS_JSON, r'FaberOnline\s*/\s*FaberSuite\s*\(v(\d+\.\d+\.\d+)\)', ver, "chain")
    _expect(FS_UPDATER_C, r'FaberOnline/(\d+\.\d+\.\d+)', ver, "User-Agent", min_hits=5)
    _expect(LITE_MANIFEST_JS, r'cosmetics_version\s*:\s*"([^"]+)"', ver, "cosmetics_version")
    _expect(README_MD, r'# FaberOnline — v(\d+\.\d+\.\d+)', ver, "title")
    _expect(README_MD, r'\*\*FaberOnline \(`v(\d+\.\d+\.\d+)`\)\*\*', ver, "intro Hub")
    _expect(README_MD, r'`FaberOnlineLite\.dll` \(`v(\d+\.\d+\.\d+)`\)', ver, "intro Lite")
    _expect(CREDITS_MD, r'FaberSuite v(\d+\.\d+\.\d+)', ver, "header")
    _expect(CREDITS_MD, r'FaberOnline\s*/\s*FaberSuite\s*\(v(\d+\.\d+\.\d+)\)', ver, "table row")
    _expect(WEB_INDEX_HTML, r'styles\.css\?v=([^"]+)', ver, "styles.css")
    _expect(WEB_INDEX_HTML, r'HALOSTATS\.CC &bull; v(\d+\.\d+\.\d+)', ver, "brand-sub")
    _expect(WEB_INDEX_HTML, r'FaberOnline v(\d+\.\d+\.\d+)', ver, "rail-dl-title")
    _expect(WEB_INDEX_HTML, r'FABERONLINE v(\d+\.\d+\.\d+)', ver, "hero/kicker", min_hits=3)
    _expect(WEB_INDEX_HTML, r'UNSC Waypoint Command v(\d+\.\d+\.\d+)', ver, "footer")
    _expect(WEB_INDEX_HTML, r'Releases v(\d+\.\d+\.\d+)', ver, "releases link")
    _expect(WEB_INDEX_HTML, r'app\.js\?v=([^"]+)', ver, "app.js")
    _expect(WEB_APP_JS, r'const COSMETICS_CACHE_VER = "([^"]+)"', ver, "COSMETICS_CACHE_VER")
    _expect(WEB_APP_JS, r'mcc_ranks_sheet\.png\?v=([^\'\)]+)', ver, "mcc_ranks_sheet")
    _expect(WEB_APP_JS, r'h3_ranked_sheet\.png\?v=([^\'\)]+)', ver, "h3_ranked_sheet")
    _expect(WEB_APP_JS, r'm\.hub_version \|\| "([^"]+)"', ver, "hub_version fallback")
    _expect(WEB_APP_JS, r'm\.lite_dll_version \|\| "([^"]+)"', ver, "lite_dll_version fallback")

    cl_txt = CHANGELOG_MD.read_text(encoding="utf-8")
    cl_hdr = f"## [{ver}] - FaberOnline v{ver}"
    if cl_hdr not in cl_txt:
        mismatches.append(f"{CHANGELOG_MD.relative_to(ROOT)} [entry]: missing {cl_hdr!r}")

    return mismatches


def main() -> int:
    ap = argparse.ArgumentParser(description="Synchronize or check FaberOnline SemVer 2.0.0 version strings.")
    group = ap.add_mutually_exclusive_group(required=True)
    group.add_argument("--set", dest="set_ver", help="Set exact version MAJOR.MINOR.PATCH")
    group.add_argument("--bump", choices=("major", "minor", "patch"), help="Increment version from fs_version.h")
    group.add_argument("--check", action="store_true", help="Verify all 12 version files match fs_version.h")
    args = ap.parse_args()

    if args.check:
        ver = detect_current_version()
        mismatches = check_version(ver)
        if mismatches:
            print(f"Version check FAILED (expected {ver}):", file=sys.stderr)
            for mm in mismatches:
                print(f"  - {mm}", file=sys.stderr)
            return 1
        print(f"Version check OK: all 12 files synchronized at {ver}")
        return 0

    if args.set_ver:
        parse_semver(args.set_ver)
        target = args.set_ver.strip()
    else:
        maj, min_, pat = parse_semver(detect_current_version())
        if args.bump == "major":
            target = f"{maj + 1}.0.0"
        elif args.bump == "minor":
            target = f"{maj}.{min_ + 1}.0"
        else:
            target = f"{maj}.{min_}.{pat + 1}"

    set_version(target)
    print(f"Updated 11 version files to {target}. Remember to add '## [{target}] - FaberOnline v{target}' to CHANGELOG.md.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
