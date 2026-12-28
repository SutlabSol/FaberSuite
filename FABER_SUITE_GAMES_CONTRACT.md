# FaberSuite Next-Gen Games Contract (`FABER_SUITE_GAMES_CONTRACT.md`)

Canonical integration contract for the four first-party `Suite\` sister modules managed by **`FaberOnline.exe`**:

| Edition Slug | Install Folder | Executable | Arch | Master `game_id` | Xbox / 360 Folder | Steam MCC Subpath |
| --- | --- | --- | --- | ---: | --- | --- |
| `faberh2` | `Suite\FaberH2\` | `FaberH2.exe` | x86 (32-bit) | `2` | `GAME MAPS\halo2_xbox\` | `halo2\h2_maps_win64_dx11` |
| `faberh3` | `Suite\FaberH3\` | `FaberH3.exe` | x64 (64-bit) | `3` | `GAME MAPS\halo3_xbox360\` | `halo3\maps` |
| `faberodst` | `Suite\FaberODST\` | `FaberODST.exe` | x64 (64-bit) | `4` | `GAME MAPS\halo3_odst_xbox360\` | `halo3odst\maps` |
| `faberhr` | `Suite\FaberHR\` | `FaberHR.exe` | x64 (64-bit) | `5` | `GAME MAPS\halo_reach_xbox360\` | `haloreach\maps` |

## 1. Mandatory `FaberOnline.exe` Launch Gate (`FS_BRIDGE_EXCLUSIVE`)

Every `Suite\Faber*\*.exe` MUST verify on startup:
1. `HALO_EXTERNAL_LAUNCHPAD == "1"`
2. `HALO_FABERLIVE_OVERLAY_PID` parses to a non-zero live parent PID (`OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)` succeeds and `GetExitCodeProcess` returns `STILL_ACTIVE`).

If launched standalone outside `FaberOnline.exe`:
- With `--check-gate`: exit immediately with code **`78`**.
- Interactive: prompt or automatically invoke `..\..\FaberOnline.exe --launch <slug>` and exit with code **`78`**.

## 2. Environment Variables Passed by `FaberOnline.exe`

- `HALO_SUITE_MODE`: `faberh2` | `faberh3` | `faberodst` | `faberhr`
- `HALO_EXTERNAL_LAUNCHPAD`: `"1"`
- `HALO_FABERLIVE_OVERLAY`: `"1"`
- `HALO_FABERLIVE_OVERLAY_PID`: decimal PID of live `FaberOnline.exe`
- `HALO_FABER_LAUNCH_TOKEN`: per-launch hex session nonce
- `HALO_FABER_CONTENT_SOURCE`: `"mcc"` | `"xbox"` | `"none"`
- `HALO_FABER_DATA_DIR`: resolved content path (Steam MCC path for zero-copy, or `GAME MAPS\<title>_xbox[360]`)
- `HALO_FABER_XBOX_DIR`: `GAME MAPS\<title>_xbox[360]`
- `HALO_FABER_MCC_DIR`: detected Steam MCC maps folder (empty if not installed)
- `HALO_FABER_SAVES_DIR`: `Suite\Faber*\saves`
- `HALO_FABER_MASTER_GAME_ID`: `"2"` | `"3"` | `"4"` | `"5"`
- `HALO_FABER_RELAY_ADDR`: configured `FaberRelay` `host:port` (for CGNAT STUN-lite / `FTR1` encrypted relay)
- `HALO_FABER_API_URL`: FaberLive API base (default `https://halostats.cc`)
- `HALO_FABER_BLAM_LIVE_URL`: multi-game Blam! Live (`FaberBlamLive`) HTTP/WebSocket base URL (default `https://live.halostats.cc`; empty or `"offline"` disables)
- `HALO_FABER_BLAM_LIVE_TICKET`: 12-hour HMAC-SHA256 signed Live Ticket (`v1.<base64url(json)>.<hex_sig>`). **NEVER log, print, or send across cross-origin redirects.**
- `HALO_FABER_PLAYER_ID`: canonical uppercase FaberOnline player/device ID
- `HALO_FABER_XUID`: canonical 16-char uppercase hex FNV-1a XUID (`0x0009000000000000 | (fnv1a64(UPPER(player_id)) & 0x0000FFFFFFFFFFFF)`)
- `HALO_FABER_JOIN_SESSION`: strictly validated 16-hex Blam! Live session ID (stripped from `blamlive://<sessionId>` lobby `connect_token`)
- `HALO_FABER_GAMERTAG`: active player gamertag

## 3. License & Process Boundary

Because `FaberOnline.exe` communicates with each sister module strictly over environment variables, CLI flags, and out-of-process overlay host window tracking (`fs_overlay_host.c`):
- **32-bit and 64-bit engines work identically** with zero ABI friction.
- **License isolation is preserved**: e.g., `FaberH3` can keep non-AGPL upstream terms intact in its sister repository while remaining a seamless `Suite\` module inside FaberOnline.

## 4. Networking & CGNAT Policy

- **Public Dedicated Servers**: published to multi-game `opence-master-server` (`game_id = 1..5`, `dedicated = true` only).
- **CGNAT Player-Hosted P2P Games**: listed in `halostats.cc/api/lobbies` (`nat_mode`: `direct` | `punch` | `relay`, `relay_hint`) and connected via **`FaberTunnel`**:
  1. Tier 1: Direct / LAN UDP
  2. Tier 2: Dual-port STUN-lite + Simultaneous UDP Hole Punching (`FTSQ`/`FTSR`)
  3. Tier 3: Stateless Encrypted `FTR1` UDP Relay Fallback (`FaberRelay.exe`, Monocypher XChaCha20-Poly1305)
- **Clean-Room Blam! Live Backend (`FaberBlamLive`)**: optional multi-game session, ICE signalling, TrueSkill stats, and companion LSP BLF backend configured via `network.blam_live_url` (`HALO_FABER_BLAM_LIVE_URL`). Finalized matches and PGCR uploads forward asynchronously to `https://halostats.cc/api/blam-live/{match,pgcr}` using Bearer token auth (`BLAM_LIVE_WEBHOOK_TOKEN`).
