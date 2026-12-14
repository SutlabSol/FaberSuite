---
trigger: always_on
---

# Downstream Repo Sync & Deployment Rules (`FaberCE` & `OpenForge`)

## 1. Mandatory Downstream Impact Check & Prompts
Whenever any change in `FaberSuite` touches a cross-repo surface:
- `FABERONLINE_CONTRACT.md`
- `port/faberlite/` (`FaberOnlineLite.dll` exports, `faber_lite_get_extra_cosmetic` keys, overlay/auth/cosmetics behavior)
- `port/faberlite_sdk/` (`faber_lite_loader.h`, `faber_lite_loader.c`)
- Shared engine integration (`port/linux/game/faber_armor.*`, `faber_social.*`, `firefight_stats.*`)
- Launch handoff env vars (`port/fabersuite/fs_editions.c`)
- Shared local storage schemas (`cosmetics.txt`, `device_identity.txt`, `account_session.txt`, `HALO_FORGE_SHARED_ROOT`)
- `web/faberlive/functions/api/` endpoints, query params, or JSON response/request shapes

You **MUST** automatically include a **Downstream Impact (`FaberCE` / `OpenForge`)** section in your final response without waiting to be asked:
1. **Auto-synced items**: Clearly list what updates automatically via `FaberOnlineLite.dll` or `halostats.cc` with zero downstream code changes.
2. **Required repo prompts**: Provide complete, copy-paste-ready implementation prompts for **FaberCE** (`SutlabSol/OpenCE-Faber`) and/or **OpenForge** (`SutlabSol/OpenForge`) detailing exact files, symbols, env vars, APIs, and constraints whenever either repo needs code changes (or explicitly confirm neither repo needs updates if none are required).

## 2. `halostats.cc` Cloudflare Pages Deploy Invariant
- Always deploy `web/faberlive/` with `web/faberlive` as the working directory so `wrangler.toml`, `functions/api/`, and the `DB` D1 binding are included:
  `Push-Location web/faberlive; npx --yes wrangler pages deploy . --project-name halostats-cc --branch halostats`
- Production custom domain `https://halostats.cc` tracks the **`halostats`** branch (not `main`, which creates a preview deployment).
- Always verify live `https://halostats.cc/api/...` endpoints after deploying.
