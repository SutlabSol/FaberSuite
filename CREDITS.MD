# Source Code, Transitive Git Lineage & Asset Credits (`CREDITS.MD` — FaberSuite v5.18.1)

This document is generated automatically from `port/fabersuite/credits_manifest.json`.
It traces direct dependencies, full transitive upstream Git ancestry, licenses, and GitHub sharing rules across every first-party engine, sister repo, and optional external client supported by **FaberSuite**.

## 1. Git Lineage

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| Halo CE Xbox Decomp (source/) | Xbox Build 01.01.14.2342 -> punpckhdq/halo (e830efbd, 2025-11-27, 90 commits, CC0-1.0 -> AGPL-3.0-or-later) -> bnunu/halo-1 -> OpenCommunityEdition/OpenCE (7cacd085, 6,011 commits / 89 authors) | Bungie, Gearbox (PC/CE v609), Saber/343i (MCC v13), punpckhdq, bnunu, OpenCE | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| OpenCE Core Contributors | punpckhdq/halo -> bnunu/halo-1 -> OpenCommunityEdition/OpenCE (6,011 commits in FaberCE, 5,709 in OpenForge) | Jonas Volman (3,345), MrBruh (674), chestahh/chester (443), Guven (142), Milenko (108), xshxdex98 (92), +83 contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE/graphs/contributors> |
| GulchCE (chestahh/GulchCE) | chestahh/GulchCE (commit 7d162125c) -> OpenCE -> FaberSuite | chester (chestahh) | AGPL-3.0-or-later | <https://github.com/chestahh/GulchCE> |
| thelinkin3000 & FaberCE Tree | OpenCE -> thelinkin3000 (522 commits) -> FaberCE (SutlabSol/OpenCE-Faber) | thelinkin3000, SutlabSol (Mota-Lev) & FaberCE Contributors | AGPL-3.0-or-later | <https://github.com/SutlabSol/OpenCE-Faber> |
| OpenH1 Xbox Audio Mixer & DSP | OpenH1/OpenH1 (commit 6750db5a) -> OpenCE -> FaberSuite | OpenH1 Contributors (incl. g0atbutt) | AGPL-3.0-or-later | <https://github.com/OpenH1/OpenH1> |
| Chimera, Invader, OpenSauce & Halo PC Restored | SnowyMouse/chimera + Kornner Studios/OpenSauce v4.0.0 + Aerocatia/halopc-restored -> OpenCE -> FaberSuite | SnowyMouse (Kavawuvi), Kornman00 / Sean Cooper, Aerocatia & Jessie | GPL-3.0-only / GPL-3.0 | <https://github.com/SnowyMouse/chimera> |
| Next-Gen Halo: Reach Recompilation Tree | Xenia (BSD-3) + XenonRecomp -> rexglue-sdk (bd833a2a, BSD-3) -> Dyotson/RecompiledHaloReach (329148b, MIT) -> FaberHR (5104c5a, MIT) | Ben Vanik (Xenia), Tom Clay (ReXGlue), Dyotson, SutlabSol | MIT / BSD-3-Clause | <https://github.com/Dyotson/RecompiledHaloReach> |

## 2. Suite & Games

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| FaberOnline Hub & FaberOnlineLite.dll | FaberOnline / FaberSuite (v5.18.1) over SDL3 + Clean-Room Assets | Mota-Lev / SutlabSol & FaberSuite Contributors | AGPL-3.0-or-later | <https://github.com/SutlabSol/FaberSuite> |
| FaberCE (Suite/FaberCE/FaberCE.exe) | SutlabSol/OpenCE-Faber <- thelinkin3000 <- OpenCE | Mota-Lev / FaberCE Contributors | AGPL-3.0-or-later | <https://github.com/SutlabSol/OpenCE-Faber> |
| OpenForge Map Studio (OpenForge.exe) | SutlabSol/OpenForge <- OpenCE (7cacd085) + GulchCE | Mota-Lev / OpenForge Contributors | AGPL-3.0-or-later | <https://github.com/SutlabSol/OpenForge> |
| Stubbs the Zombie Mode (Stubbs.exe) | FaberSuite <- OpenCE Confluence <- Aspyr / Wideload Halo Engine | Mota-Lev (Confluence), Wideload Games / Aspyr | AGPL-3.0-or-later | <https://github.com/SutlabSol/FaberSuite> |
| FaberHR (Halo: Reach Native Vulkan) | SutlabSol/FaberHR <- RecompiledHaloReach (MIT) <- ReXGlue (BSD-3) <- Xenia (BSD-3) | Mota-Lev / Dyotson / Tom Clay / Ben Vanik | MIT / BSD-3-Clause | <https://github.com/Dyotson/RecompiledHaloReach> |
| FaberH2 / FaberH3 / FaberODST | SutlabSol Sister Launcher Stubs (Planned OpenH2 / OpenH3 / OpenODST) | Mota-Lev / FaberSuite Contributors | AGPL-3.0 / MIT | <https://github.com/SutlabSol/FaberSuite> |
| HaloStats.cc (web/faberlive/) | SutlabSol/FaberSuite (Cloudflare Pages + D1) | Mota-Lev / FaberLive Contributors | AGPL-3.0-or-later | <https://halostats.cc> |

## 3. 3Rd-Party Libs

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| ReXGlue SDK (0.10.1 / bd833a2a) | rexglue/rexglue-sdk -> RecompiledHaloReach -> FaberHR | Tom Clay & ReXGlue Contributors | BSD-3-Clause | <https://github.com/rexglue/rexglue-sdk> |
| Xenia (xenia-canary) | xenia-canary/xenia-canary -> ReXGlue SDK -> FaberHR | Ben Vanik & Xenia Project Contributors | BSD-3-Clause | <https://github.com/xenia-canary/xenia-canary> |
| Recast & Detour (recastnavigation) | recastnavigation/recastnavigation -> FaberCE | Mikko Mononen | zlib License | <https://github.com/recastnavigation/recastnavigation> |
| SMAA (Subpixel Morphological AA) | iryoku/smaa -> OpenCE -> FaberSuite | Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro, Diego Gutierrez | MIT | <https://github.com/iryoku/smaa> |
| GT7 Tone Mapping (SIGGRAPH 2025) | Polyphony Digital Inc. -> OpenCE -> FaberSuite | Kenichiro Yasutomi, Kentaro Suzuki & Hajime Uchimura | MIT | <https://blog.selfshadow.com/publications/s2025-shading-course/> |
| DualSense Trigger Effects & PS5 HID | Nielk1 + SDL_hidapi_ps5.c -> OpenCE PR #549 -> GulchCE 7d162125c -> FaberSuite | John 'Nielk1' Klein, Sam Lantinga, PeterRichardsonGolf, chestahh | MIT / zlib | <https://github.com/chestahh/GulchCE> |
| SDL3 3.4.16 | libsdl-org/SDL -> OpenCE -> FaberSuite | Sam Lantinga & SDL Contributors | zlib License | <https://github.com/libsdl-org/SDL> |
| Microsoft Edge WebView2 SDK (1.0.4370.26) | Microsoft -> OpenCE -> FaberSuite | Microsoft Corporation | Microsoft WebView2 License | <https://developer.microsoft.com/microsoft-edge/webview2/> |
| Zstandard 1.5.7, zlib 1.3.2 & LZMA SDK | Meta / madler / ip7z -> OpenCE -> FaberSuite | Yann Collet (Meta), Jean-loup Gailly, Mark Adler, Igor Pavlov | BSD-3-Clause / zlib / PD | <https://github.com/facebook/zstd> |
| Monocypher 4.0.3, Mbed TLS 3.6.7 & KCP | LoupVaillant / Mbed-TLS / skywind3000 -> OpenCE -> FaberSuite | Loup Vaillant, Mbed TLS Contributors, Lin Wei | CC0-1.0 / BSD-2 / Apache-2 / MIT | <https://github.com/LoupVaillant/Monocypher> |
| Expat, Tomlc17, jsmn, Lua 5.4, Opus & MiniUPnPc | Vendored via OpenCE -> FaberSuite | James Clark, CK Tan, Serge Zaitsev, PUC-Rio, Xiph.Org, Thomas Bernard | MIT / BSD-3-Clause | <https://github.com/cktan/tomlc17> |
| stb, bcdec, nanosvg, qrcodegen, libtiff & musl-math | nothings / iOrange / memononen / nayuki / musl -> OpenCE -> FaberSuite | Sean Barrett, Sergii Kudlai, Mikko Mononen, Project Nayuki, Rich Felker | MIT / Public Domain / zlib | <https://github.com/nothings/stb> |

## 4. Community & Art

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| Talking Timer Voice (talking-timer.bin) | Rose on Toast (relayed by Luke Smith) -> OpenCE -> FaberSuite | Rose on Toast (NyxFinSharkCat) | CC BY 4.0 | <https://creativecommons.org/licenses/by/4.0/> |
| High-Res HUD & Reticles (port/assets/hud) | Aerocatia & Jessie (Halo PC Restored) -> MrBruh -> OpenCE -> FaberSuite | MrBruh (reference photos: Aerocatia) | AGPL-3.0 / OpenCE | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Icons, Buttons, Cursor & 4K Halo Logo | AUTHORS.md -> OpenCE -> FaberSuite | ORION, saulob, pugzysixtyfour, NinjaMilez, puginatux, Al. Lopez | AGPL-3.0 / MIT | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Fonts: Overpass & OpenCE (Newtown) | Red Hat / Roger White (1994) -> OpenCE -> FaberSuite | Red Hat & Delve Withrington; Roger White | SIL OFL 1.1 / Public Domain | <https://github.com/RedHatOfficial/Overpass> |
| Lucide Icons (1.53.0), Surge AI & dwyl Wordlists | lucide.dev / Surge AI / dwyl -> OpenCE -> FaberSuite | Lucide Contributors, Surge AI, dwyl | ISC / MIT / Unlicense | <https://lucide.dev> |
| Hub Banners & Community Screenshots | LittleHelper + Official Steam Press Media (Halo MCC & Stubbs) | LittleHelper, Halo Studios / Microsoft, Wideload Games / Aspyr | Supplied / Official Press | <https://github.com/SutlabSol/FaberSuite> |

## 5. External

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| OpenCE (Upstream Edition) | Xbox 2342 -> punpckhdq/halo -> bnunu/halo-1 -> OpenCommunityEdition/OpenCE | OpenCE Contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| Halo: Content Evolved | OpenCE -> thelinkin3000 -> Watanoge/halo-content-evolved | Watanoge, thelinkin3000 & OpenCE Contributors | AGPL-3.0-or-later | <https://github.com/Watanoge/halo-content-evolved> |
| ChupathingyCE | OpenCE -> ChupathingyCE/chupathingyce | ChupathingyCE Contributors | AGPL-3.0-or-later | <https://github.com/ChupathingyCE/chupathingyce> |
| Halo SPV3 Mode | CMT SPV3 Distribution -> OpenCE Launchpad -> FaberSuite | Custom Mapping Team (Masterz1337 & SPV3 Contributors) | Community Mod (BYO) | <https://github.com/HaloSPV3/SPV3> |
| Mantle CS (Portable 3D World & Tag Studio) | Sutlab Solutions -> Mantle CS Portable | Sutlab Solutions / Mantle CS Contributors | Freeware (Zero DRM) | <https://mantlecs.com/#downloads> |

## 6. Licenses

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| GNU AGPL v3.0 (Primary Suite License) | FaberOnline Hub, FaberOnlineLite.dll, FaberCore, Stubbs, FaberCE, OpenForge, HaloStats.cc, FaberH2, FaberODST | Free Software Foundation (2007) | AGPL-3.0-or-later | <https://www.gnu.org/licenses/agpl-3.0.html> |
| MIT License (FaberHR & Permissive Libs) | FaberHR wrapper, FaberH3 stub, RecompiledHaloReach, SMAA, GT7, Expat, Lua 5.4, KCP, jsmn, tomlc17 | Copyright holders listed in THIRD_PARTY_NOTICES.md | MIT | <https://opensource.org/licenses/MIT> |
| BSD 3-Clause License | ReXGlue SDK, Xenia, Zstandard 1.5.7, Opus, MiniUPnPc | Tom Clay, Ben Vanik & Xenia, Meta Platforms, Xiph.Org, Thomas Bernard | BSD-3-Clause | <https://opensource.org/licenses/BSD-3-Clause> |
| GPL-3.0-only (Chimera & OpenSauce) | custom_edition_behaviours.inc (SnowyMouse/chimera) & CE format refs (OpenSauce v4.0.0) | SnowyMouse (Kavawuvi), Kornner Studios (Kornman00) | GPL-3.0-only | <https://www.gnu.org/licenses/gpl-3.0.html> |
| CC0-1.0, CC BY 4.0, zlib, SIL OFL 1.1 & ISC | punpckhdq pre-Oct 2026 commits, Monocypher, Talking Timer, SDL3, Recast, Overpass, Lucide | Individual creators & upstream projects | Permissive / CC | <https://github.com/SutlabSol/FaberSuite/blob/testing/THIRD_PARTY_NOTICES.md> |

## 7. Github Policy

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| SutlabSol/FaberSuite (FaberOnline + halostats.cc) | PUBLIC SOURCE — AGPL-3.0-or-later | Shared: Hub C source, Lite DLL, Web/D1 source, CREDITS.MD, THIRD_PARTY_NOTICES.md | AGPL-3.0-or-later | <https://github.com/SutlabSol/FaberSuite> |
| SutlabSol/OpenCE-Faber (FaberCE) | PUBLIC SOURCE — AGPL-3.0-or-later (6,011 commits preserved) | Shared: full C89 engine source, FaberCE.exe, clean-room Forge/UI assets, LICENSE | AGPL-3.0-or-later | <https://github.com/SutlabSol/OpenCE-Faber> |
| SutlabSol/OpenForge (OpenForge Studio) | PUBLIC SOURCE — AGPL-3.0-or-later (5,709 commits preserved) | Shared: full C89 source, OpenForge.exe, CREDITS.md, LICENSE | AGPL-3.0-or-later | <https://github.com/SutlabSol/OpenForge> |
| SutlabSol/FaberHR (Halo: Reach Wrapper) | WRAPPER SOURCE ONLY — MIT (+ BSD-3 ReXGlue/Xenia notices) | Shared: launcher_main.c, build.py, patches, docs, LICENSE (MIT), THIRD_PARTY_NOTICES.md | MIT | <https://github.com/Dyotson/RecompiledHaloReach> |
| FaberH2 / FaberH3 / FaberODST (Sister Repos) | LAUNCHER STUBS — Full LICENSE texts installed (AGPL-3.0 for H2/ODST, MIT for H3) | Shared: clean-room launcher & contract code only | AGPL-3.0 / MIT | <https://github.com/SutlabSol/FaberSuite> |
