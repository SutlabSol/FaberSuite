# Multi-Game `opence-master-server` PR Spec (`game_id`)

This document accompanies [`tools/opence_master_game_id.patch`](../tools/opence_master_game_id.patch) and [`tools/opence_master_multigame_spec.json`](../tools/opence_master_multigame_spec.json) for submitting upstream to **`OpenCommunityEdition/opence-master-server`** (Go + SQLite, AGPL-3.0-or-later).

## Design Goals (Aligned With OpenCE Lead Dev Requests)

1. **Integer `game_id` field** separating dedicated servers by title while staying 100% backwards-compatible with existing Halo CE servers and clients:
   - `0` = All games (query filter only; never stored)
   - `1` = Halo: Combat Evolved (`OpenCE`, `FaberCE`, `ChupathingyCE`, `OpenForge`) — **default when omitted**
   - `2` = Halo 2 (`OpenH2`, `FaberH2`)
   - `3` = Halo 3 (`OpenH3`, `FaberH3`)
   - `4` = Halo 3: ODST (`OpenODST`, `FaberODST`)
   - `5` = Halo: Reach (`OpenReach`, `FaberHR`)
2. **Dedicated servers ONLY in the public master browser:**
   - Reject `dedicated == false` publishes on the public master list to prevent P2P spam and preserve operator accountability (Ed25519 key + Discord `/apply`).
   - Player-hosted / CGNAT P2P games live separately in **FaberLive (`halostats.cc/api/lobbies`)** + Friends/Party invites using `FaberTunnel` (Direct → UDP Hole Punch → Encrypted Stateless Relay).
3. **Zero breaking changes:**
   - `ALTER TABLE servers ADD COLUMN game_id INTEGER NOT NULL DEFAULT 1;` (safe automatic migration on existing SQLite DBs).
   - `POST /v1/publish`: accepts optional integer `game_id` (defaults to `1` if omitted; valid range `1..5`).
   - `GET /v1/servers`: accepts optional query param `?game_id=<N>`:
     - Omitted -> returns `game_id = 1` (legacy OpenCE clients see only Halo CE servers!)
     - `game_id=1..5` -> returns servers for that exact game
     - `game_id=0` -> returns all games (for unified multi-game dashboards & FaberOnline Hub)

## Applying Upstream

```sh
git clone https://github.com/OpenCommunityEdition/opence-master-server.git
cd opence-master-server
git apply /path/to/tools/opence_master_game_id.patch
go test ./...
python3 -m pytest -q tests/conformance
```
