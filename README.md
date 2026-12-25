<div align="center">

# FaberOnline — v5.11.0

**A unified launchpad, overlay, runtime SDK, and community network for Halo: Combat Evolved editions and tools built around [OpenCE](https://github.com/OpenCommunityEdition/OpenCE).**

[![Latest Release](https://img.shields.io/github/v/release/SutlabSol/FaberSuite?label=release&color=2ea44f)](https://github.com/SutlabSol/FaberSuite/releases/latest)
[![Platform: Windows](https://img.shields.io/badge/Platform-Windows-0078D6)](#installation)
[![License: AGPL-3.0-or-later](https://img.shields.io/badge/license-AGPL--3.0--or--later-blue)](LICENSE)

[**Download Latest Release**](https://github.com/SutlabSol/FaberSuite/releases/latest) ·
[Architecture & Compatibility](#architecture--compatibility) ·
[Features](#features) ·
[Protocol Contract](FABERONLINE_CONTRACT.md) ·
[Attribution](CREDITS.MD) ·
[Building from Source](#building-from-source)

![FaberOnline Main Menu](docs/images/main_menu.png)

</div>

---

## Architecture & Compatibility

**FaberOnline (`v5.11.0`)** pairs the **`FaberOnline.exe`** Halo CE-themed SDL3 launchpad and overlay supervisor with **`FaberOnlineLite.dll` (`v5.11.0`)**, **`FaberCore.exe`**, **`Stubbs.exe`**, and **FaberLive (`halostats.cc`)**, using original branding and cosmetics tracked in [`ASSET_PROVENANCE.json`](ASSET_PROVENANCE.json):

- **Shared `GAME MAPS/` Folder with Zero Duplication:** Installed editions, including optional external clients under `External/OpenCE/`, `External/ContentEvolved/`, and `External/ChupathingyCE/`, read from one `GAME MAPS/` directory (`maps`, `custom_maps`, `mcc_maps`, `stubbs_maps`, `yelo_maps`, `spv34_maps`, plus `spv3_maps` fallback).
- **Hub + Standalone Sibling Model:** `FaberOnline.exe` ships `FaberCore.exe` (Halo CE core & SPV3.4 engine) and `Stubbs.exe`. Standalone sibling editions **FaberCE** ([`SutlabSol/OpenCE-Faber`](https://github.com/SutlabSol/OpenCE-Faber)) and **OpenForge** ([`SutlabSol/OpenForge`](https://github.com/SutlabSol/OpenForge)) can run standalone using `FaberOnlineLite.dll`, or plug into `FaberOnline.exe` via the [`FABERONLINE_CONTRACT.md`](FABERONLINE_CONTRACT.md) bridge.
- **3 Hub Layouts & 5 Halo CE Themes:** Switch live between **Grid**, **Vertical Scroll**, and **Horizontal Carousel** layouts and five visual themes (**Halo CE Classic**, **Forerunner Abyss**, **UNSC Autumn**, **Covenant Plasma**, **Silent Cartographer**) saved in `Suite/fabersuite.toml`.
- **SharedForge Ecosystem (`Suite/SharedForge/`):** Connected **FaberCE** and **OpenForge** installs share `.ofpack` asset packs (`SharedForge/packs/`), extracted Xbox donor tags (`SharedForge/xbox_cache/`), and stock indexes, protected in multiplayer lobbies by the `!FP:` Asset Guard.
- **Isolated Saves & Netcode:** Each edition writes to isolated `HALO_SAVE_ROOT`, `HALO_LOG_ROOT`, and `HALO_CACHE_ROOT` folders using its own network protocol (OpenCE `45`, SPV3 `14`, Stubbs `12`). External clients show display-only presence and chat without scoring FaberLive stats or achievements.
- **Full Attribution & Packaging:** Direct and upstream dependencies live in [`CREDITS.MD`](CREDITS.MD) and the in-app **CREDITS** viewer. Run `python tools/ci_build.py faberonline release --zip` to build **`dist/FaberOnline-windows-release.zip`**.

> [!IMPORTANT]
> **No proprietary game maps or copyrighted assets ship in this repository or its releases.** Add your own Halo: Combat Evolved `maps/` (or Xbox `.iso` disc image), SPV3 archive, or Stubbs folder through **Content Setup** in `FaberOnline.exe`.

---

## Features

### 1. Unified Select Gamemode Hub
Opening **Multiplayer** presents the Halo Custom Edition-styled **Select Gamemode** hub with five dedicated modes:
- **STANDARD:** Classic Halo CE Multiplayer & Co-Op Campaign over Split-Screen, System Link (LAN), or Internet Play (up to 128 players).
- **RANKED:** Competitive skill-ranked playlists featuring persistent Halo 3-style **1–50 Skill Ranks** alongside Career XP progression.
- **FIREFIGHT:** Wave-based survival on **any** Campaign or Multiplayer map with dynamic dropships, Pelicans, skulls, and generator defense.
- **FORGE:** Real-time 3D In-Engine World Editor & Multiplayer Co-Op Sandbox with cross-map `.ftag` runtime cloning.
- **THEATER:** Automatic match film recording (`.ocreplay`) and in-engine replay playback with free-roam camera director controls.

*(Headless dedicated servers continue to work via OpenCE's `--server` CLI; see [`docs/dedicated_server.md`](docs/dedicated_server.md).)*

---

### 2. Firefight 2.0 — Wave Survival on Any Map

![OpenCE : Faber Firefight Gameplay](docs/images/firefight_gameplay.png)

Play Halo: ODST / Reach-style **Firefight** across **every** Campaign mission and Multiplayer map (including custom maps):
- **Sets, Rounds, Waves & Bonus Rounds:** Structured 5-wave rounds, boss waves with high-ranking commanders, and timed Bonus Rounds with skull multipliers.
- **Dynamic 3D Dropships & Pelicans:** Covenant Spirit Dropships (`c_dropship`) physically descend along 3D flight paths to deploy enemy squads, while UNSC Pelicans (`pelican`) fly in between sets to drop allied Marines, ODSTs, and weapon resupplies.
- **3D Generator Defense:** Optional objective mode spawning physical, destructible Forerunner/Covenant field generators (`c_field_generator` / `c_uplink`) that Covenant squads actively target and players must defend.
- **Progressive Firefight Skulls:** Skulls (`Tough Luck`, `Catch`, `Fog`, `Famine`, `Tilt`, `Mythic`, `Iron`, `Black Eye`, and more) activate progressively per set or can be customized in the pre-game lobby.
- **Custom Firefight HUD Banner:** Real-time wave status (`SET | RND | WAVE`), active skull badges, shared team lives pool, remaining hostiles counter (with automatic straggler radar reveal), and live score multiplier readout.

---

### 3. 3D Forge Mode & Local Tag Cache (`Faber_data/`)
Edit any map in real time, solo or in online Co-Op Forge sessions:
- **3D Monitor Flight & Physics Beam:** Press **`B`** (or **`Tab`**) to toggle between your Spartan and 3D Monitor mode. Grab, move, rotate (Pitch / Yaw / Roll with angle snapping), clone, lock, and delete objects in 3D space.
- **Spawn Palette Previews & Dynamic Lighting:** Browse injectables with live 3D/bitmap Spawn Palette previews backed by the local donor tag cache, and place dynamic lights with clean engine lifecycle cleanup across map resets.
- **Multiplayer Slot Sync & Session Continuity:** Synchronizes Forge palette/object slots reliably across co-op editors with rejoin spawn safety and uninterrupted session state.
- **Cross-Map Runtime Tag Cloning (`.ftag`):** Spawn vehicles, weapons, scenery, interactive machines/doors, bipeds, gametype markers, and live AI combat units from across the entire Campaign and Custom Edition library into any map at runtime.
- **Active In-Engine AI Placement:** Spawn Friendly or Enemy AI actors (`Marines`, `Elites`, `Grunts`, `Jackals`, `Hunters`, `Flood`, `Sentinels`) that immediately initialize with combat perception and pathfinding, and bake directly into `scenario->ai_encounters` when exported.
- **First-Launch Local Tag Cache Builder:** Automatically indexes and extracts `.ftag` bundles and embedded diffuse bitmaps from your local `maps/` and `custom_maps/` into `Faber_data/cached_tags/` on first use, recording full creator attributions in `Faber_data/credits.md`.
- **Standalone `.map` Export (`[F5]`):** Save your creation to `custom_maps/<map_name>.map`, with its preview thumbnail and description stored inside the map (drop a `Faber_data/custom_bmp/<map_name>.bmp` to use your own thumbnail), backed by reserved/non-Faber overwrite guards, atomic `.tmp` saves, and pre-write tag/BSP overlap verification.

> [!NOTE]
> Standalone Forge and Map Studio now ship in sister repositories [`SutlabSol/OpenCE-Faber`](https://github.com/SutlabSol/OpenCE-Faber) (`FaberCE`) and [`SutlabSol/OpenForge`](https://github.com/SutlabSol/OpenForge) (`OpenForge`), managed directly from `FaberOnline.exe` downloads.

---

### 4. In-Game Social Drawer, Global Online Board & Live Chat (`[F10]` / `[T]`)
Stay connected across main menus, lobbies, custom UI maps, and [`https://halostats.cc`](https://halostats.cc):
- **Right-Edge Vertical `S O C I A L` Tab (`[F10]`):** Smooth slide-out Forge-styled drawer with **`FRIENDS`**, **`ONLINE`** (global active players directory with one-click `+ADD`), **`LOBBY`**, and **`REQ`** tabs plus persistent friend codes (`FBR-XXXX`).
- **Online / Away / Appear Offline Presence (`social.status`):** Click the drawer status pill (or run `/status online|away|offline` in chat) to switch your live presence state across both in-game drawers and the **HaloStats.cc** directory.
- **Multi-Channel `[T]` / `[U]` Chat Popup:** Send real-time Ed25519/HMAC-authenticated messages across **Global**, **Clan**, **Friends**, and **DM** channels synced directly with HaloStats.cc Comms.

---

### 5. Theater Mode & Saved Films (`.ocreplay`)
Relive and analyze your best Campaign, Firefight, and Multiplayer matches:
- **Automatic Film Recording:** Matches are automatically recorded to lightweight `.ocreplay` film files in `replays/`.
- **Halo CE Theater Browser:** Browse recent games, save favorite films permanently, rename clips, or delete old recordings.
- **In-Engine Director Controls:** Watch films back in the live engine with **FOLLOW CAM**, **FIRST PERSON**, **FREE DIRECTOR**, and **CINEMATIC** camera modes, tripod zoom, pause, slow-motion (`0.25x` / `0.5x`), fast-forward (`2x` / `4x`), D-pad timeline keyframe scrubbing, and dynamic keyboard/controller button hints.

---

### 6. Dedicated Server CLI
Run headless Windows or Linux dedicated servers via `--server` (`--port`, `--name`, `init.txt`, `gametypes/` templates, and the embedded web status interface); see [`docs/dedicated_server.md`](docs/dedicated_server.md) for CLI flags and deployment examples.

---

### 7. AI Bots & Dynamic Scoring Multipliers
- **Configurable AI Bots:** Add `0–15` AI Bots across 6 skill tiers (**Recruit**, **Easy**, **Normal**, **Heroic**, **Veteran**, **Legendary**, or **Distributed** bell-curve skill variation) to Multiplayer matches, Campaign Co-Op, and Firefight sessions, with automatic player-slot replacement (`bots.replace_on_join`).
- **Dynamic Score Multipliers:** Campaign and Firefight scoring dynamically scales your point multiplier based on base difficulty, active skulls, enemy bot density, and allied bot assistance.

---

### 8. MCC Workshop & CEA Map Support (`mcc_maps/`)
- **Steam Workshop & Local MCC Packages:** Automatically discovers subscribed Halo 1 MCC Steam Workshop items on desktop or loads local MCC packages placed in `mcc_maps/` (with campaign mission ordering, collection grouping, and preview thumbnails). Steam Discovery and Campaign Missions are enabled by default under **Settings > Network Setup > Map Sharing > MCC Packages**, and OpenCE reuses installed MCC base resources directly when needed (if your Steam library is not auto-detected, set `[paths] steam = 'C:\Steam'` in `config.toml`).
- **Automatic MCC Map Sharing:** Host-shared MCC packages and Custom Edition maps download automatically in-game when joining servers with Map Sharing enabled (`network.map_share`), with optional in-memory zlib transfer compression (`network.map_share_compress`, on by default with automatic V1 fallback). See [docs/mcc_maps.md](docs/mcc_maps.md) for package layout and shared resource details.

---

### 9. Service Record, Armor Hall, Challenges & HaloStats.cc Sync
- **Halo 3 / MCC-Style Progression:** Earn persistent Career XP and climb through military ranks and **1–50 Competitive Skill Ranks**, rendered live on the top-right Main Menu nameplate and in-game scoreboard.
- **3D Armor Hall (Spartan-II & Sangheili Elite):** Inspect and customize your live rotating 3D Spartan-II and Sangheili Elite models directly inside Main Menus—including custom UI maps—with armor presets, primary/secondary/glow colors, weapon swaps (`[R]`), and rotation controls.
- **164 Halo 3 & Halo 4 Emblems + 84 Nameplates:** Customize a 2-layer emblem from **164 deduplicated Halo 3 & Halo 4 foregrounds** × **16 beveled backgrounds** with 32-bit color palette accuracy, plus **84 high-res nameplates** (including 24 country flags & seasonal live-event rewards).
- **96-Challenge Rotation, 1,000G Achievements & HaloStats.cc:** Track Daily/Weekly Challenges and 1,000G Achievements in-game and sync automatically to [`https://halostats.cc`](https://halostats.cc) via local **Ed25519 profile keys** (with private Firefight / Social / Ranked K/D split, visibility controls, and 6-digit web pairing).

---

### 10. Online Co-Op, Gameplay & Engine Enhancements (OpenCE `build-486`)
Recent engine synchronization and Faber stability passes also include:
- **Online Co-Op & Custom Scene Fixes:** Prioritizes scripted/cutscene cameras over spectating, fixes collision-safe horizontal host-follow camera positioning, queues BSP volume trigger crossings until co-op synchronization completes (with scripted BSP switch hold and stranded player rescue), and validates player placement with safe-location retries and checkpoint rewind.
- **Custom Edition Menus & Controls:** Adds in-game **Choose Team** support and map-authored pause/settings widgets on Custom Edition maps, full **Controller Remapping**, and expanded Server Setup options.
- **Rendering, Vehicles & Audio:** Adds Vehicle Riding with smooth rider node interpolation, first-person arm shield flare (`display.viewmodel_shield`), non-power-of-two (NPOT) DXT Custom Edition bitmap support, and expanded software sound mixer virtual/actual channels.

---

## Installation

### Requirements
You need your own copy of **Halo: Combat Evolved** map files (no `.map` files are included in this repo or release):
- **Xbox / Retail Maps (`maps/`):** Place your Xbox `.map` files (or an Xbox `.iso` / `.xiso` disc image, which the game will automatically unpack on first launch) into the `maps/` folder beside the executable.
- **Custom Edition Maps (`custom_maps/` — Optional, Recommended for Forge & Creation Hub):** Place Halo Custom Edition `.map` files along with `bitmaps.map`, `sounds.map`, and `loc.map` inside `custom_maps/`.
- **MCC Workshop & CEA Maps (`mcc_maps/` — Optional):** Subscribed Steam Workshop maps are discovered automatically on desktop, or local MCC packages can be placed in `mcc_maps/`.

---

### Full `FaberOnline` Hub Release
Use `FaberOnline-windows-release.zip` from [Releases](https://github.com/SutlabSol/FaberSuite/releases/latest) for a self-contained desktop installation:
1. Download **`FaberOnline-windows-release.zip`** from the [Releases](https://github.com/SutlabSol/FaberSuite/releases/latest) page and extract it to a folder such as `C:\Games\FaberOnline\`.
2. Add your Halo maps via **Content Setup** or place your `maps/` folder (or Halo Xbox `.iso` / `.xiso`) inside `GAME MAPS\maps\`.
3. Launch **`FaberOnline.exe`** and use the in-app **Downloads** / **Editions** tabs to install **FaberCE**, **OpenForge**, **OpenCE**, or other supported editions.

```text
FaberOnline/
├── FaberOnline.exe         # Thin SDL3 Hub launchpad, overlay & process supervisor
├── FaberOnlineLite.dll     # Runtime SDK DLL shared with standalone editions
├── Documentation/          # READMEs, licenses, notices, init.txt.example, gametypes/
├── GAME MAPS/              # Shared maps/, custom_maps/, mcc_maps/, spv34_maps/, stubbs_maps/
├── External/               # Optional standalone client folders (FaberCE, OpenForge, OpenCE, ...)
└── Suite/
    ├── FaberCore/          # FaberCore.exe (Halo CE core & SPV3.4 campaign/MP engine)
    ├── Stubbs/             # Stubbs.exe runtime
    ├── HubAssets/          # Clean-room Hub fonts, card art, presets, emblem atlases
    ├── SharedForge/        # Shared .ofpack asset packs, xbox_cache/, stock index
    └── FaberLive_data/     # Portable identity, session & local cosmetic caches
```

---

## Building from Source

### Prerequisites (Windows)
- **Python 3.9+**
- **Ninja** (`ninja`)
- **LLVM / Clang** (`clang`, `lld-link`, `llvm-rc`, `llvm-objcopy`) targeting `i686-pc-windows-msvc`
- **Visual Studio Build Tools / Windows SDK** (32-bit x86 MSVC CRT & Windows SDK headers/libs)

*(SDL3 is downloaded and verified automatically by `configure.py` into `build/windows_work/third_party/`.)*

### Compile & Package
```powershell
python configure.py --release --portable --lto=off --pgo=off
ninja faberonline_all
# Or build + package release dist/FaberOnline-windows-release.zip:
python tools/ci_build.py faberonline release --zip
```
*(Run `python configure.py` without `--release --portable` for debug/dev builds.)*

This builds the runtime layout in `build/windows/` with all compiler intermediates kept under `build/windows_work/`:
- `build/windows/FaberOnline.exe` & `build/windows/FaberOnlineLite.dll` — Thin Hub launchpad & Shared Lite runtime DLL
- `build/windows/Documentation/` — READMEs, licenses, notices, `init.txt.example`, and `gametypes/`
- `build/windows/GAME MAPS/` & `build/windows/External/`
- `build/windows/Suite/HubAssets/` (`fonts/`, `art/`, `cosmetics/`)
- `build/windows/Suite/FaberCore/` (`FaberCore.exe`, `SDL3.dll`, `Faber_data/`, `Launch_UI_Studio.bat`, `talking-timer.bin`)
- `build/windows/Suite/Stubbs/` (`Stubbs.exe`)
- `build/windows/Suite/SharedForge/packs/` & `build/windows/Suite/FaberLive_data/`

### UI & HUD Theme Customization, Live UI Forge `[F7]`, and Companion Studio
- **Theme Packs (`Faber_data/themes/<id>/`)**: Customize all 88+ menus (`menus/` + `<override>` patches), HUD elements (`hud/hud_layout.xml` & `hud/images/*.png`), overlays (`overlays/overlays.xml`), Social/Firefight icons (`social/*.png`), Forge 3D overlay (`forge/forge_ui.xml`), fonts (`fonts/fonts.json` + `.ttf`), and cursor (`cursor/menu_cursor.png`), with `theme.toml` inheritance and `Settings -> UI` switching.
- **In-Engine Live UI Forge Mode (`[F7]`, or `Shift+F7` in Forge)**: Drag, resize, recolor, swap PNGs, toggle visibility, and save changes live over menus and HUD (`[F8]` or `ui_theme_reload` for instant reload).
- **Companion Visual Theme Studio (`Launch_UI_Studio.bat`)**: Browser-based drag-and-drop XML/PNG editor for themes, menus, HUD, overlays, and Forge UI with live game reload triggers.

### Other platforms
The Linux, Android, and web builds (`ninja linux`, `ninja android`, `ninja web`; see [AGENTS.md](AGENTS.md) and the READMEs under `port/`) compile the shared game layer in `port/linux/game/`, including Firefight, Theater, the firing range, and the dedicated server director. Standalone Forge builds for Windows in `SutlabSol/OpenCE-Faber` (`FaberCE`) and `SutlabSol/OpenForge` (`OpenForge`).

---

## Credits & License
- **OpenCE : Faber** is developed by **SutlabSol**, expanding upon the [OpenCE](https://github.com/OpenCommunityEdition/OpenCE) project (`bnunu/halo-1`, `punpckhdq/halo`, and contributors).
- The high-res HUD is built on the work of Aerocatia and Jessie in [Halo PC Restored](https://github.com/Aerocatia/halopc-restored).
- The talking timer's voice is recorded by Rose on Toast (https://www.instagram.com/NyxFinSharkCat/), under CC BY 4.0 (`port/assets/sound/talking_timer`).
- Community custom map tags extracted by the local tag cache builder are automatically attributed to their original map creators in `Faber_data/credits.md`.
- Licensed under the [GNU Affero General Public License v3.0 or later (`AGPL-3.0-or-later`)](LICENSE). Each vendored library's licence, version and upstream are listed in its README under [`port/third_party/`](port/third_party).
