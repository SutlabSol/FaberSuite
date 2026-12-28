/**
 * Cloudflare Pages Function — /api/blam-live/ticket
 * Mints 12-hour HMAC-SHA256 Live Tickets (v1.<base64url(json)>.<hex_sig>) and
 * registers the player's canonical FNV-1a XUID in D1 blam_live_xuid_links.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  checkRateLimit,
  getClientIp,
  ensureSecuritySchema,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../../_lib/security.js";

import {
  deriveXuidFromPlayerId,
  formatXuidHex,
  sanitizeGamertag,
  mintBlamLiveTicket,
  ensureBlamLiveXuidSchema
} from "../../_lib/blam_live.js";

const PLAYER_ID_RE = /^[0-9A-Z._-]{1,64}$/;

function getBearerToken(request) {
  const auth = request.headers.get("Authorization") || "";
  if (auth.toLowerCase().startsWith("bearer ")) return auth.slice(7).trim();
  return "";
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestPost({ request, env }) {
  const db = env && env.DB ? env.DB : null;
  if (db) {
    await ensureSecuritySchema(db);
    await ensureBlamLiveXuidSchema(db);
  }

  const rl = await checkRateLimit(db, `blam_ticket:${getClientIp(request)}`, 15, 60);
  if (!rl.ok) {
    return jsonResponse(
      { ok: false, error: "Rate limit exceeded." },
      429,
      { "Retry-After": String(rl.retryAfter || 60) }
    );
  }

  const ticketSecret = String((env && env.BLAM_LIVE_TICKET_SECRET) || "").trim();
  if (!ticketSecret) {
    return jsonResponse({ ok: false, error: "Blam Live ticket signer is not configured." }, 503);
  }

  const rawBody = await request.text();
  if (rawBody.length > 8192) {
    return jsonResponse({ ok: false, error: "Payload too large." }, 413);
  }
  let body = {};
  if (rawBody.trim()) {
    try {
      body = JSON.parse(rawBody);
    } catch (_) {
      return jsonResponse({ ok: false, error: "Invalid JSON body." }, 400);
    }
    if (!body || typeof body !== "object" || Array.isArray(body)) {
      return jsonResponse({ ok: false, error: "Expected JSON object body." }, 400);
    }
  }

  let playerId = String(body.player_id || "").trim().toUpperCase();
  let gamertag = sanitizeGamertag(body.gamertag || "");

  const bearer = getBearerToken(request);
  let authenticated = false;

  if (bearer) {
    const acc = await resolveAccountByToken(env, bearer);
    if (!acc) {
      return jsonResponse({ ok: false, error: "Invalid session token." }, 401);
    }
    authenticated = true;
    const linked = Array.isArray(acc.linked_devices) ? acc.linked_devices : [];
    if (playerId) {
      const owns = linked.some((d) => String(d.device_id || "").toUpperCase() === playerId);
      if (!owns && String(acc.user_id || "").toUpperCase() !== playerId) {
        return jsonResponse({ ok: false, error: "player_id is not linked to this account." }, 403);
      }
    } else if (linked.length > 0) {
      playerId = String(linked[0].device_id || "").trim().toUpperCase();
    } else {
      playerId = String(acc.user_id || "").trim().toUpperCase();
    }
    if (!gamertag) gamertag = sanitizeGamertag(acc.profile_name || acc.username || playerId);
  } else {
    if (!playerId || !PLAYER_ID_RE.test(playerId)) {
      return jsonResponse({ ok: false, error: "Authentication or valid signed player_id required." }, 401);
    }
    const ver = await verifyGameClientRequest(request, env, "/api/blam-live/ticket", rawBody, playerId);
    if (!ver.ok) {
      return jsonResponse({ ok: false, error: ver.error || "Unauthorized." }, ver.status || 401);
    }
    if (ver.mode === "legacy") {
      /* Require enrolled signature or Bearer account session so unauthenticated callers cannot spoof XUIDs */
      return jsonResponse({ ok: false, error: "Signed client headers or account session required." }, 401);
    }
    authenticated = true;
    if (!gamertag) gamertag = sanitizeGamertag(playerId);
  }

  if (!authenticated || !playerId || !PLAYER_ID_RE.test(playerId)) {
    return jsonResponse({ ok: false, error: "Invalid player identity." }, 400);
  }

  const xuidBig = deriveXuidFromPlayerId(playerId);
  const xuidDec = xuidBig.toString();
  const xuidHex = formatXuidHex(xuidBig);
  const finalGt = gamertag || playerId.slice(0, 15);
  const updatedAt = new Date().toISOString();

  if (db) {
    await db
      .prepare(
        `INSERT INTO blam_live_xuid_links (xuid_dec, player_id, gamertag, updated_at)
         VALUES (?1, ?2, ?3, ?4)
         ON CONFLICT(xuid_dec) DO UPDATE SET
           player_id = excluded.player_id,
           gamertag = excluded.gamertag,
           updated_at = excluded.updated_at`
      )
      .bind(xuidDec, playerId, finalGt, updatedAt)
      .run();
  }

  const minted = await mintBlamLiveTicket({
    pid: playerId,
    xuid: xuidDec,
    gt: finalGt,
    secret: ticketSecret,
    ttlSec: 43200
  });

  return jsonResponse({
    ok: true,
    ticket: minted.ticket,
    xuid: xuidDec,
    xuid_hex: xuidHex,
    player_id: playerId,
    gamertag: finalGt,
    expires_at: minted.expiresAt
  });
}
