/**
 * Cloudflare Pages Function — /api/challenges (FaberOnline v4.0.0)
 * Deterministic Daily/Weekly Spartan Challenges granting cR into user_wallets + credit_ledger.
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  nowSec,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";
import { ensureSeasonsSchema, grantCreditsIdempotent, resolveOwnerKey } from "../_lib/seasons_ledger.js";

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
  let totalKills = 0;
  let campaignCoop = 0;
  let achScore = 0;
  let h3Matches = 0;
  let odstFfWaves = 0;
  let crossGameKills = 0;

  if (db && playerId) {
    try {
      const prof = await db.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(playerId).first();
      if (prof && prof.payload_json) {
        const parsed = JSON.parse(prof.payload_json);
        const car = parsed.career || {};
        totalMatches = Number(car.total_matches || 0);
        totalHeadshots = Number(car.total_headshots || 0);
        totalKills = Number(car.total_kills || 0);
        campaignCoop = Number(car.campaign_missions_completed || 0);
        achScore = Number(parsed.combined_gamerscore || parsed.achievement_score || car.achievement_score || 0);
      }
    } catch (_) {}
    try {
      const gpRows = (await db.prepare(
        "SELECT game_id, stats_json, gamerscore FROM game_profiles WHERE player_id = ?1"
      ).bind(playerId).all())?.results || [];
      let gpSum = 0;
      for (const r of gpRows) {
        gpSum += Number(r.gamerscore || 0);
        let st = {};
        try { st = JSON.parse(r.stats_json || "{}"); } catch (_) { st = {}; }
        if (r.game_id === "faberh3") {
          h3Matches += Number(st.total_matches || 0);
          totalMatches += Number(st.total_matches || 0);
          totalHeadshots += Number(st.total_headshots || 0);
          crossGameKills += Number(st.total_kills || 0);
        } else if (r.game_id === "faberodst") {
          odstFfWaves += Number(st.firefight_waves || 0);
          totalMatches += Number(st.total_matches || 0);
          crossGameKills += Number(st.total_kills || 0);
        }
      }
      achScore = Math.max(achScore, gpSum);
      totalKills += crossGameKills;
    } catch (_) {}
  } else if (playerId) {
    const pm = MEM_STORE.profileMetrics.get(playerId);
    if (pm) {
      totalMatches = Number(pm.total_matches || 0);
      achScore = Number(pm.combined_gamerscore || 0);
    }
  }

  const defs = [
    {
      id: "community_map_tester",
      title: "Community Map Tester",
      edition: "FaberCE / OpenForge",
      group: "weekly",
      period_key: periodKey,
      current: Math.min(2, totalMatches > 0 ? 1 + (totalMatches % 2) : 0),
      target: 2,
      reward_cr: 300
    },
    {
      id: "precision_marksman",
      title: "Precision Marksman",
      edition: "FaberCE",
      group: "weekly",
      period_key: periodKey,
      current: Math.min(20, totalHeadshots % 21),
      target: 20,
      reward_cr: 250
    },
    {
      id: "coop_squad_up",
      title: "Co-op Squad Up (Fireteam)",
      edition: "Any Co-op",
      group: "weekly",
      period_key: periodKey,
      current: Math.min(1, campaignCoop > 0 ? 1 : 0),
      target: 1,
      reward_cr: 400
    },
    {
      id: "s2_reclaimer_veteran",
      title: "Reclaimer Veteran (Matches)",
      edition: "Season 2",
      group: "season",
      period_key: "S2S3",
      current: Math.min(10, totalMatches),
      target: 10,
      reward_cr: 350
    },
    {
      id: "s3_foundry_arsenal",
      title: "Foundry Arsenal (Kills)",
      edition: "Season 3",
      group: "season",
      period_key: "S2S3",
      current: Math.min(250, totalKills),
      target: 250,
      reward_cr: 500
    },
    {
      id: "s3_silent_sentinel",
      title: "Silent Sentinel (Score)",
      edition: "Season 3",
      group: "season",
      period_key: "S2S3",
      current: Math.min(500, achScore),
      target: 500,
      reward_cr: 450
    },
    {
      id: "h3_finish_the_fight_wk",
      title: "Finish the Fight (H3 Matches)",
      edition: "Halo 3",
      group: "weekly",
      period_key: periodKey,
      current: Math.min(3, h3Matches),
      target: 3,
      reward_cr: 350
    },
    {
      id: "odst_hold_the_line_wk",
      title: "Hold the Line (ODST Waves)",
      edition: "Halo 3: ODST",
      group: "weekly",
      period_key: periodKey,
      current: Math.min(15, odstFfWaves),
      target: 15,
      reward_cr: 400
    }
  ];

  const claimedSet = new Set();
  if (db && ownerId) {
    const rows = (
      await db
        .prepare("SELECT challenge_key FROM challenge_claims WHERE owner_id = ?1 AND (challenge_key LIKE ?2 OR challenge_key LIKE 'S2S3:%')")
        .bind(ownerId, `${periodKey}:%`)
        .all()
    )?.results || [];
    for (const r of rows) claimedSet.add(r.challenge_key);
  } else if (ownerId) {
    for (const d of defs) {
      const fk = `${d.period_key}:${d.id}`;
      if (MEM_CLAIMS.has(`${ownerId}|${fk}`)) claimedSet.add(fk);
    }
  }

  return {
    period_key: periodKey,
    challenges: defs.map((d) => ({
      ...d,
      claimed: claimedSet.has(`${d.period_key}:${d.id}`) ? 1 : 0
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
    let pid = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    if (acc) {
      const owns = !pid || pid === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
      if (!owns) {
        pid = (acc.linked_devices && acc.linked_devices[0] && acc.linked_devices[0].device_id)
          ? String(acc.linked_devices[0].device_id).toUpperCase()
          : "";
      }
    }
    const ownerId = await resolveOwnerKey(db, pid, acc);

    const out = await computeChallengesForPlayer(db, pid, ownerId);
    return jsonResponse({ ok: true, ...out });
  } catch (err) {
    console.error("GET /api/challenges failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load challenges." }, 500);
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
    let pid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const verify = await verifyGameClientRequest(request, env, "/api/challenges", rawBody, pid);
      if (!verify.ok || verify.mode === "legacy") {
        return jsonResponse({ ok: false, error: verify.error || "Signed identity or Bearer account required." }, verify.status || 401);
      }
    } else if (pid) {
      const owns = pid === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
      if (!owns) {
        return jsonResponse({ ok: false, error: "Session token does not own target player_id." }, 403);
      }
    } else if (acc.linked_devices && acc.linked_devices[0] && acc.linked_devices[0].device_id) {
      pid = String(acc.linked_devices[0].device_id).toUpperCase();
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

    const fullKey = `${ch.period_key || state.period_key}:${ch.id}`;
    const grantKey = `chal:${ownerId}:${fullKey}`;
    const now = nowSec();

    if (db) {
      const ins = await db.prepare(
        `INSERT INTO challenge_claims (owner_id, challenge_key, reward_cr, claimed_at)
         VALUES (?1, ?2, ?3, ?4) ON CONFLICT(owner_id, challenge_key) DO NOTHING`
      ).bind(ownerId, fullKey, ch.reward_cr, now).run();
      if (Number((ins && ins.meta && ins.meta.changes) || 0) === 1) {
        await db.batch([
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
      }
    } else {
      const memKey = `${ownerId}|${fullKey}`;
      if (!MEM_CLAIMS.has(memKey)) {
        MEM_CLAIMS.add(memKey);
        await grantCreditsIdempotent(null, ownerId, grantKey, ch.reward_cr, `Challenge: ${ch.title}`);
      }
    }

    const refreshed = await computeChallengesForPlayer(db, pid, ownerId);
    return jsonResponse({ ok: true, reward_cr: ch.reward_cr, ...refreshed });
  } catch (err) {
    console.error("POST /api/challenges failed:", err);
    return jsonResponse({ ok: false, error: "Failed to claim challenge." }, 400);
  }
}
