/**
 * Cloudflare Pages Function — /api/social (FaberCE v2.22.0)
 * 1:1 backend for MCC Social Roster ([F10]), Multi-Channel Chat (Global/Clan/Friends/DM),
 * Live Invites, Lobby Cosmetic Sync, and Remote Profile Inspection (faber_social.c).
 *
 * Auth: Every POST requires EITHER a valid Web Session Bearer token owning `player_id`
 * OR a valid HMAC-SHA256 game client signature (`X-Faber-*`).
 *
 * IMPORTANT: faber_social.c parses boolean-like fields (`online`, `joinable`,
 * `incoming`) with j_long(), so those MUST always be serialized as integers (1 or 0).
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  nowSec,
  ensureSecuritySchema,
  resolveAccountByToken,
  verifyGameClientRequest,
  normalizePresenceGame,
  normalizeChatRoom,
  normalizeGameId
} from "../_lib/security.js";

const MEM_SOCIAL = {
  presence: MEM_STORE.presence, // shared with stats.js
  friends: new Map(),           // "A|B" -> { user_a, user_b, status, requester_id, created_at }
  messages: [],                 // { id, channel, sender_id, sender_name, target_id, country_idx, body, join_code, ts }
  invites: [],                  // { id, from_id, from_name, to_id, map_mode, join_address, acked, created_at }
  nextMsgId: 1,
  nextInvId: 1
};

function pairKey(a, b) {
  const x = String(a || "").trim().toUpperCase();
  const y = String(b || "").trim().toUpperCase();
  return x < y ? [x, y] : [y, x];
}

function sanitizeEmblem(raw) {
  const e = (raw && typeof raw === "object") ? raw : {};
  return {
    fg: Math.max(0, Math.min(195, Number(e.fg ?? e.foreground ?? 0))),
    bg: Math.max(0, Math.min(15, Number(e.bg ?? e.background ?? 1))),
    toggle: Number(e.toggle ?? e.secondary_layer ?? 1) ? 1 : 0,
    c1: Math.max(0, Math.min(17, Number(e.c1 ?? e.primary_color ?? 0))),
    c2: Math.max(0, Math.min(17, Number(e.c2 ?? e.secondary_color ?? 0))),
    c3: Math.max(0, Math.min(17, Number(e.c3 ?? e.background_color ?? 0))),
    nameplate: Math.max(0, Math.min(511, Number(e.nameplate ?? 0)))
  };
}

function sanitizeArmor(raw) {
  const a = (raw && typeof raw === "object") ? raw : {};
  const regs = Array.isArray(a.regions) ? a.regions.slice(0, 8).map((x) => Number(x || 0)) : [0, 0, 0, 0, 0, 0, 0, 0];
  while (regs.length < 8) regs.push(0);
  return {
    species: Number(a.species ?? 0),
    elite_preset: Number(a.elite_preset ?? 0),
    spartan_preset: Number(a.spartan_preset ?? 0),
    primary_color: Number(a.primary_color ?? 0),
    secondary_color: Number(a.secondary_color ?? 0),
    visor_color: Number(a.visor_color ?? 4),
    visor_style: Math.max(0, Math.min(15, Number(a.visor_style ?? 0))),
    armor_fx: Math.max(0, Math.min(15, Number(a.armor_fx ?? 0))),
    weapon_skin: Math.max(0, Math.min(15, Number(a.weapon_skin ?? 0))),
    armor_skin: Math.max(0, Math.min(15, Number(a.armor_skin ?? 0))),
    regions: regs
  };
}

function safeJsonParse(str, fallback) {
  try {
    return str ? JSON.parse(str) : fallback;
  } catch (_) {
    return fallback;
  }
}

function normalizePresenceStatus(raw) {
  const s = String(raw || "online").trim().toLowerCase();
  if (s === "away" || s === "idle") return "away";
  if (s === "offline" || s === "invisible" || s === "appear_offline") return "offline";
  return "online";
}

async function ensureSocialTables(db) {
  if (!db) return;
  await ensureSecuritySchema(db);
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS social_presence (
         player_id TEXT PRIMARY KEY,
         gamertag TEXT DEFAULT '',
         friend_code TEXT DEFAULT '',
         activity TEXT DEFAULT 'Online',
         presence_status TEXT DEFAULT 'online',
         join_address TEXT DEFAULT '',
         players_cur INTEGER DEFAULT 1,
         players_max INTEGER DEFAULT 1,
         country_idx INTEGER DEFAULT 0,
         clan_tag TEXT DEFAULT '',
         active_game TEXT DEFAULT 'faberce',
         game_detail TEXT DEFAULT '',
         emblem_json TEXT DEFAULT '{}',
         armor_json TEXT DEFAULT '{}',
         last_seen_ts INTEGER DEFAULT 0
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS social_friends (
         user_a TEXT NOT NULL,
         user_b TEXT NOT NULL,
         status TEXT DEFAULT 'pending',
         requester_id TEXT NOT NULL,
         created_at INTEGER DEFAULT 0,
         PRIMARY KEY (user_a, user_b)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS social_messages (
         id INTEGER PRIMARY KEY AUTOINCREMENT,
         channel INTEGER DEFAULT 0,
         sender_id TEXT NOT NULL,
         sender_name TEXT DEFAULT '',
         target_id TEXT DEFAULT '',
         country_idx INTEGER DEFAULT 0,
         clan_tag TEXT DEFAULT '',
         room TEXT DEFAULT 'global',
         body TEXT NOT NULL,
         join_code TEXT DEFAULT '',
         ts INTEGER NOT NULL
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS social_invites (
         id INTEGER PRIMARY KEY AUTOINCREMENT,
         from_id TEXT NOT NULL,
         from_name TEXT DEFAULT '',
         to_id TEXT NOT NULL,
         game_id TEXT DEFAULT 'faberce',
         map_mode TEXT DEFAULT '',
         join_address TEXT DEFAULT '',
         acked INTEGER DEFAULT 0,
         created_at INTEGER NOT NULL
       )`
    )
  ]);
  for (const stmt of [
    "ALTER TABLE social_presence ADD COLUMN clan_tag TEXT DEFAULT ''",
    "ALTER TABLE social_presence ADD COLUMN presence_status TEXT DEFAULT 'online'",
    "ALTER TABLE social_presence ADD COLUMN active_game TEXT DEFAULT 'faberce'",
    "ALTER TABLE social_presence ADD COLUMN game_detail TEXT DEFAULT ''",
    "ALTER TABLE social_messages ADD COLUMN clan_tag TEXT DEFAULT ''",
    "ALTER TABLE social_messages ADD COLUMN room TEXT DEFAULT 'global'",
    "ALTER TABLE social_invites ADD COLUMN game_id TEXT DEFAULT 'faberce'"
  ]) {
    try {
      await db.prepare(stmt).run();
    } catch (_) {
      // Column already exists on migrated D1 databases
    }
  }
}

function computeMccRankBasic(xp) {
  const tiers = [
    3000, 4000, 6000, 8000, 11000, 14000, 17000, 21000, 26000, 30000,
    35000, 40000, 46000, 52000, 58000, 64000, 71000, 78000, 85000, 92000,
    100000, 106000, 111000, 117000, 123000, 129000, 136000, 144000, 152000, 160000
  ];
  let rem = Math.max(0, Number(xp || 0));
  for (let r = 0; r < tiers.length; r++) {
    if (rem < tiers[r]) return { tour: 1, rank: r + 1 };
    rem -= tiers[r];
  }
  return { tour: 2, rank: Math.min(30, 1 + Math.floor(rem / 25000)) };
}

const ACHIEVEMENT_KEY_ORDER = [
  "camp_a10", "camp_a30", "camp_a50", "camp_b30", "camp_b40",
  "camp_c10", "camp_c20", "camp_c40", "camp_d20", "camp_d40",
  "lvl_normal", "lvl_heroic", "lvl_legendary",
  "camp_complete", "camp_normal", "camp_heroic", "camp_legendary",
  "ff_first_set", "ff_set_a10", "ff_set_a30", "ff_set_a50", "ff_set_b30",
  "ff_set_b40", "ff_set_c10", "ff_set_c20", "ff_set_c40", "ff_set_d20", "ff_set_d40",
  "skull_iron", "skull_mythic", "skull_boom", "skull_bandanna", "skull_fog",
  "skull_famine", "skull_black_eye", "skull_eye_patch", "skull_recession", "skull_malfunction",
  "skull_elite_hunter", "skull_collector"
];

function buildRemoteProfile(playerId, spartanPayload, presRow) {
  const p = spartanPayload || {};
  const c = p.career || {};
  const vis = String(p.visibility || "public").toLowerCase();
  if (vis === "private") {
    return {
      player_id: playerId,
      gamertag: String(p.gamertag || "Private Spartan"),
      friend_code: "",
      clan_tag: "",
      activity: "Private Profile",
      online: 0,
      private: 1,
      country_idx: 0,
      total_kills: 0,
      total_deaths: 0,
      total_assists: 0,
      total_headshots: 0,
      total_matches: 0,
      total_seconds: 0,
      best_spree: 0,
      ranked_wins: 0,
      ranked_losses: 0,
      achievement_score: 0,
      achievements_unlocked: 0,
      achievements_lo: 0,
      achievements_hi: 0,
      total_medals: 0,
      career_xp: 0,
      career_level: 1,
      mcc_tour: 1,
      mcc_rank: 1,
      ranked_rank_index: 0,
      ranked_points: 0,
      ed25519_pubkey: "",
      emblem: sanitizeEmblem({}),
      armor_loadout: sanitizeArmor({}),
      weapon_kills: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
    };
  }
  const t = nowSec();
  const rawStatus = normalizePresenceStatus(presRow && presRow.presence_status);
  const online = (presRow && (t - Number(presRow.last_seen_ts || 0) <= 90) && rawStatus !== "offline") ? 1 : 0;
  const status = online ? rawStatus : "offline";
  const ach = p.achievements && typeof p.achievements === "object" ? p.achievements : {};
  let achLo = (Number(p.achievements_lo ?? c.achievements_lo ?? 0)) >>> 0;
  let achHi = (Number(p.achievements_hi ?? c.achievements_hi ?? 0)) >>> 0;
  for (let idx = 0; idx < ACHIEVEMENT_KEY_ORDER.length; idx++) {
    const key = ACHIEVEMENT_KEY_ORDER[idx];
    if (Number(ach[key] || 0) > 0) {
      if (idx < 32) achLo = (achLo | (1 << idx)) >>> 0;
      else achHi = (achHi | (1 << (idx - 32))) >>> 0;
    }
  }
  let achUnlocked = 0;
  for (let idx = 0; idx < ACHIEVEMENT_KEY_ORDER.length; idx++) {
    const bitSet = idx < 32 ? ((achLo >>> idx) & 1) : ((achHi >>> (idx - 32)) & 1);
    if (bitSet) achUnlocked++;
  }
  const medals = p.medals && typeof p.medals === "object"
    ? (Array.isArray(p.medals) ? p.medals : Object.values(p.medals))
    : [];
  const mpMedals = p.mp_medals && typeof p.mp_medals === "object"
    ? (Array.isArray(p.mp_medals) ? p.mp_medals : Object.values(p.mp_medals))
    : [];
  const totalMedals = medals.reduce((s, v) => s + Number(v || 0), 0) +
                      mpMedals.reduce((s, v) => s + Number(v || 0), 0);
  const careerXp = Number(p.career_xp ?? c.career_xp ?? 0);
  const rk = computeMccRankBasic(careerXp);
  const mccTour = Number(p.mcc_tour || rk.tour);
  const mccRank = Number(p.mcc_rank_in_tour || rk.rank);
  const careerLevel = Math.max(1, (mccTour - 1) * 30 + mccRank);
  const pts = Math.max(0, Math.min(100, Number(p.ranked_points ?? c.ranked_points ?? 0)));
  const weaponKills = Array.isArray(p.weapon_kills || c.weapon_kills)
    ? (p.weapon_kills || c.weapon_kills).slice(0, 10).map((x) => Number(x || 0))
    : [0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
  while (weaponKills.length < 10) weaponKills.push(0);
  const presEmblem = presRow && presRow.emblem_json ? safeJsonParse(presRow.emblem_json, null) : null;
  const presArmor = presRow && presRow.armor_json ? safeJsonParse(presRow.armor_json, null) : null;

  return {
    player_id: playerId,
    gamertag: String((presRow && presRow.gamertag) || p.gamertag || "Spartan"),
    friend_code: String((presRow && presRow.friend_code) || p.friend_code || `FBR-${playerId.slice(-4)}`),
    clan_tag: String((presRow && presRow.clan_tag) || p.clan_tag || ""),
    activity: online ? String((presRow && presRow.activity) || (status === "away" ? "Away" : "Online")) : "Offline",
    active_game: online ? normalizePresenceGame((presRow && presRow.active_game) || "faberce") : "",
    game_detail: online ? String((presRow && presRow.game_detail) || "") : "",
    online,
    status,
    private: 0,
    country_idx: Number(presRow ? presRow.country_idx : (p.country_code_idx ?? 0)),
    // Public remote inspection withholds kills/deaths & K/D (owner views privately)
    total_kills: 0,
    total_deaths: 0,
    total_assists: Number(c.total_assists || 0),
    total_headshots: 0,
    total_matches: Number(c.total_matches || 0),
    total_seconds: Number(c.total_seconds || 0),
    best_spree: Number(c.best_kill_spree || 0),
    ranked_wins: Number(c.ranked_wins || 0),
    ranked_losses: Number(c.ranked_losses || 0),
    achievement_score: Number(p.achievement_score || 0),
    achievements_unlocked: achUnlocked,
    achievements_lo: achLo,
    achievements_hi: achHi,
    total_medals: totalMedals,
    career_xp: careerXp,
    career_level: careerLevel,
    mcc_tour: mccTour,
    mcc_rank: mccRank,
    ranked_rank_index: Math.min(41, Math.floor(pts / 2.4)),
    ranked_points: pts,
    ed25519_pubkey: String(p.ed25519_pubkey || ""),
    emblem: sanitizeEmblem(presEmblem || p.emblem),
    armor_loadout: sanitizeArmor(presArmor || p.armor_loadout),
    weapon_kills: weaponKills
  };
}

async function authorizeSocialPost(request, env, rawBody, playerId) {
  const authHdr = request.headers.get("Authorization") || "";
  let bearerToken = authHdr.replace(/^Bearer\s+/i, "").trim();
  if (!bearerToken) {
    const parsed = safeJsonParse(rawBody, {});
    if (parsed && parsed.token) bearerToken = String(parsed.token).trim();
  }

  if (bearerToken) {
    const acc = await resolveAccountByToken(env, bearerToken);
    if (!acc) {
      return { ok: false, status: 401, error: "Invalid session token." };
    }
    const pidUpper = String(playerId || "").trim().toUpperCase();
    const ownsPid =
      !pidUpper ||
      pidUpper === String(acc.user_id || "").toUpperCase() ||
      (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pidUpper);
    if (!ownsPid) {
      return { ok: false, status: 401, error: "Session token does not own target player_id." };
    }
    return { ok: true, via: "bearer", account: acc };
  }

  const sigCheck = await verifyGameClientRequest(request, env, "/api/social", rawBody, playerId);
  if (!sigCheck.ok || sigCheck.mode === "legacy") {
    return {
      ok: false,
      status: 401,
      error: sigCheck.error || "Authentication required (Bearer session or signed X-Faber-* headers)."
    };
  }
  return { ok: true, via: sigCheck.mode };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { request, env } = context;
  const url = new URL(request.url);
  const action = String(url.searchParams.get("action") || "poll").toLowerCase();
  const db = env.DB || null;

  try {
    if (db) await ensureSocialTables(db);

    if (action === "profile") {
      const targetId = String(url.searchParams.get("target_id") || "").trim().toUpperCase();
      if (!targetId) return jsonResponse({ ok: false, error: "target_id required" }, 400);

      let spPayload = null;
      let presRow = null;
      if (db) {
        const sp = await db.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(targetId).first();
        if (sp && sp.payload_json) spPayload = safeJsonParse(sp.payload_json, null);
        presRow = await db.prepare("SELECT * FROM social_presence WHERE player_id = ?1").bind(targetId).first();
      } else {
        presRow = MEM_SOCIAL.presence.get(targetId) || null;
      }

      return jsonResponse({
        ok: true,
        profile: buildRemoteProfile(targetId, spPayload, presRow)
      });
    }

    const playerId = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    const clanTag = String(url.searchParams.get("clan_tag") || "").trim().toUpperCase().replace(/[^A-Z0-9_-]/g, "").slice(0, 6);
    const reqRoomRaw = String(url.searchParams.get("room") || "all").trim().toLowerCase();
    const reqRoom = (reqRoomRaw === "all" || !reqRoomRaw) ? "all" : normalizeChatRoom(reqRoomRaw);
    const since = Math.max(0, Number(url.searchParams.get("since") || 0));
    const lobbyCsv = String(url.searchParams.get("lobby_names") || "").trim();
    const t = nowSec();
    const onlineThreshold = t - 90;

    let onlineCount = 0;
    const onlinePlayers = [];
    const friends = [];
    const requests = [];
    let messages = [];
    let invites = [];
    const lobbyCosmetics = [];

    const formatFriendFromPres = (peerId, pr) => {
      const rawStatus = normalizePresenceStatus(pr && pr.presence_status);
      const isFresh = pr && Number(pr.last_seen_ts || 0) >= onlineThreshold;
      const isOnline = (isFresh && rawStatus !== "offline") ? 1 : 0;
      const statusStr = isOnline ? rawStatus : "offline";
      const statusCode = !isOnline ? 0 : (rawStatus === "away" ? 2 : 1);
      const addr = (isOnline && pr) ? String(pr.join_address || "") : "";
      const pCur = pr ? Number(pr.players_cur || 1) : 1;
      const pMax = pr ? Number(pr.players_max || 1) : 1;
      return {
        player_id: peerId,
        gamertag: (pr && pr.gamertag) ? String(pr.gamertag) : peerId,
        friend_code: (pr && pr.friend_code) ? String(pr.friend_code) : `FBR-${peerId.slice(-4)}`,
        activity: isOnline ? String((pr && pr.activity) || (rawStatus === "away" ? "Away" : "Online")) : "Offline",
        active_game: isOnline ? normalizePresenceGame((pr && pr.active_game) || "faberce") : "",
        game_detail: isOnline ? String((pr && pr.game_detail) || "") : "",
        status: statusStr,
        status_code: statusCode,
        clan_tag: pr ? String(pr.clan_tag || "") : "",
        join_address: addr,
        online: isOnline,
        joinable: (isOnline && rawStatus === "online" && addr && pCur < pMax) ? 1 : 0,
        country_idx: pr ? Number(pr.country_idx || 0) : 0,
        players_cur: pCur,
        players_max: pMax,
        emblem: sanitizeEmblem(pr ? safeJsonParse(pr.emblem_json, {}) : {}),
        armor_loadout: sanitizeArmor(pr ? safeJsonParse(pr.armor_json, {}) : {})
      };
    };

    if (db) {
      const cntRow = await db.prepare(
        "SELECT COUNT(*) AS cnt FROM social_presence WHERE last_seen_ts >= ?1 AND COALESCE(presence_status, 'online') != 'offline'"
      ).bind(onlineThreshold).first();
      onlineCount = Number((cntRow && cntRow.cnt) || 0);

      const onRes = await db.prepare(
        `SELECT * FROM social_presence
         WHERE last_seen_ts >= ?1 AND COALESCE(presence_status, 'online') != 'offline'
         ORDER BY CASE WHEN COALESCE(presence_status, 'online') = 'online' THEN 0 ELSE 1 END, last_seen_ts DESC
         LIMIT 48`
      ).bind(onlineThreshold).all();
      for (const pr of onRes.results || []) {
        onlinePlayers.push(formatFriendFromPres(String(pr.player_id || "").toUpperCase(), pr));
      }

      let myJoinAddr = "";
      if (playerId) {
        const me = await db.prepare("SELECT join_address FROM social_presence WHERE player_id = ?1").bind(playerId).first();
        myJoinAddr = me ? String(me.join_address || "") : "";

        const frRes = await db.prepare(
          "SELECT user_a, user_b, status, requester_id FROM social_friends WHERE user_a = ?1 OR user_b = ?1"
        ).bind(playerId).all();

        for (const r of frRes.results || []) {
          const peerId = r.user_a === playerId ? r.user_b : r.user_a;
          const pr = await db.prepare("SELECT * FROM social_presence WHERE player_id = ?1").bind(peerId).first();
          if (r.status === "accepted") {
            friends.push(formatFriendFromPres(peerId, pr));
          } else if (r.status === "pending" && r.requester_id !== playerId) {
            requests.push({
              player_id: peerId,
              gamertag: (pr && pr.gamertag) ? String(pr.gamertag) : peerId,
              friend_code: (pr && pr.friend_code) ? String(pr.friend_code) : `FBR-${peerId.slice(-4)}`,
              incoming: 1
            });
          }
        }

        const friendIds = new Set(friends.map((f) => String(f.player_id || "").toUpperCase()));
        const effectiveClan = clanTag || String((await db.prepare("SELECT clan_tag FROM social_presence WHERE player_id = ?1").bind(playerId).first())?.clan_tag || "").toUpperCase();

        const msgRes = await db.prepare(
          `SELECT id, channel, room, sender_id, sender_name, target_id, country_idx, clan_tag, body, join_code, ts
           FROM social_messages
           WHERE id > ?1 AND (
             channel = 0 OR
             (channel = 1 AND (?2 != '' AND join_code = ?2)) OR
             (channel = 2 AND (sender_id = ?3 OR target_id = ?3)) OR
             (channel = 3 AND (?4 != '' AND upper(clan_tag) = ?4)) OR
             channel = 4 OR
             (channel = 5 AND (?5 = 'all' OR COALESCE(room, 'global') = ?5))
           )
           ORDER BY id DESC LIMIT 96`
        ).bind(since, myJoinAddr, playerId, effectiveClan, reqRoom).all();
        messages = (msgRes.results || [])
          .filter((m) => Number(m.channel) !== 4 || m.sender_id === playerId || friendIds.has(String(m.sender_id || "").toUpperCase()))
          .slice(0, 48)
          .reverse();

        const invRes = await db.prepare(
          "SELECT id, from_id, from_name, game_id, map_mode, join_address FROM social_invites WHERE to_id = ?1 AND acked = 0 ORDER BY id DESC LIMIT 5"
        ).bind(playerId).all();
        invites = invRes.results || [];
      } else {
        const msgRes = await db.prepare(
          `SELECT id, channel, room, sender_id, sender_name, target_id, country_idx, clan_tag, body, join_code, ts
           FROM social_messages
           WHERE id > ?1 AND (
             channel = 0 OR
             (channel = 5 AND (?2 = 'all' OR COALESCE(room, 'global') = ?2))
           )
           ORDER BY id DESC LIMIT 48`
        ).bind(since, reqRoom).all();
        messages = (msgRes.results || []).reverse();
      }

      // Enrich returned messages with sender_emblem (including nameplate ID)
      const senderCache = new Map();
      for (const m of messages) {
        const sid = String(m.sender_id || "").toUpperCase();
        if (!sid) continue;
        if (!senderCache.has(sid)) {
          const pr = await db.prepare("SELECT emblem_json FROM social_presence WHERE player_id = ?1").bind(sid).first();
          senderCache.set(sid, sanitizeEmblem(pr ? safeJsonParse(pr.emblem_json, {}) : {}));
        }
        m.sender_emblem = senderCache.get(sid);
      }

      if (lobbyCsv) {
        const names = lobbyCsv.split(",").map((s) => s.trim().toLowerCase()).filter(Boolean).slice(0, 16);
        for (const nm of names) {
          const pr = await db.prepare("SELECT gamertag, armor_json FROM social_presence WHERE lower(gamertag) = ?1 LIMIT 1")
            .bind(nm).first();
          if (pr) {
            lobbyCosmetics.push({
              gamertag: String(pr.gamertag),
              armor_loadout: sanitizeArmor(safeJsonParse(pr.armor_json, {}))
            });
          }
        }
      }
    } else {
      const visiblePres = [];
      for (const pr of MEM_SOCIAL.presence.values()) {
        if (Number(pr.last_seen_ts || 0) >= onlineThreshold && normalizePresenceStatus(pr.presence_status) !== "offline") {
          onlineCount++;
          visiblePres.push(pr);
        }
      }
      visiblePres.sort((a, b) => {
        const ao = normalizePresenceStatus(a.presence_status) === "online" ? 0 : 1;
        const bo = normalizePresenceStatus(b.presence_status) === "online" ? 0 : 1;
        if (ao !== bo) return ao - bo;
        return Number(b.last_seen_ts || 0) - Number(a.last_seen_ts || 0);
      });
      for (const pr of visiblePres.slice(0, 48)) {
        onlinePlayers.push(formatFriendFromPres(String(pr.player_id || "").toUpperCase(), pr));
      }
      if (playerId) {
        for (const r of MEM_SOCIAL.friends.values()) {
          if (r.user_a !== playerId && r.user_b !== playerId) continue;
          const peerId = r.user_a === playerId ? r.user_b : r.user_a;
          const pr = MEM_SOCIAL.presence.get(peerId) || null;
          if (r.status === "accepted") friends.push(formatFriendFromPres(peerId, pr));
          else if (r.status === "pending" && r.requester_id !== playerId) {
            requests.push({
              player_id: peerId,
              gamertag: (pr && pr.gamertag) || peerId,
              friend_code: (pr && pr.friend_code) || `FBR-${peerId.slice(-4)}`,
              incoming: 1
            });
          }
        }
      }
      const friendIds = new Set(friends.map((f) => String(f.player_id || "").toUpperCase()));
      const myPres = playerId ? (MEM_SOCIAL.presence.get(playerId) || null) : null;
      const effectiveClan = clanTag || String((myPres && myPres.clan_tag) || "").toUpperCase();
      messages = MEM_SOCIAL.messages
        .filter((m) =>
          m.id > since && (
            m.channel === 0 ||
            (playerId && m.channel === 2 && (m.sender_id === playerId || m.target_id === playerId)) ||
            (effectiveClan && m.channel === 3 && String(m.clan_tag || "").toUpperCase() === effectiveClan) ||
            (playerId && m.channel === 4 && (m.sender_id === playerId || friendIds.has(String(m.sender_id || "").toUpperCase()))) ||
            (m.channel === 5 && (reqRoom === "all" || normalizeChatRoom(m.room || "global") === reqRoom))
          )
        )
        .slice(-48)
        .map((m) => {
          const pr = MEM_SOCIAL.presence.get(String(m.sender_id || "").toUpperCase()) || null;
          return {
            ...m,
            sender_emblem: sanitizeEmblem(pr ? safeJsonParse(pr.emblem_json, {}) : {})
          };
        });
      if (playerId) {
        invites = MEM_SOCIAL.invites.filter((iv) => iv.to_id === playerId && !iv.acked).slice(-5);
      }
      if (lobbyCsv) {
        const names = new Set(lobbyCsv.split(",").map((s) => s.trim().toLowerCase()).filter(Boolean));
        for (const pr of MEM_SOCIAL.presence.values()) {
          if (names.has(String(pr.gamertag || "").toLowerCase())) {
            lobbyCosmetics.push({ gamertag: pr.gamertag, armor_loadout: sanitizeArmor(safeJsonParse(pr.armor_json, {})) });
          }
        }
      }
    }

    return jsonResponse({
      ok: true,
      online_count: onlineCount,
      online_players: onlinePlayers,
      friends,
      requests,
      messages,
      invites,
      lobby_cosmetics: lobbyCosmetics
    });
  } catch (err) {
    return jsonResponse({ ok: false, error: err.message }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  const db = env.DB || null;
  try {
    if (db) await ensureSocialTables(db);
    const rawBody = await request.text();
    let body = {};
    try {
      body = rawBody ? JSON.parse(rawBody) : {};
    } catch (_) {
      return jsonResponse({ ok: false, error: "Invalid JSON body" }, 400);
    }

    const action = String(body.action || "").trim().toLowerCase();
    const playerId = String(body.player_id || "").trim().toUpperCase().slice(0, 24);
    const gamertag = String(body.gamertag || "Spartan").trim().slice(0, 32);
    const t = nowSec();

    const authRes = await authorizeSocialPost(request, env, rawBody, playerId);
    if (!authRes.ok) {
      return jsonResponse({ ok: false, error: authRes.error }, authRes.status || 401);
    }

    if (action === "heartbeat") {
      if (!playerId) return jsonResponse({ ok: false, error: "player_id required" }, 400);
      const friendCode = String(body.friend_code || `FBR-${playerId.slice(-4)}`).trim().slice(0, 16);
      const presStatus = normalizePresenceStatus(body.status ?? body.presence_status);
      const rawActivity = String(body.activity || "Online").trim().slice(0, 80);
      const activity = (presStatus === "offline") ? "Offline" : rawActivity;
      const joinAddr = (presStatus === "offline") ? "" : String(body.join_address || "").trim().slice(0, 64);
      const pCur = Number(body.players_cur || 1);
      const pMax = Number(body.players_max || 1);
      const cIdx = Number(body.country_idx || 0);
      const clanTag = String(body.clan_tag || "").trim().toUpperCase().replace(/[^A-Z0-9_-]/g, "").slice(0, 6);
      const activeGame = (presStatus === "offline") ? "" : normalizePresenceGame(body.active_game || "faberce");
      const gameDetail = (presStatus === "offline") ? "" : String(body.game_detail || "").trim().slice(0, 96);
      const emblemJson = JSON.stringify(sanitizeEmblem(body.emblem));
      const armorJson = JSON.stringify(sanitizeArmor(body.armor_loadout));

      if (db) {
        await db.prepare(
          `INSERT INTO social_presence (player_id, gamertag, friend_code, activity, presence_status, join_address, players_cur, players_max, country_idx, clan_tag, active_game, game_detail, emblem_json, armor_json, last_seen_ts)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15)
           ON CONFLICT(player_id) DO UPDATE SET
             gamertag = excluded.gamertag,
             friend_code = excluded.friend_code,
             activity = excluded.activity,
             presence_status = excluded.presence_status,
             join_address = excluded.join_address,
             players_cur = excluded.players_cur,
             players_max = excluded.players_max,
             country_idx = excluded.country_idx,
             clan_tag = excluded.clan_tag,
             active_game = excluded.active_game,
             game_detail = excluded.game_detail,
             emblem_json = excluded.emblem_json,
             armor_json = excluded.armor_json,
             last_seen_ts = excluded.last_seen_ts`
        )
          .bind(playerId, gamertag, friendCode, activity, presStatus, joinAddr, pCur, pMax, cIdx, clanTag, activeGame, gameDetail, emblemJson, armorJson, t)
          .run();

        if ((body.emblem && typeof body.emblem === "object") || (body.armor_loadout && typeof body.armor_loadout === "object") || body.country_idx !== undefined || body.clan_tag !== undefined) {
          const spRow = await db.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(playerId).first();
          if (spRow && spRow.payload_json) {
            const spPayload = safeJsonParse(spRow.payload_json, null);
            if (spPayload && typeof spPayload === "object") {
              if (body.emblem && typeof body.emblem === "object") spPayload.emblem = sanitizeEmblem(body.emblem);
              if (body.armor_loadout && typeof body.armor_loadout === "object") spPayload.armor_loadout = sanitizeArmor(body.armor_loadout);
              if (body.country_idx !== undefined) spPayload.country_code_idx = cIdx;
              if (body.clan_tag !== undefined) spPayload.clan_tag = clanTag;
              await db.prepare("UPDATE spartan_profiles SET payload_json = ?1, updated_at = ?2 WHERE player_id = ?3")
                .bind(JSON.stringify(spPayload), t, playerId)
                .run();
            }
          }
        }
      } else {
        MEM_SOCIAL.presence.set(playerId, {
          player_id: playerId, gamertag, friend_code: friendCode, activity, presence_status: presStatus, join_address: joinAddr,
          players_cur: pCur, players_max: pMax, country_idx: cIdx, clan_tag: clanTag, active_game: activeGame, game_detail: gameDetail,
          emblem_json: emblemJson, armor_json: armorJson, last_seen_ts: t
        });
      }
      return jsonResponse({ ok: true, status: presStatus, active_game: activeGame });
    }

    if (action === "chat_send") {
      const msgText = String(body.body || "").trim().slice(0, 180);
      if (!playerId || !msgText) return jsonResponse({ ok: false, error: "player_id and body required" }, 400);
      const ch = Math.max(0, Math.min(5, Number(body.channel || 0)));
      const roomSlug = ch === 5 ? normalizeChatRoom(body.room || "global") : "global";
      let targetId = String(body.target_id || "").trim().slice(0, 32);
      const cIdx = Number(body.country_idx || 0);
      const clanTag = String(body.clan_tag || "").trim().toUpperCase().replace(/[^A-Z0-9_-]/g, "").slice(0, 6);
      if (ch === 3 && !clanTag) {
        return jsonResponse({ ok: false, error: "Set a Clan Tag before sending Clan chat." }, 400);
      }
      let joinCode = "";

      if (db) {
        if (ch === 1) {
          const me = await db.prepare("SELECT join_address FROM social_presence WHERE player_id = ?1").bind(playerId).first();
          joinCode = me ? String(me.join_address || "") : "";
        } else if (ch === 2 && targetId) {
          const match = await db.prepare(
            "SELECT player_id FROM social_presence WHERE upper(player_id) = ?1 OR upper(friend_code) = ?1 OR lower(gamertag) = ?2 LIMIT 1"
          ).bind(targetId.toUpperCase(), targetId.toLowerCase()).first();
          if (match) targetId = String(match.player_id);
        }
        await db.prepare(
          `INSERT INTO social_messages (channel, room, sender_id, sender_name, target_id, country_idx, clan_tag, body, join_code, ts)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)`
        ).bind(ch, roomSlug, playerId, gamertag, targetId.toUpperCase(), cIdx, clanTag, msgText, joinCode, t).run();
      } else {
        MEM_SOCIAL.messages.push({
          id: MEM_SOCIAL.nextMsgId++, channel: ch, room: roomSlug, sender_id: playerId, sender_name: gamertag,
          target_id: targetId.toUpperCase(), country_idx: cIdx, clan_tag: clanTag, body: msgText, join_code: joinCode, ts: t
        });
        if (MEM_SOCIAL.messages.length > 200) MEM_SOCIAL.messages.shift();
      }
      return jsonResponse({ ok: true, channel: ch, room: roomSlug });
    }

    if (action === "friend_request") {
      const targetRaw = String(body.target || "").trim();
      if (!playerId || !targetRaw) return jsonResponse({ ok: false, error: "target required" }, 400);
      let targetId = "";

      if (db) {
        const row = await db.prepare(
          `SELECT player_id FROM social_presence
           WHERE upper(player_id) = ?1 OR upper(friend_code) = ?1 OR lower(gamertag) = ?2
           LIMIT 1`
        ).bind(targetRaw.toUpperCase(), targetRaw.toLowerCase()).first();
        if (row) targetId = String(row.player_id).toUpperCase();
        else {
          const sp = await db.prepare(
            "SELECT player_id FROM spartan_profiles WHERE upper(player_id) = ?1 OR lower(gamertag) = ?2 LIMIT 1"
          ).bind(targetRaw.toUpperCase(), targetRaw.toLowerCase()).first();
          if (sp) targetId = String(sp.player_id).toUpperCase();
        }
        if (!targetId || targetId === playerId) {
          return jsonResponse({ ok: false, error: "Target Spartan not found online or recently synced." }, 404);
        }
        const [a, b] = pairKey(playerId, targetId);
        await db.prepare(
          `INSERT INTO social_friends (user_a, user_b, status, requester_id, created_at)
           VALUES (?1, ?2, 'pending', ?3, ?4)
           ON CONFLICT(user_a, user_b) DO UPDATE SET
             status = CASE WHEN social_friends.status = 'accepted' THEN 'accepted' ELSE 'pending' END,
             requester_id = excluded.requester_id`
        ).bind(a, b, playerId, t).run();
      } else {
        for (const pr of MEM_SOCIAL.presence.values()) {
          if (
            pr.player_id === targetRaw.toUpperCase() ||
            String(pr.friend_code || "").toUpperCase() === targetRaw.toUpperCase() ||
            String(pr.gamertag || "").toLowerCase() === targetRaw.toLowerCase()
          ) {
            targetId = pr.player_id;
            break;
          }
        }
        if (!targetId || targetId === playerId) return jsonResponse({ ok: false, error: "Target not found" }, 404);
        const [a, b] = pairKey(playerId, targetId);
        MEM_SOCIAL.friends.set(`${a}|${b}`, { user_a: a, user_b: b, status: "pending", requester_id: playerId, created_at: t });
      }
      return jsonResponse({ ok: true, target_id: targetId });
    }

    if (action === "friend_respond") {
      const fromId = String(body.from_id || "").trim().toUpperCase();
      const accept = Boolean(body.accept);
      if (!playerId || !fromId) return jsonResponse({ ok: false, error: "from_id required" }, 400);
      const [a, b] = pairKey(playerId, fromId);
      if (db) {
        if (accept) {
          await db.prepare("UPDATE social_friends SET status = 'accepted' WHERE user_a = ?1 AND user_b = ?2").bind(a, b).run();
        } else {
          await db.prepare("DELETE FROM social_friends WHERE user_a = ?1 AND user_b = ?2").bind(a, b).run();
        }
      } else {
        if (accept) {
          const ex = MEM_SOCIAL.friends.get(`${a}|${b}`);
          if (ex) ex.status = "accepted";
        } else {
          MEM_SOCIAL.friends.delete(`${a}|${b}`);
        }
      }
      return jsonResponse({ ok: true, accepted: accept });
    }

    if (action === "friend_remove") {
      const targetId = String(body.target_id || "").trim().toUpperCase();
      if (!playerId || !targetId) return jsonResponse({ ok: false, error: "target_id required" }, 400);
      const [a, b] = pairKey(playerId, targetId);
      if (db) {
        await db.prepare("DELETE FROM social_friends WHERE user_a = ?1 AND user_b = ?2").bind(a, b).run();
      } else {
        MEM_SOCIAL.friends.delete(`${a}|${b}`);
      }
      return jsonResponse({ ok: true });
    }

    if (action === "invite_send") {
      const toId = String(body.to_id || "").trim().toUpperCase();
      const gameId = normalizeGameId(body.game_id || "faberce");
      const mapMode = String(body.map_mode || "FaberCE Lobby").trim().slice(0, 80);
      const joinAddr = String(body.join_address || "").trim().slice(0, 64);
      if (!playerId || !toId) return jsonResponse({ ok: false, error: "to_id required" }, 400);
      if (db) {
        await db.prepare(
          "INSERT INTO social_invites (from_id, from_name, to_id, game_id, map_mode, join_address, acked, created_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, 0, ?7)"
        ).bind(playerId, gamertag, toId, gameId, mapMode, joinAddr, t).run();
      } else {
        MEM_SOCIAL.invites.push({
          id: MEM_SOCIAL.nextInvId++, from_id: playerId, from_name: gamertag, to_id: toId,
          game_id: gameId, map_mode: mapMode, join_address: joinAddr, acked: 0, created_at: t
        });
      }
      return jsonResponse({ ok: true });
    }

    if (action === "invite_ack") {
      const invId = Number(body.invite_id || 0);
      if (db && invId > 0) {
        await db.prepare("UPDATE social_invites SET acked = 1 WHERE id = ?1 AND upper(to_id) = ?2")
          .bind(invId, playerId)
          .run();
      } else {
        const iv = MEM_SOCIAL.invites.find((x) => x.id === invId && x.to_id === playerId);
        if (iv) iv.acked = 1;
      }
      return jsonResponse({ ok: true });
    }

    return jsonResponse({ ok: false, error: "Unknown action" }, 400);
  } catch (err) {
    return jsonResponse({ ok: false, error: err.message }, 400);
  }
}
