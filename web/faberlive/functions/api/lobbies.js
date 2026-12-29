/**
 * Cloudflare Pages Function — /api/lobbies (FaberOnline v4.0.0)
 * Unified multi-edition custom games browser & Looking for Spartans (LFG) beacons.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  normalizeGameId,
  nowSec,
  randomTokenHex,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";

import {
  getViewerSafetySets,
  checkSanctionBlock
} from "../_lib/safety.js";

const MEM_LOBBIES = new Map();
const MEM_LFG = new Map();

const LOBBY_CORS_HEADERS = {
  ...CORS_HEADERS,
  "Access-Control-Allow-Methods": "GET, POST, DELETE, OPTIONS"
};

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: LOBBY_CORS_HEADERS });
}

async function ensureLobbiesTables(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS live_lobbies (
         lobby_id TEXT PRIMARY KEY,
         host_player_id TEXT NOT NULL,
         host_gamertag TEXT NOT NULL,
         edition TEXT DEFAULT 'faberce',
         title TEXT NOT NULL,
         map_name TEXT DEFAULT 'Blood Gulch',
         gametype TEXT DEFAULT 'CTF',
         players INTEGER DEFAULT 1,
         max_players INTEGER DEFAULT 16,
         region TEXT DEFAULT 'Global',
         required_packs_json TEXT DEFAULT '[]',
         connect_token TEXT DEFAULT '',
         nat_mode TEXT DEFAULT 'punch',
         relay_hint TEXT DEFAULT '',
         mythic_dlc INTEGER DEFAULT 0,
         lobby_code TEXT DEFAULT '',
         difficulty TEXT DEFAULT '',
         skulls TEXT DEFAULT '',
         is_private INTEGER DEFAULT 0,
         expires_at INTEGER NOT NULL,
         updated_at INTEGER NOT NULL
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS lfg_beacons (
         beacon_id TEXT PRIMARY KEY,
         player_id TEXT NOT NULL,
         gamertag TEXT NOT NULL,
         edition TEXT DEFAULT 'faberce',
         message TEXT NOT NULL,
         slots_needed INTEGER DEFAULT 2,
         expires_at INTEGER NOT NULL,
         created_at INTEGER NOT NULL
       )`
    )
  ]);
  try { await db.prepare("ALTER TABLE live_lobbies ADD COLUMN nat_mode TEXT DEFAULT 'punch'").run(); } catch (_) {}
  try { await db.prepare("ALTER TABLE live_lobbies ADD COLUMN relay_hint TEXT DEFAULT ''").run(); } catch (_) {}
  try { await db.prepare("ALTER TABLE live_lobbies ADD COLUMN mythic_dlc INTEGER DEFAULT 0").run(); } catch (_) {}
  try { await db.prepare("ALTER TABLE live_lobbies ADD COLUMN lobby_code TEXT DEFAULT ''").run(); } catch (_) {}
  try { await db.prepare("ALTER TABLE live_lobbies ADD COLUMN difficulty TEXT DEFAULT ''").run(); } catch (_) {}
  try { await db.prepare("ALTER TABLE live_lobbies ADD COLUMN skulls TEXT DEFAULT ''").run(); } catch (_) {}
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureLobbiesTables(db);
    const url = new URL(request.url);
    const edFilter = String(url.searchParams.get("edition") || "").trim().toLowerCase();
    const now = nowSec();

    let lobbies = [];
    let lfg = [];

    if (db) {
      let sql = `SELECT lobby_id, host_player_id, host_gamertag, edition, title, map_name, gametype,
                        players, max_players, region, required_packs_json, connect_token, nat_mode, relay_hint,
                        mythic_dlc, lobby_code, difficulty, skulls, updated_at
                 FROM live_lobbies WHERE expires_at > ?1 AND is_private = 0`;
      const args = [now];
      if (edFilter && edFilter !== "all") {
        sql += " AND edition = ?2";
        args.push(normalizeGameId(edFilter));
      }
      sql += " ORDER BY updated_at DESC LIMIT 64";
      const rows = (await db.prepare(sql).bind(...args).all())?.results || [];
      lobbies = rows.map((r) => {
        let reqPacks = [];
        try { reqPacks = JSON.parse(r.required_packs_json || "[]"); } catch (_) { reqPacks = []; }
        return {
          lobby_id: r.lobby_id,
          host_player_id: r.host_player_id,
          host_gamertag: r.host_gamertag,
          edition: r.edition,
          title: r.title,
          map_name: r.map_name,
          gametype: r.gametype,
          players: Number(r.players || 1),
          max_players: Number(r.max_players || 16),
          region: r.region || "Global",
          required_packs: Array.isArray(reqPacks) ? reqPacks : [],
          connect_token: r.connect_token || "",
          nat_mode: r.nat_mode || "punch",
          relay_hint: r.relay_hint || "",
          mythic_dlc: Number(r.mythic_dlc || 0),
          lobby_code: r.lobby_code || r.connect_token || "",
          difficulty: r.difficulty || "",
          skulls: r.skulls || "",
          updated_at: Number(r.updated_at || now)
        };
      });

      const seenHosts = new Set(lobbies.map((l) => String(l.host_player_id || "").toUpperCase()));
      const seenTokens = new Set(lobbies.map((l) => String(l.connect_token || "").trim()).filter(Boolean));
      try {
        let pSql = `SELECT player_id, gamertag, activity, active_game, game_detail, join_address, players_cur, players_max, last_seen_ts
                    FROM social_presence
                    WHERE last_seen_ts > ?1 AND presence_status != 'offline' AND join_address != ''`;
        const pArgs = [now - 120];
        if (edFilter && edFilter !== "all") {
          pSql += " AND lower(active_game) = ?2";
          pArgs.push(normalizeGameId(edFilter));
        }
        pSql += " ORDER BY last_seen_ts DESC LIMIT 32";
        const pRows = (await db.prepare(pSql).bind(...pArgs).all())?.results || [];
        for (const pr of pRows) {
          const pidUp = String(pr.player_id || "").toUpperCase();
          const jTok = String(pr.join_address || "").trim();
          if (!pidUp || !jTok || seenHosts.has(pidUp) || seenTokens.has(jTok)) continue;
          const act = String(pr.activity || pr.game_detail || "").trim();
          let mapName = "Lobby";
          let gametype = "Multiplayer";
          let m;
          if ((m = act.match(/^Firefight\s*[-:]\s*([^()]+?)(?:\s*\(([^)]+)\))?$/i))) {
            mapName = m[1].trim(); gametype = "Firefight";
          } else if ((m = act.match(/^Co-?op\s*Forge\s*[-:]\s*([^()]+?)(?:\s*\(([^)]+)\))?$/i))) {
            mapName = m[1].trim(); gametype = "Forge";
          } else if ((m = act.match(/^Multiplayer\s*[-:]\s*([^()]+?)(?:\s*\(([^)]+)\))?$/i))) {
            mapName = m[1].trim(); gametype = "Multiplayer";
          }
          const curP = Math.max(1, Math.min(16, Number(pr.players_cur || 1)));
          const maxP = Math.max(curP, Math.min(16, Number(pr.players_max > 1 ? pr.players_max : 16)));
          const gName = String(pr.gamertag || pidUp).slice(0, 32);
          lobbies.push({
            lobby_id: `host_${pidUp}`,
            host_player_id: pidUp,
            host_gamertag: gName,
            edition: normalizeGameId(pr.active_game || "faberce"),
            title: `${gName}'s ${gametype}`,
            map_name: mapName.slice(0, 40),
            gametype,
            players: curP,
            max_players: maxP,
            region: "Global",
            required_packs: [],
            connect_token: jTok.slice(0, 240),
            updated_at: Number(pr.last_seen_ts || now)
          });
          seenHosts.add(pidUp);
          seenTokens.add(jTok);
        }
      } catch (_) {
        // social_presence may not exist on a fresh database before first heartbeat
      }

      const lfgRows = (
        await db
          .prepare(
            `SELECT beacon_id, player_id, gamertag, edition, message, slots_needed, created_at
             FROM lfg_beacons WHERE expires_at > ?1 ORDER BY created_at DESC LIMIT 24`
          )
          .bind(now)
          .all()
      )?.results || [];
      lfg = lfgRows.map((b) => ({
        beacon_id: b.beacon_id,
        player_id: b.player_id,
        gamertag: b.gamertag,
        edition: b.edition,
        message: b.message,
        slots_needed: Number(b.slots_needed || 1),
        created_at: Number(b.created_at || now)
      }));
    } else {
      for (const r of MEM_LOBBIES.values()) {
        if (r.expires_at > now && !r.is_private && (!edFilter || edFilter === "all" || r.edition === normalizeGameId(edFilter))) {
          lobbies.push(r);
        }
      }
      for (const b of MEM_LFG.values()) {
        if (b.expires_at > now) lfg.push(b);
      }
    }

    // Filter out lobbies/LFG from blocked peers or peers who blocked the viewer
    const viewerPid = String(url.searchParams.get("player_id") || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
    if (viewerPid) {
      const safety = await getViewerSafetySets(db, viewerPid);
      lobbies = lobbies.filter((l) => {
        const hid = String(l.host_player_id || "").toUpperCase();
        return !safety.myBlocks.has(hid) && !safety.blockedByOwners.has(hid);
      });
      lfg = lfg.filter((b) => {
        const bid = String(b.player_id || "").toUpperCase();
        return !safety.myBlocks.has(bid) && !safety.blockedByOwners.has(bid);
      });
    }

    return jsonResponse({ ok: true, lobbies, lfg, server_time: now });
  } catch (err) {
    console.error("GET /api/lobbies failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load live lobbies." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureLobbiesTables(db);

    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const pid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const verify = await verifyGameClientRequest(request, env, "/api/lobbies", rawBody, pid);
      if (!verify.ok || verify.mode === "legacy") {
        return jsonResponse({ ok: false, error: verify.error || "Signed identity or Bearer account required." }, verify.status || 401);
      }
    } else if (pid) {
      const owns = pid === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
      if (!owns) {
        return jsonResponse({ ok: false, error: "Session token does not own target player_id." }, 403);
      }
    }

    const actorId = (acc && acc.user_id) ? acc.user_id : pid;
    if (!actorId) return jsonResponse({ ok: false, error: "Missing player identity." }, 400);
    const sanc = await checkSanctionBlock(db, pid || actorId, "social", nowSec());
    if (sanc.blocked) return jsonResponse({ ok: false, error: sanc.message }, 403);
    const allowedOwners = new Set([String(actorId).toUpperCase()]);
    if (pid) allowedOwners.add(pid);
    if (acc && Array.isArray(acc.linked_devices)) {
      for (const d of acc.linked_devices) {
        if (d && d.device_id) allowedOwners.add(String(d.device_id).toUpperCase());
      }
    }

    const action = String(body.action || "host_heartbeat").trim().toLowerCase();
    const now = nowSec();
    const gamertag = String(body.gamertag || (acc && acc.profile_name) || "Spartan").trim().slice(0, 32);

    if (action === "host_heartbeat") {
      const lobbyId = String(body.lobby_id || `lby_${actorId}`).trim().slice(0, 64);
      const edition = normalizeGameId(body.edition || "faberce");
      const title = String(body.title || `${gamertag}'s Lobby`).trim().slice(0, 72);
      const mapName = String(body.map_name || "Blood Gulch").trim().slice(0, 40);
      const gametype = String(body.gametype || "CTF").trim().slice(0, 32);
      const players = Math.max(1, Math.min(16, Number(body.players || 1)));
      const maxPlayers = Math.max(players, Math.min(16, Number(body.max_players || 16)));
      const region = String(body.region || "Global").trim().slice(0, 24);
      const reqPacks = Array.isArray(body.required_packs)
        ? body.required_packs.slice(0, 8).map((x) => String(x).slice(0, 48))
        : [];
      const rawConnectToken = String(body.connect_token || "").trim().slice(0, 240);
      const isPrivateIpv4 = (s) => /^(?:10\.\d{1,3}\.\d{1,3}\.\d{1,3}|192\.168\.\d{1,3}\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01])\.\d{1,3}\.\d{1,3}|127\.\d{1,3}\.\d{1,3}\.\d{1,3})(?::\d{1,5})?$/.test(s);
      const connectToken = (edition === "faberce" && isPrivateIpv4(rawConnectToken)) ? "" : rawConnectToken;
      const rawNat = String(body.nat_mode || "punch").trim().toLowerCase();
      const natMode = (rawNat === "direct" || rawNat === "relay") ? rawNat : "punch";
      const rawRelayHint = String(body.relay_hint || "").trim().slice(0, 128);
      const relayHint = (edition === "faberce" && isPrivateIpv4(rawRelayHint)) ? "" : rawRelayHint;
      const mythicDlc = body.mythic_dlc ? 1 : 0;
      const rawLobbyCode = String(body.lobby_code || connectToken || "").trim().slice(0, 120);
      const lobbyCode = (edition === "faberce" && isPrivateIpv4(rawLobbyCode)) ? "" : rawLobbyCode;
      const difficulty = String(body.difficulty || "").trim().slice(0, 24);
      const skulls = String(body.skulls || "").trim().slice(0, 96);
      const isPriv = body.is_private ? 1 : 0;
      const exp = now + 120;

      if (db) {
        const existingLobby = await db.prepare("SELECT host_player_id FROM live_lobbies WHERE lobby_id = ?1").bind(lobbyId).first();
        if (existingLobby && !allowedOwners.has(String(existingLobby.host_player_id || "").toUpperCase())) {
          return jsonResponse({ ok: false, error: "Cannot overwrite another host's lobby." }, 403);
        }
        await db
          .prepare(
            `INSERT INTO live_lobbies (lobby_id, host_player_id, host_gamertag, edition, title, map_name, gametype,
                                       players, max_players, region, required_packs_json, connect_token, nat_mode, relay_hint,
                                       mythic_dlc, lobby_code, difficulty, skulls, is_private, expires_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21)
             ON CONFLICT(lobby_id) DO UPDATE SET
               host_gamertag = excluded.host_gamertag,
               edition = excluded.edition,
               title = excluded.title,
               map_name = excluded.map_name,
               gametype = excluded.gametype,
               players = excluded.players,
               max_players = excluded.max_players,
               region = excluded.region,
               required_packs_json = excluded.required_packs_json,
               connect_token = excluded.connect_token,
               nat_mode = excluded.nat_mode,
               relay_hint = excluded.relay_hint,
               mythic_dlc = excluded.mythic_dlc,
               lobby_code = excluded.lobby_code,
               difficulty = excluded.difficulty,
               skulls = excluded.skulls,
               is_private = excluded.is_private,
               expires_at = excluded.expires_at,
               updated_at = excluded.updated_at`
          )
          .bind(
            lobbyId, pid || actorId, gamertag, edition, title, mapName, gametype,
            players, maxPlayers, region, JSON.stringify(reqPacks), connectToken, natMode, relayHint,
            mythicDlc, lobbyCode, difficulty, skulls, isPriv, exp, now
          )
          .run();
      } else {
        const existingLobby = MEM_LOBBIES.get(lobbyId);
        if (existingLobby && !allowedOwners.has(String(existingLobby.host_player_id || "").toUpperCase())) {
          return jsonResponse({ ok: false, error: "Cannot overwrite another host's lobby." }, 403);
        }
        MEM_LOBBIES.set(lobbyId, {
          lobby_id: lobbyId, host_player_id: pid || actorId, host_gamertag: gamertag,
          edition, title, map_name: mapName, gametype, players, max_players: maxPlayers,
          region, required_packs: reqPacks, connect_token: connectToken, nat_mode: natMode,
          relay_hint: relayHint, mythic_dlc: mythicDlc, lobby_code: lobbyCode,
          difficulty, skulls, is_private: isPriv, expires_at: exp, updated_at: now
        });
      }
      return jsonResponse({ ok: true, lobby_id: lobbyId, expires_at: exp });
    }

    if (action === "host_close") {
      const lobbyId = String(body.lobby_id || `lby_${actorId}`).trim().slice(0, 64);
      if (db) {
        const existingLobby = await db.prepare("SELECT host_player_id FROM live_lobbies WHERE lobby_id = ?1").bind(lobbyId).first();
        if (existingLobby && !allowedOwners.has(String(existingLobby.host_player_id || "").toUpperCase())) {
          return jsonResponse({ ok: false, error: "Cannot close another host's lobby." }, 403);
        }
        await db.prepare("DELETE FROM live_lobbies WHERE lobby_id = ?1").bind(lobbyId).run();
      } else {
        const existingLobby = MEM_LOBBIES.get(lobbyId);
        if (existingLobby && !allowedOwners.has(String(existingLobby.host_player_id || "").toUpperCase())) {
          return jsonResponse({ ok: false, error: "Cannot close another host's lobby." }, 403);
        }
        MEM_LOBBIES.delete(lobbyId);
      }
      return jsonResponse({ ok: true, closed: lobbyId });
    }

    if (action === "lfg_post") {
      const beaconId = `lfg_${actorId}`;
      const edition = normalizeGameId(body.edition || "faberce");
      const message = String(body.message || "Looking for Spartans to play!").trim().slice(0, 110);
      const slotsNeeded = Math.max(1, Math.min(15, Number(body.slots_needed || 2)));
      const exp = now + 1800;
      if (db) {
        await db
          .prepare(
            `INSERT INTO lfg_beacons (beacon_id, player_id, gamertag, edition, message, slots_needed, expires_at, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)
             ON CONFLICT(beacon_id) DO UPDATE SET
               gamertag = excluded.gamertag,
               edition = excluded.edition,
               message = excluded.message,
               slots_needed = excluded.slots_needed,
               expires_at = excluded.expires_at,
               created_at = excluded.created_at`
          )
          .bind(beaconId, pid || actorId, gamertag, edition, message, slotsNeeded, exp, now)
          .run();
      } else {
        MEM_LFG.set(beaconId, {
          beacon_id: beaconId, player_id: pid || actorId, gamertag, edition,
          message, slots_needed: slotsNeeded, expires_at: exp, created_at: now,
          nonce: randomTokenHex(4)
        });
      }
      return jsonResponse({ ok: true, beacon_id: beaconId, expires_at: exp });
    }

    if (action === "lfg_clear") {
      const beaconId = `lfg_${actorId}`;
      if (db) {
        await db.prepare("DELETE FROM lfg_beacons WHERE beacon_id = ?1").bind(beaconId).run();
      } else {
        MEM_LFG.delete(beaconId);
      }
      return jsonResponse({ ok: true });
    }

    return jsonResponse({ ok: false, error: "Unsupported lobbies action." }, 400);
  } catch (err) {
    console.error("POST /api/lobbies failed:", err);
    return jsonResponse({ ok: false, error: "Invalid lobby request." }, 400);
  }
}

export async function onRequestDelete(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureLobbiesTables(db);

    const url = new URL(request.url);
    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const pid = String(url.searchParams.get("player_id") || body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const verify = await verifyGameClientRequest(request, env, "/api/lobbies", rawBody, pid);
      if (!verify.ok || verify.mode === "legacy") {
        return jsonResponse({ ok: false, error: verify.error || "Signed identity or Bearer account required." }, verify.status || 401, LOBBY_CORS_HEADERS);
      }
    } else if (pid) {
      const owns = pid === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
      if (!owns) {
        return jsonResponse({ ok: false, error: "Session token does not own target player_id." }, 403, LOBBY_CORS_HEADERS);
      }
    }

    const actorId = (acc && acc.user_id) ? acc.user_id : pid;
    if (!actorId) return jsonResponse({ ok: false, error: "Missing player identity." }, 400, LOBBY_CORS_HEADERS);

    const allowedOwners = new Set([String(actorId).toUpperCase()]);
    if (pid) allowedOwners.add(pid);
    if (acc && Array.isArray(acc.linked_devices)) {
      for (const d of acc.linked_devices) {
        if (d && d.device_id) allowedOwners.add(String(d.device_id).toUpperCase());
      }
    }

    const lobbyId = String(url.searchParams.get("lobby_id") || body.lobby_id || `lby_${actorId}`).trim().slice(0, 64);
    if (!lobbyId) return jsonResponse({ ok: false, error: "Missing lobby_id." }, 400, LOBBY_CORS_HEADERS);

    if (db) {
      const existingLobby = await db.prepare("SELECT host_player_id FROM live_lobbies WHERE lobby_id = ?1").bind(lobbyId).first();
      if (existingLobby && !allowedOwners.has(String(existingLobby.host_player_id || "").toUpperCase())) {
        return jsonResponse({ ok: false, error: "Cannot close another host's lobby." }, 403, LOBBY_CORS_HEADERS);
      }
      await db.prepare("DELETE FROM live_lobbies WHERE lobby_id = ?1").bind(lobbyId).run();
    } else {
      const existingLobby = MEM_LOBBIES.get(lobbyId);
      if (existingLobby && !allowedOwners.has(String(existingLobby.host_player_id || "").toUpperCase())) {
        return jsonResponse({ ok: false, error: "Cannot close another host's lobby." }, 403, LOBBY_CORS_HEADERS);
      }
      MEM_LOBBIES.delete(lobbyId);
    }
    return jsonResponse({ ok: true, closed: lobbyId }, 200, LOBBY_CORS_HEADERS);
  } catch (err) {
    console.error("DELETE /api/lobbies failed:", err);
    return jsonResponse({ ok: false, error: "Invalid lobby delete request." }, 400, LOBBY_CORS_HEADERS);
  }
}
