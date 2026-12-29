"""Ninja rules for the native Windows build (``ninja windows``).

Like the Linux build (tools/linux_build.py), it compiles the game sources
with clang for 32-bit x86 Windows (i686-pc-windows-msvc), adds the platform layer shared with
Linux (``port/linux/src``) and the Windows parts in ``port/windows``, and
links ``build/windows/Suite/FaberCore/FaberCore.exe`` (and the FaberOnline hub,
``build/windows/FaberOnline.exe``) with lld. It is generated when
configure.py runs on Windows, or with configure.py --windows-cross, which
cross-compiles it from Linux (tools/windows_cross_build.py) against the
MSVC toolchain of --windows-vctools-dir and --windows-sdk-dir. See
port/windows/README.md for the design.
"""

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path
from typing import Any, Dict, List, Optional

from .linux_build import (EXPAT_SOURCES as LINUX_EXPAT_SOURCES, GAME_BASE_FLAGS, MBEDTLS_DIR,
                          MINIUPNPC_DIR, MONOCYPHER_DIR, MONOCYPHER_SOURCES, OPTIMISATION, OPUS_DIR,
                          PLATFORM_WARNING_FLAGS, THIRD_PARTY_INCLUDES, TOML_DIR, XDK_INCLUDE,
                          ZLIB_DEFINES, ZLIB_DIR, ZLIB_SOURCES, _default_faber_build_number,
                          common_third_party_objects, compile_launcher, configuration_defines,
                          game_defines_and_includes, game_sources, march_flag, mbedtls_sources,
                          miniupnpc_sources, opus_cflags, opus_sources, quote_path, updater_defines,
                          xdk_headers)
from .embed_assets import hud_assets_build, hud_configure_inputs, server_ui_build
from .ninja_syntax import Writer
from .server_ui_embed import inputs as server_ui_configure_inputs
from . import talking_timer_pack
from .windows_cross_build import cross_toolchain_prefix

LINUX_DIR = Path("port/linux")
PORT_DIR = Path("port/windows")
SHARED_FORGE_DIR = Path("port/shared_forge")
ZSTD_DIR = Path("port/third_party/zstd")
PORT_CONFIG = PORT_DIR / "port.json"
FABERSUITE_DIR = Path("port/fabersuite")
BUILD = Path("build/windows")
WORK = Path("build/windows_work")

# (as tools/android_build.py's SDL_TAG and tools/linux_sysroot.py's SDL_VERSION)
SDL_VERSION = "3.4.16"
SDL_URL = (
    f"https://github.com/libsdl-org/SDL/releases/download/release-{SDL_VERSION}/"
    f"SDL3-devel-{SDL_VERSION}-VC.zip"
)
# (its SHA-256 when it was pinned: the DLL ships in the builds)
SDL_SHA256 = "1a784cb2a5c64d56fe7a62090fe9d242d9865f235e4ea9678f1a6ba4e693e7de"
THIRD_PARTY = WORK / "third_party"
SDL_DIR = THIRD_PARTY / f"SDL3-{SDL_VERSION}"
WEBVIEW2_VERSION = "1.0.4370.26"
WEBVIEW2_URL = (
    f"https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/{WEBVIEW2_VERSION}/"
    f"microsoft.web.webview2.{WEBVIEW2_VERSION}.nupkg"
)
WEBVIEW2_SHA256 = "1c0dacac84b70109b3fd42f90c53a0ba942abc3a87590d7a4e0ccd86e4a06cf4"
WEBVIEW2_DIR = THIRD_PARTY / f"WebView2-{WEBVIEW2_VERSION}"
RMLUI_VERSION = "6.1"
RMLUI_URL = f"https://github.com/mikke89/RmlUi/archive/refs/tags/{RMLUI_VERSION}.zip"
RMLUI_SHA256 = "4e3561190cf7e6867388d5c89e15604f4f7bd83e112316ac0832a6a2d061eace"
RMLUI_DIR = THIRD_PARTY / f"RmlUi-{RMLUI_VERSION}"
RMLUI_BRIDGE_DIR = FABERSUITE_DIR / "rmlui_bridge"

# Expat adds rand_s entropy on Windows.
EXPAT_SOURCES = (*LINUX_EXPAT_SOURCES, "random_rand_s.c")

# Flags shared by every unit. The Microsoft target gives the game the ABI it
# was written against natively: 16-bit wchar_t, MSVC structure layout,
# __declspec, calling conventions and COMDAT inline functions.
#  - 32-bit time_t, as in the Xbox's C runtime (the same on both sides of the
#    platform layer, which share struct timespec),
#  - tentative definitions shared between units (-fcommon),
#  - no optimisations that assume the absence of MSVC-tolerated UB,
#  - EBP frames (MSVC /Oy-): get_return_eip and the stack walker follow the
#    frame chain.

WINDOWS_ABI_FLAGS = [
    "--target=i686-pc-windows-msvc",
    "-fms-extensions",
    "-fcommon",
    "-fno-strict-aliasing",
    "-fwrapv",
    "-fno-delete-null-pointer-checks",
    "-fno-omit-frame-pointer",
    # the same floating point results on every port (every machine in a
    # system link game simulates it from the same inputs): no
    # fused multiply-adds (port/include/halo_math.h)
    "-ffp-contract=off",
    OPTIMISATION,
    "-g",
    "-gcodeview",
    "-D_USE_32BIT_TIME_T",
    "-D_CRT_SECURE_NO_WARNINGS",
    "-D_CRT_NONSTDC_NO_WARNINGS",
    "-D_WINSOCK_DEPRECATED_NO_WARNINGS",
    # the MSVC 7 signatures the game uses: swprintf without a buffer size,
    # two-argument wcstok
    "-D_CRT_NON_CONFORMING_SWPRINTFS",
    "-D_CRT_NON_CONFORMING_WCSTOK",
]

GAME_FLAGS = list(GAME_BASE_FLAGS)

PLATFORM_FLAGS = [
    "-std=gnu11",
    "-DHALO_LINUX_PLATFORM_LAYER",
    "-DXML_STATIC",
    *PLATFORM_WARNING_FLAGS,
    "-Wno-microsoft-enum-forward-reference",
    "-Wno-language-extension-token",
]

# port/windows/src/win32_*.c talk to Windows only: they see the Windows SDK
# instead of the Xbox SDK (the two define the same names differently).
WIN32_FLAGS = [
    "-std=gnu11",
    "-DWIN32_LEAN_AND_MEAN",
    "-DNOMINMAX",
    "-D_WIN32_WINNT=0x0A00",
    "-Wall",
]


def _load_config() -> Dict[str, Any]:
    with open(PORT_CONFIG, "r", encoding="utf-8") as f:
        return json.load(f)


def windows_configure_inputs() -> List[Path]:
    """Files whose change must re-run configure.py."""
    return [
        Path(__file__),
        Path(__file__).with_name("windows_cross_build.py"),
        PORT_CONFIG,
        # (copied into build/windows by windows_resources)
        PORT_DIR / "halo.rc",
        PORT_DIR / "src",
        FABERSUITE_DIR / "fs_version.h",
        RMLUI_BRIDGE_DIR,
        SHARED_FORGE_DIR,
        LINUX_DIR / "src",
        LINUX_DIR / "game",
        *hud_configure_inputs(),
        *server_ui_configure_inputs(),
    ]


def fetch_sdl() -> None:
    """Downloads SDL3's Visual C++ development package (headers, import
    library and DLL) once."""
    if (SDL_DIR / "lib" / "x86" / "SDL3.lib").is_file():
        return
    THIRD_PARTY.mkdir(parents=True, exist_ok=True)
    archive = THIRD_PARTY / f"SDL3-devel-{SDL_VERSION}-VC.zip"
    print(f"Downloading {SDL_URL}")
    with urllib.request.urlopen(SDL_URL) as response, open(archive, "wb") as f:
        shutil.copyfileobj(response, f)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != SDL_SHA256:
        archive.unlink()
        raise SystemExit(f"{SDL_URL}: SHA-256 {digest}, not the pinned {SDL_SHA256}")
    with zipfile.ZipFile(archive) as z:
        z.extractall(THIRD_PARTY)
    archive.unlink()


def fetch_webview2() -> None:
    """Downloads Microsoft Edge WebView2 SDK (WebView2.h + x86 WebView2Loader.dll + LICENSE) once."""
    needed = (
        "LICENSE.txt",
        "build/native/include/WebView2.h",
        "build/native/x86/WebView2Loader.dll",
    )
    if all((WEBVIEW2_DIR / p).is_file() for p in needed):
        return
    THIRD_PARTY.mkdir(parents=True, exist_ok=True)
    archive = THIRD_PARTY / f"Microsoft.Web.WebView2.{WEBVIEW2_VERSION}.nupkg"
    print(f"Downloading {WEBVIEW2_URL}")
    with urllib.request.urlopen(WEBVIEW2_URL) as response, open(archive, "wb") as f:
        shutil.copyfileobj(response, f)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != WEBVIEW2_SHA256:
        archive.unlink()
        raise SystemExit(f"{WEBVIEW2_URL}: SHA-256 {digest}, not the pinned {WEBVIEW2_SHA256}")
    WEBVIEW2_DIR.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive) as z:
        for member in needed:
            target = WEBVIEW2_DIR / member
            target.parent.mkdir(parents=True, exist_ok=True)
            with z.open(member) as src, open(target, "wb") as dst:
                shutil.copyfileobj(src, dst)
    archive.unlink()


def fetch_rmlui() -> None:
    """Downloads RmlUi 6.1 (MIT) HTML/CSS UI middleware source once."""
    if (RMLUI_DIR / "Include" / "RmlUi" / "Core.h").is_file():
        return
    THIRD_PARTY.mkdir(parents=True, exist_ok=True)
    archive = THIRD_PARTY / f"RmlUi-{RMLUI_VERSION}.zip"
    print(f"Downloading {RMLUI_URL}")
    with urllib.request.urlopen(RMLUI_URL) as response, open(archive, "wb") as f:
        shutil.copyfileobj(response, f)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != RMLUI_SHA256:
        archive.unlink()
        raise SystemExit(f"{RMLUI_URL}: SHA-256 {digest}, not the pinned {RMLUI_SHA256}")
    with zipfile.ZipFile(archive) as z:
        z.extractall(THIRD_PARTY)
    archive.unlink()


# The runtime of instrumented builds (-fprofile-generate), which LLVM for
# Windows ships only for x86-64: its C sources, from the LLVM release of the
# compiler that uses them, built for the 32-bit game.
PROFILE_RUNTIME_SOURCES = [
    "InstrProfiling.c", "InstrProfilingBuffer.c", "InstrProfilingFile.c", "InstrProfilingInternal.c",
    "InstrProfilingMerge.c", "InstrProfilingMergeFile.c", "InstrProfilingNameVar.c",
    "InstrProfilingPlatformWindows.c", "InstrProfilingUtil.c", "InstrProfilingValue.c",
    "InstrProfilingVersionVar.c", "InstrProfilingWriter.c", "WindowsMMap.c",
]
PROFILE_RUNTIME_HEADERS = [
    "lib/profile/InstrProfiling.h", "lib/profile/InstrProfilingInternal.h", "lib/profile/InstrProfilingPort.h",
    "lib/profile/InstrProfilingUtil.h", "lib/profile/WindowsMMap.h", "include/profile/InstrProfData.inc",
    "include/profile/instr_prof_interface.h", "include/profile/MIBEntryDef.inc", "include/profile/MemProfData.inc",
]


def windows_resources() -> Path:
    """port/windows/halo.rc with FaberOnline's SemVer from fs_version.h
    and build number written into build/windows_work (llvm-rc runs with /no-preprocess)."""
    number = os.environ.get("HALO_BUILD_NUMBER", "") or _default_faber_build_number()
    if not number.isdigit():
        number = _default_faber_build_number()
    major, minor, patch, version = "3", "0", "1", "3.0.1"
    hdr = FABERSUITE_DIR / "fs_version.h"
    if hdr.is_file():
        m = re.search(r'#define\s+FABERONLINE_VERSION_STRING\s+"(\d+)\.(\d+)\.(\d+)"',
                      hdr.read_text(encoding="utf-8", errors="ignore"))
        if m:
            major, minor, patch = m.group(1), m.group(2), m.group(3)
            version = f"{major}.{minor}.{patch}"
    text = (PORT_DIR / "halo.rc").read_text(encoding="utf-8")
    for placeholder, value in (
        ("@FABER_MAJOR@", major),
        ("@FABER_MINOR@", minor),
        ("@FABER_PATCH@", patch),
        ("@FABER_VERSION@", version),
        ("@BUILD_NUMBER@", number),
    ):
        text = text.replace(placeholder, value)
    path = WORK / "halo.rc"
    if not path.is_file() or path.read_text(encoding="utf-8") != text:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return path


def windows_rc(cc: str) -> str:
    """LLVM's resource compiler of the clang named cc: beside it, where cc is
    a path, else the one on the PATH"""
    path = Path(cc)
    if path.parent == Path("."):
        return "llvm-rc"
    return str(path.with_name("llvm-rc" + path.suffix))


def clang_release(cc: str) -> Optional[str]:
    """the release (22.1.0) of the clang named cc, or None"""
    try:
        output = subprocess.run([cc, "--version"], capture_output=True, text=True, check=False).stdout
    except OSError:
        return None
    match = re.search(r"clang version (\d+\.\d+\.\d+)", output)
    return match.group(1) if match else None


def fetch_profile_runtime(release: str) -> Path:
    """Downloads compiler-rt's profile runtime sources for this release once;
    returns their directory (with lib/profile and include/profile)."""
    root = THIRD_PARTY / f"compiler-rt-profile-{release}"
    files = [f"lib/profile/{name}" for name in PROFILE_RUNTIME_SOURCES] + PROFILE_RUNTIME_HEADERS
    for name in files:
        target = root / name
        if target.is_file():
            continue
        url = f"https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-{release}/compiler-rt/{name}"
        print(f"Downloading {url}")
        target.parent.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(url) as response:
            data = response.read()
        target.write_bytes(data)
    return root


# a C __inline function with external linkage, defined in a .c file
EXPORTED_INLINE = re.compile(
    r"^(?!\s*static\b)[^;{}()\n]*\b(?:__inline|_inline|__forceinline)\b[^;{}()]*?"
    r"\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*\{",
    re.M,
)
COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)


def inline_export_wrapper(source: Path) -> Path:
    """MSVC emits a C __inline function with external linkage wherever a
    call to it is not inlined, and other units may call it through a
    prototype; clang can inline every call in the defining unit, leaving no
    copy. A unit that defines such a function is compiled through a
    generated wrapper that includes it and takes the functions' addresses,
    which makes clang emit them (as COMDATs). Returns the file to compile."""
    if source.suffix != ".c" or not str(source).replace(os.sep, "/").startswith("source/"):
        return source
    names = EXPORTED_INLINE.findall(COMMENT.sub("", source.read_text(encoding="utf-8", errors="replace")))
    if not names:
        return source
    wrapper = WORK / "inline_exports" / source
    text = (
        "/* generated by tools/windows_build.py: see inline_export_wrapper */\n"
        f'#include "{source.resolve().as_posix()}"\n'
        "static void *const halo_windows_inline_exports[] __attribute__((used)) = {\n"
        + "".join(f"\t(void *){name},\n" for name in names)
        + "};\n"
    )
    wrapper.parent.mkdir(parents=True, exist_ok=True)
    if not wrapper.is_file() or wrapper.read_text(encoding="utf-8") != text:
        wrapper.write_text(text, encoding="utf-8")
    return wrapper


def generate_windows_build(n: Writer, sln: Any) -> None:
    if (sys.platform != "win32" and not getattr(sln, "windows_cross", False)) or not PORT_CONFIG.is_file():
        return
    try:
        fetch_sdl()
        fetch_webview2()
        fetch_rmlui()
    except OSError as error:
        print(f"Windows build disabled: cannot fetch SDK dependencies ({error})", file=sys.stderr)
        return
    linux_config: Dict[str, Any] = json.loads((LINUX_DIR / "port.json").read_text(encoding="utf-8"))
    config = _load_config()

    tags_header = WORK / "halo_msvc_tags.h"
    webview2_lic = BUILD / "Documentation" / "WebView2-LICENSE.txt"
    cc = getattr(sln, "windows_cc", None) or "clang"
    prefix_header = PORT_DIR / "include" / "halo_windows_prefix.h"
    crt_include = PORT_DIR / "include" / "crt"
    posix_include = PORT_DIR / "include" / "posix"

    # setup cross compilation if we're not on Windows
    cross_prefix = cross_toolchain_prefix(sln) if sys.platform != "win32" else ""

    n.comment("Native Windows build (ninja windows)")
    n.variable("windows_cc", cc)
    # MSVC gives struct tags first named in a prototype file scope; clang
    # does not (the Linux build's generator also writes these declarations)
    n.rule(
        name="windows_msvc_tags",
        command="$python tools/linux_msvc_semantics.py --output $out --tags source",
        description="WINDOWS MSVC TAGS $out",
        restat=True,
    )
    game_headers = sorted(p for p in Path("source").rglob("*") if p.suffix in (".c", ".h"))
    n.build(outputs=tags_header, rule="windows_msvc_tags",
            implicit=[Path("tools/linux_msvc_semantics.py"), *game_headers])
    n.rule(
        name="windows_cc",
        command=f"{cross_prefix}{compile_launcher(sln)}$windows_cc -MMD -MF $out.d $cflags -c $in -o $out",
        description="WINDOWS CC $out",
        depfile="$out.d",
        deps="gcc",
    )
    cxx = cc[:-5] + "clang++" if cc.endswith("clang") else "clang++"
    n.variable("windows_cxx", cxx)
    n.rule(
        name="windows_cxx",
        command=f"{cross_prefix}{compile_launcher(sln)}$windows_cxx -MMD -MF $out.d $cxxflags -c $in -o $out",
        description="WINDOWS CXX $out",
        depfile="$out.d",
        deps="gcc",
    )
    # ninja quotes the response file's paths for the shell that runs the
    # rule: Windows quoting on Windows, POSIX quoting elsewhere
    rsp_quoting = "windows" if sys.platform == "win32" else "posix"
    n.rule(
        name="windows_link",
        command=f"{cross_prefix}$windows_cc $ldflags -o $out --rsp-quoting={rsp_quoting} @$rsp $libs",
        description="WINDOWS LINK $out",
        rspfile="$rsp",
        rspfile_content="$in_newline",
    )
    n.rule(
        name="windows_link_cxx",
        command=f"{cross_prefix}$windows_cxx $ldflags -o $out --rsp-quoting={rsp_quoting} @$rsp $libs",
        description="WINDOWS LINK CXX $out",
        rspfile="$rsp",
        rspfile_content="$in_newline",
    )
    # the executable's resources (port/windows/halo.rc: its icon and version
    # information, with the build's number written in: windows_resources),
    # compiled by LLVM's resource compiler, beside the clang that builds the
    # game; the icon is found through /I, as the copy is in build/windows
    n.variable("windows_rc", windows_rc(cc))
    n.rule(
        name="windows_rc",
        command=f"$windows_rc /no-preprocess /I {quote_path(PORT_DIR)} /FO $out $in",
        description="WINDOWS RC $out",
    )
    resources = WORK / "halo.res"
    n.build(outputs=resources, rule="windows_rc", inputs=windows_resources(),
            implicit=[PORT_DIR / "opence-icon.ico"])
    n.rule(
        name="windows_copy",
        command="$python -c \"import pathlib,shutil,sys; pathlib.Path(sys.argv[2]).parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(sys.argv[1], sys.argv[2])\" $in $out",
        description="WINDOWS COPY $out",
    )

    # the high-res HUD's textures (port/assets/hud; port/linux/src/hud_hires.c)
    embedded_assets = (
        hud_assets_build(n, "windows", WORK / "generated" / "hud_hires_assets.c")
        + server_ui_build(n, "windows", WORK / "generated" / "server_ui_assets.c")
    )

    # (a debug build checks its stack frames (/GS), and stops at the first
    # one overrun, as at the first failed assertion; a release build does
    # not, so that an overrun nobody has met cannot end a game)
    abi = " ".join(WINDOWS_ABI_FLAGS + [march_flag(sln)] + configuration_defines(sln)
                   + ([] if getattr(sln, "port_release", False) else ["-fstack-protector-strong"]))
    sdl_include = SDL_DIR / "include"
    libs = " ".join(
        [quote_path(SDL_DIR / "lib" / "x86" / "SDL3.lib"), "-ldelayimp"]
        + [f"-l{lib}" for lib in config.get("libraries", [])]
    )
    base_ldflags = [
        "--target=i686-pc-windows-msvc",
        "-fuse-ld=lld",
        "-g",
        # Reserve the MCC tag window before SDL's ASLR placement, and let
        # windows_startup() (win32_posix.c) register <exe_dir>\Faber_data via
        # SetDllDirectoryA before SDL3.dll is resolved.
        "-Wl,/DELAYLOAD:SDL3.dll",
        "-ldelayimp",
        # the Xbox memory window is at 0x80000000, in the upper half of the
        # 32-bit address space
        "-Wl,/LARGEADDRESSAWARE",
        "-Wl,/STACK:0x800000",
    ]
    if getattr(sln, "port_release", False):
        # no console window (the port's log goes to halo.log instead,
        # win32_posix.c): under Wine (Proton, gamescope) the console window
        # can hide the game's window
        base_ldflags += ["-Wl,/SUBSYSTEM:WINDOWS", "-Wl,/ENTRY:mainCRTStartup"]
    else:
        base_ldflags += ["-Wl,/SUBSYSTEM:CONSOLE"]

    def emit(obj_dir: Path, output: Path, extra_cflags: List[str], extra_ldflags: List[str],
             extra_objects: List[Path], implicit_inputs: List[Path]) -> None:
        """the objects and the executable, with the given extra flags"""
        extra = " ".join(extra_cflags)
        objects: List[Path] = []

        def add_object(source: Path, cflags: str) -> None:
            obj = obj_dir / source.with_suffix(".o")
            objects.append(obj)
            compiled = inline_export_wrapper(source)
            n.build(
                outputs=obj,
                rule="windows_cc",
                inputs=compiled,
                implicit=[*xdk_headers(), prefix_header, tags_header, source, *implicit_inputs],
                variables={"cflags": f"{cflags} {extra}"},
            )

        game_cflags = " ".join([
            abi,
            " ".join(GAME_FLAGS),
            "-DHALO_FABER_NO_FORGE",
            f"-include {prefix_header}",
            f"-include {tags_header}",
            f"-I{crt_include}",
            f"-I{PORT_DIR / 'include'}",
            f"-iquote {LINUX_DIR / 'include'}",
            f"-iquote {Path(linux_config['game_sources'])}",
            game_defines_and_includes(linux_config),
            f"-I{XDK_INCLUDE}",
        ])
        forge_net_override = LINUX_DIR / "include" / "faber_net_override.h"
        for source in game_sources(linux_config):
            # The halt screen and version command identify this native build.
            flags = game_cflags
            src_posix = source.as_posix()
            if src_posix == "source/main/main.c":
                flags += " " + updater_defines(getattr(sln, "port_release", False))
            if src_posix in ("source/cseries/cseries.c", "source/cseries/cseries_windows.c"):
                flags += " -DHALO_RELEASE"
            if src_posix in (
                "source/networking/network_server_message_handler.c",
                "source/networking/network_client_manager.c",
            ):
                flags += f" -include {forge_net_override}"
            add_object(source, flags)
        port_game_cflags = f"{game_cflags} -idirafter {posix_include}"
        msvc_comdat_source: Optional[Path] = None
        for source in sorted(Path(linux_config["game_sources"]).glob("*.c")):
            if source.name == "msvc_comdat.c":
                msvc_comdat_source = source
                continue
            flags = port_game_cflags
            if source.name == "menu_functions.c":
                flags += f" -include {forge_net_override}"
            add_object(source, flags)

        linux_platform = Path(linux_config["platform_sources"])
        platform_cflags = " ".join([
            abi,
            " ".join(PLATFORM_FLAGS),
            f"-include {prefix_header}",
            f"-I{posix_include}",
            f"-I{crt_include}",
            f"-I{linux_platform}",
            f"-I{PORT_DIR / 'include'}",
            *THIRD_PARTY_INCLUDES,
            # halo_linux_winsock_names.h, but not the Linux build's C runtime
            # wrappers next to it
            f"-iquote {LINUX_DIR / 'include'}",
            "-Isource -Isource/cseries",
            f"-I{quote_path(sdl_include)}",
            f"-I{XDK_INCLUDE}",
        ])
        webview2_include = WEBVIEW2_DIR / "build" / "native" / "include"
        win32_cflags = " ".join([
            abi,
            " ".join(WIN32_FLAGS),
            f"-I{posix_include}",
            f"-I{linux_platform}",
            f"-I{quote_path(sdl_include)}",
            f"-I{quote_path(webview2_include)}",
        ])
        replaced = set(config.get("replaced_platform_sources", []))
        mbedtls_include = f"-I{MBEDTLS_DIR / 'include'}"
        for source in sorted(linux_platform.glob("*.c")):
            if source.name in replaced:
                continue
            if source.name in ("posix_mcc_preview.c", "posix_mcc_share.c"):
                add_object(source, win32_cflags)
            elif source.name == "posix_dtls.c":
                # (Mbed TLS sees the Windows SDK, as the win32_*.c do)
                add_object(source, f"{win32_cflags} {mbedtls_include}")
            elif source.name in ("updater.c", "server_mode.c"):
                add_object(source, f"{platform_cflags} {updater_defines(getattr(sln, 'port_release', False))}")
            elif source.name == "p2p_lobby.c":
                add_object(source, f"{platform_cflags} -include {forge_net_override}")
            else:
                add_object(source, platform_cflags)
        miniupnpc_include = f"-I{MINIUPNPC_DIR / 'include'} -DMINIUPNP_STATICLIB"
        for source in sorted((PORT_DIR / "src").glob("*.c")):
            if source.name == "win32_upnp.c":
                add_object(source, f"{win32_cflags} {miniupnpc_include}")
            elif source.name == "win32_crash.c":
                # the build's number and configuration name its crash reports
                add_object(source, f"{win32_cflags} {updater_defines(getattr(sln, 'port_release', False))}")
            else:
                add_object(source, win32_cflags if source.name.startswith("win32_") else platform_cflags)
        # internet play's UPnP (port/third_party/miniupnpc), on Winsock, as
        # its own build has it
        for source in miniupnpc_sources():
            add_object(source, " ".join([abi, *WIN32_FLAGS, miniupnpc_include, f"-I{MINIUPNPC_DIR / 'src'}",
                                         "-D_CRT_SECURE_NO_WARNINGS", "-D_WINSOCK_DEPRECATED_NO_WARNINGS", "-w"]))
        for source in embedded_assets:
            add_object(source, platform_cflags)
        # internet play's DTLS with browsers (port/third_party/mbedtls;
        # posix_dtls.c), on the Windows SDK (its entropy is BCryptGenRandom)
        for source in mbedtls_sources():
            add_object(source, " ".join([abi, *WIN32_FLAGS, mbedtls_include, f"-I{MBEDTLS_DIR / 'library'}",
                                         "-D_CRT_SECURE_NO_WARNINGS", "-w"]))
        for source, cflags in common_third_party_objects(abi, EXPAT_SOURCES):
            add_object(source, cflags)
        # Windows COFF weak inline fallbacks must link after every COMDAT
        # producer so lld-link -flto=full lets linkonce_odr copies override them.
        if msvc_comdat_source is not None:
            add_object(msvc_comdat_source, port_game_cflags)

        n.build(
            outputs=output,
            rule="windows_link",
            inputs=objects + extra_objects + [resources],
            variables={
                "ldflags": " ".join(base_ldflags + extra_ldflags),
                "libs": libs,
                "rsp": str(WORK / f"{output.name}.rsp"),
            },
        )

    timer = talking_timer_pack.build(n, "windows", WORK)
    n.build(outputs=webview2_lic, rule="windows_copy", inputs=WEBVIEW2_DIR / "LICENSE.txt")

    # Lean Forge-free FaberCore.exe (Original Xbox + Halo SPV3 inside FaberOnline)
    suite_core_dir = BUILD / "Suite" / "FaberCore"
    suite_core_dir.mkdir(parents=True, exist_ok=True)
    suite_core_exe = suite_core_dir / "FaberCore.exe"
    core_sdl_dll = suite_core_dir / "SDL3.dll"
    core_wv2_dll = suite_core_dir / "WebView2Loader.dll"
    core_brokers = suite_core_dir / "brokers.txt"
    core_masters = suite_core_dir / "masters.txt"
    core_timer = suite_core_dir / "talking-timer.bin"
    core_ldflags = [
        f"-Wl,/PDB:{(WORK / 'FaberCore.pdb').as_posix()}",
        f"-Wl,/IMPLIB:{(WORK / 'FaberCore.lib').as_posix()}",
    ]
    emit(WORK / "core_obj", suite_core_exe, [], core_ldflags, [], [])
    n.build(outputs=core_sdl_dll, rule="windows_copy", inputs=SDL_DIR / "lib" / "x86" / "SDL3.dll")
    n.build(outputs=core_wv2_dll, rule="windows_copy", inputs=WEBVIEW2_DIR / "build" / "native" / "x86" / "WebView2Loader.dll")
    n.build(outputs=core_brokers, rule="windows_copy", inputs=Path("port/assets/network/brokers.txt"))
    n.build(outputs=core_masters, rule="windows_copy", inputs=Path("port/assets/network/masters.txt"))
    n.build(outputs=core_timer, rule="windows_copy", inputs=timer)
    n.build(outputs="fabercore_windows", rule="phony",
            inputs=[suite_core_exe, core_sdl_dll, core_wv2_dll, core_brokers, core_masters, core_timer])

    n.rule(
        name="suite_subproject_stubbs",
        command="$python tools/build_suite_subproject.py stubbs",
        description="SUITE BUILD Stubbs.exe + stage Suite/Stubbs/",
        pool="console",
    )
    n.build(outputs=BUILD / "Suite" / "Stubbs" / "Stubbs.exe", rule="suite_subproject_stubbs", order_only=[core_sdl_dll])
    n.build(outputs="stubbs_windows", rule="phony", inputs=[BUILD / "Suite" / "Stubbs" / "Stubbs.exe"])

    # Centralized FaberOnlineLite.dll (owned by FaberOnline, loaded by standalone branch-offs)
    lite_obj_dir = WORK / "faberlite_obj"
    lite_cflags = " ".join([
        abi,
        "-std=gnu11",
        "-DWIN32_LEAN_AND_MEAN",
        "-DNOMINMAX",
        "-D_WIN32_WINNT=0x0A00",
        "-D_CRT_SECURE_NO_WARNINGS",
        f"-I{posix_include}",
        f"-I{LINUX_DIR / 'src'}",
        f"-I{MONOCYPHER_DIR}",
        "-Iport/faberlite_sdk",
        "-Wall", "-Wextra", "-Wno-unused-parameter",
    ])
    lite_third_cflags = " ".join([abi, "-D_CRT_SECURE_NO_WARNINGS", f"-I{MONOCYPHER_DIR}", "-w"])
    lite_objs: List[Path] = []
    for src in sorted(Path("port/faberlite").glob("*.c")):
        o = lite_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src,
                implicit=[Path("port/faberlite_sdk/faber_lite_loader.h"), *sorted(Path("port/faberlite").glob("*.h"))],
                variables={"cflags": lite_cflags})
        lite_objs.append(o)
    for src in (LINUX_DIR / "src" / "sha256.c", *(MONOCYPHER_DIR / m for m in MONOCYPHER_SOURCES)):
        o = lite_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": lite_third_cflags})
        lite_objs.append(o)
    lite_dll = BUILD / "FaberOnlineLite.dll"
    lite_ldflags = " ".join([
        "--target=i686-pc-windows-msvc",
        "-fuse-ld=lld",
        "-shared",
        "-g",
        f"-Wl,/PDB:{(WORK / 'FaberOnlineLite.pdb').as_posix()}",
        f"-Wl,/IMPLIB:{(WORK / 'FaberOnlineLite.lib').as_posix()}",
    ])
    lite_libs = "-lwinhttp -lbcrypt -ladvapi32 -luser32 -lshell32 -lole32 -lgdi32"
    n.build(outputs=lite_dll, rule="windows_link", inputs=lite_objs,
            variables={"ldflags": lite_ldflags, "libs": lite_libs, "rsp": str(WORK / "FaberOnlineLite.dll.rsp")})
    n.build(outputs="faberonline_lite", rule="phony", inputs=[lite_dll])

    # 64-bit FaberOnlineLite64.dll (frozen ABI 1U) for native x64 Suite games (FaberH3, FaberODST, etc.)
    abi64 = " ".join([
        "--target=x86_64-pc-windows-msvc",
        "-fms-extensions",
        "-fno-strict-aliasing",
        "-fwrapv",
        "-fno-delete-null-pointer-checks",
        "-ffp-contract=off",
        OPTIMISATION,
        "-g",
        "-gcodeview",
        "-D_CRT_SECURE_NO_WARNINGS",
        "-D_CRT_NONSTDC_NO_WARNINGS",
        "-D_WINSOCK_DEPRECATED_NO_WARNINGS",
        *configuration_defines(sln),
    ])
    lite64_obj_dir = WORK / "faberlite64_obj"
    lite64_cflags = " ".join([
        abi64,
        "-std=gnu11",
        "-DWIN32_LEAN_AND_MEAN",
        "-DNOMINMAX",
        "-D_WIN32_WINNT=0x0A00",
        "-D_CRT_SECURE_NO_WARNINGS",
        f"-I{posix_include}",
        f"-I{LINUX_DIR / 'src'}",
        f"-I{MONOCYPHER_DIR}",
        "-Iport/faberlite_sdk",
        "-Wall", "-Wextra", "-Wno-unused-parameter",
    ])
    lite64_third_cflags = " ".join([abi64, "-D_CRT_SECURE_NO_WARNINGS", f"-I{MONOCYPHER_DIR}", "-w"])
    lite64_objs: List[Path] = []
    for src in sorted(Path("port/faberlite").glob("*.c")):
        o = lite64_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src,
                implicit=[Path("port/faberlite_sdk/faber_lite_loader.h"), *sorted(Path("port/faberlite").glob("*.h"))],
                variables={"cflags": lite64_cflags})
        lite64_objs.append(o)
    for src in (LINUX_DIR / "src" / "sha256.c", *(MONOCYPHER_DIR / m for m in MONOCYPHER_SOURCES)):
        o = lite64_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": lite64_third_cflags})
        lite64_objs.append(o)
    lite64_dll = BUILD / "Suite" / "HubAssets" / "FaberOnlineLite64.dll"
    lite64_ldflags = " ".join([
        "--target=x86_64-pc-windows-msvc",
        "-fuse-ld=lld",
        "-shared",
        "-g",
        f"-Wl,/PDB:{(WORK / 'FaberOnlineLite64.pdb').as_posix()}",
        f"-Wl,/IMPLIB:{(WORK / 'FaberOnlineLite64.lib').as_posix()}",
    ])
    n.build(outputs=lite64_dll, rule="windows_link", inputs=lite64_objs,
            variables={"ldflags": lite64_ldflags, "libs": lite_libs, "rsp": str(WORK / "FaberOnlineLite64.dll.rsp")})
    n.build(outputs="faberonline_lite64", rule="phony", inputs=[lite64_dll])

    # FaberOnline Thin Launchpad Hub & Process Supervisor (build/windows/FaberOnline.exe)
    hub_assets_dir = BUILD / "Suite" / "HubAssets"
    hub_sdl_dll = hub_assets_dir / "SDL3.dll"
    hub_wv2_dll = hub_assets_dir / "WebView2Loader.dll"
    n.build(outputs=hub_sdl_dll, rule="windows_copy", inputs=SDL_DIR / "lib" / "x86" / "SDL3.dll")
    n.build(outputs=hub_wv2_dll, rule="windows_copy", inputs=WEBVIEW2_DIR / "build" / "native" / "x86" / "WebView2Loader.dll")

    credits_header = WORK / "generated" / "fs_credits_generated.h"
    n.rule(
        name="fabersuite_credits",
        command="$python tools/build_credits.py",
        description="FABERSUITE CREDITS -> $out",
    )
    n.build(outputs=credits_header, rule="fabersuite_credits",
            inputs=[FABERSUITE_DIR / "credits_manifest.json", Path("tools/build_credits.py")])
    fs_res = WORK / "fabersuite.res"
    n.build(outputs=fs_res, rule="windows_rc", inputs=FABERSUITE_DIR / "fabersuite.rc",
            implicit=[FABERSUITE_DIR / "fabersuite.manifest"])

    webview2_include = WEBVIEW2_DIR / "build" / "native" / "include"
    fs_obj_dir = WORK / "fabersuite_obj"
    fs_objs: List[Path] = []
    fs_cflags = " ".join([
        abi,
        "-D_CRT_SECURE_NO_WARNINGS",
        "-DHALO_EXTRACTOR_STANDALONE",
        *ZLIB_DEFINES,
        f"-I{FABERSUITE_DIR}",
        f"-I{SHARED_FORGE_DIR}",
        f"-I{WORK / 'generated'}",
        f"-I{posix_include}",
        f"-I{LINUX_DIR / 'src'}",
        f"-I{ZLIB_DIR}",
        f"-I{TOML_DIR}",
        f"-I{MONOCYPHER_DIR}",
        "-Iport/third_party/jsmn",
        "-Iport/third_party/stb",
        "-Iport/third_party/stb_vorbis",
        f"-I{quote_path(sdl_include)}",
        f"-I{quote_path(webview2_include)}",
        f"-I{OPUS_DIR / 'include'}",
        "-Wall",
        "-Wextra",
        "-Wno-unused-parameter",
    ])
    fs_sf_cflags = " ".join([
        abi,
        "-D_CRT_SECURE_NO_WARNINGS",
        *ZLIB_DEFINES,
        f"-I{SHARED_FORGE_DIR}",
        f"-I{LINUX_DIR / 'src'}",
        f"-I{ZLIB_DIR}",
        f"-I{ZSTD_DIR / 'lib'}",
        f"-I{ZSTD_DIR / 'lib' / 'common'}",
        "-w",
    ])
    fs_platform_cflags = " ".join([
        abi,
        *PLATFORM_FLAGS,
        f"-include {prefix_header}",
        f"-I{posix_include}",
        f"-I{crt_include}",
        f"-I{LINUX_DIR / 'src'}",
        f"-I{PORT_DIR / 'include'}",
        *ZLIB_DEFINES,
        f"-I{ZLIB_DIR}",
        f"-iquote {LINUX_DIR / 'include'}",
        f"-I{XDK_INCLUDE}",
        "-DHALO_EXTRACTOR_STANDALONE",
        "-w",
    ])
    fs_win32_cflags = " ".join([
        abi,
        *WIN32_FLAGS,
        f"-I{posix_include}",
        f"-I{LINUX_DIR / 'src'}",
        f"-I{quote_path(sdl_include)}",
        f"-I{quote_path(webview2_include)}",
        "-w",
    ])
    fs_third_cflags = " ".join([
        abi,
        "-D_CRT_SECURE_NO_WARNINGS",
        *ZLIB_DEFINES,
        f"-I{ZLIB_DIR}",
        f"-I{TOML_DIR}",
        f"-I{MONOCYPHER_DIR}",
        f"-I{OPUS_DIR / 'include'}",
        "-w",
    ])
    for src in sorted(FABERSUITE_DIR.glob("*.c")):
        o = fs_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src,
                implicit=[credits_header, *sorted(FABERSUITE_DIR.glob("*.h"))],
                variables={"cflags": fs_cflags})
        fs_objs.append(o)
    for src in (
        SHARED_FORGE_DIR / "shared_forge_paths.c",
        SHARED_FORGE_DIR / "shared_forge_zstd.c",
        SHARED_FORGE_DIR / "shared_forge_packs.c",
    ):
        o = fs_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": fs_sf_cflags})
        fs_objs.append(o)
    for src in (PORT_DIR / "src" / "win32_webview.c", PORT_DIR / "src" / "win32_files.c"):
        o = fs_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": fs_win32_cflags})
        fs_objs.append(o)
    for src in (
        LINUX_DIR / "src" / "xiso.c",
        LINUX_DIR / "src" / "spv3_extractor.c",
        LINUX_DIR / "src" / "spv3_inflate.c",
        LINUX_DIR / "src" / "stubbs_iso.c",
        LINUX_DIR / "src" / "sha256.c",
    ):
        o = fs_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": fs_platform_cflags})
        fs_objs.append(o)
    for name in ZLIB_SOURCES:
        src = ZLIB_DIR / name
        o = fs_obj_dir / ("zlib_" + src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": fs_third_cflags})
        fs_objs.append(o)
    for src in (TOML_DIR / "tomlc17.c", *(MONOCYPHER_DIR / m for m in MONOCYPHER_SOURCES)):
        o = fs_obj_dir / (src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": fs_third_cflags})
        fs_objs.append(o)
    stb_vorbis_src = Path("port/third_party/stb_vorbis/stb_vorbis.c")
    if stb_vorbis_src.is_file():
        o = fs_obj_dir / "stb_vorbis.o"
        n.build(outputs=o, rule="windows_cc", inputs=stb_vorbis_src, variables={"cflags": fs_third_cflags})
        fs_objs.append(o)
    fs_opus_cflags = opus_cflags(abi)
    for src in opus_sources():
        o = fs_obj_dir / ("opus_" + src.stem + ".o")
        n.build(outputs=o, rule="windows_cc", inputs=src, variables={"cflags": fs_opus_cflags})
        fs_objs.append(o)

    # RmlUi 6.1 Core (MIT, excluding FontEngineDefault so FreeType is not required) + SDL3/stb bridge
    rmlui_obj_dir = WORK / "rmlui_obj"
    rmlui_base_cxxflags = [
        "--target=i686-pc-windows-msvc",
        "-std=c++17",
        "-O2",
        "-g",
        "-gcodeview",
        "-DRMLUI_STATIC_LIB",
        "-DRMLUI_NO_FONT_INTERFACE_DEFAULT",
        "-D_CRT_SECURE_NO_WARNINGS",
        "-D_USE_32BIT_TIME_T",
        "-DWIN32_LEAN_AND_MEAN",
        "-DNOMINMAX",
        "-D_WIN32_WINNT=0x0A00",
        "-Wno-unused-parameter",
        "-Wno-deprecated-declarations",
        f"-I{quote_path(RMLUI_DIR / 'Include')}",
        f"-I{quote_path(RMLUI_DIR / 'Source')}",
    ]
    rmlui_core_cxxflags = " ".join([*rmlui_base_cxxflags, "-w"])
    rmlui_bridge_cxxflags = " ".join([
        *rmlui_base_cxxflags,
        f"-I{FABERSUITE_DIR}",
        f"-I{RMLUI_BRIDGE_DIR}",
        "-Iport/third_party/stb",
        f"-I{quote_path(sdl_include)}",
        "-Wall",
        "-Wextra",
    ])
    for src in sorted((RMLUI_DIR / "Source" / "Core").rglob("*.cpp")):
        if "FontEngineDefault" in src.parts:
            continue
        rel_stem = "_".join(src.relative_to(RMLUI_DIR / "Source" / "Core").with_suffix("").parts)
        o = rmlui_obj_dir / (rel_stem + ".o")
        n.build(outputs=o, rule="windows_cxx", inputs=src, variables={"cxxflags": rmlui_core_cxxflags})
        fs_objs.append(o)
    if RMLUI_BRIDGE_DIR.is_dir():
        bridge_hdrs = sorted(RMLUI_BRIDGE_DIR.glob("*.h")) + [
            FABERSUITE_DIR / "fs_backend_api.h",
            FABERSUITE_DIR / "fs_platform.h",
        ]
        existing_bridge_hdrs = [h for h in bridge_hdrs if h.is_file()]
        for src in sorted(RMLUI_BRIDGE_DIR.glob("*.cpp")):
            o = fs_obj_dir / ("rmlbridge_" + src.stem + ".o")
            n.build(outputs=o, rule="windows_cxx", inputs=src,
                    implicit=existing_bridge_hdrs,
                    variables={"cxxflags": rmlui_bridge_cxxflags})
            fs_objs.append(o)

    fs_exe = BUILD / "FaberOnline.exe"
    fs_ldflags = " ".join([
        "--target=i686-pc-windows-msvc",
        "-fuse-ld=lld",
        "-g",
        "-Wl,/DELAYLOAD:SDL3.dll",
        "-Wl,/DELAYLOAD:mfplat.dll",
        "-Wl,/DELAYLOAD:mfreadwrite.dll",
        f"-Wl,/PDB:{(WORK / 'FaberOnline.pdb').as_posix()}",
        f"-Wl,/IMPLIB:{(WORK / 'FaberOnline.lib').as_posix()}",
        "-Wl,/LARGEADDRESSAWARE",
        "-Wl,/SUBSYSTEM:WINDOWS",
        "-Wl,/ENTRY:mainCRTStartup",
    ])
    fs_libs = " ".join([
        quote_path(SDL_DIR / "lib" / "x86" / "SDL3.lib"),
        "-ldelayimp", "-lwinhttp", "-lcomdlg32", "-lshell32", "-lole32", "-luser32", "-lgdi32", "-ladvapi32", "-lcrypt32", "-lws2_32", "-lbcrypt", "-lwindowscodecs", "-luuid", "-lmfplat", "-lmfreadwrite", "-lmfuuid",
    ])
    n.build(outputs=fs_exe, rule="windows_link_cxx", inputs=fs_objs + [fs_res],
            variables={"ldflags": fs_ldflags, "libs": fs_libs, "rsp": str(WORK / "FaberOnline.exe.rsp")})
    n.build(outputs="faberonline", rule="phony", inputs=[fs_exe, lite_dll, lite64_dll, hub_sdl_dll, hub_wv2_dll, webview2_lic, credits_header])
    n.build(outputs="fabersuite", rule="phony", inputs=["faberonline"])

    suite_stage_marker = WORK / "suite_stage.stamp"
    n.rule(
        name="suite_stage_rule",
        command="$python -m tools.windows_build --stage-suite",
        description="SUITE STAGE Suite/HubAssets + FaberOnline root + fonts/art + GAME MAPS/",
    )
    relay_exe = str(BUILD / "Suite" / "Tools" / "FaberRelay.exe")
    n.rule(
        name="faberrelay_build",
        command="clang -O2 -Wall -Wextra -target x86_64-pc-windows-msvc -fuse-ld=lld $in -lws2_32 -o $out",
        description="WINDOWS LINK $out",
    )
    n.build(outputs=relay_exe, rule="faberrelay_build", inputs=[str(Path("tools/faber_relay/faber_relay.c"))])
    n.build(outputs="faberrelay_windows", rule="phony", inputs=[relay_exe])

    ui_stage_inputs = [str(p) for p in sorted(Path("port/fabersuite/ui").rglob("*")) if p.is_file()]
    n.build(outputs=suite_stage_marker, rule="suite_stage_rule",
            inputs=[fs_exe, lite_dll, lite64_dll, suite_core_exe, core_sdl_dll, core_wv2_dll, core_brokers, core_masters, core_timer,
                    hub_sdl_dll, hub_wv2_dll, webview2_lic, BUILD / "Suite" / "Stubbs" / "Stubbs.exe", relay_exe],
            implicit=ui_stage_inputs)
    n.build(outputs="suite_stage", rule="phony", inputs=[suite_stage_marker])
    n.build(outputs="faberonline_all", rule="phony",
            inputs=["fabercore_windows", "stubbs_windows", "faberrelay_windows", "faberonline_lite", "faberonline_lite64", "faberonline", "suite_stage"])
    n.build(outputs="fabersuite_all", rule="phony", inputs=["faberonline_all"])
    n.build(outputs="windows", rule="phony", inputs=["faberonline_all"])
    n.newline()


WINDOWS_COMPANION_FILES = (
    ("port/assets/network/brokers.txt", "brokers.txt"),
    ("port/assets/network/masters.txt", "masters.txt"),
    ("deploy/init.txt.example", "init.txt.example"),
    ("deploy/gametypes/btb_slayer.toml", "gametypes/btb_slayer.toml"),
    ("deploy/gametypes/ctf_classic.toml", "gametypes/ctf_classic.toml"),
    ("deploy/gametypes/king_moving.toml", "gametypes/king_moving.toml"),
    ("deploy/gametypes/lone_wolves.toml", "gametypes/lone_wolves.toml"),
    ("LICENSE", "LICENSE.txt"),
    ("port/third_party/bcdec/LICENSE", "bcdec-LICENSE.txt"),
    ("port/third_party/dualsense/TriggerEffectGenerator-LICENSE.txt", "dualsense-TriggerEffectGenerator-LICENSE.txt"),
    ("port/third_party/dualsense/SDL-LICENSE.txt", "dualsense-SDL-LICENSE.txt"),
    ("port/third_party/expat/COPYING", "expat-COPYING.txt"),
    ("port/third_party/jsmn/LICENSE", "jsmn-LICENSE.txt"),
    ("port/third_party/lua54/LICENSE", "lua54-LICENSE.txt"),
    ("port/assets/icons/lucide/LICENSE", "lucide-LICENSE.txt"),
    ("port/third_party/mbedtls/LICENSE", "mbedtls-LICENSE.txt"),
    ("port/third_party/miniupnpc/LICENSE", "miniupnpc-LICENSE.txt"),
    ("port/third_party/opus/COPYING", "opus-COPYING.txt"),
    ("port/assets/fonts/OpenCE-OFL.txt", "OpenCE-OFL.txt"),
    ("port/assets/fonts/Overpass-OFL.txt", "Overpass-OFL.txt"),
    ("port/assets/menus/controllers/Gamepad-Asset-Pack-LICENSE.txt", "Gamepad-Asset-Pack-LICENSE.txt"),
    ("port/assets/sound/talking_timer/LICENSE", "talking-timer-voice-LICENSE.txt"),
    ("port/third_party/gt7_tone_mapping/LICENSE", "gt7_tone_mapping-LICENSE.txt"),
    ("port/third_party/smaa/LICENSE", "smaa-LICENSE.txt"),
    ("port/third_party/zstd/LICENSE", "zstd-LICENSE.txt"),
    ("port/third_party/zlib/LICENSE", "zlib-LICENSE.txt"),
    ("CHANGELOG.md", "CHANGELOG.md"),
    ("README.md", "README.md"),
    ("AUTHORS.md", "AUTHORS.md"),
    ("CREDITS.MD", "CREDITS.MD"),
    ("THIRD_PARTY_NOTICES.md", "THIRD_PARTY_NOTICES.md"),
)


def stage_windows_docs(target_dir: Path, root: Path = Path(".")) -> None:
    """Copy all docs, licenses, third-party notices, init.txt.example, and gametypes/ cleanly into Documentation/."""
    import shutil
    for src_rel, dst_rel in WINDOWS_COMPANION_FILES:
        if dst_rel in ("brokers.txt", "masters.txt"):
            continue
        src = root / src_rel
        dst = target_dir / dst_rel
        if src.is_file():
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dst)
    wv_lic = root / WEBVIEW2_DIR / "LICENSE.txt"
    if wv_lic.is_file():
        target_dir.mkdir(parents=True, exist_ok=True)
        shutil.copy2(wv_lic, target_dir / "WebView2-LICENSE.txt")


def stage_windows_companion_files(target_dir: Path, root: Path = Path(".")) -> None:
    """Copy all OpenCE-parity runtime configs, gametypes, docs, and third-party notices."""
    import shutil
    for src_rel, dst_rel in WINDOWS_COMPANION_FILES:
        src = root / src_rel
        dst = target_dir / dst_rel
        if src.is_file():
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dst)
    wv_lic = root / WEBVIEW2_DIR / "LICENSE.txt"
    if wv_lic.is_file():
        shutil.copy2(wv_lic, target_dir / "WebView2-LICENSE.txt")


def stage_suite_fonts_and_faberce(root: Path = Path(".")) -> None:
    """Stage spotless build/windows/: FaberOnline.exe + FaberOnlineLite.dll + Documentation/ + External/ + GAME MAPS/ + Suite/."""
    import shutil
    build = root / BUILD
    work = root / WORK
    map_subs = ("maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps", "spv34_maps", "spv3_maps",
                "halo2_xbox", "halo3_xbox360", "halo3_odst_xbox360", "halo_reach_xbox360")

    # 0. Keep build/windows/ root & Suite/ spotless (remove retired embedded FaberCE/OpenForge dirs)
    allowed_root = {"FaberOnline.exe", "FaberOnlineLite.dll", "Documentation", "External", "GAME MAPS", "Suite"}
    if build.is_dir():
        for entry in list(build.iterdir()):
            if entry.name in allowed_root:
                continue
            if entry.is_dir():
                shutil.rmtree(entry, ignore_errors=True)
            else:
                try:
                    entry.unlink()
                except OSError:
                    pass
    for stale_suite_dir in (build / "Suite" / "FaberCE", build / "Suite" / "OpenForge"):
        if stale_suite_dir.is_dir():
            shutil.rmtree(stale_suite_dir, ignore_errors=True)
    for stale_work_exe in (work / "FaberCE.exe", work / "FaberSuite.exe", work / "FaberOnline.exe"):
        if stale_work_exe.is_file():
            try:
                stray = stale_work_exe
                stray.unlink()
            except OSError:
                pass

    # Clean up previously-mirrored untracked files at repo root (preserve tracked files & root Faber_data/cosmetics)
    for root_stray in (
        root / "FaberCE.exe",
        root / "FaberSuite.exe",
        root / "FaberOnline.exe",
        root / "FaberOnlineLite.dll",
        root / "SDL3.dll",
        root / "WebView2Loader.dll",
        root / "WebView2-LICENSE.txt",
        root / "brokers.txt",
        root / "masters.txt",
        root / "LICENSE.txt",
    ):
        if root_stray.is_file():
            try:
                root_stray.unlink()
            except OSError:
                pass
    for root_dir_stray in (
        root / "Suite",
        root / "Faber_data" / "fonts",
        root / "Faber_data" / "suite_art",
    ):
        if root_dir_stray.is_dir():
            shutil.rmtree(root_dir_stray, ignore_errors=True)

    # 1. Stage HubAssets (fonts, emblem atlases, and v6 RmlUi UI — NEVER stage retired legacy art/ or OverlayThemes/)
    hub_assets = build / "Suite" / "HubAssets"
    hub_fonts = hub_assets / "fonts"
    hub_art = hub_assets / "art"
    hub_cos = hub_assets / "cosmetics"
    hub_fonts.mkdir(parents=True, exist_ok=True)
    if hub_art.is_dir():
        shutil.rmtree(hub_art, ignore_errors=True)
    hub_cos.mkdir(parents=True, exist_ok=True)
    for fname in ("Overpass-750.ttf", "Overpass-900.ttf", "OpenCE-Regular.ttf"):
        src_f = root / "port/assets/fonts" / fname
        if src_f.is_file():
            shutil.copy2(src_f, hub_fonts / fname)
    for atlas_name in ("emblems_fg_atlas.png", "emblems_bg_atlas.png"):
        src_atlas = root / "web/faberlive" / atlas_name
        if src_atlas.is_file():
            shutil.copy2(src_atlas, hub_cos / atlas_name)
    packs_src = root / "Faber_data" / "cosmetics" / "packs"
    if packs_src.is_dir():
        for pack_dir in sorted(packs_src.iterdir()):
            manifest_src = pack_dir / "manifest.txt"
            if pack_dir.is_dir() and manifest_src.is_file():
                pack_dst = hub_cos / "packs" / pack_dir.name
                pack_dst.mkdir(parents=True, exist_ok=True)
                shutil.copy2(manifest_src, pack_dst / "manifest.txt")

    # Ensure FaberCore runtime folder also has fonts
    core_fonts = build / "Suite" / "FaberCore" / "Faber_data" / "fonts"
    core_fonts.mkdir(parents=True, exist_ok=True)
    for fname in ("Overpass-750.ttf", "Overpass-900.ttf", "OpenCE-Regular.ttf"):
        src_f = root / "port/assets/fonts" / fname
        if src_f.is_file():
            shutil.copy2(src_f, core_fonts / fname)

    # 2. Stage Documentation/, External/, GAME MAPS/, Suite/SharedForge/packs/ (remove retired OverlayThemes/)
    stage_windows_docs(build / "Documentation", root)
    (build / "External").mkdir(parents=True, exist_ok=True)
    gm_root = build / "GAME MAPS"
    gm_root.mkdir(parents=True, exist_ok=True)
    for sub in map_subs:
        (gm_root / sub).mkdir(parents=True, exist_ok=True)
    (build / "Suite" / "SharedForge" / "packs").mkdir(parents=True, exist_ok=True)
    themes_dst = build / "Suite" / "OverlayThemes"
    if themes_dst.is_dir():
        shutil.rmtree(themes_dst, ignore_errors=True)

    # Stage RmlUi v6 assets, themes, and RML/RCSS views into Suite/HubAssets/ui/
    ui_src = root / "port/fabersuite/ui"
    ui_dst = hub_assets / "ui"
    if ui_src.is_dir():
        if ui_dst.is_dir():
            shutil.rmtree(ui_dst, ignore_errors=True)
        shutil.copytree(ui_src, ui_dst)

    # Mirror FaberOnlineLite.dll & FaberOnlineLite64.dll to %LOCALAPPDATA%\FaberOnline\runtime
    local_app = os.environ.get("LOCALAPPDATA", "").strip()
    if local_app:
        rt_dir = Path(local_app) / "FaberOnline" / "runtime"
        for src_p, dst_name in (
            (build / "FaberOnlineLite.dll", "FaberOnlineLite.dll"),
            (build / "Suite" / "HubAssets" / "FaberOnlineLite64.dll", "FaberOnlineLite64.dll"),
        ):
            if src_p.is_file():
                try:
                    rt_dir.mkdir(parents=True, exist_ok=True)
                    rt_dst = rt_dir / dst_name
                    rt_tmp = rt_dir / (dst_name + ".tmp")
                    shutil.copy2(src_p, rt_tmp)
                    os.replace(rt_tmp, rt_dst)
                except OSError:
                    pass

    stamp = work / "suite_stage.stamp"
    stamp.parent.mkdir(parents=True, exist_ok=True)
    stamp.write_text("ok\n", encoding="utf-8")


if __name__ == "__main__" and "--stage-suite" in sys.argv[1:]:
    stage_suite_fonts_and_faberce()
