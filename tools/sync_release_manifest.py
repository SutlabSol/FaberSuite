"""Compute portable Windows release SHA-256 digests and optionally sync lite-manifest.js."""

from __future__ import annotations

import argparse
import hashlib
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST_JS = ROOT / "web" / "faberlive" / "functions" / "api" / "lite-manifest.js"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest().lower()


def write_checksums(dist_dir: Path, build_dir: Path) -> dict[str, str]:
    sums: dict[str, str] = {}
    targets = [
        dist_dir / "FaberOnline-windows-release.zip",
        build_dir / "FaberOnlineLite.dll",
        build_dir / "FaberOnline.exe",
    ]
    lines: list[str] = []
    for p in targets:
        if p.is_file():
            dig = sha256_file(p)
            sums[p.name] = dig
            lines.append(f"{dig}  {p.name}")
    if lines:
        dist_dir.mkdir(parents=True, exist_ok=True)
        (dist_dir / "SHA256SUMS.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return sums


def update_manifest_block(text: str, var_name: str, version: str, tag: str, hub_sha: str, lite_sha: str) -> str:
    pattern = rf"(const\s+{var_name}\s*=\s*\{{)(.*?)(\}};)"
    m = re.search(pattern, text, re.DOTALL)
    if not m:
        raise ValueError(f"Could not find {var_name} in {MANIFEST_JS}")
    body = m.group(2)
    channel = "testing" if var_name == "TESTING_MANIFEST" else "stable"
    if channel == "stable":
        hub_url = "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnline-windows-release.zip"
        lite_url = "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnlineLite.dll"
    else:
        hub_url = f"https://github.com/SutlabSol/FaberSuite/releases/download/{tag}/FaberOnline-windows-release.zip"
        lite_url = f"https://github.com/SutlabSol/FaberSuite/releases/download/{tag}/FaberOnlineLite.dll"

    new_body = (
        f'\n  channel: "{channel}",\n'
        f'  hub_version: "{version}",\n'
        f'  hub_release_tag: "{tag}",\n'
        f'  hub_zip_url: "{hub_url}",\n'
        f'  hub_zip_sha256: "{hub_sha}",\n'
        f'  lite_dll_version: "{version}",\n'
        f'  lite_dll_url: "{lite_url}",\n'
        f'  lite_dll_sha256: "{lite_sha}"\n'
    )
    return text[:m.start(2)] + new_body + text[m.end(2):]


def main() -> int:
    ap = argparse.ArgumentParser(description="Write portable SHA256SUMS.txt and optionally sync lite-manifest.js")
    ap.add_argument("--dist", default="dist")
    ap.add_argument("--build", default="build/windows")
    ap.add_argument("--update-manifest", action="store_true")
    ap.add_argument("--channel", choices=("stable", "testing"), default="testing")
    ap.add_argument("--version", default="")
    ap.add_argument("--tag", default="")
    args = ap.parse_args()

    sums = write_checksums(ROOT / args.dist, ROOT / args.build)
    for name, dig in sums.items():
        print(f"{dig}  {name}")

    if args.update_manifest:
        if not args.version:
            ver_txt = (ROOT / "port" / "fabersuite" / "fs_version.h").read_text(encoding="utf-8")
            mv = re.search(r'#define\s+FABERONLINE_VERSION_STRING\s+"(\d+\.\d+\.\d+)"', ver_txt)
            if not mv:
                raise SystemExit("Cannot detect FABERONLINE_VERSION_STRING")
            args.version = mv.group(1)
        if not args.tag:
            args.tag = f"v{args.version}-testing" if args.channel == "testing" else f"v{args.version}"
        var_name = "TESTING_MANIFEST" if args.channel == "testing" else "STABLE_MANIFEST"
        txt = MANIFEST_JS.read_text(encoding="utf-8")
        txt = update_manifest_block(
            txt,
            var_name,
            args.version,
            args.tag,
            sums.get("FaberOnline-windows-release.zip", ""),
            sums.get("FaberOnlineLite.dll", ""),
        )
        MANIFEST_JS.write_text(txt, encoding="utf-8")
        print(f"Updated {MANIFEST_JS.relative_to(ROOT)} ({var_name}: {args.version} / {args.tag})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
