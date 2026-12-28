/**
 * Cloudflare Pages Function — /api/blam-live/lobbies (FaberOnline v5.22.0)
 * Mirrors active FaberBlamLive lobbies (H2/H3/ODST/Reach) into D1 live_lobbies
 * with connect_token = "blamlive://<sessionId>" and 120s TTL (never stores host IP).
 */

import {
  CORS_HEADERS,
  jsonResponse,
  nowSec,
  constTimeEqualExact,
  checkRateLimit,
  getClientIp,
  ensureSecuritySchema,
  normalizeGameId
} from "../../_lib/security.js";

import {
  SESSION_ID_HEX_RE,
  sanitizeDisplayText,
  sanitizeGamertag,
  clampInt
} from "../../_lib/blam_live.js";

const TITLE_KEY_RE = /^[a-z0-9_-]{1,32}$/;
const LOBBY_TTL_SEC = 120;
const _schemaReady = new WeakSet();

async function ensureLobbiesSchema(db) {
  if (!db || _schemaReady.has(db)) return;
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
    )
  ]);
  _schemaReady.add(db);
}

function getBearerToken(request) {
  const auth = request.headers.get("Authorization") || "";
  if (auth.toLowerCase().startsWith("bearer ")) return auth.slice(7).trim();
  return "";
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestPost({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  if (db) {
    await ensureSecuritySchema(db);
    await ensureLobbiesSchema(db);
  }

  const rl = await checkRateLimit(db, `blam_live_lobbies:${getClientIp(request)}`, 120, 60);
  if (!rl.ok) {
    return jsonResponse(
      { ok: false, error: "Rate limit exceeded." },
      429,
      { "Retry-After": String(rl.retryAfter || 60) }
    );
  }

  const expectedToken = String((env && env.BLAM_LIVE_WEBHOOK_TOKEN) || "").trim();
  if (!expectedToken) {
    return jsonResponse({ ok: false, error: "Blam Live lobby mirror is not configured." }, 503);
  }

  const token = getBearerToken(request);
  if (!token || !constTimeEqualExact(token, expectedToken)) {
    return jsonResponse({ ok: false, error: "Invalid webhook bearer token." }, 401);
  }

  const rawBody = await request.text();
  if (rawBody.length > 32768) {
    return jsonResponse({ ok: false, error: "Payload too large." }, 413);
  }
  let body;
  try {
    body = JSON.parse(rawBody || "");
  } catch (_) {
    return jsonResponse({ ok: false, error: "Invalid JSON body." }, 400);
  }
  if (!body || typeof body !== "object" || Array.isArray(body)) {
    return jsonResponse({ ok: false, error: "Expected JSON object body." }, 400);
  }

  const action = String(body.action || "upsert").trim().toLowerCase();
  const titleKey = String(body.titleKey || "default").trim().toLowerCase();
  if (!TITLE_KEY_RE.test(titleKey)) {
    return jsonResponse({ ok: false, error: "Invalid titleKey." }, 400);
  }
  const edition = normalizeGameId(titleKey);
  const sessionId = String(body.sessionId || "").trim().toUpperCase();
  if (!SESSION_ID_HEX_RE.test(sessionId)) {
    return jsonResponse({ ok: false, error: "sessionId must be 16 hex characters." }, 400);
  }
  const lobbyId = `blamlive_${titleKey}_${sessionId}`;

  if (action === "delete") {
    if (db) {
      await db.prepare("DELETE FROM live_lobbies WHERE lobby_id = ?1").bind(lobbyId).run();
    }
    return jsonResponse({ ok: true, action: "delete", lobby_id: lobbyId, edition });
  }

  if (action !== "upsert" && action !== "sync") {
    return jsonResponse({ ok: false, error: "Unsupported action." }, 400);
  }

  const hostGamertag = sanitizeGamertag(body.hostGamertag || "Host") || "Host";
  const title = sanitizeDisplayText(body.title || `${titleKey.toUpperCase()} Lobby`, 64) || `${titleKey.toUpperCase()} Lobby`;
  const mapName = sanitizeDisplayText(body.mapName || "Lobby", 32) || "Lobby";
  const gametype = sanitizeDisplayText(body.gametype || (body.usesMatchmaking ? "Matchmaking" : "Custom"), 32) || "Custom";
  const maxPlayers = clampInt(body.maxPlayers, 1, 16, 16);
  const players = clampInt(body.players, 1, maxPlayers, 1);
  const natMode = body.transport === "ice" ? "ice" : "direct";
  const connectToken = `blamlive://${sessionId}`;
  const now = nowSec();
  const expiresAt = now + LOBBY_TTL_SEC;

  if (db) {
    await db
      .prepare(
        `INSERT INTO live_lobbies (
           lobby_id, host_player_id, host_gamertag, edition, title, map_name, gametype,
           players, max_players, region, required_packs_json, connect_token, nat_mode,
           relay_hint, mythic_dlc, lobby_code, difficulty, skulls, is_private, expires_at, updated_at
         ) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, 'Global', '[]', ?10, ?11, '', 0, '', '', '', 0, ?12, ?13)
         ON CONFLICT(lobby_id) DO UPDATE SET
           host_gamertag = excluded.host_gamertag,
           title = excluded.title,
           map_name = excluded.map_name,
           gametype = excluded.gametype,
           players = excluded.players,
           max_players = excluded.max_players,
           connect_token = excluded.connect_token,
           nat_mode = excluded.nat_mode,
           expires_at = excluded.expires_at,
           updated_at = excluded.updated_at`
      )
      .bind(
        lobbyId,
        `BLAMLIVE:${hostGamertag.toUpperCase().replace(/[^A-Z0-9]/g, "") || "HOST"}`,
        hostGamertag,
        edition,
        title,
        mapName,
        gametype,
        players,
        maxPlayers,
        connectToken,
        natMode,
        expiresAt,
        now
      )
      .run();
  }

  return jsonResponse({
    ok: true,
    action: "upsert",
    lobby_id: lobbyId,
    edition,
    connect_token: connectToken,
    expires_at: expiresAt
  });
}
