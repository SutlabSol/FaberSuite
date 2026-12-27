/**
 * Shared Cloudflare Pages security, authentication, cryptographic signing,
 * achievement recomputation, plausibility checks, and D1 helpers for FaberCE
 * (https://halostats.cc).
 */

import { MCC_ACHIEVEMENT_POINTS, SPA_ID_TO_ACH_KEY } from "./mcc_catalog.js";

export const CORS_HEADERS = {
  "Access-Control-Allow-Origin": "https://halostats.cc",
  "Vary": "Origin",
  "Access-Control-Allow-Methods": "GET, POST, OPTIONS",
  "Access-Control-Allow-Headers": "Content-Type, Authorization, X-Admin-Key, X-Faber-Player, X-Faber-Ts, X-Faber-Enroll, X-Faber-Sig, X-Faber-PubKey, X-Faber-EdSig",
  "Content-Type": "application/json; charset=utf-8",
  "X-Content-Type-Options": "nosniff",
  "Referrer-Policy": "strict-origin-when-cross-origin"
};

export const MEM_STORE = {
  signingKeys: new Map(),      // player_id -> { player_id, secret_hex, ed25519_pubkey, first_seen_ts, last_seen_ts }
  attestations: new Map(),     // match_id -> Map<player_id, row>
  accountsByUser: new Map(),   // username_lower -> account obj
  accountsByToken: new Map(),  // session_token -> account obj
  presence: new Map(),         // player_id -> presence row
  gameProfiles: new Map(),     // "PID|game_id" -> { player_id, game_id, stats_json, gamerscore, unlocked_json, pinned_json, updated_at }
  gameArmor: new Map(),        // "PID|game_id" -> { player_id, game_id, armor_json, updated_at }
  globalIdentities: new Map(), // player_id -> { player_id, identity_json, updated_at }
  ed25519Challenges: new Map(), // nonce -> { nonce, expires_at }
  profileMetrics: new Map(),   // player_id -> { total_challenges, mcc_rank_steps, combined_gamerscore, total_matches }
  seasonsWallets: new Map(),   // owner_id -> wallet row
  seasonsLedger: new Map(),    // grant_key -> ledger row
  seasonsUnlocks: new Map(),   // "owner_id|item_id" -> unlock row
  cloudSaves: new Map(),       // "owner_id|scope" -> meta row
  cloudSaveChunks: new Map(),  // "owner_id|scope|chunk_index" -> data_b64
  socialBlocks: new Map(),     // "owner_id|target_id" -> block/mute row
  socialFriends: new Map(),    // "A|B" -> { user_a, user_b, status, requester_id, created_at }
  directMessages: [],          // direct text + voice message rows
  recentPlayers: new Map(),    // "owner_id|peer_id" -> recent player row
  playerReports: [],           // moderation report rows
  moderationActions: [],       // active & historical sanction rows
  bugReports: [],              // first-party bug report rows
  rateLimits: new Map(),       // bucket_key -> { count, reset_at }
  nextDmId: 1
};

export const FIRST_PARTY_GAME_IDS = ["faberce", "openforge", "spv3", "stubbs", "faberh2", "faberh3", "faberodst", "faberhr"];
export const EXTERNAL_GAME_IDS = ["opence", "content_evolved", "chupathingy", "mantlecs", "custom"];
export const NON_SCORING_GAME_IDS = [...EXTERNAL_GAME_IDS, "xbox", "original_xbox"];
export const VALID_PRESENCE_GAMES = [
  "faberonline", "fabersuite", "xbox", "faberce", "openforge", "spv3", "stubbs",
  "faberh2", "faberh3", "faberodst", "faberhr",
  "opence", "content_evolved", "chupathingy", "mantlecs", "custom"
];
export const VALID_CHAT_ROOMS = [
  "global", "faberce", "openforge", "spv3", "stubbs", "xbox",
  "faberh2", "faberh3", "faberodst", "faberhr",
  "opence", "content_evolved", "chupathingy", "mantlecs", "custom"
];

export function normalizeGameId(raw) {
  const s = String(raw || "faberce").trim().toLowerCase().replace(/[^a-z0-9_]/g, "");
  if (s === "1" || s === "faberce" || s === "halo" || s === "ce") return "faberce";
  if (s === "openforge" || s === "forge_studio") return "openforge";
  if (s === "spv3") return "spv3";
  if (s === "stubbs" || s === "confluence_stubbs") return "stubbs";
  if (s === "2" || s === "faberh2" || s === "halo2" || s === "h2") return "faberh2";
  if (s === "3" || s === "faberh3" || s === "halo3" || s === "h3") return "faberh3";
  if (s === "4" || s === "faberodst" || s === "halo3odst" || s === "odst") return "faberodst";
  if (s === "5" || s === "faberhr" || s === "haloreach" || s === "reach") return "faberhr";
  if (s === "opence") return "opence";
  if (s === "content_evolved" || s === "contentevolved") return "content_evolved";
  if (s === "chupathingy" || s === "chupathingyce") return "chupathingy";
  if (s === "mantlecs" || s === "mantle_cs") return "mantlecs";
  if (s === "custom" || s === "custom_exe") return "custom";
  if (s === "xbox" || s === "original_xbox" || s === "originalxbox") return "xbox";
  return s || "faberce";
}

export function isExternalGameId(raw) {
  const norm = normalizeGameId(raw);
  return NON_SCORING_GAME_IDS.includes(norm);
}

export function normalizePresenceGame(raw) {
  const norm = normalizeGameId(raw);
  if (norm === "faberonline") return "faberonline";
  if (norm === "fabersuite") return "fabersuite";
  return VALID_PRESENCE_GAMES.includes(norm) ? norm : "faberce";
}

export function normalizeChatRoom(raw) {
  const norm = normalizeGameId(raw);
  return VALID_CHAT_ROOMS.includes(norm) ? norm : "global";
}

export function jsonResponse(data, status = 200, extraHeaders = null) {
  const headers = extraHeaders ? { ...CORS_HEADERS, ...extraHeaders } : CORS_HEADERS;
  return new Response(JSON.stringify(data), { status, headers });
}

export function nowSec() {
  return Math.floor(Date.now() / 1000);
}

export function randomTokenHex(bytes = 24) {
  const arr = new Uint8Array(bytes);
  crypto.getRandomValues(arr);
  return Array.from(arr)
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
}

export async function sha256Hex(input) {
  const data = new TextEncoder().encode(String(input || ""));
  const hashBuffer = await crypto.subtle.digest("SHA-256", data);
  return Array.from(new Uint8Array(hashBuffer))
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
}

export function hexToBytes(hex) {
  const clean = String(hex || "").trim().toLowerCase();
  if (!clean || clean.length % 2 !== 0 || !/^[0-9a-f]+$/.test(clean)) return null;
  const out = new Uint8Array(clean.length / 2);
  for (let i = 0; i < out.length; i++) {
    out[i] = parseInt(clean.slice(i * 2, i * 2 + 2), 16);
  }
  return out;
}

export function normalizeEd25519Pubkey(raw) {
  const s = String(raw || "").trim().toLowerCase();
  const hex = s.startsWith("ed25519:") ? s.slice(8) : s;
  if (!/^[0-9a-f]{64}$/.test(hex)) return "";
  return `ed25519:${hex}`;
}

export async function verifyEd25519Hex(pubkeyRaw, messageStr, sigHex) {
  try {
    const pubNorm = normalizeEd25519Pubkey(pubkeyRaw);
    if (!pubNorm) return false;
    const pubBytes = hexToBytes(pubNorm.slice(8));
    const sigBytes = hexToBytes(String(sigHex || "").trim());
    if (!pubBytes || pubBytes.length !== 32 || !sigBytes || sigBytes.length !== 64) return false;
    const key = await crypto.subtle.importKey("raw", pubBytes, { name: "Ed25519" }, false, ["verify"]);
    const msgBytes = new TextEncoder().encode(String(messageStr || ""));
    return await crypto.subtle.verify("Ed25519", key, sigBytes, msgBytes);
  } catch (_) {
    return false;
  }
}

export async function hmacSha256Hex(secretStr, msgStr) {
  const enc = new TextEncoder();
  const keyData = enc.encode(String(secretStr || ""));
  const key = await crypto.subtle.importKey(
    "raw",
    keyData,
    { name: "HMAC", hash: "SHA-256" },
    false,
    ["sign"]
  );
  const sigBuf = await crypto.subtle.sign("HMAC", key, enc.encode(String(msgStr || "")));
  return Array.from(new Uint8Array(sigBuf))
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
}

export function constTimeEqual(a, b) {
  const sa = String(a || "").toLowerCase();
  const sb = String(b || "").toLowerCase();
  if (sa.length === 0 || sa.length !== sb.length) return false;
  let diff = 0;
  for (let i = 0; i < sa.length; i++) {
    diff |= sa.charCodeAt(i) ^ sb.charCodeAt(i);
  }
  return diff === 0;
}

export function constTimeEqualExact(a, b) {
  const sa = String(a || "");
  const sb = String(b || "");
  if (sa.length === 0 || sa.length !== sb.length) return false;
  let diff = 0;
  for (let i = 0; i < sa.length; i++) {
    diff |= sa.charCodeAt(i) ^ sb.charCodeAt(i);
  }
  return diff === 0;
}

export async function hashPasswordPBKDF2(password) {
  const saltBytes = new Uint8Array(16);
  crypto.getRandomValues(saltBytes);
  const saltHex = Array.from(saltBytes)
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
  const iterations = 100000;
  const keyMaterial = await crypto.subtle.importKey(
    "raw",
    new TextEncoder().encode(String(password || "")),
    "PBKDF2",
    false,
    ["deriveBits"]
  );
  const derivedBits = await crypto.subtle.deriveBits(
    {
      name: "PBKDF2",
      salt: saltBytes,
      iterations,
      hash: "SHA-256"
    },
    keyMaterial,
    256
  );
  const hashHex = Array.from(new Uint8Array(derivedBits))
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
  return `pbkdf2_sha256$${iterations}$${saltHex}$${hashHex}`;
}

export async function verifyPassword(usernameLower, password, storedHash) {
  const stored = String(storedHash || "");
  if (!stored) return { ok: false, needsUpgrade: false };

  if (stored.startsWith("pbkdf2_sha256$")) {
    const parts = stored.split("$");
    if (parts.length !== 4) return { ok: false, needsUpgrade: false };
    const iterations = Math.max(1000, Number(parts[1] || 100000));
    const saltHex = parts[2];
    const expectedHex = parts[3];
    if (!/^[0-9a-f]+$/i.test(saltHex) || saltHex.length % 2 !== 0) {
      return { ok: false, needsUpgrade: false };
    }
    const saltBytes = new Uint8Array(saltHex.length / 2);
    for (let i = 0; i < saltBytes.length; i++) {
      saltBytes[i] = parseInt(saltHex.slice(i * 2, i * 2 + 2), 16);
    }
    const keyMaterial = await crypto.subtle.importKey(
      "raw",
      new TextEncoder().encode(String(password || "")),
      "PBKDF2",
      false,
      ["deriveBits"]
    );
    const derivedBits = await crypto.subtle.deriveBits(
      { name: "PBKDF2", salt: saltBytes, iterations, hash: "SHA-256" },
      keyMaterial,
      256
    );
    const actualHex = Array.from(new Uint8Array(derivedBits))
      .map((b) => b.toString(16).padStart(2, "0"))
      .join("");
    return {
      ok: constTimeEqual(actualHex, expectedHex),
      needsUpgrade: false
    };
  }

  // Legacy SHA-256 password verification — signal transparent upgrade to PBKDF2
  const legacyHash = await sha256Hex(`opence_genesis_salt:${String(usernameLower || "").toLowerCase()}:${String(password || "")}`);
  const ok = constTimeEqual(legacyHash, stored);
  return { ok, needsUpgrade: ok };
}

const _schemaInitializedDbs = new WeakSet();

export async function ensureSecuritySchema(db) {
  if (!db) return;
  if (_schemaInitializedDbs.has(db)) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS player_signing_keys (
         player_id TEXT PRIMARY KEY,
         secret_hex TEXT NOT NULL DEFAULT '',
         ed25519_pubkey TEXT DEFAULT '',
         first_seen_ts INTEGER DEFAULT 0,
         last_seen_ts INTEGER DEFAULT 0
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS match_attestations (
         match_id TEXT NOT NULL,
         player_id TEXT NOT NULL,
         map_name TEXT DEFAULT '',
         player_count INTEGER DEFAULT 0,
         won INTEGER DEFAULT 0,
         kills INTEGER DEFAULT 0,
         deaths INTEGER DEFAULT 0,
         score INTEGER DEFAULT 0,
         is_host INTEGER DEFAULT 0,
         created_at INTEGER DEFAULT 0,
         PRIMARY KEY (match_id, player_id)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS ed25519_challenges (
         nonce TEXT PRIMARY KEY,
         expires_at INTEGER DEFAULT 0
       )`
    ),
    db.prepare(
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
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS user_sessions (
         token_hash TEXT PRIMARY KEY,
         user_id TEXT NOT NULL,
         label TEXT DEFAULT '',
         created_at INTEGER NOT NULL,
         last_used_at INTEGER NOT NULL,
         expires_at INTEGER DEFAULT 0,
         FOREIGN KEY (user_id) REFERENCES user_accounts(user_id) ON DELETE CASCADE
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_user_sessions_user ON user_sessions(user_id)"),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS rate_limit_buckets (
         bucket_key TEXT PRIMARY KEY,
         count INTEGER NOT NULL DEFAULT 0,
         reset_at INTEGER NOT NULL DEFAULT 0
       )`
    )
  ]);
  const alterStatements = [
    "ALTER TABLE player_signing_keys ADD COLUMN ed25519_pubkey TEXT DEFAULT ''",
    "ALTER TABLE spartan_profiles ADD COLUMN ed25519_pubkey TEXT DEFAULT ''",
    "ALTER TABLE spartan_profiles ADD COLUMN reset_epoch INTEGER DEFAULT 0",
    "ALTER TABLE spartan_profiles ADD COLUMN visibility TEXT DEFAULT 'public'",
    "ALTER TABLE spartan_profiles ADD COLUMN link_code_attempts INTEGER DEFAULT 0",
    "ALTER TABLE user_sessions ADD COLUMN expires_at INTEGER DEFAULT 0",
    "ALTER TABLE social_presence ADD COLUMN active_game TEXT DEFAULT 'faberce'",
    "ALTER TABLE social_presence ADD COLUMN game_detail TEXT DEFAULT ''",
    "ALTER TABLE social_messages ADD COLUMN room TEXT DEFAULT 'global'",
    "ALTER TABLE social_invites ADD COLUMN game_id TEXT DEFAULT 'faberce'"
  ];
  for (const stmt of alterStatements) {
    try {
      await db.prepare(stmt).run();
    } catch (_) {}
  }
  _schemaInitializedDbs.add(db);
}

export async function loadAccountWithDevicesFromD1(db, userRow) {
  if (!db || !userRow) return null;
  const { results } = await db
    .prepare("SELECT device_id, device_label, linked_at FROM user_linked_devices WHERE user_id = ?1 ORDER BY linked_at ASC")
    .bind(userRow.user_id)
    .all();
  return {
    user_id: userRow.user_id,
    username: userRow.username,
    profile_name: userRow.profile_name,
    password_hash: userRow.password_hash,
    session_token: userRow.session_token || "",
    is_admin: Number(userRow.is_admin || 0),
    linked_devices: (results || []).map((d) => ({
      device_id: String(d.device_id || "").toUpperCase(),
      device_label: d.device_label || "FaberCE PC",
      linked_at: d.linked_at
    })),
    created_at: userRow.created_at
  };
}

export const MAX_USER_SESSIONS = 16;
export const SESSION_TTL_SEC = 30 * 24 * 3600;

export function getClientIp(request) {
  if (!request || !request.headers) return "unknown";
  const cf = request.headers.get("CF-Connecting-IP");
  if (cf && cf.trim()) return cf.trim().slice(0, 64);
  const xff = request.headers.get("X-Forwarded-For");
  if (xff && xff.trim()) return String(xff.split(",")[0] || "").trim().slice(0, 64) || "unknown";
  return "unknown";
}

export async function checkRateLimit(db, bucketKey, limit, windowSec) {
  const key = String(bucketKey || "").slice(0, 160);
  const maxHits = Math.max(1, Number(limit || 10));
  const win = Math.max(1, Number(windowSec || 60));
  const now = nowSec();
  if (!key) return { ok: true, remaining: maxHits, retryAfter: 0 };

  if (db) {
    try {
      await ensureSecuritySchema(db);
      const row = await db
        .prepare("SELECT count, reset_at FROM rate_limit_buckets WHERE bucket_key = ?1")
        .bind(key)
        .first();
      if (!row || Number(row.reset_at || 0) <= now) {
        await db
          .prepare("INSERT OR REPLACE INTO rate_limit_buckets (bucket_key, count, reset_at) VALUES (?1, 1, ?2)")
          .bind(key, now + win)
          .run();
        return { ok: true, remaining: maxHits - 1, retryAfter: 0 };
      }
      const curCount = Number(row.count || 0);
      const resetAt = Number(row.reset_at || 0);
      if (curCount >= maxHits) {
        return { ok: false, remaining: 0, retryAfter: Math.max(1, resetAt - now) };
      }
      await db
        .prepare("UPDATE rate_limit_buckets SET count = count + 1 WHERE bucket_key = ?1")
        .bind(key)
        .run();
      return { ok: true, remaining: Math.max(0, maxHits - curCount - 1), retryAfter: 0 };
    } catch (_) {
      /* Fallback to in-memory limiter if D1 bucket update transiently fails */
    }
  }

  if (MEM_STORE.rateLimits.size > 2000) {
    for (const [k, v] of MEM_STORE.rateLimits.entries()) {
      if (!v || Number(v.reset_at || 0) <= now) MEM_STORE.rateLimits.delete(k);
    }
  }
  const entry = MEM_STORE.rateLimits.get(key);
  if (!entry || Number(entry.reset_at || 0) <= now) {
    MEM_STORE.rateLimits.set(key, { count: 1, reset_at: now + win });
    return { ok: true, remaining: maxHits - 1, retryAfter: 0 };
  }
  if (Number(entry.count || 0) >= maxHits) {
    return { ok: false, remaining: 0, retryAfter: Math.max(1, Number(entry.reset_at || 0) - now) };
  }
  entry.count = Number(entry.count || 0) + 1;
  return { ok: true, remaining: Math.max(0, maxHits - entry.count), retryAfter: 0 };
}

export async function createAccountSession(env, acc, token, label = "") {
  const clean = String(token || "").trim();
  if (!clean || !acc || !acc.user_id) return;
  const ts = nowSec();
  const expiresAt = ts + SESSION_TTL_SEC;
  if (env && env.DB) {
    await ensureSecuritySchema(env.DB);
    const tokenHash = await sha256Hex(clean);
    await env.DB.prepare(
      `INSERT OR REPLACE INTO user_sessions (token_hash, user_id, label, created_at, last_used_at, expires_at)
       VALUES (?1, ?2, ?3, ?4, ?5, ?6)`
    )
      .bind(tokenHash, acc.user_id, String(label || "").slice(0, 64), ts, ts, expiresAt)
      .run();
    await env.DB.prepare(
      `DELETE FROM user_sessions
       WHERE user_id = ?1
         AND token_hash NOT IN (
           SELECT token_hash FROM user_sessions
           WHERE user_id = ?1
           ORDER BY last_used_at DESC, created_at DESC
           LIMIT 16
         )`
    )
      .bind(acc.user_id)
      .run();
  }
  acc.session_token = clean;
  acc._session_expires_at = expiresAt;
  MEM_STORE.accountsByToken.delete(clean);
  MEM_STORE.accountsByToken.set(clean, acc);
  const ownedTokens = [];
  for (const [tok, cachedAcc] of MEM_STORE.accountsByToken.entries()) {
    if (cachedAcc && cachedAcc.user_id === acc.user_id) {
      ownedTokens.push(tok);
    }
  }
  while (ownedTokens.length > MAX_USER_SESSIONS) {
    const oldest = ownedTokens.shift();
    if (oldest) MEM_STORE.accountsByToken.delete(oldest);
  }
}

export async function revokeSingleAccountSession(env, token) {
  const clean = String(token || "").trim();
  if (!clean) return;
  MEM_STORE.accountsByToken.delete(clean);
  if (env && env.DB) {
    await ensureSecuritySchema(env.DB);
    const tokenHash = await sha256Hex(clean);
    await env.DB.prepare("DELETE FROM user_sessions WHERE token_hash = ?1").bind(tokenHash).run();
    await env.DB.prepare("UPDATE user_accounts SET session_token = '' WHERE session_token = ?1").bind(clean).run();
  }
}

export async function revokeAllAccountSessions(env, userId) {
  const uid = String(userId || "").trim();
  if (!uid) return;
  for (const [tok, cachedAcc] of MEM_STORE.accountsByToken.entries()) {
    if (cachedAcc && cachedAcc.user_id === uid) {
      MEM_STORE.accountsByToken.delete(tok);
    }
  }
  if (env && env.DB) {
    await ensureSecuritySchema(env.DB);
    await env.DB.prepare("DELETE FROM user_sessions WHERE user_id = ?1").bind(uid).run();
    await env.DB.prepare("UPDATE user_accounts SET session_token = '' WHERE user_id = ?1").bind(uid).run();
  }
}

export function revokeAccountSessionToken(oldToken, accObj = null) {
  const cleanOld = String(oldToken || "").trim();
  if (cleanOld) MEM_STORE.accountsByToken.delete(cleanOld);
  if (accObj && accObj.session_token) {
    MEM_STORE.accountsByToken.delete(String(accObj.session_token).trim());
  }
}

export async function resolveAccountByToken(env, token) {
  const clean = String(token || "").trim();
  if (!clean) return null;
  const ts = nowSec();
  if (env && env.DB) {
    await ensureSecuritySchema(env.DB);
    const tokenHash = await sha256Hex(clean);
    let fromSessionTable = true;
    let uRow = await env.DB.prepare(
      `SELECT u.*, s.expires_at AS _sess_exp, s.last_used_at AS _sess_last
       FROM user_sessions s
       JOIN user_accounts u ON u.user_id = s.user_id
       WHERE s.token_hash = ?1`
    )
      .bind(tokenHash)
      .first();
    if (!uRow) {
      fromSessionTable = false;
      uRow = await env.DB.prepare("SELECT * FROM user_accounts WHERE session_token = ?1 AND session_token != ''")
        .bind(clean)
        .first();
      if (uRow) {
        try {
          await env.DB.prepare(
            `INSERT OR IGNORE INTO user_sessions (token_hash, user_id, label, created_at, last_used_at, expires_at)
             VALUES (?1, ?2, 'legacy', ?3, ?4, ?5)`
          )
            .bind(tokenHash, uRow.user_id, ts, ts, ts + SESSION_TTL_SEC)
            .run();
        } catch (_) {}
      }
    }
    if (!uRow) {
      MEM_STORE.accountsByToken.delete(clean);
      return null;
    }
    if (fromSessionTable) {
      const lastUsed = Number(uRow._sess_last || 0);
      const storedExp = Number(uRow._sess_exp || 0);
      const effExp = storedExp > 0 ? storedExp : (lastUsed > 0 ? lastUsed + SESSION_TTL_SEC : ts + SESSION_TTL_SEC);
      if (effExp <= ts) {
        try {
          await env.DB.prepare("DELETE FROM user_sessions WHERE token_hash = ?1").bind(tokenHash).run();
        } catch (_) {}
        MEM_STORE.accountsByToken.delete(clean);
        return null;
      }
      if (ts - lastUsed >= 3600 || storedExp <= 0) {
        try {
          await env.DB.prepare(
            "UPDATE user_sessions SET last_used_at = ?1, expires_at = ?2 WHERE token_hash = ?3"
          )
            .bind(ts, ts + SESSION_TTL_SEC, tokenHash)
            .run();
        } catch (_) {}
      }
    }
    const acc = await loadAccountWithDevicesFromD1(env.DB, uRow);
    if (acc) {
      acc.session_token = clean;
      acc._session_expires_at = ts + SESSION_TTL_SEC;
      MEM_STORE.accountsByToken.set(clean, acc);
      MEM_STORE.accountsByUser.set(acc.username.toLowerCase(), acc);
    }
    return acc;
  }
  const memAcc = MEM_STORE.accountsByToken.get(clean) || null;
  if (memAcc && Number(memAcc._session_expires_at || 0) > 0 && Number(memAcc._session_expires_at) <= ts) {
    MEM_STORE.accountsByToken.delete(clean);
    return null;
  }
  return memAcc;
}

export async function verifyGameClientRequest(request, env, apiPath, rawBody, bodyPlayerId) {
  const pidNorm = String(bodyPlayerId || "").trim().toUpperCase();
  const db = (env && env.DB) || null;
  if (db) await ensureSecuritySchema(db);

  const hdrPlayer = request.headers.get("X-Faber-Player");
  const hdrTs = request.headers.get("X-Faber-Ts");
  const hdrEnroll = request.headers.get("X-Faber-Enroll");
  const hdrSig = request.headers.get("X-Faber-Sig");
  const hdrPubKey = request.headers.get("X-Faber-PubKey");
  const hdrEdSig = request.headers.get("X-Faber-EdSig");

  let existingKeyRow = null;
  if (pidNorm) {
    if (db) {
      existingKeyRow = await db
        .prepare("SELECT player_id, secret_hex, ed25519_pubkey, first_seen_ts, last_seen_ts FROM player_signing_keys WHERE player_id = ?1")
        .bind(pidNorm)
        .first();
    } else {
      existingKeyRow = MEM_STORE.signingKeys.get(pidNorm) || null;
    }
  }

  // Legacy path when no X-Faber-* signature headers are sent
  if (!hdrPlayer && !hdrSig && !hdrEdSig) {
    if (existingKeyRow) {
      return {
        ok: false,
        status: 401,
        error: "Signed request headers required for enrolled FaberCE profile."
      };
    }
    return { ok: true, mode: "legacy", trustTier: "legacy", ed25519PubKey: "" };
  }

  // Signed path: validate required header fields & player binding
  if (!hdrPlayer || !hdrTs || (!hdrSig && !hdrEdSig)) {
    return { ok: false, status: 401, error: "Incomplete X-Faber signature headers." };
  }
  if (!pidNorm || hdrPlayer.trim().toUpperCase() !== pidNorm) {
    return { ok: false, status: 401, error: "X-Faber-Player does not match payload player_id." };
  }

  const tsNum = Number(hdrTs);
  if (!Number.isFinite(tsNum) || Math.abs(nowSec() - tsNum) > 300) {
    return { ok: false, status: 401, error: "Request timestamp outside 300s replay window." };
  }

  const method = String(request.method || "POST").toUpperCase();
  const bodyHash = await sha256Hex(rawBody);
  const canonical = `${method}\n${apiPath}\n${hdrTs.trim()}\n${hdrPlayer.trim()}\n${bodyHash}`;

  // Ed25519 asymmetric verification path (preferred when client sends X-Faber-PubKey + X-Faber-EdSig)
  if (hdrPubKey || hdrEdSig) {
    const incomingPub = normalizeEd25519Pubkey(hdrPubKey);
    if (!incomingPub || !hdrEdSig) {
      return { ok: false, status: 401, error: "Invalid Ed25519 key or signature header." };
    }
    const storedPub = normalizeEd25519Pubkey(existingKeyRow && existingKeyRow.ed25519_pubkey);
    if (storedPub && !constTimeEqual(storedPub, incomingPub)) {
      return { ok: false, status: 401, error: "Ed25519 public key mismatch for enrolled FaberCE profile." };
    }
    if (existingKeyRow && !storedPub && existingKeyRow.secret_hex) {
      const expHmac = await hmacSha256Hex(existingKeyRow.secret_hex, canonical);
      if (!hdrSig || !constTimeEqual(expHmac, hdrSig.trim())) {
        return { ok: false, status: 403, error: "HMAC proof required to bind Ed25519 key to enrolled FaberCE profile." };
      }
    }
    const edOk = await verifyEd25519Hex(incomingPub, canonical, hdrEdSig);
    if (!edOk) {
      return { ok: false, status: 401, error: "Invalid Ed25519 request signature." };
    }
    const tsNow = nowSec();
    const enrollClean = String(hdrEnroll || "").trim().toLowerCase();
    const safeSecret = /^[0-9a-f]{64}$/.test(enrollClean) ? enrollClean : "";
    if (existingKeyRow) {
      if (db) {
        await db
          .prepare(
            "UPDATE player_signing_keys SET last_seen_ts = ?1, ed25519_pubkey = CASE WHEN COALESCE(ed25519_pubkey, '') = '' THEN ?2 ELSE ed25519_pubkey END WHERE player_id = ?3"
          )
          .bind(tsNow, incomingPub, pidNorm)
          .run();
      } else {
        existingKeyRow.last_seen_ts = tsNow;
        if (!existingKeyRow.ed25519_pubkey) existingKeyRow.ed25519_pubkey = incomingPub;
      }
      return { ok: true, mode: "ed25519", trustTier: "verified", ed25519PubKey: incomingPub };
    }
    if (db) {
      await db
        .prepare(
          `INSERT INTO player_signing_keys (player_id, secret_hex, ed25519_pubkey, first_seen_ts, last_seen_ts)
           VALUES (?1, ?2, ?3, ?4, ?5)`
        )
        .bind(pidNorm, safeSecret, incomingPub, tsNow, tsNow)
        .run();
    } else {
      MEM_STORE.signingKeys.set(pidNorm, {
        player_id: pidNorm,
        secret_hex: safeSecret,
        ed25519_pubkey: incomingPub,
        first_seen_ts: tsNow,
        last_seen_ts: tsNow
      });
    }
    return { ok: true, mode: "ed25519", trustTier: "verified", ed25519PubKey: incomingPub };
  }

  if (existingKeyRow && existingKeyRow.secret_hex) {
    const expectedSig = await hmacSha256Hex(existingKeyRow.secret_hex, canonical);
    if (!constTimeEqual(expectedSig, hdrSig.trim())) {
      return { ok: false, status: 401, error: "Invalid HMAC-SHA256 request signature." };
    }
    const tsNow = nowSec();
    if (db) {
      await db
        .prepare("UPDATE player_signing_keys SET last_seen_ts = ?1 WHERE player_id = ?2")
        .bind(tsNow, pidNorm)
        .run();
    } else {
      existingKeyRow.last_seen_ts = tsNow;
    }
    return {
      ok: true,
      mode: "signed",
      trustTier: "verified",
      ed25519PubKey: normalizeEd25519Pubkey(existingKeyRow.ed25519_pubkey)
    };
  }

  if (existingKeyRow) {
    return { ok: false, status: 401, error: "Ed25519 signature required for enrolled FaberCE profile." };
  }

  // First-seen Trust-On-First-Use (TOFU) HMAC enrollment
  const enrollClean = String(hdrEnroll || "").trim().toLowerCase();
  if (!/^[0-9a-f]{64}$/.test(enrollClean)) {
    return { ok: false, status: 401, error: "Valid 64-hex X-Faber-Enroll required on first signed sync." };
  }
  const enrollSig = await hmacSha256Hex(enrollClean, canonical);
  if (!constTimeEqual(enrollSig, hdrSig.trim())) {
    return { ok: false, status: 401, error: "Invalid TOFU enrollment HMAC-SHA256 signature." };
  }

  const tsNow = nowSec();
  if (db) {
    await db
      .prepare(
        `INSERT INTO player_signing_keys (player_id, secret_hex, ed25519_pubkey, first_seen_ts, last_seen_ts)
         VALUES (?1, ?2, '', ?3, ?4)`
      )
      .bind(pidNorm, enrollClean, tsNow, tsNow)
      .run();
  } else {
    MEM_STORE.signingKeys.set(pidNorm, {
      player_id: pidNorm,
      secret_hex: enrollClean,
      ed25519_pubkey: "",
      first_seen_ts: tsNow,
      last_seen_ts: tsNow
    });
  }
  return { ok: true, mode: "enrolled", trustTier: "verified", ed25519PubKey: "" };
}

export function stripPublicCombatStats(profile, isOwner = false) {
  if (!profile || typeof profile !== "object") return profile;
  const out = JSON.parse(JSON.stringify(profile));
  const c = (out.career && typeof out.career === "object") ? out.career : {};

  const totalK = Math.max(0, Number(c.total_kills || 0));
  const totalD = Math.max(0, Number(c.total_deaths || 0));
  const totalA = Math.max(0, Number(c.total_assists || 0));
  const totalM = Math.max(0, Number(c.total_matches || 0));
  const totalS = Math.max(0, Number(c.total_seconds || 0));

  const mpK = Math.max(0, Number(c.mp_kills || 0));
  const mpD = Math.max(0, Number(c.mp_deaths || 0));
  const mpA = Math.max(0, Number(c.mp_assists || 0));
  const mpM = Math.max(0, Number(c.mp_matches || 0));
  const mpS = Math.max(0, Number(c.mp_seconds || 0));

  const rkK = Math.max(0, Number(c.ranked_kills || 0));
  const rkD = Math.max(0, Number(c.ranked_deaths || 0));
  const rkA = Math.max(0, Number(c.ranked_assists || 0));
  const rkM = Math.max(0, Number(c.ranked_matches || 0));
  const rkS = Math.max(0, Number(c.ranked_seconds || 0));

  const ffK = c.ff_kills !== undefined ? Math.max(0, Number(c.ff_kills || 0)) : Math.max(0, totalK - mpK - rkK);
  const ffD = c.ff_deaths !== undefined ? Math.max(0, Number(c.ff_deaths || 0)) : Math.max(0, totalD - mpD - rkD);
  const ffA = c.ff_assists !== undefined ? Math.max(0, Number(c.ff_assists || 0)) : Math.max(0, totalA - mpA - rkA);
  const ffM = c.ff_matches !== undefined ? Math.max(0, Number(c.ff_matches || 0)) : Math.max(0, totalM - mpM - rkM);
  const ffS = c.ff_seconds !== undefined ? Math.max(0, Number(c.ff_seconds || 0)) : Math.max(0, totalS - mpS - rkS);

  const privateCombat = {
    firefight: { kills: ffK, deaths: ffD, assists: ffA, matches: ffM, seconds: ffS },
    social: { kills: mpK, deaths: mpD, assists: mpA, matches: mpM, seconds: mpS },
    ranked: {
      kills: rkK,
      deaths: rkD,
      assists: rkA,
      matches: rkM,
      seconds: rkS,
      wins: Math.max(0, Number(c.ranked_wins || 0)),
      losses: Math.max(0, Number(c.ranked_losses || 0)),
      draws: Math.max(0, Number(c.ranked_draws || 0))
    }
  };

  if (isOwner) {
    out.is_owner = true;
    out.private_combat = privateCombat;
    return out;
  }

  out.is_owner = false;
  delete out.private_combat;
  delete out.kills;
  delete out.deaths;
  delete out.kd;
  delete out.link_code;
  delete out.link_code_expires_at;

  if (out.career && typeof out.career === "object") {
    for (const field of [
      "total_kills", "total_deaths",
      "ff_kills", "ff_deaths",
      "mp_kills", "mp_deaths",
      "ranked_kills", "ranked_deaths"
    ]) {
      delete out.career[field];
    }
  }
  if (out.gametypes && typeof out.gametypes === "object") {
    for (const gt of Object.values(out.gametypes)) {
      if (gt && typeof gt === "object") {
        delete gt.kills;
        delete gt.deaths;
      }
    }
  }
  if (out.custom_social && typeof out.custom_social === "object") {
    delete out.custom_social.kills;
    delete out.custom_social.deaths;
  }
  if (Array.isArray(out.recent_matches)) {
    out.recent_matches = out.recent_matches.map((rm) => {
      if (!rm || typeof rm !== "object") return rm;
      const cleanRm = { ...rm };
      delete cleanRm.kills;
      delete cleanRm.deaths;
      return cleanRm;
    });
  }
  if (out.match_attestation && typeof out.match_attestation === "object") {
    delete out.match_attestation.kills;
    delete out.match_attestation.deaths;
  }
  if (out.game_profiles && typeof out.game_profiles === "object") {
    const cleanGp = {};
    for (const [gid, gp] of Object.entries(out.game_profiles)) {
      if (!gp || typeof gp !== "object") { cleanGp[gid] = gp; continue; }
      const copy = { ...gp };
      if (copy.stats && typeof copy.stats === "object") {
        const st = { ...copy.stats };
        delete st.kills;
        delete st.deaths;
        delete st.kd;
        delete st.betrayals;
        delete st.suicides;
        delete st.total_kills;
        delete st.total_deaths;
        copy.stats = st;
      }
      cleanGp[gid] = copy;
    }
    out.game_profiles = cleanGp;
  }
  return out;
}

export const VIDMASTER_KEYS = [
  { game: "faberh3", key: "h3_vid_annual", name: "Vidmaster: Annual" },
  { game: "faberh3", key: "h3_vid_lightswitch", name: "Vidmaster: Lightswitch" },
  { game: "faberh3", key: "h3_vid_brainpan", name: "Vidmaster: Brainpan" },
  { game: "faberh3", key: "h3_vid_seven", name: "Vidmaster: 7 on the 7th" },
  { game: "faberodst", key: "odst_vid_endure", name: "Vidmaster: Endure" },
  { game: "faberodst", key: "odst_vid_deja_vu", name: "Vidmaster: Déjà Vu" },
  { game: "faberodst", key: "odst_vid_classic", name: "Vidmaster: Classic" }
];

export function computeVidmasterReconStatus(gameProfilesMap) {
  const gp = gameProfilesMap && typeof gameProfilesMap === "object" ? gameProfilesMap : {};
  const completed = [];
  for (const v of VIDMASTER_KEYS) {
    const gEntry = gp[v.game] || {};
    const ach = gEntry.achievements || gEntry.unlocked || {};
    const vmStats = (gEntry.stats && gEntry.stats.vidmasters) || {};
    if (Number(ach[v.key] || 0) > 0 || Boolean(vmStats[v.key])) {
      completed.push(v.key);
    }
  }
  return {
    done: completed.length,
    total: VIDMASTER_KEYS.length,
    recon_unlocked: completed.length === VIDMASTER_KEYS.length,
    completed
  };
}

export function mergeGameStatsMonotonic(prevStats, nextSrc) {
  const merged = (prevStats && typeof prevStats === "object" && !Array.isArray(prevStats)) ? { ...prevStats } : {};
  const src = (nextSrc && typeof nextSrc === "object" && !Array.isArray(nextSrc)) ? nextSrc : {};
  for (const [k, v] of Object.entries(src)) {
    if (k === "achievements" || k === "pinned_achievements" || k === "action" || k === "player_id" || k === "device_id") continue;
    if (typeof v === "number" && Number.isFinite(v)) {
      merged[k] = Math.max(Number(merged[k] || 0), Math.max(0, v));
    } else if (typeof v === "boolean") {
      merged[k] = Boolean(merged[k]) || v;
    } else if (typeof v === "string") {
      if (v) merged[k] = v;
    } else if (Array.isArray(v)) {
      const set = new Set(Array.isArray(merged[k]) ? merged[k] : []);
      for (const item of v) {
        if (item !== null && item !== undefined && (typeof item === "number" || typeof item === "string")) {
          set.add(item);
        }
      }
      merged[k] = Array.from(set).slice(0, 128);
    } else if (v && typeof v === "object") {
      merged[k] = mergeGameStatsMonotonic(merged[k], v);
    }
  }
  return merged;
}

export const ACHIEVEMENT_POINTS = {
  camp_a10: 10,
  camp_a30: 10,
  camp_a50: 10,
  camp_b30: 10,
  camp_b40: 10,
  camp_c10: 10,
  camp_c20: 10,
  camp_c40: 10,
  camp_d20: 10,
  camp_d40: 10,
  lvl_normal: 10,
  lvl_heroic: 15,
  lvl_legendary: 25,
  camp_complete: 40,
  camp_normal: 50,
  camp_heroic: 75,
  camp_legendary: 125,
  ff_first_set: 30,
  ff_set_a10: 25,
  ff_set_a30: 25,
  ff_set_a50: 25,
  ff_set_b30: 25,
  ff_set_b40: 25,
  ff_set_c10: 25,
  ff_set_c20: 25,
  ff_set_c40: 25,
  ff_set_d20: 25,
  ff_set_d40: 25,
  skull_iron: 25,
  skull_mythic: 25,
  skull_boom: 25,
  skull_bandanna: 25,
  skull_fog: 25,
  skull_famine: 25,
  skull_black_eye: 25,
  skull_eye_patch: 25,
  skull_recession: 25,
  skull_malfunction: 25,
  skull_elite_hunter: 30
};

export function recomputeAchievements(achMap) {
  return recomputeAchievementsForGame("faberce", achMap);
}

// Phase 6 ready 1,000G catalogs for every first-party FaberSuite edition
export const ACHIEVEMENT_CATALOGS = {
  faberce: ACHIEVEMENT_POINTS,
  openforge: {
    of_first_canvas: 25, of_first_ofpack: 50, of_logic_wire: 50, of_trigger_gate: 50,
    of_campaign_remix: 75, of_script_ai: 75, of_tag_inject: 50, of_shared_cache: 50,
    of_terrain_sculpt: 75, of_vehicle_factory: 75, of_lighting_bake: 75, of_prefab_export: 75,
    of_studio_10h: 100, of_studio_25_maps: 100, of_architect_1000: 125
  },
  spv3: {
    spv3_poa: 50, spv3_halo: 50, spv3_tar: 50, spv3_sc: 50, spv3_aotcr: 50,
    spv3_343: 50, spv3_lib: 50, spv3_tb: 50, spv3_keyes: 50, spv3_maw: 50,
    spv3_none_left: 75, spv3_commander: 75, spv3_normal: 75, spv3_heroic: 100,
    spv3_noble: 175
  },
  stubbs: {
    st_punchbowl: 40, st_mall: 40, st_farm: 40, st_manor: 40, st_dam: 40,
    st_lab: 40, st_police: 40, st_militia: 40, st_depot: 40, st_rodeo: 40,
    st_cityhall: 60, st_brains_500: 100, st_possess_50: 100, st_normal: 140,
    st_insane: 200
  },
  faberh2: MCC_ACHIEVEMENT_POINTS.faberh2,
  faberh3: MCC_ACHIEVEMENT_POINTS.faberh3,
  faberodst: MCC_ACHIEVEMENT_POINTS.faberodst,
  faberhr: MCC_ACHIEVEMENT_POINTS.faberhr
};

export function recomputeAchievementsForGame(gameId, achMap, nativeSpaIds = null) {
  const norm = normalizeGameId(gameId);
  const catalog = ACHIEVEMENT_CATALOGS[norm] || {};
  const sanitized = {};
  let score = 0;
  const effective = {};
  const src = (achMap && typeof achMap === "object" && !Array.isArray(achMap)) ? achMap : {};
  for (const [k, v] of Object.entries(src)) {
    if (Number(v || 0) > 0) effective[k] = 1;
  }
  const spaMap = SPA_ID_TO_ACH_KEY[norm];
  if (spaMap && Array.isArray(nativeSpaIds)) {
    for (const rawId of nativeSpaIds) {
      const key = spaMap[Number(rawId)];
      if (key) effective[key] = 1;
    }
  }
  for (const [key, pts] of Object.entries(catalog)) {
    const unlocked = Number(effective[key] || 0) > 0 ? 1 : 0;
    sanitized[key] = unlocked;
    if (unlocked) score += pts;
  }
  return { achievements: sanitized, achievement_score: score };
}

export function validateTelemetryPlausibility(prevPayload, nextPayload) {
  const reasons = [];
  const nextCareer = (nextPayload && nextPayload.career) || {};

  const nonNegativeKeys = [
    "total_matches", "total_kills", "total_deaths", "total_score",
    "ranked_matches", "ranked_wins", "ranked_losses", "ranked_draws", "career_xp"
  ];
  for (const k of nonNegativeKeys) {
    if (Number(nextCareer[k] || 0) < 0) {
      reasons.push(`negative_${k}`);
    }
  }

  const rankedMatches = Number(nextCareer.ranked_matches || 0);
  const rankedWins = Number(nextCareer.ranked_wins || 0);
  const rankedLosses = Number(nextCareer.ranked_losses || 0);
  if (rankedWins > rankedMatches || rankedWins + rankedLosses > rankedMatches) {
    reasons.push("impossible_ranked_record");
  }

  if (prevPayload && prevPayload.updated_at) {
    const prevMs = Date.parse(prevPayload.updated_at);
    const elapsedSec = Number.isFinite(prevMs) ? (Date.now() - prevMs) / 1000 : 9999;
    if (elapsedSec >= 0 && elapsedSec < 60) {
      const prevCareer = prevPayload.career || {};
      const xpDelta = Number(nextPayload.career_xp || nextCareer.career_xp || 0) -
        Number(prevPayload.career_xp || prevCareer.career_xp || 0);
      const killDelta = Number(nextCareer.total_kills || 0) - Number(prevCareer.total_kills || 0);
      const rpDelta = Number(nextCareer.ranked_points || nextPayload.ranked_points || 0) -
        Number(prevCareer.ranked_points || prevPayload.ranked_points || 0);
      if (xpDelta > 250000) reasons.push("rapid_xp_jump");
      if (killDelta > 2000) reasons.push("rapid_kill_jump");
      if (rpDelta > 6) reasons.push("rapid_ranked_jump");
    }
  }

  return {
    flagged: reasons.length > 0,
    reasons
  };
}
