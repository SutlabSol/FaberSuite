# Changelog

## [6.4.3] - FaberOnline v6.4.3
- **SPV3 / FaberCore UI Cleanup (`menu_functions.c`, `menu_tags.c`):** Removed the top-right `faber_logo` watermark, hid the `<missing string>` row (`multiplayer_type_create_local_item`) and closed its `y=281` vertical gap in SPV3's `STANDARD` menu, removed `SERVICE RECORD` (`multiplayer_button_service_record`) from SPV3's button bars, and bound `patch_spv3_map_preview`'s 32-frame bitmap group to `multiplayer_type_select/mp_map_select/mp_map_right_pic` as well.
- **SPV3 Firefight Thumbnails & Solo Arenas (`launchpad_art.c`, `menu_tags.c`, `menu_functions.c`):** Added real `ui.yelo` campaign art fallbacks for **Beach** (`missions[4]`), **Tower Valley** (`missions[2]`), and **Keyes Lift** (`missions2[3]`) with proper crop bounds, and extended SPV3 Solo Firefight (`ff_location_select_list` + `spv3_location_options2`) to expose playable **Tower Valley** and **Keyes Lift** entries while preserving all 5 native description frames verbatim.

## [6.4.2] - FaberOnline v6.4.2
- **FaberBlamDecomp Mode Toggle (Halo 3, ODST & Reach):** Upgraded the Desktop and Big Picture play-mode segmented toggle to support **`Modern | Classic Xbox | Decomp`** (`play_variant_c` / `play_variant_idx = 2`) whenever `Suite\FaberH3\Decomp\halo3_native.exe`, `Suite\FaberODST\Decomp\odst_native.exe`, or `Suite\FaberHR\Decomp\reach_native.exe` is staged. Wired clean Decomp launch args (removing stray `--mode` args), allowed `faberhr` in `fs_config.c`, and refreshed edition status immediately on switch.
- **Persistent `GAME MAPS` & MCC Root Self-Healing:** Automatically normalizes accidental child subfolders (`\maps`, `\spv34_maps`, `\halo3_xbox360`, `\halo2`, etc.) on config load, save, and link across `fs_config.c`, `fs_editions.c`, `fs_importers.c`, and `fs_setup.c`. Falls back to Steam MCC auto-detection if `mcc_root_override` lacks a game's subfolder, recognizes any game's data inside `resolve_effective_maps_root`, adds `<suite_root>\GAME MAPS\<xsub>` fallback for Decomp `default.xex`, passes resolved absolute paths to `fs_menu_scene_set_roots`, and splits Settings → Install & Setup into explicit **Set GAME MAPS** and **Set MCC Folder** buttons with live displayed paths.
- **Restored SPV3.4 in v6 Library:** Bumped `FS_UI_MAX_GAMES` from `8` to `9`, placed **SPV3.4** (`FS_ED_SPV3`) right below Halo CE with generated hero/poster art, and updated all game-index/rank/ribbon/achievement lookup tables cleanly.

## [6.4.1] - FaberOnline v6.4.1
- **Startup Intro Auto-Advance Fix (`fs_intro.c`):** Flushed the pre-decoded SDL3 intro `SDL_AudioStream` (`SDL_FlushAudioStream`) so residual resampler bytes no longer keep `SDL_GetAudioStreamQueued() > 0` after the video ends, and updated `fs_intro_tick()` to fall back to the wall clock at EOF/stalled audio and exit cleanly into the main FaberOnline Hub with zero input required.

## [6.4.0] - FaberOnline v6.4.0
- **Nixie Workshop Opening Video (`fs_intro.{h,c}`):** Enabled the new 7.80s `1280×720` H.264 + 48kHz stereo AAC startup video (`Suite/HubAssets/ui/media/faberonline_intro.mp4`) featuring the 1970s garage workshop, stormy Tesla coil lightning strike, live current-reactive CRT oscilloscope, overhead Edison bulb blowout, and glowing `FABERONLINE` Nixie tubes with loose-cable `N`/`A` flicker.
- **Native Windows Media Foundation Playback:** Replaced the retired monolith procedural intro with delay-loaded `IMFSourceReader` video/audio decoding (`XRGB8888` streaming texture, Windows N safe DLL probing), pre-decoded stereo `SDL_AudioStream` audio-clock sync, smooth 0.35s fade-out into the v6 RmlUi Hub, full aspect-fit scaling, and click/key/gamepad skip support (with `--skip-intro` and `--preview-intro <seconds>` preserved).

## [6.3.1] - FaberOnline v6.3.1
- **Live Population Privacy Hardening:** Coarsened `halostats.cc` `/api/population` coordinate bucketing from `1.5°` to `2.0°` (~220 km), added a persisted **Share Approximate Region on Live Population Map** opt-out toggle in **Settings → Account** (`social.live_population_share`, forwarded to child games via `HALO_POPULATION_OPT_OUT=1`), and added a concise privacy disclosure in **Settings → About**.
- **FaberH2 v0.19.0 / Engine v0.59.0 Staging:** Includes Halo 2 UI emblem & nameplate alignment, expanded chamfered Live Population World Map with native `bungie.net` badge overlap, MCC v13 128-byte geometry cache alignment & 2× HD UI bitmap scaling fixes, MCC action prompt glyph remapping, dual Xbox ISO / MCC first-launch setup, and `[MCC]`/`[XBOX]` lobby content-family tags.

## [6.3.0] - FaberOnline v6.3.0
- **Theme Logo Switcher Icon Button:** Replaced the topbar `"Theme: <Name>"` text pill in both Desktop and Big Picture modes with a compact icon button displaying the active theme's logo (`classic_blades_dark`, `classic_blades_light`, `halo_ce`, `halo_2`, `halo_3`, `odst`, `reach`); clicking cycles themes and immediately swaps the logo.
- **Live Menu Ambience Toggle & Halo 1 Pilot (`fs_menu_scene.{h,c}`):** Added a play/slash toggle button beside the theme logo (OFF by default with a red diagonal slash; active play icon when ON; dimmed when unavailable for the selected theme or missing game files). For the **Halo CE** theme with linked retail `ui.map` (Xbox v5 self-contained or PC/CE v7/v609 + `bitmaps.map`/`sounds.map`), FaberOnline extracts and caches **real main menu music** (`sound\music\title1\in` + `sound\music\title1\loops` via Xbox ADPCM / `stb_vorbis`) and **real 3D main menu assets** (`sky\sky_ui\sky_ui` + `scenery\halo\halo`) read-only under `%LOCALAPPDATA%\FaberOnline\cache\game_assets\halo_ce\menu_scene\`, streaming the music seamlessly via `fs_audio.{h,c}` and rendering the animated Halo ringworld + Threshold behind frosted UI panels at 60 fps via SDL3 `SDL_RenderGeometry`.

## [6.2.0] - FaberOnline v6.2.0
- **Shared Emblem & Nameplate Sub-Tab:** Separated global identity (**Emblem & Nameplate**, SPARTAN sub-tab `2`) out of per-game armor menus so users configure it once across Halo CE, Halo 2, Halo 3, ODST, Reach, and the In-Game Overlay with large previews and zero duplication.
- **Spacious Per-Game Armor Hall & Persistent 3D Asset Cache (`fs_model3d.{h,c}`):** Added a dedicated **Armor Hall** (SPARTAN sub-tab `3`) featuring a real 3D Spartan/Elite model on the left (`< Rotate | Reset | Rotate >`) and a spacious 2-column grid of per-game armor options on the right. Added persistent zlib-compressed `"F3D1"` binary mesh+texture caching under `%LOCALAPPDATA%\FaberOnline\cache\game_assets\halo_ce\models\slot_<0|1|2>.f3d` and a 300×400 studio PNG preview renderer (`fs_model3d_render_preview_png`, max 1 rolling preview PNG per game) plus MCC `halo1\maps` fallback root scanning.
- **Strict Linked-Files Gating:** Per-game armor options and 3D models are strictly locked behind whether that game's actual retail game files / maps are linked (`is_game_files_linked`), with a clean **Link Game Files** folder picker (`FS_UI_CMD_LINK_GAME_FILES`) and **Rescan & Build Asset Cache** button right inside Armor Hall and Settings → Install & Setup.

## [6.1.1] - FaberOnline v6.1.1
- **Desktop vs Big Picture Tab Sound:** `fs_switch_hub_panel` now plays crisp `FS_SFX_CLICK` in Desktop mode while keeping `FS_SFX_BLADE_LEFT`/`FS_SFX_BLADE_RIGHT` exclusively for Big Picture blades (and legacy UI), eliminating double-play in `FS_UI_CMD_NAV_TAB`.
- **Classic Blades Big Picture Layout & 240ms Horizontal Slide:** Replaced stretched pre-baked curved PNG spines with clean CSS-curved colored Xbox blade spines (`.blade-c0`..`.blade-c5`, `.blade-left`/`.blade-right`), centered vertical labels (`transform-origin: 50% 50%`), and a smooth 240ms cubic ease-out horizontal accordion blade slide across all 6 blades.
- **Nameplate Banner Export & Rendering:** Added `fs_cosmetics_export_nameplate_png` (checks `cosmetics_cache` PNG, local web PNG, `.fnp` decode, then queues remote download + metallic banner fallback) and rendered `nameplate_decorator` with dark contrast scrim across Desktop topbar, SPARTAN preview, Big Picture topbar, and In-Game Overlay.
- **Fixed Achievement Preview Icons:** Wrapped `data-for` on `<span class="ach-tile-wrap">` around `<img class="ach-tile">` in `desktop.rml` so RmlUi renders all 5 unlocked/locked icons instead of blank white squares; normalized backslashes to forward slashes in `fs_cosmetics` and `fs_game_asset_cache` and expanded `.xex`/`.spa` scan to `Decomp/`, `Xbox360/`, `Content/`, and `Game/` (`.scan_v2`).
- **Per-Game Armor & Shared Emblem/Nameplate Editor:** Added authentic per-game armor option schemas mirroring `mcc_catalog.js` (`Halo CE`, `Halo 2`, `Halo 3`, `Halo 3: ODST`, `Halo: Reach`) with game selector pills, install gating, and overlay auto-selection (`FS_UI_CMD_SET_ARMOR_GAME`, `FS_UI_CMD_STEP_GAME_ARMOR`), paired with shared Emblem & Nameplate controls.

## [6.1.0] - FaberOnline v6.1.0
- **Real User Emblem Avatars & Minimal Geometric Placeholders:** Replaced the AI-generated Spartan avatar with the user's real configured emblem PNG exported to `%LOCALAPPDATA%\FaberOnline\cache\emblems\` (with matching friend emblems when synced), and replaced AI-generated rank/achievement icons with clean minimal geometric placeholders (`tools/generate_minimal_ui_placeholders.py`) shown only until real assets are cached locally.
- **Zero Fake Data Across Hub Views:** Removed all hardcoded Service Record K/D, playtime, last-played dates, `k_peers` fake leaderboard entries, `k_posts` fake community posts, `k_ws` fake fallback workshop items, and `dump_headless` mock friends/lobbies/chats; added clean empty states when offline or unplayed. Production `halostats.cc` D1 was intentionally left untouched.
- **BYOD Local Game-Asset Cache (`fs_game_asset_cache.{h,c}`):** Added read-only local asset extraction and caching (including Xbox 360 `.xex`/`.spa` XDBF embedded PNG scanning with strict `<=128 MiB` source and `<=256 KiB` PNG `IHDR`/`IEND` validation) into `%LOCALAPPDATA%\FaberOnline\cache\game_assets\`, wired into rank emblems, achievement icons, and armor previews.
- **Install Gating & `installed_games` Friend Filtering:** Synced `installed_games` through `halostats.cc` `POST /api/social` heartbeats (`social.js`), filtered each game's **FRIENDS WHO PLAY** card strictly to friends with that game installed or active, dimmed uninstalled sidebar dots, replaced `PLAY` with `INSTALL / SETUP`, and gated Options / Mode toggle / Service Record / Achievements until installed.
- **Inline Theater Clips Modal & Unified Armor/Emblem Editor:** Replaced blind `FaberTheater.exe` launch on profile/game Theater clicks with an inline Theater Clips & Replays modal featuring **Preview / Play** and an optional **Open FaberTheater App** button. Added **SPARTAN -> Armor & Emblem** (sub-tab `2`) and overlay tab **`ARMOR`** (tab `5`), routing in-game customization requests directly there.
- **Rounded Segmented Toggle Fix:** Fixed square corners on the green active overlay of the Modern / Classic Xbox toggle (`.seg-group` / `.seg-pill.active` in `base.rcss`) across all 7 themes.

## [6.0.2] - FaberOnline v6.0.2
- **Steam-Inspired Theme-Matched Achievements Modal:** Added a `View Achievements` button inside the Desktop `ACHIEVEMENTS` card opening a full theme-matched popup (Light/Dark Classic Blades + all 5 Halo themes) showing unlocked vs locked status, medallion icons, Gamerscore, unlock requirement descriptions, and `All / Unlocked / Locked` filters.
- **Strictly Per-Game Achievements & Activity Catalogs:** Replaced shared/hardcoded activity entries with authentic per-game achievement catalogs mirrored from `halostats.cc` (`mcc_catalog.js`) for Halo CE, Halo 2, Halo 3, ODST, Reach, OpenForge, Theater, and Stubbs.
- **Restructured 6-Tab Navigation (Zero Duplicate Tabs):** Elevated `LEADERBOARD` to its own dedicated tab (`0: PLAY`, `1: LOBBIES`, `2: LEADERBOARD`, `3: SPARTAN`, `4: COMMUNITY`, `5: FIRETEAM`), placed `Workshop` as a sub-tab under `COMMUNITY` alongside the shared Feed & Media showcase, and gave `SPARTAN` its own dedicated `Season & Armory Unlocks` sub-tab instead of jumping tabs.
- **In-Game Overlay Nameplate Rank Scope:** Scoped the `[Alt+F1]` overlay nameplate strictly to the player's **Unified Service Rank (`SR`)** plus the **applicable rank emblem/title for the currently running game**.
- **Big Picture Blade & Theme Fixes + Aspect-Safe Hero Banners:** Stopped 60fps `data-for` DOM rebuilds via FNV-1a snapshot hashing (fixing dropped clicks), fixed SDL3 right/middle mouse button mapping, synced pixel dimensions on fullscreen transitions, removed Xbox 3D tube spine bleed from all 5 Halo themes in Big Picture, replaced stretched `<img>` banners/backdrops/posters with RmlUi `cover` image decorators, and added `port/fabersuite/ui/` files as implicit Ninja dependencies on `suite_stage`.

## [6.0.1] - FaberOnline v6.0.1
- **100% Real AI-Generated UI Image Assets:** Replaced all code-drawn Pillow UI sprites/gradients/shapes with real generated artwork via `tools/install_generated_ui_assets.py` (slicer-only, zero `ImageDraw`): 7 unique 16:9 theme backdrops (`classic_blades_dark`, `classic_blades_light`, `halo_ce`, `halo_2`, `halo_3`, `odst`, `reach`), studio-lit Spartan helmet avatar, metallic rank emblem crests (`ce`, `h2` 1–50, `h3`, `odst`, `reach`, `sr`), beveled achievement medallions (unlocked + desaturated locked), and 6 glossy 3D brushed-metal curved console blade spines.
- **Retired Legacy Code-Generated Art & Runtime Overhead:** Deleted `intro_*.png`, `intro_studio_bg.jpg`, `bg_forerunner.jpg`, `tools/generate_monolith_intro_assets.py`, and `tools/generate_v6_ui_assets.py`; stopped staging `Suite/HubAssets/art/` and `Suite/OverlayThemes/` in `windows_build.py` & `ci_build.py`; skipped `fs_art_init()` in v6 mode; removed version string from the window title bar.
- **Font & Proportional DPI Scaling Overhaul:** Switched `fs_rml_font_stb.cpp` to `stbtt_ScaleForMappingEmToPixels` with `1024×1024` glyph atlases for `>= 28px`, enlarged all RCSS font sizes to match the approved renders, fixed DPI mouse coordinate scaling (`SDL_GetWindowSize` vs `SDL_GetWindowSizeInPixels`), and enabled proportional `dp` scaling across 720p/1080p/1440p/4K viewports.
- **Bug Sweep & Complete Interactive Parity:** Populated all 6 Big Picture blades (`PLAY`, `LOBBIES`, `WORKSHOP`, `SPARTAN`, `COMMUNITY`, `FIRETEAM`), all 5 In-Game Overlay tabs (`FRIENDS`, `PARTY`, `LOBBIES`, `CHAT`, `RECORD`), full `Settings` tabs (`Appearance`, `Audio & Voice`, `Account`, `About`), Per-Game Service Record Detail Modal, `JOIN`/`INVITE`/toast wiring, gamepad left-stick & keyboard shortcuts, cached WIC factory, and crisp `:hover` states.

## [6.0.0] - FaberOnline v6.0.0
- **Unified RmlUi 6.1 (MIT) + SDL3 UI Overhaul:** Replaced immediate-mode Hub and overlay rendering with a single HTML/CSS (`RML` + `RCSS`) engine powered by RmlUi 6.1, `SDL_Renderer`, WIC image decoding, and `stb_truetype` font atlasing (zero FreeType dependency). Added clean cross-platform seams (`fs_platform.h`, `fs_backend_api.h`). Kept `--legacy-ui` fallback flag available.
- **Opening Intro Animation Disabled by Default:** Set `skip_startup_intro = 1` and bypassed automatic `fs_intro` boot animation/audio on normal launch until redesigned (`--preview-intro` preserved for CLI inspection).
- **7 Live-Switchable Themes + Asset Kit (`tools/generate_v6_ui_assets.py`):** Added `classic_blades_dark`, `classic_blades_light` (neutral non-Halo backdrops with distinct colored text-only curved blade spines & desktop tab accents), `halo_ce`, `halo_2`, `halo_3`, `odst` (VISR), and `reach` (plus drop-in slots for `stubbs` and `spv3`), restyling Desktop, Big Picture, and Overlay together. Added optional Auto-Match Game Theme toggle and BYOD local background scanner (`fs_bg_extractor.{h,c}`).
- **Steam-Inspired Game Pages, Text-Only Big Picture Blades & Left Side-Opening Overlay:** Built unobstructed `16:5` Hero Banner Game Pages with inline action/stats bar, per-game rank card, `Live Lobbies`, clean `Activity`, `Friends Who Play`, and `Achievements` icon grid. Updated Big Picture Mode to clean vertical text-only blade spines (no numbers or icons). Converted the `[Alt+F1]` overlay into a left-edge side-opening drawer anchored to live game client rect on every show call, permanently resolving first-launch sizing issues while keeping `FaberOnlineLite.dll` ABI `1U` frozen. All technical/version/renderer info lives solely under `Settings → About`.
- **Dual-Layer Progression & MW3-Style Cross-Game Legacy Rank Ribbon:** Added deterministic native per-game ranks (`ce`, `h2` 1–50, `h3`, `odst` VISR Firefight/Vidmaster tiers, `reach` cR), Unified FaberOnline Service Rank (`SR 1–152`) feeding Credits & Season unlocks, `SPARTAN` Service Record screen with 5-slot `Legacy Game Ranks` showcase + `In-Lobby Nameplate Preview`, and additive `halostats.cc` API rank support (`web/faberlive/functions/_lib/ranks.js`, `/api/stats`, `/api/game_hubs`, `tests/ranks.test.mjs`).

## [5.23.4] - FaberOnline v5.23.4
- **Fix Pure Xbox / Xbox 360 Launch Gate PID:** Always pass `HALO_SUITE_LAUNCH_PID` (keeping `HALO_FABERLIVE_OVERLAY` and `HALO_FABERLIVE_OVERLAY_PID` cleared in pure Xbox mode) so launching Xbox Halo 2 no longer fails the Suite gate and spawns a second `FaberOnline.exe` instance.

## [5.23.3] - FaberOnline v5.23.3
- **Prominent MCC Folder Link Controls:** Added a direct `LINK MCC DIR` button on Halo 2 / H3 / ODST / Reach Play panels in `fs_main.c` and a `SET MCC DIR` button on the `HALO MAPS` Health card in `fs_setup.c` (plus status line `MCC H2: READY / NOT SET`), and routed `SETTINGS` on next-gen editions straight to the `IMPORTERS` view.

## [5.23.2] - FaberOnline v5.23.2
- **Fix Settings & Importers Wheel Scroll-Through:** Consume mouse-wheel events when the Settings & Importers drawer (`active_drawer == 2`) is open so scrolling never moves the game list behind the modal.
- **Rework Settings & Importers Toggle Bar UI:** Replaced rainbow pastel pill buttons with a unified, legible dark-slate panel featuring clear `GENERAL` and `COSMETICS` section labels and consistent emerald/theme-accent active states.
- **Add MCC Halo 2 Directory Selector:** Added `SET MCC DIR` (with `AUTO` reset) in Importers Section 1, allowed direct `h2_maps_win64_dx11` overrides in `fs_detect_mcc_game_dir`, and passed `HALO_MCC_H2_MAPS` / `HALO_MCC_ROOT` to `FaberH2`.

## [5.23.1] - FaberOnline v5.23.1
- **Fix MIT Decomp / Clean Beta False-Update Loop:** Skip legacy GitHub release comparisons in `fs_updater.c` and `fs_downloads.c` for local `(MIT DECOMP)` and `(CLEAN BETA)` editions so Halo 3 and ODST stop perpetually showing `v0.6.0 -> v0.10.8`.
- **Sync `FaberTheater` Auto-Record Setting:** Mirror Hub `theater_auto_record` toggles in `fs_main.c` directly into `Suite\SharedTheater\theater_config.toml` so FaberOnline, FaberTheater, and all Faber games share one setting.
- **Add `halostats.cc` Live World Population API (`/api/population`):** Privacy-safe coarse 1.5° geo-bucketing from Cloudflare `request.cf` (zero IP storage) scoped per game (`halo1`..`reach`).

## [5.23.0] - FaberOnline v5.23.0
- **FaberTheater Hub Integration:** Registered `FS_ED_FABERTHEATER` (`FABER THEATER`) side-by-side with `MANTLE CS` in the 2-column Tools row (`fs_editions.{h,c}`, `fs_config.{h,c}`, `fs_art.c`, `fs_main.c`, `card_fabertheater.jpg`), added `theater.auto_record` toggle, scoped `HALO_THEATER_SHARED_ROOT` & `HALO_THEATER_AUTO_RECORD` strictly to the 5 eligible Faber game builds plus `FaberTheater` (explicitly `NULL` for non-Faber and pure-Xbox builds), and updated `FABERONLINE_CONTRACT.md`. `FaberOnlineLite.dll` ABI v1 (`1U`) remains frozen.
- **`halostats.cc` Share Clips & Replays API (`/api/clips`):** Added hardened data-only cloud sharing backend (D1 `shared_clips` / `shared_clip_likes` / `shared_clip_views` / `shared_clip_blobs` fallback + R2 `CLIPS_BUCKET`-ready config, magic-byte validation, BYOD anti-piracy rejection, server-derived auth, rate limits, quotas, PII scrubber, `safety.js` moderation, HTTP `206` Range streaming) and frontend Clips browser.

## [5.22.3] - FaberOnline v5.22.3
- Fix FaberLive overlay first-launch fullscreen/sizing bug (`fs_overlay_host.c`, `fs_app_internal.h`): apply curved blade/full-monitor geometry and `SDL_SyncWindow` after `SDL_ShowWindow`, add `SWP_FRAMECHANGED` on extended style updates, and guard the first 5 frames with `ov_resync_frames` placement verification.

## [5.22.2] - FaberOnline v5.22.2
- Pure stock Xbox isolation across FaberOnline launcher (`fs_editions.c`): native Xbox / Xbox 360 variants clear all FaberLive overlays, cosmetics, MCC/Workshop paths, and online env vars and pass `--stock-xbox` when launching Decomp builds.
- Default FaberBlamDecomp launches to `--fullscreen` (borderless fullscreen).

## [5.22.1] - FaberOnline v5.22.1
- **OpenCE 1.1.1c Tier 1 Engine Sync (10 PRs):** Backported `#941` (MCC model strips trailing vertices), `#943` (preserve scenery permutations across BSP switches), `#960` (desktop OpenGL streaming buffer ring for Radeon stalls), `#964` (*The Maw* completion crash & lingering co-op looping sound stops), `#967` (smooth boosting vehicles for non-host drivers, `_damage_event_vehicle_push_bit = 4`), `#968` (dropped weapons firing after swap), `#976` (destroyed vehicle wrecks on clients/dedicated servers), `#978` (replay missed grenade throws on clients), `#979` (scripted HUD nav points 4 → 64 per player), and `#981` (correct per-player nav points on host resend). Deferred `#951` (surface bloom) and `#955` (dithering grain) to a dedicated Tier 2 renderer pass. `FaberOnlineLite.dll` ABI v1 (`1U`) remains frozen.

## [5.22.0] - FaberOnline v5.22.0
- **Unified BlamLive Tickets, Canonical XUID & One-Click `blamlive://` Join:** Defaulted `network.blam_live_url` to `https://live.halostats.cc` with strict HTTPS/loopback validation (`"offline"` disables), added canonical FNV-1a 64-bit `fs_derive_xuid_from_player_id()`, added async cached signed Live Ticket minting (`POST /api/blam-live/ticket`, `WINHTTP_OPTION_REDIRECT_POLICY_NEVER`, never logged), forwarded `HALO_FABER_BLAM_LIVE_URL`, `HALO_FABER_BLAM_LIVE_TICKET`, `HALO_FABER_PLAYER_ID`, `HALO_FABER_XUID`, and strictly validated 16-hex `HALO_FABER_JOIN_SESSION`, and updated `FABER_SUITE_GAMES_CONTRACT.md`. `FaberOnlineLite.dll` / `FaberOnlineLite64.dll` ABI v1 (`1U`) remains frozen.
- **`halostats.cc` Unified BlamLive Ingestion:** Added `POST /api/blam-live/ticket` (D1 `blam_live_xuid_links`), `POST /api/blam-live/lobbies` (`blamlive://<sessionId>`, 120s TTL, zero host IP storage), upgraded `pgcr.js` (stock match + medals + weapons into `match_history`/`game_profiles`, participant & plausibility guards, semantic fingerprint dedupe, 30s per-player cR cooldown + daily cap) and `match.js` (Matchmaking-only TrueSkill gate).

## [5.21.2] - FaberOnline v5.21.2
- **FaberBlamDecomp Native Clean-Room Integration:** Added selectable `"decomp"` (`FABERBLAM DECOMP`) build variants for **Halo 3** (`Suite\FaberH3\Decomp\halo3_native.exe`), **Halo 3: ODST** (`Suite\FaberODST\Decomp\odst_native.exe`), and **Halo: Reach** (`Suite\FaberHR\Decomp\reach_native.exe`, unlocking Reach's former WIP slot) across `fs_config.c`, `fs_editions.{h,c}`, `fs_main.c`, and `fs_overlay_host.c` while keeping existing `FaberH3`/`FaberODST`/`FaberHR` and `Clean\` builds untouched.
- **Hub Presence & Launch Hardening:** Increased `session_spawn_edition()` command buffer to 2048 bytes, verified `<xbox_dir>\default.xex` before launching Decomp builds, added `FS_ED_FABERHR` presence polling in `fs_overlay_host.c`, and restricted `+ ODST DISC 2` pill visibility to the standard `faberh3`/`faberodst` variant.

## [5.21.1] - FaberOnline v5.21.1
- **Exclusive FaberOnline Emblem & Armor Customization (Genuine 3D Assets):** Removed the **Suite Locker** (`hub_locker`) and **Spartan Locker** (`locker`) web editors from `halostats.cc` and disabled web-side `POST /api/social` `update_cosmetics` edits (`403`). Global emblem, nameplate, and Halo CE biped customization now lives exclusively inside the **FaberOnline** desktop client.
- **Desktop Armory Genuine 3D Preview & Per-Game Delegation:** Removed the fake per-game Halo 2 / Halo 3 / ODST / Reach armor editor tabs and 2D cartoon silhouette fallback from `fs_live_ui_customize.c`; the desktop studio now showcases the genuine Halo CE 3D Spartan-II and Sangheili Elite game models (`fs_model3d.c`) with automatic fallback scanning of `Suite\FaberCore` and `GAME MAPS\mcc_maps`, and directs per-game H2/H3/ODST/Reach editing to each game's Xbox launch option.
- **Test Fixes:** Updated `web/faberlive/tests/game_hubs.test.mjs` to assert Recon remains locked (`403`) until 7/7 Vidmasters while validating sanitized per-game armor saves (`Hayabusa`).

## [5.21.0] - FaberOnline v5.21.0
- **FaberBlamLive Hub Integration (`network.blam_live_url`):** Added optional `network.blam_live_url` setting in `fs_config.{h,c}`, forwarded `HALO_FABER_BLAM_LIVE_URL` to Suite game launches in `fs_editions.c` (and cleared it on cleanup), and documented the contract in `FABER_SUITE_GAMES_CONTRACT.md`. `FaberOnlineLite.dll` / `FaberOnlineLite64.dll` ABI v1 (`1U`) remains frozen.
- **`halostats.cc` Blam! Live Webhook Receivers:** Added Cloudflare Pages functions `POST/GET /api/blam-live/match` and `POST/GET /api/blam-live/pgcr` with D1 schema (`blam_live_matches`, `blam_live_pgcrs`), constant-time Bearer token auth (`BLAM_LIVE_WEBHOOK_TOKEN`, fail-closed `503` when unset), rate limiting, and idempotent deduplication, plus `tools/test_blam_live_webhooks.mjs` verifying end-to-end delivery from `FaberBlamLive/src/services/halostats_bridge.mjs`.

## [5.20.2] - FaberOnline v5.20.2
- **Pure First-Party FaberSuite Hub:** Removed bundled third-party community launchers (`OpenCE`, `OpenH2`, `Content Evolved`, `Chupathingy CE`), their `+ MORE EXTERNAL` toggle, unused card art, and external chat rooms (`FS_EDITION_COUNT = 10`, `FS_ROOM_COUNT = 6`). Users can still add any local executable (including upstream OpenCE/OpenH2 or community forks) via **`+ ADD CUSTOM .EXE`**.
- **Streamlined Onboarding & Content Setup:** Updated Quick Setup Wizard Step 2 to the 5 first-party downloadable editions (`FaberCE`, `OpenForge`, `FaberH2`, `FaberH3`, `FaberODST`), and simplified Content Setup Section 3 to a single **Mantle CS Portable** row.
- **Credits & Parity Sync:** Refreshed `credits_manifest.json` (`OpenCE` & `OpenH2` credited clearly as upstream engines), updated `README.md` / `index.html`, and synced `FaberOnlineLite.dll` / `FaberOnlineLite64.dll` to `v5.20.2`.

## [5.20.1] - FaberOnline v5.20.1
- **FaberH2 Public Release Installer Wiring:** Linked `SutlabSol/FaberH2` (`-windows-x86.zip`) directly into the Hub downloader/updater (`fs_editions.c`) for one-click install into `Suite\FaberH2\`.
- **FaberH2 v0.2.2 Cutscene Jitter Fix:** Ships updated `FaberH2` (`OpenH2 v0.37.4` double-precision camera-relative view-projection fix eliminating opening cutscene geometry twitching, `22,483/22,483` unit tests passing).
- **Lite Runtime Sync & Test Suite Fixes:** Synced `FaberOnlineLite.dll` and `FaberOnlineLite64.dll` to `v5.20.1`, updated `test_clean_build_dropdown.py` to read `FaberH2/version.txt` dynamically, updated `test_faber_v519_installer_wip.py` for the v5.20.x unified Play layout, and fixed Windows space-in-path double-encoding in `tools/test_halostats_api.mjs`.

## [5.20.0] - FaberOnline v5.20.0
- **Sleek Early-2005 Xbox 360-Style Studio Opening Render (`fs_intro.{h,c}`, `fs_audio.c`):**
  - Replaced the AI-generated dark Monolith boot assets with a 100% mathematical, zero-AI NumPy + PIL studio generator (`tools/generate_monolith_intro_assets.py`): bright pearl-white & cool brushed-silver cyclorama backdrop, silky-smooth rounded chrome sphere (`640x640`, zero horizontal lines), 25-frame `2x`-SSAA twisting emerald carve morph atlas (`intro_morph_atlas.png`), `1024x1024` SSAA locked FaberOnline sphere-hex medallion (`intro_emblem.png` with tapered emerald flank slashes, micro-filleted bevels, backlit emerald-crystal `F`, and analytical sub-pixel AA `-24°/-66°` orbital ring), and clean horizontal `FABERONLINE` wordmark.
  - Rebuilt `fs_intro.c` with 3 bold, wide, glossy 5-band 3D perspective Xbox 360 ribbons (`SDL_RenderGeometry`), continuous atlas-blended twisting emerald hex carve (`0.65s–2.26s`), restrained ignition snap & perspective studio floor ripples, non-overlapping `FABERONLINE` reveal, glossy floor reflection, light-studio progress bar, and a refreshed 360-style E-add9 glass-bell boot chime.
- **Unified `02 PLAY` Layout (Authentic Blades Shell) & FaberH2 Integration:**
  - Brought `OpenH2` into `FaberH2` (`v0.2.0`, `faberh2_engine.exe` + upgraded `FaberH2.exe` Suite launcher supporting modern 60 FPS + interp and `--xbox-authentic` 30 FPS / stock FOV modes, `22,321/22,321` tests passing) and unlocked Halo 2 inside `FaberOnline`.
  - Reorganized `02 PLAY` inside the authentic Xbox 360 Blades shell into 5 single-button Halo titles in exact order — **Halo: Combat Evolved** (`FaberCE` → `Xbox Version` → `OpenForge`), **Halo 2** (`FaberH2` → `Xbox Version`), **Halo 3** (`FaberH3` → `Xbox 360 Version`), **Halo 3: ODST** (`FaberODST` → `Xbox 360 Version`), and **Halo: Reach** (`FaberHR` [WIP] → `Xbox 360 Version`) — each with a uniform split `PLAY | ▾` dropdown.
  - Placed **Halo SPV3.4** and **Stubbs the Zombie** below the Halo collection, **Mantle CS** at the base (`WIP` badge when missing), and strictly segregated all external community builds (**OpenCE**, **OpenH2**, **Content Evolved**, **Chupathingy CE**) under **`+ MORE EXTERNAL (4)`**.

## [5.19.5] - FaberOnline v5.19.5
- **Unified `FaberBlam360` Authentic Xbox 360 Mode for Halo 3, ODST & Halo: Reach:**
  - Unlocked **Halo: Reach (`FaberHR`)** in `fs_edition_is_wip()` (keeping only `FaberH2` WIP-locked) and updated its subtitle to `FaberHR - Authentic Xbox 360 Halo: Reach (FaberBlam360 Vulkan)`.
  - Updated `FaberH3` / `FaberODST` split PLAY dropdown & card banner labels (`fs_main.c`) to advertise the unified `FaberBlam360 Xbox 360 (MIT)` builds.
  - Staged fresh `FaberBlam360 v0.1.1` builds + Waves DSP DLLs + patched ReXGlue SDK DLLs + canonical `FaberOnlineLite64.dll` into `Suite\FaberH3\Clean\`, `Suite\FaberODST\Clean\`, and `Suite\FaberHR\`, paired with `FaberHR.exe v0.3.2` (x64 `FaberOnlineLite64.dll` loader + `--log_file`).

## [5.19.4] - FaberOnline v5.19.4
- **Steam-Style Split Play Dropdown & Opt-In Clean Build (BETA) for FaberH3 / FaberODST:**
  - Added `fs_art_split_button_half()` (`port/fabersuite/fs_art.{h,c}`) drawing asymmetric rounded halves with a crisp 3px gap and optically centered chevron arrow (`▼`/`▲`) matching the existing Play button styling.
  - Added persistent `play.h3_clean_beta` and `play.odst_clean_beta` config toggles (`fs_config.{h,c}`), `fs_edition_clean_beta_available()` and `Suite\{FaberH3,FaberODST}\Clean\` launch routing (`fs_editions.{h,c}`, passing `--engine=clean` and `FABERODST_CLEAN_ENGINE=1` for ODST Clean).
  - Added an upward dark-glass `SELECT BUILD` popover on `FaberH3` and `FaberODST` Play cards (`fs_main.c`) switching between **STANDARD BUILD** and **CLEAN BUILD [BETA]**, plus `--preview-play-menu` headless preview support and `tools/test_clean_build_dropdown.py`.

## [5.19.3] - FaberOnline v5.19.3
- **Security Hardening Sweep (`halostats.cc` + Hub):**
  - Blocked unauthenticated `link_code` injection and unsigned multi-game / linked-profile telemetry writes in `/api/stats` (`functions/api/stats.js`).
  - Added D1-backed + in-memory rate limiting (`checkRateLimit()` in `functions/_lib/security.js`) across auth endpoints (`register`, `login`, `login_with_code`, `link_device`, `generate_device_code`, `reset_password_by_code`, `ed25519_*`), `/api/fileshare` uploads, and `/api/saves` chunk uploads, plus 5-attempt lockout on device reset codes, 300s code TTL, and uniform error messages to prevent username enumeration.
  - Added rolling 30-day session expiration (`expires_at` / `SESSION_TTL_SEC`) in `user_sessions` and `resolveAccountByToken()`.
  - Restricted API CORS origin to `https://halostats.cc`, removed the 5 inline `onclick=` handlers in `app.js` in favor of delegated click listeners, and tightened CSP in `_headers` (`script-src 'self'; object-src 'none'`).
  - Fixed a double-free (CWE-415) on oversized archive paths in `fs_zip_extract_internal()` (`port/fabersuite/fs_editions.c`) and enforced `https://` scheme validation before `ShellExecuteA` in `fs_hub_modals.c`.

## [5.19.2] - FaberOnline v5.19.2
- **Suite Gamerscore Sync Across Profile, Service Record & Social API:**
  - Updated `/api/social?action=profile` (`functions/api/social.js`) to aggregate `combined_gamerscore` across `game_profiles` (recomputing authentic `faberodst` / `faberh3` achievement catalogs).
  - Updated `halostats.cc` (`web/faberlive/app.js`) Service Record KPI, overview progression grid (5 playable scored titles including Halo 3 & Halo 3: ODST), and search subtitle to display full Suite Gamerscore instead of FaberCE-only score.
  - Replaced fixed `jsmn_parse` token buffers with dynamic `jsmn_parse_alloc()` in `fs_faberlive.c` so large multi-game `/api/stats` and `/api/game_hubs` responses never overflow, synced `combined_gamerscore` across profile/stats/hubs loaders, and updated the Hub Profile tab (`fs_live_ui.c`) to a 5-game Suite Gamerscore card layout (`5,000G`).

## [5.19.1] - FaberOnline v5.19.1
- **Public Repo Polish, Onboarding UX & Release Tooling:**
  - Updated `README.md` to reflect Curved 360 Blades, `[Alt+F1]` overlay, `FaberH3`/`FaberODST` GitHub installers, WIP gating for `FaberH2`/`FaberHR`, and added `docs/LINUX_STEAM_DECK.md`.
  - Updated Quick Setup Wizard Step 2 (`fs_onboarding.c`) to offer the 6 curated downloadable editions (`FaberCE`, `OpenForge`, `FaberH3`, `FaberODST`, `OpenCE`, `Content Evolved`) and skip WIP entries.
  - Added **VERIFY / REPAIR** button in Settings -> `HEALTH` (`fs_setup_verify_and_repair()`) to recreate missing suite/map folders and verify Lite DLLs & runtime binaries.
  - Added `tools/test_faber_v519_installer_wip.py`, fixed `tools/test_clean_assets.py` provenance SemVer assertion, and updated `docs/MCC_V13_LAYER2_RESEARCH.md` with live shader-pack remap & external FMOD FSB5 measurements.

## [5.19.0] - FaberOnline v5.19.0
- **Play Card Cleanup & Steam Workshop (976730) Auto-Detection (Testing Branch):**
  - Removed `AUTO | STEAM MCC | XBOX ISO` content-source pills from next-gen Play cards (`fs_main.c`) so cards launch native Xbox 360/PC builds cleanly while displaying Xbox ISO status, ODST Disc 2 DLC status, and detected Workshop mod counts.
  - Added `fs_detect_steam_workshop_root()` and `fs_count_workshop_mods_for_engine()` (`fs_importers.{h,c}`) scanning `HKCU\Software\Valve\Steam` + all `libraryfolders.vdf` libraries for `steamapps\workshop\content\976730`, plus manual `nextgen.workshop_dir` override (`fs_config.{h,c}`) and `SET WORKSHOP DIR` / `AUTO` reset controls in Settings (`fs_setup.{h,c}`).
  - Passed `HALO_FABER_WORKSHOP_DIR` to `FaberH3` and `FaberODST` on launch (`fs_editions.c`) and published Layer 2 MCC v13 research report (`docs/MCC_V13_LAYER2_RESEARCH.md`).
- **FaberH3/FaberODST GitHub Installer & H2/Reach WIP Gate:**
  - Linked `FaberH3` (`SutlabSol/FaberH3`) and `FaberODST` (`SutlabSol/FaberODST`) public GitHub releases directly into the Hub downloader/updater (`INSTALL EDITION` button + Downloads drawer, installing into `Suite\FaberH3` and `Suite\FaberODST`).
  - Gated `FaberH2` and `FaberHR` cards behind a dimmed `WIP` overlay and disabled mouse click, keyboard/gamepad/wheel navigation, command-palette, and CLI launch while in progress (`fs_edition_is_wip()`).

## [5.18.1] - FaberOnline v5.18.1
- **Pre-Launch Window State Persistence Fix:**
  - Captured exact pre-launch Hub window state (Win32 `WINDOWPLACEMENT` via `GetWindowPlacement`, maximized flag, Big Picture fullscreen flag, and custom normal size/position) right before `SDL_HideWindow` in both `launch_edition_full()` and `launch_custom_game()`.
  - Preserved the saved pre-launch state across `[Alt+F1]` overlay open/close and restored the exact window mode (maximized, fullscreen, or normal rect) in `overlay_exit_to_hub()` when returning from a game.

## [5.18.0] - FaberOnline v5.18.0
- **Overlay Sub-Blade Animation Fix, Maximized Hub Startup & Direct Emblem Overlay IPC:**
  - Fixed blank extending sub-blade cards in the `[Alt+F1]` overlay (ODST/H3) by calling `update_hub_animations(app)` inside `render_overlay_frame()` so `guide_sub_anim_t` slides cleanly from `0.0 -> 1.0`.
  - Opened desktop `FaberOnline.exe` maximized by default (`SDL_WINDOW_MAXIMIZED` when not headless/attached) and preserved/restored maximized state across game sessions (`saved_hub_maximized` in `fs_overlay_host.c`).
  - Added `Local\FaberOnline_OverlayEmblem_<pid>` named event IPC (`ev_overlay_emblem`) opening the curved overlay directly to **Customize -> Emblem**, documented in `FABERONLINE_CONTRACT.md` for `FaberH3`, `FaberODST`, and future `FaberH2`.

## [5.17.2] - FaberOnline v5.17.2
- **Curved 360 Blade "Page-Pull" Transition:**
  - Added GPU offscreen page render targets (`blade_old_tex`, `blade_new_tex`) in `fs_app_internal.h` and `fs_main.c` plus `fs_art_draw_curved_page_wipe()` in `fs_art.{h,c}`.
  - Switching blades now captures the old blade page underneath (subtly receding and dimming) and sweeps the opening blade's full contents over the top along the curved 360 silhouette in `240ms` cubic ease-out, complete with a soft curved cast shadow, brushed-aluminum leading lip with accent strip and specular rim, and properly layered left/right spines.

## [5.17.1] - FaberOnline v5.17.1
- **Bug Sweep & Polish:**
  - Fixed Guide Sub-Blade animation clock mismatch (`SDL_GetTicks()` vs `GetTickCount()`/`fs_now_ms()`) and added missing animation resets on `sub_close`, `FS_LIVE_ACT_CLOSE`, keyboard `RIGHT`/`ACCEPT`, and `BACK` transitions (`fs_live_ui_guide.c`, `fs_live_ui_internal.h`).
  - Snapped `guide_sub_anim_t` cleanly when `smooth_motion` is disabled (`fs_main.c:update_hub_animations()`).
  - Fixed curved blade cross-screen glide curvature interpolation crossing `0.0f` and collapsing engraved label offsets mid-transition (`fs_main.c`).
  - Upgraded directional swipe audio (`FS_SFX_BLADE_LEFT` / `FS_SFX_BLADE_RIGHT`) across Setup/Spartan/Workshop gamepad navigation and Guide toggle audio (`FS_SFX_GUIDE_OPEN` / `FS_SFX_GUIDE_CLOSE`).

## [5.17.0] - FaberOnline v5.17.0
- **Studio-Grade Curved 360 Blades, Cross-Screen Glide & Directional Swipe Audio:**
  - Added `fs_art_draw_text_rotated()`, `fs_art_draw_text_curved_blade()`, and `fs_art_draw_curved_blade_spine_ex()` (`fs_art.{h,c}`) — rendering every glyph along the blade's exact mathematical tangent via `SDL_RenderTextureRotated()` with engraved metallic emboss.
  - Removed all `01..06` blade numbers from spines and active shoulder bars; bright depth-stepped brushed aluminum keeps engraved slate-grey inactive labels (`#4B5560`) crisp across all stacked spines, while active blade titles render in bold solid black (`#0B0F14`).
  - Added smooth `290ms` cubic ease-out cross-screen blade glide & curvature morph (`prev_hub_panel` in `fs_main.c`) so crossing blades sweep across the viewport and bend dynamically into their new side's curve.
  - Replaced the generic blade sine beep with original 44.1 kHz procedural Xbox 360-inspired directional swipe audio (`FS_SFX_BLADE_LEFT`, `FS_SFX_BLADE_RIGHT`: bandpass-swept air whoosh + warm pneumatic sub-body glide + soft aluminum rail detent) and Guide whoosh cues (`FS_SFX_GUIDE_OPEN`, `FS_SFX_GUIDE_CLOSE`).
- **Two-Stage Extending Per-Game Service Record Sub-Blade & `OverlayServiceRecord` Host Event:**
  - Animated the secondary curved Guide Sub-Blade (`guide_sub_anim_t`) extending cleanly out from behind the primary Guide Blade's metallic spine (`fs_live_ui_guide.c`), matching Friends/Comms/Fireteam/Customize/Themes.
  - Replaced the horizontal breakdown cards in `render_stats_tab()` (`fs_live_ui.c`) with a zero-scroll 2-column split: left vertical 7-game rail (`OVERALL`, `FABERCE`, `OPENFORGE`, `FABER H2`, `FABER H3`, `FABER ODST`, `FABER REACH`, black active / readable grey inactive) + right game-tailored KPI tiles & MCC-mirrored achievement progress bar.
  - Added `Local\FaberOnline_OverlayServiceRecord_<pid>` host event (`fs_overlay_host.c`, `fs_main.c`) so child games (`FaberCE` Option A) can open the extending Service Record sub-blade directly on the active game.

## [5.16.0] - FaberOnline v5.16.0
- **First-Party Bug Report System (`halostats.cc` + Desktop Hub):**
  - Added `/api/bugs` (`web/faberlive/functions/api/bugs.js`, `functions/_lib/bugs.js`, `bug_reports` D1 table + 3 indexes) enforcing first-party product scope (11 accepted slugs; third-party clients return HTTP `400` with upstream GitHub Issues URLs), authenticated submissions only (`Bearer` or signed `X-Faber-*` headers), PII/token redaction, 5/24h & duplicate rate limiting, `my_bugs` history, and Admin Bug Triage Queue (`is_admin === true`) with status/product filters and 1-click Copy GitHub Issue Markdown (no Discord webhook).
  - Added `halostats.cc` Bug Report modal (`#bugReportModal`) & rail/footer buttons plus `#adminBugQueuePanel` inside `#viewModeration`.
  - Added native `FaberOnline.exe` Bug Report modal (`fs_bug_report.{h,c}`, `FS_SCREEN_BUG_REPORT`, bottom bar `REPORT BUG` pill, command palette `FS_PAL_CMD_BUG_REPORT`), third-party guard banner with upstream redirect, redacted diagnostics opt-in (checked by default) + clipboard copy, and async `CreateThread` submission (`fs_faberlive_submit_bug_report`).
- **Unified `PLAY` Blade Cards + Authentic Xbox 360 Mode (`FaberH3 v0.4.0` & `FaberODST v0.4.0`):**
  - Merged duplicate Halo: Combat Evolved cards into one row with in-card **`FABERCE` | `XBOX VERSION`** toggle (`ce_play_variant`).
  - Added in-card **`FABERH3 (PC)` / `FABERODST (PC)` | `XBOX 360 VERSION`** toggle plus **`640p PURE (1152x640)` | `HD 360 (NATIVE)`** sub-pills (`h3_play_variant`, `h3_x360_res`, `odst_play_variant`, `odst_x360_res`) passing `HALO_XBOX360_MODE` and `HALO_XBOX360_RES` (and disabling `HALO_NAMEPLATE_ENABLED` in authentic Xbox 360 mode).
  - Upgraded `FaberH3` & `FaberODST` wrappers to `v0.4.0` with `--xbox360`, `--x360-res=640p|hd`, isolated `saves\xbox360\`, local disc-built Xenos shader pack runner (`xex2pe.exe` + `shaderpack.exe --xenos --xenos-abi 5`), console-parity env locks + `*_XBOX360_PURE=1`, and extended `--smoke-test` JSON telemetry.

## [5.15.0] - FaberOnline v5.15.0
- **Halo 3 (`FaberH3 v0.3.0`) & Halo 3: ODST (`FaberODST v0.3.0`) Full Base-Level Integration + Extended `FaberRelay` (`H3RL`):**
  - Extended `tools/faber_relay/faber_relay.c` with native Halo 3 / ODST `H3RL` UDP hole-punch + automatic relay forwarding (`RELAY_REGISTER` -> `RELAY_REGISTER_ACK`, `RELAY_PUNCH_REQUEST` -> `RELAY_PUNCH_PEER`, `RELAY_DATA`) alongside `FTSQ`/`FTR1`, and wired `FaberRelay.exe` directly into `ninja faberonline_all`.
  - Upgraded `halostats.cc` backend (`functions/api/matches.js`, `match_history` table, `game_hubs.js`, `stats.js`, `challenges.js`, `saves.js`, `lobbies.js`, `security.js`, `mcc_catalog.js`) with numeric `game_id` normalization, deep monotonic nested stats merge, K/D privacy filtering on `game_profiles`, per-game Halo 3 & ODST leaderboards, cross-game weekly/seasonal challenges, `faberh3`/`faberodst` Cloud Save scopes, `mythic_dlc`/`lobby_code` lobby metadata, ODST `helmet` + `visrColor` customization, and **classic 7/7 Vidmaster "Road to Recon"** enforcement.
  - Added `Local\FaberOnline_VoiceTalkers_v1` shared-memory IPC in `fs_voice.c` + optional ABI-v1-preserving `faber_lite_get_voice_talkers()` export in `FaberOnlineLite.dll` / `FaberOnlineLite64.dll` for the in-game party voice talking HUD indicator.
  - Updated Hub Customize lockers (Halo 3 Road to Recon 7/7 progress & lock; ODST Helmet + VISR Color), Hub Lobbies (`HALO 3` / `ODST` filter tabs, `DIRECT`/`RELAY` & `MYTHIC DLC` badges), Fireteam edition selectors, `suite_hubs.ini` Cloud Save sync, and rich presence polling (`faber_presence.txt`).

## [5.14.1] - FaberOnline v5.14.1
- **Halo 3 & Halo 3: ODST Launch Crash Fix (`v0.2.1`) + ODST Disc 2 (Halo 3: Mythic DLC) Importer:**
  - Fixed instant `XShowDirtyDiscErrorUI` launch crash in `FaberH3 v0.2.1` and `FaberODST v0.2.1` by passing `HALO3_DISC`/`ODST_DISC` for the extracted disc folder, `HALO3_DATA`/`ODST_DATA` for `saves/`, `HALO3_CONFIG`/`ODST_CONFIG` pointing to `halo3.ini`/`halo3_odst.ini`, `profiles/`, `dlc/`, `HALO3_VULKAN`/`ODST_VULKAN=1`, `HALO3_WINDOW`/`ODST_WINDOW=1`, and stdout/stderr log redirection (`logs\halo3.log`, `logs\odst.log`).
  - Added read-only XDVDFS probe `fs_is_odst_disc2_iso()`, `fs_h3_odst_dlc_installed()`, and streaming `extract-odst-dlc.exe` runner `fs_import_h3_odst_dlc_ex()` (13 Halo 3 Mythic DLC maps + 79-achievement `4D5307E6.spa`, 1,750 G) with smart auto-routing inside `fs_import_nextgen_iso_ex()`.
  - Added `FS_JOB_H3_ODST_DLC = 15`, ODST Disc 2 DLC status readout, `+ ODST DISC 2 (DLC)` / `ODST DISC 2: OK` pill button, and `"PLAY"` primary button label for extracted Halo 3 / ODST / Reach installs in `FaberOnline.exe`.

## [5.14.0] - FaberOnline v5.14.0
- **64-bit `FaberOnlineLite64.dll` & Native Halo 3 (`FaberH3`) / Halo 3: ODST (`FaberODST`) Suite Wiring:**
  - Built 64-bit `FaberOnlineLite64.dll` (frozen ABI `1U`) alongside x86 `FaberOnlineLite.dll` into `Suite\HubAssets\` and mirrored it to `%LOCALAPPDATA%\FaberOnline\runtime\FaberOnlineLite64.dll` (both at build time and via `sync_lite_dll_to_localappdata()`).
  - Updated `port/faberlite_sdk/faber_lite_loader.c` to select `FaberOnlineLite64.dll` under `_WIN64` while keeping `FaberOnlineLite.dll` on 32-bit x86.
  - Updated `port/fabersuite/fs_editions.c` to pass `HALO_FABER_COSMETICS_FILE`, `HALO_FABER_COSMETICS_DIR`, `HALO_FABER_HUBS_FILE` (`suite_hubs.ini`), and live `version.txt` versions to `FS_ED_FABERH2..FS_ED_FABERHR`, with updated native Vulkan PC port subtitles for `FaberH3` and `FaberODST`.

## [5.13.0] - FaberOnline v5.13.0
- **FaberCE UI Theme Pack Workshop & Bundled Custom `ui.map` Support:**
  - Extended `/api/themes` (`web/faberlive/functions/api/themes.js`, `schema.sql`) with idempotent `theme_kind` (`overlay` <= 15 MiB | `faberce_ui` <= 128 MiB) and sanitized `ui_map_name` columns, `?kind=` filtering, and kind/UI-map badges + submission selector on `halostats.cc`.
  - Added streaming 64 KiB ZIP packager `fs_faberce_theme_export_zip()` (auto-bundling linked non-stock custom `ui.map` files as `maps/<name>.map` and normalizing `theme.toml` inside the archive), `fs_faberce_theme_is_installed()`, `fs_faberce_read_active_theme()`, and `fs_faberce_apply_ui_theme()` (updates `External\FaberCE\config.toml` and touches `.reload_trigger`) in `port/fabersuite/fs_overlay_theme.{h,c}`.
  - Added `FS_DL_FABERCE_UI_THEME` download/verify/extract job in `port/fabersuite/fs_downloads.{h,c}` (SHA-256 verified, <= 128 MiB, `.toml/.xml/.json/.png/.ttf/.otf/.txt/.md/.map` allowlist).
  - Upgraded `port/fabersuite/fs_theme_workshop.{h,c}` and `fs_main.c` with `ALL | OVERLAY | FABERCE UI` filters, `TARGET: OVERLAY / FABERCE UI` submission toggle, auto-bundled packaging, and 1-click `INSTALL` / `APPLY` for FaberCE UI Theme Packs.

## [5.12.0] - FaberOnline v5.12.0
- **Safety, Granular Mute, Full Block with Placeholder Name Masking, Reporting & Moderation Queue:**
  - Added independent **Voice Mute** (`mute_voice`) and **Chat Mute** (`mute_chat`) toggles plus full **Block** (`blocked=1`) in `social_blocks`, auto-unfriending, rejecting DMs/friend requests/invites/Fireteam joins (`403`), hiding lobbies & LFG beacons, and masking the blocker's identity to the blocked viewer as a deterministic neutral placeholder (`Spartan #XXXX`) across `/api/stats`, `/api/social?action=profile`, and `/api/party`.
  - Added `POST/GET /api/reports` with immutable server-side evidence snapshots, anti-brigading rate limits (1/target/24h, 5/day), default `also_block: true`, and a human-reviewed Admin Moderation Queue (`is_admin === 1`, zero automatic bans) with `moderation_actions` sanction enforcement (`warn`, `chat_mute`, `voice_mute`, `social_suspend`, `ban`, `lift_sanction`).
  - Added Report Player modal, `PEEK MUTED` chat toggle, inline row safety bars (`V-MUTE | C-MUTE | BLOCK | RPT`), Inbox `BLK`/`RPT`, Recent Players `RPT`, and filterable `SAFETY` list (`ALL | VOICE | CHAT | BLK`) in `FaberOnline.exe` and `[Alt+F1]` overlay, plus persistent Fireteam voice mute sync and `?player_id=` lobby filtering.
  - Updated `halostats.cc` with Report Player modal, granular `V`/`C`/`BLK` safety controls, `#creditsModal` modal-backdrop CSS fix, and `Admin Moderation Queue` view (`#viewModeration`, visible only to `is_admin`).

## [5.11.0] - FaberOnline v5.11.0
- **Credits, Transitive Git Tree Lineage & Open-Source License Viewer:**
  - Expanded `port/fabersuite/credits_manifest.json` from 5 to **7 tabs** (`GIT LINEAGE`, `SUITE & GAMES`, `3RD-PARTY LIBS`, `COMMUNITY & ART`, `EXTERNAL`, `LICENSES`, `GITHUB POLICY`), adding verified Git ancestry (`punpckhdq/halo` `e830efbd` -> `bnunu/halo-1` -> `OpenCE` `7cacd085` `6,011 commits / 89 authors`, `GulchCE` `7d162125c`, `thelinkin3000`, `OpenH1`, `Chimera`/`OpenSauce`, and `Xenia` -> `rexglue-sdk` `bd833a2a` -> `RecompiledHaloReach` `329148b` -> `FaberHR` `5104c5a`).
  - Added 6 previously unlisted libraries (`ReXGlue SDK`, `Xenia`, `Recast & Detour`, `SMAA`, `GT7 Tone Mapping`, `DualSense Trigger Effects`), `Rose on Toast` (`Talking Timer`, `CC BY 4.0`), and GitHub sharing policy rules.
  - Upgraded `tools/build_credits.py` to also generate `THIRD_PARTY_NOTICES.md` and updated `tools/windows_build.py` to stage `THIRD_PARTY_NOTICES.md`, `gt7_tone_mapping`, `smaa`, and `zstd` licenses into `Documentation/`.
  - Added 4 visible entry points in `FaberOnline.exe`: persistent `[F9] CREDITS & LICENSES` bottom-bar pill (fixing `M->btn_credits` aliasing), clickable version pill (opens `LICENSES`), upgraded Settings drawer header + AGPL-3.0 §0 legal strip, and `[Ctrl+K]` Quick Search commands (`Credits`, `Licenses`, `GitHub Policy`).
  - Added `OPEN CREDITS.MD` and `OPEN LICENSE.TXT` buttons and AGPL-3.0 §0 legal notice banner to the in-app Credits modal.
  - Updated `ASSET_PROVENANCE.json` (`v5.11.0`), added `Credits & Licenses` sidebar link/modal on `halostats.cc`, and installed full `LICENSE` / `THIRD_PARTY_NOTICES.md` texts across `FaberH2`, `FaberH3`, `FaberODST`, and `FaberHR`.

## [5.10.1] - FaberOnline v5.10.1
- **Fix Xbox 360 ISO Extraction Missing Runtime DLLs & Title Assets:**
  - Fixed `xiso_extract_title_disc_ex()` in `port/linux/src/xiso.c` to extract all non-empty root files (including `waveShell-Xbox.dll`, `wavesLibDLL.dll`, `AvatarAssetPack`, `AvatarAwards`, and `nxeart`) and all root title directories except `$SystemUpdate` (and `bink/` when excluded), including `waves/` (`L360.dll`, `Q10.dll`).
  - Resolves `File not found: game:\WaveShell-Xbox.dll` and `XamShowDirtyDiscErrorUI` dirty disc errors when launching Halo: Reach after importing an Xbox 360 `.iso`.

## [5.10.0] - FaberOnline v5.10.0
- **Track 2 — Desktop Hub & Overlay Multi-Game `/api/game_hubs` Sync:**
  - Extended `port/fabersuite/fs_faberlive.{h,c}` with `struct fs_suite_hubs_state` (5 playable Halo titles: `faberce`, `faberh2`, `faberh3`, `faberodst`, `faberhr`), 1:1 per-game armor schemas matching `web/faberlive/functions/_lib/mcc_catalog.js`, offline INI persistence (`Suite\FaberLive_data\suite_hubs.ini`), and background WinHTTP `GET`/`POST /api/game_hubs` (`save_global_identity` + isolated `save_game_armor`).
  - Wired `fs_faberlive_cosmetics_save()` to sync Global Nameplate, Emblem, and Service Tag across all 5 games automatically, and wired `fs_faberlive_refresh_stats_async()` to refresh 5-game hubs.
  - Upgraded `05 SPARTAN` -> `4. BIPED & ARMOR` (`fs_live_ui_customize.c`) with a 5-game pill selector (`HALO CE | HALO 2 | HALO 3 | ODST | REACH`): Halo CE keeps the existing 3D Biped/Visor/FX/Skin studio untouched; Halo 2, Halo 3, ODST, and Reach expose isolated per-game slot cycling, color swatches, and `SAVE <GAME> LOADOUT`.
  - Upgraded `STATS` tab (`fs_live_ui.c`) to a **5,000 G Suite** overview with 5 color-coded game cards showing `X / 1,000 G`, achievement counts, online players, and active lobbies.
  - Added `--api-base <url>` and `--armor-game <0..4>` CLI overrides in `fs_main.c` for local `wrangler pages dev` testing before deploying `halostats.cc`.

## [5.9.1] - FaberOnline v5.9.1
- **Real In-Game Halo CE & Stubbs Edition Banners:**
  - Replaced generic AI-generated card art in `port/fabersuite/art/` with 8 distinct official `1024x576` Steam screenshots (keeping the real wireframe `card_openforge.jpg` and H2/H3/ODST/Reach banners untouched):
    - `card_faberce.jpg` (classic Halo CE Blood Gulch Warthog vs Scorpion multiplayer combat), also synced to `web/faberlive/art/card_faberce.jpg`.
    - `card_xbox.jpg` (Mark V Master Chief Assault Rifle close-up).
    - `card_spv3.jpg` (Halo ring & beam vista with Assault Rifle).
    - `card_opence.jpg` (Red Team squad on classic concrete base).
    - `card_content_evolved.jpg` (Blue Team Spartans canyon firefight).
    - `card_chupathingy.jpg` (First-person Rocket Launcher vs Banshee with ring sky).
    - `card_mantlecs.jpg` (Coastal island scenic vista with Pelicans).
    - `card_stubbs.jpg` (Stubbs the Zombie Punchbowl street gameplay shot).
  - Re-staged `Suite/HubAssets/art/` via `ninja faberonline_all` and updated `multigame_hubs.{css,js}?v=5.9.1` cache-busting query strings (without deploying `halostats.cc` live).

## [5.9.0] - FaberOnline v5.9.0
- **HaloStats.cc Multi-Game Compartmentalized Hubs & 1:1 MCC Achievements (local, not yet deployed):**
  - Added `web/faberlive/functions/_lib/mcc_catalog.js` with authoritative 1,000G MCC-mirrored achievement catalogs for `faberh2` (32 entries), `faberh3` (28 entries), `faberodst` (24 entries), and `faberhr` (25 entries), plus game-tuned stat schemas and independent per-game armor customization schemas.
  - Integrated `MCC_ACHIEVEMENT_POINTS` into `ACHIEVEMENT_CATALOGS` in `web/faberlive/functions/_lib/security.js` (`faberce`, `faberh2`, `faberh3`, `faberodst`, `faberhr` each summing to exactly 1,000G server-side) and added `player_global_identity` and `game_armor_loadouts` tables to `web/faberlive/schema.sql`.
  - Added `web/faberlive/functions/api/game_hubs.js` (`GET`/`POST /api/game_hubs`) with Bearer/Ed25519/HMAC auth, global Nameplate/Emblem/Service Tag sync mirrored into `social_presence`, strictly isolated per-game armor persistence, and server-side Gamerscore recomputation.
  - Added `web/faberlive/multigame_hubs.{css,js}`, copied the 5 real game banners to `web/faberlive/art/`, and wired the new `Game Hubs` sidebar group, Home 5-game hubs strip, 5 dedicated game hub views (`hub_ce`, `hub_h2`, `hub_h3`, `hub_odst`, `hub_reach`), and `Suite Locker` (`hub_locker`) into `index.html` and `app.js`.
  - Added `web/faberlive/tests/game_hubs.test.mjs` verifying exact 1,000G totals, auth enforcement, global identity sync, per-game armor isolation, and server-side Gamerscore recomputation.

## [5.8.0] - FaberOnline v5.8.0
- **Phase 1 — Unified Dual-Source Content Importer (Xbox/360 ISO + Steam MCC):**
  - Extended `xiso.c` with `xiso_probe_disc()` and recursive `xiso_extract_title_disc_ex()` supporting OG Xbox (`XISO`/`XGD1`) and Xbox 360 (`XGD2`/`XGD3`) disc images (`default.xbe`/`default.xex`, `maps/`, `maps/fonts/`, `maps/info/`, `bink/`).
  - Added zero-copy Steam MCC auto-detection via Windows Registry + `libraryfolders.vdf` across all drives (`fs_detect_steam_mcc_root`, `fs_detect_mcc_game_dir`, `fs_resolve_nextgen_content`) for Halo 2, Halo 3, Halo 3: ODST, and Halo: Reach.
  - Added `FS_JOB_H2_ISO`, `FS_JOB_H3_ISO`, `FS_JOB_ODST_ISO`, `FS_JOB_HR_ISO` setup jobs and `GAME MAPS\{halo2_xbox,halo3_xbox360,halo3_odst_xbox360,halo_reach_xbox360}\` folders.
- **Phase 2 — Multi-Game `opence-master-server` PR Pack, CGNAT `FaberTunnel` / `FaberRelay`, & Multi-Game Lobbies:**
  - Added upstream PR spec & patch (`docs/OPENCE_MASTER_MULTIGAME_PR.md`, `tools/opence_master_game_id.patch`, `tools/opence_master_multigame_spec.json`) adding integer `game_id` (`1..5`, default `1`) and dedicated-only enforcement to `opence-master-server`.
  - Added `fs_tunnel.{h,c}` (3-tier Direct -> Dual-Port STUN-lite UDP Hole Punch -> Monocypher XChaCha20-Poly1305 `FTR1` Encrypted Relay fallback) and standalone `tools/faber_relay/faber_relay.c` (`FaberRelay.exe`).
  - Updated `halostats.cc` `lobbies.js` & `security.js` to accept `faberh2`, `faberh3`, `faberodst`, `faberhr`, plus optional `nat_mode` and `relay_hint` fields.
- **Phase 3 — `Suite\` Exclusive Launch Contract, Real Banners, & Compact 2-Column No-Scroll PLAY Grid:**
  - Added `FABER_SUITE_GAMES_CONTRACT.md`, real `1024x576` official game banners (`card_faberh2.jpg`, `card_faberh3.jpg`, `card_faberodst.jpg`, `card_faberhr.jpg`), and `--launch <slug>` redirect handling.
  - Expanded `FS_EDITION_COUNT` (`9 -> 13`) and `linked_exe_path[13][512]` with `FS_ED_FABERH2`, `FS_ED_FABERH3`, `FS_ED_FABERODST`, `FS_ED_FABERHR`.
  - Redesigned the Hub `02 PLAY` left selector into a compact **2-column visual grid** (fitting 14 games on screen at 1280x720 with zero vertical scrolling) with shared layout/hit-test math, 2D D-pad/keyboard nav, and inline `AUTO` / `STEAM MCC` / `XBOX ISO` toggles + `IMPORT .ISO...` button on the hero stage.
- **Phase 4 — Sister Repo Scaffolding & Win32 Placeholder Launchers:**
  - Created `FaberH2`, `FaberH3`, `FaberODST`, and `FaberHR` (`Main` & `Testing` independent git repos) with real-banner Win32 placeholder launchers enforcing the `FaberOnline.exe` launch gate (exit `78` standalone), updated `sync_suite.py --stage-nextgen`, and updated `AGENTS.md`.

## [5.7.3] - FaberOnline v5.7.3
- **Fixed Sangheili Elite head, neck, mandible, leg & arm twist (`FaberCore.exe`):**
  - Replaced direct Cyborg bone matrix copying with hierarchical rest-pose delta retargeting so the Elite's head, dual-segment neck, all 4 mandibles, digitigrade legs, and arms sit accurately in their sockets while tracking live head turns, pitching, driving poses, and death-cam corpses.
  - Removed the old mandible offset hack and kept folded first-person legs collapsed cleanly at the waist.
- **Added Elite first-person arms (`FaberCore.exe`):**
  - Rendered the Elite's own Xbox `arms` region (Minor/Major/Zealot/SpecOps variants and armor colors) retargeted onto first-person hand poses at super-high LOD (`1000.0f`, `0.77x` scale).
  - Automatically switches to a custom 37-bone `characters\elite\fp\fp` `.ocetags` model when installed.

## [5.7.2] - FaberOnline v5.7.2
- **Fixed Elite armor snapping back to Spartan on death & first-person legs (`FaberCore.exe`):**
  - Preserved the player index on dead biped corpses so death-cam views keep the Sangheili Elite model and custom armor colors.
  - Enabled armor/Elite model overrides on first-person legs and guarded mandible offsets against folded upper-body bones.
- **Live overlay cosmetics sync & OpenForge compatibility (`FaberOnlineLite.dll` + `FaberOnline.exe`):**
  - Polled `%LOCALAPPDATA%\FaberOnline\cosmetics.txt` every 500 ms inside `fl_impl_poll()` so mid-session overlay edits apply immediately in standalone `FaberCE` and `OpenForge`.
  - Restored the `ARMOR:` prefix on `faber_lite_get_extra_cosmetic("armor_line", ...)` so `OpenForge` parses Elite and armor loadouts properly.
  - Passed `HALO_SUITE_MODE=openforge` when launching `OpenForge` from `FaberOnline.exe`.

## [5.7.1] - FaberOnline v5.7.1
- **Fixed 3D Spartan-II & Elite bipeds falling back to 2D (`FaberOnline.exe` + `FaberOnlineLite.dll`):**
  - Resolved relative `maps_dir` paths against the FaberOnline suite directory so attached overlays launched from `FaberCE` or `OpenForge` always find local maps.
  - Set the proper working directory when `FaberOnlineLite.dll` spawns the attached `FaberOnline.exe` overlay host.
  - Added multi-root map discovery (suite `GAME MAPS`, linked editions, and the attached game's folder), single-pass Elite loading, background preloading, automatic retry after map imports, and updated the fallback pill to `NO MAPS FOUND (2D)`.
- **Fixed `F1` opening a cut-off WebView inside the in-game overlay (`FaberOnline.exe`):**
  - Disabled the bare `F1` WebView hotkey while in overlay mode and stopped in-game nameplate/guide signals from auto-launching WebView2, keeping `[Alt+F1]` and nameplate clicks on the curved Halo CE Guide Blade.
  - Expanded the overlay window to full monitor bounds whenever the user explicitly opens HaloStats Web from the Guide Blade, and restored the curved blade clip region whenever the WebView closes (including via `ESC` or header controls).
  - Updated overlay buttons and footer labels to drop misleading `[F1]` prompts.

## [5.7.0] - FaberOnline v5.7.0
- **Cleaner `06 FIRETEAM` layout (`FaberOnline.exe`):**
  - Replaced the raw invite code button label with `COPY INVITE`.
  - Lifted the `1.15x` scaling cap so Fireteam roster, friends, comms, and voice controls use larger, readable Overpass text.
  - Replaced seven repetitive empty slot bars with taller member cards and a single `+ OPEN FIRETEAM SPOTS (N OF 8 AVAILABLE)` callout card.
- **Spartan Profile cleanup & Identity Diagnostics (`FaberOnline.exe`):**
  - Fixed the `Motto` row overlapping the emblem and `ONLINE` status pill.
  - Moved raw `PC ID`, `Ed25519` key, and `Main Profile` details, plus `COPY ED25519 KEY` and `RESTORE HW ID`, into `Settings > Health > Identity Diagnostics`.
  - Streamlined the Profile hero actions to two wide buttons (`COPY FRIEND CODE` and `CUSTOMIZE SPARTAN >>`).
- **Larger Overpass typography across the Hub (`FaberOnline.exe`):**
  - Raised minimum font floors and scaling across Hub chrome, Social blades, Settings, and Downloads.
  - Widened the Downloads drawer and enlarged banner, action, and queue rows so labels fit comfortably.
- **Simplified chrome & Big Picture Mode (`FaberOnline.exe`):**
  - Removed the duplicate nested `CLOSE [ESC]` pill inside Settings.
  - Added Big Picture Mode (`[F11]`, top-bar `BIG PICTURE` toggle, Settings `BIG PIC` pill, `--big-picture` flag, saved in `ui.big_picture_mode`) with fullscreen borderless display, `1.18x` UI scale boost, larger font floors, auto-hide/restore mouse cursor on gamepad input, glowing `02 PLAY` focus ring, and expanded gamepad navigation (`LB`/`RB` in Settings, `A` in Downloads, `D-pad L/R` in Spartan, `A`/`X` in Fireteam).
  - Kept UI audio mute accessible from Settings and `[M]`.

## [5.6.0] - FaberOnline v5.6.0
- **Direct Messages & 15-Second Voice Messages (`FaberOnline.exe` + `halostats.cc`):**
  - Send and receive private text messages and 15-second Ogg Opus voice clips between friends in both `FaberOnline.exe` (under `Friends > MESSAGES & VOICE`) and the `halostats.cc` web drawer.
  - Record voice messages with a live 32-bar waveform meter, preview playback, and automatic expiry pruning.
  - Added a `RECENT & BLOCKED` list to add, message, mute, or block players you met online, with blocks enforced across messages, friend requests, and invites.
  - Added editable gamercard mottos shown on friend rows, your Profile card, and the `[Alt+F1]` Guide Blade.
- **Cross-Game Encrypted Party Voice (`FaberOnline.exe`):**
  - Talk across games in `06 FIRETEAM` and the `[Alt+F1]` overlay using Opus audio encrypted with Monocypher AEAD (`party_key` rotated on leave/kick), STUN NAT traversal, and automatic 1-hop Leader relay fallback.
  - Added a Party Voice bar with live mic meter, mute toggle, Push-to-Talk `[V]` / Open Mic switch, and Party / Game Chat mode, plus green speaking rings and per-member mute & volume controls on squad cards.
  - Added a `"Who's Talking"` HUD pill in both the Hub and in-game overlay and a dedicated `VOICE & MIC` tab in Settings with mic selection, VAD threshold, loopback test, volume, and Bloop chime preview.
- **Xbox 360 "Bloop" Notification Queue & Join-in-Progress (`FaberOnline.exe`):**
  - Upgraded bottom-center notifications to a 6-slot expanding pill queue with the synthesized `E5 -> B5` Bloop chime for friend requests, friends coming online, voice messages, game invites (with inline `JOIN`), and achievements.
  - Added `JOIN`, `INV`, and `MSG` quick buttons on online friend rows so players can jump straight into a friend's session or invite them.

## [5.5.0] - FaberOnline v5.5.0
- **Z-Buffered 3D Armory Preview (`FaberOnline.exe`):**
  - Replaced painter-sorted affine geometry with a perspective-correct software Z-buffered framebuffer (`384x512` max), removing triangle popping and UV swim on the Spartan-II and Sangheili Elite.
  - Added mouse-wheel zoom, drag spin inertia, anchored perspective pedestal rings, visor Fresnel reflections, and subtle armor FX accents around the biped.
  - Fixed truncated labels in `4. BIPED & ARMOR` by stacking the biped name and preset onto two lines and tightening helper copy.
- **Comms & Global Chat Polish (`FaberOnline.exe`):**
  - Added multi-line word wrapping (up to 4 lines), styled sender prefixes, vertical scrollbars on chat and friends lists, bottom-pinned scrolling with a `v LATEST` jump pill, unread room badges, and clickable channel roster player actions (`+ ADD` / `FRIEND` / `@MENTION`).
- **Full Gamepad & Keyboard Overlay Navigation (`FaberOnline.exe`):**
  - Added D-pad/arrow, `LB`/`RB` (`Q`/`E`), `A` (`Enter`), and `B` (`Esc`) navigation across both the primary Guide Blade and expanded sub-blades (`Friends`, `Chat`, `Customize`, `Themes`, `Stats`/`Profile`), with clear focus highlights.
- **Modular Refactor & Tooling:**
  - Split `fs_live_ui.c` into focused modules (`fs_live_ui_internal.h`, `fs_live_ui_customize.c`, `fs_live_ui_social.c`, `fs_live_ui_guide.c`) and `fs_main.c` into `fs_hub_chrome.{h,c}`, `fs_app_internal.h`, `fs_overlay_host.c`, and `fs_hub_modals.c`.
  - Added `tools/bump_version.py` (`--set`, `--bump`, `--check`) to keep all 10 version files synchronized and `tools/test_faber_v550.py` for automated blade hit-test, self-friend filter, multi-resolution headless dump, and release zip verification.

## [5.4.3] - FaberOnline v5.4.3
- **Larger Overlay Chat & Menu Typography (`FaberOnline.exe`):**
  - Scaled up the `[Alt+F1]` curved Halo CE Guide Blade and all sub-blade menus (row titles, badges, gamercard, clock, buttons, prompts, tabs, Friends cards, and `Comms & Global Chat` room pills, message log, input box, and roster) with a raised readability floor so overlay text is easy to read in-game.
- **Self-Friend Filtering (`FaberOnline.exe`):**
  - Hidden your own account from `ONLINE SPARTANS`, excluded yourself from the online Spartan counter (appending `(You)` in chat rosters), showed a muted `FRIEND` pill for existing friends instead of `+ ADD`, and blocked adding yourself as a friend both in UI and in `fs_faberlive_friend_add`.
- **Textured 3D Spartan-II & Sangheili Elite Preview (`FaberOnline.exe`):**
  - Decoded authentic Halo CE diffuse and multipurpose bitmaps at runtime from local `GAME MAPS/maps/*.map` caches (Xbox `ver=5` and PC/CE `ver=7/609`) with Morton unswizzling, DXT1/3/5 and uncompressed bitmap support, color-change/specular/self-illum armor tinting, armor skin patterns, visor tinting, wrapped UVs, and screen-space back-face culling so both the Spartan-II and Sangheili Elite render properly skinned inside the overlay.

## [5.4.2] - FaberOnline v5.4.2
- **Fixed rounded-border corner bleed across Hub cards (`FaberOnline.exe`):**
  - Replaced rectangular vignette gradients and scanlines on the `02 PLAY` hero artwork, custom shortcut hero, `05 SPARTAN` cards, `06 FIRETEAM` squad cards, 3D Spartan preview, and Theme Studio preview with rounded-contour fills, rounded scanlines (`fs_art_draw_rounded_scanlines`), and rounded nameplates (`fs_cosmetics_draw_nameplate_rounded`).
  - Increased rounded cover texture corner smoothness (`SEGS = 12`), inset hero overlays inside their rounded outline, and added a slightly wider margin between active content and adjacent curved blade tab ears.
- **Fixed curved blade hover & click hit-testing (`FaberOnline.exe`):**
  - Replaced straight-rectangle blade hitboxes with `hit_test_hub_blade_spine`, sharing the exact curve and tab-ear geometry used to draw the blades and testing in visual overlap order (outermost to innermost), so hovering or clicking anywhere between a blade's visible edges selects that exact blade.
- **Unified curved Halo CE overlay for Hub-launched & standalone `FaberCE` / `OpenForge` (`FaberOnline.exe` + `FaberOnlineLite.dll`):**
  - Stopped `FaberOnlineLite.dll` from opening the legacy Win32 popup on top of `FaberOnline.exe`'s overlay when hosted or when an attached overlay host is active, with increased toggle debounce (`260ms`).
  - Added silent `--attach-overlay-pid` hosting and `hub_exe_path.txt` registration in `%LOCALAPPDATA%\FaberOnline\runtime\` so standalone `FaberCE` and `OpenForge` launches automatically open the exact same curved SDL3 Halo CE Guide Blade when `FaberOnline.exe` is installed (falling back to the built-in Lite overlay only if `FaberOnline.exe` is absent).

## [5.4.1] - FaberOnline v5.4.1
- **Dedicated `06 FIRETEAM` Blade (`FaberOnline.exe`):**
  - Moved Fireteam out of the floating right-side overlay drawer into its own dedicated `06 FIRETEAM` blade with an 8-slot squad roster, party controls, online friends list, and Fireteam comms chat log.
  - Clicking `FIRETEAM`, pressing `F2` / gamepad `Y`, or choosing Fireteam in the Hub Quick Guide switches straight to `06 FIRETEAM`, so nothing floats over `PLAY` or the right-hand blades.
- **Smooth Anti-Aliased Curved Blade Edges (`FaberOnline.exe` + Guide Overlay):**
  - Increased curve tessellation to 96 segments with quintic C² easing and widened tab-ear shoulders, and added a soft `1.8px` alpha-feathered edge fringe along curved blade spines and Guide overlay shells.
  - Pinned the outermost left and right blade spines flush to the window borders so no dark triangular gap appears beside Blade `01`.

## [5.4.0] - FaberOnline v5.4.0
- **Curved Xbox 360 Blades 1888 Hub Redesign (`FaberOnline.exe`):**
  - Replaced straight gap-separated side pillars with sweeping convex curved overlapping brushed-metallic blade spines (`SDL_RenderGeometry`) with procedural horizontal brushed-aluminum grain, stepped upper-middle tab ears, depth-stepped silver-to-pewter shading, and directional cast overlap shadows.
  - Separated Hub and In-Game Overlay default themes (`ui.hub_theme = "Xbox_360_Classic"`, `ui.overlay_theme = "Halo_CE_Classic"`), moved Fireteam into a collapsible top-bezel drawer so right-side blades anchor edge-to-edge, added a live `HH:MM` bezel clock, harmonized blade-tinted translucent list wells with frosted ivory focus cards & emerald underglow, and added the left-sliding brushed-silver 360 Hub Quick Guide (`[Alt+F1]` or top gamercard).
- **100% Uniform Curved Halo CE `[Alt+F1]` Guide Blade Overlay (`FaberOnline.exe` + `FaberOnlineLite.dll`):**
  - Replaced the fullscreen 8-tab Hub overlay and centered Win32 Lite dialog with one uniform left-sliding curved Halo CE cobalt-glass Guide Blade silhouette (curved titanium-cobalt spine with glowing 4-quadrant cyan Halo Ring, live clock, frosted ice-blue Spartan gamercard, 6 uniform rows, recessed quick-utility bar, quick-chat input, frosted `FABERONLINE` badge, and two-stage expandable curved sub-blade) leaving the live game visible & dimmed on the right.
  - Eliminated `[Alt+F1]` double-popup collisions on `FaberCE` and `OpenForge` via `HALO_FABERONLINE_HOST_OVERLAY=1` while keeping `FaberOnlineLite.dll` active for armor/cosmetics/stats and standalone launches.
- **Hosted Games Auto-Listing (`halostats.cc` + `faber_social.c`):**
  - Synced active `social_presence` hosts (`join_address != ""`) straight into `live_lobbies` on heartbeat and inside `GET /api/lobbies`, raised `join_address` limits from `64` to `240` chars, fixed URL-based P2P invite routing in `FaberOnline.exe`, and triggered immediate heartbeat updates when hosting starts or stops.

## [5.3.4] - FaberOnline v5.3.4
- **UI Crispness, Rounded Corners & Contrast Overhaul (`FaberOnline.exe`):**
  - Replaced rectangular gloss/gradient overlays with true rounded-contour vector fills, top glosses, bottom vignettes, and rounded nameplate clips so no square corners leak outside blades, pills, buttons, top-bar items, or profile cards.
  - Upgraded 9-slice rounded box/border/shadow SDF textures from `128x128` to `256x256` with clamped corner scaling, added `2x` supersampled glyph rasterization with stem darkening, switched rotated blade labels to linear filtering, and raised minimum UI font sizes for crisp text at every resolution.
  - Harmonized top-bar buttons to dark brushed-slate pills with clean status dots instead of solid neon blocks, switched side blades to anodized dark-gunmetal titanium on dark themes (keeping brushed silver on `Xbox_360_Classic`), lifted dark-theme muted text luminance for legibility, and upgraded idle/hover/active button contrast.
  - Aligned the Spartan Profile right column with `halostats.cc`: `3,000 G` playable suite gamerscore (`FaberCE`, `SPV3`, `Stubbs`) and `OpenForge Studio` shown as `CREATOR TOOL`.

## [5.3.3] - FaberOnline v5.3.3
- **Monolith Architect Startup Intro (`FaberOnline.exe`):**
  - Added a 60fps native SDL3 startup sequence that plays while Hub assets, suite editions, and profile data finish loading in the background.
  - A cyan horizon laser expands the obsidian floor while 4 crystal plasma orbs spin continuously and 3 symmetrical Forerunner monolith tiers self-construct around them with blueprints, fabrication beams, and interlocking outer armor.
  - Reveals the hex-shield icon beside elevated chrome-and-cyan `FABER` and right-aligned 75%-height `LIVE` mirrored onto the reflective floor, with a procedural Web-Audio-style boot soundscape and architectural lock thuds.
  - Press any key, mouse button, or gamepad button to skip straight into the Hub; added a persistent `INTRO: ON / SKIP` toggle in Settings (`ui.skip_startup_intro`).

## [5.3.2] - FaberOnline v5.3.2
- **SPV3.4 (`v3.5.5` / `1fae3b57`) & OpenCE `1.1.0a` (`7cacd085`) Sync:**
  - Synced `FaberCore.exe` from `OpenCE-Launcher` `spv3.4-opence-1.1.0-testing` (`1fae3b57`, keeping `HALO_PORT_NETWORK_VERSION` at `46`).
  - Added device-aware menu glyphs, controller shortcuts across PC menus, postgame controller prompts, and updated name-entry keyboard modal (`menu_name_entry.inl`, `menu_button_glyphs.c`, `virtual_keyboard.c`, `xinput_sdl.c`).
  - Faded Modern dynamic shadows with active camouflage and temporarily limited AMD GPUs from Modern Soft to Modern Hard (`modern_shadows.c`, `modern_shadows_gl.c`, `menu_tags.c`).
  - Reconstructed invalid tangent frames on MCC BSP materials (`mcc_geometry.c`), preserved all squads and platoons on large MCC maps (`encounters.c`, `mcc_checkpoint.c`), fixed stale MCC Settings controller binding after saving Gamepads (`mcc_ui.c`), respected MCC damage flag 15 on co-op hit reports, and fixed kick jumps in Cursed Halo Again (`mcc_damage.c`, `damage.c`, `network_damage.c`).
  - Improved touch chat placement under HUD messages (`network_chat.c`, `hud_messaging.c`, `TouchLayout.java`) and Android musl mirror caching (`android_build.py`).
- **HaloStats.cc Waypoint Command & Rank Insignia Overhaul:**
  - Deployed UNSC Waypoint Command layout to `https://halostats.cc`, separating **OpenForge Studio** as custom map making only (no leaderboard or gamerscore track), adding Home Command, Fireteam Party Bar, Head-to-Head Compare, Cloud Saves & Devices, Live Comms Drawer, and `Ctrl+K` Command Palette.
  - Regenerated all 30 MCC Career Rank shields (`mcc_ranks_sheet.png`) and all 42 Skill Rank badges (`h3_ranked_sheet.png`) plus `port/linux/game/mcc_rank_icons_data.h`, and fixed Service Record emblem re-render (`state.view === "record"`).

## [5.3.1] - FaberOnline v5.3.1
- Upgraded FaberOnline Hub to **Classic 360 Chrome Blades**: sculpted 3D brushed-silver curved side blades, silky radial dome blade backdrops (per-blade multi-color on the default `Xbox_360_Classic` theme, unified theme color when any custom theme is active), glossy dark-slate top bar and Xbox 360 tray action bar with 3D `A`/`B`/`X`/`Y` badges.
- Overhauled button readability across the entire Hub: always-bold typography, luminous frosted-ivory active plates with jet-black ink, opaque brushed-slate idle buttons with crisp silver rims and shadowed white labels.
- Added **`00 WELCOME — SIGN IN`** landing screen with DPAPI-encrypted saved device accounts (`saved_accounts.dat`), per-profile mutually exclusive **Auto Sign-In** toggles, 3-tab Sign In / Create Account / 6-Digit Code form, Continue Offline, and top-bar profile Switch Account toggle.
- Fixed recursive fallback call in `apply_active_hub_theme`.

## [5.3.0] - FaberOnline v5.3.0
- **SPV3.4 (Confluence Launcher `v3.5.4`) + OpenCE `1.1.0` & Netcode `v46`:**
  - Synced `FaberCore.exe` to Confluence `OpenCE-Launcher` `v3.5.4` (`2cdb0823`): fixed SSR water slices, moveable scenery ground physics, Lumoria HUD/terminals, Thermal LUT, SPV3 Select Map row styling, `ui.yelo` loading offset callback, skulls UI, Firefight 0-lives Game Over & script suppression, and SPV3 dual-directory (`spv34\` with `spv3_maps\` fallback) scanning.
  - Merged OpenCE `1.1.0` (`f723d523`): added the **Headhunter** gametype alongside all 30 Ranked playlists and Firefight, new lobby / map-selection / map-vote / roster preview menus, UTF-8 / between-round lobby chat & server OP moderation (`ops.txt`), faster Modern shadows with 2048 cap and smooth map loading, mod high-res HUD support, and `display.nvidia_threading`.
  - Raised `HALO_PORT_NETWORK_VERSION` to `46` (advertising `44` for compatibility), renumbered `_distributed_message_spv3_coop{,_request}` to `113..114` (leaving `108..112` for lobby chat/status), gated stock capabilities (`0x08`) and preview (`0x10`) flags on non-modded advertisements so modded `0x08`=`SKULLS` / `0x10`=`SKULL_DROPS` never collide, and migrated `ranked_playlist`/`ranked_max_players` in `game_variant_options` from `0x27..0x28` to `0x6E..0x6F` (`PLAYLIST_PROFILE_OPTIONS_VERSION = 4`) so legacy v3 gametype saves upgrade cleanly alongside starting grenades.
- **Stubbs Dead SPV3 Code Removed (`suite_src/stubbs/`):** Removed unused SPV3 runtime, UI, extractor, and network hooks from `Stubbs.exe` (keeping OpenSauce `.yelo`/Lua and `spv3_inflate` for Stubbs ZIP imports, with all enum IDs reserved). `Stubbs.exe` shrank by `60,928` bytes and passed the `a10_plaza:coop` smoke test.

## [5.2.7] - FaberOnline v5.2.7
- **Stubbs Mission Scripting Sweep & Build Staging Fix (`suite_src/stubbs/`, `tools/build_suite_subproject.py`):**
  - Implemented distinct `players_current`, `players_origin`, and `players_nonorigin` HaloScript evaluators (plus co-op follower list support) so Severed Hand and Possession sequences track Stubbs' original body, current proxy, and possessed hosts separately.
  - Normalized Stubbs raw vitality values (`object_get_health`, `object_set_current_vitality`, `objects_set_current_vitality`, `object_set_maximum_vitality`), fixed `unit_special_attack*` power slot mapping (`2`=hand, `3`=head) and ready charge scaling, made `player_action_test_*` stay latched until `player_action_test_reset`, fixed `ui_map_first_load`, guarded `unit_enter_vehicle_now`, routed `object_activation_add_camera`/`add_object` through `players_compute_combined_pvs` without waking dormant actors, and normalized Stubbs unit vector drift before `unit_verify_vectors` failure logging.
  - Restored `stage_stubbs()` in `tools/build_suite_subproject.py` so rebuilt `Stubbs.exe` binaries stage cleanly into `build/windows/Suite/Stubbs/`.

## [5.2.6] - FaberOnline v5.2.6
- **3D Biped Preview Clip-Rect & Depth-Sort Fix (`port/fabersuite/fs_model3d.{h,c}`, `fs_main.c`):** Fixed `SDL_GetRenderClipRect` resetting clipping to `{0,0,0,0}` after loading `characters\cyborg\cyborg` (which blanked out the UI when opening `SPARTAN > CUSTOMIZE > 4. BIPED & ARMOR`), fixed the back-to-front triangle sort direction, and moved zlib streaming buffers off the worker stack onto the heap.

## [5.2.5] - FaberOnline v5.2.5
- **Stepped 5-Blade Side Tabs & Real-Time 3D Biped Preview (`port/fabersuite/fs_main.c`, `fs_model3d.{h,c}`, `fs_live_ui.c`):** Restored the classic Xbox 360 stepped 5-blade vertical side tabs and non-overlapping frosted top bar (keeping Hub-wide theming, removed `MAP VAULT` / `MOD LOADOUTS`, and the friend-request popup), and added an interactive 3D Spartan-II & Sangheili Elite preview in `4. BIPED & ARMOR` loaded from local `GAME MAPS/` with 3-point Gouraud shading and drag-to-rotate controls.

## [5.2.4] - FaberOnline v5.2.4
- **OpenCE 1.1.0 (`build-616`) Compatibility (`port/fabersuite/fs_editions.{h,c}`, `source/networking/`):** Added `OpenCE.exe` with `halo.exe` fallback, dual-EXE ZIP/uninstall checks, Windows Job Object process tracking, and modded-host advertisement flag isolation (`HALO_PORT_MODDED_VERSION_MARK` / `HALO_PORT_ADVERTISED_SKULL_DROPS_FLAG`).
- **Xbox 360–Style Hub Dashboard & Friend Request Popup (`port/fabersuite/`, `web/faberlive/functions/api/social.js`):** Streamlined the Hub to a horizontal 5-tab top bar (removing `MAP VAULT` and `MOD LOADOUTS`), wired live hub-wide theming and Theme Studio live preview, added a 2D color-tinted Spartan/Elite preview in `4. BIPED & ARMOR`, and added an animated bottom-center friend-request popup with sender emblem and accept/decline controls.
- **Standalone Built-In Overlays Preserved for `FaberCE` & `OpenForge` (`port/fabersuite/fs_editions.c`, `fs_main.c`, `FABERONLINE_CONTRACT.md`):** Restricted `HALO_FABERLIVE_OVERLAY="1"` and `HALO_NAMEPLATE_ENABLED="false"` to `FS_BRIDGE_EXCLUSIVE` embedded editions so `FaberCE` and `OpenForge` keep their built-in Guide Blade, Social Drawer, corner nameplate, and `FaberOnlineLite.dll` overlays (`[Alt+F1]` still opens the Hub overlay; `[Shift+Tab]` defers to the child while hidden; `OpenForge` added to `suppress_auto_heartbeat`).
- **Multi-Session `halostats.cc` Bearer Tokens & Clear Locker Auth (`web/faberlive/`):** Added the `user_sessions` table (up to 16 concurrent SHA-256-hashed sessions per account, legacy `session_token` fallback + auto-migration, single-session `logout`, and full revocation on password reset) so web, Hub, and game clients no longer log each other out, plus a clear `"Your session has expired. Please sign in again."` prompt on `/api/seasons` unlocks.

## [5.2.3] - FaberOnline v5.2.3
- **Cross-Fork Modularization & LTO Link Order (`port/linux/include/faber_game_hooks.h`, `port/linux/game/`, `tools/windows_build.py`):** Ported `OpenForge` (`f51faf28`) fork-agnostic `faber_game_hooks.{h,c}` (`FABER_GAME_HOOKS_VERSION == 1U`) and decoupled `faber_armor.c`, `faber_guide.c`, and `faber_social.c` via fail-safe `faber_hook_*` wrappers; deferred `msvc_comdat.c` to the end of `windows_link` inputs so `-flto=full` builds link cleanly without COMDAT symbol collisions.
- **File Share Per-User Like Deduplication (`web/faberlive/schema.sql`, `web/faberlive/functions/api/fileshare.js`):** Added the `fileshare_likes` table (`PRIMARY KEY (item_id, player_id)`) and idempotent `INSERT OR IGNORE` tracking in `POST /api/fileshare` (`action=like`) with regression coverage in `tests/test_faberlive_api.mjs` and `tools/test_security_hardening.py`.

## [5.2.2] - FaberOnline v5.2.2
- **Lite SDK DLL-Load & Overlay PID Hardening (`port/faberlite_sdk/faber_lite_loader.c`, `FABERONLINE_CONTRACT.md`):** Backported `OpenForge` (`fa314150`) explicit-path `LoadLibraryExA(..., NULL, LOAD_WITH_ALTERED_SEARCH_PATH)` loading, removed the unqualified CWD `LoadLibraryA("FaberOnlineLite.dll")` fallback, and enforced strict `1..16` ASCII digit PID validation (`fl_pid_is_digits`) on `HALO_FABERLIVE_OVERLAY_PID`.
- **HTTPS-Only & Redirect Downgrade Hardening (`port/fabersuite/`, `port/linux/`):** Blocked remote cleartext `http://` URLs and enabled `WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP` across `fs_social_v4.c`, `fs_pack_workshop.c`, and `fs_faberlive.c`, plus added portable C89 HTTPS-only / loopback-only validation in `community_net.c` and `firefight_stats.c` (`HALO_STATS_URL` / `stats.api_url`) backed by `tools/test_security_hardening.py`.
- **Repository & Build Hygiene:** Aligned `README.md` and `AGENTS.md` with current `FaberOnline.exe` / `FaberOnlineLite.dll` / `FaberCore.exe` / `Stubbs.exe` packaging, updated `tools/ci_build.py` `--lto=off --pgo=off` matching for `faberonline`, and audited `web/faberlive/` (`halostats.cc`) routes and security headers.

## [5.2.1] - FaberOnline v5.2.1
- **Web Backend & Portal Security Hardening (`halostats.cc`):** Added HSTS/CSP/frame/content-type security headers in `_headers`, eliminated WeakSet/unauthenticated bypass paths, added token revocation on logout/password reset, enforced signed `GET` (`X-Faber-*`) or Bearer scoping on `/api/social?action=poll` private DMs/friends/requests/invites and `/api/party` join tokens, added constant-time `ADMIN_KEY` comparison, blocked self-acceptance on `friend_respond` and `acct:` IDOR on seasonal receipts/progression, and failed closed when `RECEIPT_SECRET` is unset.
- **Portal UI & Accessibility Polish (`web/faberlive/`):** Fixed unescaped single quotes in `escapeHtml`, tournament palette text field (`tourPal.fg`), achievement/medal tooltip lookups, strict base64 checks on File Share image data URIs, Escape/backdrop modal dismissal, explicit `:focus-visible` states, `tabular-nums`, and `prefers-reduced-motion` support.
- **Native Hub, `FaberOnlineLite.dll`, SharedForge & Game Bug Fixes:** Fixed TOML backslash/quote escaping in `fs_config_save()`, Guide tab mapping (`0..4`), DLL handle unload on init failure in `faber_lite_loader.c`, hub-managed `is_signed_in()` resolution, HTTPS->HTTP downgrade prevention in `faber_lite_dll.c` / `fs_updater.c`, worker thread shutdown races, URL safety checks and `CompareFileTime` session selection in `fs_faberlive.c`, Fireteam auto-launch suppression (`launch_nonce_initialized`), signed `GET` support (`firefight_stats_build_signed_headers_ex` + `faber_social.c`), `faber_armor.c` init-order & clamped buffer appends, `faber_events.c` 64-bit UTC time & balanced JSON scanning, `win32_webview.c` `Alt+F1` / `Shift+Tab` / NUL-termination fixes, ZIP64 / `spv3_extractor.c` / `spv3_inflate.c` safety bounds, and `-DXML_STATIC` eliminating all Expat `LNK4217` linker warnings.

## [5.2.0] - FaberOnline v5.2.0
- **Halo SPV3.4 (`v3.4.5`) Full Parity in `FaberCore.exe`:** Upgraded the embedded SPV3 sub-engine to full SPV3.4 with 6-tier cache sub-engine isolation (`cache_subengine.*`, `opensauce_cache.*`), ZIP64/deflate-hardened `.zip` and existing-folder extraction, `QTypePro-CondBook.ttf` vector typography, native SPV3 cursor and remastered menus, 288-byte `SHB1` high-res HUD & 13-layer HudV5 curved visor, `doom.bin` DOOM mode & `photo.bin` Photo mode, cross-platform GLSL post-processing stack (6 quality presets, volumetrics, SSR, adaptive ACES HDR, MXAO, DOF, motion blur, CAS, lens flare/dirt, colorblind daltonization) with anti-double-bloom guard, 19 canonical articulated SPV3 ragdoll rigs + 9 faction body-weight sliders + loose rigid-body props + swaying flora + `[transform_fix]`, and Lua 5.4.9 + SPV3.4 4-arena Firefight & Co-op sync.
- **OpenCE `1.0.9` Netcode (`v45`), Draw Distance & Bloom:** Raised `HALO_PORT_NETWORK_VERSION` to `45` (backward compatible with `43`/`44`) with capability negotiation (`HALO_PORT_ADVERTISED_CAPABILITIES_FLAG`), CE Restart Game reliability fixes, `display.draw_distance` (`draw_distance.{h,c}`), and `display.bloom` gated off whenever SPV3 post-processing is active.
- **SPV3.4 Shell, MediaFire Link & Delta Folder Sync (`port/fabersuite/`):** Upgraded `HALO SPV3.4` paths to `GAME MAPS\spv34_maps\` (`HALO_SPV34_PATH`) while preserving automatic fallback to legacy `spv3_maps\` (`HALO_SPV3_PATH`), published remote-configurable `spv3_download_url` (`https://www.mediafire.com/folder/thwyn9vvbyakx/12-13-26`) via `/api/lite-manifest`, and added `fs_sync_spv34_delta_folder_ex` to copy only new/modified SPV3.4 `.yelo`, `controls/`, `lua/`, `doom.bin`, and `photo.bin` files while skipping unchanged files.

## [5.1.0] - FaberOnline v5.1.0
- **Biped & Armor Studio (HaloStats.cc Web Locker + FaberOnline Customize)**: Added full Spartan-II / Sangheili Elite species selection, preset pickers, and 18-color Primary / Secondary / Visor swatches syncing across HaloStats.cc, `FaberOnline.exe`, `FaberOnlineLite.dll`, `FaberCE`, and `OpenForge`.
- **Multiplayer Peer Armor Sync**: Added `GET /api/social?action=lobby_armor&lobby_names=...` (with `spartan_profiles` fallback), `faber_lite_fetch_lobby_armor`, `faber_lite_set_local_armor`, and `faber_lite_get_extra_cosmetic` armor keys so every peer sees each player's Spartan or Elite biped.
- **Team Colors vs. FFA Slayer Custom Colors**: Preserved authoritative Red/Blue team armor primary in team modes while still keeping Spartan/Elite biped swaps, and applied custom Primary/Secondary/Visor colors in FFA Slayer, Co-op, Firefight, and Forge.
- **FaberOnlineLite Overlay**: Fixed tab, auth mode, and chat room toggle buttons staying lit after switching away; inactive toggles now repaint immediately in a dimmer unlit state while only the active button stays highlighted.

## [5.0.1] - FaberOnline v5.0.1
- **Halo CE HUD Pickup-Prompt Weapon Mastery Nameplates (`np_16.png`–`np_55.png`):** Replaced all 40 weapon mastery nameplates across all 10 Halo CE weapons (`M6D`, `MA5B`, `M90`, `S2 AM`, `M19`, `T-25 PP`, `T-25 PR`, `T-33 NDL`, `M7057`, `T-33 FRG`) and 4 tiers (Bronze, Silver, Gold, Platinum) with clean-room holographic schematic renders matching the in-game HUD pickup-prompt icons, and rebuilt `mcc_weapon_mask[10]` offline fallback silhouettes in `mcc_emblem_nameplate_data.h`.

## [5.0.0] - FaberOnline v5.0.0
- **Halo CE Tactical Glass Overhaul (`v5.0.0`):** Consolidated `04 WORKSHOP` into a single-level `182px` left vertical sub-rail (`ASSET PACKS`, `FILE SHARE`, `COMMUNITY THEMES`, `SUBMIT THEME`, `LIVE THEME STUDIO`), paired with the `48px` collapsible Fireteam Avatar Dock, wireframe utility chrome, full-bleed `02 PLAY` hero stage, Mod Loadouts, `[Ctrl+K]` Command Palette, Map Vault, Post-Match Carnage Recap, and Live Invite Toasts.
- **Live WYSIWYG `[Alt+F1]` Overlay Theme Studio (`fs_theme_studio.{h,c}`):** Added a real-time split-screen overlay theme editor with 6 editable color slots (`BG`, `CHROME`, `PANEL`, `PRIMARY`, `SECONDARY`, `TEXT`), an inline 12-color Halo Tactical Palette picker, `corner_radius` / `overlay_alpha` / `scanline_alpha` sliders, `9-slice` toggle, 1-click **SAVE & APPLY** (`theme.toml` + `fs_overlay_theme_rescan()`), **EXPORT .ZIP** (PKZIP + SHA-256 pre-fill for `SUBMIT THEME`), and live scaled overlay preview.
- **6-Card Visual System Health Diagnostics (`fs_setup.{h,c}`):** Refactored Settings into a 3×2 System Health Diagnostic dashboard (`HALO MAPS`, `EDITION BINARIES`, `SHAREDFORGE PACKS`, `OVERLAY THEMES`, `SPV3 & STUBBS`, `TOOLS & SHORTCUTS`) with green/amber/red status lights, 1-click repair/import actions, and an **ADVANCED IMPORTERS ->** toggle.
- **Full Gamepad-First UX (`SDL_EVENT_GAMEPAD_BUTTON_DOWN` / `AXIS_MOTION`):** Added full controller navigation (`LB`/`RB` panels, `D-Pad`/Left Stick movement across lists, 3×2 Health grid & Workshop rail, `A` launch/select, `B` back, `Y` Command Palette, `X` Fireteam Dock, `Start`/`Back` drawers) with dynamic bottom controller prompts.

## [4.9.0] - FaberOnline v4.9.0
- **Visual `GAME MAPS` Vault & `.map` Header Scanner (`fs_map_vault.{h,c}` + `02 PLAY -> MAP VAULT`):** Added a bounds-checked Halo `.map` cache header parser supporting Retail PC, Custom Edition, Xbox, Demo, and MCC caches while skipping resource maps (`ui.map`, `bitmaps.map`, `sounds.map`, `loc.map`), with `Suite/map_favorites.txt` pinning, category filters (`ALL`, `MULTIPLAYER`, `CAMPAIGN`, `CUSTOM ED`, `FAVORITES`), paginated 3×2 grid cards, `LAUNCH` / `FORGE` actions, quick-launch map chips on `02 PLAY -> OVERVIEW`, `+map <name>` `HALO_MAP_LAUNCH` forwarding, and live `[Ctrl+K]` Command Palette `.map` search results.
- **Post-Match Carnage Recap (`01 COMMUNITY` + `fs_social_v4.{h,c}`):** Records pre/post-session XP, cR credits, matches, medals, duration, edition, and map on session exit and presents a dismissible **LAST SESSION CARNAGE RECAP** card with a 1-click **PLAY AGAIN** button.
- **Live Incoming Invite Toasts (`fs_faberlive.{h,c}` + `fs_main.c`):** Parses live `invites` from `/api/social?action=poll`, renders floating bottom-right Halo invite toast notifications with **ACCEPT & JOIN** / **DECLINE** buttons, and acknowledges responses asynchronously via `/api/social` `invite_ack`.

## [4.8.0] - FaberOnline v4.8.0
- **Halo CE Tactical Glass Overhaul & Collapsible Fireteam Dock (`02 PLAY` + Right Edge):** Collapsed the right Fireteam panel by default (`fireteam_rail_open = 0`) into a `48px` vertical avatar strip (`fs_social_v4_render_fireteam_dock`) that expands cleanly to `234px`, added wireframe outline top-bar utility controls (`[Ctrl+K] SEARCH...`, `DL`, `AUDIO`, `SETTINGS`, `FIRETEAM`), and redesigned `02 PLAY` with a compact edition rail, sub-navigation pills (`OVERVIEW`, `MAP VAULT`, `MOD LOADOUTS`), full-bleed hero artwork, inline Mod Loadout selector bar, and emerald `PLAY` action.
- **Mod Loadout Profiles (`fs_loadouts.{h,c}` + `Suite/mod_loadouts.toml`):** Added 1-click saved `.ofpack` preset switching (*Vanilla Stock*, *All Local Packs*, plus custom snapshotted profiles) with `+ SNAPSHOT CURRENT` and delete controls inside `02 PLAY -> MOD LOADOUTS`.
- **Universal Command Palette (`[Ctrl+K]`, `fs_palette.{h,c}`):** Added a global translucent fuzzy-search popup indexed across Halo editions, lobbies, Mod Loadouts, friends, and Hub commands (`Downloads`, `System Health`, `Overlay Themes`, `Host Lobby`, `Fireteam`) with full keyboard (`Up/Down/Enter/Esc`) and mouse support.

## [4.7.1] - FaberOnline v4.7.1
- **Modded Lobby Auto-Join & Per-Lobby Pack UX (`03 LOBBIES`):** Resolved the downloads badge deadlock so modded auto-join launches cleanly once active `.ofpack` transfers finish (`fs_downloads_has_pending_work`), deferred catalog resolution until `/api/packs` loads, re-verified every required `.ofpack` before launching, and added live `INSTALLED` / `AUTO-SYNC` / `UNLISTED` badges plus a `SYNCING MODS (X/Y) — [CANCEL AUTO-JOIN]` banner.
- **Hub Update Pill & Local Overlay Theme Packaging:** Added the clickable top-bar `HUB UPD vX.Y.Z` notification pill when a newer `FaberOnline.exe` release is staged/ready, implemented pure C89 PKZIP `.zip` packaging (`fs_overlay_theme_export_zip` + `PACKAGE ACTIVE .ZIP` in `04 WORKSHOP -> SUBMIT THEME` + `--test-theme-export`), added Fireteam `launch_ts` in `/api/party`, added live 4-color mini-overlay previews in `halostats.cc`, and added Suite 18 (`/api/lobbies`) API coverage.

## [4.7.0] - FaberOnline v4.7.0
- **Community Overlay Themes Workshop (`04 WORKSHOP -> OVERLAY THEMES (.ZIP)` + `halostats.cc/api/themes`):** Added a moderated community Overlay Theme browser, 1-click SHA-256 verified `.zip` installer (enforcing a strict 15 MB cap, zip-slip protection, required `theme.toml`, and `.toml/.png/.ttf/.otf/.txt/.md` extension allowlist), local `.zip` hasher & submission form, and admin `pending -> approved` moderation queue on `halostats.cc`.
- **Fireteam Management & Co-Launch Mod Sync (`/api/party` + `FIRETEAM` Rail):** Added Fireteam edition switching (`set_edition`), member kicking (`kick`), promotion (`promote`), periodic heartbeats, party-wide `required_packs` `.ofpack` auto-sync on leader launch, clipboard Fireteam code copy, and automatic leader succession when leaving a party.
- **Lobbies Host Modal & Verified Auto-Mod Join (`03 LOBBIES`):** Added map/mode cyclers, `PACKS: ON/OFF` toggle, and `CLOSE LOBBY` controls to the Host Modal, `SQUAD` quick-join buttons on LFG beacons, automatic re-enabling of disabled local packs, SHA-256 verification on auto-downloaded `.ofpack` mods (`fs_downloads_queue_pack_verified`), clear missing uncataloged pack warnings, and auto-join cancellation if a required mod download fails.

## [4.6.0] - FaberOnline v4.6.0
- **`FaberOnline.exe` Atomic Self-Updater (`--apply-update` / `--post-update`):** Added a manifest-driven, SHA-256 verified Hub self-updater with one-click **UPDATE & RESTART** in the Downloads drawer (`FS_DL_SELF_UPDATE`). Stages verified updates safely in `Suite\_update_stage`, swaps runtime binaries atomically, mirrors only the 5 stock `OverlayThemes` presets, preserves all user `GAME MAPS/`, `External/`, `SharedForge/`, configs, and custom themes, and cleans up stage artifacts automatically after relaunch.
- **`FaberOnlineLite.dll` v4.6.0 SHA-256 Background Runtime Auto-Updates:** Extended `FaberOnlineLite.dll` (`faber_lite_query_api(1U)` ABI v1 frozen) to check `lite-manifest` in the background (when signed in or overridden via `HALO_LITE_MANIFEST_URL`, and suppressed cleanly by `HALO_DISABLE_SELF_UPDATE=1`), verify `lite_abi_version == 1`, trusted hosts, valid MZ/PE headers, and exact 64-hex SHA-256 checksums before safely swapping `.old` -> new runtime builds in `%LOCALAPPDATA%\FaberOnline\runtime\`.
- **Opt-In Stable vs Testing Update Channel (`updates.channel`):** Added a **UPDATES: STABLE** / **UPDATES: TESTING** toggle in the Settings drawer header and `updates.channel` in `FaberOnline.toml` (default `"stable"`).
- **Streamlined 3-Step Onboarding Wizard:** Added Express Auto-Detect feedback in Step 1 (`LOCATE HALO MAPS`), a 1-click **QUEUE RECOMMENDED** button plus live `DL XX%` / `QUEUED` badges without closing the wizard in Step 2 (`CHOOSE EDITIONS`), and inline **OFFLINE CALLSIGN**, **SIGN IN (USER / PASS)**, and **6-DIGIT DEVICE CODE** tabs in Step 3 (`SPARTAN IDENTITY`).

## [4.5.0] - FaberOnline v4.5.0
- **Interactive Web Locker & Season Explorer (`halostats.cc` → `Locker`):** Added a full customization & permanent Seasons explorer tab to `halostats.cc` with live composited 64×64 Emblems (196), Nameplates (165+), Visor Styles (16), Mythic Armor FX (16), Weapon Skins (16), Armor Skins (16), Clan Tag & National Flags, Season 1–3 completion progress bars, 1-click `cR` unlocks (`POST /api/seasons`), and signed-out read-only preview mode.
- **Bidirectional Cloud-to-Desktop Cosmetics Sync (`COSMETICS_REV`):** Added monotonic `COSMETICS_REV` revision tracking across `halostats.cc` (`/api/social` `update_cosmetics` + `heartbeat`, `/api/seasons` `equipped`), `FaberOnline.exe`, and `FaberOnlineLite.dll` v4.5.0. Changes saved on `halostats.cc` now propagate down automatically into `cosmetics.txt` and trigger live `on_cosmetics_updated()` refreshes in FaberCE & OpenForge while preserving local in-game `ARMOR:` settings and per-PC opt-out toggles.

## [4.4.0] - FaberOnline v4.4.0
- **Season 3: *The Silent Foundry* (`s3_foundry`):** Added 16 Weapon Skins (`WSKIN:0..15`) and 16 Armor Skins (`ASKIN:0..15`) across 4 free starter finishes and 24 earnable Season 3 coatings (bringing the permanent catalog to 161 items across Seasons 1–3) selectable under **05 SPARTAN -> CUSTOMIZE -> 3. SEASONS** (`WPN SKINS` & `ARMOR SKINS`) and synced via `halostats.cc`.
- **Season 2/3 Challenges & Navigation:** Added `[WEEKLY]` and `[S2/S3]` challenge filter tabs plus a quick `[SEASONS ->]` jump button in **01 COMMUNITY**, backed by three non-expiring Season 2/3 challenges (`Reclaimer Veteran`, `Foundry Arsenal`, `Silent Sentinel`) in `/api/challenges`.
- **Client-Side Skin Shader Pass & Opt-Outs:** Added purely visual client-side diffuse/specular/pulse modulation in `FaberCore` for local first-person weapons, first-person hands, third-person Spartans, and held weapons without modifying `.map` files or netcode, paired with **Weapon Skins** and **Armor Skins** toggles in Settings (`cosmetics.show_weapon_skins`, `cosmetics.show_armor_skins`, `HALO_COSMETICS_WSKINS`, `HALO_COSMETICS_ASKINS`).
- **`FaberOnlineLite.dll` v4.4.0:** Kept `faber_lite_query_api(1U)` ABI v1 frozen while serving `"weapon_skin"`, `"armor_skin"`, `"weapon_skins_enabled"`, and `"armor_skins_enabled"` via `faber_lite_get_extra_cosmetic()`.

## [4.3.0] - FaberOnline v4.3.0
- **16 Mythic Armor Effects (`FX_ID:0..15`):** Added 4 free starter armor effects (*None*, *Shield Shimmer*, *Cryo Mist*, *Overcharge Sparks*) and 12 Season 2 *Reclaimer* particle effects (including *Blue Flame*, *Solar Flame*, *Grunt Birthday*, *Flood Pestilence*, *Cartographer Halo*, *Slipspace Lightning*, *Hardlight Crown*, and *Mythic Supernova*) selectable in **05 SPARTAN -> CUSTOMIZE -> 3. SEASONS -> ARMOR FX** and synced across `halostats.cc`, `cosmetics.txt`, and `FaberOnlineLite.dll`.
- **Client-Side Opt-Out Toggles:** Added **Custom Visors** and **Armor Effects** toggles in the Settings drawer (`cosmetics.show_visors`, `cosmetics.show_armor_fx`) and `HALO_COSMETICS_VISORS` / `HALO_COSMETICS_ARMOR_FX` environment controls so players can disable custom visors or armor particles locally at any time.
- **`FaberCore` & `FaberOnlineLite.dll` v4.3.0:** Rendered client-side armor particle emitters anchored to third-person/multiplayer Spartan head & spine markers with line-of-sight occlusion and first-person auto-suppression, and extended `faber_lite_get_extra_cosmetic()` with `"armor_fx"`, `"armor_fx_enabled"`, and `"visor_enabled"` while preserving ABI v1 (`faber_lite_query_api(1U)`).

## [4.2.0] - FaberOnline v4.2.0
- **Season 2: Installation 04 Reclaimer (`s2_reclaimer`):** Added 24 original Season 2 nameplates (`np_157..np_180`) across Battlefronts, Factions, and Mythic tiers plus 32 bespoke clean-room Season 2 emblem foregrounds (`164..195`), extending `emblems_fg_atlas.png` to `1024x832` (`196` emblems total).
- **16 Custom Visor Styles (`0..15`):** Added 4 free starter visors and 12 earnable Season 2 metallic visor tints synced across `FaberOnline`, `halostats.cc`, `cosmetics.txt` / `faberce_cosmetics.txt` (`VISOR_STYLE:`), and `FaberOnlineLite.dll`.
- **Seasons & Customize UI (`05 SPARTAN -> CUSTOMIZE` + `/api/seasons`):** Added `S2 (32)` emblem filtering, the `S2: Reclaimer (24)` pack tab in `2. NAMEPLATES`, and a 4-category browser (`S1 PLATES`, `S2 PLATES`, `S2 EMBLEMS`, `VISORS (16)`) with Season 1 & Season 2 progress tracking in `3. SEASONS`.
- **Backwards-Compatible `FaberOnlineLite.dll` v4.2.0:** Kept `faber_lite_query_api(1U)` ABI v1 intact while adding additive `faber_lite_get_extra_cosmetic("visor_style" | "visor_fallback" | "cosmetics_version")` and `fl_loader_get_extra_cosmetic()` in `port/faberlite_sdk/`.

## [4.1.2] - FaberOnline v4.1.2
- Aligned all 164 clean-room emblem foreground names (`k_fg_names` in FaberOnline and `g_emblem_fg_names` in FaberCore) and all 16 emblem background shapes (`emblems_bg_atlas.png` + `web/faberlive/app.js`) 1:1 with `tools/generate_original_emblems.py`, and updated emblem filters to `ALL (164)`, `CLASSIC (24)`, and `FRAMED (140)`.
- Redesigned all 10 Halo CE weapon mastery nameplates (`np_16..np_55`) and `mcc_weapon_mask[10]` with multi-part mechanical silhouettes and Halo CE signatures (M6D Smart-Link optic & knuckle guard, MA5B cyan ammo counter, M90 emerald tritium sights, S2 AM Oracle scope & muzzle brake, M19 SPNKr twin tubes & scope, Plasma Pistol emerald core, Plasma Rifle cyan core, Needler magenta Blamite crystals, M7057 perforated shroud & pilot flame, Fuel Rod Gun top clip & cannon bell).
- Hid Armor editing in FaberOnline (`05 SPARTAN` -> `CUSTOMIZE` now shows `1. EMBLEMS`, `2. NAMEPLATES`, `3. SEASONS`) and moved the Clan Tag editor directly into `2. NAMEPLATES`.
- Hardened cross-suite armor preservation: `fs_faberlive_cosmetics_save()`, `FaberOnlineLite.dll`, and post-exit Hub reloads now preserve in-game `ARMOR:` settings across `faberce_cosmetics.txt`, `%LOCALAPPDATA%\FaberOnline\cosmetics.txt`, and `halostats.cc`.

## [4.1.1] - FaberOnline v4.1.1
- Fixed File Share uploads in **04 WORKSHOP**: screenshots now validate PNG/JPEG headers cleanly (up to 380 KB), sort newest-first, preserve custom map folder selections across refreshes, escape metadata safely, and upload on a background worker thread so the UI never freezes.
- Fixed thread safety and edge cases across **01 COMMUNITY**, **03 LOBBIES**, and the **FIRETEAM** rail: added locking around shared social state, fixed the active live-event indicator, fixed the Fireteam `READY` toggle and Leader `LAUNCH` broadcast, prevented 1st-use lobby auto-join lockups, and fixed Fireteam Quick Chat input priority across all 5 panels.
- Reduced stack memory usage in `fs_audio.c` by streaming UI audio effects in small 4 KB chunks.
- Fixed `faberonline` presence normalization and cleaned up remaining legacy `FaberSuite` / `FaberLive` branding on `halostats.cc` (`web/faberlive/`), and modernized `tools/test_clean_assets.py` to verify synchronized SemVer strings dynamically.

## [4.1.0] - FaberOnline v4.1.0
- Fixed end-to-end emblem and cosmetics sync between FaberOnline, FaberOnlineLite.dll, FaberCE / OpenForge, and `halostats.cc`: mirrored `faberce_cosmetics.txt` to shared `%LOCALAPPDATA%\FaberOnline\cosmetics.txt`, wired `FaberOnlineLite.dll` to load local & cloud cosmetics cleanly (preventing zero-emblem overwrites), and synced heartbeat cosmetics + `country_idx` / `clan_tag` back into `spartan_profiles`.
- Enforced real progression unlocks on base-game nameplates (`np_00..np_83`) and emblem backgrounds (`0..15`) in FaberOnline's Locker / Customize UI matching in-game Career Level, Achievement, and Weapon Kill requirements, with live `cur / target` progress bars.
- Redesigned all 40 Weapon Mastery nameplate silhouettes (`np_16..np_55`) to look unmistakably like the 10 Halo CE weapons (M6D Magnum, MA5B Assault Rifle, M90 Shotgun, S2 AM Sniper, M19 SPNKr Rocket Launcher, Plasma Pistol, Plasma Rifle, Needler, M7057 Flamethrower, Fuel Rod Gun) and bumped cache invalidation to `4.1.0`.
- Refreshed `halostats.cc` (`web/faberlive/`) to FaberOnline v4.1.0 styling with live **Lobbies & LFG** and **File Share** gallery views, updated Sign In / 6-digit hardware linking instructions, and clear documentation of Ed25519 zero-PII device verification.

## [4.0.0] - FaberOnline v4.0.0
- Redesigned the launcher around five stepped Halo CE blades (`01 COMMUNITY`, `02 PLAY`, `03 LOBBIES`, `04 WORKSHOP`, `05 SPARTAN`), a collapsible right-hand `FIRETEAM` rail, and top-right slide-over drawers for Downloads and Settings.
- Added Community feed cards with featured weekly packs, weekly challenge progress bars, quick-resume launch, and File Share screenshot previews.
- Added the live `LOBBIES` & Looking For Group browser where clicking `JOIN` queues any missing `.ofpack` mods and auto-launches the target game with its invite or server address.
- Added the Workshop **File Share** gallery for browsing `F10` screenshots, uploading to `halostats.cc`, and bookmarking community shots.
- Added the 3-step first-run Setup Wizard (Map Importers, Editions, Spartan Tag), synthesized Halo CE UI audio with a `[M]` mute toggle, smooth 150ms motion toggle, and Discord Rich Presence (`Set Activity` pipe IPC).
- Restored the classic Warthog wireframe artwork for OpenForge, tidied `02 PLAY` by tucking uninstalled builds under `+ MORE EDITIONS`, and added centralized PNG nameplate loading in FaberCore for SPV3.

## [3.3.0] - FaberOnline v3.3.0
- **Clean-Room Branding, Key Art & Asset Provenance (`ASSET_PROVENANCE.json`):** Replaced the hexagonal Chief app icon (`tools/app_icon.py`) and all 11 launcher artwork pieces (`bg_forerunner.jpg`, `presets/preset_forerunner.jpg`, and 9 game/suite cards in `port/fabersuite/art/`) with 100% original clean-room visuals free of Halo/Stubbs screenshots and watermarks.
- **Clean-Room Centralized Cosmetics & Cache Invalidation (`halostats.cc`, `FaberOnlineLite.dll` v3.3.0):** Replaced Halo 3/4 emblems, skill ranks, tour shields, nameplate banners (`np_00..59`, `np_100..156`, preserving 24 public-domain national flags), 38 Firefight medals, 45 cyber-skulls, and 4 sound effects with original clean-room assets (`tools/generate_original_{emblems,ranks,nameplates,medals_skulls,sounds}.py`); stripped legacy `.fnp` files and ripped Halo emblem sheets; and added `fl_purge_stale_cosmetics_cache()` (`cosmetics_cache\cache_version.txt`) so upgrading `FaberOnlineLite.dll` to `3.3.0` automatically refreshes stale cached atlases/plates.

## [3.2.1] - FaberOnline v3.2.1
- Passed `HALO_FABER_COSMETICS_FILE`, `HALO_FABER_COSMETICS_DIR` (`%LOCALAPPDATA%\FaberOnline\cosmetics_cache`), and `HALO_NAMEPLATE_ENABLED=false` when launching `OpenForge` (`v1.14.2+`) from `FaberOnline`, syncing Hub cosmetics cleanly into OpenForge's in-game scoreboard & emblem renderer.

## [3.2.0] - FaberOnline v3.2.0
- Replaced `card_openforge.jpg` with the updated Warthog Forge wireframe scene (`1280x720`).
- Baked and deployed all 40 missing Weapon Mastery nameplate PNGs (`np_16.png`–`np_55.png`) to `halostats.cc/nameplates/` and updated `web/faberlive/app.js` + `/api/lite-manifest` (`3.2.0`).
- Fixed on-demand nameplate streaming in `fs_cosmetics.c` and `FaberOnlineLite.dll`: added strict 8-byte PNG header validation before committing `.part` files (auto-evicting any invalid cache files), added an async background nameplate downloader thread that immediately replaces temporary fallback textures when real PNGs arrive, and enabled hardware-linked nameplate sync at Hub runtime.
- Updated stepped Hub tabs to render full vertical Halo CE titles (`GAMES & TOOLS`, `DOWNLOADS`, `FABERLIVE`, `ASSET PACKS`, `CUSTOMIZE`, `SYSTEM`), refined the `HALO CE CLASSIC` cobalt/sapphire palette with double-hairline glass panels, and cleaned up stale `"FABERCE EXCLUSIVE"` customization labels into unified FaberOnline labels.

## [3.1.0] - FaberOnline v3.1.0
- Built the native Halo CE-styled **FaberOnline Lite Overlay** (`[Alt+F1]` / `[Shift+Tab]` / Guide API) inside `FaberOnlineLite.dll`, giving standalone `FaberCE` and `OpenForge` builds the full in-game Account & Profile (username/password sign-in, account creation, and 6-digit hardware recovery codes), Friends & Chat, and Service Record tabs over `%LOCALAPPDATA%\FaberOnline\` without needing `FaberOnline.exe` running.
- Mirrored `FaberOnlineLite.dll` to `%LOCALAPPDATA%\FaberOnline\runtime\FaberOnlineLite.dll` during staging and Hub startup so standalone builds immediately pick up the centralized Lite Overlay.

## [3.0.1] - FaberOnline v3.0.1
- Cleared the retired `--mode faberce` launch flag when spawning standalone `FaberCE v3.0.0`.
- Retired embedded `port/forge/` and `suite_src/openforge/` copies and their legacy build rules now that `FaberCE v3.0.0` (`SutlabSol/OpenCE-Faber`) and `OpenForge v1.14.0` (`SutlabSol/OpenForge`) ship standalone via GitHub Releases.

## [3.0.0] - FaberOnline v3.0.0
- Rebranded the stepped Halo CE launchpad to **FaberOnline** (`FaberOnline.exe`, 6 stepped panels: `01 GAMES & TOOLS`, `02 DOWNLOADS`, `03 FABERLIVE`, `04 ASSET PACKS`, `05 CUSTOMIZE`, `06 SYSTEM`).
- Built lean Forge-free `Suite/FaberCore/FaberCore.exe` to host Original Xbox (`--mode xbox`) and Halo SPV3 (`--mode spv3`) alongside `Suite/Stubbs/Stubbs.exe`.
- Decoupled FaberCE and OpenForge back to external standalone GitHub releases (`External/FaberCE/`, `External/OpenForge/`) with 1-click install, `LINK EXISTING .EXE...` support, `FaberOnline` overlay/identity bridge handoff, and automatic standalone in-game updater suppression (`HALO_UPDATE_AUTO=false`, `HALO_DISABLE_SELF_UPDATE=1`) while managed by FaberOnline.
- Added the **Steam-style `02 DOWNLOADS` Manager** with live 48-sample network & disk MB/s telemetry, Pause/Resume (`Range`) and Cancel support, installed-only external GitHub update checks, bottom-bar active transfer pill, and a dedicated **HALO SPV3.3** acquisition/import card (`GET SPV3.3.0 (MODDB)` + local `.zip`/`.exe`/folder import).
- Added centralized **`FaberOnlineLite.dll`** (`port/faberlite_sdk/` C ABI v1) sharing `%LOCALAPPDATA%\FaberOnline\` credentials, on-demand cosmetics caching (126 KB emblem atlases + equipped/viewed `np_<id>.png` only — no bundled 101-plate archives), and 1-click **6-digit hardware recovery codes** (`generate_device_code`, `reset_password_by_code`, `login_by_code`) for optional HaloStats.cc login.
- Added an automatic non-destructive directory layout migrator (`fs_migrator`) preserving user maps, saves, and projects with `.pre_v<ver>.bak` backups and migration logs.

## FaberSuite v2.34.0
- Rounded Halo CE stepped 5-panel Hub (`01 GAMES & TOOLS`, `02 FABERLIVE`, `03 ASSET PACKS`, `04 CUSTOMIZE`, `05 SYSTEM`) with compact 2x5 horizontal Nameplates (10 per page).
- Authentic community hero artwork across all editions, crediting `LittleHelper` for FaberCE and Content Evolved artwork.
- Stubbs the Zombie PC `.ISO` extractor (streaming ISO9660/Joliet and spanned `Data1.cab`–`Data11.cab` MSZIP extraction) in both `FaberSuite.exe` and `Stubbs.exe`.
- Removed persistent main-menu corner nameplates and kept Original Xbox mode pure 2001 while showing your FaberLive nameplate, emblem, and rank inside FaberCE, SPV3, and Stubbs scoreboards.
- Switched the FaberLive in-game overlay toggle to `Alt+F1` (+ `Shift+Tab`, Guide), freeing `F10` for screenshots and keeping `F12` for mouse release.
- Folder-based custom themes under `Suite/OverlayThemes/` (`theme.toml`, 9-slice `bitmaps/*.png`, `fonts/*.ttf`) styling the `[Alt+F1]` Overlay only while the Desktop Hub stays Halo CE Classic blue.
- Added toggleable Mantle CS Portable modding tool integration (Stable & Beta channels, automatic `hub.mantlecs.com` portable `.exe` download, and website link).
- Added Custom `.EXE` shortcut management (presets, randomizer, custom image, or solid color) launching games with pure overlay support and `"Custom"` FaberLive presence with zero stat tracking.
- SharedForge Community `.ofpack` Asset Pack Browser, subscriptions, and GitHub Release (`<= 2 GB`, SHA-256 verified) review workflow across FaberSuite and HaloStats.cc.

## FaberCE v2.26.1
- **SPV3 Weapon Pickup Icon Alignment (`source/interface/hud_messaging.c`):** When halving unclipped `>= 128px`-wide Custom Edition / SPV3 interface pickup bitmaps (`pickup_icons_v5`) inside `render_state_bitmap()`, shift `point.y` up by `(short)(bitmap->height * bitmap_scale * 0.5f + 0.5f)` so weapon icons center cleanly on the pickup prompt line instead of sitting too low.
- **SPV3 `cheat_all_weapons` Bluescreen Crash Fix (`source/game/cheats.c`, `source/camera/dead_camera.c`):** Added `spv3_cheat_weapon_skip()` gated by `custom_edition_cache_spv3_loaded()` to skip SPV3 anti-cheat trap, dummy, vehicle, sprint, and cinematic `weap` tags (`cheat_all_weapons`, `empty_weapon_*`, `a_crash`, `\crash`, `\suicide\`, etc.), guarded null `globals`, and added `dead_camera_point_valid()` / `dead_camera_sanitize_point()` bounds checks (`±5000.f` and finite) in `dead_camera_new()` / `dead_camera_update()`.
- **Config Log-Spam Polish (`port/linux/src/port_config.c`):** Restored the `debug.show_resolution` setting entry (`HALO_SHOW_RESOLUTION`) so `source/main/main.c` no longer logs `settings: no such setting debug.show_resolution` every frame on Windows.

## FaberCE v2.26.0
- Integrated the 5-stage **3-Card Launchpad & OpenSauce / Lua / SPV3 Suite** (`OpenCE-Launcher` parity on `testing`, branded **`FABERCE`**):
  - **PR1 — 3-Card Interactive Launchpad (`launchpad_art.c`, `launchpad_pre.c`, `launchpad_mode.c`):** Added 1:1 Launchpad title selector (`1. ORIGINAL XBOX -> 2. FABERCE -> 3. HALO SPV3`) with `display.startup_screen` (`launchpad`, `xbox`, `faberce`, `opence`, `spv3`), content setup & `.iso`/SPV3 importer, `[F6]` Return-to-Launchpad (keeping `[F9]` exclusive to the FaberCE Guide Blade), and clean chrome isolation so FaberCE/SPV3 frames never bleed between modes.
  - **PR2 — Native OpenSauce (`.yelo`) Loader & Runtime (`yelo_maps.c`, `opensauce_hs.c`, `opensauce_bsp_sets.c`, `opensauce_transforms.c`, `custom_edition_cache.c`):** Added `.yelo` 64 MiB tag cache backing (scoped strictly to `.yelo` maps so FaberCE Forge `.map` exports remain 22 MB / 23 MB compatible), virtual resource extent tokens (`COMBINED_TOKEN_BASE`), 38 `os_*` HS functions, and Yelo singleplayer/multiplayer browser integration alongside FaberCE's Forge Maps.
  - **PR3 — Sandboxed Dual Lua 5.4.9 Runtime (`ce_lua.c`, `ce_lua_vmem.c`, `port/third_party/lua54`):** Embedded sandboxed Lua 5.4.9 (`LUA_COMPAT_5_3`, 16 MiB per-VM cap, 250k instruction watchdog, no filesystem/FFI escapes) and the virtual-address Chimera compatibility layer.
  - **PR4 — SPV3 Campaign Co-op, Firefight & Native Menu Wiring (`spv3_coop.c`, `spv3_maps.c`, `menu_tags.c`, `menu_functions.c`, `game_engine.c`, `mcc_loading.c`):** Added 128-player SPV3 Co-op & Firefight networking (`_distributed_message_spv3_coop = 108`, `_distributed_message_spv3_coop_request = 109`), SPV3 Noble difficulty slot & scoreboard integration, and SPV3 menu artwork/previews alongside FaberCE's holographic loading screen, Live UI Studio (`[F7]`), WebView2 Guide Blade (`[F9]`), and Social Drawer (`[F10]`).
  - **PR5 — Native SPV3 Settings & Cross-Platform GLSL Post-Processing (`xgpu_post.c`, `xgpu_spv3_post.h`, `port_config.c`, `render.c`):** Added native SPV3 settings persistence (`[spv3]` in `config.toml`: Bloom, MXAO, DoF, Motion Blur, Lens Flare/Dirt, Visor, Film Grain, CAS Sharpening, Colorblind, Gamma, G-buffer, Depth Fade) and full-screen GLSL post-processing.

## FaberCE v2.25.1
- Fixed achievement unpinning (`firefight_stats.c`, `menu_functions.c`): `firefight_stats_toggle_pinned_achievement()` now unpins an already-pinned achievement by shifting remaining pinned slots left and setting trailing slots to `NONE` (`-1`), preserves `-1` in `PINNED:` profile loading, omits `-1` slots from JSON telemetry exports, dispatches async profile sync, and adds direct **`UNPIN`** buttons on Tab 0 (`OVERVIEW`) alongside hover/click **`UNPIN`** in Tab 4 (`ACHIEVEMENTS`).
- Strengthened background black dimming (`0xF202060EUL` -> `0x7802060EUL`) behind the WebView2 Guide Blade / Leaderboards & `[F10]` Social Drawer (`firefight_hud.c`) plus injected Halo CE panel & button CSS inside `win32_webview.c`.
- Added a full-screen Social-style black cover (`0xE4020710UL`), opaque `0xF6040C18UL` panel backing, legacy XML control hiding (`service_record_update`), and consistent Halo CE `firefight_draw_social_box` / `firefight_draw_social_button` / `firefight_draw_social_pill` styling across all Service Record Dossier tabs & buttons and the Remote Player Inspection modal (`menu_functions.c`).

## FaberCE v2.25.0
- Added the **Xbox 360–Style Halo CE In-Game WebView2 Guide Blade** (`port/windows/src/win32_webview.c`, `port/linux/game/faber_guide.c`): opens https://halostats.cc directly inside the game window over Microsoft Edge WebView2 (`WebView2Loader.dll` running out-of-process to protect FaberCE's 32-bit `0x80000000` contiguous memory window) with automatic fallback to desktop browser launch (`platform_open_web_overlay()`) if the WebView2 runtime is unavailable.
- Styled the Guide Blade chrome and injected live HaloStats CSS/routing scripts (`--faber-accent`, `--faber-panel`, `--faber-bot`) with 5 tabs (`MY PROFILE`, `LEADERBOARDS`, `CHALLENGES`, `EVENTS`, `COMMS`), `[F9]` / `[Shift]+[Tab]` / `[Escape]` hotkeys, a client-safe `guide` console command, Header navigation (`<`, `R`, `WEB`, `SOCIAL`, `X`), and full-screen click-outside dismissal.
- Added **Directional Edge-to-Transparent Gradient Dimming** (`firefight_draw_edge_gradient_dim()`) paired with background input lock (`xinput_sdl.c` & `ui_widget.c`) for both the `[F10]` Social Drawer and the Faber Guide Blade, plus a **`GUIDE`** header button inside the Social Drawer and **`HALOSTATS`** WebView button on the Remote Player Inspection modal (`menu_functions.c`).
- Bundled `WebView2Loader.dll` and `WebView2-LICENSE.txt` in `FaberCE-windows-release.zip` and preserved `Faber_data/webview_cache/` across self-updates (`updater.c`).

## FaberCE v2.24.5
- Fixed Firefight scoring awarding negative ally-kill points when fighting hostile UNSC Marines/ODSTs (`campaign_score.c`, `firefight.c`, `firefight_generators.c`): added `firefight_team_is_hostile_to_players()` and `firefight_is_tracked_enemy_unit()` so hostile UNSC units convert negative campaign ally table values into positive enemy points, contribute properly to Firefight kills/medals/scaling, and can damage Firefight generators while friendly allies in Covenant waves remain penalized on betrayal.
- Fixed the crash when injecting a custom PNG (such as `main_menu/halo_logo`) via `[F7]` Live UI Forge Mode and reloading (`[F8]` / `SAVE XML` / `ui_theme_reload`) by scrubbing deleted/closed `widget_instance` pointers from `ui_mouse_targets[]` and `ui_live_editor` state (`ui_widget.c`, `ui_live_editor.c`), reordering `main_loop` so widgets/menu unload before `halo_menus_reload()` (`main.c`, plus deferring `halo_menus_reload()` while in-game), fixing `ui_mouse_scroll_row()` missing `return FALSE;`, and resetting PBO/row-length GL unpack state in `hud_hires.c`.
- Added 1-click **DEFAULT UI** / **RESET UI TO DEFAULT** and **NEW THEME** / **CREATE NEW THEME** actions (`ui_theme_reset_to_default()`, `ui_theme_create_new()`) across `[F7]` Live UI Forge Mode's bottom toolbar, `Settings -> UI`, and `ui_theme_reset` / `ui_theme_new` console commands so players can revert cleanly to default or start a fresh theme folder without losing existing saved themes.

## FaberCE v2.24.4
- Removed the Controls, Difficulty, and Current Level text readouts on the Select Profile card (`menu_functions.c`) and enlarged the 3D Spartan/Elite preview to full card size (`436, 108, 586, 396`) across both selection and editing.
- Updated the holographic loading backdrop (`loading_hologram_gl.c`) to a deeper traditional Halo blue with brighter lighter-blue dots popping clearly against it, and converted the bottom loading bar (`bake_loading_bar_assets.py`, `k_bar_frag`) to stretch full-width flush along the bottom edge with a black-to-dark-Halo-blue vertical fade and a clearly distinguishable slightly lighter dark-blue progress fill.

## FaberCE v2.24.3
- Spread Map BSP dot-matrix assembly across the full `[0.0, 1.0]` wave over ~85% of the loading duration (`3.4s` build + `0.6s` showcase on the 4-second floor) in `loading_hologram.c` and `loading_hologram_gl.c`.
- Redesigned the continuous holographic loading bar in Halo CE Pause/Objectives Menu UI styling (`#0A2649 -> #050D1C` navy backdrop, chamfered `#2896FF` outer housing, recessed dark inner gutter, and continuous Halo CE Menu Blue `#6BB8FF -> #2896FF -> #0B3980` glass fill) via `bake_loading_bar_assets.py` and `k_bar_frag`.
- Fixed missing Map Name and download status text during P2P and MCC map downloads (`map_share.c`, `mcc_share.c`, `loading_hologram_gl.c`, `text_hires.c`) by deferring label GL texture uploads out of `render_frame()`, resetting GL unpack state, moving legacy `_interface_font_terminal` checks below the hologram hook, and rendering download telemetry cleanly with `Overpass-900.ttf`.

## FaberCE v2.24.2
- Fixed tight-ink height and right-edge bounds in `text_hires_rasterize_banner()` (handling `OpenCE-Regular.ttf`'s positive `hhea.descent`) and added right-edge margin padding in `loading_hologram_gl.c` & `campaign_score.c` so bottom-right map titles and Campaign Scoring names/timers never clip.
- Fixed Campaign & Multiplayer Escape Pause Menu vertical alignment (`forge_hooks.c`) by centering the option list inside the safe interior between `pause_dialog_bkd` and `button_key_sm` rather than applying a fixed upward shift, preventing `RESUME GAME` from overlapping the top box border.
- Moved the in-game `[U] CHAT` pill (`faber_social.c`) downward from `y=70` to `y=104` (draw and click hit-test) so it sits cleanly below weapon ammo counters like the Assault Rifle magazine pips.
- Upgraded local Installation 04 Halo Ring hologram synthesis (`loading_hologram.c` v3 `.holo` cache) to decode `a10.map`'s `halo inner ring` and `halo outer ring` DXT1 bitmaps locally into outer Forerunner geometric hull plating patterns and 3D inward-rising inner mountains/continents & oceans, paired with a smooth two-stage inner-ring dive-in -> downloaded Map BSP zoom transition (`loading_hologram_gl.c`).

## FaberCE v2.24.1
- Fixed full-map BSP extraction in the Holographic Loading Screen by reading `compressed_vertex_data` (32-byte stride, matching the Halo CE/Xbox/MCC engine path) with 70% area + 30% edge/ridge sampling, switching to a clean single-direction 360° rotation (no spin-back), and setting `display.hologram_loading_seconds` default to a safer 4-second combined floor (MP/Co-Op skippable once loaded; SP/Forge full 4s).
- Styled the stepped blue loading bar and title typography closer to Halo CE using generated clean-room beveled bar assets (`port/assets/loading/`), embedded `OpenCE-Regular.ttf` (`OpenCE-OFL.txt` packaged cleanly), a tighter half-length right shelf flush with the map title, and local runtime `.holo` point-cloud caching in `Faber_data/hologram_cache/` (excluded from Git & releases).
- Integrated the Holographic screen across legacy loading, Map Downloading (`map_share.c` P2P & post-consent `mcc_share.c` Workshop/host downloads using close-up fly-arounds of Installation 04's Halo Ring extracted locally from `a10.map` + seamless transition into map loading), and Forge Xbox Tag Cache building (`BUILDING CACHE`, morphing BSP-to-BSP live as maps index).

## FaberCE v2.24.0
- Added a 3D Holographic BSP Dot-Matrix Loading Screen (OpenGL 3.3 Core / ES 3.0) across playable Campaign, Multiplayer, MCC Workshop, Custom Edition, and Forge maps, sampling geometry across all scenario BSPs on multi-BSP campaign levels and rendering an Xbox-inspired beveled blue progress bar with the map title (`display.hologram_loading`, `display.hologram_loading_seconds`, plus `hologram_preview` console command).
- Fixed custom PNG injection failures in `[F7]` Live UI Forge Mode caused by Xbox path macro translation (`platform_fopen_host`) with upfront PNG validation (`8-bit`, non-interlaced, `<= 8192px`), and added `[F7]` move/resize/tint/hide overlay editing for the main menu Nameplate (`menu_nameplate`) and Faber Logo (`faber_logo`) while keeping `social_tab` and `social_chat` fixed.
- Fixed the Sangheili Elite playable character death crash by pre-resolving Elite/SpecOps donor models on map load/loadout changes outside `render_frame()`, validating model buffers (`model_port_ready_for_render()`), persisting frame-lifetime armor color arrays, clamping bone indices, and mapping region permutations cleanly.
- Improved the `[F10]` Social drawer UX so inspecting a remote player's profile automatically minimizes the drawer and reopens it when you close the profile.

## FaberCE v2.23.1
- Fixed `[F7]`, `[F8]`, `[Escape]`, arrow nudge/resize, and `+/-` hotkeys for In-Engine Live UI Forge Mode using live SDL key polling (`platform_ui_editor_poll_keys()`), bypassing `XInputDebugGetKeystroke()` filtering while locking underlying menu/player controls during editing.
- Added 4-corner drag-to-resize handles (`TL`/`TR`/`BL`/`BR`), `Ctrl+Arrows` / `+/-` keyboard sizing, quick `BACKDROP` button, and real bitmap bound-fitting (`fit_bounds` + widescreen full-screen backdrop widening) in `ui_live_editor.c` and `ui_widget.c`.
- Added smooth 8-handle resizing without canvas rebuild mid-drag, recursive child menu layout display, and a dedicated **Backdrops & Art** tab in the Companion Visual Theme Studio (`tools/ui_theme_studio/`) for editing shared menu backdrops (`bitmaps/gradient`, `list_field`, `alert_bkd`, gamemode panels) and Unknown/Custom Map placeholders (`<override bitmap="..." frame="..." png="..."/>`).

## FaberCE v2.23.0
- Added full Client-Side UI & HUD Theme Customization (`Faber_data/themes/<id>/`) with `theme.toml`, `inherits` fallback layering, recursive menu XML/PNG `<override>` patches, `hud/hud_layout.xml` + custom HUD PNGs, `overlays/overlays.xml`, `social/*.png` + left/right social drawer alignment, `forge/forge_ui.xml`, `fonts/fonts.json` + `.ttf`, and `cursor/menu_cursor.png`.
- Added `Settings -> UI` controls (`UI THEME`, `FORCE HUD THEME`, `LIVE UI EDIT MODE [F7]`, `EXPORT STARTER THEME PACK`, `RELOAD ACTIVE THEME [F8]`) plus `ui_theme_reload`, `ui_theme_export`, and `ui_edit` console commands and external `.reload_trigger` hot reload.
- Added In-Engine Live UI Forge Mode (`[F7]` / `Shift+F7` in Forge) for interactive live dragging, resizing, recoloring, PNG swapping, element hiding, and direct XML saving across menus, HUD, overlays, and Forge.
- Added standalone Companion Visual Theme Studio (`tools/ui_theme_studio/` + `Launch_UI_Studio.bat`) staged in Windows builds and packages, protected `Faber_data/themes/` in the updater, and enabled flexible PNG color-type decoding (`png_decode_rgba_flexible`).

## FaberCE v2.22.0
- Fixed custom UI main menu maps breaking the 3D animated Spartan-II & Sangheili Elite showcase (`menu_chief.c` now checks `cache_files_loaded_scenario_type()` and loads after `mods_tags_loaded()` in `cache_files.c`).
- Deleted legacy 2D Spartan sprite fallback (`hd_spartan_data.h`, `bake_hd_spartan_asset.py`, `hd_spartan_mk5_source.jpg`, `firefight_draw_hd_spartan*`) and fixed the 5x duplicate `04. CHEST / TORSO` row bug on the Armor Hall Sangheili Elite tab (`menu_functions.c`).
- Fixed signed Chat & Heartbeat HTTP `401` errors caused by `headers[160]` truncation in `community_net.c` (expanded to `headers[1024]`), and added HTTP response status logging, error toasts, and immediate poll refresh in `faber_social.c`.
- Added Global `ONLINE` Players board (`online_players[]` in `halostats-web` + `ONLINE` tab in-game with `+ADD`) and persistent `ONLINE` / `AWAY` / `OFFLINE` presence status (`social.status` config, clickable status pill in the Social drawer, `/status` chat command, and live sync on `https://halostats.cc`).

## FaberCE v2.21.2

- **9-Slice / 3-Slice / Icon Atlas UV Fix (`firefight_hud.c`)**:
  - Replaced `draw_bitmap_in_rect()` (which ignored `bitmap_rect->x0/y0` and stamped top-left border pixels across interior slices) with direct UV-sliced `ff_draw_bitmap_uv()` (`rasterizer_psuedo_dynamic_screen_quad_draw`) in `ff_draw_9slice()`, `ff_draw_3slice()`, `ff_draw_3slice_v()`, and `firefight_draw_social_icon()`, eliminating the 3x3 blue cross-lines and doubled button caps.
- **Vertical Right-Edge `S O C I A L` Tab, Flush-Right Slide-Out Drawer & Widescreen Chat Text Fix (`bake_social_ui_assets.py`, `firefight_hud.c`, `faber_social.c`)**:
  - Baked left-rounded, flush-right Forge UI textures (`social_forge_drawer_right.png`, `social_forge_side_tab_normal.png`, `social_forge_side_tab_focus.png`) directly from the Halo CE Forge menu bitmaps.
  - Replaced the bottom-left Social button with an animated vertical center-justified `S O C I A L` slide-out handle and flush-right Social Roster drawer, while keeping `[T] CHAT` / `[U] CHAT` docked cleanly in the bottom-left corner.
  - Switched `faber_social_draw()` and `faber_social_handle_pointer()` to full-screen `[0 .. halo_screen_width()]` coordinates with explicit `clip_rect` bounds in `soc_draw_text()`, fixing the 16:9 negative-X text clipping that hid `[T] CHAT`.

## FaberCE v2.21.1

- **Forge Mode Menu Images & Fonts for Chat / Social UI (`tools/bake_social_ui_assets.py`, `firefight_hud.c`, `faber_social.c`)**:
  - Generated Chat & Social UI panels, channel tabs, pill inputs, and action buttons directly from the exact Halo CE / Forge Mode source PNGs (`objectives_left/center/right`, `pausebox_left/center/right`, `option_bkds_sm`, `text_button_background`) as crisp 9-slice and 3-slice `D3DFMT_A8R8G8B8` textures (`social_forge_*.png` & `faber_social_ui_data.h`).
  - Rebuilt [T]/[U] Chat and [F10] Social Roster rendering in `faber_social.c` to use `ui_theme_font(TRUE/FALSE)` (`ui\large_ui` / `ui\small_ui`) and `ui_theme_accent_color()` (`#2896FF`), preserving the compact panel footprint and updated pointer hitboxes.
- **Emblem Placement, Glow Removal & HD Quality Upgrade (`tools/bake_emblem_nameplate_assets.py`, `menu_functions.c`)**:
  - Switched Halo 3 emblem extraction to per-row blob seam splitting + 6x Lanczos UnsharpMask + crisp sigmoid AA, and upgraded Halo 4 extraction with per-row local background subtraction, neon chart-glow elimination, and optical centroid centering + inscribed radial scaling so all 164 multi-layer emblems sit cleanly inside beveled backgrounds.
  - Fixed `PROFILE_STEP_EMBLEM_GRID` header (`SELECT EMBLEM`), `fullscreen_glass` overlap suppression, live preview state sync, and right-card 84x84 showcase centering in `menu_functions.c`, synced 1:1 to `halostats.cc`.

## FaberCE v2.21.0

- **164 Multi-Layer Halo 3 & Halo 4 Emblems + Scrollable Emblem Picker (`tools/bake_emblem_nameplate_assets.py`, `halo_firefight.h`, `firefight_hud.c`, `firefight_stats.c`, `menu_functions.c`, `halostats-web/`)**:
  - Replaced the 32 hand-coded foreground emblems with **164 deduplicated multi-layer Halo 3 (47 unique classics) & Halo 4 (all 117 foregrounds)** extracted directly from the official Halo 3 and Halo 4 emblem sheets with primary, secondary (toggleable detail), and background alpha layers (`mcc_emblem_fg[164]` + `16x11` `1024x704` `emblems_fg_atlas.png`).
  - Expanded the in-game hardware emblem icon texture cache (`s_hw_icon_cache[128]`), unlocked all 164 Halo 3 & Halo 4 foreground emblems cleanly by default, and added a scrollable 4x5 **Visual Emblem Picker Grid** (`PROFILE_STEP_EMBLEM_GRID`) with `ALL (164)`, `HALO 3 (47)`, and `HALO 4 (117)` filter tabs plus live color/toggle previews accessible directly from Row 0 (`Emblem: <Name> >`).
  - Synchronized `halostats.cc` 1:1 with `164` emblems (`emblems_fg_atlas.png?v=2.21.0`) across the Directory, Service Records, and Header badge.

## FaberCE v2.20.2

- **Social & Multi-Channel Chat Fixes + Forge-Glass UI Redesign (`port/linux/game/faber_social.c`, `port/linux/src/port_config.c`)**:
  - Added `faber_social_is_main_menu()` (`_scenario_type_main_menu` & `cache_file_loaded_map_name()`) because Halo keeps `game_in_progress()` true on `ui.map`, fixing broken `[T]` hotkey opening, unresponsive bottom-left chat button, accidental map-browse chat triggers, and misplaced in-game tabs on the Main Menu.
  - Replaced the `F11` Global Chat conflict (SDL fullscreen toggle) with unbound **`[U]`** (`_key_u`) across menus and matches, while keeping `[T]` on menus.
  - Fixed the 16:9 107px pointer hitbox offset in `faber_social_handle_pointer()`, added single-press `Esc` / `[X]` / outside-click dismissal, and drained opening hotkeys so typing never starts with a stray `'t'`/`'u'`.
  - Redesigned the bottom-left buttons (`[T] CHAT` + `[F10] SOCIAL (N)`), open multi-channel chat panel, and Social Roster drawer using clean Forge UI translucent navy-cyan glass without double-boxed headers or bitmap icons.
- **Emblem Editor & Armor Hall Color Accuracy (`port/linux/game/menu_functions.c`)**:
  - Fixed `g_halo_color_names[18]` to match the canonical Halo CE 18-color table (`White`, `Black`, `Red`, `Blue`, `Gray`, `Yellow`, `Green`, `Pink`, `Purple`, `Cyan`, `Cobalt`, `Orange`, `Teal`, `Sage`, `Brown`, `Tan`, `Maroon`, `Salmon`) 1:1 with the renderer and `halostats.cc`, added live P/S/B color swatches in the Emblem Editor, and guarded Emblem arrow keys while typing in Social Chat.
- **GAMEMODE Menu Cleanup (`tools/port_settings.py`, `main_menu.multiplayer_type_select.xml`, `menu_tags.c`, `menu_functions.c`)**:
  - Removed `CREATION HUB` and `DEDICATED SERVER` entries, screens, assets (`header_creation_hub`, `header_dedi_server`, logos), and associated C handlers from the GAMEMODE menu while preserving `--server` CLI hosting and Forge Tag Options.

## FaberCE v2.20.1

- **Armor Hall 3D Showcase Polish (`port/linux/game/menu_chief.c`)**:
  - Fixed 16:9 / widescreen 3D preview viewport centering by shifting the render panel by `halo_screen_ui_offset_current()` and restoring the exact prior offset state.
  - Corrected SpecOps Elite donor model path (`characters\elite\elite_special\elite_special`) and calibrated full-body Sangheili camera framing.
  - Guarded `pose_blend_begin` with `pose_valid` so early rotation/weapon inputs never interpolate from uninitialized zero quaternions.
- **In-Game Social & Input Guard Sweep (`port/linux/game/faber_social.c`, `faber_social.h`, `port/forge/src/forge_hooks.c`, `port/linux/game/menu_functions.c`)**:
  - Wired `faber_social_update()` and `faber_social_draw(FALSE)` during active gameplay and fell back to `hud_get_font_index()` on multiplayer/campaign maps so `[F11]` multi-channel chat (`GLOBAL`/`CLAN`/`FRIENDS`/`IN-GAME`/`TEAM`) and `[F10]` roster render cleanly in matches.
  - Fixed the `network_chat_typing()` self-deadlock while typing in Social Chat, widened the 5-tab chat header bar to prevent tab/pill overlap, split the bottom-left status chip into Roster vs Chat click zones, and added `faber_social_handle_back()` + `faber_social_recently_closed_esc()` + typing guards so Escape and hotkeys never bleed into underlying menus or pause screens.

## FaberCE v2.20.0

- **3D Animated Armor Hall — Spartan & Sangheili Elite (`port/linux/game/menu_chief.c`, `menu_functions.c`)**:
  - Added real-time animated 3D model showcase rendering (`_render_model_menu_bit`) for both **Spartan-II** (`characters\cyborg\cyborg`) and **Sangheili Elite** (`characters\elite\elite` & `characters\elite\elite special`) with live region permutations (Minor, Major, Zealot/Commander, SpecOps, Custom), primary/secondary/visor/plasma tinting, interactive mouse-drag & right-stick rotation, held UNSC/Covenant weapons (including Energy Sword), and `[R]` / button weapon cycling.
- **Halo 3-Style Multi-Layer Emblems & 24 Synchronized Country Flags (`tools/bake_emblem_nameplate_assets.py`, `firefight_hud.c`, `firefight_stats.c`, `menu_functions.c`, `halostats-web/`)**:
  - Redesigned all 32 emblem foregrounds and 16 backgrounds with authentic Halo 3-style beveled silhouettes and a true toggleable Secondary layer, synchronized 1:1 with `halostats.cc`.
  - Fixed country flag name/image misalignment across in-game menus and `halostats.cc` and expanded country flag nameplates from 12 to **24 countries** (`np_60..np_83`).
- **Social Roster & Multi-Channel Chat Overhaul (`port/linux/game/faber_social.c`, `firefight_hud.c`, `network_chat.c`, `halostats-web/functions/api/social.js`)**:
  - Replaced legacy chrome with a sleek Halo CE / Forge translucent navy-cyan UI, fixed the `real_argb_color` red-text initializer bug, and positioned the Roster drawer cleanly below the `FABER` logo and nameplate.
  - Added filterable multi-channel chat (`GLOBAL`, `CLAN`, `FRIENDS`, plus `IN-GAME` and `TEAM` when in a match) accessible both on menus (`[T]`) and in-game (`[F11]`) with a non-intrusive fading feed preview and clan-tag room support.
- **Tag Cache 3D Preview Fixes (`port/forge/src/forge_runtime_tags.c`, `port/linux/game/tag_injector.c`)**:
  - Removed the double rest-pose bone transformation causing floating Pelican parts and misaligned Scorpion/vehicle/weapon/door sub-meshes, fixed `model_node` parent-index offset reading (`+36`), supported triangle lists & stripped-part filtering, and appended mounted `unit.weapons[]` models at their host markers so turrets and attached cannons preview intact.
- **Standalone Release Packaging (`README.md`)**:
  - Retired legacy Drop-In packaging documentation in favor of the standalone `FaberCE-windows-release.zip` distribution.

## FaberCE v2.19.0

- **HaloStats.cc v2.19.0 Positive-Progression Redesign & Zero-Account Ed25519 Auth (`halostats-web/`)**:
  - Redesigned `halostats.cc` with a clean Halo CE titanium/navy palette, 5-link single-row header, Directory with Firefight / Campaign / Social Playlists / Custom & Fun sandbox / Peer-Attested Ranked tabs, per-gametype objective columns (`CTF` captures/returns, `Oddball` hold time, `KOTH` hill time, `Race` laps), and 6-tab Full-View Service Record.
  - Removed all public K/D ratios and death counts from public API responses (`stripPublicCombatStats`) and remote inspection (`buildRemoteProfile`); authenticated profile owners can privately toggle their separated **Firefight / Social MP / Ranked MP** K/D breakdown.
  - Added deterministic Ed25519 profile keys (`ed25519:<64-hex>`), passwordless Ed25519 challenge login (`ed25519_challenge` / `ed25519_login`), monotonic `reset_epoch` protection, scoped stat reset (`reset_stats`), directory visibility (`public` / `unlisted` / `private`), and online record deletion (`delete_profile`).
- **In-Game 3-Way K/D Split, Custom/Meme Quarantine & Objective Capture (`port/linux/game/firefight_stats.c`, `menu_functions.c`)**:
  - Separated Firefight PvE K/D (`ff_*`), Social MP K/D (`mp_*`), and Ranked MP K/D (`ranked_*`) cleanly across Classic Service Record views and the Full Dossier Tab 0 (3 side-by-side color-coded cards), removing the `total_kills` fallback in Social MP.
  - Quarantined Custom/Meme/Zombies/Forge matches strictly into `g_custom_social_stats`, extracted real CTF/Oddball/KOTH/Race objective telemetry from engine `multiplayer_statistics`, honored `stats.web_sync` in `dispatch_telemetry_post_async`, and added one-click `COPY KEY` and `RESET STATS` actions to the Dossier.
- **Baked Social Menu & Dossier UI Textures (`tools/bake_social_ui_assets.py`, `firefight_hud.c`, `faber_social.c`)**:
  - Baked chamfered 9-slice titanium panel chrome, 3-slice gold/cyan brushed headers, and a 4x-supersampled 16-icon atlas into `port/linux/game/faber_social_ui_data.h` with `D3DFMT_A8R8G8B8` hardware rendering across the 248px Social Roster Drawer, Chat panel, Invite toast, Dossier, and Remote Profile modal.

## FaberCE v2.18.2

- **Upstream OpenCE Sync (`OpenCommunityEdition/OpenCE` `main` `cda675c8`, 143 commits)**:
  - Merged latest OpenCE `main` (`cda675c8`) cleanly into `testing`, bringing the Multiplayer Talking Timer & voice assets (`Rose on Toast`, CC BY 4.0), DualSense adaptive trigger & lightbar support, PC/Xbox main menu switcher (`#830`) & new-profile crash fix (`#831`), modern dynamic lighting & shadow improvements, unified Xbox ADPCM/PNG/streaming SHA-256 helpers, unified `network_host_policy`, and compressed map sharing / harness updates while preserving all FaberCE Forge, Firefight, Armor/Nameplates, and HaloStats features.

## FaberCE v2.18.1

- **Upstream OpenCE Sync (`OpenCommunityEdition/OpenCE` `main` `f31a6545`, PR #833)**:
  - Synced `testing` cleanly past Build 435 (`c6855d9c`) to latest OpenCE `main` (`f31a6545`, bringing Android `clock_gettime` vDSO syscall routing in `port/android/host/host_syscall.c`).
- **Bug Sweep & Compiler Warning Cleanup (`firefight_stats.c`, `menu_tags.c`, `menu_functions.c`, `faber_events.c`, `faber_social.c`, `faber_armor.c`, Forge modules)**:
  - Fixed a critical argument-order swap in `firefight_stats_record_multiplayer_match_end()` calling `record_recent_match_entry_ext()` where `score` (`long`) was passed into a `char const *mod_tags` parameter.
  - Fixed undefined behavior in `menu_tags.c` where `is_opence_accent_color()` (taking `char const *`) was called with `&build.map_accent_color` (`real_argb_color *`), replacing it with `is_opence_accent_rgb(r, g, b)`.
  - Added the missing `real campaign_score_difficulty_multiplier_for(short difficulty)` prototype in `campaign_score.h` so callers do not read a float return as `int` (`wasm32` & C ABI safety).
  - Increased `/api/events` buffer sizing in `faber_events.c` (`16384` -> `32768`) and validated `"events"` JSON presence before overwriting `events_cache.json`.
  - Fixed remaining missing prototypes, implicit declarations, const-discards, unused global `s_cached_cyborg_model`, and subobject brace warnings across `faber_social.c`, `faber_armor.c`, `firefight_hud.c`, `hud_hires_tags.c`, `tag_injector.c`, `custom_edition_bitmaps.c`, `forge_hooks.c`, `forge_3d_mode.c`, and `forge_runtime_tags.c`.

## FaberCE v2.18.0

- **End-to-End Anti-Spoofing & Competitive Integrity (`port/linux/game/firefight_stats.c`, `port/linux/game/faber_social.c`)**:
  - Added pure-C89 SHA-256 and HMAC-SHA256 request signing (`X-Faber-Player`, `X-Faber-Ts`, `X-Faber-Enroll`, `X-Faber-Sig`) across all `/api/stats` and `/api/social` game client POSTs (`firefight_stats_build_signed_headers`).
  - Sealed local `firefight_records.txt` save files with an HMAC-SHA256 `SIG:` line (resetting competitive stats if tampered while preserving cosmetics, and auto-migrating legacy unsigned files).
  - Enforced `session_is_tainted_for_competitive()` across Campaign, Firefight, and Multiplayer end-of-match and kill hooks when console/HaloScript cheats or Forge editing sessions are active.
  - Emitted host/client peer `match_attestation` records for ≥2-player Ranked Multiplayer matches.
- **Per-Gametype MP Tracking & Modified Gametype Telemetry (`port/linux/include/halo_firefight.h`, `port/linux/game/firefight_stats.c`)**:
  - Tracked per-gametype career stats across `slayer`, `ctf`, `oddball`, `koth`, `race`, `swat`, `infection`, and `gun_game` (`GT_STATS:`) alongside `CUSTOM_STATS:` for modified Social/Custom sessions (`Inf Nades`, `No Shields`, `Custom Loadout`, `Health %`, `Forge Session`, etc.), synced in telemetry `schema_version: 3`.
- **Expanded 96-Challenge Pool with Non-Repeating 4-Period Rotation (`port/linux/game/firefight_stats.c`)**:
  - Expanded `s_challenge_pool[]` to 96 unique Daily & Weekly challenges (16 per category bucket) with 128-bit completion bitsets and deterministic 4-period deck rotation (`select_active_challenge_indices`), syncing active challenges and lifetime totals (`g_total_challenges_completed`) to `halostats.cc`.
- **FaberCE Stats Website Overhaul (`halostats-web/`)**:
  - Restyled `halostats.cc` in the authentic Halo CE Escape-Menu aesthetic with **FaberCE** branding and `faber_logo.png`, unlocked all **72 nameplates** across Leaderboards, Service Records, Friends, Chat, and Header pills, added Social Gametype filters, Custom/Modded tables, Challenge Pool tracker, Social/Chat roster links, passwordless 6-digit code sign-in, D1 TOFU/HMAC signature verification, PBKDF2 web password hashing, and server-side achievement & Ranked attestation enforcement.

## FaberCE v2.17.1

- **Campaign Trigger Volumes, Scripts & Cinematics Fix (`port/forge/src/forge_hooks.c`)**:
  - Added `is_forge_session_widget()` so **Settings → Gameplay → Forge Settings** (`forge_settings*`, `forge_controls*`, `forge_ui_*`, `forge_selection_*`, `forge_radial_*`) no longer leaks `g_forge_session_enabled = 1`, which previously suppressed `hs_runtime_update()`, `cinematic_start()`, and `scenario_trigger_volume_test_object()` in Campaign missions such as *The Pillar of Autumn* (`a10`).
  - Cleared `g_forge_session_enabled` cleanly on `campaign menu continue` and Campaign `load_level_select_list` entry paths.
- **Dev Commands Modal & Forge HUD Polish (`port/forge/src/forge_3d_mode.c`, `port/forge/src/forge_hooks.c`)**:
  - Snapshotted keyboard/mouse state on the opening frame of the **Dev Commands (`F7`)** modal (`s_dev_modal_just_opened`) so `Enter` / click cannot misfire Row 0 on frame 1, widened the `[ENTER] RUN/TOGGLE` footer button pill (`148` → `172` px) and click rect to eliminate right-edge overflow, and reset `set_forge_hud_ui_scale(1.0f, 0.0f, 0.0f)` after drawing the Dev Commands modal and Radial Wheel.
  - Fixed `forge_request_map_preview_capture()` to use the active map name when `has_saved_map_once == 0` instead of defaulting to `forge_custom_arena`.
  - Enabled `[ / ]` Photo FOV adjustment, live camera FOV override, status toasts, and `hud_unit_set_hide_vitals()` symmetry in non-Forge local sessions, reset transient No-HUD / modal / Photo FOV state on map switch and main menu return, and guarded Forge / Dev hotkeys against `console_is_active()` and `orig_network_chat_typing()`.
- **Mantle Bridge Safety (`port/linux/game/mantle_bridge_game.c`)**:
  - Guarded `GET /mantle/capabilities` against a `NULL` `forge_version_string()` return in non-Windows builds.

## FaberCE v2.16.0

- **High-Resolution Mk V Spartan in Profile & Colour Menus**:
  - Baked the `512×1024` hardware-cached dynamically armor-tinted Mk V Spartan sprite (`port/linux/game/hd_spartan_data.h`, `firefight_draw_hd_spartan`) across **Select Profile**, **Edit Profile**, **Change Colour**, and standalone `color_edit` screens.
- **Dedicated `SELECT NAMEPLATE` Submenu & Emblem Preview Polish**:
  - Added the `PROFILE_STEP_NAMEPLATE` grid view with category filter pills (`ALL (56)`, `CORE (10)`, `PRESTIGE (6)`, `WEAPONS (40)`), a scrollable 2×5 nameplate grid, full mouse/keyboard/gamepad navigation (`menu_functions_handle_pointer`), live preview card, progress bar (`cur / target`), and full multi-line unlock instructions (`firefight_stats_nameplate_unlock_details`).
  - Widened `"LIVE EMBLEM PREVIEW"` in **Customise Emblem** to prevent right-edge `"W"` clipping.
- **Configurable Main Menu Nameplate Corners & Auto-Snapping `FABER` Logo**:
  - Added `Nameplate Display` (`display.nameplate_enabled`) and `Nameplate Corner` (`display.nameplate_corner`: `TOP RIGHT`, `TOP LEFT`, `BOTTOM LEFT`, `BOTTOM RIGHT`) in **Customise Emblem**; `FABER` sits neatly beneath the nameplate when Top-Right is active and snaps flush into the top-right corner whenever the nameplate is moved or toggled off.
- **Overhauled `SELECT PROFILE` & Bottom-Left Name Cleanup**:
  - Rendered each profile row inline with its Nameplate banner, Custom Emblem, MCC Career Rank, and Halo 3 Ranked icon (`firefight_draw_h3_ranked_icon`).
  - Removed all `main_menu/current_profile_name` bottom-left labels across menu screens (`port/assets/menus/ce/`).
- **Redesigned Scrollable `SKULLS` Menu & Deterministic 40-Skull Unlock System**:
  - Replaced the cramped text list with a scrollable 4×4 forehead-logo icon grid (`pc\skulls\icons`), category pills, top active/unlocked/score multiplier chips, and a right-hand showcase pedestal with full `EFFECT` & `"HOW TO UNLOCK"` progress readout (`campaign_score_skulls_multiplier_for_set`).
  - Enforced exact 1-to-1 unlock rules across all 40 skulls (`1 Starter + 10 50/50 Legendary Map spawns + 9 Super-Elite Carrier drops + 10 Firefight Sets + 10 Campaign/Combat Milestones`) plus the **HEADHUNTER** achievement (`_ach_skull_collector`, 50G).

## FaberCE v2.15.0

- **Full High-Resolution Custom `ui.map` Support (Xbox v5 & Custom Edition v609)**:
  - Raised the Xbox v5 main-menu cache size ceiling from 35 MB (`0x02300000`) to **128 MB (`0x08000000`)** in `source/cache/cache_files_windows.c` and `port/linux/game/ui_maps.c` with zero-initialized cache slot setup and actionable fallback logging (`source/main/main.c`) so large modded Xbox UI maps load cleanly without hitting a black screen.
  - Kept Custom Edition (v609) `ui.map` discovery uncapped (`_ui_map_kind_custom_edition`) with full support for 32-bit `A8R8G8B8` and `DXT5` textures up to `4096×4096`.
  - Added safe HD auto-scaling in `source/interface/ui_widget.c` (`>= 2×` widget bounds in both dimensions or `_bitmap_group_ui_fit_bounds_bit` opt-in) for both widget backgrounds and list/spinner headers & footers, while preserving 1:1 cropping on stock `<= 1.9×` POT-padded plates and small color swatches.
  - Preserved custom `ui.map` bitmaps & titles under `MAP STYLE` (`bitmap_prefers_map_style`, `menu_style_map_group`, `hud_hires_tags.c`) while honoring explicit PNG overrides placed in `<config>/menus/` (`halo_menus_art_is_disk_override`).
- **Source & Third-Party Attribution (`CREDITS.MD`)**:
  - Added root `CREDITS.MD` documenting 1:1 copied/adapted upstream codebases (including transitive chains through OpenCE and the Halo CE decompilation) and wired it into Windows release packaging (`tools/windows_build.py`).

## FaberCE v2.14.0

- **Attached Light Crash Fix & Tag Test Safeguard**:
  - Fixed `lights index #... is unused or changed` (`c0000005 @ 00000002`) when units with attached lights are deleted or respawned (`source/objects/object_lights.c`, `source/objects/objects.c`).
  - Skipped default bot spawning during Mantle CS Tag Test (`HALO_EDITOR_BRIDGE_PORT`) unless `HALO_BOTS` is set (`source/main/main.c`).
- **Profile, Settings & Main Menu UI Polish**:
  - Added the high-resolution Spartan character model preview (`color_right_pic`) to **Edit Profile** while keeping profile stats cleanly positioned.
  - Permanently hid legacy **Change Name** and **Change Colour** rows from **Settings** while preserving top-row rounded corners and description indices.
  - Moved the `FABER` logo off center and anchored it right-aligned beneath the top-right nameplate card (`menu_functions.c`).
- **Halo-Themed Emblems, Nameplates, Weapon Mastery & Dead-Center Alignment**:
  - Expanded Emblem Foregrounds to **32 Halo emblems**, Backgrounds to **16 beveled shapes**, and Nameplates to **56 cards** (10 Core + 6 60 FPS Animated Prestige + 40 Weapon Mastery tiers across Bronze 50 / Silver 100 / Gold 200 / Animated Platinum 500 kills).
  - Centered all 32 emblem foregrounds and all 30 MCC Career / Service Record rank icons inside their shields, and added unlock gating, live unlock progress, and persistent `WEAPON_KILLS:` telemetry.

## FaberCE v2.13.1

- **Bug Sweep & Polish**:
  - Excluded Red team players (`team_index == 1`) from Spartan living/total wipe counts in **Versus** and **AI Director** (when at least 1 Blue defender is present), allowed Versus Red Raiders to damage Firefight Generators, and authorized `!FFDIR:` network commands to Commander/host machines.
  - Enforced `[FirefightMapConfig]` channel filtering across wave, round, boss, generator-lost, and zone-entry triggers, wired `_ff_trig_cond_generator_lost` + alert audio cue on generator destruction, and reset `ff_trigger_count` cleanly before `[ForgeState]` reload.
  - Upgraded Requisition **Full Ammo & Grenades** to refill exact tag `rounds_total_maximum` / `rounds_loaded_maximum` and reset weapon heat/age, added a sliding 8-row REQ viewport supporting all 10 items (including 4 `[C]` custom weapons), added a live AI Director drop-target clearance/exclusion status bar, and guarded Firefight HUD hotkeys against pause menus, console, and in-game chat.
  - Replaced remaining hardcoded HUD blue accents with Dual-UI `ui_theme_accent_color()` / `FF_HUD_PANEL_EDGE`, added `[C]` Channel and `[P]` Value hotkeys inside the `[F8]` Firefight Builder Triggers tab, and resolved `-Wmissing-braces` and `-Wcomment` compiler warnings.

## FaberCE v2.13.0

- **Unified `Faber_data/` Storage & Loose Blam / `.ocetags` Importer (`forge_loose_tags.c`)**:
  - Consolidated runtime assets, caches, and user data under `Faber_data/` with automatic one-time migration and removal of the legacy `OpenCE Forge/` folder.
  - Added recursive loose Blam tag + `.ocetags` cache injection from `Faber_data/custom_tags/` with 3-layer dependency deduplication (Scenario / Base Cache -> `Faber_data/cached_tags/` -> Batch Dedup), resource `.map` extraction (`bitmaps.map` / `sounds.map` / `loc.map`), verified-only deletion, and 7-row **Tag Options** (**SYNC LOOSE TAGS**, **RESET LOOSE TAGS**, **RESET STOCK TAGS**, **RESET CUSTOM TAGS**).
- **Firefight Phase 2 + Sub-Modes & Forge Builder (`firefight*.c`, `forge_3d_mode.c`, `forge_cache_builder.c`)**:
  - Upgraded `game_variant_options` to v3 (`0x78`), expanded Firefight to **15 built-in profiles** (`Firefight` through `FF AI Director`), added Dual-UI HUD theming (`ui_theme_*()`), KOTH hills, Named HVT Bosses + HUD Boss Bar, 8 Dynamic Wave Twists, 6 Rotating Bonus Round styles, Kill-Streak Combo (`x1.0`–`x4.0`), 20s Straggler Rescue, 45s enemy vehicle salvage, auto `[C]` tag discovery, and a **7-Page Firefight Custom Gametype Editor**.
  - Added **Firefight Requisition** (REQ Credits + non-pausing terminal overlay + ODST Pelican & Orbital Strikes + `!FFREQ:` net sync), **Firefight Escalation** (14-tier Gun Game PvE + `[C]` Mix ladder), **Firefight Versus** (Red Raiders allied with wave AI), and **Firefight AI Director** (Threat Budget, 8-item spawn/20s Skull Trap palette, `12 wu` clearance + Exclusion Zones, `!FFDIR:` net sync).
  - Added the Forge **FIREFIGHT** radial category (`16` `'ffsp'` marker types, 9/11 sector wheels, `[F8]` 3-tab Firefight Builder Modal, dual FLG1 `[ForgeState]` persistence, and live Event Triggers).

## OpenCE : Faber v2.8.0

- **Forge UI 4-Corner Anchoring, Monitor HUD Polish & Radial Category Wheel**:
  - Added **Forge > Settings** (`forge.ui_position`, `forge.selection_mode`, `forge.radial_visibility`, `forge.radial_bind`) plus the **RADIAL WHEEL** bind row in **Settings > Controls Setup > FORGE** (`FORGE_BIND_RADIAL_HOLD`).
  - Hid Top-Right health & shield bars in 3D Monitor mode while keeping Bottom-Left motion tracker radar visible (`hud_unit_set_hide_vitals()`), moved Top-Right `FORGE` budget counter up cleanly (`y0 + 14`), and added zero-overlap 4-corner anchoring (`LEFT UPPER`, `LEFT LOWER`, `RIGHT UPPER`, `RIGHT LOWER`) across the Spawn Palette, Object Properties panel, and Radial Wheel.
  - Added Halo CE-styled 8-sector (MP) and 10-sector (SP/Firefight) radial category wheel (`tools/gen_forge_radial_assets.py` -> `port/forge/assets/ui/radial/`) with 128×128 icons, upright curved outer-arc labels, exclusive camera look-lock while held (`forge_radial_look_locked()`), and category-locked Spawn Palette opening.
- **Custom UI Asset & Corruption Fixes**:
  - Fixed Custom Edition `DeLa` linear/unswizzled copied bitmaps (`alert_bkd` / Escape-to-Quit box, `option_bkds`, `text_button_background`) in `custom_edition_bitmaps.c` and `menu_tags.c`.
  - Resolved `DeLa`-referenced renamed main menu logos (`build.map_logo_bitmap`) with aspect-fit placement across all `display.ui_style` settings, and ensured custom/map fonts render natively in `rasterizer_text.c`.
- **Mantle Editor Bridge (Protocol v1)**:
  - Added opt-in localhost-only (`127.0.0.1`) HTTP/1.1 bridge (`port/linux/src/mantle_bridge.c`, `port/linux/game/mantle_bridge_game.c`), 100% dormant unless `HALO_EDITOR_BRIDGE_PORT` (> 0) and `HALO_EDITOR_BRIDGE_TOKEN` are set, enforcing Bearer auth (`401`), `Origin` rejection (`403`), and online MP client lockout (`403 mp_remote_blocked`).
  - Implemented `HALO_BOOT_MAP` / `HALO_BOOT_SPAWN`, `GET /mantle/capabilities`, `POST /mantle/console` (up to 4096 bytes + captured output), `POST /mantle/map/reload` (in-process + pose/flycam restore), `GET/POST /mantle/camera`, live RGBA8888 GL texture hot-swap (`POST /mantle/bitmap/update`, `DELETE /mantle/bitmap/overrides` in `d3d8_gl.c`), bounds-checked `POST /mantle/tag/read` & `/tag/write` (`expectedBase64` `409`), `GET /mantle/telemetry`, and `POST /mantle/window`.

## OpenCE : Faber v2.7.1

### Bug Fixes & Polish
- Guard main-menu UI hot-reloads on `main_loop_iteration()` so changes made from an in-game pause menu stay queued until returning to the main menu, and close active UI widgets before tearing down menu tags.
- Persist the Xbox cache Slot 2 (`z:\cache002.map`) source level name (`z:\cache002.name`) across restarts so renamed Xbox UI maps never load a stale slot match and always invalidate cleanly.
- Normalize legacy/backslash/absolute/subfolder `display.ui_map` values (`ui_maps_normalize_id()`) on load and save without clobbering in-place aliasing (`raw == out`), and retry main-menu reload if saving on the UI screen with a custom UI map not yet active.
- Preserve scripted `debug.test_input` gamepad state in `forge_hooks.c:XInputGetState` when the window is unfocused or hidden.
- Isolate temporary heap CE bundle validation (`tag_validate_custom_edition_bundle_tags()`) from active global `tag_validate_globals` / `tag_validate_claims` state.
- Use weighted top-2 font selection in `menu_theme_sample()` when Map Style is active, and remove a redundant `virtual_keyboard_globals.keyboard = NULL;` assignment.

## OpenCE : Faber v2.7.0

- **Custom Xbox (`v5`) & Halo Custom Edition (`v609`) `ui.map` Selection & 2D Theming**:
  - Added strict-separated UI map discovery (`port/linux/game/ui_maps.h`, `ui_maps.c`) scanning Xbox `v5` main-menu caches from `maps/` (`DEFAULT (XBOX)`, uniquely named files such as `maps/ui_beta.map`) and Halo Custom Edition `v609` main-menu caches from `custom_maps/` (+ 1-level subfolders) and `paths.custom_edition` while rejecting OpenSauce-flag caches, wrong-folder maps, and Retail PC (`v7`) / MCC (`v13`) UI maps.
  - Registered `display.ui_map` (`""` default, `HALO_UI_MAP`) and `display.ui_style` (`"auto"` default / `"map"` / `"opence"`, `HALO_UI_STYLE`) in `port_config.c`, added **Settings > UI** (`UI MAP:`, `UI STYLE:`, live bottom path/format/missing-resource help text, `header_ui.png`), and added live main-menu hot-reload with safe Xbox Slot 2 cache replacement (`cache_files_windows.c`, `main.c`) and automatic fallback to stock `maps/ui.map` on failure.
  - Preserved 100% of OpenCE and FaberCE screens across custom Xbox and Custom Edition `ui.map` files with automatic 2D shell bitmap substitution, weighted menu accent color sampling, map font sampling / `rasterizer_text.c` High-Res Text integration, CE multiplayer gate bypass, temporary heap bundle extraction while a CE UI map is loaded (`custom_edition_cache.c`, `tag_validate.c`), and `test_ui_maps.py` regression coverage.

## OpenCE : Faber v2.6.1

- **`FaberCE.exe` Rename, Standalone Packaging & Isolated Auto-Updater**:
  - Renamed the Windows executable build output, PE `VERSIONINFO` (`port/windows/halo.rc`), and window/app title from `OpenCE - Faber.exe` / `halo.exe` to **`FaberCE.exe`** (`tools/windows_build.py`, `tools/ci_build.py`, `.github/workflows/build.yml`).
  - Updated `tools/windows_build.py` and `tools/ci_build.py` (with `--zip`) to emit a complete standalone Windows release (`FaberCE-windows-release.zip`) containing every companion OpenCE runtime file (`SDL3.dll`, `brokers.txt`, `masters.txt`, `init.txt.example`, `gametypes/*.toml`, `LICENSE.txt`, all third-party license notices including `jsmn-LICENSE.txt` and `zlib-LICENSE.txt`, `README.md`, `AUTHORS.md`) plus `FaberCE.exe` and `Faber_data/` without `halo.exe`.
  - Isolated and hardened `port/linux/src/updater.c` (`update.faber_repository` in `port_config.c`, `faber-update.partial/` staging, `faber-update-check.json`, `faber-update-old.txt` `.old` manifest cleanup, `10000`-stepped SemVer parsing in both `updater.c` and `tools/linux_build.py`, strict `FaberCE-windows-release.zip` selection skipping `-symbols`/`-debug`, mandatory `FaberCE.exe` archive gate, and protection for `halo.exe`, `config.toml`, `init.txt`, `maps/`, `custom_maps/`, `mcc_maps/`, `saves/`, `replays/`, and `Faber_data/` user data) with C/Python unit tests in `tools/test_faber_updater.py`.

## OpenCE : Faber v2.6.0

- **Map Sharing V2 In-Memory Transfer Compression**:
  - Added `network.map_share_compress` (default `true`, env `HALO_NET_MAP_SHARE_COMPRESS`) in `port_config.c` and added the `COMPRESS TRANSFERS:` toggle row to **Settings > Network Setup > Map Sharing** (`tools/port_settings.py`, `map_sharing.xml`).
  - Vendored upstream `zlib 1.3.2` deflate sources (`deflate.c`, `deflate.h`, `trees.c`, `trees.h`) into `port/third_party/zlib/` across Windows, Linux, Android, Web, and native test builds (`tools/test_zlib_deflate.py`), keeping zero edits to `source/` and zero changes to on-disk `.map` files.
  - Added **MCC Package Sharing V2** (`MCC_SHARE_OP_CAPS = 5`, `MCC_SHARE_OP_CHUNK_Z = 6`) in `mcc_share_session.h/.c` and `mcc_share.c` with 64 KiB Z-blocks (2048-byte fragments, window 8), per-block uncompressed fallback, automatic 500 ms V1 host fallback, unchanged wire struct sizes / network version `44`, strict zip-bomb/trailing-byte inflate checks, and 7 V2 regression cases + 2 negative controls in `tools/test_mcc_share.py`.
  - Added **Custom Edition (`MHS1`) P2P Map Sharing V2** (`_frame_capabilities = 10`, `_frame_block_compressed = 11`) in `port/linux/game/map_share.c` with per-tick CPU budget (at most 1 piece compressed per game frame), per-piece raw fallback, strict inflate + BLAKE2b verification, clean slot-reuse zeroing, and 6 V2 regression cases + 2 negative controls in `tools/harness/tests/test_map_share_compress.py`.

## OpenCE : Faber v2.5.3

- **Restore Vanilla OpenCE Memory & Checkpoint Compatibility**:
  - Removed Faber's 512 MB tag cache / 1 GB contiguous memory window / shifted `0xA0400000` game-state layout across `halo_port_capacity.h`, `platform.h`, `win32_memory_watch.c`, `xbox_memory.c`, `cache_files.c`, `cache_files_windows.c`, `cache_file_formats.h`, `cache_file_formats.c`, `custom_edition_cache.c`, `tag_schema.h`, `tag_schema_render.c`, `tag_validate.c`, and `tools/windows_build.py` (removing `/BASE:0x00400000` and `/DYNAMICBASE:NO`).
  - Restored vanilla OpenCE's 22 MB Xbox tag cache (`0x1600000`), 23 MB Custom Edition tag cache (`0x01700000`), 512 MB desktop contiguous window (`0x20000000` at `0x80000000`), and `HALO_PORT_GAME_STATE_BASE_ADDRESS = 0x81A00000` so baked maps and mid-mission campaign checkpoint saves remain interchangeable with vanilla OpenCE and OpenForge.
  - Replaced Forge's 512 MB BSP rebasing pass (`cb_rebase_ce_structure_bsps` / `cb_rebase_sbsp_schema_element`) with strict structure BSP bounds/overlap verification (`cb_verify_ce_structure_bsps`) inside the 23 MB Custom Edition window.

## OpenCE : Faber v2.5.2

- **Map Export & Overwrite Hardening**:
  - Blocked reserved Halo map/resource filenames (`bitmaps`, `sounds`, `loc`, `ui`, `forgeasset`, `cache*`, path traversal) and prevented Forge / Creation Hub exports from overwriting existing non-Faber `.map` files in `custom_maps/`.
  - Switched Forge map exports (`forge_cache_builder.c`) and Creation Hub map creation (`menu_functions.c`) to atomic `.tmp` writes with flush/commit before replacing the target `.map`.
  - Clamped Forge tag-instance table growth against the true lowest non-BSP base tag address, enforced strict post-rebase BSP vs. tag-data file/virtual separation checks, and added a pre-write bit-per-byte tag overlap & bounds verifier (`cb_verify_ce_export_integrity`) before disk write.

## OpenCE : Faber v2.5.1

- **Configuration & Release Fixes**:
  - Fixed Creation Hub **Live Tag Injection** and Campaign/Forge tag profile loading (`menu_functions.c`, `randomizer.c`) to use the registered `game.randomizer_tag_profile` setting instead of `randomizer.tag_profile`, eliminating every-frame missing-setting log spam and ensuring live injection toggles persist cleanly.
  - Registered missing `network.ranked` and `stats.api_url` settings in `port/linux/src/port_config.c` and updated `update.repository` default from `SutlabSol/OpenCE-Genesis` to `SutlabSol/OpenCE-Faber`.
  - Updated `README.md` with OpenCE `build-435` / Faber `v2.5.x` features and removed the old Paint Firing Range layout image (`docs/images/firing_range_layout.png`).

## OpenCE : Faber v2.5.0

- Synchronised with OpenCommunityEdition/OpenCE `build-435` (`c6855d9c`):
  - **Network Compatibility Range & Forge Isolation**: updated `HALO_PORT_NETWORK_VERSION` to `44` with `43–44` cross-play support (`HALO_PORT_NETWORK_VERSION_PLAYS`, `network.advertise_version`, `network.one_team_ends_game` / `server.one_team_ends_game`), updated `HALO_PORT_NETWORK_VERSION_PLAYS` in `forge_net_override.h` so `FORGE_NETWORK_VERSION` (`0x4631`) stays isolated to Forge sessions, and fixed server-browser public listing chat/sort parity (`P2P_LOBBY_SORT_DEDICATED`).
  - **MCC Sharing & Cross-Format Tag Injection**: enabled automatic MCC package offers under Map Sharing with local base-resource reuse while preserving bidirectional `MCC <-> Xbox / Custom Edition` Tag Injection (`tag_injector.c`, `tag_bundle.c`) and the 512 MB tag cache / 1 GB contiguous memory window.
  - **Menus & Custom Edition UI**: added in-game Choose Team support on Custom Edition maps (`pause.choose_team.xml`), Custom Edition map-authored pause/settings widget support, scrollable 9-row Server Setup menu (`server_settings_place_rows`) including Firefight scaling, Bots, and Scoring rows, and preserved PC (Custom Edition-style) UI registration (`menu_tags.c`).
  - **Co-Op, Rendering, Audio & Build**: integrated upstream co-op scripted BSP switch hold & stranded player rescue alongside Faber's BSP crossing queue, smooth vehicle-rider node interpolation (`carried_rider`), NPOT DXT Custom Edition bitmap support, expanded software mixer channel pools (`HALO_PORT_SOUND_VIRTUAL_CHANNELS` / `ACTUAL_CHANNELS`), and synchronized `OpenCE : Faber` `VERSIONINFO` resources (`port/windows/halo.rc`).

## OpenCE : Faber v2.4.2

- Menus: restored Faber's PC (Custom Edition-style) UI by registering the Controller Remapping event handlers (`port controller init`, `port controller close`, `port controller defaults`, `port controller save`, `port controller bind`, `port controller left`, `port controller right`, `port controller clear`, `port controller cancel`) and data input (`port controller update`) in `port/linux/game/menu_tags.c`.

## OpenCE : Faber v2.4.1

- Synchronised with OpenCommunityEdition/OpenCE `build-387` (`307a42ee`):
  - **Co-Op & Campaign Fixes**: co-op cutscenes play on dedicated servers with actor-watching fallback when the host camera stays at the world origin (`client_watch_cutscene`), campaign scripts can transition to the next level in a campaign via `map_name` (`main_script_map_name`), checkpoints are held while a skippable cutscene's skip checkpoint is taken, co-op nav points stop resending on dead or deleted objects and survive reverts, and AI actors are removed when a unit is marked dead without dying.
  - **First-Person Shield & Overshield Fixes**: added first-person arm shield flare (`display.viewmodel_shield`), capped final first-person shield displacement, and matched animated overshield colors to shield layers.
  - **MCC Resources, Diagnostics & Steam Workshop**: matched MCC resources by file offset when resource names are omitted from the map file, reported MCC conversion failures with their original tag paths, showed MCC map titles in public server listings and Workshop map publisher/author names in MCC map lists and lobbies, and increased host map-sharing upload rates up to 250 MB/s.

## OpenCE : Faber v2.4.0

- Synchronised with OpenCommunityEdition/OpenCE `build-359` (`1519c65f`): integrated full Halo 1 MCC (`version 13`) map support (`mcc_maps/`, Steam Workshop discovery and collections, MCC campaign manifests and mission progression, MCC package sharing, MCC HUD/glyph scaling, BC7/DXT/RGBA texture conversion, FSB4/XMA2/WAV/OGG audio decoding, and MCC script/syntax conversion) alongside all Faber systems (`FORGE_NETWORK_VERSION` `0x4630`, `HALO_PORT_NETWORK_VERSION` `43`).
- Bidirectional Cross-Format Tag Injection (MCC <-> Custom Edition <-> Xbox):
  - **Extract Tags from Any Map Format**: extended Creation Hub / Tag Injector (`tag_injector.c`, `mcc_cache.c`, `mcc_bitmaps.c`, `mcc_audio.c`, `mcc_tag_validate.c`) to discover and open Custom Edition (`custom_maps/`), Halo 1 MCC (`mcc_maps/` and Steam Workshop packages), and stock Xbox v5 (`maps/`) cache files, converting MCC models/bitmaps/sounds (`mcc_cache_bundle_open`, `mcc_bitmaps_bundle_prepare`, `mcc_audio_bundle_prepare`) and Xbox `'mode'`/swizzled-bitmap/ADPCM tags (`xbox_cache_bundle_open`) into portable `FABB` v2 tag bundles (`tag_bundle.c`) with 3D model and texture previews.
  - **Inject Tags into Any Map Format**: enabled Tag Injection, Forge Tag Vault bundles, Firing Range, and Skulls on loaded Xbox, Custom Edition, and MCC maps (`source/cache/cache_files.c`, `randomizer.c`, `tag_multiplayer.c`, `forge_runtime_tags.c`). Repaired degenerated/zeroed model tangents (`custom_edition_model_tangents_repair`), clamped out-of-range part node indices (`custom_edition_model_part_shaders_bound`), preserved Xbox/MCC multipurpose shader (`0x40`) and HUD meter (`0x20`) channel orders (`custom_edition_bitmaps.c`), forced `_bitmap_cached_bit` on injected bitmaps so `cache_file_read` routes through `tag_injector_read`, and rendered injected 480p weapon HUDs at native scale on MCC maps (`mcc_hud_draw.c`).

## OpenCE : Faber v2.3.6

- 512 MB Tag Cache Limit (Xbox & Custom Edition): raised `HALO_PORT_TAG_CACHE_SIZE` / `TAG_CACHE_SIZE` and `CUSTOM_EDITION_TAG_CACHE_BYTES` to `0x20000000` (512 MB), expanded the Xbox contiguous memory window (`PLATFORM_CONTIGUOUS_SIZE`) to 1 GB (`0x40000000`) with `HALO_PORT_GAME_STATE_BASE_ADDRESS` moved to `0xA0400000`, pinned the Windows PE image base to `0x00400000` with ASLR disabled (`/BASE:0x00400000`, `/DYNAMICBASE:NO`) so `0x40440000`–`0x60440000` remains free, added graceful 32 MB step-down reservation in `custom_edition_tag_cache_reserve()` (`halo_custom_edition_tag_cache_bytes()`), dynamically allocated the tag validation claim bitset (`tag_validate_claims`), scoped map-load `csmemset` calls to actual `tag_data_size` and BSP `file_size`, and added automatic Custom Edition structure BSP rebasing (`cb_rebase_ce_structure_bsps`) to the top of the 512 MB window on map export.
- Online Co-Op Custom Scenes, BSP Transitions & Spawning: prioritized scripted cameras (`director_camera_scripted`) over co-op spectating (`director_choose_camera_game`, `client_presentation_apply`, `coop_spectate_draw`) including custom scenes that activate `camera_control` without `cinematic_start`; hardened `client_watch_host_from_behind()` with strictly horizontal offsets, structure/scenery/machine line-of-sight collision and BSP leaf checks, and stale camera interpolation resets; queued valid host BSP trigger crossings while `players_coop_bsp_switch_ready()` waits for client synchronization, reset BSP state between games (`players_initialize_for_new_map`, `network_distributed_new_game`), and guarded failed BSP loads (`players_reconnect_to_structure_bsp`, `distributed_handle_structure_bsp`); validated co-op player placement (`players_coop_placement_valid`, `players_coop_teleport_validated`), retried safe teammate/checkpoint/ground spawn locations with a crowd-tolerant pass (`player_place_beside_teammate`, `players_coop_respawn_beside`), and discarded unplaced units (`players_coop_discard_unplaced_unit`) so failed placements retry cleanly.

## OpenCE : Faber v2.3.5

- Tag Caching & Donor Map Resolution: verified `Faber_data/cached_tags/xbox_cache/*.map` and `credits.md` on startup (`forge_ensure_local_tag_cache_built`) so decompressed Xbox donor caches are built when missing, added level-stem inference and `derelict` <-> `carousel` / `chillout` <-> `putput` stem aliases in `find_donor_map_stems_from_credits`, expanded `FORGE_MAX_DYNAMIC_TAGS` to `2048` and `FORGE_MAX_PHYS_ALLOCS` to `24576` with negative-cache eviction (`forge_evict_negative_dynamic_tag_cache`) on newly cached tags, populated stock Campaign (`a10..d40`) and Multiplayer (`beavercreek..wizard`) maps in **TAG OPTIONS -> ADD TAGS** (`forge_scan_add_tags_maps_by_kind`), and ensured **RESET STOCK TAGS** rebuilds the stock catalog.
- Forge 3D View Preview & Model Sanitization: rendered 3D Spawn Palette previews at world near-plane depth (`dist = 0.36f`) without `_render_model_first_person_bit` so world geometry never occludes preview items and transparent shaders (`schi`, `scex`, `sotr`, `sgla`, `spla`, `smet`) render properly, computed and cached true rest-pose vertex bounding spheres (`forge_get_model_true_bounds`) to center offset models in the preview, resolved `'actv'` AI Squad unit models (`+0x20u`), added a fallback 3D marker preview for model-less point lights, and sanitized runtime model LODs/regions (`sanitize_runtime_model_lod_and_regions`).

## OpenCE : Faber v2.3.4

- Self-Updater Build Number & Relaunch Fix: derived the local build number in `updater.c` directly from `FORGE_VERSION_STRING` (`forge_engine.h`) and registered `forge_engine.h` as a Ninja configure input in `tools/windows_build.py` so `HALO_BUILD_NUMBER` never lags behind `FORGE_VERSION_STRING` across incremental builds (fixing the `232` -> `233` endless update loop). Cleaned up `OpenCE - Faber.exe.old` on startup and ensured post-update relaunch starts `OpenCE - Faber.exe`.

## OpenCE : Faber v2.3.3

- Forge Dynamic Lighting & Light Fixture Lifecycle: fixed `_object_definition.attachments` runtime offset (`0x140`/`0x144`) in `patch_forge_device_and_light_tag_runtime`, kept attached `'ligh'` markers synchronized with moved objects (`lights_preprocess_scene`, `object_set_position`, `object_translate`), propagated transforms and deletions to secondary `creation_effect` dynamic-light scenery (`owner_object_index`), cleaned up `light_datum` instances (`light_delete_all_for_object`), and deleted orphaned attached particle systems (`particle_system_orphan`) and effects (`effect_update`) when objects are deleted.
- Forge Slot Reuse Cleanup: ensured `forge_3d_spawn_object_at_slot` deletes any existing live object on a reused slot before overwriting it.

## OpenCE : Faber v2.3.2

- Forge Session Continuity: prevented Forge sessions from ending when joiners leave and only one player remains (`game_engine_should_end_game`, `multiple_teams_alive`, `slayer_player_update`), disabled the 30-second dropped-item purge (`game_engine_update_purge`) and 90-second automatic vehicle home-respawn (`game_engine_update_vehicle_respawn`) in Forge sessions, and added automatic Forge variant detection (`L"Forge"` or `score_to_win == 0x3FFFFFFF`).
- Forge Map Saving & Custom Maps Discovery: resolved base map paths on joined clients and case-sensitive file systems via `platform_translate_path`, enabled `custom_edition_cache_present` and the Xbox cache decompressor (`cache_copy_initialize_read_data`) to load saved Xbox v5 `FLG1` Forge maps directly from `custom_maps/` (clamping `read_file_size` to the `FLG1` trailer offset at `+0x1E4`), and triggered `custom_edition_maps_look_again()` immediately after saving.
- Forge Map Load & Host Object Persistence: fixed a false map-transition reset on the first tick in-game (`menu_tags_loaded` / `network_chat_update`), replaced `global_scenario_get()` with `global_scenario_try_and_get()` in Forge hooks, and prevented network clients from loading local sidecar edits over the Host's authoritative state.
- Forge Multiplayer Object Sync: deterministically registered all default in-map scenery, machines, controls, and light fixtures at map load (`forge_init_map_scenario_entities`), preserved original scenario spawn/flag blocks across re-initializations, added `forge_3d_spawn_object_at_slot(forced_slot, ...)` and pending client scenery confirmation matching so Host and Client `live_idx` slots stay 1:1 aligned, and guarded `g_net_obj_live_index` with `forge_object_is_network_shared(group_tag)`.
- Forge Rejoin Spawn & Overhead Name Tags: cleared stale Monitor coordinates when a player leaves or spawns a fresh biped (`s_player_last_unit_index`) so rejoining players spawn at valid map spawn points, and locked remote Monitor players' hidden bipeds directly beneath their interpolated 3D Monitor orb (`rz - 0.65f`) on both Server and Client so overhead player name tags track smoothly without falling.
- Forge Custom Scenery LOD & Culling: enforced minimum `bounding_radius` (`1.5f`) and `render_bounding_radius` (`max(r * 4.0f, 8.0f)`), zeroed `super_low` LOD pixel cutoffs, backfilled missing `geometry_indices[0..4]` LODs across runtime cloning and cache baking, and clamped `level_of_detail_pixels` in `render_model` so custom scenery never vanishes at distance.

## OpenCE : Faber v2.3.1

- Menus: restored Faber's PC (Custom Edition-style) menus. v2.3.0 fell back to the Xbox menus because the new SERVER BROWSER settings screen (`network_setup.server_browser.xml`) was not listed in `port/assets/menus/menus.json`, so it was never embedded and the menus failed to load. The daily challenge and randomizer header art are now listed too.

## OpenCE : Faber v2.3.0

- Synchronised with OpenCommunityEdition/OpenCE Build 337 (`899219cc`) and `halo-ce-universal` Build 131 (`431e9ae2`).
- Network: updated `HALO_PORT_NETWORK_VERSION` to `41` (`FORGE_NETWORK_VERSION` `0x4629`), maintaining full cross-play and lobby wire-layout compatibility (`GAME_VARIANT_OPTIONS_OPENCE_SIZE` `0x2C`) with current OpenCE builds and servers while keeping Forge sessions isolated.
- Bots: integrated six skill levels (Recruit to Legendary) with updated combat and objective AI alongside Faber's adaptive bot scaling (`bots.scale_with_players`) and multiplayer lobby bot selector.
- Theater & Replays: integrated the new CINEMATIC replay camera, tripod free camera with zoom, D-pad scrubbing, seek bar playhead, and controller camera hints, while preserving Faber's Theater entry in the Multiplayer GAMEMODE menu and mouse-driven timeline bar.
- Profiles & Saved Games: integrated per-profile Controls Setup, Mouse Settings, and Gyro Aim storage and relocatable saved game support (`saved_game_relocate.c`).
- Menus & Gameplay: preserved all Faber features (Forge 3D Editor & runtime tag cache, Firefight, Creation Hub with Tag Editor, Tag Injector, and Firing Range, Dedicated Server Director, Ranks, Skulls, and Scoring) alongside upstream vote popups, Discord VPN verification, co-op checkpoint rewind, and rendering improvements.

## Build 131

- Saved games: a checkpoint or Save and Quit made on Android, Switch or PS5 is no longer lost between runs. The game's memory can land somewhere else each time it starts, and a save made with it elsewhere was refused; such saves now load, and so do saves made before this build. (thelinkin3000)
- Profiles: each player profile keeps its own Controls Setup, Mouse Settings and Gyro Aim, saved in its folder beside its saved games. Profiles start with the settings you had before, until you change them. In split screen on Switch and PS5, each player uses their own profile's gyro settings. (thelinkin3000)
- Profiles: on Switch and PS5, the profile settings no longer list Controls Setup and Mouse Settings, which are for keyboard and mouse; gamepads' BUTTON LAYOUT is in their place. (thelinkin3000)
- Replays: a new view, CINEMATIC, after the free camera (Y). It is the free camera with no controls: it starts behind the player and follows them, zooming in as they get farther away, and moves back behind them whenever a wall or scenery hides them for a moment, or at once as they respawn out of sight. (thelinkin3000)
- Replays: the free camera zooms in on the player you're watching about twice as far as before. (thelinkin3000)
- Replays: when a replay ends you're back in the Theater half a second later, instead of at the main menu four seconds later, and without the notice that the game's server couldn't be reached. Leaving a replay from its pause menu goes back to the Theater too. (thelinkin3000)

## Build 130

- Replays: the D-pad scrubs. A tap of left or right skips 10 seconds and taps add up; held, it slides a marker along the seek bar, and the playback catches up to it. (thelinkin3000)
- Replays: replays recorded on network versions 39 and 40 (Build 128 and earlier) play again. (thelinkin3000)
- Replays: the free camera is a tripod. It follows the player you're watching and zooms in on them until you move it. (thelinkin3000)
- Replays: D-pad Up switches the free camera between following the player and holding still, as R3 does; D-pad Down or L3 puts it back behind the player, following them. (thelinkin3000)
- Replays: with a controller, a second bar above the buttons shows the camera's controls: in the free camera, move, aim, track and follow player; in the behind view, zoom, orbit and reset. The north button in the pause menu (X on Switch, triangle on PS5) hides or shows the hints, and the choice is remembered. (thelinkin3000)
- Replays: on a touchscreen, the buttons sit in two rows and are pressed where they are drawn; they used to answer below themselves, near the seek bar. New UP, DOWN and PLAYER buttons on the right raise and lower the free camera and put it behind the player. (thelinkin3000)
- Replays: skipping ahead in a foggy part of a level (Chill Out) no longer crashes the game. (thelinkin3000)
- Replays: a recording shorter than 15 seconds is deleted as the game ends; the limit was 5 seconds. (thelinkin3000)
- Theater: deleting a replay works; it always said the replay could not be deleted. Short recordings are now really deleted, and replays uploaded from the replay page are kept. (thelinkin3000)
- Theater: on Switch and PS5, Y (square on PS5) deletes the chosen replay after asking and X (triangle on PS5) turns RECORD on or off; the bottom bar shows button hints, with RECORD showing ON or OFF. (thelinkin3000)
- Theater: the replay list no longer reads the SD card every frame, which kept the CPU busy while the screen was open. (thelinkin3000)
- Server browser: on Switch and PS5, X (triangle on PS5) refreshes, Y (square on PS5) opens the filters and the shoulder buttons change between all, dedicated and P2P games, from any row; the bottom bar shows button hints. (thelinkin3000)
- Server browser: the D-pad sorts the list. Left and right highlight a column; up sorts it A to Z or fewest first, as the column's arrow shows, and down sorts it the other way. The left stick still moves through the servers. (thelinkin3000)
- Mods: on Switch and PS5, A saves, X (triangle on PS5) turns the selected mod on or off, the shoulder buttons move it up or down and B cancels; the bottom bar shows button hints. (thelinkin3000)
- Select Profile: on Switch and PS5 the bottom bar shows button hints for SELECT, CREATE NEW, DELETE and BACK. (thelinkin3000)

Thanks to puginatux for helping design and test Theater mode.

## Build 129

- Network: this build plays with current OpenCE builds and servers (network version 41); it no longer plays with Build 128 or older. (thelinkin3000)
- Bots: six skill levels, from Recruit to Legendary, in the overlay menu's Difficulty and bots.skill; easy, normal, heroic and legendary keep their numbers. Each level now fights as a player of that level does: how soon it reacts, where it aims, how it paces the pistol and zooms the sniper, its blows, grenades, strafes, halts, jumps and crouches, when it retreats or closes in. Bots holding the hill, a flag or ball, or a vantage point stay put, and Infection zombies fight as before. (PeterRichardsonGolf's levels, ported to our bots by thelinkin3000)

### From OpenCE

- Votes: vote popups, end-of-game and map votes (with the map's picture), AFK kicks and co-op loading zone majorities; vote with the D-pad's left and right, and a host can set the share of votes needed. (MrBruh)
- Dedicated servers can refuse VPN addresses unless the player shows a Discord account linked under Settings > Network Setup > DISCORD ACCOUNT. (MrBruh)
- The host's notices show to the players whatever game.console_log says. (MrBruh)
- Co-op: a network checkpoint saves once one player is safe, a dedicated co-op game gets its settings, a public dedicated server counts as public for team wipes, hosts can choose to rewind to a checkpoint after a team wipe, and clients get the level's surfaces back after a revert. (MrBruh, Steve Rice)
- Players turn with their aim in every network game, and while in the air, whatever their own setting, so shots go where everyone sees them aimed. (MrBruh, Constantine Luke Matthew Bubar)
- Custom Edition maps with map protection load. (hispanorum)
- Split screen: ADD PLAYER is the Xbox's SELECT PROFILE screen, four players at once; quarter-screen menus are centred, and the pause menu's box and dim fit each player's screen. Custom Edition maps' own pause screens are laid out as the Xbox's. (bnunu)
- Text chat: half its size, scrolls back while you type, and stays in place when you die. (bnunu)
- Lobby: START NOW starts the match at once, and a dedicated server's director runs its countdown. (medic-code)
- Server browser: listings it cannot show no longer take queue places, and a host is not timed again right after a probe. (bnunu, medic-code)
- Android: the keyboard comes up when you type a name on the touchscreen. (Guven)
- Android: the carnage report has CONTINUE and LEAVE buttons on the touchscreen, and shows its A and B prompt with a controller connected. (Guven)
- Android (OpenGL): models and level geometry are drawn from GPU buffers of their own and uploads go into pooled buffers, which fixes long spikes on Snapdragon phones; the fixes are chosen by the phone's GPU family. (TwistedFlog, chestahh)
- Android: FRAME RATE LIMIT in Video Setup. SHOW FRAMES in Graphics draws the frame rate at the bottom right of a game, on every platform. (Kenneth Mosquera)
- Android: TONE CURVE in Extra Effects picks HDR's curve, Gran Turismo 7's among them. (bnunu)
- The high-res HUD's reticles and sniper zoom artwork are corrected. (chestahh)
- Particles are drawn only once their tick's update has run, and widescreen cinematics keep their video margins black. (Steve Rice)
- Collision tests skip the objects a shot's line misses on a cache of their bounds, and the high-res texture lookups go through a filter: less work each frame. (hkmodd)
- Mods can say their multipurpose maps are in the Xbox's channel order. (bnunu)
- display.stats_log writes a line a second to the log (frame rate, game mode, map, GPU and resolution) for bug reports. (JoshRob297)
- The debug camera's controller fly cam is kept, and it saves and loads the player's camera. (Guven, hispanorum)

## Build 128

- Gamepads: BUTTON LAYOUT, under Settings > Gamepads, has the button and stick layouts on a screen of their own, with a picture of your controller below them showing what each button does in the layout chosen. It changes as you pick another layout: the Xbox controller on PC, Android and the web, the DualSense on the PS5, the Pro Controller on the Switch, tinted blue as the original Xbox's pictures of its controller were. (thelinkin3000)
- Gamepads: Edit Profile's picture of Gamepads is your platform's controller, for every layout; the port's own layouts (Boxer to Recon) had no picture of their own. (thelinkin3000)
- Switch: the game no longer fails to start now and then with "cannot load the game image". (thelinkin3000)
- News: the main menu's NEWS shows the build's release notes from GitHub; on the Switch it said "No news in this build". (thelinkin3000)
- Voice chat: a controller's D-pad Down talks while held in a game, as D-pad Up opens the text chat; push to talk had no controller button unless you bound one. (thelinkin3000)
- Replays: skipping ahead with the d-pad's right holds the picture where you pressed it, not a dimmed frame with SKIPPING, and goes ten seconds on; the seek bar's playhead glows while it skips, with a mark where it is going. (thelinkin3000)
- Credits: AL2009man's Gamepad Asset Pack (MIT), the controller pictures; its license comes with each release. (thelinkin3000)

## Build 127

- Replays: you can watch through any player's eyes, not only your own; in a replay you recorded as a client, the other players' aim is smoothed between the host's updates and the top line says EYES (SMOOTHED). (thelinkin3000)
- Replays: the view through a player's eyes turns smoothly between the game's ticks and glides over the host's corrections instead of jumping. (thelinkin3000)
- Replays: the d-pad's right skips to the next 10-second mark at 50 times speed, holding a dimmed frame with SKIPPING and pausing the sound until it gets there, then plays on at normal speed. (thelinkin3000)
- Replays: a seek bar at the bottom of the screen shows where the replay is, with the time on its left and the replay's length on its right. (thelinkin3000)
- Replays: the free camera moves slowly with a slight tilt of the left stick, speeds up and stops smoothly, and the Switch's ZL and ZR raise and lower it in small steps when tapped. (thelinkin3000)
- Replays: the free camera no longer flickers into a wall when it flies against one. (thelinkin3000)
- Replays: L slows a replay down even when it is bound to push-to-talk. (thelinkin3000)
- Theater: RECORD says ON when replays are being recorded; it always said OFF. (thelinkin3000)
- Android (Vulkan) and Switch: a light's glow no longer shows or hides with another light's visibility. (thelinkin3000)

### From OpenCE

- Vehicles' headlights light again with Smooth Motion on: the Warthog's, the Ghost's and the Scorpion's went dark while their guns were idle. (Alastair)
- Parts of a level no longer flash out of view where a portal's corner lies on the view's edge. (PeterRichardsonGolf)
- Split screen: each player's window keeps its own fog. (PeterRichardsonGolf)
- The updater refuses a release with more files than it can install, instead of installing it partly. (PeterRichardsonGolf)

## Build 126

- Hotfix: Android: the touch controls' General settings scroll, so every one of them can be reached in portrait or on a short screen; the last ones were cut off, with no way to scroll to them. (thelinkin3000)
- Theater, below Multiplayer in the main menu: your replays, newest first, a row each with its map, when it was played and how long it lasted; A watches one, and RECORD, DELETE (press it twice) and BACK are under the list. Android also has EXPORT, which copies the replays out through the system's folder picker. (thelinkin3000)
- Replays: turn on RECORD in the Theater, or Record Replays in the overlay's System folder (network.record_replays), and every network game you play is recorded whole, from its first tick. A host records what everyone sees; a client records what its host sends it and its own input. Recordings under 5 seconds are not kept, and the newest 30 are (network.replays_kept, 0 keeps them all). (thelinkin3000)
- Watching a replay: Y changes the view, behind the player, through their eyes (with their arms and weapon), or a free camera. A watches the next player, X the one before. The free camera flies with the sticks and triggers, slides along walls, and follows the player until you move it; behind the player, the right stick orbits round them (R3 turns back with them) and the left stick zooms. (thelinkin3000)
- Watching a replay: the shoulder buttons play it faster (2, 4, 8 times) or slower (half, quarter, paused); the d-pad's left goes back to the last 10-second mark and its right on to the next; Back held shows the scores; B hides the text on the screen; Start pauses, and B in the pause menu leaves. A bar at the bottom shows the buttons as your controller's own: the Xbox's, the Switch's or the PS5's. (thelinkin3000)
- Watching a replay: you hear the game where the camera is, the announcer speaks to the player you are watching, and effects and particles are drawn as in the game. (thelinkin3000)
- Switch and PS5: while the Theater is open, a page on the local network (its QR code and address are in the Theater) lists the replays to download and takes replays uploaded from a phone or a computer; network.link_page = false turns it off, with Direct Link's. (thelinkin3000)
- A host can send every client every player on every tick, and every damage event, for the most detailed recordings and spectating (network.full_detail_to_clients, off by default). (thelinkin3000)
- Android: buttons at the edges of the screen, where the navigation bar is, press again: Android keeps its swipe areas there while the bars are hidden. Only a swipe that starts on no button is still left to Android. (thelinkin3000)
- Android: the cheat menu opens with three fingers or four, set in the touch controls' Options, General. (thelinkin3000)
- Android: Held buttons don't aim (Options, General; off by default): a finger that slides from a button holds it without turning the view. (thelinkin3000)
- Android: Edit buttons layout moves the Options button too, and its Save, Import and Export are in the middle of the screen. Reset puts Options back in its corner. (thelinkin3000)
- The server browser lists the games with the most players first; dedicated servers come first only when you choose to sort by them (network.browser_sort). (thelinkin3000)

### From OpenCE

- King of the Hill: MULTI-HILL (OFF, 2 to 5) puts that many hills in play at once, each with its own boundary and crown; standing on any of them scores, and with Moving Hill they all move together each minute. (s3anyboy)
- Capture the Flag: Kills Score adds a point for each kill (a team kill takes one away), with Kills per Capture setting what a capture is worth; it replaces the CTF/Slayer gametype. (s3anyboy)
- FORCE TEAM SPAWNS in Teamplay Options: in team games other than Capture the Flag, players spawn only at their own team's Capture the Flag spawn points, where the map has them. (s3anyboy)
- Co-op: a dead player always sees the cutscene while the level's scripts hold the camera, even when spectating a teammate in an AI-flown Pelican. (s3anyboy)
- A host checks a shot's line of sight from where it left when that is not the camera (a VR player's hand), as far as a hand can reach; network.fire_origins = false checks from the camera only. (Stefan Maier)
- Weapon lights, markers and scope ticks move with the picture between the game's ticks, another player's aim too, and the plasma pistol's charge meter does as well. (justinfilip)
- On a client, a vehicle nobody is driving moves smoothly from one of the host's updates to the next. (justinfilip, bnunu)
- Objects keep their lighting when more lights are on the screen than the renderer has room for. (Antimomentum)
- MATCH TIMER moved from Video Setup's Graphics to the Multiplayer HUD. (medic-code)
- The console no longer prints its messages on the screen by default (game.console_log = "important" brings back bans, cheaters and refused commands). (justinfilip)
- Settings screens: after backing out of a screen, the d-pad and the keys change the setting you return to again, not only the mouse. (bnunu)
- Dedicated servers: a setting too long for the web API to read is refused instead of being saved as empty, which could clear a pasted server password. (Alastair)

## Build 125

- Theater, below Multiplayer in the main menu: your replays, newest first, a row each with its map, when it was played and how long it lasted; A watches one, and RECORD, DELETE (press it twice) and BACK are under the list. Android also has EXPORT, which copies the replays out through the system's folder picker. (thelinkin3000)
- Replays: turn on RECORD in the Theater, or Record Replays in the overlay's System folder (network.record_replays), and every network game you play is recorded whole, from its first tick. A host records what everyone sees; a client records what its host sends it and its own input. Recordings under 5 seconds are not kept, and the newest 30 are (network.replays_kept, 0 keeps them all). (thelinkin3000)
- Watching a replay: Y changes the view, behind the player, through their eyes (with their arms and weapon), or a free camera. A watches the next player, X the one before. The free camera flies with the sticks and triggers, slides along walls, and follows the player until you move it; behind the player, the right stick orbits round them (R3 turns back with them) and the left stick zooms. (thelinkin3000)
- Watching a replay: the shoulder buttons play it faster (2, 4, 8 times) or slower (half, quarter, paused); the d-pad's left goes back to the last 10-second mark and its right on to the next; Back held shows the scores; B hides the text on the screen; Start pauses, and B in the pause menu leaves. A bar at the bottom shows the buttons as your controller's own: the Xbox's, the Switch's or the PS5's. (thelinkin3000)
- Watching a replay: you hear the game where the camera is, the announcer speaks to the player you are watching, and effects and particles are drawn as in the game. (thelinkin3000)
- Switch and PS5: while the Theater is open, a page on the local network (its QR code and address are in the Theater) lists the replays to download and takes replays uploaded from a phone or a computer; network.link_page = false turns it off, with Direct Link's. (thelinkin3000)
- A host can send every client every player on every tick, and every damage event, for the most detailed recordings and spectating (network.full_detail_to_clients, off by default). (thelinkin3000)
- Android: buttons at the edges of the screen, where the navigation bar is, press again: Android keeps its swipe areas there while the bars are hidden. Only a swipe that starts on no button is still left to Android. (thelinkin3000)
- Android: the cheat menu opens with three fingers or four, set in the touch controls' Options, General. (thelinkin3000)
- Android: Held buttons don't aim (Options, General; off by default): a finger that slides from a button holds it without turning the view. (thelinkin3000)
- Android: Edit buttons layout moves the Options button too, and its Save, Import and Export are in the middle of the screen. Reset puts Options back in its corner. (thelinkin3000)
- The server browser lists the games with the most players first; dedicated servers come first only when you choose to sort by them (network.browser_sort). (thelinkin3000)

### From OpenCE

- King of the Hill: MULTI-HILL (OFF, 2 to 5) puts that many hills in play at once, each with its own boundary and crown; standing on any of them scores, and with Moving Hill they all move together each minute. (s3anyboy)
- Capture the Flag: Kills Score adds a point for each kill (a team kill takes one away), with Kills per Capture setting what a capture is worth; it replaces the CTF/Slayer gametype. (s3anyboy)
- FORCE TEAM SPAWNS in Teamplay Options: in team games other than Capture the Flag, players spawn only at their own team's Capture the Flag spawn points, where the map has them. (s3anyboy)
- Co-op: a dead player always sees the cutscene while the level's scripts hold the camera, even when spectating a teammate in an AI-flown Pelican. (s3anyboy)
- A host checks a shot's line of sight from where it left when that is not the camera (a VR player's hand), as far as a hand can reach; network.fire_origins = false checks from the camera only. (Stefan Maier)
- Weapon lights, markers and scope ticks move with the picture between the game's ticks, another player's aim too, and the plasma pistol's charge meter does as well. (justinfilip)
- On a client, a vehicle nobody is driving moves smoothly from one of the host's updates to the next. (justinfilip, bnunu)
- Objects keep their lighting when more lights are on the screen than the renderer has room for. (Antimomentum)
- MATCH TIMER moved from Video Setup's Graphics to the Multiplayer HUD. (medic-code)
- The console no longer prints its messages on the screen by default (game.console_log = "important" brings back bans, cheaters and refused commands). (justinfilip)
- Settings screens: after backing out of a screen, the d-pad and the keys change the setting you return to again, not only the mouse. (bnunu)
- Dedicated servers: a setting too long for the web API to read is refused instead of being saved as empty, which could clear a pasted server password. (Alastair)

## Build 124

- The OpenCE overlay, on the Switch, the PS5 and Android: hold L and R (L1 and R1) and press the d-pad's down, or on Android tap the screen with three fingers, for a panel at the left of the screen with cheats, bots, the game's speed, the HUD, the camera and the renderer's switches, in the menus and in a game. While it is open the game gets none of your input, but it is not paused; game.overlay_menu = false stops the buttons from opening it. Its first entries are hardran3's OpenCE-Ultrahand and HaloDrones packages'. (thelinkin3000)
- The overlay's Bots folder adds and drops bots in a game in progress (on either team), and sets their difficulty, whether they take vehicles and their routes, at once. (thelinkin3000)
- Entries of your own in the overlay: a .toml file each (a command, a toggle or a choice) in the overlay folder beside maps/, its folders the overlay's folders, one of a built-in folder's name adding to it; a file that is not a whole entry shows in red. The README's "The OpenCE overlay" says how. (thelinkin3000)
- No cheats in multiplayer unless you are the host: in a game someone else hosts, the overlay refuses its cheats, as the console does. (thelinkin3000)
- Switch and PS5: display.xbox_buttons = true draws the Xbox controller's buttons in the menus, the game's prompts and the text instead of the console's own (the overlay's System folder has it too; it applies at the next restart). (thelinkin3000)
- Switch: the overlay replaces the Ultrahand overlay's command file: the game no longer reads /switch/.packages/halo/overlay/command.txt nor writes its result and flags there, and game.overlay_commands is gone. (thelinkin3000)

## Build 123

- Main menu: the X button (Y on the Switch, Square on the PS5), or a tap on NEWS, opens the news: this release's notes in a window that scrolls. (thelinkin3000)
- PS5: Join Game > Direct Link shows a QR code: scan it with a phone (or open the address under it) and paste an invite link there, and the PS5 joins its game. The page is served on the local network only while Direct Link is open (network.link_page). (thelinkin3000)
- PS5: Server Setup's invite row opens the game's invite link as a QR code, for a phone to read; B closes it. (thelinkin3000)
- Bots drive and ride vehicles: a bot whose goal is far off takes an empty Warthog, Ghost or Scorpion, rides as a Warthog's gunner when a teammate drives, backs off when stuck, and mans turrets near an enemy (bots.vehicles). (thelinkin3000, from BirchWoodGod's halo-ce-vita)
- Bots go for health packs when hurt, and for an overshield or camouflage nearby. (thelinkin3000, from BirchWoodGod's halo-ce-vita)
- Bots hold vantage points: a bot with a sniper rifle or a rocket launcher (or a pistol in Slayer) holds a place overlooking the map a while, and leaves it when an enemy comes near, it runs low on ammunition, it is hurt, or its flag needs it. (thelinkin3000, from BirchWoodGod's halo-ce-vita)
- Bots find their way better: through teleporters when a goal cannot be walked to, through them as shortcuts when they save a long walk, and up ladders. (thelinkin3000, from BirchWoodGod's halo-ce-vita)
- Bots can spread over a map's side lanes instead of all going down the middle (bots.routes: direct, lanes or mixed). (thelinkin3000, from BirchWoodGod's halo-ce-vita)
- Switch and PS5: the server browser lists the master servers' dedicated servers, as the other platforms do. (thelinkin3000)

### From OpenCE

- Network version 39: this build plays with OpenCE 39 and later, not with Build 122 or older.
- The server browser has a DEDICATED tab for the master servers' dedicated servers, and opens on ALL GAMES, dedicated servers first.
- The server browser asks the official master server, master.opencommunityedition.com, when masters.txt names none.
- A server that refuses a player's name says so: "The host refused: your player name".
- Fishsticks and Recon controller layouts.
- The host refuses a reported hit with no line of sight to the target.
- Gun Game: the plasma rifle and plasma pistol can fire.
- A client keeps its inventory until its weapons have arrived, so it no longer spawns empty-handed.

## Build 122

- Switch: Join Game > Direct Link shows a QR code: scan it with a phone (or open the address under it) and paste an invite link there, and the Switch joins its game. The page is served on the local network only while Direct Link is open (network.link_page). (thelinkin3000)
- Switch: Server Setup's invite row opens the game's invite link as a QR code, for a phone to read; B closes it. (thelinkin3000)
- Bots play Capture the Flag, by Quake III Arena's bots' rules: defenders and attackers, carriers run home, the team's flag is chased and returned. (thelinkin3000)
- Bots play King of the Hill, fixed or moving: they take the hill and hold it, and fight whoever stands on it first. (thelinkin3000)
- Bots in Infection hunt as zombies and hold together as humans; in SWAT they aim for the head. (thelinkin3000)
- Bots aim at the head with the pistol and the sniper rifle once shields are down, and at the feet with rockets and the fuel rod: legendary always, easy seldom. (thelinkin3000)
- Bots can join private internet games (hosted, not listed in the server browser), as well as split screen and system link ones. (thelinkin3000)
- Switch: on the carnage report, A picks the next game and B quits, as in the menus. (thelinkin3000)

## Build 121

- Bots can join and leave a Slayer game in progress, one at a time, from the console or the Switch's overlay: add_bot and drop_bot in free for all, add_bot_red, add_bot_blue, drop_bot_red and drop_bot_blue in team games. Only the host adds and drops them. (thelinkin3000)
- Bots play in system link games too, not only split screen: the host plays them and the other machines see them as any player (bots.count fills the lobby, and the commands above work in game). Not in games hosted for internet play. (thelinkin3000)
- Switch: pressing + and − together (or Home and +) no longer quits the game at once, mid-match. (thelinkin3000)

## Build 120

- Switch: in the menus, the button marked A (on the right) chooses and B (at the bottom) goes back, as in the console's own menus; in a game the buttons are as before. controls.nintendo_menu_buttons = false in config.toml brings back the Xbox layout in the menus. (thelinkin3000)
- Switch and PS5: the controller buttons on screen are the console's own, from Kenney's Input Prompts: the menus' buttons, the "Press (A)" icons in text and the game's prompts, with the shoulders, triggers and sticks. (thelinkin3000)
- Switch: the Ultrahand overlay (hardran3's OpenCE-Ultrahand package) works only with the package installed, and the main menu says "Ultrahand Overlay present and enabled". Its command file is now /switch/.packages/halo/overlay/command.txt, and the game keeps an empty file in that folder's flags for each true/false command that is on (cheat_infinite_ammo.flag, display.vsync.flag), so the overlay can show its toggles' state. (thelinkin3000)

## Build 119

- Switch: with a mod of high-resolution textures (Uncompressed Textures, say), textures the game lets go of are kept in the console's memory outside the game's own, 512 MB of them, and read back from there instead of the SD card: most of the hitches in busy matches with the mod. Blood Gulch and Battle Creek with 63 bots went from 53.9 and 48.6 to 59.3 and 53.8 frames a second. (thelinkin3000)
- Switch: Custom Edition maps' textures are kept there too. (thelinkin3000)
- Switch: Custom Edition maps load faster: Lumoria A from 79 to 50 seconds. (thelinkin3000)
- Mods' files stay open between reads and are no longer checked for changes at each read, so their textures load without hitching. (thelinkin3000)
- The sound mixer lets the game in between voices, rather than holding it off for a whole mix, which removed stutters in busy fights: Chill Out stays at 60 frames a second on the Switch. (thelinkin3000)
- Switch: no more "Restart to get a 512 MB memory window" message at startup: the texture memory above makes up for the smaller window. (thelinkin3000)
- Switch: an Ultrahand overlay can control the game: a console command or a "config <setting> <value>" line written to switch/halo/overlay/command.txt is run within a second (game.overlay_commands, on by default). (thelinkin3000)

### From OpenCE

- Network version 38: this build plays online only with other builds of this version or newer. (MrBruh)
- The server browser names OpenCE gametypes (SWAT, HC CTF), for LAN and internet games. (MrBruh)
- A host can leave the shield effects to each player's own setting (SHIELD EFFECTS: PLAYERS' OWN); they stay the host's by default. (MrBruh)

## Build 118

- The game no longer stays on a black screen at startup with interpolation turned off (Video Setup, or display.interpolation in config.toml): its loading screen waited for a vertical blank that had not started yet. Seen on the Switch; the fix is in every renderer. (thelinkin3000)

## Build 117

- Switch: 64-player matches run much faster: Damnation from 44 to about 60 frames a second, Chill Out from 38 to about 59, Blood Gulch from 51 to 60, with far fewer stutters (Chill Out's frames over 33 ms from 90 to 5 in a 45-second fight). (thelinkin3000)
- Android: busy matches are faster too: Chill Out with 64 players from 92 to 109 frames a second on a Galaxy Z Fold. (thelinkin3000)
- Particles that are not attached to anything (sparks, casings, debris) move 30 times a second, as on the Xbox, drawn smoothly between their steps, and those off the screen less often: their collision tests were the largest cost of a big firefight on every platform. debug.original_particles moves them every frame. (thelinkin3000)
- At most 4096 particles are alive at once (2048 on the Switch), the oldest making way for the new ones, so fresh impacts always have their sparks; the Xbox's limit was 1024. display.particle_limit sets it, 0 for the full 8192. (thelinkin3000)
- The 8 biggest dynamic lights on the screen (muzzle flashes, plasma, explosions) light the level, and the 2 biggest add their shine to it, the first-person weapon's first; every light still lights the players and objects near it. display.dynamic_light_limit and display.specular_light_limit set them, 0 for every light as on the Xbox. (thelinkin3000)
- Switch: online and local games ask the console's network service far less often: the game no longer waits on it once or twice a frame to learn there is nothing to read. (thelinkin3000)
- The game no longer waits for the sound mixer every frame, nor for long when a sound starts or stops, which made busy fights hitch. (thelinkin3000)
- A bullet's mark on a wall no longer costs a check of every mark in the game, which only debug builds now make. (thelinkin3000)
- Player names over heads test their line of sight once a tick, and only for players in range and on the screen. (thelinkin3000)
- Switch: Custom Edition maps no longer fail to load now and then at startup ("Custom Edition's tag cache range is taken"). (thelinkin3000)

## Build 116

- Android: anti-aliasing (MSAA) costs much less on phones whose driver can keep the samples in the GPU's own tile memory (Adreno, Mali): with MSAA 4x, busy multiplayer maps run about 15% faster (Damnation 85 → 97 frames a second, Chill Out 64 → 73, with 64 players on a Galaxy Z Fold). debug.original_multisample turns it off. (thelinkin3000)
- Android and PS5: lens flares and the sun's glow no longer stall the GPU under Vulkan: the opening of The Pillar of Autumn, which ran at about 10 frames a second on a Galaxy Z Fold, now runs at 120. (thelinkin3000)
- Android: the frame breaks off less often under Vulkan, each break costing a phone's GPU about a millisecond: the sun's glow and the water's ripples are made at the end of the frame, screen clears come free with the next drawing, and a shadow map is made readable as soon as it is drawn. (thelinkin3000)
- Android and PS5: the GPU savings of Build 114 (shadows and lights drawn only where they change the screen) now fully take effect; a missing setting had left part of them off. (thelinkin3000)
- Android: the high-res HUD is prepared while a map loads, as on the Switch, instead of during play. (thelinkin3000)
- The steam from the cryo tube at the start of the campaign, and other blurs drawn on a small copy of the screen, are smooth again instead of blocky. (thelinkin3000)
- Up to 63 bots in a local game. (thelinkin3000)
- A built-in benchmark on every platform: debug.benchmark = "standard" in config.toml plays five campaign levels and four multiplayer maps with 63 bots, and writes the frame rates to benchmark.txt. (thelinkin3000)
- Android: debug.profile_run = true records a profile of each run (CPU, GPU time, logs, benchmark) into its own folder in Download/halo_profiles, ready to send with a report. (thelinkin3000)

### From OpenCE

- Network version 36: this build plays online only with other builds of this version or newer. (bnunu)
- New gametypes: SWAT, Infection, Gun Game and Hardcore, in Select Gametype's OPENCE bank, and an OPENCE OPTIONS screen in the gametype editor. (MrBruh)
- In network games, the shield effects are the host's choice. (bnunu)
- Co-op: the host can make the players' AI allies immune to their fire. (Guven)
- Co-op: clients break, and see broken, the map's scenery shields as the host does, and their tripmine hits and explosions count on the host. (Guven)
- Co-op: a client taken by a teleport lands with their feet on the floor. (Jonas Volman)
- Custom Edition HUDs: replacements, ammo counters, meters and prompts are drawn right, with or without the high-res HUD (OpenGL renderers). (chestahh)
- Android, OpenGL ES: no more stretched or missing geometry on affected phones, and Custom Edition maps keep their textures. (chestahh)
- Android, OpenGL ES: phones without DXT1 texture support get those textures as ASTC. (Jonas Volman)
- The PC vehicle set shows its name and help instead of <missing string>. (bnunu)

## Build 115

- Switch: a console whose clock is wrong is told so at the start and in the server browser, with how far off it is: the server browser shows no internet games while the clock is more than an hour off, which homebrew consoles that never reach Nintendo often are. (thelinkin3000)
- The server browser says how many games it hears but does not show, and why: on a newer or test version, or with a wrong clock. (thelinkin3000)
- The maps and Custom Edition maps can be read from other folders: game.maps.path and game.custom_maps.path in config.toml. On the Switch, a maps folder named there without the maps stops the game at the start with an error. (thelinkin3000)
- The map lists open much faster with many Custom Edition maps, and opened again, they only look at the maps that are new or changed. (thelinkin3000)
- Switch: a start that cleans up a large shader cache takes a fraction of a second instead of half a minute. (thelinkin3000)

## Build 114

- Switch: shaders compile on two threads, about three times as fast: a new console compiles the shared shaders in the background in a fraction of the time, and the menus stay at 60 frames a second meanwhile. (thelinkin3000)
- Switch: a new console's first start waits about 3 seconds, not 30, before the menus. (thelinkin3000)
- Switch: a level's first 10 seconds wait for its shaders instead of drawing the world a piece at a time; the first frames may hitch briefly, but every frame is whole. (thelinkin3000)
- Switch: a faster start: the console's own shader list no longer holds the shaders the shared list has, so fewer are loaded before the menus. (thelinkin3000)
- Switch: new shared shader keys, the campaign's and the stock multiplayer maps', so a new console compiles only what those maps need from its first start. (puginatux)
- Android and PS5: shadows, dynamic lights, the sniper and pistol zoom's blur and cutscene blurs cost the GPU much less under Vulkan, as they already did on the Switch: shadows and lights are drawn only where they change the screen, and the blurs on a small copy of it. (thelinkin3000)
- PS5: clicking the touch pad is Back, which the pad had none of (the scores in a match, Back in the menus). (thelinkin3000)

### From OpenCE

- Co-op: the Pillar of Autumn no longer softlocks. (eltanschauung)
- Co-op: the gravity lift on The Silent Cartographer takes every player, not only the first two. (eltanschauung)
- A little less work per frame: the high-res HUD setting is read once per change instead of at every texture. (bnunu)

## Build 113

- Switch: hosting an internet game works: the console ran out of room for network connections and refused its own player's. (thelinkin3000)
- Switch: UPnP port forwarding for internet play, as on the other platforms: a router with UPnP on forwards the console's port, so players behind strict networks can reach a game it hosts. (thelinkin3000)
- Switch: hosts up to 48 players. A LAN game held 48 players at a steady 60 frames a second (it took 22 before, and stuttered with many players): the console's network work is now done in batches and off the game's thread. Server Setup's MAX PLAYERS goes up to 48 on the Switch. (thelinkin3000)
- The gametype list in Create Game and in Settings > Gametypes no longer reads the gametypes' names from the card every frame, which held it under 20 frames a second on the Switch. (thelinkin3000)

## Build 112

- Switch: creating a LAN game after opening the server browser works again: leaving the browser now closes its connections to the internet play servers, which had used up the console's room for network connections. (thelinkin3000)
- Switch: the Mods menu keeps which mods are on and off after the game restarts. Every save after the first had failed, because the console would not replace the old file (profile saves were affected the same way). (thelinkin3000)
- The gametype list in Create Game and in Settings > Gametypes no longer reads the chosen gametype from the card every frame, which kept the Switch busy for as long as the screen was open. (thelinkin3000)

## Build 111

- Switch and PS5: the main menu has no QUIT: the console's own Home or PS button leaves the game. (thelinkin3000)
- PS5: each build has its own version number on the console, so stores and the console can tell that a newer build is an update. (thelinkin3000)

## Build 110

- Switch and Android: Halo's loading screen draws, the light sweeping over the Xbox's picture with its glowing trail; maps extracted by earlier builds get the picture from the disc image at the next start (on every platform). (thelinkin3000)
- Switch: the first seconds after starting no longer freeze or cut the music, and the menus appear whole once their shaders are ready, behind the loading screen. (thelinkin3000)
- Switch: when it looks for an update, the Switch also downloads the shaders of the campaign and of every multiplayer map (the shared shader keys), so a console compiles them in the background from its first start instead of as each map is first played. (thelinkin3000)
- Switch: a map's load waits for its shaders under the loading screen, ten seconds at most, so a level's first moments are drawn whole; the loading screen's light now sweeps across the whole wait. Going back to the menus after a level no longer waits four seconds. (thelinkin3000)
- Switch, Android and PS5: maps load sooner: the map is read from the card while it is unpacked (a campaign level about two seconds sooner on the Switch). (thelinkin3000)
- Android and PS5: no more objects missing for the first frames of a map or a new effect: shaders compile on all the cores but two, and a draw whose shader is not ready compiles it itself, for up to a frame's time each frame. (thelinkin3000)

## Build 109

- Switch: fixes a freeze in The Library's opening cutscene, and pauses of a few seconds while loading: a part of a frame the game waited for was never sent to the GPU. (thelinkin3000)
- Switch: no more drops to 25 frames a second where The Library's Sentinels fire their beams behind the crystal: the game waited for the GPU in the middle of each frame. (thelinkin3000)
- Switch: steady 60 frames a second. Frames were started in bursts and then held back, which dropped frames even with the CPU and GPU at 40%; each frame now starts one refresh after the last. (thelinkin3000)
- Switch: no more hitch the first time a high-res HUD element shows (the damage arrows, the meters, the scopes): the console decodes them as the map loads. (thelinkin3000)
- Switch: Dynamic Resolution in Video Setup drops one step while the GPU falls behind; Resolution Limit is 720 by default; fewer large particles at once and a cheaper zoom keep heavy scenes at 60. (thelinkin3000)
- Android: Maximum Resolution in Video Setup, the screen's own by default, down to 480; Vulkan draws cost less; the restart notice in Video Setup no longer covers FOV and Viewmodels. (thelinkin3000)
- Switch and Android: the high-res button prompts draw. (thelinkin3000)

### From OpenCE

- Network version 32: plays only with builds of the same version.
- OpenCE is now under the AGPL 3.0 or later. (MrBruh)
- Bots in local Slayer games. (BirchWoodGod)
- A latency meter for network games. (BirchWoodGod)
- HDR. (hkmodd)
- Model Detail in the Graphics settings. (Paul Hontz)
- Anisotropic filtering. (Paul Hontz)
- 5.1 surround on desktop. (frankyfife)
- A third-person view for Warthog and Scorpion passengers. (biu788)
- A match clock on the multiplayer HUD. (medic-code)
- Video Setup's Extra Effects screen. (jcompto95-tech)
- An overshield effect. (jcompto95-tech)
- Extra weapons, pickups and vehicles for co-op hosts. (eltanschauung)
- Host aim assist options. (eltanschauung)
- Friendly fire chosen by each co-op player. (Jonas Volman)
- The Bumper Jumper button layout. (Ari Wilson)
- Halo's loading screen. (FractumSeraph)
- The PC menus in a Custom Edition's language. (hkmodd)
- Culling of the level's hidden triangles. (Mootjuh)

## Build 108

- Switch: fixes a freeze in The Library's opening cutscene, and pauses of a few seconds while loading: a part of a frame the game waited for was never sent to the GPU. (thelinkin3000)
- Switch: steady 60 frames a second. Frames were started in bursts and then held back, which dropped frames even with the CPU and GPU at 40%; each frame now starts one refresh after the last. (thelinkin3000)
- Switch: no more hitch the first time a high-res HUD element shows (the damage arrows, the meters, the scopes): the console decodes them as the map loads. (thelinkin3000)
- Switch: Dynamic Resolution in Video Setup drops one step while the GPU falls behind; Resolution Limit is 720 by default; fewer large particles at once and a cheaper zoom keep heavy scenes at 60. (thelinkin3000)
- Android: Maximum Resolution in Video Setup, the screen's own by default, down to 480; Vulkan draws cost less; the restart notice in Video Setup no longer covers FOV and Viewmodels. (thelinkin3000)
- Switch and Android: the high-res button prompts draw. (thelinkin3000)

### From OpenCE

- Network version 32: plays only with builds of the same version.
- OpenCE is now under the AGPL 3.0 or later. (MrBruh)
- Bots in local Slayer games. (BirchWoodGod)
- A latency meter for network games. (BirchWoodGod)
- HDR. (hkmodd)
- Model Detail in the Graphics settings. (Paul Hontz)
- Anisotropic filtering. (Paul Hontz)
- 5.1 surround on desktop. (frankyfife)
- A third-person view for Warthog and Scorpion passengers. (biu788)
- A match clock on the multiplayer HUD. (medic-code)
- Video Setup's Extra Effects screen. (jcompto95-tech)
- An overshield effect. (jcompto95-tech)
- Extra weapons, pickups and vehicles for co-op hosts. (eltanschauung)
- Host aim assist options. (eltanschauung)
- Friendly fire chosen by each co-op player. (Jonas Volman)
- The Bumper Jumper button layout. (Ari Wilson)
- Halo's loading screen. (FractumSeraph)
- The PC menus in a Custom Edition's language. (hkmodd)
- Culling of the level's hidden triangles. (Mootjuh)

## Build 107

- Switch: steady 60 frames a second. Frames were started in bursts and then held back, which dropped frames even with the CPU and GPU at 40%; each frame now starts one refresh after the last. (thelinkin3000)
- Switch: no more hitch the first time a high-res HUD element shows (the damage arrows, the meters, the scopes): the console decodes them as the map loads. (thelinkin3000)
- Switch: Dynamic Resolution in Video Setup drops one step while the GPU falls behind; Resolution Limit is 720 by default; fewer large particles at once and a cheaper zoom keep heavy scenes at 60. (thelinkin3000)
- Android: Maximum Resolution in Video Setup, the screen's own by default, down to 480; Vulkan draws cost less; the restart notice in Video Setup no longer covers FOV and Viewmodels. (thelinkin3000)
- Switch and Android: the high-res button prompts draw. (thelinkin3000)

### From OpenCE

- Network version 32: plays only with builds of the same version.
- OpenCE is now under the AGPL 3.0 or later. (MrBruh)
- Bots in local Slayer games. (BirchWoodGod)
- A latency meter for network games. (BirchWoodGod)
- HDR. (hkmodd)
- Model Detail in the Graphics settings. (Paul Hontz)
- Anisotropic filtering. (Paul Hontz)
- 5.1 surround on desktop. (frankyfife)
- A third-person view for Warthog and Scorpion passengers. (biu788)
- A match clock on the multiplayer HUD. (medic-code)
- Video Setup's Extra Effects screen. (jcompto95-tech)
- An overshield effect. (jcompto95-tech)
- Extra weapons, pickups and vehicles for co-op hosts. (eltanschauung)
- Host aim assist options. (eltanschauung)
- Friendly fire chosen by each co-op player. (Jonas Volman)
- The Bumper Jumper button layout. (Ari Wilson)
- Halo's loading screen. (FractumSeraph)
- The PC menus in a Custom Edition's language. (hkmodd)
- Culling of the level's hidden triangles. (Mootjuh)

## Build 106

- PS5: fixes a bug with the updater. It installed a new release's files
  without the permission to run them, so the game did not start again
  after an update; it now installs them as FTP does. Build 105's updater
  still has the bug: on Build 105, install this build by hand, once: over
  FTP, delete the PPSA99500 folder in /data/homebrew, then copy this
  build's in its place (copying over the old files keeps the ones an
  update wrote unable to run). Your saves and settings, in /data/halo,
  stay. Updates after it install themselves. (thelinkin3000)
- The README opens with a trailer: the game on the Nintendo Switch
  (puginatux's video).

## Build 105

- PS5: the game as a homebrew title for a jailbroken PS5 (system software
  13.60 or lower, with ShadowMountPlus and an FTP server):
  halo-ps5-release.zip, whose PPSA99500 folder goes in /data/homebrew and
  the disc image in /data/halo. Up to native 4K at 120 frames a second on
  a TV that takes it, split screen with a second pad, aiming with the
  DualSense's gyroscope, voice chat through the pad's microphone, and
  system link and internet play with every other build. It draws with the
  Android port's Vulkan renderer on RADV, and updates itself from the
  releases while you play. The first visit to each place on a new install
  can stutter while its shaders are made. (thelinkin3000)

## Build 104

- Switch and Android (Vulkan): Custom Edition maps and mods draw their
  armor, visors and HUD meters as on PC. Halo PC keeps a multipurpose
  map's masks in other channels than the Xbox, and these renderers read
  them in the Xbox's order: a modded cyborg's visor did not reflect, and
  team colors and glow came out wrong. (thelinkin3000)
- From OpenCE: a text chat for network games: T to everyone and Y to the
  team on a keyboard, D-pad Up opens an on-screen keyboard for a
  controller, Tab sends to everyone, the team or the vehicle; the host can
  turn it off and mute players, players can mute one another from the
  scoreboard, and Network Setup's new MULTIPLAYER HUD page holds its
  settings (Jonas Volman, MrBruh). Streamer mode, on Network Setup's
  STREAMER MODE page, hides slurs, swearing and insults in other players'
  names and text, and in maps and mods (MrBruh). A host shares maps at up
  to 20 MB/s, and a player helping it at up to 10 MB/s (MrBruh).

## Build 103

- A level no longer shows a frame of itself before its intro's fade and
  cinematic: with interpolation, no frame of a map is drawn before its
  first tick. (thelinkin3000)
- Switch: a level started in the first seconds after launch waits under
  the loading screen for its shaders, as later ones do, instead of starting
  with draws missing for a second or two (the intro's fade and letterbox
  bars among them). (thelinkin3000)
- From OpenCE: mods can replace a map's models whose nodes, markers and
  regions match (MrBruh); Audio Setup's new SOUND PROCESSING screen holds
  Reverb and the resampler, SINC (the default) or LINEAR, which is brighter
  (audio.resampler), and turning reverb off no longer muffles every sound
  (WhiteBulL, MrBruh).

## Build 102

- Switch: the game's GPU commands are handed to the GPU on a thread of
  their own, so the game goes on with the next frame meanwhile; a full
  40-player match ran without a fault. debug.render_thread in config.toml
  turns it off. (thelinkin3000)
- Switch: cutscene blurs (Pillar of Autumn, Two Betrayals) are drawn on a
  small copy of the screen, as the zoom's are: from 18-39 ms of the GPU's
  frame to about 2.6 ms. (thelinkin3000)
- Switch: dynamic lights (the flashlight, explosions, plasma) are drawn
  only within their reach, and object shadows only within their box on
  the screen: shadows cost about half as much, lights about a tenth less.
  (thelinkin3000)
- Switch: transparent draws (particles, decals, glass) skip the pixels
  their blend leaves as they were. (thelinkin3000)
- Object shadows are limited to the largest 16 on screen
  (display.shadow_limit), the others fading out, for crowded games.
  (thelinkin3000)
- Crowded games spend less time on bodies settling onto the ground: their
  collision tests pass by objects they cannot hit before looking them up.
  (thelinkin3000)
- Switch: draws given a vertex at a time send only what each vertex sets:
  a decal's vertices are a fifth of the data they were. (thelinkin3000)
- Switch: 900p is a choice of Video Setup's resolution. (thelinkin3000)
- New Game starts the level from its beginning, not from the profile's
  last checkpoint. (thelinkin3000)
- Settings > Gameplay: how players' and the AI's bodies fall (the death
  animations, or a ragdoll), and the main menu's background keeps playing
  on the settings screens. (WataNoge)
- Settings > Gameplay > Terminal output: the game's messages at the bottom
  left are shown in the main menu only by default, or never, or always
  (game.terminal_output). (thelinkin3000)
- From OpenCE: client-side mods, with a Mods menu, load order and checks
  for mods that cannot be played together (MrBruh); the complete
  high-resolution Xbox HUD, with Classic, Gems and Menu Gems button
  styles, the pause menu's artwork and timer digits restored, and HUD and
  text settings applied without reloading the map (chestahh); a vehicle
  nobody drives follows the host's positions, and screen fog stays on the
  canopy at a wider field of view (justinfilip); voice chat drops damaged
  packets (Paul Hontz).

Thanks to puginatux for testing the performance work so thoroughly: the
profiles of cutscenes, flashlights, snow, explosions and crowded matches
they recorded showed where each of these improvements was needed, and
proved each one.

Network version 29

## Build 101

- Switch: the maps the game plays are kept unpacked in memory instead of
  in cache files on the SD card: maps load in a second or two, the game no
  longer writes some 730 MB of cache files to the card, or a map to it each
  time a cache file takes a new one, and the old cache files are deleted.
  (thelinkin3000)
- Switch: zooming in keeps the middle of the view sharp, where you aim; the
  blur stays at the edges. (thelinkin3000)
- Switch: gyroscope aiming turns 50% further at every sensitivity.
  (thelinkin3000)

Network version 29

## Build 100

- Switch: zooming in costs about 3.7 ms less of the GPU's frame at 720p:
  the zoom's blur is drawn on a small copy of the screen and blended over
  it once, with the same look. debug.original_zoom in config.toml draws it
  as before. (thelinkin3000)

Network version 29

## Build 99

- Switch: crowded games no longer freeze the picture with a GPU fault.
  deko3d wrote a few words past the end of a piece of command memory, and
  the next command overwrote them before the GPU read them. (thelinkin3000)
- Switch: the level is drawn about a quarter faster: the pixel shaders
  leave out the clamps their values cannot need, with the same picture.
  (thelinkin3000)
- Switch: shadows cast on the level cost about half as much on the GPU,
  each one shaded only over its own map. (thelinkin3000)
- Switch: drawing into a render target waits for the GPU only when that
  target was sampled, not after every shadow. (thelinkin3000)
- Switch: the shader cache drops the shaders of earlier versions, which
  could fill it and leave the game drawing nothing. (thelinkin3000)
- Switch: GPU diagnostics for bug reports, all off unless set in
  config.toml's [debug]: gpu_trace (the last commands before a GPU fault),
  gpu_profile and gpu_capture (where the GPU's time goes). (thelinkin3000)

Network version 29

## Build 97

- Custom Edition maps keep their own names; a game names its map's
  version, which a client finds its copy by, and maps an earlier build
  renamed get their names back. A download beside another version of its
  name is listed as "(2)". (MrBruh)
- Map sharing and Custom Edition map loading are hardened against damaged
  or hostile files. (MrBruh)
- custom_maps subfolders work with the above: a client in a network game
  finds its copy of the game's map in a subfolder too. (thelinkin3000)

Network version 29

## Build 96

- Switch: the program's main thread sleeps instead of spinning on the
  game's core, which kept the CPU busy for nothing. (nx-mod)
- Network games catch up at most 4 ticks a frame, so one slow frame no
  longer snowballs into frames of several seconds. (nx-mod)

Network version 28

## Build 95

- Switch: a GPU fault no longer ends the game; it is logged and the
  picture stops. (thelinkin3000)
- Android and Switch: text that starts with an underscore keeps it, so
  shared Custom Edition maps are named once, not again at every start.
  (thelinkin3000)
- A config.toml line that cannot be read is set aside, instead of every
  setting going back to its default. (thelinkin3000)
- Switch: CPU clock in Video Setup, Performance: 1.7 GHz (default), 1 GHz
  or stock. (thelinkin3000)
- Switch: Resolution Limit in Video Setup: 480p (default), 720p or 1080p,
  shown at 720p in handheld and 1080p docked. (thelinkin3000)

Network version 28

## Build 94

- Bodies in multiplayer fall as ragdolls: game.ragdoll "woody" (default),
  "halo2" or "none". A host keeps stock body physics, so it plays with
  builds without ragdolls. (thelinkin3000)
- Gyro aim on the Switch's controllers, in a profile's Gamepads, Gyro Aim.
  (WataNoge)
- Gyro aim ONLY ON ZOOM, and the phone's gyroscope set in Gyro Aim on
  Android. (thelinkin3000)
- custom_maps subfolders, listed under singleplayer or multiplayer.
  (WataNoge)
- Split screen on the Switch: each view's map, clears and pause menu drawn
  correctly. (WataNoge, thelinkin3000)
- A lobby with everyone on one machine starts, and START NOW works.
  (WataNoge)
- Switch settings are saved to the SD card when the game exits. (WataNoge)
- Fixes to profile editing in the pause menu and Back after a game.
  (WataNoge)

Network version 28
