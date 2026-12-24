#!/usr/bin/env python3
"""Configure, build, and stage the sister FaberOnline subproject (stubbs)."""

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD_WIN = ROOT / "build" / "windows"
BUILD_WORK = ROOT / "build" / "windows_work"


def ensure_llvm_in_path() -> dict:
    env = os.environ.copy()
    llvm_bin = r"C:\Program Files\LLVM\bin"
    if os.path.isdir(llvm_bin) and llvm_bin.lower() not in env.get("PATH", "").lower():
        env["PATH"] = llvm_bin + os.pathsep + env.get("PATH", "")
    return env


def sync_third_party_cache(sub_root: Path) -> None:
    src_sdl = BUILD_WORK / "third_party" / "SDL3-3.4.16"
    if not src_sdl.is_dir():
        src_sdl = BUILD_WIN / "third_party" / "SDL3-3.4.16"
    dst_tp = sub_root / "build" / "windows" / "third_party"
    dst_sdl = dst_tp / "SDL3-3.4.16"
    if src_sdl.is_dir() and not (dst_sdl / "lib" / "x86" / "SDL3.lib").is_file():
        dst_tp.mkdir(parents=True, exist_ok=True)
        if dst_sdl.exists():
            shutil.rmtree(dst_sdl, ignore_errors=True)
        shutil.copytree(src_sdl, dst_sdl)


def stage_stubbs(sub_root: Path) -> None:
    sub_build = sub_root / "build" / "windows"
    dst = BUILD_WIN / "Suite" / "Stubbs"
    dst.mkdir(parents=True, exist_ok=True)
    exe = sub_build / "Stubbs.exe"
    if exe.is_file():
        shutil.move(str(exe), str(dst / "Stubbs.exe"))
    for fname in ("SDL3.dll", "brokers.txt", "masters.txt"):
        s = sub_build / fname
        if s.is_file():
            shutil.copy2(s, dst / fname)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=("stubbs",))
    parser.add_argument("--release", action="store_true", default=True)
    parser.add_argument("--debug", action="store_true")
    parser.add_argument("--lto", default="off")
    args = parser.parse_args()

    sub_root = ROOT / "suite_src" / args.target
    if not sub_root.is_dir():
        sys.exit(f"missing subproject directory: {sub_root}")

    env = ensure_llvm_in_path()
    sync_third_party_cache(sub_root)

    cfg_cmd = [sys.executable, "configure.py", "--portable", "--pgo=off", f"--lto={args.lto}"]
    if args.release and not args.debug:
        cfg_cmd.append("--release")
    print("+", " ".join(cfg_cmd), f"(in {sub_root})", flush=True)
    subprocess.run(cfg_cmd, cwd=sub_root, env=env, check=True)

    print("+", "ninja windows", f"(in {sub_root})", flush=True)
    subprocess.run(["ninja", "windows"], cwd=sub_root, env=env, check=True)

    stage_stubbs(sub_root)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
