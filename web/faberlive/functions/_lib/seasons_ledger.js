/**
 * Shared D1 / In-Memory Seasons Wallet, Credit Ledger, and Authoritative Unlock helpers.
 */

import {
  FIRST_PARTY_GAME_IDS,
  MEM_STORE,
  hmacSha256Hex,
  nowSec
} from "./security.js";
import { SEASON_ITEMS_BY_ID } from "./seasons_catalog.js";

const STARTER_BONUS_CR = 100;
const CR_PER_CHALLENGE = 50;
const CR_PER_RANK_UP = 100;
const CR_PER_50_GS = 25;
const CR_PER_MATCH = 15;
const DAILY_MATCH_DRIP_CAP = 20;

let _seasonsSchemaReady = false;

export async function ensureSeasonsSchema(db) {
  if (!db || _seasonsSchemaReady) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS user_wallets (
         owner_id TEXT PRIMARY KEY,
         credits_balance INTEGER DEFAULT 0,
         lifetime_earned INTEGER DEFAULT 0,
         lifetime_spent INTEGER DEFAULT 0,
         chal_paid INTEGER DEFAULT 0,
         rank_paid INTEGER DEFAULT 0,
         gs_steps_paid INTEGER DEFAULT 0,
         matches_paid INTEGER DEFAULT 0,
         daily_match_day TEXT DEFAULT '',
         daily_match_count INTEGER DEFAULT 0,
         updated_at TEXT DEFAULT (datetime('now'))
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
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS user_unlocks (
         owner_id TEXT NOT NULL,
         item_id TEXT NOT NULL,
         season_num INTEGER NOT NULL,
         cost_paid INTEGER DEFAULT 0,
         unlocked_at INTEGER NOT NULL,
         PRIMARY KEY (owner_id, item_id)
       )`
    )
  ]);
  _seasonsSchemaReady = true;
}

export async function resolveOwnerKey(db, playerId, authAccount) {
  if (authAccount && authAccount.user_id) {
    return `acct:${authAccount.user_id}`;
  }
  const pid = String(playerId || "").trim().toUpperCase();
  if (!pid) return "";
  if (db) {
    try {
      const row = await db
        .prepare("SELECT user_id FROM user_linked_devices WHERE device_id = ?1")
        .bind(pid)
        .first();
      if (row && row.user_id) return `acct:${row.user_id}`;
    } catch (_) {}
  } else {
    for (const acc of MEM_STORE.accountsByUser.values()) {
      if (Array.isArray(acc.linked_devices) && acc.linked_devices.some((d) => String(d.device_id || "").toUpperCase() === pid)) {
        return `acct:${acc.user_id}`;
      }
    }
  }
  return `pid:${pid}`;
}

export function extractMetricsFromPayload(payload, gameRows = null) {
  const p = payload || {};
  const career = p.career || {};
  const chalObj = p.challenges || {};
  const totalChallenges = Math.max(
    0,
    Math.floor(Number(chalObj.total_completed ?? career.total_challenges_completed ?? 0))
  );
  const tour = Math.max(1, Math.floor(Number(p.mcc_tour ?? career.mcc_tour ?? 1)));
  const rank = Math.max(1, Math.min(30, Math.floor(Number(p.mcc_rank ?? career.mcc_rank ?? 1))));
  const rankSteps = Math.max(0, (tour - 1) * 30 + (rank - 1));
  const fceMatches = Math.max(0, Math.floor(Number(career.total_matches ?? p.matches ?? 0)));

  let combinedGs = Math.max(0, Math.floor(Number(p.achievement_score || 0)));
  let totalMatches = fceMatches;
  if (Array.isArray(gameRows) && gameRows.length > 0) {
    let gsSum = 0;
    let nonFceMatches = 0;
    for (const r of gameRows) {
      if (!FIRST_PARTY_GAME_IDS.includes(String(r.game_id || "").toLowerCase())) continue;
      gsSum += Math.max(0, Math.floor(Number(r.gamerscore || 0)));
      if (String(r.game_id || "").toLowerCase() !== "faberce") {
        let st = r.stats;
        if (!st && r.stats_json) {
          try { st = JSON.parse(r.stats_json); } catch (_) { st = {}; }
        }
        nonFceMatches += Math.max(0, Math.floor(Number((st && (st.matches ?? st.missions_completed)) || 0)));
      }
    }
    if (gsSum > 0) combinedGs = Math.max(combinedGs, gsSum);
    totalMatches += nonFceMatches;
  }
  return {
    total_challenges: totalChallenges,
    mcc_rank_steps: rankSteps,
    combined_gamerscore: combinedGs,
    total_matches: totalMatches
  };
}

export async function loadAggregateMetricsForOwner(db, ownerId, fallbackPid = "") {
  const pidList = [];
  if (ownerId.startsWith("pid:")) {
    const p = ownerId.slice(4);
    if (p) pidList.push(p);
  } else if (ownerId.startsWith("acct:")) {
    const userId = ownerId.slice(5);
    if (db) {
      const { results } = await db
        .prepare("SELECT device_id FROM user_linked_devices WHERE user_id = ?1")
        .bind(userId)
        .all();
      for (const r of results || []) {
        if (r.device_id) pidList.push(String(r.device_id).toUpperCase());
      }
    } else {
      for (const acc of MEM_STORE.accountsByUser.values()) {
        if (acc.user_id === userId && Array.isArray(acc.linked_devices)) {
          for (const d of acc.linked_devices) {
            if (d.device_id) pidList.push(String(d.device_id).toUpperCase());
          }
        }
      }
    }
  } else {
    const fallbackTrim = String(fallbackPid || "").trim().toUpperCase();
    if (fallbackTrim && !pidList.includes(fallbackTrim)) {
      pidList.push(fallbackTrim);
    }
  }

  let maxChal = 0;
  let maxRank = 0;
  let maxGs = 0;
  let maxMatches = 0;

  for (const pid of pidList) {
    if (db) {
      const sp = await db.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(pid).first();
      const { results: gpRows } = await db
        .prepare("SELECT game_id, gamerscore, stats_json FROM game_profiles WHERE player_id = ?1")
        .bind(pid)
        .all();
      let payload = null;
      if (sp && sp.payload_json) {
        try { payload = JSON.parse(sp.payload_json); } catch (_) {}
      }
      const m = extractMetricsFromPayload(payload, gpRows || []);
      maxChal = Math.max(maxChal, m.total_challenges);
      maxRank = Math.max(maxRank, m.mcc_rank_steps);
      maxGs = Math.max(maxGs, m.combined_gamerscore);
      maxMatches = Math.max(maxMatches, m.total_matches);
    } else {
      const m = MEM_STORE.profileMetrics.get(pid);
      const gpRows = [];
      for (const gid of FIRST_PARTY_GAME_IDS) {
        const row = MEM_STORE.gameProfiles.get(`${pid}|${gid}`);
        if (row) gpRows.push(row);
      }
      const gpMetrics = extractMetricsFromPayload(null, gpRows);
      maxChal = Math.max(maxChal, (m && m.total_challenges) || 0);
      maxRank = Math.max(maxRank, (m && m.mcc_rank_steps) || 0);
      maxGs = Math.max(maxGs, (m && m.combined_gamerscore) || 0, gpMetrics.combined_gamerscore);
      maxMatches = Math.max(maxMatches, (m && m.total_matches) || 0, gpMetrics.total_matches);
    }
  }

  return {
    total_challenges: maxChal,
    mcc_rank_steps: maxRank,
    combined_gamerscore: maxGs,
    total_matches: maxMatches
  };
}

function emptyWallet(ownerId) {
  return {
    owner_id: ownerId,
    credits_balance: 0,
    lifetime_earned: 0,
    lifetime_spent: 0,
    chal_paid: 0,
    rank_paid: 0,
    gs_steps_paid: 0,
    matches_paid: 0,
    daily_match_day: "",
    daily_match_count: 0
  };
}

async function ensureWalletRow(db, ownerId) {
  if (db) {
    await ensureSeasonsSchema(db);
    await db
      .prepare("INSERT OR IGNORE INTO user_wallets (owner_id) VALUES (?1)")
      .bind(ownerId)
      .run();
    return await db.prepare("SELECT * FROM user_wallets WHERE owner_id = ?1").bind(ownerId).first();
  }
  if (!MEM_STORE.seasonsWallets.has(ownerId)) {
    MEM_STORE.seasonsWallets.set(ownerId, emptyWallet(ownerId));
  }
  return MEM_STORE.seasonsWallets.get(ownerId);
}

export async function grantCreditsIdempotent(db, ownerId, grantKey, deltaCr, reason) {
  const delta = Math.floor(Number(deltaCr || 0));
  if (!ownerId || !grantKey || delta === 0) return false;
  const ts = nowSec();

  if (db) {
    await ensureWalletRow(db, ownerId);
    const ins = await db
      .prepare("INSERT OR IGNORE INTO credit_ledger (grant_key, owner_id, delta_cr, reason, created_at) VALUES (?1, ?2, ?3, ?4, ?5)")
      .bind(grantKey, ownerId, delta, String(reason || "").slice(0, 120), ts)
      .run();
    const changes = Number((ins && ins.meta && ins.meta.changes) || 0);
    if (changes === 0) return false;
    if (delta > 0) {
      await db
        .prepare(
          `UPDATE user_wallets
           SET credits_balance = credits_balance + ?1,
               lifetime_earned = lifetime_earned + ?1,
               updated_at = datetime('now')
           WHERE owner_id = ?2`
        )
        .bind(delta, ownerId)
        .run();
    } else {
      await db
        .prepare(
          `UPDATE user_wallets
           SET credits_balance = MAX(0, credits_balance + ?1),
               lifetime_spent = lifetime_spent + ?2,
               updated_at = datetime('now')
           WHERE owner_id = ?3`
        )
        .bind(delta, Math.abs(delta), ownerId)
        .run();
    }
    return true;
  }

  if (MEM_STORE.seasonsLedger.has(grantKey)) return false;
  const w = await ensureWalletRow(db, ownerId);
  MEM_STORE.seasonsLedger.set(grantKey, {
    grant_key: grantKey,
    owner_id: ownerId,
    delta_cr: delta,
    reason: String(reason || ""),
    created_at: ts
  });
  if (delta > 0) {
    w.credits_balance += delta;
    w.lifetime_earned += delta;
  } else {
    w.credits_balance = Math.max(0, w.credits_balance + delta);
    w.lifetime_spent += Math.abs(delta);
  }
  return true;
}

export async function syncEarnedCreditsFromProfile(db, ownerId, metrics = {}) {
  if (!ownerId) return { wallet: emptyWallet(""), newly_granted: 0 };
  let w = await ensureWalletRow(db, ownerId);
  let newlyGranted = 0;

  // 1. One-time Season 1 Starter Welcome Bonus (+100 cR)
  if (await grantCreditsIdempotent(db, ownerId, `${ownerId}|welcome_s1`, STARTER_BONUS_CR, "Season 1 Welcome Bonus")) {
    newlyGranted += STARTER_BONUS_CR;
  }

  w = await ensureWalletRow(db, ownerId);
  const chalCur = Math.max(0, Math.floor(Number(metrics.total_challenges || 0)));
  const rankCur = Math.max(0, Math.floor(Number(metrics.mcc_rank_steps || 0)));
  const gsStepsCur = Math.max(0, Math.floor(Number(metrics.combined_gamerscore || 0) / 50));
  const matchesCur = Math.max(0, Math.floor(Number(metrics.total_matches || 0)));

  const dChal = Math.max(0, chalCur - Number(w.chal_paid || 0));
  const dRank = Math.max(0, rankCur - Number(w.rank_paid || 0));
  const dGs = Math.max(0, gsStepsCur - Number(w.gs_steps_paid || 0));
  const todayUtc = new Date().toISOString().slice(0, 10);
  const isFirstCareerMatchSync = (Number(w.matches_paid || 0) === 0);
  let dMatch = Math.max(0, matchesCur - Number(w.matches_paid || 0));
  let curDayCount = (w.daily_match_day === todayUtc) ? Number(w.daily_match_count || 0) : 0;
  if (!isFirstCareerMatchSync) {
    const remainingCap = Math.max(0, DAILY_MATCH_DRIP_CAP - curDayCount);
    dMatch = Math.min(dMatch, remainingCap);
  }

  if (dChal > 0) {
    const cr = dChal * CR_PER_CHALLENGE;
    const key = `${ownerId}|chal|${Number(w.chal_paid || 0)}->${chalCur}`;
    if (await grantCreditsIdempotent(db, ownerId, key, cr, `Challenges Completed (+${dChal})`)) {
      newlyGranted += cr;
    }
  }
  if (dRank > 0) {
    const cr = dRank * CR_PER_RANK_UP;
    const key = `${ownerId}|rank|${Number(w.rank_paid || 0)}->${rankCur}`;
    if (await grantCreditsIdempotent(db, ownerId, key, cr, `MCC Rank Promotion (+${dRank})`)) {
      newlyGranted += cr;
    }
  }
  if (dGs > 0) {
    const cr = dGs * CR_PER_50_GS;
    const key = `${ownerId}|gs50|${Number(w.gs_steps_paid || 0)}->${gsStepsCur}`;
    if (await grantCreditsIdempotent(db, ownerId, key, cr, `Suite Gamerscore Milestone (+${dGs * 50}G)`)) {
      newlyGranted += cr;
    }
  }
  if (dMatch > 0) {
    const cr = dMatch * CR_PER_MATCH;
    const newPaidMatches = Number(w.matches_paid || 0) + dMatch;
    const key = `${ownerId}|match|${Number(w.matches_paid || 0)}->${newPaidMatches}`;
    if (await grantCreditsIdempotent(db, ownerId, key, cr, `Matches Completed (+${dMatch})`)) {
      newlyGranted += cr;
    }
    curDayCount = isFirstCareerMatchSync ? curDayCount : (curDayCount + dMatch);
  }

  const nextChalPaid = Math.max(Number(w.chal_paid || 0), chalCur);
  const nextRankPaid = Math.max(Number(w.rank_paid || 0), rankCur);
  const nextGsPaid = Math.max(Number(w.gs_steps_paid || 0), gsStepsCur);
  const nextMatchPaid = Math.max(Number(w.matches_paid || 0), isFirstCareerMatchSync ? matchesCur : (Number(w.matches_paid || 0) + dMatch));

  if (
    nextChalPaid !== Number(w.chal_paid || 0) ||
    nextRankPaid !== Number(w.rank_paid || 0) ||
    nextGsPaid !== Number(w.gs_steps_paid || 0) ||
    nextMatchPaid !== Number(w.matches_paid || 0)
  ) {
    if (db) {
      await db
        .prepare(
          `UPDATE user_wallets
           SET chal_paid = ?1, rank_paid = ?2, gs_steps_paid = ?3, matches_paid = ?4,
               daily_match_day = ?5, daily_match_count = ?6, updated_at = datetime('now')
           WHERE owner_id = ?7`
        )
        .bind(nextChalPaid, nextRankPaid, nextGsPaid, nextMatchPaid, todayUtc, curDayCount, ownerId)
        .run();
    } else {
      w.chal_paid = nextChalPaid;
      w.rank_paid = nextRankPaid;
      w.gs_steps_paid = nextGsPaid;
      w.matches_paid = nextMatchPaid;
      w.daily_match_day = todayUtc;
      w.daily_match_count = curDayCount;
    }
  }

  const finalWallet = await ensureWalletRow(db, ownerId);
  return { wallet: finalWallet, newly_granted: newlyGranted };
}

export async function getUnlocksAndLedger(db, ownerId) {
  if (!ownerId) return { unlocked_ids: [], unlocked_np_ids: [], unlocked_emblem_ids: [], unlocked_visor_ids: [], unlocked_fx_ids: [], unlocked_wskin_ids: [], unlocked_askin_ids: [], recent_ledger: [] };
  if (db) {
    await ensureSeasonsSchema(db);
    const { results: uRows } = await db
      .prepare("SELECT item_id FROM user_unlocks WHERE owner_id = ?1 ORDER BY unlocked_at ASC")
      .bind(ownerId)
      .all();
    const { results: lRows } = await db
      .prepare("SELECT delta_cr, reason, created_at FROM credit_ledger WHERE owner_id = ?1 ORDER BY created_at DESC LIMIT 20")
      .bind(ownerId)
      .all();
    const unlockedIds = (uRows || []).map((r) => String(r.item_id));
    const npIds = [];
    const emblemIds = [];
    const visorIds = [];
    const fxIds = [];
    const wskinIds = [];
    const askinIds = [];
    for (const id of unlockedIds) {
      const it = SEASON_ITEMS_BY_ID.get(id);
      if (!it) continue;
      if (it.np_id != null) npIds.push(it.np_id);
      if (it.emblem_id != null) emblemIds.push(it.emblem_id);
      if (it.visor_id != null) visorIds.push(it.visor_id);
      if (it.fx_id != null) fxIds.push(it.fx_id);
      if (it.wskin_id != null) wskinIds.push(it.wskin_id);
      if (it.askin_id != null) askinIds.push(it.askin_id);
    }
    return { unlocked_ids: unlockedIds, unlocked_np_ids: npIds, unlocked_emblem_ids: emblemIds, unlocked_visor_ids: visorIds, unlocked_fx_ids: fxIds, unlocked_wskin_ids: wskinIds, unlocked_askin_ids: askinIds, recent_ledger: lRows || [] };
  }

  const unlockedIds = [];
  const npIds = [];
  const emblemIds = [];
  const visorIds = [];
  const fxIds = [];
  const wskinIds = [];
  const askinIds = [];
  for (const row of MEM_STORE.seasonsUnlocks.values()) {
    if (row.owner_id === ownerId) {
      unlockedIds.push(row.item_id);
      const it = SEASON_ITEMS_BY_ID.get(row.item_id);
      if (!it) continue;
      if (it.np_id != null) npIds.push(it.np_id);
      if (it.emblem_id != null) emblemIds.push(it.emblem_id);
      if (it.visor_id != null) visorIds.push(it.visor_id);
      if (it.fx_id != null) fxIds.push(it.fx_id);
      if (it.wskin_id != null) wskinIds.push(it.wskin_id);
      if (it.askin_id != null) askinIds.push(it.askin_id);
    }
  }
  const ledger = Array.from(MEM_STORE.seasonsLedger.values())
    .filter((r) => r.owner_id === ownerId)
    .sort((a, b) => b.created_at - a.created_at)
    .slice(0, 20);
  return { unlocked_ids: unlockedIds, unlocked_np_ids: npIds, unlocked_emblem_ids: emblemIds, unlocked_visor_ids: visorIds, unlocked_fx_ids: fxIds, unlocked_wskin_ids: wskinIds, unlocked_askin_ids: askinIds, recent_ledger: ledger };
}

export async function unlockSeasonItem(db, ownerId, item) {
  if (!ownerId || !item) return { ok: false, status: 400, error: "Invalid season item." };
  const w = await ensureWalletRow(db, ownerId);

  if (db) {
    const existing = await db
      .prepare("SELECT item_id FROM user_unlocks WHERE owner_id = ?1 AND item_id = ?2")
      .bind(ownerId, item.item_id)
      .first();
    if (existing) {
      return { ok: true, already_unlocked: true, wallet: w };
    }
    const cost = Math.max(0, Math.floor(Number(item.cost_cr || 0)));
    if (Number(w.credits_balance || 0) < cost) {
      return {
        ok: false,
        status: 400,
        error: `Insufficient credits (need ${cost} cR, have ${Number(w.credits_balance || 0)} cR).`,
        wallet: w
      };
    }
    const ts = nowSec();
    const upd = await db
      .prepare(
        `UPDATE user_wallets
         SET credits_balance = credits_balance - ?1,
             lifetime_spent = lifetime_spent + ?1,
             updated_at = datetime('now')
         WHERE owner_id = ?2
           AND credits_balance >= ?1
           AND NOT EXISTS (SELECT 1 FROM user_unlocks WHERE owner_id = ?2 AND item_id = ?3)`
      )
      .bind(cost, ownerId, item.item_id)
      .run();
    if (Number((upd && upd.meta && upd.meta.changes) || 0) === 0) {
      const existingRace = await db
        .prepare("SELECT item_id FROM user_unlocks WHERE owner_id = ?1 AND item_id = ?2")
        .bind(ownerId, item.item_id)
        .first();
      const fresh = await ensureWalletRow(db, ownerId);
      if (existingRace) {
        return { ok: true, already_unlocked: true, wallet: fresh };
      }
      return { ok: false, status: 400, error: "Insufficient credits.", wallet: fresh };
    }
    await db
      .prepare("INSERT OR IGNORE INTO user_unlocks (owner_id, item_id, season_num, cost_paid, unlocked_at) VALUES (?1, ?2, ?3, ?4, ?5)")
      .bind(ownerId, item.item_id, item.season, cost, ts)
      .run();
    await db
      .prepare("INSERT OR IGNORE INTO credit_ledger (grant_key, owner_id, delta_cr, reason, created_at) VALUES (?1, ?2, ?3, ?4, ?5)")
      .bind(`${ownerId}|unlock|${item.item_id}`, ownerId, -cost, `Unlocked ${item.name}`, ts)
      .run();
    const nextW = await ensureWalletRow(db, ownerId);
    return { ok: true, already_unlocked: false, wallet: nextW };
  }

  const uKey = `${ownerId}|${item.item_id}`;
  if (MEM_STORE.seasonsUnlocks.has(uKey)) {
    return { ok: true, already_unlocked: true, wallet: w };
  }
  const cost = Math.max(0, Math.floor(Number(item.cost_cr || 0)));
  if (w.credits_balance < cost) {
    return {
      ok: false,
      status: 400,
      error: `Insufficient credits (need ${cost} cR, have ${w.credits_balance} cR).`,
      wallet: w
    };
  }
  const ts = nowSec();
  w.credits_balance -= cost;
  w.lifetime_spent += cost;
  MEM_STORE.seasonsUnlocks.set(uKey, {
    owner_id: ownerId,
    item_id: item.item_id,
    season_num: item.season,
    cost_paid: cost,
    unlocked_at: ts
  });
  MEM_STORE.seasonsLedger.set(`${ownerId}|unlock|${item.item_id}`, {
    grant_key: `${ownerId}|unlock|${item.item_id}`,
    owner_id: ownerId,
    delta_cr: -cost,
    reason: `Unlocked ${item.name}`,
    created_at: ts
  });
  return { ok: true, already_unlocked: false, wallet: w };
}

export async function mergeDeviceWalletIntoAccount(db, deviceId, userId) {
  const pid = String(deviceId || "").trim().toUpperCase();
  if (!pid || !userId) return;
  const fromOwner = `pid:${pid}`;
  const toOwner = `acct:${userId}`;
  const mergeKey = `${toOwner}|merge|${fromOwner}`;

  if (db) {
    await ensureSeasonsSchema(db);
    const already = await db.prepare("SELECT grant_key FROM credit_ledger WHERE grant_key = ?1").bind(mergeKey).first();
    if (already) return;
    const srcW = await db.prepare("SELECT * FROM user_wallets WHERE owner_id = ?1").bind(fromOwner).first();
    await ensureWalletRow(db, toOwner);
    if (srcW) {
      await db
        .prepare(
          `UPDATE user_wallets
           SET credits_balance = credits_balance + ?1,
               lifetime_earned = lifetime_earned + ?2,
               lifetime_spent = lifetime_spent + ?3,
               chal_paid = MAX(chal_paid, ?4),
               rank_paid = MAX(rank_paid, ?5),
               gs_steps_paid = MAX(gs_steps_paid, ?6),
               matches_paid = MAX(matches_paid, ?7),
               updated_at = datetime('now')
           WHERE owner_id = ?8`
        )
        .bind(
          Number(srcW.credits_balance || 0),
          Number(srcW.lifetime_earned || 0),
          Number(srcW.lifetime_spent || 0),
          Number(srcW.chal_paid || 0),
          Number(srcW.rank_paid || 0),
          Number(srcW.gs_steps_paid || 0),
          Number(srcW.matches_paid || 0),
          toOwner
        )
        .run();
      await db.prepare("UPDATE user_wallets SET credits_balance = 0 WHERE owner_id = ?1").bind(fromOwner).run();
      if (Number(srcW.lifetime_earned || 0) > 0) {
        await db
          .prepare("INSERT OR IGNORE INTO credit_ledger (grant_key, owner_id, delta_cr, reason, created_at) VALUES (?1, ?2, 0, ?3, ?4)")
          .bind(`${toOwner}|welcome_s1`, toOwner, "Welcome carried from linked PC", nowSec())
          .run();
      }
    }
    const { results: srcUnlocks } = await db
      .prepare("SELECT item_id, season_num, cost_paid, unlocked_at FROM user_unlocks WHERE owner_id = ?1")
      .bind(fromOwner)
      .all();
    for (const u of srcUnlocks || []) {
      await db
        .prepare("INSERT OR IGNORE INTO user_unlocks (owner_id, item_id, season_num, cost_paid, unlocked_at) VALUES (?1, ?2, ?3, ?4, ?5)")
        .bind(toOwner, u.item_id, u.season_num, u.cost_paid, u.unlocked_at)
        .run();
    }
    await db
      .prepare("INSERT OR IGNORE INTO credit_ledger (grant_key, owner_id, delta_cr, reason, created_at) VALUES (?1, ?2, ?3, ?4, ?5)")
      .bind(mergeKey, toOwner, Number((srcW && srcW.credits_balance) || 0), `Linked PC ${pid} balance`, nowSec())
      .run();
    return;
  }

  if (MEM_STORE.seasonsLedger.has(mergeKey)) return;
  const dstW = await ensureWalletRow(db, toOwner);
  const srcW = MEM_STORE.seasonsWallets.get(fromOwner);
  if (srcW) {
    dstW.credits_balance += srcW.credits_balance;
    dstW.lifetime_earned += srcW.lifetime_earned;
    dstW.lifetime_spent += srcW.lifetime_spent;
    dstW.chal_paid = Math.max(dstW.chal_paid, srcW.chal_paid);
    dstW.rank_paid = Math.max(dstW.rank_paid, srcW.rank_paid);
    dstW.gs_steps_paid = Math.max(dstW.gs_steps_paid, srcW.gs_steps_paid);
    dstW.matches_paid = Math.max(dstW.matches_paid, srcW.matches_paid);
    if (srcW.lifetime_earned > 0 && !MEM_STORE.seasonsLedger.has(`${toOwner}|welcome_s1`)) {
      MEM_STORE.seasonsLedger.set(`${toOwner}|welcome_s1`, {
        grant_key: `${toOwner}|welcome_s1`,
        owner_id: toOwner,
        delta_cr: 0,
        reason: "Welcome carried from linked PC",
        created_at: nowSec()
      });
    }
    srcW.credits_balance = 0;
  }
  for (const row of Array.from(MEM_STORE.seasonsUnlocks.values())) {
    if (row.owner_id === fromOwner) {
      const k = `${toOwner}|${row.item_id}`;
      if (!MEM_STORE.seasonsUnlocks.has(k)) {
        MEM_STORE.seasonsUnlocks.set(k, { ...row, owner_id: toOwner });
      }
    }
  }
  MEM_STORE.seasonsLedger.set(mergeKey, {
    grant_key: mergeKey,
    owner_id: toOwner,
    delta_cr: 0,
    reason: `Linked PC ${pid}`,
    created_at: nowSec()
  });
}

export async function buildSignedReceipt(env, ownerId, wallet, unlockedIds) {
  const issuedAt = nowSec();
  const sortedIds = [...(unlockedIds || [])].sort();
  const bal = Number((wallet && wallet.credits_balance) || 0);
  const canonical = `${ownerId}|${bal}|${sortedIds.join(",")}|${issuedAt}`;
  const secret = env && env.RECEIPT_SECRET;
  if (!secret) return null;
  const sig = await hmacSha256Hex(secret, canonical);
  return {
    owner_id: ownerId,
    credits_balance: bal,
    unlocked_ids: sortedIds,
    issued_at: issuedAt,
    sig
  };
}
