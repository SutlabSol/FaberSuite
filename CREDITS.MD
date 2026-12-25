# Source Code, Transitive Lineage & Asset Credits (`CREDITS.MD` — FaberSuite v5.10.0)

This document is generated automatically from `port/fabersuite/credits_manifest.json`.
It tracks both direct dependencies and full transitive upstream ancestry across every first-party engine and optional external client supported by **FaberSuite**.

## 1. Suite & Core

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| FaberSuite Hub Launcher (port/fabersuite/) | FaberOnline / FaberSuite (v5.10.0) built over SDL3 + Clean-Room Assets (ASSET_PROVENANCE.json) | Mota-Lev / FaberSuite Contributors | AGPL-3.0-or-later | <https://github.com/SutlabSol/FaberSuite> |
| FaberCE (Suite/FaberCE/FaberCE.exe) | FaberSuite <- OpenCE (OpenCommunityEdition/OpenCE) | Mota-Lev / FaberCE Contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| OpenForge Map Studio (Suite/OpenForge/OpenForge.exe) | FaberSuite <- OpenForge <- OpenCE | Mota-Lev / OpenForge Contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| Stubbs the Zombie Mode (Suite/Stubbs/Stubbs.exe) | FaberSuite <- OpenCE Confluence <- Aspyr / Wideload Halo Engine | Mota-Lev (Confluence), Wideload Games / Aspyr | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| FaberLive Ecosystem (halostats.cc) | FaberSuite <- HaloStats Web + D1 Security Architecture | Mota-Lev / FaberLive | AGPL-3.0-or-later | <https://halostats.cc> |

## 2. Upstream Lineage

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| Halo: Combat Evolved Xbox Decomp / Native Engine (source/) | Xbox Build 2342 (Bungie) -> punpckhdq/halo -> bnunu/halo-1 -> OpenCommunityEdition/OpenCE -> FaberSuite | Bungie, punpckhdq, bnunu, OpenCE Contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| OpenCE Base Port & Netcode (port/, tools/) | bnunu/halo-1 -> OpenCommunityEdition/OpenCE -> FaberSuite | OpenCE Contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| OpenH1 Xbox Audio Mixer & DSP (dsound_sdl.c, dsound_xbox_*.inl) | OpenH1/OpenH1 (commit 6750db5a) -> OpenCE -> FaberSuite | OpenH1 Contributors (incl. g0atbutt) | AGPL-3.0-or-later | <https://github.com/OpenH1/OpenH1> |
| Chimera CE Map Hacks Table (custom_edition_behaviours.inc) | SnowyMouse/chimera -> OpenCE -> FaberSuite | SnowyMouse & Chimera Contributors | GPL-3.0-only | <https://github.com/SnowyMouse/chimera> |
| Halo SPV3 Mode Support | CMT SPV3 Distribution -> OpenCE Launchpad -> FaberSuite | Custom Mapping Team (Masterz1337 & SPV3 Contributors) | Community Mod (Bring Your Own Assets) | <https://github.com/HaloSPV3/SPV3> |

## 3. External Clients

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| OpenCE (Upstream Edition) | Xbox 2342 -> punpckhdq/halo -> bnunu/halo-1 -> OpenCommunityEdition/OpenCE | OpenCE Contributors | AGPL-3.0-or-later | <https://github.com/OpenCommunityEdition/OpenCE> |
| Halo: Content Evolved | OpenCE -> thelinkin3000 -> Watanoge/halo-content-evolved | Watanoge, thelinkin3000 & OpenCE Contributors | AGPL-3.0-or-later | <https://github.com/Watanoge/halo-content-evolved> |
| ChupathingyCE | OpenCE -> ChupathingyCE/chupathingyce | ChupathingyCE Contributors | AGPL-3.0-or-later | <https://github.com/ChupathingyCE/chupathingyce> |
| Mantle CS (Portable 3D World, BSP & Tag Studio) | Sutlab Solutions -> Mantle CS Portable (Stable / Beta) | Sutlab Solutions / Mantle CS Contributors | Freeware (Zero DRM, Portable Distribution) | <https://mantlecs.com/#downloads> |

## 4. Community & Art

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| App & Window Icons (port/assets/icon) | AUTHORS.md -> OpenCE -> FaberSuite | ORION | OpenCE Project | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Controller A/B/X/Y Button Art (port/assets/buttons) | AUTHORS.md -> OpenCE -> FaberSuite | saulob | OpenCE Project | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| High-Res HUD & Reticles (port/assets/hud) | AUTHORS.md -> OpenCE -> FaberSuite | MrBruh (reference photos: Aerocatia) | OpenCE Project | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Menu Mouse Cursor (port/assets/cursor) | AUTHORS.md -> OpenCE -> FaberSuite | pugzysixtyfour | OpenCE Project | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Main Menu Halo Vector Logo (port/assets/menus/svg) | AUTHORS.md -> OpenCE -> FaberSuite | NinjaMilez | OpenCE Project | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Switch Shared Shader Keys & Gamepad Pack | AUTHORS.md & Third-Party Art -> OpenCE -> FaberSuite | puginatux (keys.dkk), Al. Lopez (Gamepad Asset Pack) | OpenCE Project / MIT | <https://github.com/OpenCommunityEdition/OpenCE/blob/main/AUTHORS.md> |
| Surge AI Profanity Wordlist & English Words | Surge AI / dwyl -> OpenCE -> FaberSuite | Surge AI, dwyl & Contributors | MIT / Unlicense | <https://huggingface.co/datasets/mmathys/profanity> |
| FaberSuite Hub Screenshots (FaberCE & Content Evolved) | Community Contributor -> FaberSuite (port/fabersuite/art/) | LittleHelper | Supplied for FaberSuite | <https://github.com/SutlabSol/FaberSuite> |
| Authentic Edition Art & Custom Game Presets | Halopedia / HaloSPV3 / Steam App 7800 / ChupathingyCE / Wikimedia / NASA | Halopedia, HaloSPV3, Wideload Games, ChupathingyCE, Wikimedia Commons & NASA/STScI | CC-BY-SA / Public Domain / Official Press Media | <https://commons.wikimedia.org/> |

## 5. 3Rd-Party Libs

| Component | Origin & Transitive Chain | Author(s) | License | Upstream Link |
| --- | --- | --- | --- | --- |
| SDL3 3.4.16 | libsdl-org/SDL -> OpenCE -> FaberSuite | Sam Lantinga & SDL Contributors | zlib License | <https://github.com/libsdl-org/SDL> |
| Microsoft Edge WebView2 SDK (1.0.4370.26) | Microsoft -> OpenCE -> FaberSuite | Microsoft Corporation | Microsoft WebView2 License | <https://developer.microsoft.com/microsoft-edge/webview2/> |
| Zstandard 1.5.7 & zlib 1.3.2 & LZMA SDK | Meta / madler / ip7z -> OpenCE -> FaberSuite | Meta Platforms, Jean-loup Gailly, Mark Adler, Igor Pavlov | BSD-3-Clause / zlib / Public Domain | <https://github.com/facebook/zstd> |
| Monocypher 4.0.3, Mbed TLS & KCP | LoupVaillant / Mbed-TLS / skywind3000 -> OpenCE -> FaberSuite | Loup Vaillant, Mbed TLS Contributors, Lin Wei | BSD-2-Clause / CC0-1.0 / Apache-2.0 / MIT | <https://github.com/LoupVaillant/Monocypher> |
| Expat, Tomlc17, jsmn, Lua 5.4, Opus, MiniUPnPc | Vendored via OpenCE -> FaberSuite | James Clark, CK Tan, Serge Zaitsev, PUC-Rio, Xiph.Org, Thomas Bernard | MIT / BSD-3-Clause | <https://github.com/cktan/tomlc17> |
| stb_truetype, stb_vorbis, bcdec, nanosvg, qrcodegen, libtiff, musl-math | nothings / iOrange / memononen / nayuki / musl -> OpenCE -> FaberSuite | Sean Barrett, iOrange, Mikko Mononen, Project Nayuki, Sam Leffler, musl Contributors | MIT / Public Domain / zlib / libtiff | <https://github.com/nothings/stb> |
| Fonts & Icons (Overpass, Newtown/OpenCE, Lucide) | Red Hat / Roger White / Lucide -> OpenCE -> FaberSuite | Red Hat & Delve Withrington, Roger White, Lucide Contributors | SIL OFL 1.1 / Public Domain / ISC | <https://github.com/RedHatOfficial/Overpass> |
