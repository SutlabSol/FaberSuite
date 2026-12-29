/**
 * Cloudflare Pages Function — /api/game_hubs (FaberOnline v5.9.0)
 *
 * Serves compartmentalized multi-game hub data for Halo CE, Halo 2, Halo 3,
 * Halo 3: ODST, and Halo: Reach:
 *  - GET  /api/game_hubs?game=all|faberce|faberh2|faberh3|faberodst|faberhr&player_id=<PID>
 *  - POST /api/game_hubs
 *      action: "save_global_identity" -> updates shared Nameplate, Emblem & Service Tag across ALL 5 games
 *      action: "save_game_armor"      -> updates armor loadout ONLY for the target game_id
 *      action: "save_game_stats"      -> upserts per-game stats & server-recomputes 1,000G MCC achievements
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  nowSec,
  ensureSecuritySchema,
  resolveAccountByToken,
  verifyGameClientRequest,
  normalizeGameId,
  recomputeAchievementsForGame,
  computeVidmasterReconStatus,
  mergeGameStatsMonotonic
} from "../_lib/security.js";
import {
  GAME_HUB_META,
  MCC_ACHIEVEMENT_DEFS,
  ARMOR_SCHEMAS,
  DEFAULT_ARMOR_LOADOUTS,
  sanitizeGameArmor,
  sanitizeGlobalIdentity
} from "../_lib/mcc_catalog.js";
import { computePlayerRankProfile } from "../_lib/ranks.js";

const HUB_GAME_IDS = ["faberce", "faberh2", "faberh3", "faberodst", "faberhr"];

function safeJson(str, fallback) {
  try {
    return str ? JSON.parse(str) : fallback;
  } catch (_) {
    return fallback;
  }
}

async function ensureGameHubsSchema(db) {
  if (!db) return;
  try {
    await db.prepare(
      `CREATE TABLE IF NOT EXISTS player_global_identity (
        player_id TEXT PRIMARY KEY,
        identity_json TEXT NOT NULL DEFAULT '{}',
        updated_at TEXT DEFAULT (datetime('now'))
      )`
    ).run();
    await db.prepare(
      `CREATE TABLE IF NOT EXISTS game_armor_loadouts (
        player_id TEXT NOT NULL,
        game_id TEXT NOT NULL,
        armor_json TEXT NOT NULL DEFAULT '{}',
        updated_at TEXT DEFAULT (datetime('now')),
        PRIMARY KEY (player_id, game_id)
      )`
    ).run();
    await db.prepare(
      `CREATE TABLE IF NOT EXISTS game_profiles (
        player_id TEXT NOT NULL,
        game_id TEXT NOT NULL,
        stats_json TEXT NOT NULL DEFAULT '{}',
        gamerscore INTEGER DEFAULT 0,
        unlocked_json TEXT NOT NULL DEFAULT '{}',
        pinned_json TEXT NOT NULL DEFAULT '[]',
        updated_at TEXT DEFAULT (datetime('now')),
        PRIMARY KEY (player_id, game_id)
      )`
    ).run();
  } catch (_) {}
}

function getBearerToken(request) {
  const auth = request.headers.get("Authorization") || "";
  if (auth.toLowerCase().startsWith("bearer ")) return auth.slice(7).trim();
  return "";
}

async function authorizeOwner(request, env, rawBody, playerId) {
  const pidUpper = String(playerId || "").trim().toUpperCase();
  if (!pidUpper) return { ok: false, status: 400, error: "player_id is required." };
  const token = getBearerToken(request);
  if (token) {
    const acc = await resolveAccountByToken(env, token);
    if (!acc) return { ok: false, status: 401, error: "Invalid session token." };
    const owns =
      pidUpper === String(acc.user_id || "").toUpperCase() ||
      (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pidUpper);
    if (!owns) return { ok: false, status: 403, error: "Session token does not own this Spartan profile." };
    return { ok: true, via: "bearer", account: acc, playerId: pidUpper };
  }
  const sig = await verifyGameClientRequest(request, env, "/api/game_hubs", rawBody, pidUpper);
  if (!sig.ok || sig.mode === "legacy") {
    return { ok: false, status: 401, error: sig.error || "Owner session or signed game client required." };
  }
  return { ok: true, via: sig.mode, playerId: pidUpper };
}

async function loadGlobalIdentity(db, playerId) {
  const pid = String(playerId || "").trim().toUpperCase();
  if (!pid) return sanitizeGlobalIdentity({});
  if (db) {
    try {
      const row = await db.prepare("SELECT identity_json FROM player_global_identity WHERE player_id = ?1").bind(pid).first();
      if (row && row.identity_json) return sanitizeGlobalIdentity(safeJson(row.identity_json, {}));
    } catch (_) {}
    try {
      const pr = await db.prepare("SELECT emblem_json, clan_tag FROM social_presence WHERE player_id = ?1").bind(pid).first();
      if (pr && pr.emblem_json) {
        const e = safeJson(pr.emblem_json, {});
        return sanitizeGlobalIdentity({ ...e, service_tag: pr.clan_tag || e.service_tag || "FABR" });
      }
    } catch (_) {}
  }
  const mem = MEM_STORE.globalIdentities.get(pid);
  if (mem) return sanitizeGlobalIdentity(safeJson(mem.identity_json, {}));
  const memP = MEM_STORE.presence.get(pid);
  if (memP && memP.emblem_json) {
    const e = safeJson(memP.emblem_json, {});
    return sanitizeGlobalIdentity({ ...e, service_tag: memP.clan_tag || "FABR" });
  }
  return sanitizeGlobalIdentity({});
}

async function loadAllArmorLoadouts(db, playerId) {
  const pid = String(playerId || "").trim().toUpperCase();
  const out = {};
  for (const gid of HUB_GAME_IDS) out[gid] = { ...DEFAULT_ARMOR_LOADOUTS[gid] };
  if (!pid) return out;

  if (db) {
    try {
      const res = await db.prepare("SELECT game_id, armor_json FROM game_armor_loadouts WHERE player_id = ?1").bind(pid).all();
      for (const r of res.results || []) {
        const gid = normalizeGameId(r.game_id);
        if (ARMOR_SCHEMAS[gid]) {
          out[gid] = sanitizeGameArmor(gid, safeJson(r.armor_json, {}));
        }
      }
      return out;
    } catch (_) {}
  }
  for (const gid of HUB_GAME_IDS) {
    const mem = MEM_STORE.gameArmor.get(`${pid}|${gid}`);
    if (mem && mem.armor_json) {
      out[gid] = sanitizeGameArmor(gid, safeJson(mem.armor_json, {}));
    }
  }
  return out;
}

async function loadPlayerGameProfiles(db, playerId) {
  const pid = String(playerId || "").trim().toUpperCase();
  const out = {};
  for (const gid of HUB_GAME_IDS) {
    out[gid] = { game_id: gid, gamerscore: 0, stats: {}, achievements: {}, updated_at: "" };
  }
  if (!pid) return out;

  if (db) {
    try {
      const res = await db.prepare(
        "SELECT game_id, stats_json, gamerscore, unlocked_json, updated_at FROM game_profiles WHERE player_id = ?1"
      ).bind(pid).all();
      for (const r of res.results || []) {
        const gid = normalizeGameId(r.game_id);
        if (out[gid]) {
          const statsObj = safeJson(r.stats_json, {});
          const rawAch = safeJson(r.unlocked_json, {});
          const recomputed = (gid === "faberodst" || gid === "faberh3")
            ? recomputeAchievementsForGame(gid, rawAch, statsObj.native_achievements)
            : { achievements: rawAch, achievement_score: Number(r.gamerscore || 0) };
          out[gid] = {
            game_id: gid,
            gamerscore: Math.max(Number(r.gamerscore || 0), recomputed.achievement_score),
            stats: statsObj,
            achievements: recomputed.achievements,
            updated_at: r.updated_at || ""
          };
        }
      }
      return out;
    } catch (_) {}
  }
  for (const gid of HUB_GAME_IDS) {
    const mem = MEM_STORE.gameProfiles.get(`${pid}|${gid}`);
    if (mem) {
      const statsObj = safeJson(mem.stats_json, {});
      const rawAch = safeJson(mem.unlocked_json, {});
      const recomputed = (gid === "faberodst" || gid === "faberh3")
        ? recomputeAchievementsForGame(gid, rawAch, statsObj.native_achievements)
        : { achievements: rawAch, achievement_score: Number(mem.gamerscore || 0) };
      out[gid] = {
        game_id: gid,
        gamerscore: Math.max(Number(mem.gamerscore || 0), recomputed.achievement_score),
        stats: statsObj,
        achievements: recomputed.achievements,
        updated_at: mem.updated_at || ""
      };
    }
  }
  return out;
}

async function loadLiveCounts(db) {
  const onlineByGame = Object.fromEntries(HUB_GAME_IDS.map((g) => [g, 0]));
  const lobbiesByGame = Object.fromEntries(HUB_GAME_IDS.map((g) => [g, 0]));
  const t = nowSec();
  if (db) {
    try {
      const pRes = await db.prepare(
        "SELECT active_game, COUNT(*) AS cnt FROM social_presence WHERE last_seen_ts >= ?1 AND presence_status != 'offline' GROUP BY active_game"
      ).bind(t - 90).all();
      for (const r of pRes.results || []) {
        const gid = normalizeGameId(r.active_game);
        if (gid in onlineByGame) onlineByGame[gid] += Number(r.cnt || 0);
      }
    } catch (_) {}
    try {
      const lRes = await db.prepare(
        "SELECT edition, COUNT(*) AS cnt FROM live_lobbies WHERE expires_at >= ?1 GROUP BY edition"
      ).bind(t).all();
      for (const r of lRes.results || []) {
        const gid = normalizeGameId(r.edition);
        if (gid in lobbiesByGame) lobbiesByGame[gid] += Number(r.cnt || 0);
      }
    } catch (_) {}
  } else {
    for (const r of MEM_STORE.presence.values()) {
      if (Number(r.last_seen_ts || 0) >= t - 90 && String(r.presence_status || "online") !== "offline") {
        const gid = normalizeGameId(r.active_game || "faberce");
        if (gid in onlineByGame) onlineByGame[gid] += 1;
      }
    }
  }
  return { onlineByGame, lobbiesByGame };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  await ensureSecuritySchema(db);
  await ensureGameHubsSchema(db);

  const url = new URL(request.url);
  const rawGame = String(url.searchParams.get("game") || "all").toLowerCase();
  const gameId = rawGame === "all" ? "all" : normalizeGameId(rawGame);
  const playerId = String(url.searchParams.get("player_id") || "").trim().toUpperCase();

  const { onlineByGame, lobbiesByGame } = await loadLiveCounts(db);
  const globalIdentity = playerId ? await loadGlobalIdentity(db, playerId) : sanitizeGlobalIdentity({});
  const armorLoadouts = playerId ? await loadAllArmorLoadouts(db, playerId) : { ...DEFAULT_ARMOR_LOADOUTS };
  const playerProfiles = playerId ? await loadPlayerGameProfiles(db, playerId) : {};
  const combinedGamerscore = Object.values(playerProfiles).reduce((s, p) => s + Number(p.gamerscore || 0), 0);
  const vidmasterRecon = computeVidmasterReconStatus(playerProfiles);
  const rankProfile = computePlayerRankProfile(
    {
      career_xp: Number(playerProfiles.faberce?.stats?.career_xp || 0),
      total_matches: Number(playerProfiles.faberce?.stats?.matches || 0),
      ranked_wins: Number(playerProfiles.faberh3?.stats?.wins || playerProfiles.faberce?.stats?.wins || 0),
      h2_skill: playerProfiles.faberh2?.stats?.skill,
      h2_highest_skill: playerProfiles.faberh2?.stats?.highest_skill,
      h3_skill: playerProfiles.faberh3?.stats?.highest_skill,
      h3_exp: playerProfiles.faberh3?.stats?.exp,
      odst_ff_high_score: playerProfiles.faberodst?.stats?.ff_high_score,
      reach_cr: playerProfiles.faberhr?.stats?.cr
    },
    {
      vidmasters_done: Number(vidmasterRecon?.completed_count || 0),
      games: Object.fromEntries(
        Object.entries(playerProfiles).map(([k, v]) => [k, { ach_unlocked: Number(v.unlocked_count || 0) }])
      )
    }
  );

  if (gameId !== "all" && !HUB_GAME_IDS.includes(gameId)) {
    return jsonResponse({ ok: false, error: `Unknown hub game_id: ${rawGame}` }, 400);
  }

  return jsonResponse({
    ok: true,
    game: gameId,
    player_id: playerId || null,
    games: GAME_HUB_META,
    achievement_defs: gameId === "all" ? MCC_ACHIEVEMENT_DEFS : { [gameId]: MCC_ACHIEVEMENT_DEFS[gameId] || [] },
    armor_schemas: ARMOR_SCHEMAS,
    online_by_game: onlineByGame,
    lobbies_by_game: lobbiesByGame,
    global_identity: globalIdentity,
    armor_loadouts: armorLoadouts,
    player_profiles: playerProfiles,
    combined_gamerscore: combinedGamerscore,
    max_suite_gamerscore: HUB_GAME_IDS.length * 1000,
    vidmaster_recon: vidmasterRecon,
    unified_rank: rankProfile.unified_rank,
    per_game_ranks: rankProfile.per_game_ranks,
    legacy_ribbon: rankProfile.legacy_ribbon
  });
}

export async function onRequestPost({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  await ensureSecuritySchema(db);
  await ensureGameHubsSchema(db);

  const rawBody = await request.text();
  let body = null;
  try {
    body = JSON.parse(rawBody || "{}");
  } catch (_) {
    return jsonResponse({ ok: false, error: "Invalid JSON body." }, 400);
  }

  const action = String(body.action || "").trim().toLowerCase();
  const auth = await authorizeOwner(request, env, rawBody, body.player_id);
  if (!auth.ok) return jsonResponse({ ok: false, error: auth.error }, auth.status);

  const pid = auth.playerId;

  if (action === "save_global_identity") {
    const clean = sanitizeGlobalIdentity(body.identity || body);
    const idJson = JSON.stringify(clean);
    const emblemSyncJson = JSON.stringify({
      fg: clean.emblem_fg,
      bg: clean.emblem_bg,
      toggle: clean.emblem_toggle,
      c1: clean.emblem_c1,
      c2: clean.emblem_c2,
      c3: clean.emblem_c3,
      nameplate: clean.nameplate
    });

    MEM_STORE.globalIdentities.set(pid, {
      player_id: pid,
      identity_json: idJson,
      updated_at: new Date().toISOString()
    });
    const memP = MEM_STORE.presence.get(pid);
    if (memP) {
      memP.emblem_json = emblemSyncJson;
      memP.clan_tag = clean.service_tag;
      memP.cosmetics_rev = Number(memP.cosmetics_rev || 0) + 1;
    }

    if (db) {
      await db.prepare(
        `INSERT INTO player_global_identity (player_id, identity_json, updated_at)
         VALUES (?1, ?2, datetime('now'))
         ON CONFLICT(player_id) DO UPDATE SET identity_json = excluded.identity_json, updated_at = datetime('now')`
      ).bind(pid, idJson).run();
      try {
        await db.prepare(
          `UPDATE social_presence SET emblem_json = ?2, clan_tag = ?3, cosmetics_rev = COALESCE(cosmetics_rev, 0) + 1 WHERE player_id = ?1`
        ).bind(pid, emblemSyncJson, clean.service_tag).run();
      } catch (_) {}
    }

    return jsonResponse({ ok: true, action, player_id: pid, global_identity: clean });
  }

  if (action === "save_game_armor") {
    const gid = normalizeGameId(body.game_id);
    if (!ARMOR_SCHEMAS[gid]) {
      return jsonResponse({ ok: false, error: `Unsupported armor game_id: ${body.game_id}` }, 400);
    }
    const clean = sanitizeGameArmor(gid, body.armor || body.loadout || {});
    if (gid === "faberh3") {
      const wantsRecon =
        clean.helmet === "Recon" || clean.chest === "Recon" ||
        clean.leftShoulder === "Recon" || clean.rightShoulder === "Recon";
      if (wantsRecon) {
        const gpAll = await loadPlayerGameProfiles(db, pid);
        const vr = computeVidmasterReconStatus(gpAll);
        if (!vr.recon_unlocked) {
          return jsonResponse({
            ok: false,
            error: `Recon requires all 7 Vidmaster Challenges across Halo 3 and ODST (${vr.done}/7 complete).`,
            vidmaster_recon: vr
          }, 403);
        }
      }
    }
    const aJson = JSON.stringify(clean);

    MEM_STORE.gameArmor.set(`${pid}|${gid}`, {
      player_id: pid,
      game_id: gid,
      armor_json: aJson,
      updated_at: new Date().toISOString()
    });

    if (db) {
      await db.prepare(
        `INSERT INTO game_armor_loadouts (player_id, game_id, armor_json, updated_at)
         VALUES (?1, ?2, ?3, datetime('now'))
         ON CONFLICT(player_id, game_id) DO UPDATE SET armor_json = excluded.armor_json, updated_at = datetime('now')`
      ).bind(pid, gid, aJson).run();
    }

    return jsonResponse({ ok: true, action, player_id: pid, game_id: gid, armor: clean });
  }

  if (action === "save_game_stats") {
    const gid = normalizeGameId(body.game_id);
    if (!HUB_GAME_IDS.includes(gid)) {
      return jsonResponse({ ok: false, error: `Unsupported stats game_id: ${body.game_id}` }, 400);
    }
    const existingAll = await loadPlayerGameProfiles(db, pid);
    const prevEntry = existingAll[gid] || { stats: {}, achievements: {}, gamerscore: 0 };
    const mergedStats = mergeGameStatsMonotonic(prevEntry.stats, body.stats || {});
    const mergedAchRaw = { ...(prevEntry.achievements || {}) };
    if (body.achievements && typeof body.achievements === "object") {
      for (const [ak, av] of Object.entries(body.achievements)) {
        mergedAchRaw[ak] = Math.max(Number(mergedAchRaw[ak] || 0), Number(av || 0));
      }
    }
    if (gid === "faberh3") {
      if (Number(mergedStats.exp || 0) >= 50) mergedAchRaw.h3_vid_lightswitch = 1;
      if (mergedStats.played_on_seventh || (new Date().getUTCDate() === 7 && Number(mergedStats.exp || 0) >= 7)) {
        mergedAchRaw.h3_vid_seven = 1;
      }
    }
    const { achievements, achievement_score } = recomputeAchievementsForGame(gid, mergedAchRaw, mergedStats.native_achievements);
    const sJson = JSON.stringify(mergedStats);
    const uJson = JSON.stringify(achievements);
    const pJson = JSON.stringify(Array.isArray(body.pinned) ? body.pinned.slice(0, 4) : []);

    MEM_STORE.gameProfiles.set(`${pid}|${gid}`, {
      player_id: pid,
      game_id: gid,
      stats_json: sJson,
      gamerscore: achievement_score,
      unlocked_json: uJson,
      pinned_json: pJson,
      updated_at: new Date().toISOString()
    });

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
      ).bind(pid, gid, sJson, achievement_score, uJson, pJson).run();
    }

    const updatedAll = await loadPlayerGameProfiles(db, pid);
    const vidmasterRecon = computeVidmasterReconStatus(updatedAll);

    return jsonResponse({
      ok: true,
      action,
      player_id: pid,
      game_id: gid,
      gamerscore: achievement_score,
      achievements,
      stats: mergedStats,
      vidmaster_recon: vidmasterRecon
    });
  }

  return jsonResponse({ ok: false, error: `Unknown action: ${action}` }, 400);
}
