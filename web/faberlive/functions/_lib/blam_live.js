/**
 * Shared BlamLive helpers for halostats.cc Cloudflare Pages Functions.
 * Canonical XUID derivation matches FaberBlam360/host/src/kernel/identity.cpp
 * and FaberBlamLive/src/net/auth.mjs byte-for-byte.
 */

const FNV1A_64_OFFSET = 0xCBF29CE484222325n;
const FNV1A_64_PRIME = 0x100000001B3n;
const FNV1A_64_MASK = 0xFFFFFFFFFFFFFFFFn;
const XUID_ONLINE_PREFIX = 0x0009000000000000n;
const XUID_LOW48_MASK = 0x0000FFFFFFFFFFFFn;

export const SESSION_ID_HEX_RE = /^[0-9a-fA-F]{16}$/;
export const XUID_DEC_RE = /^\d{1,20}$/;

const _xuidSchemaReady = new WeakSet();

export function deriveXuidFromPlayerId(playerId) {
  const s = String(playerId || "");
  let h = FNV1A_64_OFFSET;
  for (let i = 0; i < s.length; i++) {
    let c = s.charCodeAt(i);
    if (c >= 0x61 && c <= 0x7A) c -= 0x20;
    h ^= BigInt(c & 0xFF);
    h = (h * FNV1A_64_PRIME) & FNV1A_64_MASK;
  }
  return XUID_ONLINE_PREFIX | (h & XUID_LOW48_MASK);
}

export function formatXuidHex(xuidBigInt) {
  return (BigInt(xuidBigInt) & FNV1A_64_MASK).toString(16).toUpperCase().padStart(16, "0");
}

export function normalizeXuidDec(raw) {
  if (raw === null || raw === undefined) return "";
  const s = String(raw).trim();
  if (!s) return "";
  const lower = s.toLowerCase();
  if (lower.startsWith("0x")) {
    const hex = lower.slice(2);
    if (/^[0-9a-f]{1,16}$/.test(hex)) return BigInt(`0x${hex}`).toString();
    return "";
  }
  if (/^[0-9a-f]{16}$/.test(lower) && (/[a-f]/.test(lower) || lower.startsWith("000"))) {
    return BigInt(`0x${lower}`).toString();
  }
  if (XUID_DEC_RE.test(s)) return BigInt(s).toString();
  if (/^[0-9a-f]{1,16}$/.test(lower)) return BigInt(`0x${lower}`).toString();
  return "";
}

export function sanitizeGamertag(raw) {
  const s = String(raw || "");
  let out = "";
  for (let i = 0; i < s.length; i++) {
    const ch = s.charCodeAt(i);
    const isAlnum = (ch >= 48 && ch <= 57) || (ch >= 65 && ch <= 90) || (ch >= 97 && ch <= 122);
    if (isAlnum || (ch === 32 && out.length > 0)) {
      out += s[i];
    }
    if (out.length === 15) break;
  }
  return out.trimEnd();
}

export function sanitizeDisplayText(raw, maxLen = 64) {
  const s = String(raw || "").replace(/[\x00-\x1F\x7F]/g, " ").trim();
  return s.slice(0, maxLen);
}

export function clampInt(val, minVal, maxVal, fallback = 0) {
  const n = Number(val);
  if (!Number.isFinite(n)) return fallback;
  return Math.max(minVal, Math.min(maxVal, Math.floor(n)));
}

function bytesToBase64Url(bytes) {
  let bin = "";
  for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
  return btoa(bin).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

function bytesToHex(bytes) {
  let out = "";
  for (let i = 0; i < bytes.length; i++) out += bytes[i].toString(16).padStart(2, "0");
  return out;
}

export async function mintBlamLiveTicket({ pid, xuid, gt, secret, ttlSec = 43200, nowSecVal = null }) {
  const now = nowSecVal !== null ? Math.floor(nowSecVal) : Math.floor(Date.now() / 1000);
  const exp = now + Math.max(60, Math.floor(Number(ttlSec) || 43200));
  const payload = {
    pid: String(pid || "").trim().toUpperCase(),
    xuid: String(xuid),
    gt: sanitizeGamertag(gt) || String(pid || "").trim().toUpperCase().slice(0, 15),
    iat: now,
    exp
  };
  const enc = new TextEncoder();
  const payloadB64 = bytesToBase64Url(enc.encode(JSON.stringify(payload)));
  const key = await crypto.subtle.importKey(
    "raw",
    enc.encode(String(secret)),
    { name: "HMAC", hash: "SHA-256" },
    false,
    ["sign"]
  );
  const sigBuf = await crypto.subtle.sign("HMAC", key, enc.encode(`v1.${payloadB64}`));
  const sigHex = bytesToHex(new Uint8Array(sigBuf));
  return {
    ticket: `v1.${payloadB64}.${sigHex}`,
    payload,
    expiresAt: exp
  };
}

export async function ensureBlamLiveXuidSchema(db) {
  if (!db || _xuidSchemaReady.has(db)) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS blam_live_xuid_links (
         xuid_dec TEXT PRIMARY KEY,
         player_id TEXT NOT NULL,
         gamertag TEXT NOT NULL,
         updated_at TEXT NOT NULL
       )`
    ),
    db.prepare(
      "CREATE INDEX IF NOT EXISTS idx_blam_live_xuid_player ON blam_live_xuid_links(player_id)"
    )
  ]);
  _xuidSchemaReady.add(db);
}

export async function resolveXuidsToPlayerIds(db, xuids) {
  const out = new Map();
  const clean = [];
  const seen = new Set();
  for (const raw of xuids || []) {
    const dec = normalizeXuidDec(raw);
    if (dec && !seen.has(dec)) {
      seen.add(dec);
      clean.push(dec);
    }
  }
  if (!db || clean.length === 0) return out;
  await ensureBlamLiveXuidSchema(db);
  const batch = clean.slice(0, 64);
  const placeholders = batch.map((_, i) => `?${i + 1}`).join(",");
  const res = await db
    .prepare(`SELECT xuid_dec, player_id, gamertag FROM blam_live_xuid_links WHERE xuid_dec IN (${placeholders})`)
    .bind(...batch)
    .all();
  for (const row of res.results || []) {
    out.set(String(row.xuid_dec), {
      player_id: String(row.player_id || "").toUpperCase(),
      gamertag: String(row.gamertag || "")
    });
  }
  return out;
}
