/**
 * Cloudflare Pages Function — /api/blam-live/bans
 * Returns an Ed25519-signed deterministic JSON snapshot of active suite-wide bans
 * from D1 moderation_actions (NO raw IP addresses).
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  checkRateLimit,
  getClientIp,
  ensureSecuritySchema,
  hexToBytes,
  nowSec
} from "../../_lib/security.js";

import { ensureSafetySchema } from "../../_lib/safety.js";

const PKCS8_ED25519_PREFIX = new Uint8Array([
  0x30, 0x2e, 0x02, 0x01, 0x00, 0x30, 0x05, 0x06,
  0x03, 0x2b, 0x65, 0x70, 0x04, 0x22, 0x04, 0x20
]);

const IPV4_RE = /^\d{1,3}(?:\.\d{1,3}){3}(?::\d{1,5})?$/;
const IPV6_RE = /^(?:\[[0-9a-fA-F:]+\](?::\d{1,5})?|[0-9a-fA-F]*:[0-9a-fA-F:]+)$/;
const BANLIST_TTL_SEC = 3600;

function isIpLike(raw) {
  const s = String(raw || "").trim();
  if (!s) return false;
  return IPV4_RE.test(s) || IPV6_RE.test(s);
}

function bytesToHex(bytes) {
  let out = "";
  for (let i = 0; i < bytes.length; i++) out += bytes[i].toString(16).padStart(2, "0");
  return out;
}

async function importEd25519SigningKey(seedHex) {
  const seed = hexToBytes(seedHex);
  if (!seed || seed.length !== 32) return null;
  const pkcs8 = new Uint8Array(PKCS8_ED25519_PREFIX.length + seed.length);
  pkcs8.set(PKCS8_ED25519_PREFIX, 0);
  pkcs8.set(seed, PKCS8_ED25519_PREFIX.length);
  return crypto.subtle.importKey("pkcs8", pkcs8, { name: "Ed25519" }, false, ["sign"]);
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  if (db) {
    await ensureSecuritySchema(db);
    await ensureSafetySchema(db);
  }

  const rl = await checkRateLimit(db, `blam_bans:${getClientIp(request)}`, 60, 60);
  if (!rl.ok) {
    return jsonResponse(
      { ok: false, error: "Rate limit exceeded." },
      429,
      { "Retry-After": String(rl.retryAfter || 60) }
    );
  }

  const seedHex = String((env && env.BLAM_LIVE_BANLIST_SIGNING_SEED) || "").trim();
  if (!seedHex || !/^[0-9a-fA-F]{64}$/.test(seedHex)) {
    return jsonResponse({ ok: false, error: "Banlist signer is not configured." }, 503);
  }

  let signingKey;
  try {
    signingKey = await importEd25519SigningKey(seedHex);
  } catch (_) {
    signingKey = null;
  }
  if (!signingKey) {
    return jsonResponse({ ok: false, error: "Banlist signing key is invalid or unsupported." }, 503);
  }

  const now = nowSec();
  const expiresAt = now + BANLIST_TTL_SEC;
  let rows = [];
  if (db) {
    const res = await db
      .prepare(
        `SELECT action_id, target_id, reason, expires_at
         FROM moderation_actions
         WHERE action_type = 'ban' AND active = 1 AND (expires_at = 0 OR expires_at > ?1)
         ORDER BY action_id ASC
         LIMIT 2048`
      )
      .bind(now)
      .all();
    rows = res.results || [];
  } else {
    rows = (MEM_STORE.moderationActions || [])
      .filter((r) => r && r.action_type === "ban" && Number(r.active) !== 0 &&
        (Number(r.expires_at || 0) === 0 || Number(r.expires_at) > now))
      .sort((a, b) => String(a.action_id || "").localeCompare(String(b.action_id || "")))
      .slice(0, 2048);
  }

  const bans = [];
  for (const r of rows) {
    const target = String(r.target_id || "").trim();
    if (!target || isIpLike(target)) continue;
    bans.push({
      action_id: String(r.action_id || "").slice(0, 64),
      expires_at: Math.max(0, Math.floor(Number(r.expires_at || 0))),
      player_id: target.toUpperCase().slice(0, 96),
      reason: String(r.reason || "").replace(/[\x00-\x1F\x7F]/g, " ").trim().slice(0, 128)
    });
  }

  /* Deterministic canonical JSON string verified verbatim with Ed25519 on clients */
  const canonicalPayload = JSON.stringify({
    bans,
    expires_at: expiresAt,
    generated_at: now,
    schema: 1
  });

  const sigBuf = await crypto.subtle.sign(
    "Ed25519",
    signingKey,
    new TextEncoder().encode(canonicalPayload)
  );
  const sigHex = bytesToHex(new Uint8Array(sigBuf));

  return jsonResponse(
    {
      ok: true,
      schema: 1,
      alg: "ed25519",
      generated_at: now,
      expires_at: expiresAt,
      count: bans.length,
      bans,
      payload: canonicalPayload,
      sig_hex: sigHex
    },
    200,
    { "Cache-Control": "public, max-age=60" }
  );
}
