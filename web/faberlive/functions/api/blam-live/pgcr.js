/**
 * Cloudflare Pages Function — /api/blam-live/pgcr (FaberOnline v5.21.0)
 * Receives PGCR upload audit webhooks from FaberBlamLive LSP servers.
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

const TITLE_KEY_RE = /^[a-z0-9_-]{1,32}$/;
const SHA256_RE = /^[0-9a-f]{64}$/i;
const _schemaReady = new WeakSet();
const MEM_BLAM_PGCRS = [];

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
  const createdAt = new Date().toISOString();

  let inserted = false;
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

  return jsonResponse({
    ok: true,
    title_key: titleKey,
    game_id: gameId,
    sha256,
    inserted,
    duplicate: !inserted
  });
}
