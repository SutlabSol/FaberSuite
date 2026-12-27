<div align="center">

# FaberOnline — v5.20.1

**A Curved 360 Blades launchpad, `[Alt+F1]` overlay, runtime SDK, and community network for Halo editions and tools built around [OpenCE](https://github.com/OpenCommunityEdition/OpenCE).**

[![Latest Release](https://img.shields.io/github/v/release/SutlabSol/FaberSuite?label=release&color=2ea44f)](https://github.com/SutlabSol/FaberSuite/releases/latest)
[![Platform: Windows](https://img.shields.io/badge/Platform-Windows-0078D6)](#installation)
[![License: AGPL-3.0-or-later](https://img.shields.io/badge/license-AGPL--3.0--or--later-blue)](LICENSE)

[**Download Latest Release**](https://github.com/SutlabSol/FaberSuite/releases/latest) ·
[Architecture](#architecture--compatibility) ·
[Included & Downloadable Editions](#editions--tools) ·
[Linux / Steam Deck](docs/LINUX_STEAM_DECK.md) ·
[Protocol Contract](FABERONLINE_CONTRACT.md) ·
[Attribution](CREDITS.MD)

![FaberOnline Main Menu](docs/images/main_menu.png)

</div>

---

## Architecture & Compatibility

**FaberOnline (`v5.20.1`)** ships the **`FaberOnline.exe`** Curved 360 Blades launchpad and `[Alt+F1]` overlay supervisor alongside **`FaberOnlineLite.dll` (`v5.20.1`)**, **`FaberOnlineLite64.dll`**, **`FaberCore.exe`**, **`Stubbs.exe`**, and **FaberLive (`halostats.cc`)**, using original branding and clean-room cosmetics tracked in [`ASSET_PROVENANCE.json`](ASSET_PROVENANCE.json):

- **Shared `GAME MAPS/` Folder with Zero Duplication:** Every installed edition—including optional external clients under `External/OpenCE/`, `External/ContentEvolved/`, and `External/ChupathingyCE/`—reads from one `GAME MAPS/` directory (`maps`, `custom_maps`, `mcc_maps`, `stubbs_maps`, `yelo_maps`, `spv34_maps`, plus `spv3_maps` fallback).
- **Curved 360 Blades Hub & `[Alt+F1]` Overlay:** Desktop launches maximize cleanly with page-pull blade transitions, directional swipe audio, persistent window state restoration across games, and customizable Overlay Themes via the built-in **Theme Studio & Workshop**.
- **Built-in Engines + GitHub Release Installers:** Ships `FaberCore.exe` (Original Xbox 2001 mode & SPV3.4) and `Stubbs.exe` (Confluence engine). First-party sister repos (**FaberCE**, **OpenForge**, **FaberH3**, and **FaberODST**) install and update directly from their official GitHub Releases via **INSTALL EDITION** and the Downloads drawer.
- **Steam Workshop (`976730`) Auto-Discovery:** Scans Steam libraries automatically (with manual `nextgen.workshop_dir` override in Settings) and passes `HALO_FABER_WORKSHOP_DIR` to **FaberH3** and **FaberODST**.
- **SharedForge Ecosystem (`Suite/SharedForge/`):** Connected **FaberCE** and **OpenForge** installs share `.ofpack` asset packs (`SharedForge/packs/`), extracted Xbox donor tags (`SharedForge/xbox_cache/`), and stock indexes, guarded in multiplayer by `!FP:`.
- **Cloud Saves, Safety Controls & In-App Bug Reporting:** Optional `halostats.cc` account sync, granular voice/chat mute, player blocking/reporting, Discord Rich Presence, and built-in redacted bug-report submission (with upstream issue links for external clients).
- **Isolated Saves & Netcode:** Each edition writes to isolated `HALO_SAVE_ROOT`, `HALO_LOG_ROOT`, and `HALO_CACHE_ROOT` folders with its own protocol. External clients get display-only presence/chat without scoring FaberLive stats or achievements.

> [!IMPORTANT]
> **No proprietary game maps or copyrighted game data ship in this repository or its releases.** Supply your own Halo: Combat Evolved `maps/` (or Xbox `.iso` / `.xiso` disc image), SPV3.4 archive, Stubbs folder, or Xbox 360 disc images through **Content Setup** in `FaberOnline.exe`.

---

## Editions & Tools

### Bundled in `FaberOnline`
- **Original Xbox Mode (`FaberCore.exe`):** Classic 2001 Halo: CE campaign and split-screen on the OpenCE engine.
- **Halo SPV3.4 (`FaberCore.exe --mode spv3`):** SPV3.4 campaign and 4-arena Firefight using your own SPV3.4 files (`HALO_SPV34_PATH`).
- **Stubbs the Zombie (`Stubbs.exe`):** Confluence engine running PC Stubbs with isolated netcode (`v12`).

### First-Party Downloads (One-Click Install)
- **FaberCE** ([`SutlabSol/OpenCE-Faber`](https://github.com/SutlabSol/OpenCE-Faber)): Standalone Halo CE fork adding Firefight 2.0 (any map, Spirit dropships, Pelicans, generator defense, skulls), multiplayer 3D Forge, Theater (`.ocreplay`), 0–15 AI bots + optional MendicantCE Tactical AI & Recast NavMesh, OpenSauce (`.yelo`) / SPV3 co-op, sandboxed Lua 5.4, and live `[F7]` UI/HUD theme editing. Crossplays with standard OpenCE (`43–46`).
- **OpenForge Studio** ([`SutlabSol/OpenForge`](https://github.com/SutlabSol/OpenForge)): In-engine 3D Map, Campaign, Environment & GPU Lightmap Studio with cross-map Tag Browser, 3-tier GC, `.ofpack` Asset Packs, and self-contained CE (`v609`) / MCC (`v13`) `.map` baking playable in vanilla OpenCE.
- **FaberH3** ([`SutlabSol/FaberH3`](https://github.com/SutlabSol/FaberH3)): Native 64-bit Vulkan Halo 3 PC wrapper/port with `Select Map -> XBOX | MCC` picker, Steam Workshop (`976730`) discovery, Layer 2 MCC v13 tag/shader/audio staging, native server browser, and `FaberOnlineLite64.dll` sync.
- **FaberODST** ([`SutlabSol/FaberODST`](https://github.com/SutlabSol/FaberODST)): Native 64-bit Vulkan Halo 3: ODST companion with the same `Select Map -> XBOX | MCC` picker, Workshop discovery, Layer 2 MCC v13 staging, native server browser, and `FaberOnlineLite64.dll` sync.
- **FaberH2 / FaberHR:** Currently gated behind dimmed **WIP** cards while in development.

### Optional External Community Clients (Off by Default)
Enable any of these in **Settings -> Visibility** to pull official upstream releases directly into `External/` sharing `GAME MAPS/` with `HALO_UPDATE_AUTO=false`:
- **OpenCE** (`OpenCommunityEdition/OpenCE`)
- **Content Evolved** (`Watanoge/halo-content-evolved`)
- **Chupathingy CE** (`ChupathingyCE/chupathingyce`)
- **Mantle CS** (portable 3D world & tag studio)

---

## Overlay, Social & `halostats.cc`

- **In-Game `[Alt+F1]` Curved Overlay:** Press **`Alt+F1`** inside connected games for Friends, Online directory, Lobby roster, Requests, multi-channel Chat, Party Voice, Service Record, and Customize sub-blades (`Local\FaberOnline_OverlayGuide_<pid>` / `_OverlayServiceRecord_<pid>` / `_OverlayEmblem_<pid>`).
- **Offline-First:** Everything runs locally with zero network popups or stalls if you skip signing in.
- **Optional `halostats.cc` Sync:** Career XP, 1–50 Competitive Skill Ranks, 96 Challenges, 1,000G Achievements, 196 Emblems, 141+ Nameplates, Visors, Armor FX, and Weapon/Armor Skins synced with Ed25519 local profile keys and 6-digit device linking.

---

## Installation

1. Download **`FaberOnline-windows-release.zip`** from [Releases](https://github.com/SutlabSol/FaberSuite/releases/latest) and extract to e.g. `C:\Games\FaberOnline\`.
2. Launch **`FaberOnline.exe`**. The **Quick Setup Wizard** helps locate your Halo maps, queue downloads (`FaberCE`, `OpenForge`, `FaberH3`, `FaberODST`, `OpenCE`, `Content Evolved`), and set an offline callsign or link `halostats.cc`.
3. Use **Settings -> HEALTH -> VERIFY / REPAIR** anytime to check folders, Lite DLLs, and installed runtimes.

*(Running on Linux or Steam Deck via Proton? See [docs/LINUX_STEAM_DECK.md](docs/LINUX_STEAM_DECK.md).)*

```text
FaberOnline/
├── FaberOnline.exe         # Curved 360 Blades Hub, [Alt+F1] overlay & process supervisor
├── FaberOnlineLite.dll     # 32-bit runtime SDK DLL (ABI v1)
├── Documentation/          # READMEs, licenses, notices, init.txt.example, gametypes/
├── GAME MAPS/              # Shared maps/, custom_maps/, mcc_maps/, spv34_maps/, stubbs_maps/
├── External/               # Optional standalone clients (FaberCE, OpenForge, OpenCE, ...)
└── Suite/
    ├── FaberCore/          # FaberCore.exe (Xbox 2001 & SPV3.4)
    ├── Stubbs/             # Stubbs.exe (Confluence engine)
    ├── FaberH3/            # Installed from SutlabSol/FaberH3 releases
    ├── FaberODST/          # Installed from SutlabSol/FaberODST releases
    ├── HubAssets/          # Fonts, card art, presets, cosmetics, FaberOnlineLite64.dll
    ├── OverlayThemes/      # Built-in & Workshop overlay themes
    ├── SharedForge/        # Shared .ofpack asset packs, xbox_cache/, stock index
    └── FaberLive_data/     # Portable identity, session & local cosmetic caches
```

---

## Building from Source (Windows)

### Prerequisites
- **Python 3.9+**, **Ninja**, **LLVM / Clang** (`clang`, `lld-link`, `llvm-rc`, `llvm-objcopy`), and **Visual Studio Build Tools / Windows SDK** (x86 32-bit CRT & SDK libs).

### Compile & Package
```powershell
python configure.py --portable --android=off --release --lto=off --pgo=off
ninja faberonline_all
# Build + package release zip + SHA256SUMS.txt:
python tools/ci_build.py faberonline release --zip
```

Version check:
```powershell
python tools/bump_version.py --check
```

---

## Credits & License
- **FaberOnline / FaberSuite** is developed by **SutlabSol**, building on [OpenCE](https://github.com/OpenCommunityEdition/OpenCE) (`bnunu/halo-1`, `punpckhdq/halo`, `chestahh/GulchCE`, and contributors).
- Full direct and transitive upstream attribution lives in [`CREDITS.MD`](CREDITS.MD) and [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md), as well as the in-app **Credits** viewer.
- Licensed under the [GNU Affero General Public License v3.0 or later (`AGPL-3.0-or-later`)](LICENSE).
- Unofficial fan project, not affiliated with Microsoft, Xbox Game Studios, Halo Studios, Bungie, or Aspyr.
