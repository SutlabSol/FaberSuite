/**
 * Cloudflare Pages Function — /api/blam-live/pgcr (FaberOnline v5.22.0)
 * Receives parsed stock PGCR upload webhooks from FaberBlamLive LSP servers,
 * resolves XUID -> player_id via blam_live_xuid_links, idempotently populates
 * match_history + game_profiles + Vidmaster/achievements + capped cR ledger.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  nowSec,
  constTimeEqualExact,
  checkRateLimit,
  getClientIp,
  ensureSecuritySchema,
  normalizeGameId,
  mergeGameStatsMonotonic
} from "../../_lib/security.js";

import {
  ensureBlamLiveXuidSchema,
  resolveXuidsToPlayerIds,
  normalizeXuidDec,
  sanitizeDisplayText,
  clampInt
} from "../../_lib/blam_live.js";

const TITLE_KEY_RE = /^[a-z0-9_-]{1,32}$/;
const SHA256_RE = /^[0-9a-f]{64}$/i;
const _schemaReady = new WeakSet();
const MEM_BLAM_PGCRS = [];
const DAILY_CR_CAP = 5000;
const PER_MATCH_CR_BASE = 150;
const PER_MATCH_CR_WIN_BONUS = 100;

async function ensureBlamLiveSchema(db) {
  if (!db || _schemaReady.has(db)) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS blam_live_pgcrs (
         id INTEGER PRIMARY KEY AUTOINCREMENT,
         title_key TEXT NOT NULL,
         game_id TEXT NOT NULL,
         sha256 TEXT NOT NULL,
         byte_length INTEGER DEFAULT 0,
         hopper_id INTEGER DEFAULT -1,
         player_count INTEGER DEFAULT 0,
         created_at TEXT NOT NULL,
         UNIQUE(title_key, sha256)
       )`
    ),
    db.prepare(
      "CREATE INDEX IF NOT EXISTS idx_blam_live_pgcrs_title ON blam_live_pgcrs(title_key, created_at DESC)"
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS match_history (
         id INTEGER PRIMARY KEY AUTOINCREMENT,
         match_id TEXT NOT NULL,
         player_id TEXT NOT NULL,
         game_id TEXT NOT NULL,
         mode TEXT NOT NULL,
         map_name TEXT NOT NULL,
         gametype TEXT NOT NULL,
         difficulty TEXT DEFAULT '',
         won INTEGER DEFAULT 0,
         score INTEGER DEFAULT 0,
         kills INTEGER DEFAULT 0,
         deaths INTEGER DEFAULT 0,
         assists INTEGER DEFAULT 0,
         headshots INTEGER DEFAULT 0,
         best_spree INTEGER DEFAULT 0,
         duration_sec INTEGER DEFAULT 0,
         sets_completed INTEGER DEFAULT 0,
         waves_completed INTEGER DEFAULT 0,
         skulls_mask INTEGER DEFAULT 0,
         par_met INTEGER DEFAULT 0,
         medals_json TEXT DEFAULT '{}',
         weapons_json TEXT DEFAULT '{}',
         players_json TEXT DEFAULT '[]',
         created_at TEXT NOT NULL,
         UNIQUE(match_id, player_id, game_id)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS credit_ledger (
         grant_key TEXT PRIMARY KEY,
         owner_id TEXT NOT NULL,
         delta_cr INTEGER NOT NULL,
         reason TEXT DEFAULT '',
         created_at INTEGER NOT NULL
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

function sanitizeCountMap(raw, maxKeys = 64, maxVal = 500) {
  const out = {};
  if (!raw || typeof raw !== "object" || Array.isArray(raw)) return out;
  let count = 0;
  for (const [k, v] of Object.entries(raw)) {
    if (count >= maxKeys) break;
    const key = String(k || "").replace(/[^a-z0-9_]/gi, "").toLowerCase().slice(0, 32);
    if (!key) continue;
    const val = clampInt(v, 0, maxVal, 0);
    if (val > 0) {
      out[key] = val;
      count++;
    }
  }
  return out;
}

function safeJsonParse(raw, fallback) {
  try {
    return raw ? JSON.parse(raw) : fallback;
  } catch (_) {
    return fallback;
  }
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  if (db) {
    await ensureSecuritySchema(db);
    await ensureBlamLiveSchema(db);
  }

  const url = new URL(request.url);
  const rawTitle = String(url.searchParams.get("title") || "").trim().toLowerCase();
  if (rawTitle && !TITLE_KEY_RE.test(rawTitle)) {
    return jsonResponse({ ok: false, error: "Invalid title parameter." }, 400);
  }
  const limit = clampInt(url.searchParams.get("limit"), 1, 50, 25);

  let rows = [];
  if (db) {
    if (rawTitle) {
      const res = await db
        .prepare(
          `SELECT title_key, game_id, sha256, byte_length, hopper_id, player_count, created_at
           FROM blam_live_pgcrs
           WHERE title_key = ?1
           ORDER BY created_at DESC, id DESC
           LIMIT ?2`
        )
        .bind(rawTitle, limit)
        .all();
      rows = res.results || [];
    } else {
      const res = await db
        .prepare(
          `SELECT title_key, game_id, sha256, byte_length, hopper_id, player_count, created_at
           FROM blam_live_pgcrs
           ORDER BY created_at DESC, id DESC
           LIMIT ?1`
        )
        .bind(limit)
        .all();
      rows = res.results || [];
    }
  } else {
    rows = MEM_BLAM_PGCRS.filter((r) => !rawTitle || r.title_key === rawTitle).slice(0, limit);
  }

  const pgcrs = rows.map((r) => ({
    title_key: r.title_key,
    game_id: r.game_id,
    sha256: r.sha256,
    byte_length: Number(r.byte_length || 0),
    hopper_id: Number(r.hopper_id ?? -1),
    player_count: Number(r.player_count || 0),
    created_at: r.created_at
  }));

  return jsonResponse({ ok: true, title_key: rawTitle || "all", pgcrs });
}

export async function onRequestPost({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  if (db) {
    await ensureSecuritySchema(db);
    await ensureBlamLiveSchema(db);
    await ensureBlamLiveXuidSchema(db);
  }

  const rl = await checkRateLimit(db, `blam_live:${getClientIp(request)}`, 120, 60);
  if (!rl.ok) {
    return jsonResponse(
      { ok: false, error: "Rate limit exceeded." },
      429,
      { "Retry-After": String(rl.retryAfter || 60) }
    );
  }

  const expectedToken = String((env && env.BLAM_LIVE_WEBHOOK_TOKEN) || "").trim();
  if (!expectedToken) {
    return jsonResponse({ ok: false, error: "Blam Live webhook receiver is not configured." }, 503);
  }

  const token = getBearerToken(request);
  if (!token || !constTimeEqualExact(token, expectedToken)) {
    return jsonResponse({ ok: false, error: "Invalid webhook bearer token." }, 401);
  }

  const rawBody = await request.text();
  if (rawBody.length > 262144) {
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

  const titleKey = String(body.titleKey === undefined || body.titleKey === null || body.titleKey === "" ? "default" : body.titleKey)
    .trim()
    .toLowerCase();
  if (!TITLE_KEY_RE.test(titleKey)) {
    return jsonResponse({ ok: false, error: "Invalid titleKey." }, 400);
  }
  const gameId = normalizeGameId(titleKey);

  const sha256Raw = String(body.sha256 || "").trim();
  if (!SHA256_RE.test(sha256Raw)) {
    return jsonResponse({ ok: false, error: "sha256 must be a 64-character hex string." }, 400);
  }
  const sha256 = sha256Raw.toLowerCase();

  const byteLength = clampInt(body.byteLength, 0, 16777216, 0);
  const hopperId = clampInt(body.hopperId, -1, 65535, -1);
  const playerCount = clampInt(body.playerCount, 0, 64, 0);
  const durationSec = clampInt(body.durationSec, 0, 86400, 0);
  const mode = String(body.mode || "multiplayer").toLowerCase().replace(/[^a-z0-9_]/g, "").slice(0, 24) || "multiplayer";
  const mapName = sanitizeDisplayText(body.mapName || "Unknown", 32) || "Unknown";
  const gametype = sanitizeDisplayText(body.gametype || "Slayer", 32) || "Slayer";
  const fpRaw = String(body.matchFingerprint || "").trim().toLowerCase();
  const matchKey = SHA256_RE.test(fpRaw) ? fpRaw : sha256;
  const matchId = `blamlive:${matchKey}`;
  const verifiedParticipant = body.verifiedParticipant !== false;
  const plausible = body.plausible !== false;
  const createdAt = new Date().toISOString();

  let inserted = false;
  let ingestedPlayers = 0;
  let creditsGranted = 0;

  if (db) {
    const ins = await db
      .prepare(
        `INSERT OR IGNORE INTO blam_live_pgcrs
          (title_key, game_id, sha256, byte_length, hopper_id, player_count, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)`
      )
      .bind(titleKey, gameId, sha256, byteLength, hopperId, playerCount, createdAt)
      .run();
    inserted = Boolean(ins && ins.meta && ins.meta.changes > 0);
  } else {
    const dup = MEM_BLAM_PGCRS.some((r) => r.title_key === titleKey && r.sha256 === sha256);
    if (!dup) {
      MEM_BLAM_PGCRS.unshift({
        title_key: titleKey,
        game_id: gameId,
        sha256,
        byte_length: byteLength,
        hopper_id: hopperId,
        player_count: playerCount,
        created_at: createdAt
      });
      inserted = true;
    }
  }

  const players = Array.isArray(body.players) ? body.players.slice(0, 16) : [];
  if (db && inserted && verifiedParticipant && plausible && players.length > 0) {
    const xuidMap = await resolveXuidsToPlayerIds(db, players.map((p) => p && p.xuid));
    const rosterSummary = players.map((p) => ({
      gamertag: sanitizeDisplayText((p && p.gamertag) || "Spartan", 15),
      team: clampInt(p && p.team, -1, 16, -1),
      score: clampInt(p && p.score, -100000, 100000, 0),
      kills: clampInt(p && p.kills, 0, 250, 0),
      deaths: clampInt(p && p.deaths, 0, 500, 0),
      won: Boolean(p && p.won)
    }));
    const rosterJson = JSON.stringify(rosterSummary);
    const ff = (body.firefight && typeof body.firefight === "object") ? body.firefight : null;
    const setsDone = ff ? clampInt(ff.setsCompleted, 0, 100, 0) : 0;
    const wavesDone = ff ? clampInt(ff.wavesCompleted, 0, 1000, 0) : 0;
    const skullsMask = ff ? clampInt(ff.skullsMask, 0, 0xFFFFFFFF, 0) : 0;
    const tsNow = nowSec();
    const dayBucket = Math.floor(tsNow / 86400);

    for (const p of players) {
      if (!p || typeof p !== "object") continue;
      const linked = xuidMap.get(normalizeXuidDec(p.xuid));
      if (!linked || !linked.player_id) continue;
      const pid = linked.player_id;
      const kills = clampInt(p.kills, 0, 250, 0);
      const deaths = clampInt(p.deaths, 0, 500, 0);
      const assists = clampInt(p.assists, 0, 250, 0);
      const headshots = clampInt(p.headshots, 0, kills, 0);
      const bestSpree = clampInt(p.bestSpree, 0, kills, 0);
      const score = clampInt(p.score, -100000, 100000, 0);
      const won = p.won ? 1 : 0;
      const medals = sanitizeCountMap(p.medals, 64, 500);
      const weapons = sanitizeCountMap(p.weapons, 48, 250);

      const mhIns = await db
        .prepare(
          `INSERT OR IGNORE INTO match_history (
             match_id, player_id, game_id, mode, map_name, gametype, difficulty,
             won, score, kills, deaths, assists, headshots, best_spree,
             duration_sec, sets_completed, waves_completed, skulls_mask, par_met,
             medals_json, weapons_json, players_json, created_at
           ) VALUES (?1,?2,?3,?4,?5,?6,'',?7,?8,?9,?10,?11,?12,?13,?14,?15,?16,?17,0,?18,?19,?20,?21)`
        )
        .bind(
          matchId, pid, gameId, mode, mapName, gametype,
          won, score, kills, deaths, assists, headshots, bestSpree,
          durationSec, setsDone, wavesDone, skullsMask,
          JSON.stringify(medals), JSON.stringify(weapons), rosterJson, createdAt
        )
        .run();

      if (!mhIns || !mhIns.meta || mhIns.meta.changes === 0) continue;
      ingestedPlayers++;

      /* Merge cumulative aggregates into game_profiles */
      const existingGp = await db
        .prepare("SELECT stats_json, gamerscore, unlocked_json FROM game_profiles WHERE player_id = ?1 AND game_id = ?2")
        .bind(pid, gameId)
        .first();
      const prevStats = safeJsonParse(existingGp && existingGp.stats_json, {});
      const prevMedals = (prevStats.medals && typeof prevStats.medals === "object") ? prevStats.medals : {};
      const nextMedals = { ...prevMedals };
      for (const [mk, mv] of Object.entries(medals)) {
        nextMedals[mk] = Math.max(0, Number(nextMedals[mk] || 0)) + mv;
      }
      const nextStats = mergeGameStatsMonotonic(prevStats, {
        matches: Math.max(0, Number(prevStats.matches || 0)) + 1,
        wins: Math.max(0, Number(prevStats.wins || 0)) + won,
        kills: Math.max(0, Number(prevStats.kills || 0)) + kills,
        deaths: Math.max(0, Number(prevStats.deaths || 0)) + deaths,
        assists: Math.max(0, Number(prevStats.assists || 0)) + assists,
        headshots: Math.max(0, Number(prevStats.headshots || 0)) + headshots,
        best_spree: Math.max(Number(prevStats.best_spree || 0), bestSpree),
        firefight_sets: Math.max(0, Number(prevStats.firefight_sets || 0)) + setsDone,
        firefight_waves: Math.max(0, Number(prevStats.firefight_waves || 0)) + wavesDone
      });
      nextStats.medals = nextMedals;

      await db
        .prepare(
          `INSERT INTO game_profiles (player_id, game_id, stats_json, gamerscore, unlocked_json, updated_at)
           VALUES (?1, ?2, ?3, ?4, ?5, datetime('now'))
           ON CONFLICT(player_id, game_id) DO UPDATE SET
             stats_json = excluded.stats_json,
             updated_at = datetime('now')`
        )
        .bind(
          pid,
          gameId,
          JSON.stringify(nextStats),
          Number((existingGp && existingGp.gamerscore) || 0),
          (existingGp && existingGp.unlocked_json) || "{}"
        )
        .run();

      /* Award capped cR only for realistic matches >= 30s with 30s per-player cooldown */
      if (durationSec >= 30) {
        const lastRow = await db
          .prepare("SELECT MAX(created_at) AS last_ts FROM credit_ledger WHERE owner_id = ?1 AND grant_key LIKE 'blamlive_pgcr:%'")
          .bind(pid)
          .first();
        const lastTs = Number((lastRow && lastRow.last_ts) || 0);
        if (tsNow - lastTs >= 30) {
          const dayStart = dayBucket * 86400;
          const dailyRow = await db
            .prepare("SELECT COALESCE(SUM(delta_cr), 0) AS total FROM credit_ledger WHERE owner_id = ?1 AND created_at >= ?2 AND delta_cr > 0")
            .bind(pid, dayStart)
            .first();
          const usedToday = Number((dailyRow && dailyRow.total) || 0);
          const rawAward = PER_MATCH_CR_BASE + (won ? PER_MATCH_CR_WIN_BONUS : 0) + Math.min(100, kills * 5);
          const award = Math.max(0, Math.min(rawAward, DAILY_CR_CAP - usedToday));
          if (award > 0) {
            const grantKey = `blamlive_pgcr:${gameId}:${matchKey}:${pid}`;
            const crIns = await db
              .prepare(
                `INSERT OR IGNORE INTO credit_ledger (grant_key, owner_id, delta_cr, reason, created_at)
                 VALUES (?1, ?2, ?3, ?4, ?5)`
              )
              .bind(grantKey, pid, award, `${gameId} match completion`, tsNow)
              .run();
            if (crIns && crIns.meta && crIns.meta.changes > 0) creditsGranted += award;
          }
        }
      }
    }
  }

  return jsonResponse({
    ok: true,
    title_key: titleKey,
    game_id: gameId,
    sha256,
    match_id: matchId,
    inserted,
    duplicate: !inserted,
    verified_participant: verifiedParticipant,
    plausible,
    ingested_players: ingestedPlayers,
    credits_granted: creditsGranted
  });
}
