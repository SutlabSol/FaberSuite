/**
 * Cloudflare Pages Function — /api/population (halostats.cc)
 * Privacy-safe per-game live world population map API.
 * Uses Cloudflare edge `request.cf.latitude`/`longitude` snapped to a coarse 2.0° grid (~220 km).
 * ZERO IP addresses are stored; session keys are SHA-256 hashed with a 180s TTL.
 */

import { CORS_HEADERS, jsonResponse, nowSec } from "../_lib/security.js";

const POP_TTL_SEC = 180;
const GRID_DEG = 2.0;
const MEM_POP = new Map(); // fallback when DB binding is absent (local tests)

export function normalizePopGameId(raw) {
  const s = String(raw || "").trim().toLowerCase();
  if (s === "halo1" || s === "faberce" || s === "h1" || s === "ce" || s === "1") return "halo1";
  if (s === "halo2" || s === "faberh2" || s === "h2" || s === "2") return "halo2";
  if (s === "halo3" || s === "faberh3" || s === "h3" || s === "3") return "halo3";
  if (s === "odst" || s === "faberodst" || s === "halo3odst" || s === "4") return "odst";
  if (s === "reach" || s === "faberhr" || s === "haloreach" || s === "5") return "reach";
  return "";
}

export function extractCoarseGeo(request) {
  const cf = (request && request.cf) || {};
  const latRaw = Number(cf.latitude);
  const lonRaw = Number(cf.longitude);
  if (!Number.isFinite(latRaw) || !Number.isFinite(lonRaw)) return null;
  if (latRaw < -90 || latRaw > 90 || lonRaw < -180 || lonRaw > 180) return null;
  const lat = Math.max(-85, Math.min(85, Math.round(latRaw / GRID_DEG) * GRID_DEG));
  const lon = Math.max(-180, Math.min(180, Math.round(lonRaw / GRID_DEG) * GRID_DEG));
  return { lat: Number(lat.toFixed(2)), lon: Number(lon.toFixed(2)) };
}

async function sha256Short(text) {
  const data = new TextEncoder().encode(String(text || ""));
  const buf = await crypto.subtle.digest("SHA-256", data);
  const arr = new Uint8Array(buf);
  let out = "";
  for (let i = 0; i < 12 && i < arr.length; i++) {
    out += arr[i].toString(16).padStart(2, "0");
  }
  return out;
}

export async function ensurePopulationSchema(db) {
  if (!db) return;
  await db.prepare(
    `CREATE TABLE IF NOT EXISTS population_pings (
       session_key TEXT NOT NULL,
       game_id TEXT NOT NULL,
       lat_bucket REAL NOT NULL,
       lon_bucket REAL NOT NULL,
       last_seen_ts INTEGER NOT NULL,
       PRIMARY KEY (session_key, game_id)
     )`
  ).run();
  await db.prepare(
    `CREATE INDEX IF NOT EXISTS idx_pop_game_seen ON population_pings(game_id, last_seen_ts)`
  ).run();
}

export async function recordPopulationPing(db, request, gameRaw, rawSessionId) {
  const gameId = normalizePopGameId(gameRaw);
  if (!gameId) return false;
  const geo = extractCoarseGeo(request);
  if (!geo) return false;
  const seed = String(rawSessionId || "").trim() || crypto.randomUUID();
  const sessionKey = await sha256Short(`pop:${gameId}:${seed}`);
  const ts = nowSec();
  if (db) {
    await ensurePopulationSchema(db);
    await db
      .prepare(
        `INSERT INTO population_pings (session_key, game_id, lat_bucket, lon_bucket, last_seen_ts)
         VALUES (?1, ?2, ?3, ?4, ?5)
         ON CONFLICT(session_key, game_id) DO UPDATE SET
           lat_bucket = excluded.lat_bucket,
           lon_bucket = excluded.lon_bucket,
           last_seen_ts = excluded.last_seen_ts`
      )
      .bind(sessionKey, gameId, geo.lat, geo.lon, ts)
      .run();
  } else {
    MEM_POP.set(`${sessionKey}:${gameId}`, { game_id: gameId, lat: geo.lat, lon: geo.lon, ts });
  }
  return true;
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestPost(context) {
  const { request, env } = context;
  let body = {};
  try {
    body = await request.json();
  } catch (_) {
    body = {};
  }
  const gameId = normalizePopGameId(body.game_id || body.game || "");
  if (!gameId) {
    return jsonResponse({ ok: false, error: "Invalid game_id" }, 400);
  }
  const recorded = await recordPopulationPing(env && env.DB, request, gameId, body.session_id || "");
  return jsonResponse({
    ok: true,
    game_id: gameId,
    geo_recorded: recorded,
    ttl_sec: POP_TTL_SEC,
    updated_ts: nowSec()
  });
}

export async function onRequestGet(context) {
  const { request, env } = context;
  const url = new URL(request.url);
  const gameId = normalizePopGameId(url.searchParams.get("game") || url.searchParams.get("game_id") || "");
  if (!gameId) {
    return jsonResponse({ ok: false, error: "Missing or invalid ?game= parameter" }, 400);
  }
  const ts = nowSec();
  const cutoff = ts - POP_TTL_SEC;
  const dots = [];
  let totalOnline = 0;

  if (env && env.DB) {
    await ensurePopulationSchema(env.DB);
    await env.DB
      .prepare("DELETE FROM population_pings WHERE game_id = ?1 AND last_seen_ts < ?2")
      .bind(gameId, cutoff)
      .run();
    const res = await env.DB
      .prepare(
        `SELECT lat_bucket, lon_bucket, COUNT(*) AS cnt
         FROM population_pings
         WHERE game_id = ?1 AND last_seen_ts >= ?2
         GROUP BY lat_bucket, lon_bucket`
      )
      .bind(gameId, cutoff)
      .all();
    for (const row of (res && res.results) || []) {
      const cnt = Number(row.cnt || 0);
      if (cnt > 0) {
        dots.push([Number(row.lat_bucket), Number(row.lon_bucket), cnt]);
        totalOnline += cnt;
      }
    }
  } else {
    const buckets = new Map();
    for (const [k, v] of MEM_POP.entries()) {
      if (v.ts < cutoff) {
        MEM_POP.delete(k);
        continue;
      }
      if (v.game_id !== gameId) continue;
      const bk = `${v.lat},${v.lon}`;
      buckets.set(bk, (buckets.get(bk) || 0) + 1);
    }
    for (const [bk, cnt] of buckets.entries()) {
      const [lat, lon] = bk.split(",").map(Number);
      dots.push([lat, lon, cnt]);
      totalOnline += cnt;
    }
  }

  return jsonResponse({
    ok: true,
    game_id: gameId,
    total_online: totalOnline,
    dots,
    ttl_sec: POP_TTL_SEC,
    updated_ts: ts
  });
}
