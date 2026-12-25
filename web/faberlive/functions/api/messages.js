/**
 * Cloudflare Pages Function — /api/messages (FaberOnline v5.6.0)
 * Classic Xbox 360 Direct Text Messages, 15-Second Ogg Opus Voice Messages,
 * Mute / Block Lists, and Recent Players.
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  normalizeGameId,
  nowSec,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";

import {
  ensureSafetySchema,
  normalizeBlockRow,
  isHardBlockedBy,
  checkSanctionBlock
} from "../_lib/safety.js";
const SEND_RATE = new Map(); // player_id -> [timestamps]
const MAX_VOICE_B64 = 90000; // ~67 KB raw Ogg Opus (15 s @ 16-24 kbps is 30-45 KB)
const TEXT_TTL_SEC = 90 * 86400;
const VOICE_TTL_SEC = 14 * 86400;

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function ensureMessagesSchema(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS direct_messages (
         id INTEGER PRIMARY KEY AUTOINCREMENT,
         from_id TEXT NOT NULL,
         from_name TEXT NOT NULL,
         to_id TEXT NOT NULL,
         kind TEXT DEFAULT 'text',
         body TEXT DEFAULT '',
         audio_b64 TEXT DEFAULT '',
         duration_ms INTEGER DEFAULT 0,
         read_at INTEGER DEFAULT 0,
         created_at INTEGER NOT NULL,
         expires_at INTEGER NOT NULL
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_direct_messages_to ON direct_messages(to_id, created_at DESC)"),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_direct_messages_from ON direct_messages(from_id, created_at DESC)"),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS social_blocks (
         owner_id TEXT NOT NULL,
         target_id TEXT NOT NULL,
         target_name TEXT DEFAULT '',
         muted_only INTEGER DEFAULT 0,
         created_at INTEGER NOT NULL,
         PRIMARY KEY (owner_id, target_id)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS recent_players (
         owner_id TEXT NOT NULL,
         peer_id TEXT NOT NULL,
         peer_name TEXT NOT NULL,
         game_id TEXT DEFAULT 'faberce',
         map_mode TEXT DEFAULT '',
         last_met_ts INTEGER NOT NULL,
         PRIMARY KEY (owner_id, peer_id)
       )`
    )
  ]);
}

function checkRateLimit(pid, now) {
  const arr = (SEND_RATE.get(pid) || []).filter((ts) => now - ts < 60);
  if (arr.length >= 30) return false;
  arr.push(now);
  SEND_RATE.set(pid, arr);
  return true;
}

export async function isBlockedBy(db, ownerId, senderId) {
  return isHardBlockedBy(db, ownerId, senderId);
}

async function resolveAuthOwner(request, env, pathname, rawBody, requestedPid) {
  const auth = request.headers.get("Authorization") || "";
  const bearer = auth.replace(/^Bearer\s+/i, "").trim();
  if (bearer) {
    const acc = await resolveAccountByToken(env, bearer);
    if (!acc) return { ok: false, status: 401, error: "Invalid session token." };
    const pid = String(requestedPid || acc.primary_device_id || acc.user_id || "").trim().toUpperCase();
    const owns = pid === String(acc.user_id || "").toUpperCase() ||
      (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
    if (!owns) return { ok: false, status: 403, error: "Session token does not own player_id." };
    return { ok: true, playerId: pid, acc };
  }
  const pid = String(requestedPid || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
  if (!pid) return { ok: false, status: 401, error: "Signed identity or Bearer token required." };
  const verify = await verifyGameClientRequest(request, env, pathname, rawBody, pid);
  if (!verify.ok || verify.mode === "legacy") {
    return { ok: false, status: verify.status || 401, error: verify.error || "Signed identity required." };
  }
  return { ok: true, playerId: pid, acc: null };
}

function b64ToBytes(b64) {
  const clean = String(b64 || "").replace(/\s+/g, "");
  const bin = atob(clean);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}

function formatDmRow(r) {
  return {
    id: Number(r.id || 0),
    from_id: String(r.from_id || ""),
    from_name: String(r.from_name || r.from_id || ""),
    to_id: String(r.to_id || ""),
    kind: r.kind === "voice" ? "voice" : "text",
    body: String(r.body || ""),
    has_audio: r.kind === "voice" ? 1 : 0,
    duration_ms: Number(r.duration_ms || 0),
    read_at: Number(r.read_at || 0),
    created_at: Number(r.created_at || 0)
  };
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    const url = new URL(request.url);
    const reqPid = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    const authRes = await resolveAuthOwner(request, env, "/api/messages", "", reqPid);
    if (!authRes.ok) return jsonResponse({ ok: false, error: authRes.error }, authRes.status);
    const playerId = authRes.playerId;
    const now = nowSec();

    if (db) {
      await ensureMessagesSchema(db);
      await ensureSafetySchema(db);
      await db.prepare("DELETE FROM direct_messages WHERE expires_at < ?1").bind(now).run();
    } else {
      MEM_STORE.directMessages = MEM_STORE.directMessages.filter((m) => m.expires_at >= now);
    }

    const action = String(url.searchParams.get("action") || "inbox").trim().toLowerCase();

    if (action === "audio") {
      const msgId = Number(url.searchParams.get("msg_id") || 0);
      const format = String(url.searchParams.get("format") || "ogg").trim().toLowerCase();
      if (!(msgId > 0)) return jsonResponse({ ok: false, error: "Invalid msg_id." }, 400);
      let row = null;
      if (db) {
        row = await db
          .prepare("SELECT id, from_id, to_id, kind, audio_b64, duration_ms FROM direct_messages WHERE id = ?1")
          .bind(msgId)
          .first();
      } else {
        row = MEM_STORE.directMessages.find((m) => m.id === msgId) || null;
      }
      if (!row || row.kind !== "voice" || !row.audio_b64) {
        return jsonResponse({ ok: false, error: "Voice message not found." }, 404);
      }
      if (String(row.to_id).toUpperCase() !== playerId && String(row.from_id).toUpperCase() !== playerId) {
        return jsonResponse({ ok: false, error: "Forbidden." }, 403);
      }
      if (format === "json") {
        return jsonResponse({
          ok: true,
          msg_id: Number(row.id),
          duration_ms: Number(row.duration_ms || 0),
          audio_b64: String(row.audio_b64)
        });
      }
      const bytes = b64ToBytes(row.audio_b64);
      return new Response(bytes, {
        status: 200,
        headers: {
          "Access-Control-Allow-Origin": "*",
          "Content-Type": "audio/ogg",
          "Cache-Control": "private, max-age=3600",
          "X-Content-Type-Options": "nosniff"
        }
      });
    }

    let inbox = [];
    let sent = [];
    let blocks = [];
    let recentPlayers = [];
    let unreadCount = 0;

    if (db) {
      const [inRes, sentRes, blkRes, recRes, unrRow] = await Promise.all([
        db.prepare(
          `SELECT id, from_id, from_name, to_id, kind, body, duration_ms, read_at, created_at
           FROM direct_messages WHERE to_id = ?1 ORDER BY id DESC LIMIT 50`
        ).bind(playerId).all(),
        db.prepare(
          `SELECT id, from_id, from_name, to_id, kind, body, duration_ms, read_at, created_at
           FROM direct_messages WHERE from_id = ?1 ORDER BY id DESC LIMIT 25`
        ).bind(playerId).all(),
        db.prepare(
          `SELECT target_id, target_name, muted_only, mute_voice, mute_chat, blocked, created_at
           FROM social_blocks WHERE owner_id = ?1 ORDER BY created_at DESC LIMIT 64`
        ).bind(playerId).all(),
        db.prepare(
          `SELECT peer_id, peer_name, game_id, map_mode, last_met_ts
           FROM recent_players WHERE owner_id = ?1 ORDER BY last_met_ts DESC LIMIT 32`
        ).bind(playerId).all(),
        db.prepare(
          "SELECT COUNT(*) AS cnt FROM direct_messages WHERE to_id = ?1 AND read_at = 0"
        ).bind(playerId).first()
      ]);
      inbox = (inRes.results || []).map(formatDmRow);
      sent = (sentRes.results || []).map(formatDmRow);
      blocks = (blkRes.results || []).map((b) => normalizeBlockRow(b));
      recentPlayers = (recRes.results || []).map((r) => ({
        peer_id: String(r.peer_id || ""),
        peer_name: String(r.peer_name || r.peer_id || ""),
        game_id: String(r.game_id || "faberce"),
        map_mode: String(r.map_mode || ""),
        last_met_ts: Number(r.last_met_ts || 0)
      }));
      unreadCount = Number((unrRow && unrRow.cnt) || 0);
    } else {
      const inRows = MEM_STORE.directMessages
        .filter((m) => m.to_id === playerId)
        .sort((a, b) => b.id - a.id);
      unreadCount = inRows.filter((m) => Number(m.read_at || 0) === 0).length;
      inbox = inRows.slice(0, 50).map(formatDmRow);
      sent = MEM_STORE.directMessages
        .filter((m) => m.from_id === playerId)
        .sort((a, b) => b.id - a.id)
        .slice(0, 25)
        .map(formatDmRow);
      for (const b of MEM_STORE.socialBlocks.values()) {
        if (b.owner_id === playerId) {
          blocks.push(normalizeBlockRow(b));
        }
      }
      const recs = [];
      for (const r of MEM_STORE.recentPlayers.values()) {
        if (r.owner_id === playerId) recs.push(r);
      }
      recentPlayers = recs
        .sort((a, b) => b.last_met_ts - a.last_met_ts)
        .slice(0, 32)
        .map((r) => ({
          peer_id: r.peer_id,
          peer_name: r.peer_name,
          game_id: r.game_id,
          map_mode: r.map_mode,
          last_met_ts: r.last_met_ts
        }));
    }

    return jsonResponse({
      ok: true,
      unread_count: unreadCount,
      inbox,
      sent,
      blocks,
      recent_players: recentPlayers
    });
  } catch (err) {
    console.error("GET /api/messages failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load messages." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const reqPid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
    const authRes = await resolveAuthOwner(request, env, "/api/messages", rawBody, reqPid);
    if (!authRes.ok) return jsonResponse({ ok: false, error: authRes.error }, authRes.status);
    const playerId = authRes.playerId;
    const now = nowSec();
    const senderName = String(body.gamertag || (authRes.acc && authRes.acc.profile_name) || "Spartan").trim().slice(0, 36);
    const action = String(body.action || "").trim().toLowerCase();

    if (db) {
      await ensureMessagesSchema(db);
      await ensureSafetySchema(db);
    }

    if (action === "send_text") {
      const sanc = await checkSanctionBlock(db, playerId, "chat", now);
      if (sanc.blocked) return jsonResponse({ ok: false, error: sanc.message }, 403);
      if (!checkRateLimit(playerId, now)) {
        return jsonResponse({ ok: false, error: "Rate limit exceeded." }, 429);
      }
      const toId = String(body.to_id || "").trim().toUpperCase();
      const text = String(body.body || "").trim().slice(0, 280);
      if (!toId || !text) return jsonResponse({ ok: false, error: "to_id and body are required." }, 400);
      if (toId === playerId) return jsonResponse({ ok: false, error: "Cannot send a message to yourself." }, 400);
      if (await isBlockedBy(db, toId, playerId)) {
        return jsonResponse({ ok: false, error: "Recipient is not accepting messages from you." }, 403);
      }
      const exp = now + TEXT_TTL_SEC;
      let msgId = 0;
      if (db) {
        const res = await db.prepare(
          `INSERT INTO direct_messages (from_id, from_name, to_id, kind, body, audio_b64, duration_ms, read_at, created_at, expires_at)
           VALUES (?1, ?2, ?3, 'text', ?4, '', 0, 0, ?5, ?6)`
        ).bind(playerId, senderName, toId, text, now, exp).run();
        msgId = Number((res.meta && res.meta.last_row_id) || 0);
      } else {
        msgId = MEM_STORE.nextDmId++;
        MEM_STORE.directMessages.push({
          id: msgId, from_id: playerId, from_name: senderName, to_id: toId,
          kind: "text", body: text, audio_b64: "", duration_ms: 0, read_at: 0,
          created_at: now, expires_at: exp
        });
      }
      return jsonResponse({ ok: true, id: msgId, kind: "text" });
    }

    if (action === "send_voice") {
      const sanc = await checkSanctionBlock(db, playerId, "voice", now);
      if (sanc.blocked) return jsonResponse({ ok: false, error: sanc.message }, 403);
      if (!checkRateLimit(playerId, now)) {
        return jsonResponse({ ok: false, error: "Rate limit exceeded." }, 429);
      }
      const toId = String(body.to_id || "").trim().toUpperCase();
      const audioB64 = String(body.audio_b64 || "").replace(/\s+/g, "");
      const caption = String(body.body || "").trim().slice(0, 120);
      const durMs = Math.max(300, Math.min(15500, Math.floor(Number(body.duration_ms || 0))));
      if (!toId || !audioB64) return jsonResponse({ ok: false, error: "to_id and audio_b64 are required." }, 400);
      if (toId === playerId) return jsonResponse({ ok: false, error: "Cannot send a voice message to yourself." }, 400);
      if (audioB64.length > MAX_VOICE_B64) {
        return jsonResponse({ ok: false, error: "Voice message exceeds 67 KB limit." }, 413);
      }
      if (!/^[A-Za-z0-9+/]+={0,2}$/.test(audioB64) || !audioB64.startsWith("T2dnUw")) {
        return jsonResponse({ ok: false, error: "Invalid Ogg Opus audio payload." }, 400);
      }
      if (await isBlockedBy(db, toId, playerId)) {
        return jsonResponse({ ok: false, error: "Recipient is not accepting voice messages from you." }, 403);
      }
      const exp = now + VOICE_TTL_SEC;
      let msgId = 0;
      if (db) {
        const res = await db.prepare(
          `INSERT INTO direct_messages (from_id, from_name, to_id, kind, body, audio_b64, duration_ms, read_at, created_at, expires_at)
           VALUES (?1, ?2, ?3, 'voice', ?4, ?5, ?6, 0, ?7, ?8)`
        ).bind(playerId, senderName, toId, caption, audioB64, durMs, now, exp).run();
        msgId = Number((res.meta && res.meta.last_row_id) || 0);
      } else {
        msgId = MEM_STORE.nextDmId++;
        MEM_STORE.directMessages.push({
          id: msgId, from_id: playerId, from_name: senderName, to_id: toId,
          kind: "voice", body: caption, audio_b64: audioB64, duration_ms: durMs, read_at: 0,
          created_at: now, expires_at: exp
        });
      }
      return jsonResponse({ ok: true, id: msgId, kind: "voice", duration_ms: durMs });
    }

    if (action === "mark_read") {
      const msgId = Number(body.msg_id || 0);
      const markAll = Boolean(body.all);
      if (db) {
        if (markAll) {
          await db.prepare("UPDATE direct_messages SET read_at = ?1 WHERE to_id = ?2 AND read_at = 0").bind(now, playerId).run();
        } else if (msgId > 0) {
          await db.prepare("UPDATE direct_messages SET read_at = ?1 WHERE id = ?2 AND to_id = ?3").bind(now, msgId, playerId).run();
        }
      } else {
        for (const m of MEM_STORE.directMessages) {
          if (m.to_id === playerId && (markAll || m.id === msgId)) m.read_at = now;
        }
      }
      return jsonResponse({ ok: true });
    }

    if (action === "delete") {
      const msgId = Number(body.msg_id || 0);
      if (!(msgId > 0)) return jsonResponse({ ok: false, error: "Invalid msg_id." }, 400);
      if (db) {
        await db.prepare("DELETE FROM direct_messages WHERE id = ?1 AND (to_id = ?2 OR from_id = ?2)").bind(msgId, playerId).run();
      } else {
        MEM_STORE.directMessages = MEM_STORE.directMessages.filter(
          (m) => !(m.id === msgId && (m.to_id === playerId || m.from_id === playerId))
        );
      }
      return jsonResponse({ ok: true });
    }

    if (action === "safety_set" || action === "block" || action === "mute_set") {
      const targetId = String(body.target_id || "").trim().toUpperCase();
      const targetName = String(body.target_name || targetId).trim().slice(0, 36);
      if (!targetId) return jsonResponse({ ok: false, error: "target_id required." }, 400);
      if (targetId === playerId) return jsonResponse({ ok: false, error: "Cannot block or mute yourself." }, 400);
      let blocked = 0;
      let muteVoice = 0;
      let muteChat = 0;
      if (action === "safety_set") {
        blocked = body.blocked ? 1 : 0;
        muteVoice = blocked ? 1 : (body.mute_voice ? 1 : 0);
        muteChat = blocked ? 1 : (body.mute_chat ? 1 : 0);
      } else if (action === "mute_set") {
        blocked = body.muted_only === 0 ? 1 : 0;
        muteVoice = 1;
        muteChat = body.mute_chat !== undefined ? (body.mute_chat ? 1 : 0) : blocked;
      } else {
        const legacyMutedOnly = body.muted_only ? 1 : 0;
        blocked = legacyMutedOnly ? 0 : 1;
        muteVoice = 1;
        muteChat = blocked ? 1 : 0;
      }
      const mutedOnly = blocked ? 0 : 1;

      if (!blocked && !muteVoice && !muteChat) {
        if (db) {
          await db.prepare("DELETE FROM social_blocks WHERE owner_id = ?1 AND target_id = ?2").bind(playerId, targetId).run();
        } else {
          MEM_STORE.socialBlocks.delete(`${playerId}|${targetId}`);
        }
        return jsonResponse({ ok: true, target_id: targetId, muted_only: 0, mute_voice: 0, mute_chat: 0, blocked: 0 });
      }

      if (db) {
        const stmts = [
          db.prepare(
            `INSERT INTO social_blocks (owner_id, target_id, target_name, muted_only, mute_voice, mute_chat, blocked, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)
             ON CONFLICT(owner_id, target_id) DO UPDATE SET
               target_name = excluded.target_name,
               muted_only = excluded.muted_only,
               mute_voice = excluded.mute_voice,
               mute_chat = excluded.mute_chat,
               blocked = excluded.blocked`
          ).bind(playerId, targetId, targetName, mutedOnly, muteVoice, muteChat, blocked, now)
        ];
        if (blocked) {
          const [ua, ub] = playerId < targetId ? [playerId, targetId] : [targetId, playerId];
          stmts.push(db.prepare("DELETE FROM social_friends WHERE user_a = ?1 AND user_b = ?2").bind(ua, ub));
          stmts.push(db.prepare("UPDATE social_invites SET acked = 1 WHERE to_id = ?1 AND from_id = ?2").bind(playerId, targetId));
        }
        await db.batch(stmts);
      } else {
        MEM_STORE.socialBlocks.set(`${playerId}|${targetId}`, {
          owner_id: playerId, target_id: targetId, target_name: targetName,
          muted_only: mutedOnly, mute_voice: muteVoice, mute_chat: muteChat, blocked, created_at: now
        });
        if (blocked && MEM_STORE.socialFriends) {
          const [ua, ub] = playerId < targetId ? [playerId, targetId] : [targetId, playerId];
          MEM_STORE.socialFriends.delete(`${ua}|${ub}`);
        }
      }
      return jsonResponse({ ok: true, target_id: targetId, muted_only: mutedOnly, mute_voice: muteVoice, mute_chat: muteChat, blocked });
    }

    if (action === "unblock") {
      const targetId = String(body.target_id || "").trim().toUpperCase();
      if (!targetId) return jsonResponse({ ok: false, error: "target_id required." }, 400);
      if (db) {
        await db.prepare("DELETE FROM social_blocks WHERE owner_id = ?1 AND target_id = ?2").bind(playerId, targetId).run();
      } else {
        MEM_STORE.socialBlocks.delete(`${playerId}|${targetId}`);
      }
      return jsonResponse({ ok: true, target_id: targetId });
    }

    if (action === "record_recent") {
      const peers = Array.isArray(body.peers) ? body.peers.slice(0, 16) : [];
      let recorded = 0;
      for (const p of peers) {
        const peerId = String((p && p.player_id) || "").trim().toUpperCase();
        const peerName = String((p && p.gamertag) || peerId).trim().slice(0, 36);
        const gameId = normalizeGameId((p && p.game_id) || "faberce");
        const mapMode = String((p && p.map_mode) || "").trim().slice(0, 60);
        if (!peerId || peerId === playerId) continue;
        if (db) {
          await db.prepare(
            `INSERT INTO recent_players (owner_id, peer_id, peer_name, game_id, map_mode, last_met_ts)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6)
             ON CONFLICT(owner_id, peer_id) DO UPDATE SET
               peer_name = excluded.peer_name,
               game_id = excluded.game_id,
               map_mode = excluded.map_mode,
               last_met_ts = excluded.last_met_ts`
          ).bind(playerId, peerId, peerName, gameId, mapMode, now).run();
        } else {
          MEM_STORE.recentPlayers.set(`${playerId}|${peerId}`, {
            owner_id: playerId, peer_id: peerId, peer_name: peerName,
            game_id: gameId, map_mode: mapMode, last_met_ts: now
          });
        }
        recorded++;
      }
      if (db && recorded > 0) {
        await db.prepare(
          `DELETE FROM recent_players WHERE owner_id = ?1 AND peer_id NOT IN (
             SELECT peer_id FROM recent_players WHERE owner_id = ?1 ORDER BY last_met_ts DESC LIMIT 32
           )`
        ).bind(playerId).run();
      }
      return jsonResponse({ ok: true, recorded });
    }

    return jsonResponse({ ok: false, error: "Unknown messages action." }, 400);
  } catch (err) {
    console.error("POST /api/messages failed:", err);
    return jsonResponse({ ok: false, error: "Messages action failed." }, 400);
  }
}
