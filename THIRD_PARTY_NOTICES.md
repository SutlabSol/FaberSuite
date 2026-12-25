# Third-Party Software & Asset Notices (`FaberSuite` v5.12.0)

Generated automatically from `port/fabersuite/credits_manifest.json`.

## Appropriate Legal Notice (GNU AGPL-3.0-or-later, Section 0)

FaberOnline / FaberSuite Copyright (c) 2025-2026 SutlabSol (Mota-Lev), OpenCE Contributors, and upstream authors.
This program comes with **ABSOLUTELY NO WARRANTY**. This is free software, and you are welcome to redistribute it under the conditions of the GNU Affero General Public License v3.0 or later (see `LICENSE`).
Standalone `FaberHR` wrapper code is licensed under MIT, with `RecompiledHaloReach` (MIT), `rexglue-sdk` (BSD-3-Clause), and `Xenia` (BSD-3-Clause) running as a separate OS process.
No copyrighted Microsoft/Bungie/343i/Saber/Gearbox/Wideload game maps, executables, or translated PowerPC binaries are distributed in this repository or its public releases.

## 3Rd-Party Libs

### ReXGlue SDK (0.10.1 / bd833a2a) (`BSD-3-Clause`)
- **Origin:** rexglue/rexglue-sdk -> RecompiledHaloReach -> FaberHR
- **Author(s):** Tom Clay & ReXGlue Contributors
- **Link:** https://github.com/rexglue/rexglue-sdk
- **Notice:** Xbox 360 PPC-to-C++ static recompiler, kernel/XAM runtime, and Vulkan Xenos GPU plugin.

### Xenia (xenia-canary) (`BSD-3-Clause`)
- **Origin:** xenia-canary/xenia-canary -> ReXGlue SDK -> FaberHR
- **Author(s):** Ben Vanik & Xenia Project Contributors
- **Link:** https://github.com/xenia-canary/xenia-canary
- **Notice:** Xbox 360 emulator kernel, filesystem, and Xenos GPU layer derived inside ReXGlue runtime.

### Recast & Detour (recastnavigation) (`zlib License`)
- **Origin:** recastnavigation/recastnavigation -> FaberCE
- **Author(s):** Mikko Mononen
- **Link:** https://github.com/recastnavigation/recastnavigation
- **Notice:** Navigation mesh generation and AI pathfinding powering MendicantCE bots in FaberCE.

### SMAA (Subpixel Morphological AA) (`MIT`)
- **Origin:** iryoku/smaa -> OpenCE -> FaberSuite
- **Author(s):** Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro, Diego Gutierrez
- **Link:** https://github.com/iryoku/smaa
- **Notice:** Post-processing antialiasing shaders and lookup textures (port/third_party/smaa, xgpu_post.c).

### GT7 Tone Mapping (SIGGRAPH 2025) (`MIT`)
- **Origin:** Polyphony Digital Inc. -> OpenCE -> FaberSuite
- **Author(s):** Kenichiro Yasutomi, Kentaro Suzuki & Hajime Uchimura
- **Link:** https://blog.selfshadow.com/publications/s2025-shading-course/
- **Notice:** HDR display tone-mapping operator (port/third_party/gt7_tone_mapping).

### DualSense Trigger Effects & PS5 HID (`MIT / zlib`)
- **Origin:** Nielk1 + SDL_hidapi_ps5.c -> OpenCE PR #549 -> GulchCE 7d162125c -> FaberSuite
- **Author(s):** John 'Nielk1' Klein, Sam Lantinga, PeterRichardsonGolf, chestahh
- **Link:** https://github.com/chestahh/GulchCE
- **Notice:** 10-zone Feedback/Weapon/Vibration trigger packing and lightbar palette (port/third_party/dualsense).

### SDL3 3.4.16 (`zlib License`)
- **Origin:** libsdl-org/SDL -> OpenCE -> FaberSuite
- **Author(s):** Sam Lantinga & SDL Contributors
- **Link:** https://github.com/libsdl-org/SDL
- **Notice:** Cross-platform window, input, audio, and GPU rendering runtime.

### Microsoft Edge WebView2 SDK (1.0.4370.26) (`Microsoft WebView2 License`)
- **Origin:** Microsoft -> OpenCE -> FaberSuite
- **Author(s):** Microsoft Corporation
- **Link:** https://developer.microsoft.com/microsoft-edge/webview2/
- **Notice:** Out-of-process embedded Guide Blade browser.

### Zstandard 1.5.7, zlib 1.3.2 & LZMA SDK (`BSD-3-Clause / zlib / PD`)
- **Origin:** Meta / madler / ip7z -> OpenCE -> FaberSuite
- **Author(s):** Yann Collet (Meta), Jean-loup Gailly, Mark Adler, Igor Pavlov
- **Link:** https://github.com/facebook/zstd
- **Notice:** Map cache decompression, .ofpack vaults, and archive extraction.

### Monocypher 4.0.3, Mbed TLS 3.6.7 & KCP (`CC0-1.0 / BSD-2 / Apache-2 / MIT`)
- **Origin:** LoupVaillant / Mbed-TLS / skywind3000 -> OpenCE -> FaberSuite
- **Author(s):** Loup Vaillant, Mbed TLS Contributors, Lin Wei
- **Link:** https://github.com/LoupVaillant/Monocypher
- **Notice:** Ed25519 client identity, XChaCha20-Poly1305 voice packets, DTLS 1.2 WebRTC, and reliable UDP ARQ.

### Expat, Tomlc17, jsmn, Lua 5.4, Opus & MiniUPnPc (`MIT / BSD-3-Clause`)
- **Origin:** Vendored via OpenCE -> FaberSuite
- **Author(s):** James Clark, CK Tan, Serge Zaitsev, PUC-Rio, Xiph.Org, Thomas Bernard
- **Link:** https://github.com/cktan/tomlc17
- **Notice:** XML menus, TOML config, JSON tokenizer, Lua scripting, voice codec, and UPnP port forwarding.

### stb, bcdec, nanosvg, qrcodegen, libtiff & musl-math (`MIT / Public Domain / zlib`)
- **Origin:** nothings / iOrange / memononen / nayuki / musl -> OpenCE -> FaberSuite
- **Author(s):** Sean Barrett, Sergii Kudlai, Mikko Mononen, Project Nayuki, Rich Felker
- **Link:** https://github.com/nothings/stb
- **Notice:** TrueType rasterizer, Ogg Vorbis decode, BC1-BC7 decode, SVG/QR, and deterministic lockstep math.

## Community & Art

### Talking Timer Voice (talking-timer.bin) (`CC BY 4.0`)
- **Origin:** Rose on Toast (relayed by Luke Smith) -> OpenCE -> FaberSuite
- **Author(s):** Rose on Toast (NyxFinSharkCat)
- **Link:** https://creativecommons.org/licenses/by/4.0/
- **Notice:** Modified by OpenCE (80 Hz high-pass, -14.5 LUFS, 24 kbps Opus). Notice in port/assets/sound/talking_timer/LICENSE.

### High-Res HUD & Reticles (port/assets/hud) (`AGPL-3.0 / OpenCE`)
- **Origin:** Aerocatia & Jessie (Halo PC Restored) -> MrBruh -> OpenCE -> FaberSuite
- **Author(s):** MrBruh (reference photos: Aerocatia)
- **Link:** https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md
- **Notice:** High-resolution HUD meters, scopes, icons, and weapon reticles.

### Icons, Buttons, Cursor & 4K Halo Logo (`AGPL-3.0 / MIT`)
- **Origin:** AUTHORS.md -> OpenCE -> FaberSuite
- **Author(s):** ORION, saulob, pugzysixtyfour, NinjaMilez, puginatux, Al. Lopez
- **Link:** https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md
- **Notice:** Window icon, A/B/X/Y redraws, blue menu cursor, vector Halo logo, Switch keys.dkk, Gamepad Asset Pack.

### Fonts: Overpass & OpenCE (Newtown) (`SIL OFL 1.1 / Public Domain`)
- **Origin:** Red Hat / Roger White (1994) -> OpenCE -> FaberSuite
- **Author(s):** Red Hat & Delve Withrington; Roger White
- **Link:** https://github.com/RedHatOfficial/Overpass
- **Notice:** High-res HUD and main menu typography (port/assets/fonts/).

### Lucide Icons (1.53.0), Surge AI & dwyl Wordlists (`ISC / MIT / Unlicense`)
- **Origin:** lucide.dev / Surge AI / dwyl -> OpenCE -> FaberSuite
- **Author(s):** Lucide Contributors, Surge AI, dwyl
- **Link:** https://lucide.dev
- **Notice:** Voice & mod status icons plus chat profanity and English word filters.

### Hub Banners & Community Screenshots (`Supplied / Official Press`)
- **Origin:** LittleHelper + Official Steam Press Media (Halo MCC & Stubbs)
- **Author(s):** LittleHelper, Halo Studios / Microsoft, Wideload Games / Aspyr
- **Link:** https://github.com/SutlabSol/FaberSuite
- **Notice:** In-game banners for Halo CE, H2, H3, ODST, Reach, Stubbs, Content Evolved, and OpenForge wireframe.

## Licenses

### GNU AGPL v3.0 (Primary Suite License) (`AGPL-3.0-or-later`)
- **Origin:** FaberOnline Hub, FaberOnlineLite.dll, FaberCore, Stubbs, FaberCE, OpenForge, HaloStats.cc, FaberH2, FaberODST
- **Author(s):** Free Software Foundation (2007)
- **Link:** https://www.gnu.org/licenses/agpl-3.0.html
- **Notice:** NO WARRANTY. Modified network servers (halostats.cc) must offer Corresponding Source (§13). Appropriate Legal Notices (§0) shown in-app.

### MIT License (FaberHR & Permissive Libs) (`MIT`)
- **Origin:** FaberHR wrapper, FaberH3 stub, RecompiledHaloReach, SMAA, GT7, Expat, Lua 5.4, KCP, jsmn, tomlc17
- **Author(s):** Copyright holders listed in THIRD_PARTY_NOTICES.md
- **Link:** https://opensource.org/licenses/MIT
- **Notice:** FaberHR runs as a separate OS process spawned by FaberOnline.exe, preserving clean MIT/BSD boundaries.

### BSD 3-Clause License (`BSD-3-Clause`)
- **Origin:** ReXGlue SDK, Xenia, Zstandard 1.5.7, Opus, MiniUPnPc
- **Author(s):** Tom Clay, Ben Vanik & Xenia, Meta Platforms, Xiph.Org, Thomas Bernard
- **Link:** https://opensource.org/licenses/BSD-3-Clause
- **Notice:** Requires retaining copyright notice, conditions list, and disclaimer in binary & source distributions.

### GPL-3.0-only (Chimera & OpenSauce) (`GPL-3.0-only`)
- **Origin:** custom_edition_behaviours.inc (SnowyMouse/chimera) & CE format refs (OpenSauce v4.0.0)
- **Author(s):** SnowyMouse (Kavawuvi), Kornner Studios (Kornman00)
- **Link:** https://www.gnu.org/licenses/gpl-3.0.html
- **Notice:** Explicitly compatible when combined with AGPL-3.0-or-later under AGPLv3 Section 13.

### CC0-1.0, CC BY 4.0, zlib, SIL OFL 1.1 & ISC (`Permissive / CC`)
- **Origin:** punpckhdq pre-Oct 2026 commits, Monocypher, Talking Timer, SDL3, Recast, Overpass, Lucide
- **Author(s):** Individual creators & upstream projects
- **Link:** https://github.com/SutlabSol/FaberSuite/blob/testing/THIRD_PARTY_NOTICES.md
- **Notice:** Full notices bundled inside Documentation/ (LICENSE.txt, THIRD_PARTY_NOTICES.md, *-LICENSE.txt).

## Github Policy

### SutlabSol/FaberSuite (FaberOnline + halostats.cc) (`AGPL-3.0-or-later`)
- **Origin:** PUBLIC SOURCE — AGPL-3.0-or-later
- **Author(s):** Shared: Hub C source, Lite DLL, Web/D1 source, CREDITS.MD, THIRD_PARTY_NOTICES.md
- **Link:** https://github.com/SutlabSol/FaberSuite
- **Notice:** NEVER share: retail .map/.iso/.xex, SPV3/Stubbs assets, Ed25519 private keys, OVERSEER/, or reach.exe.

### SutlabSol/OpenCE-Faber (FaberCE) (`AGPL-3.0-or-later`)
- **Origin:** PUBLIC SOURCE — AGPL-3.0-or-later (6,011 commits preserved)
- **Author(s):** Shared: full C89 engine source, FaberCE.exe, clean-room Forge/UI assets, LICENSE
- **Link:** https://github.com/SutlabSol/OpenCE-Faber
- **Notice:** NEVER share: retail Xbox/PC/MCC .map files, extracted tag caches, or user saves.

### SutlabSol/OpenForge (OpenForge Studio) (`AGPL-3.0-or-later`)
- **Origin:** PUBLIC SOURCE — AGPL-3.0-or-later (5,709 commits preserved)
- **Author(s):** Shared: full C89 source, OpenForge.exe, CREDITS.md, LICENSE
- **Link:** https://github.com/SutlabSol/OpenForge
- **Notice:** NEVER share: retail .map files, xbox_cache/ donor maps, or retail-ripped .ofpack packs.

### SutlabSol/FaberHR (Halo: Reach Wrapper) (`MIT`)
- **Origin:** WRAPPER SOURCE ONLY — MIT (+ BSD-3 ReXGlue/Xenia notices)
- **Author(s):** Shared: launcher_main.c, build.py, patches, docs, LICENSE (MIT), THIRD_PARTY_NOTICES.md
- **Link:** https://github.com/Dyotson/RecompiledHaloReach
- **Notice:** CRITICAL: NEVER commit or upload reach.exe, reach_*.dll, generated/ (translated game code), default.xex, or .map/.iso.

### FaberH2 / FaberH3 / FaberODST (Sister Repos) (`AGPL-3.0 / MIT`)
- **Origin:** LAUNCHER STUBS — Full LICENSE texts installed (AGPL-3.0 for H2/ODST, MIT for H3)
- **Author(s):** Shared: clean-room launcher & contract code only
- **Link:** https://github.com/SutlabSol/FaberSuite
- **Notice:** NEVER share: retail Halo 2 / Halo 3 / ODST discs, .xbe/.xex, or .map files.
