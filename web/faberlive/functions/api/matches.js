/**
 * Cloudflare Pages Function — /api/matches (FaberOnline v5.15.0)
 * Structured cross-game PGCR & Firefight match history for Halo 3 (faberh3),
 * Halo 3: ODST (faberodst), and FaberCE (faberce).
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  ensureSecuritySchema,
  resolveAccountByToken,
  verifyGameClientRequest,
  normalizeGameId,
  FIRST_PARTY_GAME_IDS,
  recomputeAchievementsForGame,
  computeVidmasterReconStatus,
  mergeGameStatsMonotonic
} from "../_lib/security.js";

const MEM_MATCHES = [];

function safeJson(str, fallback) {
  try {
    return str ? JSON.parse(str) : fallback;
  } catch (_) {
    return fallback;
  }
}

async function ensureMatchesSchema(db) {
  if (!db) return;
  try {
    await db.prepare(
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
    ).run();
    await db.prepare(
      "CREATE INDEX IF NOT EXISTS idx_match_history_player ON match_history(player_id, game_id, created_at DESC)"
    ).run();
  } catch (_) {}
}

function getBearerToken(request) {
  const auth = request.headers.get("Authorization") || "";
  if (auth.toLowerCase().startsWith("bearer ")) return auth.slice(7).trim();
  return "";
}

async function loadTwoGameProfiles(db, playerId) {
  const out = { faberh3: { stats: {}, achievements: {} }, faberodst: { stats: {}, achievements: {} } };
  const pid = String(playerId || "").trim().toUpperCase();
  if (!pid) return out;
  if (db) {
    try {
      const res = await db.prepare(
        "SELECT game_id, stats_json, unlocked_json, gamerscore FROM game_profiles WHERE player_id = ?1 AND game_id IN ('faberh3','faberodst')"
      ).bind(pid).all();
      for (const r of res.results || []) {
        const g = normalizeGameId(r.game_id);
        if (out[g]) {
          out[g] = {
            stats: safeJson(r.stats_json, {}),
            achievements: safeJson(r.unlocked_json, {}),
            gamerscore: Number(r.gamerscore || 0)
          };
        }
      }
      return out;
    } catch (_) {}
  }
  for (const g of ["faberh3", "faberodst"]) {
    const m = MEM_STORE.gameProfiles.get(`${pid}|${g}`);
    if (m) {
      out[g] = { stats: safeJson(m.stats_json, {}), achievements: safeJson(m.unlocked_json, {}), gamerscore: Number(m.gamerscore || 0) };
    }
  }
  return out;
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  await ensureSecuritySchema(db);
  await ensureMatchesSchema(db);

  const url = new URL(request.url);
  const playerId = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
  const rawGame = String(url.searchParams.get("game") || "").trim().toLowerCase();
  const gameId = (rawGame && rawGame !== "all") ? normalizeGameId(rawGame) : "";
  const limit = Math.max(1, Math.min(50, Number(url.searchParams.get("limit") || 25)));

  const token = getBearerToken(request);
  let isOwner = false;
  if (token && playerId) {
    const acc = await resolveAccountByToken(env, token);
    if (acc) {
      isOwner =
        playerId === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === playerId);
    }
  }

  let rows = [];
  if (db) {
    let sql = `SELECT match_id, player_id, game_id, mode, map_name, gametype, difficulty,
                      won, score, kills, deaths, assists, headshots, best_spree, duration_sec,
                      sets_completed, waves_completed, skulls_mask, par_met,
                      medals_json, weapons_json, players_json, created_at
               FROM match_history`;
    const where = [];
    const args = [];
    if (playerId) { where.push(`player_id = ?${args.length + 1}`); args.push(playerId); }
    if (gameId) { where.push(`game_id = ?${args.length + 1}`); args.push(gameId); }
    if (where.length) sql += ` WHERE ${where.join(" AND ")}`;
    sql += ` ORDER BY created_at DESC, id DESC LIMIT ?${args.length + 1}`;
    args.push(limit);
    try {
      const res = await db.prepare(sql).bind(...args).all();
      rows = res.results || [];
    } catch (_) {
      rows = [];
    }
  } else {
    rows = MEM_MATCHES.filter((r) => {
      if (playerId && r.player_id !== playerId) return false;
      if (gameId && r.game_id !== gameId) return false;
      return true;
    }).slice(0, limit);
  }

  const matches = rows.map((r) => {
    const out = {
      match_id: r.match_id,
      player_id: r.player_id,
      game_id: r.game_id,
      mode: r.mode,
      map_name: r.map_name,
      gametype: r.gametype,
      difficulty: r.difficulty || "",
      won: Boolean(r.won),
      score: Number(r.score || 0),
      assists: Number(r.assists || 0),
      headshots: Number(r.headshots || 0),
      best_spree: Number(r.best_spree || 0),
      duration_sec: Number(r.duration_sec || 0),
      sets_completed: Number(r.sets_completed || 0),
      waves_completed: Number(r.waves_completed || 0),
      skulls_mask: Number(r.skulls_mask || 0),
      par_met: Boolean(r.par_met),
      medals: safeJson(r.medals_json, {}),
      weapons: safeJson(r.weapons_json, {}),
      players: safeJson(r.players_json, []),
      created_at: r.created_at
    };
    if (isOwner) {
      out.kills = Number(r.kills || 0);
      out.deaths = Number(r.deaths || 0);
    }
    return out;
  });

  return jsonResponse({ ok: true, player_id: playerId || null, game_id: gameId || "all", matches });
}

export async function onRequestPost({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  await ensureSecuritySchema(db);
  await ensureMatchesSchema(db);

  const rawBody = await request.text();
  let body = {};
  try {
    body = JSON.parse(rawBody || "{}");
  } catch (_) {
    return jsonResponse({ ok: false, error: "Invalid JSON body." }, 400);
  }

  const pid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
  if (!pid) return jsonResponse({ ok: false, error: "player_id is required." }, 400);

  const token = getBearerToken(request);
  let authorized = false;
  if (token) {
    const acc = await resolveAccountByToken(env, token);
    if (acc && (pid === String(acc.user_id || "").toUpperCase() ||
      (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid))) {
      authorized = true;
    }
  }
  if (!authorized) {
    const sig = await verifyGameClientRequest(request, env, "/api/matches", rawBody, pid);
    if (!sig.ok || sig.mode === "legacy") {
      return jsonResponse({ ok: false, error: sig.error || "Signed game client or Bearer session required." }, sig.status || 401);
    }
  }

  const gameId = normalizeGameId(body.game_id || "faberh3");
  if (!FIRST_PARTY_GAME_IDS.includes(gameId)) {
    return jsonResponse({ ok: false, error: `Unsupported game_id: ${body.game_id}` }, 400);
  }

  const matchId = String(body.match_id || "").trim().slice(0, 96);
  if (!matchId) return jsonResponse({ ok: false, error: "match_id is required." }, 400);

  const mode = String(body.mode || "multiplayer").trim().toLowerCase().slice(0, 24);
  const mapName = String(body.map_name || "Unknown").trim().slice(0, 64);
  const gametype = String(body.gametype || "Slayer").trim().slice(0, 48);
  const difficulty = String(body.difficulty || "").trim().slice(0, 24);
  const won = body.won ? 1 : 0;
  const score = Math.max(0, Math.min(50000000, Math.floor(Number(body.score || 0))));
  const kills = Math.max(0, Math.min(20000, Math.floor(Number(body.kills || 0))));
  const deaths = Math.max(0, Math.min(20000, Math.floor(Number(body.deaths || 0))));
  const assists = Math.max(0, Math.min(20000, Math.floor(Number(body.assists || 0))));
  const headshots = Math.max(0, Math.min(20000, Math.floor(Number(body.headshots || 0))));
  const bestSpree = Math.max(0, Math.min(1000, Math.floor(Number(body.best_spree || 0))));
  const durationSec = Math.max(0, Math.min(86400, Math.floor(Number(body.duration_sec || 0))));
  const setsCompleted = Math.max(0, Math.min(100, Math.floor(Number(body.sets_completed || 0))));
  const wavesCompleted = Math.max(0, Math.min(2500, Math.floor(Number(body.waves_completed || 0))));
  const skullsMask = Math.max(0, Math.floor(Number(body.skulls_mask || 0)));
  const parMet = body.par_met ? 1 : 0;
  const medalsObj = (body.medals && typeof body.medals === "object" && !Array.isArray(body.medals)) ? body.medals : {};
  const weaponsObj = (body.weapons && typeof body.weapons === "object" && !Array.isArray(body.weapons)) ? body.weapons : {};
  const playersArr = Array.isArray(body.players) ? body.players.slice(0, 16) : [];
  const createdAt = new Date().toISOString();

  let inserted = false;
  if (db) {
    try {
      const ins = await db.prepare(
        `INSERT OR IGNORE INTO match_history
          (match_id, player_id, game_id, mode, map_name, gametype, difficulty, won, score,
           kills, deaths, assists, headshots, best_spree, duration_sec, sets_completed,
           waves_completed, skulls_mask, par_met, medals_json, weapons_json, players_json, created_at)
         VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13,?14,?15,?16,?17,?18,?19,?20,?21,?22,?23)`
      ).bind(
        matchId, pid, gameId, mode, mapName, gametype, difficulty, won, score,
        kills, deaths, assists, headshots, bestSpree, durationSec, setsCompleted,
        wavesCompleted, skullsMask, parMet, JSON.stringify(medalsObj),
        JSON.stringify(weaponsObj), JSON.stringify(playersArr), createdAt
      ).run();
      inserted = Boolean(ins && ins.meta && ins.meta.changes > 0);
    } catch (_) {
      inserted = false;
    }
  } else {
    const dup = MEM_MATCHES.some((m) => m.match_id === matchId && m.player_id === pid && m.game_id === gameId);
    if (!dup) {
      MEM_MATCHES.unshift({
        match_id: matchId, player_id: pid, game_id: gameId, mode, map_name: mapName,
        gametype, difficulty, won, score, kills, deaths, assists, headshots,
        best_spree: bestSpree, duration_sec: durationSec, sets_completed: setsCompleted,
        waves_completed: wavesCompleted, skulls_mask: skullsMask, par_met: parMet,
        medals_json: JSON.stringify(medalsObj), weapons_json: JSON.stringify(weaponsObj),
        players_json: JSON.stringify(playersArr), created_at: createdAt
      });
      inserted = true;
    }
  }

  let crAwarded = 0;
  if (inserted) {
    crAwarded = 25 + (won ? 20 : 0) + (parMet ? 20 : 0) + (setsCompleted >= 4 ? 10 : 0);
    if (crAwarded > 75) crAwarded = 75;

    // Update aggregate game_profiles counters + Vidmaster auto-checks
    const two = await loadTwoGameProfiles(db, pid);
    const prev = two[gameId] || { stats: {}, achievements: {}, gamerscore: 0 };
    const nextStats = mergeGameStatsMonotonic(prev.stats, {});
    nextStats.total_matches = Number(nextStats.total_matches || 0) + 1;
    nextStats.total_kills = Number(nextStats.total_kills || 0) + kills;
    nextStats.total_deaths = Number(nextStats.total_deaths || 0) + deaths;
    nextStats.total_headshots = Number(nextStats.total_headshots || 0) + headshots;
    nextStats.total_duration_sec = Number(nextStats.total_duration_sec || 0) + durationSec;
    if (won) nextStats.wins = Number(nextStats.wins || 0) + 1;
    if (gameId === "faberh3") {
      nextStats.exp = Number(nextStats.exp || 0) + (won ? 2 : 1);
      if (mode === "campaign" && mapName) {
        nextStats.missions = { ...(nextStats.missions || {}) };
        nextStats.missions[mapName] = Math.max(Number(nextStats.missions[mapName] || 0), score || 1);
      }
    }
    if (gameId === "faberodst" && mode === "firefight") {
      nextStats.firefight_waves = Number(nextStats.firefight_waves || 0) + wavesCompleted;
      nextStats.firefight_sets = Number(nextStats.firefight_sets || 0) + setsCompleted;
      nextStats.firefight_scores = { ...(nextStats.firefight_scores || {}) };
      nextStats.firefight_scores[mapName] = Math.max(Number(nextStats.firefight_scores[mapName] || 0), score);
      nextStats.firefight_best_total = Object.values(nextStats.firefight_scores).reduce((s, x) => s + Number(x || 0), 0);
    }
    if (Object.keys(medalsObj).length > 0) {
      nextStats.medals = { ...(nextStats.medals || {}) };
      for (const [mk, mv] of Object.entries(medalsObj)) {
        nextStats.medals[mk] = Number(nextStats.medals[mk] || 0) + Math.max(0, Number(mv || 0));
      }
    }
    if (Object.keys(weaponsObj).length > 0) {
      nextStats.weapon_kills = { ...(nextStats.weapon_kills || {}) };
      for (const [wk, wv] of Object.entries(weaponsObj)) {
        nextStats.weapon_kills[wk] = Number(nextStats.weapon_kills[wk] || 0) + Math.max(0, Number(wv || 0));
      }
    }
    const nextAchRaw = { ...(prev.achievements || {}) };
    if (gameId === "faberh3") {
      if (Number(nextStats.exp || 0) >= 50) nextAchRaw.h3_vid_lightswitch = 1;
      if (new Date().getUTCDate() === 7 && Number(nextStats.exp || 0) >= 7) nextAchRaw.h3_vid_seven = 1;
    }
    if (gameId === "faberodst" && mode === "firefight" && score >= 200000) {
      const mLow = mapName.toLowerCase();
      if (mLow.includes("crater")) nextAchRaw.odst_ff_crater = 1;
      else if (mLow.includes("platoon")) nextAchRaw.odst_ff_lost = 1;
      else if (mLow.includes("rally")) nextAchRaw.odst_ff_rally = 1;
      else if (mLow.includes("security")) nextAchRaw.odst_ff_security = 1;
      else if (mLow.includes("alpha")) nextAchRaw.odst_ff_alpha = 1;
      else if (mLow.includes("windward")) nextAchRaw.odst_ff_windward = 1;
      else if (mLow.includes("chasm")) nextAchRaw.odst_ff_chasm = 1;
      else if (mLow.includes("last exit")) nextAchRaw.odst_ff_last_exit = 1;
    }
    const verified = recomputeAchievementsForGame(gameId, nextAchRaw, nextStats.native_achievements);
    const sJson = JSON.stringify(nextStats);
    const uJson = JSON.stringify(verified.achievements);
    MEM_STORE.gameProfiles.set(`${pid}|${gameId}`, {
      player_id: pid, game_id: gameId, stats_json: sJson,
      gamerscore: verified.achievement_score, unlocked_json: uJson,
      pinned_json: "[]", updated_at: createdAt
    });
    if (db) {
      await db.prepare(
        `INSERT INTO game_profiles (player_id, game_id, stats_json, gamerscore, unlocked_json, pinned_json, updated_at)
         VALUES (?1, ?2, ?3, ?4, ?5, '[]', datetime('now'))
         ON CONFLICT(player_id, game_id) DO UPDATE SET
           stats_json = excluded.stats_json,
           gamerscore = MAX(game_profiles.gamerscore, excluded.gamerscore),
           unlocked_json = excluded.unlocked_json,
           updated_at = datetime('now')`
      ).bind(pid, gameId, sJson, verified.achievement_score, uJson).run();
      try {
        await db.prepare(
          `INSERT INTO credit_ledger (owner_id, entry_key, delta, reason, created_at)
           VALUES (?1, ?2, ?3, ?4, ?5)`
        ).bind(pid, `match:${gameId}:${matchId}`, crAwarded, `${gameId} ${mode} (${mapName})`, Math.floor(Date.now() / 1000)).run();
        await db.prepare(
          `INSERT INTO user_wallets (owner_id, credits_balance, lifetime_earned, updated_at)
           VALUES (?1, ?2, ?2, ?3)
           ON CONFLICT(owner_id) DO UPDATE SET
             credits_balance = user_wallets.credits_balance + ?2,
             lifetime_earned = user_wallets.lifetime_earned + ?2,
             updated_at = ?3`
        ).bind(pid, crAwarded, Math.floor(Date.now() / 1000)).run();
      } catch (_) {}
    }
  }

  const finalTwo = await loadTwoGameProfiles(db, pid);
  const vidmasterRecon = computeVidmasterReconStatus(finalTwo);

  return jsonResponse({
    ok: true,
    match_id: matchId,
    game_id: gameId,
    inserted,
    cr_awarded: crAwarded,
    vidmaster_recon: vidmasterRecon
  });
}
