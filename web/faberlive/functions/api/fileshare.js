/**
 * Cloudflare Pages Function — /api/fileshare (FaberOnline v4.0.0)
 * Community F10 screenshot gallery & likes stored in D1 (capped <= 520 KB base64 PNG/JPEG).
 */

import {
  CORS_HEADERS,
  jsonResponse,
  normalizeGameId,
  nowSec,
  randomTokenHex,
  resolveAccountByToken,
  verifyGameClientRequest,
  checkRateLimit,
  getClientIp
} from "../_lib/security.js";

const MEM_FILESHARE = [];
const MEM_FILESHARE_LIKES = new Set();

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

async function ensureFileshareTable(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS fileshare_items (
         item_id TEXT PRIMARY KEY,
         owner_id TEXT NOT NULL,
         gamertag TEXT NOT NULL,
         title TEXT NOT NULL,
         edition TEXT DEFAULT 'faberce',
         image_b64 TEXT NOT NULL,
         likes INTEGER DEFAULT 0,
         created_at INTEGER NOT NULL
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS fileshare_likes (
         item_id TEXT NOT NULL,
         player_id TEXT NOT NULL,
         created_at INTEGER NOT NULL,
         PRIMARY KEY (item_id, player_id)
       )`
    )
  ]);
}

export async function onRequestGet(context) {
  const { env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureFileshareTable(db);

    let items = [];
    if (db) {
      const rows = (
        await db
          .prepare(
            `SELECT item_id, owner_id, gamertag, title, edition, image_b64, likes, created_at
             FROM fileshare_items ORDER BY created_at DESC LIMIT 24`
          )
          .all()
      )?.results || [];
      items = rows.map((r) => ({
        item_id: r.item_id,
        gamertag: r.gamertag,
        title: r.title,
        edition: r.edition,
        image_b64: r.image_b64,
        likes: Number(r.likes || 0),
        created_at: Number(r.created_at || 0)
      }));
    } else {
      items = MEM_FILESHARE.slice(0, 24);
    }

    return jsonResponse({ ok: true, items });
  } catch (err) {
    console.error("GET /api/fileshare failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load file share items." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureFileshareTable(db);

    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const pid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const verify = await verifyGameClientRequest(request, env, "/api/fileshare", rawBody, pid);
      if (!verify.ok || verify.mode === "legacy") {
        return jsonResponse({ ok: false, error: verify.error || "Signed identity or Bearer account required." }, verify.status || 401);
      }
    } else if (pid) {
      const owns = pid === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
      if (!owns) {
        return jsonResponse({ ok: false, error: "Session token does not own target player_id." }, 403);
      }
    }

    const action = String(body.action || "upload").trim().toLowerCase();
    const now = nowSec();

    if (action === "like") {
      const itemId = String(body.item_id || "").trim().slice(0, 64);
      const likerId = (acc && acc.user_id) ? `acct:${acc.user_id}` : (pid ? `pid:${pid}` : "");
      if (!itemId) return jsonResponse({ ok: false, error: "Missing item_id." }, 400);
      if (!likerId) return jsonResponse({ ok: false, error: "Authentication required to like items." }, 401);
      if (db) {
        const existing = await db.prepare("SELECT item_id, likes FROM fileshare_items WHERE item_id = ?1").bind(itemId).first();
        if (!existing) return jsonResponse({ ok: false, error: "File share item not found." }, 404);
        const ins = await db
          .prepare("INSERT OR IGNORE INTO fileshare_likes (item_id, player_id, created_at) VALUES (?1, ?2, ?3)")
          .bind(itemId, likerId, now)
          .run();
        const inserted = Number((ins && ins.meta && ins.meta.changes) || 0) === 1;
        if (inserted) {
          await db.prepare("UPDATE fileshare_items SET likes = likes + 1 WHERE item_id = ?1").bind(itemId).run();
        }
        return jsonResponse({
          ok: true,
          item_id: itemId,
          already_liked: !inserted,
          likes: Number(existing.likes || 0) + (inserted ? 1 : 0)
        });
      } else {
        const it = MEM_FILESHARE.find((x) => x.item_id === itemId);
        if (!it) return jsonResponse({ ok: false, error: "File share item not found." }, 404);
        const likeKey = `${itemId}|${likerId}`;
        const inserted = !MEM_FILESHARE_LIKES.has(likeKey);
        if (inserted) {
          MEM_FILESHARE_LIKES.add(likeKey);
          it.likes = Number(it.likes || 0) + 1;
        }
        return jsonResponse({
          ok: true,
          item_id: itemId,
          already_liked: !inserted,
          likes: Number(it.likes || 0)
        });
      }
    }

    if (action === "upload") {
      const ownerId = (acc && acc.user_id) ? `acct:${acc.user_id}` : `pid:${pid}`;
      const rlUser = await checkRateLimit(db, `fs:up:${ownerId}`, 10, 86400);
      const rlIp = await checkRateLimit(db, `fs:upip:${getClientIp(request)}`, 20, 86400);
      if (!rlUser.ok || !rlIp.ok) {
        const ra = Math.max(rlUser.retryAfter || 0, rlIp.retryAfter || 0, 1);
        return jsonResponse({ ok: false, error: "Daily fileshare upload limit reached." }, 429, { "Retry-After": String(ra) });
      }
      const gamertag = String(body.gamertag || (acc && acc.profile_name) || "Spartan").trim().slice(0, 32);
      const title = String(body.title || "F10 Capture").trim().slice(0, 64);
      const edition = normalizeGameId(body.edition || "faberce");
      const b64 = String(body.image_b64 || "").trim();
      if (!b64 || b64.length > 520000 || b64.length % 4 !== 0 ||
          !/^[A-Za-z0-9+/]+={0,2}$/.test(b64) ||
          (!b64.startsWith("iVBORw0K") && !b64.startsWith("/9j/"))) {
        return jsonResponse({ ok: false, error: "Image must be a valid <= 520 KB PNG or JPEG base64 payload." }, 400);
      }
      const itemId = `fs_${randomTokenHex(6)}`;
      if (db) {
        await db
          .prepare(
            `INSERT INTO fileshare_items (item_id, owner_id, gamertag, title, edition, image_b64, likes, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, 0, ?7)`
          )
          .bind(itemId, ownerId, gamertag, title, edition, b64, now)
          .run();
      } else {
        MEM_FILESHARE.unshift({ item_id: itemId, gamertag, title, edition, image_b64: b64, likes: 0, created_at: now });
      }
      return jsonResponse({ ok: true, item_id: itemId });
    }

    return jsonResponse({ ok: false, error: "Unsupported fileshare action." }, 400);
  } catch (err) {
    console.error("POST /api/fileshare failed:", err);
    return jsonResponse({ ok: false, error: "Invalid fileshare request." }, 400);
  }
}
