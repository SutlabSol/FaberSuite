/**
 * Cloudflare Pages Function — /api/saves
 * Account-Linked Cross-PC Cloud Save Sync (FSV1 zlib archives, chunked in D1).
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  nowSec,
  resolveAccountByToken,
  verifyGameClientRequest,
  checkRateLimit,
  getClientIp
} from "../_lib/security.js";

const VALID_SCOPES = new Set(["suite", "faberce", "openforge", "stubbs", "faberh3", "faberodst"]);
const MAX_CHUNKS = 24;
const MAX_CHUNK_B64_LEN = 270000;

export async function ensureCloudSavesSchema(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS cloud_saves (
         owner_id TEXT NOT NULL,
         scope TEXT NOT NULL,
         profile_name TEXT DEFAULT '',
         revision INTEGER DEFAULT 1,
         sha256 TEXT NOT NULL,
         raw_size INTEGER DEFAULT 0,
         comp_size INTEGER DEFAULT 0,
         chunk_count INTEGER DEFAULT 0,
         file_count INTEGER DEFAULT 0,
         device_id TEXT DEFAULT '',
         updated_at INTEGER NOT NULL,
         PRIMARY KEY (owner_id, scope)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS cloud_save_chunks (
         owner_id TEXT NOT NULL,
         scope TEXT NOT NULL,
         chunk_index INTEGER NOT NULL,
         data_b64 TEXT NOT NULL,
         PRIMARY KEY (owner_id, scope, chunk_index)
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_cloud_saves_owner ON cloud_saves(owner_id, updated_at DESC)")
  ]);
}

function normalizeScope(raw) {
  const s = String(raw || "").trim().toLowerCase();
  return VALID_SCOPES.has(s) ? s : "";
}

async function listOwnerSaves(db, ownerId) {
  if (db) {
    const { results } = await db
      .prepare(
        `SELECT owner_id, scope, profile_name, revision, sha256, raw_size, comp_size,
                chunk_count, file_count, device_id, updated_at
         FROM cloud_saves WHERE owner_id = ?1 ORDER BY scope ASC`
      )
      .bind(ownerId)
      .all();
    return results || [];
  }
  const rows = [];
  const prefix = `${ownerId}|`;
  for (const [key, val] of MEM_STORE.cloudSaves.entries()) {
    if (key.startsWith(prefix)) rows.push(val);
  }
  rows.sort((a, b) => a.scope.localeCompare(b.scope));
  return rows;
}

async function getSaveMeta(db, ownerId, scope) {
  if (db) {
    return await db
      .prepare(
        `SELECT owner_id, scope, profile_name, revision, sha256, raw_size, comp_size,
                chunk_count, file_count, device_id, updated_at
         FROM cloud_saves WHERE owner_id = ?1 AND scope = ?2`
      )
      .bind(ownerId, scope)
      .first();
  }
  return MEM_STORE.cloudSaves.get(`${ownerId}|${scope}`) || null;
}

async function getSaveChunk(db, ownerId, scope, chunkIndex) {
  if (db) {
    const row = await db
      .prepare(
        `SELECT data_b64 FROM cloud_save_chunks
         WHERE owner_id = ?1 AND scope = ?2 AND chunk_index = ?3`
      )
      .bind(ownerId, scope, chunkIndex)
      .first();
    return row ? String(row.data_b64 || "") : null;
  }
  const val = MEM_STORE.cloudSaveChunks.get(`${ownerId}|${scope}|${chunkIndex}`);
  return val !== undefined ? String(val) : null;
}

async function upsertSaveChunk(db, ownerId, scope, chunkIndex, dataB64) {
  if (db) {
    await db
      .prepare(
        `INSERT INTO cloud_save_chunks (owner_id, scope, chunk_index, data_b64)
         VALUES (?1, ?2, ?3, ?4)
         ON CONFLICT(owner_id, scope, chunk_index) DO UPDATE SET data_b64 = excluded.data_b64`
      )
      .bind(ownerId, scope, chunkIndex, dataB64)
      .run();
    return;
  }
  MEM_STORE.cloudSaveChunks.set(`${ownerId}|${scope}|${chunkIndex}`, dataB64);
}

async function commitSaveMeta(db, meta) {
  if (db) {
    await db.batch([
      db.prepare(
        `INSERT INTO cloud_saves
           (owner_id, scope, profile_name, revision, sha256, raw_size, comp_size,
            chunk_count, file_count, device_id, updated_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)
         ON CONFLICT(owner_id, scope) DO UPDATE SET
           profile_name = excluded.profile_name,
           revision = excluded.revision,
           sha256 = excluded.sha256,
           raw_size = excluded.raw_size,
           comp_size = excluded.comp_size,
           chunk_count = excluded.chunk_count,
           file_count = excluded.file_count,
           device_id = excluded.device_id,
           updated_at = excluded.updated_at`
      ).bind(
        meta.owner_id,
        meta.scope,
        meta.profile_name,
        meta.revision,
        meta.sha256,
        meta.raw_size,
        meta.comp_size,
        meta.chunk_count,
        meta.file_count,
        meta.device_id,
        meta.updated_at
      ),
      db.prepare(
        `DELETE FROM cloud_save_chunks WHERE owner_id = ?1 AND scope = ?2 AND chunk_index >= ?3`
      ).bind(meta.owner_id, meta.scope, meta.chunk_count)
    ]);
    return;
  }
  MEM_STORE.cloudSaves.set(`${meta.owner_id}|${meta.scope}`, { ...meta });
  const prefix = `${meta.owner_id}|${meta.scope}|`;
  for (const key of Array.from(MEM_STORE.cloudSaveChunks.keys())) {
    if (key.startsWith(prefix)) {
      const idx = Number(key.slice(prefix.length));
      if (Number.isFinite(idx) && idx >= meta.chunk_count) {
        MEM_STORE.cloudSaveChunks.delete(key);
      }
    }
  }
}

async function deleteScopeSave(db, ownerId, scope) {
  if (db) {
    await db.batch([
      db.prepare("DELETE FROM cloud_save_chunks WHERE owner_id = ?1 AND scope = ?2").bind(ownerId, scope),
      db.prepare("DELETE FROM cloud_saves WHERE owner_id = ?1 AND scope = ?2").bind(ownerId, scope)
    ]);
    return;
  }
  MEM_STORE.cloudSaves.delete(`${ownerId}|${scope}`);
  const prefix = `${ownerId}|${scope}|`;
  for (const key of Array.from(MEM_STORE.cloudSaveChunks.keys())) {
    if (key.startsWith(prefix)) MEM_STORE.cloudSaveChunks.delete(key);
  }
}

async function resolveOwnerForSaves(request, env, rawBody, body) {
  const auth = request.headers.get("Authorization") || "";
  const bearer = auth.replace(/^Bearer\s+/i, "").trim();
  const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
  if (acc && acc.user_id) {
    return {
      ok: true,
      ownerId: `acc:${acc.user_id}`,
      profileName: String(acc.profile_name || acc.username || "Spartan").trim(),
      acc
    };
  }
  const reqPlayer = String(
    (body && body.player_id) || request.headers.get("X-Faber-Player") || ""
  ).trim().toUpperCase();
  if (!rawBody || !reqPlayer) {
    return { ok: false, status: 401, error: "HaloStats.cc Bearer account token or signed player headers required." };
  }
  const verify = await verifyGameClientRequest(request, env, "/api/saves", rawBody, reqPlayer);
  if (!verify.ok || verify.mode === "legacy") {
    return {
      ok: false,
      status: verify.status || 401,
      error: verify.error || "Authenticated account or signed FaberCE identity required."
    };
  }
  return {
    ok: true,
    ownerId: `dev:${reqPlayer}`,
    profileName: "",
    acc: null
  };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureCloudSavesSchema(db);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    if (!acc || !acc.user_id) {
      return jsonResponse({ ok: false, error: "Bearer account authentication required." }, 401);
    }

    const ownerId = `acc:${acc.user_id}`;
    const url = new URL(request.url);
    const action = String(url.searchParams.get("action") || "manifest").trim().toLowerCase();

    if (action === "manifest") {
      const scopes = await listOwnerSaves(db, ownerId);
      return jsonResponse({
        ok: true,
        owner_id: ownerId,
        profile_name: String(acc.profile_name || acc.username || "").trim(),
        scopes
      });
    }

    if (action === "pull") {
      const scope = normalizeScope(url.searchParams.get("scope"));
      const chunkIdx = Number(url.searchParams.get("chunk") || 0);
      if (!scope) {
        return jsonResponse({ ok: false, error: "Invalid save scope." }, 400);
      }
      const meta = await getSaveMeta(db, ownerId, scope);
      if (!meta) {
        return jsonResponse({ ok: false, not_found: true, error: `No cloud save stored for scope '${scope}'.` }, 404);
      }
      if (!Number.isInteger(chunkIdx) || chunkIdx < 0 || chunkIdx >= Number(meta.chunk_count || 0)) {
        return jsonResponse({ ok: false, error: "Invalid chunk index." }, 400);
      }
      const dataB64 = await getSaveChunk(db, ownerId, scope, chunkIdx);
      if (dataB64 === null) {
        return jsonResponse({ ok: false, error: "Missing cloud save chunk." }, 404);
      }
      return jsonResponse({
        ok: true,
        owner_id: ownerId,
        scope,
        meta,
        chunk_index: chunkIdx,
        chunk_count: Number(meta.chunk_count || 1),
        data_b64: dataB64
      });
    }

    return jsonResponse({ ok: false, error: "Unsupported action." }, 400);
  } catch (err) {
    console.error("GET /api/saves failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load cloud saves." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureCloudSavesSchema(db);

    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const authRes = await resolveOwnerForSaves(request, env, rawBody, body);
    if (!authRes.ok) {
      return jsonResponse({ ok: false, error: authRes.error }, authRes.status || 401);
    }

    const ownerId = authRes.ownerId;
    const action = String(body.action || "manifest").trim().toLowerCase();

    if (action === "manifest") {
      const scopes = await listOwnerSaves(db, ownerId);
      return jsonResponse({
        ok: true,
        owner_id: ownerId,
        profile_name: authRes.profileName,
        scopes
      });
    }

    if (action === "pull") {
      const scope = normalizeScope(body.scope);
      const chunkIdx = Number(body.chunk_index ?? body.chunk ?? 0);
      if (!scope) {
        return jsonResponse({ ok: false, error: "Invalid save scope." }, 400);
      }
      const meta = await getSaveMeta(db, ownerId, scope);
      if (!meta) {
        return jsonResponse({ ok: false, not_found: true, error: `No cloud save stored for scope '${scope}'.` }, 404);
      }
      if (!Number.isInteger(chunkIdx) || chunkIdx < 0 || chunkIdx >= Number(meta.chunk_count || 0)) {
        return jsonResponse({ ok: false, error: "Invalid chunk index." }, 400);
      }
      const dataB64 = await getSaveChunk(db, ownerId, scope, chunkIdx);
      if (dataB64 === null) {
        return jsonResponse({ ok: false, error: "Missing cloud save chunk." }, 404);
      }
      return jsonResponse({
        ok: true,
        owner_id: ownerId,
        scope,
        meta,
        chunk_index: chunkIdx,
        chunk_count: Number(meta.chunk_count || 1),
        data_b64: dataB64
      });
    }

    if (action === "push" || action === "push_chunk") {
      const rlOwner = await checkRateLimit(db, `saves:push:${ownerId}`, 240, 3600);
      const rlIp = await checkRateLimit(db, `saves:ip:${getClientIp(request)}`, 400, 3600);
      if (!rlOwner.ok || !rlIp.ok) {
        const ra = Math.max(rlOwner.retryAfter || 0, rlIp.retryAfter || 0, 1);
        return jsonResponse({ ok: false, error: "Cloud save upload rate limit reached. Please wait." }, 429, { "Retry-After": String(ra) });
      }
      const scope = normalizeScope(body.scope);
      if (!scope) {
        return jsonResponse({ ok: false, error: "Invalid save scope." }, 400);
      }
      const chunkCount = Number(body.chunk_count ?? 1);
      const chunkIndex = Number(body.chunk_index ?? 0);
      if (!Number.isInteger(chunkCount) || chunkCount < 1 || chunkCount > MAX_CHUNKS) {
        return jsonResponse({ ok: false, error: `chunk_count must be between 1 and ${MAX_CHUNKS}.` }, 400);
      }
      if (!Number.isInteger(chunkIndex) || chunkIndex < 0 || chunkIndex >= chunkCount) {
        return jsonResponse({ ok: false, error: "chunk_index out of range." }, 400);
      }
      const dataB64 = String(body.data_b64 || "");
      if (!dataB64 || dataB64.length > MAX_CHUNK_B64_LEN || !/^[A-Za-z0-9+/=]+$/.test(dataB64)) {
        return jsonResponse({ ok: false, error: "Invalid or oversized chunk payload." }, 400);
      }
      const sha256 = String(body.sha256 || "").trim().toLowerCase();
      if (!/^[0-9a-f]{64}$/.test(sha256)) {
        return jsonResponse({ ok: false, error: "Valid 64-char sha256 hex digest is required." }, 400);
      }

      await upsertSaveChunk(db, ownerId, scope, chunkIndex, dataB64);

      if (chunkIndex < chunkCount - 1) {
        return jsonResponse({
          ok: true,
          committed: false,
          owner_id: ownerId,
          scope,
          chunk_index: chunkIndex,
          chunk_count: chunkCount
        });
      }

      const existing = await getSaveMeta(db, ownerId, scope);
      const nextRev = Number(existing?.revision || 0) + 1;
      const now = nowSec();
      const meta = {
        owner_id: ownerId,
        scope,
        profile_name: String(body.profile_name || authRes.profileName || "").trim().slice(0, 32),
        revision: nextRev,
        sha256,
        raw_size: Math.max(0, Number(body.raw_size || 0) | 0),
        comp_size: Math.max(0, Number(body.comp_size || 0) | 0),
        chunk_count: chunkCount,
        file_count: Math.max(0, Number(body.file_count || 0) | 0),
        device_id: String(body.device_id || "").trim().toUpperCase().slice(0, 24),
        updated_at: now
      };
      await commitSaveMeta(db, meta);

      return jsonResponse({
        ok: true,
        committed: true,
        owner_id: ownerId,
        scope,
        revision: nextRev,
        sha256,
        chunk_count: chunkCount,
        updated_at: now,
        meta
      });
    }

    if (action === "delete") {
      const scope = normalizeScope(body.scope);
      if (!scope) {
        return jsonResponse({ ok: false, error: "Invalid save scope." }, 400);
      }
      await deleteScopeSave(db, ownerId, scope);
      return jsonResponse({ ok: true, owner_id: ownerId, scope, deleted: true });
    }

    return jsonResponse({ ok: false, error: "Unsupported action." }, 400);
  } catch (err) {
    console.error("POST /api/saves failed:", err);
    return jsonResponse({ ok: false, error: "Cloud save request failed." }, 500);
  }
}
