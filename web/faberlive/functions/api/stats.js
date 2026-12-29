/**
 * Cloudflare Pages Function — /api/stats (FaberCE v2.22.0)
 * Handles:
 * 1. Ed25519 + HMAC-SHA256 Signed Telemetry & 6-Digit Link Code POSTs (firefight_stats.c)
 * 2. Zero-Account Ed25519 Challenge Login, 6-Digit Code Login, PBKDF2 Accounts & Device Linking
 * 3. Server-Side K/D & Death Privacy Filtering (public positive metrics; 3-way Firefight/Social/Ranked K/D owner-only)
 * 4. Monotonic reset_epoch Enforcement, Stats Reset, Visibility Opt-Out, and Profile Deletion
 * 5. Per-Gametype Native Objective Metrics, Custom/Modded Quarantine & Ranked Peer Attestation
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  nowSec,
  randomTokenHex,
  hashPasswordPBKDF2,
  verifyPassword,
  ensureSecuritySchema,
  loadAccountWithDevicesFromD1,
  resolveAccountByToken,
  revokeAccountSessionToken,
  createAccountSession,
  revokeSingleAccountSession,
  revokeAllAccountSessions,
  verifyGameClientRequest,
  normalizeEd25519Pubkey,
  verifyEd25519Hex,
  stripPublicCombatStats,
  recomputeAchievements,
  recomputeAchievementsForGame,
  computeVidmasterReconStatus,
  mergeGameStatsMonotonic,
  FIRST_PARTY_GAME_IDS,
  normalizeGameId,
  normalizePresenceGame,
  isExternalGameId,
  validateTelemetryPlausibility,
  checkRateLimit,
  getClientIp
} from "../_lib/security.js";
import {
  extractMetricsFromPayload,
  loadAggregateMetricsForOwner,
  mergeDeviceWalletIntoAccount,
  resolveOwnerKey,
  syncEarnedCreditsFromProfile
} from "../_lib/seasons_ledger.js";
import { computePlayerRankProfile } from "../_lib/ranks.js";

const MEMORY_CACHE = new Map(); // device_id -> raw telemetry payload
const LINK_CODES = new Map();   // 6-digit code -> { device_id, gamertag, expires_at }

const MP_GAMETYPE_KEYS = [
  "slayer", "ctf", "oddball", "koth", "race", "swat", "infection", "gun_game"
];

function sanitizeAccountPublic(acc) {
  if (!acc) return null;
  return {
    user_id: acc.user_id,
    username: acc.username,
    profile_name: acc.profile_name,
    is_admin: Number(acc.is_admin || 0),
    linked_devices: Array.isArray(acc.linked_devices) ? acc.linked_devices : [],
    created_at: acc.created_at
  };
}

async function loadAllPublicAccountsFromD1(db) {
  if (!db) return [];
  try {
    const usersRes = await db
      .prepare("SELECT user_id, username, profile_name, is_admin, created_at FROM user_accounts")
      .all();
    const devsRes = await db
      .prepare("SELECT device_id, user_id, device_label, linked_at FROM user_linked_devices")
      .all();
    const devicesByUser = new Map();
    for (const d of devsRes.results || []) {
      if (!devicesByUser.has(d.user_id)) devicesByUser.set(d.user_id, []);
      devicesByUser.get(d.user_id).push({
        device_id: String(d.device_id || "").toUpperCase(),
        device_label: d.device_label || "FaberCE PC",
        linked_at: d.linked_at
      });
    }
    return (usersRes.results || []).map((u) => ({
      user_id: u.user_id,
      username: u.username,
      profile_name: u.profile_name,
      is_admin: Number(u.is_admin || 0),
      linked_devices: devicesByUser.get(u.user_id) || [],
      created_at: u.created_at
    }));
  } catch (_) {
    return [];
  }
}

function safeJsonParse(str, fallback) {
  try {
    return str ? JSON.parse(str) : fallback;
  } catch (_) {
    return fallback;
  }
}

function normalizePresenceStatus(raw) {
  const s = String(raw || "").trim().toLowerCase();
  if (s === "away") return "away";
  if (s === "offline" || s === "invisible" || s === "appear_offline") return "offline";
  return "online";
}

async function loadGameProfilesByPlayer(db, playerIdOpt = null) {
  const byPlayer = new Map();
  const ensureSlot = (pid) => {
    const u = String(pid || "").toUpperCase();
    if (!byPlayer.has(u)) byPlayer.set(u, {});
    return byPlayer.get(u);
  };
  if (db) {
    try {
      const res = playerIdOpt
        ? await db.prepare("SELECT player_id, game_id, stats_json, gamerscore, unlocked_json, pinned_json, updated_at FROM game_profiles WHERE player_id = ?1")
            .bind(String(playerIdOpt).toUpperCase()).all()
        : await db.prepare("SELECT player_id, game_id, stats_json, gamerscore, unlocked_json, pinned_json, updated_at FROM game_profiles LIMIT 1000").all();
      for (const r of res.results || []) {
        const map = ensureSlot(r.player_id);
        const statsObj = safeJsonParse(r.stats_json, {});
        const rawAch = safeJsonParse(r.unlocked_json, {});
        const recomputed = (r.game_id === "faberodst" || r.game_id === "faberh3")
          ? recomputeAchievementsForGame(r.game_id, rawAch, statsObj.native_achievements)
          : { achievements: rawAch, achievement_score: Number(r.gamerscore || 0) };
        map[r.game_id] = {
          game_id: r.game_id,
          stats: statsObj,
          gamerscore: Math.max(Number(r.gamerscore || 0), recomputed.achievement_score),
          achievements: recomputed.achievements,
          pinned: safeJsonParse(r.pinned_json, []),
          updated_at: r.updated_at || ""
        };
      }
      return byPlayer;
    } catch (_) {}
  }
  for (const row of MEM_STORE.gameProfiles.values()) {
    const pid = String(row.player_id || "").toUpperCase();
    if (playerIdOpt && pid !== String(playerIdOpt).toUpperCase()) continue;
    const map = ensureSlot(pid);
    const statsObj = safeJsonParse(row.stats_json, {});
    const rawAch = safeJsonParse(row.unlocked_json, {});
    const recomputed = (row.game_id === "faberodst" || row.game_id === "faberh3")
      ? recomputeAchievementsForGame(row.game_id, rawAch, statsObj.native_achievements)
      : { achievements: rawAch, achievement_score: Number(row.gamerscore || 0) };
    map[row.game_id] = {
      game_id: row.game_id,
      stats: statsObj,
      gamerscore: Math.max(Number(row.gamerscore || 0), recomputed.achievement_score),
      achievements: recomputed.achievements,
      pinned: safeJsonParse(row.pinned_json, []),
      updated_at: row.updated_at || ""
    };
  }
  return byPlayer;
}

function attachMultiGameMetadata(profileOut, gameMap) {
  const gp = {};
  const map = gameMap || {};
  let combinedGs = 0;
  const crossPinned = [];

  for (const gid of FIRST_PARTY_GAME_IDS) {
    if (gid === "faberce") {
      const fgs = Number(profileOut.achievement_score || (map.faberce && map.faberce.gamerscore) || 0);
      gp.faberce = {
        game_id: "faberce",
        gamerscore: fgs,
        stats: (map.faberce && map.faberce.stats) || {
          career_xp: Number(profileOut.career_xp || 0),
          matches: Number((profileOut.career && profileOut.career.total_matches) || 0)
        },
        achievements: profileOut.achievements || {},
        updated_at: profileOut.updated_at || ""
      };
      combinedGs += fgs;
    } else if (map[gid]) {
      gp[gid] = map[gid];
      combinedGs += Number(map[gid].gamerscore || 0);
      for (const k of (Array.isArray(map[gid].pinned) ? map[gid].pinned : [])) {
        crossPinned.push({ game_id: gid, key: k });
      }
    } else {
      gp[gid] = { game_id: gid, gamerscore: 0, stats: {}, achievements: {}, updated_at: "" };
    }
  }
  profileOut.game_profiles = gp;
  profileOut.combined_gamerscore = combinedGs;
  profileOut.cross_game_pinned = crossPinned.slice(0, 8);
  const rankProfile = computePlayerRankProfile(
    {
      career_xp: Number(profileOut.career_xp || gp.faberce?.stats?.career_xp || 0),
      total_matches: Number((profileOut.career && profileOut.career.total_matches) || gp.faberce?.stats?.matches || 0),
      ranked_wins: Number((profileOut.ranked && profileOut.ranked.wins) || gp.faberh3?.stats?.wins || 0),
      h2_skill: gp.faberh2?.stats?.skill,
      h2_highest_skill: gp.faberh2?.stats?.highest_skill,
      h3_skill: gp.faberh3?.stats?.highest_skill,
      h3_exp: gp.faberh3?.stats?.exp,
      odst_ff_high_score: gp.faberodst?.stats?.ff_high_score,
      reach_cr: gp.faberhr?.stats?.cr
    },
    { games: gp }
  );
  profileOut.unified_rank = rankProfile.unified_rank;
  profileOut.per_game_ranks = rankProfile.per_game_ranks;
  profileOut.legacy_ribbon = rankProfile.legacy_ribbon;
  return profileOut;
}

async function upsertGameProfileRow(db, playerId, gameId, statsObj, gamerscore, unlockedObj, pinnedArr) {
  const pid = String(playerId || "").toUpperCase();
  const gid = normalizeGameId(gameId);
  const sJson = JSON.stringify(statsObj || {});
  const uJson = JSON.stringify(unlockedObj || {});
  const pJson = JSON.stringify(Array.isArray(pinnedArr) ? pinnedArr.slice(0, 4) : []);
  const nowIso = new Date().toISOString();
  const rowObj = {
    player_id: pid,
    game_id: gid,
    stats_json: sJson,
    gamerscore: Number(gamerscore || 0),
    unlocked_json: uJson,
    pinned_json: pJson,
    updated_at: nowIso
  };
  MEM_STORE.gameProfiles.set(`${pid}|${gid}`, rowObj);
  if (db) {
    await db.prepare(
      `INSERT INTO game_profiles (player_id, game_id, stats_json, gamerscore, unlocked_json, pinned_json, updated_at)
       VALUES (?1, ?2, ?3, ?4, ?5, ?6, datetime('now'))
       ON CONFLICT(player_id, game_id) DO UPDATE SET
         stats_json = excluded.stats_json,
         gamerscore = MAX(game_profiles.gamerscore, excluded.gamerscore),
         unlocked_json = excluded.unlocked_json,
         pinned_json = excluded.pinned_json,
         updated_at = datetime('now')`
    ).bind(pid, gid, sJson, Number(gamerscore || 0), uJson, pJson).run();
  }
}

async function loadPresenceMap(db) {
  const out = {};
  const t = nowSec();
  const threshold = t - 90;

  if (db) {
    try {
      let results = null;
      try {
        const res = await db
          .prepare(
            "SELECT player_id, gamertag, friend_code, activity, presence_status, active_game, game_detail, country_idx, emblem_json, last_seen_ts FROM social_presence ORDER BY last_seen_ts DESC LIMIT 400"
          )
          .all();
        results = res.results;
      } catch (_) {
        const res = await db
          .prepare(
            "SELECT player_id, gamertag, friend_code, activity, country_idx, emblem_json, last_seen_ts FROM social_presence ORDER BY last_seen_ts DESC LIMIT 400"
          )
          .all();
        results = res.results;
      }
      for (const r of results || []) {
        const pid = String(r.player_id || "").toUpperCase();
        if (!pid) continue;
        const lastSeen = Number(r.last_seen_ts || 0);
        const rawStatus = normalizePresenceStatus(r.presence_status);
        const isVisibleOnline = lastSeen >= threshold && rawStatus !== "offline";
        out[pid] = {
          online: isVisibleOnline ? 1 : 0,
          status: isVisibleOnline ? rawStatus : "offline",
          activity: isVisibleOnline ? String(r.activity || (rawStatus === "away" ? "Away" : "Online")) : "Offline",
          active_game: isVisibleOnline ? normalizePresenceGame(r.active_game || "faberce") : "",
          game_detail: isVisibleOnline ? String(r.game_detail || "") : "",
          friend_code: String(r.friend_code || `FBR-${pid.slice(-4)}`),
          gamertag: String(r.gamertag || "Spartan"),
          country_idx: Number(r.country_idx || 0),
          last_seen_ts: lastSeen,
          emblem: safeJsonParse(r.emblem_json, {})
        };
      }
      return out;
    } catch (_) {}
  }

  for (const [pid, r] of MEM_STORE.presence.entries()) {
    const lastSeen = Number(r.last_seen_ts || 0);
    const rawStatus = normalizePresenceStatus(r.presence_status);
    const isVisibleOnline = lastSeen >= threshold && rawStatus !== "offline";
    out[pid] = {
      online: isVisibleOnline ? 1 : 0,
      status: isVisibleOnline ? rawStatus : "offline",
      activity: isVisibleOnline ? String(r.activity || (rawStatus === "away" ? "Away" : "Online")) : "Offline",
      active_game: isVisibleOnline ? normalizePresenceGame(r.active_game || "faberce") : "",
      game_detail: isVisibleOnline ? String(r.game_detail || "") : "",
      friend_code: String(r.friend_code || `FBR-${pid.slice(-4)}`),
      gamertag: String(r.gamertag || "Spartan"),
      country_idx: Number(r.country_idx || 0),
      last_seen_ts: lastSeen,
      emblem: safeJsonParse(r.emblem_json, {})
    };
  }
  return out;
}

async function consumeSixDigitCode(env, rawCode) {
  const code = String(rawCode || "").trim();
  if (!/^\d{6}$/.test(code)) return null;

  if (LINK_CODES.has(code)) {
    const entry = LINK_CODES.get(code);
    LINK_CODES.delete(code);
    if (entry && entry.expires_at > Date.now()) {
      if (env && env.DB) {
        await env.DB.prepare(
          "UPDATE spartan_profiles SET link_code = '', link_code_expires_at = 0 WHERE player_id = ?1 AND link_code = ?2"
        )
          .bind(entry.device_id.toUpperCase(), code)
          .run();
      }
      const cached = MEMORY_CACHE.get(entry.device_id) || null;
      return {
        device_id: entry.device_id,
        payload: cached,
        gamertag: entry.gamertag || (cached && cached.gamertag) || "Spartan"
      };
    }
  }

  if (env && env.DB) {
    const row = await env.DB.prepare(
      "SELECT player_id, gamertag, payload_json FROM spartan_profiles WHERE link_code = ?1 AND link_code_expires_at > ?2"
    )
      .bind(code, nowSec())
      .first();
    if (row) {
      const resolvedId = String(row.player_id || "").toUpperCase();
      const parsedPayload = row.payload_json ? safeJsonParse(row.payload_json, null) : null;
      await env.DB.prepare(
        "UPDATE spartan_profiles SET link_code = '', link_code_expires_at = 0 WHERE player_id = ?1"
      )
        .bind(resolvedId)
        .run();
      return {
        device_id: resolvedId,
        payload: parsedPayload,
        gamertag: String(row.gamertag || (parsedPayload && parsedPayload.gamertag) || "Spartan")
      };
    }
  }

  return null;
}

function mergeGametypeStats(prevGt, nextGt) {
  const prev = (prevGt && typeof prevGt === "object") ? prevGt : {};
  const next = (nextGt && typeof nextGt === "object") ? nextGt : {};
  const out = {};
  const statFields = [
    "matches", "wins", "play_seconds", "obj_primary", "obj_secondary",
    "assists", "sprees", "score", "modified_matches", "kills", "deaths"
  ];
  for (const key of MP_GAMETYPE_KEYS) {
    const a = prev[key] || {};
    const b = next[key] || {};
    const entry = {};
    for (const f of statFields) {
      entry[f] = Math.max(0, Math.max(Number(a[f] || 0), Number(b[f] || 0)));
    }
    out[key] = entry;
  }
  return out;
}

function mergeCustomSocialStats(prevCs, nextCs) {
  const a = (prevCs && typeof prevCs === "object") ? prevCs : {};
  const b = (nextCs && typeof nextCs === "object") ? nextCs : {};
  const fields = ["matches", "wins", "play_seconds", "kills", "deaths", "assists", "score", "modified_matches"];
  const out = {};
  for (const f of fields) {
    out[f] = Math.max(0, Math.max(Number(a[f] || 0), Number(b[f] || 0)));
  }
  const tag = String(b.mode_tag || a.mode_tag || "").trim().slice(0, 48);
  if (tag) out.mode_tag = tag;
  return out;
}

async function authorizeOwnerAction(request, env, rawBody, playerId, bearerToken) {
  const pidUpper = String(playerId || "").trim().toUpperCase();
  if (bearerToken) {
    const acc = await resolveAccountByToken(env, bearerToken);
    if (!acc) return { ok: false, status: 401, error: "Invalid session token." };
    const owns =
      pidUpper === String(acc.user_id || "").toUpperCase() ||
      (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pidUpper);
    if (!owns) return { ok: false, status: 403, error: "Session token does not own this Spartan profile." };
    return { ok: true, via: "bearer", account: acc };
  }
  const sigRes = await verifyGameClientRequest(request, env, "/api/stats", rawBody, pidUpper);
  if (!sigRes.ok || sigRes.mode === "legacy") {
    return {
      ok: false,
      status: 401,
      error: sigRes.error || "Owner session or Ed25519/HMAC client signature required."
    };
  }
  return { ok: true, via: sigRes.mode };
}

function zeroScopedPayload(existing, scopeRaw) {
  const scope = String(scopeRaw || "all").toLowerCase();
  const base = existing ? JSON.parse(JSON.stringify(existing)) : {};
  const curCareer = { ...(base.career || {}) };
  const nextEpoch = Math.max(0, Number(base.reset_epoch || curCareer.reset_epoch || 0)) + 1;

  const recomputeTotals = (c) => {
    c.total_matches = Number(c.ff_matches || 0) + Number(c.mp_matches || 0) + Number(c.ranked_matches || 0);
    c.total_kills = Number(c.ff_kills || 0) + Number(c.mp_kills || 0) + Number(c.ranked_kills || 0);
    c.total_deaths = Number(c.ff_deaths || 0) + Number(c.mp_deaths || 0) + Number(c.ranked_deaths || 0);
    c.total_assists = Number(c.ff_assists || 0) + Number(c.mp_assists || 0) + Number(c.ranked_assists || 0);
    c.total_seconds = Number(c.ff_seconds || 0) + Number(c.mp_seconds || 0) + Number(c.ranked_seconds || 0);
    c.total_score = Number(c.ff_score || 0) + Number(c.mp_score || 0);
  };

  if (scope === "social") {
    curCareer.mp_matches = 0;
    curCareer.mp_kills = 0;
    curCareer.mp_deaths = 0;
    curCareer.mp_assists = 0;
    curCareer.mp_score = 0;
    curCareer.mp_seconds = 0;
    base.gametypes = {};
    if (Array.isArray(base.recent_matches)) {
      base.recent_matches = base.recent_matches.filter((m) => String((m && m.mode) || "") !== "Social MP");
    }
    recomputeTotals(curCareer);
  } else if (scope === "ranked") {
    curCareer.ranked_matches = 0;
    curCareer.ranked_kills = 0;
    curCareer.ranked_deaths = 0;
    curCareer.ranked_assists = 0;
    curCareer.ranked_wins = 0;
    curCareer.ranked_losses = 0;
    curCareer.ranked_draws = 0;
    curCareer.ranked_points = 0;
    curCareer.ranked_csr = 0;
    curCareer.ranked_seconds = 0;
    base.ranked_points = 0;
    base.ranked_wins = 0;
    base.ranked_losses = 0;
    base.ranked_draws = 0;
    if (Array.isArray(base.recent_matches)) {
      base.recent_matches = base.recent_matches.filter((m) => String((m && m.mode) || "") !== "Ranked MP");
    }
    recomputeTotals(curCareer);
  } else if (scope === "firefight") {
    curCareer.ff_matches = 0;
    curCareer.ff_kills = 0;
    curCareer.ff_deaths = 0;
    curCareer.ff_assists = 0;
    curCareer.ff_seconds = 0;
    curCareer.ff_score = 0;
    curCareer.total_sets_completed = 0;
    curCareer.total_waves_cleared = 0;
    curCareer.total_boss_kills = 0;
    base.score = 0;
    base.maps = [];
    if (Array.isArray(base.recent_matches)) {
      base.recent_matches = base.recent_matches.filter((m) => String((m && m.mode) || "") !== "Firefight");
    }
    recomputeTotals(curCareer);
  } else if (scope === "custom") {
    base.custom_social = { matches: 0, wins: 0, play_seconds: 0, kills: 0, deaths: 0, assists: 0, score: 0, modified_matches: 0 };
    if (Array.isArray(base.recent_matches)) {
      base.recent_matches = base.recent_matches.filter((m) => !m || (!m.modified && String(m.mode || "") !== "Custom"));
    }
  } else {
    for (const k of Object.keys(curCareer)) {
      if (k !== "weapon_kills") curCareer[k] = 0;
    }
    curCareer.weapon_kills = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    base.weapon_kills = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    base.gametypes = {};
    base.custom_social = { matches: 0, wins: 0, play_seconds: 0, kills: 0, deaths: 0, assists: 0, score: 0, modified_matches: 0 };
    base.maps = [];
    base.recent_matches = [];
    base.score = 0;
    base.kills = 0;
    base.deaths = 0;
    base.career_xp = 0;
    base.ranked_points = 0;
    base.ranked_wins = 0;
    base.ranked_losses = 0;
    base.ranked_draws = 0;
    base.camp_missions = [];
    base.medals = {};
    base.mp_medals = {};
    base.challenges = { day_id: 0, week_id: 0, total_completed: 0, daily: [], weekly: [] };
  }

  curCareer.reset_epoch = nextEpoch;
  base.career = curCareer;
  base.reset_epoch = nextEpoch;
  base.updated_at = new Date().toISOString();
  return base;
}

function mergeChallengesPayload(prevCh, nextCh) {
  const a = (prevCh && typeof prevCh === "object") ? prevCh : {};
  const b = (nextCh && typeof nextCh === "object") ? nextCh : {};
  const aDay = Number(a.day_id || 0);
  const bDay = Number(b.day_id || 0);
  const aWeek = Number(a.week_id || 0);
  const bWeek = Number(b.week_id || 0);
  const nextDaily = (Array.isArray(b.daily) && b.daily.length > 0 && bDay >= aDay)
    ? b.daily.slice(0, 16)
    : (Array.isArray(a.daily) ? a.daily.slice(0, 16) : []);
  const nextWeekly = (Array.isArray(b.weekly) && b.weekly.length > 0 && bWeek >= aWeek)
    ? b.weekly.slice(0, 16)
    : (Array.isArray(a.weekly) ? a.weekly.slice(0, 16) : []);
  return {
    day_id: Math.max(aDay, bDay),
    week_id: Math.max(aWeek, bWeek),
    total_completed: Math.max(0, Math.max(Number(a.total_completed || 0), Number(b.total_completed || 0))),
    daily: nextDaily,
    weekly: nextWeekly
  };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

import {
  getViewerSafetySets,
  maskPlayerForViewer
} from "../_lib/safety.js";

export async function onRequestGet(context) {
  const { request, env } = context;
  const url = new URL(request.url);
  const action = url.searchParams.get("action") || "";
  const playerId = url.searchParams.get("player") || url.searchParams.get("player_id");
  const gameParam = String(url.searchParams.get("game") || "all").trim().toLowerCase();
  const activeGameFilter = gameParam === "all" ? "all" : normalizeGameId(gameParam);

  try {
    if (env.DB) await ensureSecuritySchema(env.DB);

    const auth = request.headers.get("Authorization") || "";
    const bearerToken = auth.replace(/^Bearer\s+/i, "").trim();
    const callerAcc = bearerToken ? await resolveAccountByToken(env, bearerToken) : null;

    if (action === "me") {
      if (!callerAcc) {
        return jsonResponse({ ok: false, error: "Not authenticated" }, 401);
      }
      return jsonResponse({ ok: true, account: sanitizeAccountPublic(callerAcc) });
    }

    const ownedIds = new Set();
    if (callerAcc) {
      if (callerAcc.user_id) ownedIds.add(String(callerAcc.user_id).toUpperCase());
      for (const dev of callerAcc.linked_devices || []) {
        if (dev && dev.device_id) ownedIds.add(String(dev.device_id).toUpperCase());
      }
    }

    const presence = await loadPresenceMap(env.DB || null);
    const gameProfilesByPlayer = await loadGameProfilesByPlayer(env.DB || null, playerId || null);
    const viewerPid = String(
      url.searchParams.get("viewer_id") ||
      request.headers.get("X-Faber-Player") ||
      (callerAcc && (callerAcc.primary_device_id || callerAcc.user_id)) ||
      ""
    ).trim().toUpperCase();
    const viewerSafety = viewerPid
      ? await getViewerSafetySets(env.DB || null, viewerPid)
      : { myBlocks: new Set(), myVoiceMutes: new Set(), myChatMutes: new Set(), blockedByOwners: new Set() };

    if (env.DB) {
      if (playerId) {
        const pidUpper = playerId.toUpperCase();
        const row = await env.DB.prepare(
          "SELECT payload_json, visibility, reset_epoch, ed25519_pubkey FROM spartan_profiles WHERE player_id = ?1"
        )
          .bind(pidUpper)
          .first();
        if (!row) {
          return jsonResponse({ player: null, presence: presence[pidUpper] || null });
        }
        const parsed = JSON.parse(row.payload_json);
        const vis = String(parsed.visibility || row.visibility || "public").toLowerCase();
        const isOwner = ownedIds.has(pidUpper);
        if (vis === "private" && !isOwner) {
          return jsonResponse({ ok: false, error: "Profile is private.", player: null, presence: null }, 404);
        }
        parsed.visibility = vis;
        if (row.ed25519_pubkey && !parsed.ed25519_pubkey) parsed.ed25519_pubkey = row.ed25519_pubkey;
        if (row.reset_epoch !== undefined && parsed.reset_epoch === undefined) parsed.reset_epoch = Number(row.reset_epoch || 0);
        const profObj = attachMultiGameMetadata(stripPublicCombatStats(parsed, isOwner), gameProfilesByPlayer.get(pidUpper));
        const isMasked = !isOwner && viewerSafety.blockedByOwners.has(pidUpper);
        return jsonResponse({
          player: isMasked ? maskPlayerForViewer(profObj, viewerPid, viewerSafety.blockedByOwners) : profObj,
          presence: ((vis === "private" && !isOwner) || isMasked) ? null : (presence[pidUpper] || null),
          active_game_filter: activeGameFilter
        });
      }

      const { results } = await env.DB.prepare(
        "SELECT player_id, payload_json, visibility, reset_epoch, ed25519_pubkey FROM spartan_profiles ORDER BY firefight_score DESC LIMIT 200"
      ).all();
      const players = [];
      for (const r of results || []) {
        const pidUpper = String(r.player_id || "").toUpperCase();
        const p = JSON.parse(r.payload_json);
        const vis = String(p.visibility || r.visibility || "public").toLowerCase();
        const isOwner = ownedIds.has(pidUpper);
        if ((vis === "private" || vis === "unlisted") && !isOwner) continue;
        p.visibility = vis;
        if (r.ed25519_pubkey && !p.ed25519_pubkey) p.ed25519_pubkey = r.ed25519_pubkey;
        if (r.reset_epoch !== undefined && p.reset_epoch === undefined) p.reset_epoch = Number(r.reset_epoch || 0);
        const rowObj = attachMultiGameMetadata(stripPublicCombatStats(p, isOwner), gameProfilesByPlayer.get(pidUpper));
        rowObj.vidmaster_recon = computeVidmasterReconStatus(rowObj.game_profiles || {});
        const sanitizedRow = stripPublicCombatStats(rowObj, isOwner);
        players.push((!isOwner && viewerSafety.blockedByOwners.has(pidUpper))
          ? maskPlayerForViewer(sanitizedRow, viewerPid, viewerSafety.blockedByOwners)
          : sanitizedRow);
      }
      if (activeGameFilter === "faberh3") {
        players.sort((a, b) => {
          const sa = (a.game_profiles && a.game_profiles.faberh3) || {};
          const sb = (b.game_profiles && b.game_profiles.faberh3) || {};
          return (Number((sb.stats && sb.stats.exp) || 0) - Number((sa.stats && sa.stats.exp) || 0))
            || (Number(sb.gamerscore || 0) - Number(sa.gamerscore || 0))
            || (Number((sb.stats && sb.stats.wins) || 0) - Number((sa.stats && sa.stats.wins) || 0));
        });
      } else if (activeGameFilter === "faberodst") {
        players.sort((a, b) => {
          const sa = (a.game_profiles && a.game_profiles.faberodst) || {};
          const sb = (b.game_profiles && b.game_profiles.faberodst) || {};
          return (Number((sb.stats && sb.stats.firefight_best_total) || 0) - Number((sa.stats && sa.stats.firefight_best_total) || 0))
            || (Number(sb.gamerscore || 0) - Number(sa.gamerscore || 0));
        });
      }
      return jsonResponse({ players, accounts: callerAcc ? [sanitizeAccountPublic(callerAcc)] : [], presence, active_game_filter: activeGameFilter });
    }

    if (playerId) {
      const pidUpper = playerId.toUpperCase();
      const cached = MEMORY_CACHE.get(pidUpper) || null;
      if (!cached) {
        return jsonResponse({ player: null, presence: presence[pidUpper] || null });
      }
      const vis = String(cached.visibility || "public").toLowerCase();
      const isOwner = ownedIds.has(pidUpper);
      if (vis === "private" && !isOwner) {
        return jsonResponse({ ok: false, error: "Profile is private.", player: null, presence: null }, 404);
      }
      const cachedObj = attachMultiGameMetadata(stripPublicCombatStats(cached, isOwner), gameProfilesByPlayer.get(pidUpper));
      const isMasked = !isOwner && viewerSafety.blockedByOwners.has(pidUpper);
      return jsonResponse({
        player: isMasked ? maskPlayerForViewer(cachedObj, viewerPid, viewerSafety.blockedByOwners) : cachedObj,
        presence: ((vis === "private" && !isOwner) || isMasked) ? null : (presence[pidUpper] || null),
        active_game_filter: activeGameFilter
      });
    }

    const players = Array.from(MEMORY_CACHE.values())
      .filter((p) => {
        const pidUpper = String(p.player_id || "").toUpperCase();
        const vis = String(p.visibility || "public").toLowerCase();
        return ownedIds.has(pidUpper) || vis === "public";
      })
      .map((p) => {
        const pidU = String(p.player_id || "").toUpperCase();
        const isOwn = ownedIds.has(pidU);
        const obj = attachMultiGameMetadata(stripPublicCombatStats(p, isOwn), gameProfilesByPlayer.get(pidU));
        return (!isOwn && viewerSafety.blockedByOwners.has(pidU))
          ? maskPlayerForViewer(obj, viewerPid, viewerSafety.blockedByOwners)
          : obj;
      });
    return jsonResponse({ players, accounts: callerAcc ? [sanitizeAccountPublic(callerAcc)] : [], presence, active_game_filter: activeGameFilter });
  } catch (err) {
    console.error("GET /api/stats failed:", err);
    return jsonResponse({ error: "Failed to load stats.", players: [] }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    if (env.DB) await ensureSecuritySchema(env.DB);

    const rawBody = await request.text();
    let body = {};
    try {
      body = rawBody ? JSON.parse(rawBody) : {};
    } catch (_) {
      return jsonResponse({ ok: false, error: "Invalid JSON payload" }, 400);
    }

    const action = String(body.action || "").trim();
    const clientIp = getClientIp(request);
    const authHdr = request.headers.get("Authorization") || "";
    const bearerToken = authHdr.replace(/^Bearer\s+/i, "").trim() || String(body.token || "").trim();

    // Create account (PBKDF2-SHA256)
    if (action === "register") {
      const rl = await checkRateLimit(env.DB || null, `auth:reg:${clientIp}`, 5, 3600);
      if (!rl.ok) {
        return jsonResponse({ ok: false, error: "Too many registrations from this IP. Please try again later." }, 429, { "Retry-After": String(rl.retryAfter) });
      }
      const username = String(body.username || "").trim().slice(0, 32);
      const profileName = String(body.profile_name || username).trim().slice(0, 32);
      const password = String(body.password || "");
      if (username.length < 3 || password.length < 8) {
        return jsonResponse(
          { ok: false, error: "Username (3+ chars) and password (8+ chars) are required." },
          400
        );
      }
      const key = username.toLowerCase();

      if (env.DB) {
        const existing = await env.DB.prepare(
          "SELECT user_id FROM user_accounts WHERE lower(username) = ?1"
        )
          .bind(key)
          .first();
        if (existing) {
          return jsonResponse(
            { ok: false, error: "Username is already registered. Please sign in or pick another username." },
            409
          );
        }
      } else if (MEM_STORE.accountsByUser.has(key)) {
        return jsonResponse({ ok: false, error: "Username is already registered." }, 409);
      }

      const passHash = await hashPasswordPBKDF2(password);
      const token = randomTokenHex(24);
      const userId = `USR-${randomTokenHex(6).toUpperCase()}`;
      const createdAt = new Date().toISOString();

      if (env.DB) {
        await env.DB.prepare(
          `INSERT INTO user_accounts (user_id, username, profile_name, password_hash, session_token, created_at)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6)`
        )
          .bind(userId, username, profileName || username, passHash, "", createdAt)
          .run();
      }

      const acc = {
        user_id: userId,
        username,
        profile_name: profileName || username,
        password_hash: passHash,
        session_token: token,
        is_admin: 0,
        linked_devices: [],
        created_at: createdAt
      };
      MEM_STORE.accountsByUser.set(key, acc);
      await createAccountSession(env, acc, token, "register");

      return jsonResponse({ ok: true, token, account: sanitizeAccountPublic(acc) });
    }

    // Login (PBKDF2 with transparent legacy SHA-256 upgrade)
    if (action === "login") {
      const username = String(body.username || "").trim();
      const password = String(body.password || "");
      const key = username.toLowerCase();
      const rlIp = await checkRateLimit(env.DB || null, `auth:login:ip:${clientIp}`, 15, 900);
      const rlUser = await checkRateLimit(env.DB || null, `auth:login:u:${key}`, 10, 900);
      if (!rlIp.ok || !rlUser.ok) {
        const ra = Math.max(rlIp.retryAfter || 0, rlUser.retryAfter || 0, 1);
        return jsonResponse({ ok: false, error: "Too many login attempts. Please wait before trying again." }, 429, { "Retry-After": String(ra) });
      }

      let acc = null;
      let issuedToken = "";
      if (env.DB) {
        const uRow = await env.DB.prepare(
          "SELECT * FROM user_accounts WHERE lower(username) = ?1"
        )
          .bind(key)
          .first();
        if (uRow) {
          const v = await verifyPassword(key, password, uRow.password_hash);
          if (v.ok) {
            issuedToken = randomTokenHex(24);
            if (v.needsUpgrade) {
              const nextHash = await hashPasswordPBKDF2(password);
              await env.DB.prepare(
                "UPDATE user_accounts SET password_hash = ?1 WHERE user_id = ?2"
              )
                .bind(nextHash, uRow.user_id)
                .run();
              uRow.password_hash = nextHash;
            }
            acc = await loadAccountWithDevicesFromD1(env.DB, uRow);
          }
        }
      }

      if (!acc) {
        const memAcc = MEM_STORE.accountsByUser.get(key);
        if (memAcc) {
          const v = await verifyPassword(key, password, memAcc.password_hash);
          if (v.ok) {
            issuedToken = randomTokenHex(24);
            if (v.needsUpgrade) {
              memAcc.password_hash = await hashPasswordPBKDF2(password);
            }
            acc = memAcc;
          }
        }
      }

      if (!acc) {
        return jsonResponse({ ok: false, error: "Invalid username or password." }, 401);
      }

      MEM_STORE.accountsByUser.set(key, acc);
      await createAccountSession(env, acc, issuedToken, "login");
      return jsonResponse({ ok: true, token: acc.session_token, account: sanitizeAccountPublic(acc) });
    }

    if (action === "logout") {
      if (bearerToken) {
        await revokeSingleAccountSession(env, bearerToken);
      }
      return jsonResponse({ ok: true });
    }

    // Passwordless 6-digit in-game code login
    if (action === "login_with_code" || action === "login_by_code") {
      const rlCode = await checkRateLimit(env.DB || null, `auth:code:ip:${clientIp}`, 8, 900);
      if (!rlCode.ok) {
        return jsonResponse({ ok: false, error: "Too many code attempts. Please wait before trying again." }, 429, { "Retry-After": String(rlCode.retryAfter) });
      }
      const consumed = await consumeSixDigitCode(env, body.code);
      if (!consumed || !consumed.device_id) {
        return jsonResponse(
          {
            ok: false,
            error: "Invalid or expired 6-digit code. Generate a fresh code in FaberCE first."
          },
          400
        );
      }
      const devId = consumed.device_id.toUpperCase();
      const label = String(body.device_label || "FaberCE PC").trim().slice(0, 40);
      const desiredProfileName = String(body.profile_name || consumed.gamertag || "Spartan")
        .trim()
        .slice(0, 32);

      let acc = null;
      const issuedToken = randomTokenHex(24);
      if (env.DB) {
        const linkedRow = await env.DB.prepare(
          `SELECT u.* FROM user_accounts u
           JOIN user_linked_devices d ON u.user_id = d.user_id
           WHERE upper(d.device_id) = ?1
           LIMIT 1`
        )
          .bind(devId)
          .first();

        if (linkedRow) {
          acc = await loadAccountWithDevicesFromD1(env.DB, linkedRow);
        } else {
          const userId = `USR-${randomTokenHex(6).toUpperCase()}`;
          let uname = `spartan_${devId.toLowerCase().slice(0, 8)}`;
          const clash = await env.DB.prepare("SELECT user_id FROM user_accounts WHERE lower(username) = ?1")
            .bind(uname.toLowerCase())
            .first();
          if (clash) uname = `${uname}_${randomTokenHex(2)}`;
          const passHash = await hashPasswordPBKDF2(randomTokenHex(24));
          const createdAt = new Date().toISOString();

          await env.DB.prepare(
            `INSERT INTO user_accounts (user_id, username, profile_name, password_hash, session_token, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6)`
          )
            .bind(userId, uname, desiredProfileName || "Spartan", passHash, "", createdAt)
            .run();
          await env.DB.prepare(
            `INSERT INTO user_linked_devices (device_id, user_id, device_label, linked_at)
             VALUES (?1, ?2, ?3, datetime('now'))`
          )
            .bind(devId, userId, label)
            .run();

          acc = {
            user_id: userId,
            username: uname,
            profile_name: desiredProfileName || "Spartan",
            password_hash: passHash,
            session_token: issuedToken,
            is_admin: 0,
            linked_devices: [{ device_id: devId, device_label: label, linked_at: createdAt }],
            created_at: createdAt
          };
        }
      } else {
        for (const candidate of MEM_STORE.accountsByUser.values()) {
          if ((candidate.linked_devices || []).some((d) => d.device_id.toUpperCase() === devId)) {
            acc = candidate;
            break;
          }
        }
        if (!acc) {
          const userId = `USR-${randomTokenHex(6).toUpperCase()}`;
          let uname = `spartan_${devId.toLowerCase().slice(0, 8)}`;
          if (MEM_STORE.accountsByUser.has(uname)) uname = `${uname}_${randomTokenHex(2)}`;
          const passHash = await hashPasswordPBKDF2(randomTokenHex(24));
          const createdAt = new Date().toISOString();
          acc = {
            user_id: userId,
            username: uname,
            profile_name: desiredProfileName || "Spartan",
            password_hash: passHash,
            session_token: issuedToken,
            is_admin: 0,
            linked_devices: [{ device_id: devId, device_label: label, linked_at: createdAt }],
            created_at: createdAt
          };
        }
      }

      MEM_STORE.accountsByUser.set(acc.username.toLowerCase(), acc);
      await createAccountSession(env, acc, issuedToken, label || "code");

      return jsonResponse({
        ok: true,
        token: acc.session_token,
        device_id: devId,
        device_payload: consumed.payload || MEMORY_CACHE.get(devId) || null,
        account: sanitizeAccountPublic(acc)
      });
    }

    // Update profile name and propagate to social_presence
    if (action === "update_profile") {
      const newName = String(body.profile_name || "").trim().slice(0, 32);
      if (newName.length < 2) {
        return jsonResponse({ ok: false, error: "Profile name must be at least 2 characters." }, 400);
      }

      const acc = await resolveAccountByToken(env, bearerToken);
      if (!acc) {
        return jsonResponse({ ok: false, error: "Unauthorized" }, 401);
      }
      acc.profile_name = newName;

      if (env.DB) {
        await env.DB.prepare("UPDATE user_accounts SET profile_name = ?1 WHERE user_id = ?2")
          .bind(newName, acc.user_id)
          .run();
        for (const dev of acc.linked_devices || []) {
          await env.DB.prepare("UPDATE social_presence SET gamertag = ?1 WHERE upper(player_id) = ?2")
            .bind(newName, dev.device_id.toUpperCase())
            .run();
        }
      } else {
        for (const dev of acc.linked_devices || []) {
          const pr = MEM_STORE.presence.get(dev.device_id.toUpperCase());
          if (pr) pr.gamertag = newName;
        }
      }
      return jsonResponse({ ok: true, account: sanitizeAccountPublic(acc) });
    }

    // Link device with 6-digit confirmation code
    if (action === "link_device") {
      const rlLink = await checkRateLimit(env.DB || null, `auth:link:${clientIp}`, 10, 900);
      if (!rlLink.ok) {
        return jsonResponse({ ok: false, error: "Too many link attempts. Please wait before trying again." }, 429, { "Retry-After": String(rlLink.retryAfter) });
      }
      const label = String(body.device_label || "FaberCE PC").trim().slice(0, 40);
      const acc = await resolveAccountByToken(env, bearerToken);
      if (!acc) {
        return jsonResponse({ ok: false, error: "Valid account session token is required to link a device." }, 401);
      }

      const consumed = await consumeSixDigitCode(env, body.code);
      if (!consumed || !consumed.device_id) {
        return jsonResponse(
          {
            ok: false,
            error: "Invalid or expired 6-digit code. Make sure FaberCE is open and displaying the current 6-digit code."
          },
          400
        );
      }

      const resolvedDeviceId = consumed.device_id.toUpperCase();
      const resolvedPayload = consumed.payload || MEMORY_CACHE.get(resolvedDeviceId) || null;

      if (env.DB) {
        await env.DB.prepare(
          `INSERT INTO user_linked_devices (device_id, user_id, device_label, linked_at)
           VALUES (?1, ?2, ?3, datetime('now'))
           ON CONFLICT(device_id) DO UPDATE SET
             user_id = excluded.user_id,
             device_label = excluded.device_label,
             linked_at = datetime('now')`
        )
          .bind(resolvedDeviceId, acc.user_id, label)
          .run();
      }

      const exists = acc.linked_devices.some((d) => d.device_id.toUpperCase() === resolvedDeviceId);
      if (!exists) {
        acc.linked_devices.push({
          device_id: resolvedDeviceId,
          device_label: label,
          linked_at: new Date().toISOString()
        });
      }

      try {
        await mergeDeviceWalletIntoAccount(env.DB || null, resolvedDeviceId, acc.user_id);
      } catch (_) {}

      return jsonResponse({
        ok: true,
        device_id: resolvedDeviceId,
        device_payload: resolvedPayload,
        account: sanitizeAccountPublic(acc)
      });
    }

    if (action === "unlink_device") {
      const acc = await resolveAccountByToken(env, bearerToken);
      if (!acc) {
        return jsonResponse({ ok: false, error: "Valid account session token is required to unlink a device." }, 401);
      }
      const targetDev = String(body.device_id || "").trim().toUpperCase().slice(0, 64);
      if (!targetDev) {
        return jsonResponse({ ok: false, error: "Missing device_id." }, 400);
      }
      if (env.DB) {
        await env.DB.prepare("DELETE FROM user_linked_devices WHERE upper(device_id) = ?1 AND user_id = ?2")
          .bind(targetDev, acc.user_id)
          .run();
      }
      acc.linked_devices = (acc.linked_devices || []).filter((d) => String(d.device_id || "").toUpperCase() !== targetDev);
      return jsonResponse({ ok: true, unlinked_device_id: targetDev, account: sanitizeAccountPublic(acc) });
    }

    // Signed 6-digit hardware-ID code generation
    if (action === "generate_device_code") {
      const pid = String(body.device_id || body.player_id || "").trim().toUpperCase().slice(0, 64);
      if (!pid) {
        return jsonResponse({ ok: false, error: "Missing device_id / player_id." }, 400);
      }
      const verifyRes = await verifyGameClientRequest(request, env, "/api/stats", rawBody, pid);
      if (!verifyRes.ok || verifyRes.mode === "legacy") {
        return jsonResponse({ ok: false, error: verifyRes.error || "Signed device request required." }, verifyRes.status || 401);
      }
      const rlGen = await checkRateLimit(env.DB || null, `auth:gencode:${pid}`, 6, 900);
      if (!rlGen.ok) {
        return jsonResponse({ ok: false, error: "Too many device codes requested. Please wait." }, 429, { "Retry-After": String(rlGen.retryAfter) });
      }
      const randArr = new Uint32Array(1);
      crypto.getRandomValues(randArr);
      const code = String(100000 + (randArr[0] % 900000));
      const gamertag = String(body.gamertag || "Spartan").trim().slice(0, 32) || "Spartan";
      const expiresAtSec = nowSec() + 300;
      LINK_CODES.set(code, { device_id: pid, gamertag, expires_at: Date.now() + 300000 });
      let linkedUsername = "";

      if (env.DB) {
        const existingRow = await env.DB.prepare(
          "SELECT player_id FROM spartan_profiles WHERE player_id = ?1"
        ).bind(pid).first();
        if (existingRow) {
          await env.DB.prepare(
            "UPDATE spartan_profiles SET link_code = ?1, link_code_expires_at = ?2, link_code_attempts = 0 WHERE player_id = ?3"
          ).bind(code, expiresAtSec, pid).run();
        } else {
          const stubPayload = JSON.stringify({
            player_id: pid,
            gamertag,
            visibility: "public",
            career: { total_score: 0, total_kills: 0 },
            achievement_score: 0
          });
          await env.DB.prepare(
            `INSERT INTO spartan_profiles
               (player_id, gamertag, firefight_score, total_kills, achievement_score, visibility, link_code, link_code_expires_at, link_code_attempts, payload_json, updated_at)
             VALUES (?1, ?2, 0, 0, 0, 'public', ?3, ?4, 0, ?5, datetime('now'))`
          ).bind(pid, gamertag, code, expiresAtSec, stubPayload).run();
        }
        const linkedRow = await env.DB.prepare(
          `SELECT u.username FROM user_accounts u
           JOIN user_linked_devices d ON u.user_id = d.user_id
           WHERE upper(d.device_id) = ?1 LIMIT 1`
        ).bind(pid).first();
        if (linkedRow && linkedRow.username) linkedUsername = String(linkedRow.username);
      } else {
        for (const candidate of MEM_STORE.accountsByUser.values()) {
          if ((candidate.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid)) {
            linkedUsername = candidate.username;
            break;
          }
        }
      }

      return jsonResponse({
        ok: true,
        code,
        expires_in: 300,
        device_id: pid,
        linked_username: linkedUsername
      });
    }

    // Linked-device 6-digit code password reset
    if (action === "reset_password_by_code") {
      const username = String(body.username || "").trim();
      const newPassword = String(body.new_password || "");
      const codeStr = String(body.code || "").trim();
      const key = username.toLowerCase();
      const rlIp = await checkRateLimit(env.DB || null, `auth:reset:ip:${clientIp}`, 6, 900);
      const rlUser = await checkRateLimit(env.DB || null, `auth:reset:u:${key}`, 5, 900);
      if (!rlIp.ok || !rlUser.ok) {
        const ra = Math.max(rlIp.retryAfter || 0, rlUser.retryAfter || 0, 1);
        return jsonResponse({ ok: false, error: "Too many password reset attempts. Please wait." }, 429, { "Retry-After": String(ra) });
      }
      if (!username || !/^\d{6}$/.test(codeStr) || newPassword.length < 8) {
        return jsonResponse(
          { ok: false, error: "Username, 6-digit device code, and new password (8+ chars) are required." },
          400
        );
      }
      let acc = null;
      if (env.DB) {
        const uRow = await env.DB.prepare("SELECT * FROM user_accounts WHERE lower(username) = ?1").bind(key).first();
        if (uRow) acc = await loadAccountWithDevicesFromD1(env.DB, uRow);
      } else {
        acc = MEM_STORE.accountsByUser.get(key) || null;
      }
      if (!acc) {
        return jsonResponse({ ok: false, error: "Invalid username, code, or unlinked device." }, 400);
      }

      const consumed = await consumeSixDigitCode(env, codeStr);
      const devId = (consumed && consumed.device_id) ? consumed.device_id.toUpperCase() : "";
      const isLinked = Boolean(devId) && (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === devId);
      if (!consumed || !isLinked) {
        if (env.DB) {
          for (const d of acc.linked_devices || []) {
            const did = String(d.device_id || "").toUpperCase();
            if (!did) continue;
            try {
              await env.DB.prepare(
                `UPDATE spartan_profiles
                 SET link_code_attempts = COALESCE(link_code_attempts, 0) + 1,
                     link_code = CASE WHEN COALESCE(link_code_attempts, 0) + 1 >= 5 THEN '' ELSE link_code END,
                     link_code_expires_at = CASE WHEN COALESCE(link_code_attempts, 0) + 1 >= 5 THEN 0 ELSE link_code_expires_at END
                 WHERE player_id = ?1 AND link_code != ''`
              ).bind(did).run();
            } catch (_) {}
          }
        }
        return jsonResponse({ ok: false, error: "Invalid username, code, or unlinked device." }, 400);
      }

      const nextHash = await hashPasswordPBKDF2(newPassword);
      const token = randomTokenHex(24);
      await revokeAllAccountSessions(env, acc.user_id);
      if (env.DB) {
        await env.DB.prepare(
          "UPDATE user_accounts SET password_hash = ?1, session_token = '' WHERE user_id = ?2"
        ).bind(nextHash, acc.user_id).run();
      }
      acc.password_hash = nextHash;
      MEM_STORE.accountsByUser.set(key, acc);
      await createAccountSession(env, acc, token, "password_reset");

      return jsonResponse({
        ok: true,
        token,
        device_id: devId,
        account: sanitizeAccountPublic(acc)
      });
    }

    // Passwordless Ed25519 challenge-response login
    if (action === "ed25519_challenge") {
      const rlEd = await checkRateLimit(env.DB || null, `auth:ed:${clientIp}`, 20, 900);
      if (!rlEd.ok) {
        return jsonResponse({ ok: false, error: "Too many challenge requests. Please wait." }, 429, { "Retry-After": String(rlEd.retryAfter) });
      }
      const nonce = randomTokenHex(24);
      const expiresAt = nowSec() + 300;
      if (env.DB) {
        await env.DB.prepare(
          "INSERT OR REPLACE INTO ed25519_challenges (nonce, expires_at) VALUES (?1, ?2)"
        ).bind(nonce, expiresAt).run();
      } else {
        MEM_STORE.ed25519Challenges.set(nonce, { nonce, expires_at: expiresAt });
      }
      return jsonResponse({
        ok: true,
        nonce,
        challenge: `halostats-ed25519-login:${nonce}`,
        expires_at: expiresAt
      });
    }

    if (action === "ed25519_login") {
      const rlEd = await checkRateLimit(env.DB || null, `auth:ed:${clientIp}`, 20, 900);
      if (!rlEd.ok) {
        return jsonResponse({ ok: false, error: "Too many Ed25519 login attempts. Please wait." }, 429, { "Retry-After": String(rlEd.retryAfter) });
      }
      const nonce = String(body.nonce || "").trim();
      const pubNorm = normalizeEd25519Pubkey(body.pubkey);
      const sigHex = String(body.signature || "").trim();
      const label = String(body.device_label || "FaberCE Ed25519 Key").trim().slice(0, 40);
      if (!nonce || !pubNorm || !sigHex) {
        return jsonResponse({ ok: false, error: "nonce, pubkey (ed25519:<hex>), and signature are required." }, 400);
      }

      let validNonce = false;
      const now = nowSec();
      if (env.DB) {
        const cRow = await env.DB.prepare("SELECT nonce, expires_at FROM ed25519_challenges WHERE nonce = ?1")
          .bind(nonce).first();
        if (cRow && Number(cRow.expires_at || 0) >= now) {
          validNonce = true;
        }
        await env.DB.prepare("DELETE FROM ed25519_challenges WHERE nonce = ?1").bind(nonce).run();
      } else {
        const cEntry = MEM_STORE.ed25519Challenges.get(nonce);
        MEM_STORE.ed25519Challenges.delete(nonce);
        if (cEntry && Number(cEntry.expires_at || 0) >= now) validNonce = true;
      }
      if (!validNonce) {
        return jsonResponse({ ok: false, error: "Invalid or expired Ed25519 login challenge." }, 400);
      }

      const verified = await verifyEd25519Hex(pubNorm, `halostats-ed25519-login:${nonce}`, sigHex);
      if (!verified) {
        return jsonResponse({ ok: false, error: "Ed25519 signature verification failed." }, 401);
      }

      let devId = "";
      let gamertag = "Spartan";
      if (env.DB) {
        const pRow = await env.DB.prepare(
          "SELECT player_id, gamertag FROM spartan_profiles WHERE lower(ed25519_pubkey) = ?1 LIMIT 1"
        ).bind(pubNorm).first();
        if (pRow) {
          devId = String(pRow.player_id || "").toUpperCase();
          gamertag = String(pRow.gamertag || "Spartan");
        } else {
          const kRow = await env.DB.prepare(
            "SELECT player_id FROM player_signing_keys WHERE lower(ed25519_pubkey) = ?1 LIMIT 1"
          ).bind(pubNorm).first();
          if (kRow) devId = String(kRow.player_id || "").toUpperCase();
        }
      } else {
        for (const [pid, p] of MEMORY_CACHE.entries()) {
          if (normalizeEd25519Pubkey(p && p.ed25519_pubkey) === pubNorm) {
            devId = String(pid).toUpperCase();
            gamertag = String((p && p.gamertag) || "Spartan");
            break;
          }
        }
        if (!devId) {
          for (const [pid, kr] of MEM_STORE.signingKeys.entries()) {
            if (normalizeEd25519Pubkey(kr && kr.ed25519_pubkey) === pubNorm) {
              devId = String(pid).toUpperCase();
              break;
            }
          }
        }
      }

      if (!devId) {
        return jsonResponse({
          ok: false,
          error: "No FaberCE profile found for that Ed25519 key yet. Sync once from FaberCE or use the 6-digit code."
        }, 404);
      }

      let acc = null;
      const issuedToken = randomTokenHex(24);
      if (env.DB) {
        const linkedRow = await env.DB.prepare(
          `SELECT u.* FROM user_accounts u
           JOIN user_linked_devices d ON u.user_id = d.user_id
           WHERE upper(d.device_id) = ?1 LIMIT 1`
        ).bind(devId).first();
        if (linkedRow) {
          acc = await loadAccountWithDevicesFromD1(env.DB, linkedRow);
        } else {
          const userId = `USR-${randomTokenHex(6).toUpperCase()}`;
          let uname = `spartan_${devId.toLowerCase().slice(0, 8)}`;
          const clash = await env.DB.prepare("SELECT user_id FROM user_accounts WHERE lower(username) = ?1")
            .bind(uname.toLowerCase()).first();
          if (clash) uname = `${uname}_${randomTokenHex(2)}`;
          const passHash = await hashPasswordPBKDF2(randomTokenHex(24));
          const createdAt = new Date().toISOString();
          await env.DB.prepare(
            `INSERT INTO user_accounts (user_id, username, profile_name, password_hash, session_token, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6)`
          ).bind(userId, uname, gamertag, passHash, "", createdAt).run();
          await env.DB.prepare(
            `INSERT INTO user_linked_devices (device_id, user_id, device_label, linked_at)
             VALUES (?1, ?2, ?3, datetime('now'))`
          ).bind(devId, userId, label).run();
          acc = {
            user_id: userId,
            username: uname,
            profile_name: gamertag,
            password_hash: passHash,
            session_token: issuedToken,
            is_admin: 0,
            linked_devices: [{ device_id: devId, device_label: label, linked_at: createdAt }],
            created_at: createdAt
          };
        }
      } else {
        for (const candidate of MEM_STORE.accountsByUser.values()) {
          if ((candidate.linked_devices || []).some((d) => d.device_id.toUpperCase() === devId)) {
            acc = candidate;
            break;
          }
        }
        if (!acc) {
          const userId = `USR-${randomTokenHex(6).toUpperCase()}`;
          let uname = `spartan_${devId.toLowerCase().slice(0, 8)}`;
          if (MEM_STORE.accountsByUser.has(uname)) uname = `${uname}_${randomTokenHex(2)}`;
          const createdAt = new Date().toISOString();
          acc = {
            user_id: userId,
            username: uname,
            profile_name: gamertag,
            password_hash: await hashPasswordPBKDF2(randomTokenHex(24)),
            session_token: issuedToken,
            is_admin: 0,
            linked_devices: [{ device_id: devId, device_label: label, linked_at: createdAt }],
            created_at: createdAt
          };
        }
      }
      MEM_STORE.accountsByUser.set(acc.username.toLowerCase(), acc);
      await createAccountSession(env, acc, issuedToken, label || "device");
      return jsonResponse({ ok: true, token: acc.session_token, device_id: devId, account: sanitizeAccountPublic(acc) });
    }

    // Owner privacy, reset, and opt-out actions
    if (action === "reset_stats") {
      const pid = String(body.player_id || body.device_id || "").trim().toUpperCase().slice(0, 64);
      if (!pid) return jsonResponse({ ok: false, error: "player_id required" }, 400);
      const auth = await authorizeOwnerAction(request, env, rawBody, pid, bearerToken);
      if (!auth.ok) return jsonResponse({ ok: false, error: auth.error }, auth.status || 401);

      let existing = MEMORY_CACHE.get(pid) || null;
      if (env.DB) {
        const row = await env.DB.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(pid).first();
        if (row && row.payload_json) existing = safeJsonParse(row.payload_json, null);
      }
      if (!existing) return jsonResponse({ ok: false, error: "Profile not found" }, 404);

      const resetPayload = zeroScopedPayload(existing, body.scope || "all");
      if (Number(body.reset_epoch || 0) > resetPayload.reset_epoch) {
        resetPayload.reset_epoch = Number(body.reset_epoch);
        resetPayload.career.reset_epoch = resetPayload.reset_epoch;
      }
      MEMORY_CACHE.set(pid, resetPayload);
      if (env.DB) {
        const sc = Math.max(0, Number((resetPayload.career && resetPayload.career.total_score) || 0));
        const kl = Math.max(0, Number((resetPayload.career && resetPayload.career.total_kills) || 0));
        const ac = Math.max(0, Number(resetPayload.achievement_score || 0));
        await env.DB.prepare(
          `UPDATE spartan_profiles
           SET firefight_score = ?1, total_kills = ?2, achievement_score = ?3, reset_epoch = ?4, payload_json = ?5, updated_at = datetime('now')
           WHERE player_id = ?6`
        ).bind(sc, kl, ac, resetPayload.reset_epoch, JSON.stringify(resetPayload), pid).run();
      }
      return jsonResponse({
        ok: true,
        player_id: pid,
        scope: String(body.scope || "all").toLowerCase(),
        reset_epoch: resetPayload.reset_epoch,
        player: stripPublicCombatStats(resetPayload, true)
      });
    }

    if (action === "set_visibility") {
      const pid = String(body.player_id || body.device_id || "").trim().toUpperCase().slice(0, 64);
      const vis = String(body.visibility || "").trim().toLowerCase();
      if (!pid || !["public", "unlisted", "private"].includes(vis)) {
        return jsonResponse({ ok: false, error: "player_id and visibility ('public'|'unlisted'|'private') required" }, 400);
      }
      const auth = await authorizeOwnerAction(request, env, rawBody, pid, bearerToken);
      if (!auth.ok) return jsonResponse({ ok: false, error: auth.error }, auth.status || 401);

      let existing = MEMORY_CACHE.get(pid) || null;
      if (env.DB) {
        const row = await env.DB.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(pid).first();
        if (row && row.payload_json) existing = safeJsonParse(row.payload_json, null);
      }
      if (!existing) return jsonResponse({ ok: false, error: "Profile not found" }, 404);

      existing.visibility = vis;
      existing.updated_at = new Date().toISOString();
      MEMORY_CACHE.set(pid, existing);
      if (env.DB) {
        await env.DB.prepare(
          "UPDATE spartan_profiles SET visibility = ?1, payload_json = ?2, updated_at = datetime('now') WHERE player_id = ?3"
        ).bind(vis, JSON.stringify(existing), pid).run();
      }
      return jsonResponse({ ok: true, player_id: pid, visibility: vis });
    }

    if (action === "delete_profile") {
      const pid = String(body.player_id || body.device_id || "").trim().toUpperCase().slice(0, 64);
      if (!pid) return jsonResponse({ ok: false, error: "player_id required" }, 400);
      const auth = await authorizeOwnerAction(request, env, rawBody, pid, bearerToken);
      if (!auth.ok) return jsonResponse({ ok: false, error: auth.error }, auth.status || 401);

      MEMORY_CACHE.delete(pid);
      MEM_STORE.presence.delete(pid);
      MEM_STORE.signingKeys.delete(pid);
      for (const gid of FIRST_PARTY_GAME_IDS) MEM_STORE.gameProfiles.delete(`${pid}|${gid}`);
      for (const acc of MEM_STORE.accountsByUser.values()) {
        acc.linked_devices = (acc.linked_devices || []).filter((d) => String(d.device_id || "").toUpperCase() !== pid);
      }
      if (env.DB) {
        await env.DB.batch([
          env.DB.prepare("DELETE FROM spartan_profiles WHERE player_id = ?1").bind(pid),
          env.DB.prepare("DELETE FROM game_profiles WHERE player_id = ?1").bind(pid),
          env.DB.prepare("DELETE FROM social_presence WHERE player_id = ?1").bind(pid),
          env.DB.prepare("DELETE FROM player_signing_keys WHERE player_id = ?1").bind(pid),
          env.DB.prepare("DELETE FROM social_friends WHERE user_a = ?1 OR user_b = ?1").bind(pid),
          env.DB.prepare("DELETE FROM user_linked_devices WHERE upper(device_id) = ?1").bind(pid)
        ]);
      }
      return jsonResponse({ ok: true, deleted: pid });
    }

    // Telemetry and link-code submission from first-party game clients
    const rawGameId = normalizeGameId(body.game_id || body.game || "faberce");
    if (isExternalGameId(rawGameId)) {
      return jsonResponse(
        {
          ok: false,
          error: "External clients and Original Xbox mode do not record FaberLive stats or achievements."
        },
        403
      );
    }

    const playerId = String(body.device_id || body.player_id || body.player_name || "")
      .trim()
      .toUpperCase()
      .slice(0, 64);
    if (!playerId) {
      return jsonResponse({ error: "Missing player_id" }, 400);
    }

    const verifyRes = await verifyGameClientRequest(request, env, "/api/stats", rawBody, playerId);
    if (!verifyRes.ok) {
      return jsonResponse({ ok: false, error: verifyRes.error }, verifyRes.status || 401);
    }

    if (verifyRes.mode === "legacy") {
      if (rawGameId !== "faberce") {
        return jsonResponse({ ok: false, error: "Signed game client required for multi-game stats." }, 401);
      }
      let isAlreadyLinked = false;
      if (env.DB) {
        const lRow = await env.DB.prepare(
          "SELECT user_id FROM user_linked_devices WHERE upper(device_id) = ?1 LIMIT 1"
        ).bind(playerId).first();
        isAlreadyLinked = Boolean(lRow);
      } else {
        for (const candidate of MEM_STORE.accountsByUser.values()) {
          if ((candidate.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === playerId)) {
            isAlreadyLinked = true;
            break;
          }
        }
      }
      if (isAlreadyLinked) {
        return jsonResponse({ ok: false, error: "Signed request headers required for linked Spartan profile." }, 401);
      }
    }

    if (rawGameId !== "faberce") {
      if (!FIRST_PARTY_GAME_IDS.includes(rawGameId)) {
        return jsonResponse({ ok: false, error: `Unsupported game_id '${rawGameId}'` }, 400);
      }
      const existingMaps = await loadGameProfilesByPlayer(env.DB || null, playerId);
      const prevRow = (existingMaps.get(playerId) && existingMaps.get(playerId)[rawGameId]) || {
        stats: {}, gamerscore: 0, achievements: {}, pinned: []
      };
      const nextStatsSrc = (body.stats && typeof body.stats === "object") ? body.stats : body;
      const mergedStats = mergeGameStatsMonotonic(prevRow.stats || {}, nextStatsSrc);
      const mergedAchRaw = { ...(prevRow.achievements || {}) };
      if (body.achievements && typeof body.achievements === "object") {
        for (const [k, v] of Object.entries(body.achievements)) {
          mergedAchRaw[k] = Math.max(Number(mergedAchRaw[k] || 0), Number(v || 0));
        }
      }
      if (rawGameId === "faberh3") {
        if (Number(mergedStats.exp || 0) >= 50) mergedAchRaw.h3_vid_lightswitch = 1;
        if (mergedStats.played_on_seventh || (new Date().getUTCDate() === 7 && Number(mergedStats.exp || 0) >= 7)) {
          mergedAchRaw.h3_vid_seven = 1;
        }
      }
      const verifiedGameAch = recomputeAchievementsForGame(rawGameId, mergedAchRaw, mergedStats.native_achievements);
      const nextPinned = Array.isArray(body.pinned_achievements) ? body.pinned_achievements.slice(0, 4) : (prevRow.pinned || []);
      await upsertGameProfileRow(
        env.DB || null, playerId, rawGameId,
        mergedStats, verifiedGameAch.achievement_score, verifiedGameAch.achievements, nextPinned
      );

      let creditsBalance = undefined;
      try {
        const ownerId = await resolveOwnerKey(env.DB || null, playerId, null);
        const aggMetrics = await loadAggregateMetricsForOwner(env.DB || null, ownerId, playerId);
        const crRes = await syncEarnedCreditsFromProfile(env.DB || null, ownerId, aggMetrics);
        creditsBalance = crRes.wallet.credits_balance;
      } catch (_) {}

      const hasBase = env.DB
        ? Boolean(await env.DB.prepare("SELECT player_id FROM spartan_profiles WHERE player_id = ?1").bind(playerId).first())
        : MEMORY_CACHE.has(playerId);
      if (!hasBase) {
        const shell = {
          game: "FaberCE",
          player_id: playerId,
          device_id: playerId,
          gamertag: String(body.gamertag || "Spartan"),
          ed25519_pubkey: verifyRes.ed25519PubKey || "",
          visibility: "public",
          career: {},
          achievements: {},
          achievement_score: 0,
          updated_at: new Date().toISOString()
        };
        MEMORY_CACHE.set(playerId, shell);
        if (env.DB) {
          await env.DB.prepare(
            `INSERT OR IGNORE INTO spartan_profiles (player_id, gamertag, firefight_score, total_kills, achievement_score, ed25519_pubkey, visibility, payload_json, updated_at)
             VALUES (?1, ?2, 0, 0, 0, ?3, 'public', ?4, datetime('now'))`
          ).bind(playerId, shell.gamertag, shell.ed25519_pubkey, JSON.stringify(shell)).run();
        }
      }

      return jsonResponse({
        ok: true,
        player_id: playerId,
        game_id: rawGameId,
        gamerscore: verifiedGameAch.achievement_score,
        stats: mergedStats,
        credits_balance: creditsBalance,
        trust_tier: verifyRes.trustTier
      });
    }

    // Never accept link_code from unsigned/legacy telemetry uploads (prevents account takeover)
    const linkCode = verifyRes.mode !== "legacy" ? String(body.link_code || "").trim() : "";
    const linkExpiresAt = (verifyRes.mode !== "legacy" && /^\d{6}$/.test(linkCode)) ? nowSec() + 300 : 0;
    if (/^\d{6}$/.test(linkCode)) {
      LINK_CODES.set(linkCode, {
        device_id: playerId,
        gamertag: String(body.gamertag || body.player_name || "Spartan").trim().slice(0, 32),
        expires_at: Date.now() + 15 * 60 * 1000
      });
    }

    let existingPayload = MEMORY_CACHE.get(playerId) || null;
    if (env.DB) {
      try {
        const prevRow = await env.DB.prepare(
          "SELECT payload_json, reset_epoch, visibility, ed25519_pubkey FROM spartan_profiles WHERE player_id = ?1"
        )
          .bind(playerId)
          .first();
        if (prevRow && prevRow.payload_json) {
          existingPayload = JSON.parse(prevRow.payload_json);
          if (prevRow.reset_epoch !== undefined && existingPayload.reset_epoch === undefined) {
            existingPayload.reset_epoch = Number(prevRow.reset_epoch || 0);
          }
          if (prevRow.visibility && !existingPayload.visibility) {
            existingPayload.visibility = prevRow.visibility;
          }
          if (prevRow.ed25519_pubkey && !existingPayload.ed25519_pubkey) {
            existingPayload.ed25519_pubkey = prevRow.ed25519_pubkey;
          }
        }
      } catch (_) {}
    }

    const storedEpoch = Math.max(
      0,
      Number((existingPayload && (existingPayload.reset_epoch ?? (existingPayload.career && existingPayload.career.reset_epoch))) || 0)
    );
    const incomingEpoch = Math.max(
      0,
      Number(body.reset_epoch ?? (body.career && body.career.reset_epoch) ?? 0)
    );
    if (existingPayload && incomingEpoch < storedEpoch) {
      return jsonResponse({
        ok: true,
        ignored: "stale_reset_epoch",
        player_id: playerId,
        reset_epoch: storedEpoch
      });
    }
    const preservedVis = String((existingPayload && existingPayload.visibility) || "public").toLowerCase();
    const preservedPub = verifyRes.ed25519PubKey ||
      normalizeEd25519Pubkey(body.ed25519_pubkey) ||
      normalizeEd25519Pubkey(existingPayload && existingPayload.ed25519_pubkey) ||
      "";
    const mergeBase = (incomingEpoch > storedEpoch) ? null : existingPayload;

    const prevCareer = (mergeBase && mergeBase.career) || {};
    const incomingCareer = body.career || {};
    const mergedCareer = { ...prevCareer, ...incomingCareer };
    const numericCareerKeys = [
      "total_matches", "total_sets_completed", "total_waves_cleared",
      "total_kills", "total_boss_kills", "total_deaths", "total_assists",
      "best_kill_spree", "total_score", "total_seconds", "total_medals",
      "ff_matches", "ff_kills", "ff_deaths", "ff_assists", "ff_seconds",
      "mp_total_medals", "mp_matches", "mp_kills", "mp_deaths", "mp_assists",
      "mp_score", "mp_seconds", "ranked_matches", "ranked_kills", "ranked_deaths",
      "ranked_assists", "ranked_wins", "ranked_losses", "ranked_draws", "ranked_seconds", "career_xp"
    ];
    for (const k of numericCareerKeys) {
      mergedCareer[k] = Math.max(Number(prevCareer[k] || 0), Number(incomingCareer[k] || 0));
    }
    // Backfill Firefight-only breakdown if client did not send ff_* explicitly
    if (incomingCareer.ff_kills === undefined && prevCareer.ff_kills === undefined) {
      mergedCareer.ff_kills = Math.max(0, Number(mergedCareer.total_kills || 0) - Number(mergedCareer.mp_kills || 0) - Number(mergedCareer.ranked_kills || 0));
      mergedCareer.ff_deaths = Math.max(0, Number(mergedCareer.total_deaths || 0) - Number(mergedCareer.mp_deaths || 0) - Number(mergedCareer.ranked_deaths || 0));
      mergedCareer.ff_assists = Math.max(0, Number(mergedCareer.total_assists || 0) - Number(mergedCareer.mp_assists || 0) - Number(mergedCareer.ranked_assists || 0));
      mergedCareer.ff_matches = Math.max(0, Number(mergedCareer.total_matches || 0) - Number(mergedCareer.mp_matches || 0) - Number(mergedCareer.ranked_matches || 0));
    }
    mergedCareer.reset_epoch = Math.max(storedEpoch, incomingEpoch);

    let rankedPoints = 0;
    if (body.ranked_points !== undefined) {
      rankedPoints = Number(body.ranked_points);
    } else if (incomingCareer.ranked_points !== undefined) {
      rankedPoints = Number(incomingCareer.ranked_points);
    } else if (prevCareer.ranked_points !== undefined) {
      rankedPoints = Number(prevCareer.ranked_points);
    }
    rankedPoints = Math.max(0, Math.min(100, Math.floor(rankedPoints || 0)));
    mergedCareer.ranked_points = rankedPoints;
    mergedCareer.ranked_csr = rankedPoints;

    const mergeObjectMax = (prevObj, nextObj) => {
      if (Array.isArray(nextObj)) return nextObj;
      const out = { ...(prevObj && typeof prevObj === "object" && !Array.isArray(prevObj) ? prevObj : {}) };
      if (nextObj && typeof nextObj === "object") {
        for (const [k, v] of Object.entries(nextObj)) {
          out[k] = Math.max(Number(out[k] || 0), Number(v || 0));
        }
      }
      return out;
    };

    const mergedMedals = mergeObjectMax(mergeBase && mergeBase.medals, body.medals);
    const mergedMpMedals = mergeObjectMax(mergeBase && mergeBase.mp_medals, body.mp_medals);
    const rawMergedAch = mergeObjectMax(mergeBase && mergeBase.achievements, body.achievements);
    const verifiedAchResult = recomputeAchievements(rawMergedAch);

    const mergedGametypes = mergeGametypeStats(mergeBase && mergeBase.gametypes, body.gametypes);
    const mergedCustomSocial = mergeCustomSocialStats(
      mergeBase && mergeBase.custom_social,
      body.custom_social
    );
    const mergedChallenges = mergeChallengesPayload(mergeBase && mergeBase.challenges, body.challenges);

    const mapByKey = new Map();
    for (const m of (mergeBase && Array.isArray(mergeBase.maps) ? mergeBase.maps : [])) {
      if (m && m.map) mapByKey.set(String(m.map).toLowerCase(), m);
    }
    for (const m of (Array.isArray(body.maps) ? body.maps : [])) {
      if (m && m.map) {
        const key = String(m.map).toLowerCase();
        const prevM = mapByKey.get(key);
        if (!prevM || Number(m.best_score || 0) >= Number(prevM.best_score || 0)) {
          mapByKey.set(key, m);
        }
      }
    }

    const ffScore = Math.max(Number(mergedCareer.total_score || 0), Number(body.score || 0));
    const ffKills = Math.max(Number(mergedCareer.total_kills || 0), Number(body.kills || 0));
    const achScore = verifiedAchResult.achievement_score;
    const careerXp = Math.max(
      Number(mergedCareer.career_xp || 0),
      Number(body.career_xp || 0),
      Number((mergeBase && mergeBase.career_xp) || 0)
    );
    mergedCareer.career_xp = careerXp;

    const prevWk = Array.isArray((mergeBase && mergeBase.weapon_kills) || prevCareer.weapon_kills)
      ? (mergeBase.weapon_kills || prevCareer.weapon_kills)
      : [];
    const nextWk = Array.isArray(body.weapon_kills || incomingCareer.weapon_kills)
      ? (body.weapon_kills || incomingCareer.weapon_kills)
      : [];
    const mergedWeaponKills = new Array(10).fill(0).map((_, i) =>
      Math.max(Number(prevWk[i] || 0), Number(nextWk[i] || 0))
    );
    mergedCareer.weapon_kills = mergedWeaponKills;

    const prevCamp = Array.isArray(mergeBase && mergeBase.camp_missions) ? mergeBase.camp_missions : [];
    const nextCamp = Array.isArray(body.camp_missions) ? body.camp_missions : [];
    const mergedCampMissions = new Array(10).fill(null).map((_, idx) => {
      const a = prevCamp[idx] || { best_diff: -1, best_score: 0, best_seconds: 0, skulls: 0, laso: 0, coop: 0 };
      const b = nextCamp[idx] || { best_diff: -1, best_score: 0, best_seconds: 0, skulls: 0, laso: 0, coop: 0 };
      const aDiff = Number(a.best_diff ?? -1);
      const bDiff = Number(b.best_diff ?? -1);
      const aSec = Number(a.best_seconds || 0);
      const bSec = Number(b.best_seconds || 0);
      return {
        best_diff: Math.max(aDiff, bDiff),
        best_score: Math.max(Number(a.best_score || 0), Number(b.best_score || 0)),
        best_seconds: (aSec > 0 && bSec > 0) ? Math.min(aSec, bSec) : Math.max(aSec, bSec),
        skulls: Math.max(Number(a.skulls || 0), Number(b.skulls || 0)),
        laso: (Number(a.laso || 0) || Number(b.laso || 0)) ? 1 : 0,
        coop: (Number(a.coop || 0) || Number(b.coop || 0)) ? 1 : 0
      };
    });

    const prevEvents = Array.isArray(mergeBase && mergeBase.unlocked_events) ? mergeBase.unlocked_events : [];
    const nextEvents = Array.isArray(body.unlocked_events) ? body.unlocked_events : [];
    const mergedEvents = Array.from(new Set([...prevEvents, ...nextEvents].map((x) => String(x || "")).filter(Boolean)));

    const prevRecent = Array.isArray(mergeBase && mergeBase.recent_matches) ? mergeBase.recent_matches : [];
    const nextRecent = Array.isArray(body.recent_matches) ? body.recent_matches : [];
    const mergedRecent = nextRecent.length > 0 ? nextRecent.slice(0, 16) : prevRecent.slice(0, 16);

    const enriched = {
      ...(mergeBase || {}),
      ...body,
      game: "FaberCE",
      player_id: playerId,
      device_id: playerId,
      ed25519_pubkey: preservedPub,
      reset_epoch: Math.max(storedEpoch, incomingEpoch),
      visibility: preservedVis,
      friend_code: String(body.friend_code || (mergeBase && mergeBase.friend_code) || `FBR-${playerId.slice(-4)}`),
      country_code_idx: Number(body.country_code_idx ?? (mergeBase && mergeBase.country_code_idx) ?? 0),
      emblem: (body.emblem && typeof body.emblem === "object")
        ? body.emblem
        : (mergeBase && mergeBase.emblem) || undefined,
      armor_loadout: (body.armor_loadout && typeof body.armor_loadout === "object")
        ? body.armor_loadout
        : (mergeBase && mergeBase.armor_loadout) || undefined,
      pinned_achievements: Array.isArray(body.pinned_achievements)
        ? body.pinned_achievements.slice(0, 4)
        : (mergeBase && mergeBase.pinned_achievements) || [0, 1, 2, 3],
      weapon_kills: mergedWeaponKills,
      camp_missions: mergedCampMissions,
      gametypes: mergedGametypes,
      custom_social: mergedCustomSocial,
      challenges: mergedChallenges,
      recent_matches: mergedRecent,
      unlocked_events: mergedEvents,
      career_xp: careerXp,
      achievement_score: achScore,
      career: mergedCareer,
      medals: mergedMedals,
      mp_medals: mergedMpMedals,
      achievements: verifiedAchResult.achievements,
      maps: Array.from(mapByKey.values()),
      updated_at: new Date().toISOString()
    };

    const plausibility = validateTelemetryPlausibility(mergeBase, enriched);
    let trustTier = (mergeBase && mergeBase.trust_tier === "attested")
      ? "attested"
      : verifyRes.trustTier;
    if (plausibility.flagged) {
      trustTier = "flagged";
    }
    enriched.trust_tier = trustTier;
    enriched.integrity_flags = plausibility.reasons;

    const saveProfileRecord = async (pid, payloadObj, lc, lcExp) => {
      const serialized = JSON.stringify(payloadObj);
      MEMORY_CACHE.set(pid, payloadObj);
      if (env.DB) {
        const sc = Math.max(Number((payloadObj.career && payloadObj.career.total_score) || 0), Number(payloadObj.score || 0));
        const kl = Math.max(Number((payloadObj.career && payloadObj.career.total_kills) || 0), Number(payloadObj.kills || 0));
        const ac = Number(payloadObj.achievement_score || 0);
        const gt = String(payloadObj.gamertag || payloadObj.player_name || "");
        const pub = String(payloadObj.ed25519_pubkey || "");
        const ep = Math.max(0, Number(payloadObj.reset_epoch || 0));
        const vis = String(payloadObj.visibility || "public");
        await env.DB.prepare(
          `INSERT INTO spartan_profiles (player_id, gamertag, firefight_score, total_kills, achievement_score, link_code, link_code_expires_at, ed25519_pubkey, reset_epoch, visibility, payload_json, updated_at)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, datetime('now'))
           ON CONFLICT(player_id) DO UPDATE SET
             gamertag = CASE WHEN excluded.gamertag != '' THEN excluded.gamertag ELSE spartan_profiles.gamertag END,
             firefight_score = CASE WHEN excluded.reset_epoch > spartan_profiles.reset_epoch THEN excluded.firefight_score ELSE MAX(spartan_profiles.firefight_score, excluded.firefight_score) END,
             total_kills = CASE WHEN excluded.reset_epoch > spartan_profiles.reset_epoch THEN excluded.total_kills ELSE MAX(spartan_profiles.total_kills, excluded.total_kills) END,
             achievement_score = MAX(spartan_profiles.achievement_score, excluded.achievement_score),
             link_code = CASE WHEN excluded.link_code != '' THEN excluded.link_code ELSE spartan_profiles.link_code END,
             link_code_expires_at = CASE WHEN excluded.link_code_expires_at > 0 THEN excluded.link_code_expires_at ELSE spartan_profiles.link_code_expires_at END,
             ed25519_pubkey = CASE WHEN excluded.ed25519_pubkey != '' THEN excluded.ed25519_pubkey ELSE spartan_profiles.ed25519_pubkey END,
             reset_epoch = MAX(COALESCE(spartan_profiles.reset_epoch, 0), excluded.reset_epoch),
             visibility = COALESCE(NULLIF(spartan_profiles.visibility, ''), excluded.visibility),
             payload_json = excluded.payload_json,
             updated_at = datetime('now')`
        )
          .bind(pid, gt, sc, kl, ac, lc || "", lcExp || 0, pub, ep, vis, serialized)
          .run();
      }
    };

    await saveProfileRecord(playerId, enriched, /^\d{6}$/.test(linkCode) ? linkCode : "", linkExpiresAt);
    MEM_STORE.profileMetrics.set(playerId, extractMetricsFromPayload(enriched, null));
    await upsertGameProfileRow(
      env.DB || null,
      playerId,
      "faberce",
      {
        career_xp: careerXp,
        matches: Number(mergedCareer.total_matches || 0),
        firefight_score: ffScore,
        ranked_points: rankedPoints
      },
      achScore,
      verifiedAchResult.achievements,
      enriched.pinned_achievements
    );
    let creditsBalance = undefined;
    if (!plausibility.flagged) {
      try {
        const ownerId = await resolveOwnerKey(env.DB || null, playerId, null);
        const aggMetrics = await loadAggregateMetricsForOwner(env.DB || null, ownerId, playerId);
        const crRes = await syncEarnedCreditsFromProfile(env.DB || null, ownerId, aggMetrics);
        creditsBalance = crRes.wallet.credits_balance;
      } catch (_) {}
    }

    // Ranked Peer Match Attestation (>= 2 signed clients promote trust_tier -> "attested")
    const att = body.match_attestation;
    if (
      !plausibility.flagged &&
      verifyRes.mode !== "legacy" &&
      att &&
      typeof att === "object" &&
      att.match_id &&
      Number(att.player_count || 0) >= 2
    ) {
      const matchId = String(att.match_id).trim().slice(0, 64);
      const mapKey = String(att.map || (body.last_session && body.last_session.map) || "unknown").trim().toLowerCase();
      const attRow = {
        match_id: matchId,
        player_id: playerId,
        map_name: mapKey,
        player_count: Number(att.player_count || 2),
        won: Number(att.won || 0),
        kills: Number(att.kills || 0),
        deaths: Number(att.deaths || 0),
        score: Number(att.score || 0),
        is_host: att.is_host ? 1 : 0,
        created_at: nowSec()
      };

      let peerIds = [];
      if (env.DB) {
        await env.DB.prepare(
          `INSERT INTO match_attestations (match_id, player_id, map_name, player_count, won, kills, deaths, score, is_host, created_at)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)
           ON CONFLICT(match_id, player_id) DO UPDATE SET
             map_name = excluded.map_name,
             player_count = excluded.player_count,
             won = excluded.won,
             kills = excluded.kills,
             deaths = excluded.deaths,
             score = excluded.score,
             is_host = excluded.is_host,
             created_at = excluded.created_at`
        )
          .bind(
            attRow.match_id, attRow.player_id, attRow.map_name, attRow.player_count,
            attRow.won, attRow.kills, attRow.deaths, attRow.score, attRow.is_host, attRow.created_at
          )
          .run();

        const peersRes = await env.DB.prepare(
          "SELECT DISTINCT player_id FROM match_attestations WHERE match_id = ?1 AND map_name = ?2"
        )
          .bind(matchId, mapKey)
          .all();
        peerIds = (peersRes.results || []).map((r) => String(r.player_id).toUpperCase());
      } else {
        if (!MEM_STORE.attestations.has(matchId)) {
          MEM_STORE.attestations.set(matchId, new Map());
        }
        MEM_STORE.attestations.get(matchId).set(playerId, attRow);
        peerIds = Array.from(MEM_STORE.attestations.get(matchId).values())
          .filter((r) => r.map_name === mapKey)
          .map((r) => String(r.player_id).toUpperCase());
      }

      if (peerIds.length >= 2) {
        enriched.trust_tier = "attested";
        for (const peerPid of peerIds) {
          let peerPayload = peerPid === playerId ? enriched : MEMORY_CACHE.get(peerPid) || null;
          if (!peerPayload && env.DB) {
            const prRow = await env.DB.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1")
              .bind(peerPid)
              .first();
            if (prRow && prRow.payload_json) peerPayload = safeJsonParse(prRow.payload_json, null);
          }
          if (peerPayload && peerPayload.trust_tier !== "flagged") {
            peerPayload.trust_tier = "attested";
            await saveProfileRecord(peerPid, peerPayload, "", 0);
          }
        }
      }
    }

    return jsonResponse({
      ok: true,
      player_id: playerId,
      link_code_active: /^\d{6}$/.test(linkCode),
      credits_balance: creditsBalance,
      trust_tier: enriched.trust_tier
    });
  } catch (err) {
    console.error("POST /api/stats failed:", err);
    return jsonResponse({ error: "Invalid stats request." }, 400);
  }
}
