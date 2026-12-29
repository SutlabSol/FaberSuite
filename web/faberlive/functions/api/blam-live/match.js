/**
 * Cloudflare Pages Function — /api/blam-live/match (FaberOnline v5.21.0)
 * Receives finalized match webhooks from FaberBlamLive servers.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  constTimeEqualExact,
  checkRateLimit,
  getClientIp,
  ensureSecuritySchema,
  normalizeGameId
} from "../../_lib/security.js";

import {
  ensureBlamLiveXuidSchema,
  resolveXuidsToPlayerIds,
  normalizeXuidDec,
  deriveXuidFromPlayerId
} from "../../_lib/blam_live.js";

const PLAYER_ID_RE = /^[0-9A-Za-z._-]{1,64}$/;

const TITLE_KEY_RE = /^[a-z0-9_-]{1,32}$/;
const _schemaReady = new WeakSet();
const MEM_BLAM_MATCHES = [];

function safeJsonParse(raw, fallback) {
  try {
    return raw ? JSON.parse(raw) : fallback;
  } catch (_) {
    return fallback;
  }
}

async function ensureBlamLiveSchema(db) {
  if (!db || _schemaReady.has(db)) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS blam_live_matches (
         id INTEGER PRIMARY KEY AUTOINCREMENT,
         title_key TEXT NOT NULL,
         game_id TEXT NOT NULL,
         session_id TEXT NOT NULL,
         updated_stats INTEGER DEFAULT 0,
         updated_ratings INTEGER DEFAULT 0,
         ratings_json TEXT DEFAULT '[]',
         created_at TEXT NOT NULL,
         UNIQUE(title_key, session_id)
       )`
    ),
    db.prepare(
      "CREATE INDEX IF NOT EXISTS idx_blam_live_matches_title ON blam_live_matches(title_key, created_at DESC)"
    )
  ]);
  _schemaReady.add(db);
}

function getBearerToken(request) {
  const auth = request.headers.get("Authorization") || "";
  if (auth.toLowerCase().startsWith("bearer ")) return auth.slice(7).trim();
  return "";
}

function clampInt(val, minVal, maxVal, fallback = 0) {
  const n = Number(val);
  if (!Number.isFinite(n)) return fallback;
  return Math.max(minVal, Math.min(maxVal, Math.floor(n)));
}

function sanitizeRatings(raw) {
  if (!Array.isArray(raw)) return [];
  const out = [];
  for (const item of raw.slice(0, 64)) {
    if (!item || typeof item !== "object") continue;
    const entry = {};
    if (item.xuid !== undefined) entry.xuid = String(item.xuid).slice(0, 32);
    if (typeof item.player_id === "string" && PLAYER_ID_RE.test(item.player_id.trim())) {
      entry.player_id = item.player_id.trim().toUpperCase();
    }
    if (item.mu !== undefined && Number.isFinite(Number(item.mu))) entry.mu = Number(item.mu);
    if (item.sigma !== undefined && Number.isFinite(Number(item.sigma))) entry.sigma = Number(item.sigma);
    if (item.trueskill !== undefined && Number.isFinite(Number(item.trueskill))) entry.trueskill = Number(item.trueskill);
    if (item.skill !== undefined && Number.isFinite(Number(item.skill))) entry.skill = Number(item.skill);
    if (item.leaderboardId !== undefined && Number.isFinite(Number(item.leaderboardId))) {
      entry.leaderboardId = Math.floor(Number(item.leaderboardId));
    }
    if (Object.keys(entry).length > 0) out.push(entry);
  }
  return out;
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  if (db) {
    await ensureSecuritySchema(db);
    await ensureBlamLiveSchema(db);
    await ensureBlamLiveXuidSchema(db);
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
          `SELECT title_key, game_id, session_id, updated_stats, updated_ratings, ratings_json, created_at
           FROM blam_live_matches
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
          `SELECT title_key, game_id, session_id, updated_stats, updated_ratings, ratings_json, created_at
           FROM blam_live_matches
           ORDER BY created_at DESC, id DESC
           LIMIT ?1`
        )
        .bind(limit)
        .all();
      rows = res.results || [];
    }
  } else {
    rows = MEM_BLAM_MATCHES.filter((r) => !rawTitle || r.title_key === rawTitle).slice(0, limit);
  }

  const matches = rows.map((r) => ({
    title_key: r.title_key,
    game_id: r.game_id,
    session_id: r.session_id,
    updated_stats: Number(r.updated_stats || 0),
    updated_ratings: Number(r.updated_ratings || 0),
    ratings: safeJsonParse(r.ratings_json, []),
    created_at: r.created_at
  }));

  return jsonResponse({ ok: true, title_key: rawTitle || "all", matches });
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

  const sessionId = String(body.sessionId || "").trim();
  if (!sessionId || sessionId.length > 64) {
    return jsonResponse({ ok: false, error: "sessionId is required (1..64 chars)." }, 400);
  }

  const updatedStats = clampInt(body.updatedStats, 0, 100000, 0);
  const updatedRatings = clampInt(body.updatedRatings, 0, 100000, 0);
  const usesMatchmaking = body.usesMatchmaking === true;
  const ratings = sanitizeRatings(body.ratings);
  const ratingsJson = JSON.stringify(ratings);
  const createdAt = new Date().toISOString();

  let inserted = false;
  let profilesUpdated = 0;
  if (db) {
    const ins = await db
      .prepare(
        `INSERT OR IGNORE INTO blam_live_matches
          (title_key, game_id, session_id, updated_stats, updated_ratings, ratings_json, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)`
      )
      .bind(titleKey, gameId, sessionId, updatedStats, updatedRatings, ratingsJson, createdAt)
      .run();
    inserted = Boolean(ins && ins.meta && ins.meta.changes > 0);

    /* Only Matchmaking sessions may mutate TrueSkill ratings */
    if (inserted && usesMatchmaking && ratings.length >= 2) {
      const xuidMap = await resolveXuidsToPlayerIds(db, ratings.map((r) => r.xuid));
      for (const r of ratings) {
        const xuidDec = normalizeXuidDec(r.xuid);
        let linked = xuidMap.get(xuidDec);
        if ((!linked || !linked.player_id) && r.player_id && xuidDec &&
            deriveXuidFromPlayerId(r.player_id).toString() === xuidDec) {
          linked = { player_id: r.player_id };
        }
        if (!linked || !linked.player_id) continue;
        const pid = linked.player_id;
        const existingGp = await db
          .prepare("SELECT stats_json, gamerscore, unlocked_json FROM game_profiles WHERE player_id = ?1 AND game_id = ?2")
          .bind(pid, gameId)
          .first();
        const stats = safeJsonParse(existingGp && existingGp.stats_json, {});
        const hopperSkills = (stats.hopper_skills && typeof stats.hopper_skills === "object") ? { ...stats.hopper_skills } : {};
        const skillVal = r.skill !== undefined
          ? clampInt(r.skill, 1, 50, 1)
          : (r.trueskill !== undefined ? clampInt(Math.round(r.trueskill), 1, 50, 1) : 1);
        const lbKey = String(r.leaderboardId !== undefined ? r.leaderboardId : 0);
        hopperSkills[lbKey] = skillVal;
        stats.hopper_skills = hopperSkills;
        stats.trueskill_rank = skillVal;
        stats.trueskill_highest = Math.max(clampInt(stats.trueskill_highest, 0, 50, 0), skillVal);
        if (r.mu !== undefined && Number.isFinite(Number(r.mu))) stats.trueskill_mu = Number(r.mu);
        if (r.sigma !== undefined && Number.isFinite(Number(r.sigma))) stats.trueskill_sigma = Number(r.sigma);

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
            JSON.stringify(stats),
            Number((existingGp && existingGp.gamerscore) || 0),
            (existingGp && existingGp.unlocked_json) || "{}"
          )
          .run();
        profilesUpdated++;
      }
    }
  } else {
    const dup = MEM_BLAM_MATCHES.some((r) => r.title_key === titleKey && r.session_id === sessionId);
    if (!dup) {
      MEM_BLAM_MATCHES.unshift({
        title_key: titleKey,
        game_id: gameId,
        session_id: sessionId,
        updated_stats: updatedStats,
        updated_ratings: updatedRatings,
        ratings_json: ratingsJson,
        created_at: createdAt
      });
      inserted = true;
    }
  }

  return jsonResponse({
    ok: true,
    title_key: titleKey,
    game_id: gameId,
    session_id: sessionId,
    uses_matchmaking: usesMatchmaking,
    profiles_updated: profilesUpdated,
    inserted,
    duplicate: !inserted
  });
}
