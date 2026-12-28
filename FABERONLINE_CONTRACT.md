# FaberOnline Cross-Repo Protocol Contract (`v3.0.0`)

This document is the canonical interoperability contract shared by:
- **`FaberOnline`** (`SutlabSol/FaberOnline` — Hub, `[Alt+F1]` Overlay, `FaberOnlineLite.dll`, `FaberCore.exe`, `Stubbs.exe`, and `halostats.cc`)
- **`FaberCE`** (`SutlabSol/OpenCE-Faber` — standalone Multiplayer Forge, Firefight 2.0, Theater & 128P Co-Op)
- **`OpenForge`** (`SutlabSol/OpenForge` — standalone Campaign/Map Studio, Logic Wiring & `.ofpack` Builder)

Any external repo fixing game-specific bugs leaves `FaberOnlineLite.dll` and `halostats.cc` untouched. Only changes to this file bump the cross-repo ABI.

---

## 1. Environment Variables Passed by `FaberOnline.exe`

| Variable | Value Passed | Required Client Behavior |
| :--- | :--- | :--- |
| `HALO_FABERLIVE_OVERLAY` | `"1"` (or unset) | Set to `"1"` for `FS_BRIDGE_EXCLUSIVE` embedded apps (`FaberCore`, `Stubbs`); intentionally left unset for `FS_BRIDGE_FABERONLINE` standalone sister clients (`FaberCE`, `OpenForge`) so they load `FaberOnlineLite.dll` and render their built-in overlays (`FaberOnline.exe` stays accessible via `[Alt+F1]` and defers `[Shift+Tab]` to the child while hidden). Whenever `"1"` is set, the child **must** keep `FaberOnlineLite.dll` dormant, hide duplicate corner nameplates, and forward Guide hotkeys to host overlay events. |
| `HALO_FABERLIVE_OVERLAY_PID` | `<uint32 pid>` (or unset) | Host PID set alongside `HALO_FABERLIVE_OVERLAY="1"` for signaling `Local\FaberOnline_OverlayGuide_<pid>`, `Local\FaberOnline_OverlayToggle_<pid>`, `Local\FaberOnline_OverlayServiceRecord_<pid>`, or `Local\FaberOnline_OverlayEmblem_<pid>` (opens curved overlay directly to **Customize → Emblem**; used uniformly by `FaberH3`, `FaberODST`, and future `FaberH2`; hosts also create legacy `Local\FaberSuite_*` events). Clients **must** validate the PID as `1..16` ASCII decimal digits (`0-9`) before formatting event names. |
| `HALO_UPDATE_AUTO` | `"false"` | Honored natively by `OpenCE`, `Content Evolved`, `Chupathingy CE`, `FaberCE`, and `OpenForge` (`port_config.c`) to disable in-game self-update prompts when managed by `FaberOnline`'s **Downloads** tab. |
| `HALO_DISABLE_SELF_UPDATE` | `"1"` | Explicit opt-out guard checked in `FaberCE` / `OpenForge` `updater.c`. |
| `HALO_EXTERNAL_LAUNCHPAD` | `"1"` | Instructs `FaberCE` / `FaberCore` to skip internal multi-title launchpad screens and exit cleanly (`exit(0)`) back to `FaberOnline`. |
| `HALO_DATA_ROOT` | `<abs path>` | Shared maps root (`GAME MAPS\`). Standalone children must NEVER rearrange or migrate external `HALO_DATA_ROOT`. |
| `HALO_SAVE_ROOT` | `<abs path>` | App-specific save/profile root. |
| `HALO_LOG_ROOT` / `HALO_CACHE_ROOT` | `<abs path>` | App-specific logs and caches. |
| `HALO_FORGE_SHARED_ROOT` | `<abs path>` | Shared vault (`Suite\SharedForge\`) for `.ofpack` packs, `xbox_cache\`, `stock_index_v1.bin`, and `custom_tags\`. When unset or absent standalone, `FaberCE` uses `Faber_data\` and `OpenForge` uses `OpenForge\`. |
| `HALO_THEATER_SHARED_ROOT` | `<abs path>` | Shared Theater vault (`Suite\SharedTheater\`) for dual-layer `films\<game_id>\<match_id>\` (`native.*` + `match.ftheater` + `project.ftproj` + `meta.json`), BYOD `cache\maps\`, and `exports\`. **Passed strictly to:** `FaberCE`, `FaberH2`, `FaberH3`, `FaberODST`, `FaberHR`, and `FaberTheater` (explicitly `NULL` for `Original Xbox`, `SPV3.4`, `Stubbs`, `OpenForge`, `Mantle CS`, and pure Xbox/Xbox 360 variants). |
| `HALO_THEATER_AUTO_RECORD` | `"1"` \| `"0"` | Paired with `HALO_THEATER_SHARED_ROOT` to toggle automatic background `.ftheater` + native replay recording on the 5 eligible Faber builds. |
| `HALO_FABER_IDENTITY_FILE` | `<abs path>` | Shared `device_identity.txt` (`<PLAYER_ID>:<STATS_KEY>`). |
| `HALO_FABER_GAMERTAG` / `_PROFILE_NAME` / `_PROFILE_FILE` | strings / path | Synchronized profile name & pointer. |
| `HALO_FABER_COSMETICS_FILE` / `_DIR` | paths | Synchronized equipped cosmetics & `%LOCALAPPDATA%\FaberOnline\cosmetics_cache\`. |
| `HALO_NAMEPLATE_ENABLED` | `"false"` (or unset) | Set to `"false"` for `FS_BRIDGE_EXCLUSIVE` embedded apps (`FaberCore`, `Stubbs`) to disable duplicate child corner nameplates while keeping scoreboard nameplates enabled; left unset for `FaberCE` / `OpenForge` so their own corner nameplate setting applies. |
| `HALO_SPV34_PATH` | `<abs path>` | Canonical SPV3.4 maps folder passed by `FaberOnline.exe` (falls back to legacy `HALO_SPV3_PATH` if absent). |

---

## 2. Shared Per-User Local Storage (`%LOCALAPPDATA%\FaberOnline\`)

| Path | Owner | Purpose |
| :--- | :--- | :--- |
| `%LOCALAPPDATA%\FaberOnline\device_identity.txt` | Shared | Local Ed25519/HMAC hardware identity (`PLAYER_ID:STATS_KEY`). |
| `%LOCALAPPDATA%\FaberOnline\account_session.txt` | Shared | Signed-in Username + Password Bearer token (`token`, `user_id`, `username`, `profile_name`, `primary_device_id`). Allows 1x login across `FaberOnline` and all standalone branch-offs. |
| `%LOCALAPPDATA%\FaberOnline\cosmetics_cache\` | `FaberOnline` & `FaberOnlineLite.dll` | On-demand cosmetic PNG cache (`emblems_fg_atlas.png`, `emblems_bg_atlas.png`, plus only equipped/observed `np_<id>.png` files — 0 bytes downloaded when offline). |
| `%LOCALAPPDATA%\FaberOnline\runtime\FaberOnlineLite.dll` | `FaberOnline` | Self-updatable Lite runtime checked by `port/faberlite_sdk/faber_lite_loader.c` before falling back to `<exe_dir>\FaberOnlineLite.dll`. |

*(Portable installations may mirror/override `device_identity.txt` & `account_session.txt` inside `<HubRoot>\Suite\FaberLive_data\`.)*

---

## 3. Frozen `FaberOnlineLite.dll` ABI v1 (`port/faberlite_sdk/faber_lite_loader.h`)

- `FABER_LITE_ABI_VERSION = 1U`
- Exported entry point: `const struct fl_api_v1 * __cdecl faber_lite_query_api(unsigned int abi_version)`
- Optional cosmetics/armor exports resolved dynamically by `port/faberlite_sdk/faber_lite_loader.c`:
  - `int __cdecl faber_lite_get_extra_cosmetic(const char *key, char *out_val, size_t cap)` — supports Seasonal keys (`visor_style`, `armor_fx`, `weapon_skin`, `armor_skin`, `*_enabled`, `cosmetics_version`) and Biped/Armor keys (`armor_line`, `armor_species`, `elite_preset`, `spartan_preset`, `armor_primary_color`, `armor_secondary_color`, `armor_visor_color`, `armor_regions`, `cosmetics_file`).
  - `int __cdecl faber_lite_fetch_lobby_armor(const char *gamertags_csv, char *out_buf, size_t cap)` — queries `GET /api/social?action=lobby_armor&lobby_names=...` and emits `<gamertag>|ARMOR:<14 ints>|<vs>:<fx>:<ws>:<as>\n` lines for peer rendering.
  - `int __cdecl faber_lite_set_local_armor(const char *armor_line)` — validates and writes `ARMOR:` into shared `%LOCALAPPDATA%\FaberOnline\cosmetics.txt` (or `HALO_FABER_COSMETICS_FILE`) and triggers `on_cosmetics_updated`.
- Explicit-path DLL loading (canonical for both `FaberCE` and `OpenForge`): `faber_lite_loader.c` must load `FaberOnlineLite.dll` strictly via explicit paths (`%LOCALAPPDATA%\FaberOnline\runtime\FaberOnlineLite.dll`, then `<exe_dir>\FaberOnlineLite.dll`) using `LoadLibraryExA(..., NULL, LOAD_WITH_ALTERED_SEARCH_PATH)` — never an unqualified `LoadLibraryA("FaberOnlineLite.dll")` CWD fallback.
- When `HALO_FABERLIVE_OVERLAY=1` (embedded/host-managed mode): `faber_lite_loader.c` keeps `FaberOnlineLite.dll` unloaded/dormant and forwards UI requests to the `FaberOnline.exe` host event; when unset (standalone or `FS_BRIDGE_FABERONLINE` launch from `FaberOnline.exe`), it loads `FaberOnlineLite.dll` normally.
- Offline safety: if not signed in or `FaberOnlineLite.dll` is missing, games launch and run locally with zero popups or network stalls.

---

## 4. Authoritative `halostats.cc` Contract (`web/faberlive/`)

- **`FaberOnline/web/faberlive/`** is the sole Cloudflare Pages deployment source for `https://halostats.cc`.
- Clients send `X-Faber-Client: <app>-lite/<ver>` or `FaberOnline/<ver>`.
- Key Account & Recovery Actions (`POST /api/stats`):
  - `register` (`{ username, profile_name, password }`)
  - `login` (`{ username, password }`)
  - `generate_device_code` *(signed via `verifyGameClientRequest`)* → issues single-use 10-minute 6-digit code bound to `device_id`.
  - `reset_password_by_code` (`{ username, code, new_password }`) → requires `device_id` to already exist in `user_linked_devices` for `username`.
  - `login_with_code` / `login_by_code` (`{ code, device_label }`)
  - `link_device` *(Bearer token + 6-digit code)*
- Social & Peer Cosmetics Endpoints:
  - `GET /api/social?action=poll&lobby_names=...` — returns public `online_count`, `online_players[]`, `lobby_cosmetics[]`, and public `#Global`/`#Room` chat unauthenticated; private `friends[]`, `requests[]`, `invites[]`, and private Clan/DM/Friends messages require either a valid `Authorization: Bearer <token>` or signed `GET` `X-Faber-*` headers (via `firefight_stats_build_signed_headers_ex("GET", "/api/social", "", ...)`).
  - `GET /api/social?action=lobby_armor&lobby_names=...` — returns `lobby_cosmetics[]` (`gamertag`, `armor_loadout` with `species`, `elite_preset`, `spartan_preset`, `primary_color`, `secondary_color`, `visor_color`, `regions`, and Seasonal fields), falling back from `social_presence` to `spartan_profiles`.
  - `GET /api/social?action=profile&target_id=...` — returns public profile / mastery / cosmetic state (accepting signed `GET` headers via `firefight_stats_build_signed_headers_ex`).
- Manifest Endpoint (`GET /api/lite-manifest`): publishes current `FaberOnlineLite.dll` version/URL, cosmetic atlas versions/URLs, nameplate URL template, and remote-configurable `spv3_download_url` (SPV3.4 release/folder URL).

---

## 5. Standalone Directory Auto-Migrator Schema

1. Standalone installs store schema integer in `Faber_data/layout_version.txt` (`FaberCE`) or `OpenForge/layout_version.txt` (`OpenForge`); Hub stores `Suite/FaberLive_data/layout_version.txt`.
2. Missing cookie = schema `1` (legacy). Upgrades run before map/tag/profile scans.
3. Non-destructive invariants: file-by-file merge with atomic `MoveFileExA` (cross-volume copy+verify+delete fallback), never delete `maps/`, `custom_maps/`, `mcc_maps/`, `saves/`, `config.toml`, `forge_maps/`, or `projects/`, rename differing collisions to `<name>.pre_v<ver>.bak`, log every move in `migration_v<N>.log`, and skip `HALO_DATA_ROOT` when managed by `FaberOnline`.
