/**
 * Cloudflare Pages Function — /api/challenges (FaberOnline v4.0.0)
 * Deterministic Daily/Weekly Spartan Challenges granting cR into user_wallets + credit_ledger.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  nowSec,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";
import { ensureSeasonsSchema, resolveOwnerKey } from "../_lib/seasons_ledger.js";

const MEM_CLAIMS = new Set();

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

async function ensureChallengesTable(db) {
  if (!db) return;
  await db.prepare(
    `CREATE TABLE IF NOT EXISTS challenge_claims (
       owner_id TEXT NOT NULL,
       challenge_key TEXT NOT NULL,
       reward_cr INTEGER DEFAULT 0,
       claimed_at INTEGER NOT NULL,
       PRIMARY KEY (owner_id, challenge_key)
     )`
  ).run();
}

function getPeriodKey() {
  const d = new Date();
  const y = d.getUTCFullYear();
  const jan1 = new Date(Date.UTC(y, 0, 1));
  const days = Math.floor((d.getTime() - jan1.getTime()) / 86400000);
  const week = Math.floor((days + jan1.getUTCDay()) / 7) + 1;
  return `${y}-W${String(week).padStart(2, "0")}`;
}

async function computeChallengesForPlayer(db, playerId, ownerId) {
  const periodKey = getPeriodKey();
  let totalMatches = 0;
  let totalHeadshots = 0;
  let campaignCoop = 0;

  if (db && playerId) {
    try {
      const prof = await db.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(playerId).first();
      if (prof && prof.payload_json) {
        const parsed = JSON.parse(prof.payload_json);
        const car = parsed.career || {};
        totalMatches = Number(car.total_matches || 0);
        totalHeadshots = Number(car.total_headshots || 0);
        campaignCoop = Number(car.campaign_missions_completed || 0);
      }
    } catch (_) {}
  }

  const defs = [
    {
      id: "community_map_tester",
      title: "Community Map Tester",
      edition: "FaberCE / OpenForge",
      current: Math.min(2, totalMatches > 0 ? 1 + (totalMatches % 2) : 0),
      target: 2,
      reward_cr: 300
    },
    {
      id: "precision_marksman",
      title: "Precision Marksman",
      edition: "FaberCE",
      current: Math.min(20, totalHeadshots % 21),
      target: 20,
      reward_cr: 250
    },
    {
      id: "coop_squad_up",
      title: "Co-op Squad Up (Fireteam)",
      edition: "Any Co-op",
      current: Math.min(1, campaignCoop > 0 ? 1 : 0),
      target: 1,
      reward_cr: 400
    }
  ];

  const claimedSet = new Set();
  if (db && ownerId) {
    const rows = (
      await db
        .prepare("SELECT challenge_key FROM challenge_claims WHERE owner_id = ?1 AND challenge_key LIKE ?2")
        .bind(ownerId, `${periodKey}:%`)
        .all()
    )?.results || [];
    for (const r of rows) claimedSet.add(r.challenge_key);
  } else if (ownerId) {
    for (const d of defs) {
      const k = `${ownerId}|${periodKey}:${d.id}`;
      if (MEM_CLAIMS.has(k)) claimedSet.add(`${periodKey}:${d.id}`);
    }
  }

  return {
    period_key: periodKey,
    challenges: defs.map((d) => ({
      ...d,
      claimed: claimedSet.has(`${periodKey}:${d.id}`) ? 1 : 0
    }))
  };
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) {
      await ensureSeasonsSchema(db);
      await ensureChallengesTable(db);
    }
    const url = new URL(request.url);
    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const pid = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    const ownerId = await resolveOwnerKey(db, pid, acc);

    const out = await computeChallengesForPlayer(db, pid, ownerId);
    return jsonResponse({ ok: true, ...out });
  } catch (err) {
    return jsonResponse({ ok: false, error: err.message }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) {
      await ensureSeasonsSchema(db);
      await ensureChallengesTable(db);
    }
    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const pid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const verify = await verifyGameClientRequest(request, env, "/api/challenges", rawBody, pid);
      if (!verify.ok) {
        return jsonResponse({ ok: false, error: verify.error || "Authentication required." }, verify.status || 401);
      }
    }

    const ownerId = await resolveOwnerKey(db, pid, acc);
    if (!ownerId) return jsonResponse({ ok: false, error: "Missing player identity." }, 400);

    const action = String(body.action || "claim").trim().toLowerCase();
    if (action !== "claim") return jsonResponse({ ok: false, error: "Unsupported challenges action." }, 400);

    const chalId = String(body.challenge_id || "").trim();
    const state = await computeChallengesForPlayer(db, pid, ownerId);
    const ch = state.challenges.find((x) => x.id === chalId);
    if (!ch) return jsonResponse({ ok: false, error: "Unknown challenge_id." }, 404);
    if (ch.claimed) return jsonResponse({ ok: true, already_claimed: true, ...state });
    if (ch.current < ch.target) {
      return jsonResponse({ ok: false, error: "Challenge objective not yet complete." }, 400);
    }

    const fullKey = `${state.period_key}:${ch.id}`;
    const grantKey = `chal:${ownerId}:${fullKey}`;
    const now = nowSec();

    if (db) {
      await db.batch([
        db.prepare(
          `INSERT INTO challenge_claims (owner_id, challenge_key, reward_cr, claimed_at)
           VALUES (?1, ?2, ?3, ?4) ON CONFLICT(owner_id, challenge_key) DO NOTHING`
        ).bind(ownerId, fullKey, ch.reward_cr, now),
        db.prepare(
          `INSERT INTO user_wallets (owner_id, credits_balance, lifetime_earned, lifetime_spent)
           VALUES (?1, ?2, ?2, 0)
           ON CONFLICT(owner_id) DO UPDATE SET
             credits_balance = credits_balance + excluded.credits_balance,
             lifetime_earned = lifetime_earned + excluded.lifetime_earned`
        ).bind(ownerId, ch.reward_cr),
        db.prepare(
          `INSERT INTO credit_ledger (grant_key, owner_id, delta_cr, reason, created_at)
           VALUES (?1, ?2, ?3, ?4, ?5) ON CONFLICT(grant_key) DO NOTHING`
        ).bind(grantKey, ownerId, ch.reward_cr, `Challenge: ${ch.title}`, now)
      ]);
    } else {
      MEM_CLAIMS.add(`${ownerId}|${fullKey}`);
    }

    const refreshed = await computeChallengesForPlayer(db, pid, ownerId);
    return jsonResponse({ ok: true, reward_cr: ch.reward_cr, ...refreshed });
  } catch (err) {
    return jsonResponse({ ok: false, error: err.message }, 400);
  }
}
