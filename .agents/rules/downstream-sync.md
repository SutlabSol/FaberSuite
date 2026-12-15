---
trigger: always_on
---

# Downstream Repo Sync & Deployment Rules (`FaberCE` & `OpenForge`)

## 1. Uniform Sibling Child Architecture (`FaberCE` & `OpenForge`)
Both standalone sibling clients — **FaberCE** (`SutlabSol/OpenCE-Faber`, game ID `"faberce"`, reference `C:\Users\LeviB\Projects\FaberCE\FaberCE - Testing`) and **OpenForge** (`SutlabSol/OpenForge`, game ID `"openforge"`) — share a single uniform integration architecture:
- **Protocol Contract & Runtime Binary:**
  - Canonical spec: `FABERONLINE_CONTRACT.md`
  - Frozen ABI (`FABER_LITE_ABI_VERSION == 1U`): `port/faberlite_sdk/faber_lite_loader.{h,c}` loading `%LOCALAPPDATA%\FaberOnline\runtime\FaberOnlineLite.dll` first, falling back to `<exe_dir>\FaberOnlineLite.dll`.
  - Core exports: `faber_lite_query_api(1)` (`init`, `shutdown`, `is_signed_in`, `open_guide`, `open_auth`, `get_profile`, `get_cosmetic_png`, `get_emblem_atlases`, `submit_stats`, `generate_device_code`, `poll`) + dynamic optional exports (`faber_lite_get_extra_cosmetic`, `faber_lite_fetch_lobby_armor`, `faber_lite_set_local_armor`).
- **Hub-Managed vs. Standalone Behavior:**
  - Launched by `FaberOnline.exe` (`HALO_FABERLIVE_OVERLAY=1`, `HALO_FABERLIVE_OVERLAY_PID=<pid>`, `HALO_EXTERNAL_LAUNCHPAD=1`, `HALO_UPDATE_AUTO=false`, `HALO_DISABLE_SELF_UPDATE=1`, `HALO_NAMEPLATE_ENABLED=false`, `HALO_FABER_COSMETICS_DIR`, `HALO_FABER_COSMETICS_FILE`): keeps `FaberOnlineLite.dll` dormant, hides main-menu corner nameplate, hides redundant in-game emblem/armor rows, suppresses self-updates, shows return-to-FaberOnline prompt (`F9` on main menu when `HALO_EXTERNAL_LAUNCHPAD=1`), reads cosmetics/armor/visor/FX/skins from `HALO_FABER_COSMETICS_FILE` + `HALO_FABER_COSMETICS_DIR`, and signals `Local\FaberOnline_OverlayGuide_<pid>` / `Local\FaberOnline_OverlayToggle_<pid>` on `[Alt+F1]`.
  - Launched standalone: uses `FaberOnlineLite.dll` for Guide (`0=profile, 1=leaderboards, 2=challenges, 3=events, 4=comms`), auth, on-demand cosmetic PNGs (`np_*.png`, `emblems_{fg,bg}_atlas.png`), stats sync, extra cosmetics (`visor_style`, `armor_fx`, `weapon_skin`, `armor_skin`, `*_enabled`, `armor_line`), and `lobby_armor`; runs 100% cleanly offline if signed out or DLL absent.
- **Uniform In-Game `SOCIAL` Tab & Settings Contract (`port_config.c` + `tools/port_settings.py` + `faber_social.{h,c}` + `faber_guide.{h,c}`):**
  - `Edit Profile Settings > SOCIAL` (`main_menu/settings_select/player_setup/player_profile_edit/social/social_settings_screen`) exposes the 8 standard toggles:
    - `social.enabled` (`HALO_SOCIAL_ENABLED`)
    - `stats.web_sync` (`HALO_STATS_WEB_SYNC`)
    - `social.global_chat` (`HALO_SOCIAL_GLOBAL_CHAT`)
    - `social.main_menu_ui` (`HALO_SOCIAL_MAIN_MENU_UI`)
    - `display.nameplate_enabled` (`HALO_NAMEPLATE_ENABLED`)
    - `display.nameplate_corner` (`top_right|top_left|bottom_left|bottom_right`)
    - `social.show_presence` (`HALO_SOCIAL_SHOW_PRESENCE`)
    - `social.profanity_filter` (`HALO_SOCIAL_PROFANITY_FILTER`)
    - Plus `social.status` (`HALO_SOCIAL_STATUS`), `display.custom_visors` (`HALO_COSMETICS_VISORS`), `display.armor_effects` (`HALO_COSMETICS_ARMOR_FX`), `display.weapon_skins` (`HALO_COSMETICS_WSKINS`), and `display.armor_skins` (`HALO_COSMETICS_ASKINS`).
  - Direct Social features hit `https://halostats.cc/api/social` (`action=poll`, `lobby_names=...`, `action=lobby_armor`, Friends / Online / Lobby / Requests drawer tabs, Global/Clan/Friends/In-Game/Team chat channels `0..4`, Invite toasts, and remote profile inspection).

## 2. Mandatory Downstream Impact Check & Delegation Prompt
Whenever ANY change in `FaberSuite` affects:
- `FaberOnlineLite.dll` exports, `faber_lite_loader.{h,c}`, `port/faberlite/`, or `FABERONLINE_CONTRACT.md`,
- `web/faberlive/functions/api/` (`halostats.cc/api/social` or `/api/lite-manifest` endpoints, query params, payloads) or Guide tab IDs (`0..4`),
- `cosmetics.txt` / `faberce_cosmetics.txt` keys, `cosmetics_cache` atlas dimensions/nameplate IDs, `device_identity.txt`, `account_session.txt`, `HALO_FORGE_SHARED_ROOT`, or `HALO_*` environment variables (`port/fabersuite/fs_editions.c`), or
- Shared engine integration (`port/linux/game/faber_armor.*`, `faber_social.*`, `faber_guide.*`, `firefight_stats.*`), the `SOCIAL` settings tab, Social Drawer UI, presence/chat behavior, or overlay hotkey protocol,

you **MUST** automatically include both in your final response without waiting to be asked:
1. **Auto-synced items**: Clearly list what updates automatically via `FaberOnlineLite.dll` or `halostats.cc` with zero downstream code changes.
2. **Downstream Child Sync & Delegation Prompt**: Provide a complete, copy-paste-ready prompt (or per-repo prompts when behavior differs) for **FaberCE** (`SutlabSol/OpenCE-Faber`) and **OpenForge** (`SutlabSol/OpenForge`) explicitly specifying:
   - Exact ABI/SDK files and `FaberOnlineLite.dll` version + SHA-256 + byte size to copy into both children (when updated),
   - Exact config keys, env vars, XML/UI menu changes, and C hook behavior to apply, and
   - Any compatibility/fallback rules for `FaberCE` (`"faberce"`) and `OpenForge` (`"openforge"`) — or explicitly confirm zero downstream code changes are needed if everything auto-syncs.

## 3. `halostats.cc` Cloudflare Pages Deploy Invariant
- Always deploy `web/faberlive/` with `web/faberlive` as the working directory so `wrangler.toml`, `functions/api/`, and the `DB` D1 binding are included:
  `Push-Location web/faberlive; npx --yes wrangler pages deploy . --project-name halostats-cc --branch halostats`
- Production custom domain `https://halostats.cc` tracks the **`halostats`** branch (not `main`, which creates a preview deployment).
- Always verify live `https://halostats.cc/api/...` endpoints after deploying.
