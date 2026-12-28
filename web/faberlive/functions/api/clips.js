/**
 * Cloudflare Pages Function — /api/clips (FaberTheater Online Sharing v1)
 *
 * Data-only security policy:
 *  - Allows ONLY metadata, validated .mp4 (R2), FTHTR001 telemetry, path-scrubbed .ftproj, and PNG/JPEG/WebP thumbs.
 *  - Rejects native binary films (.ocreplay/.h2replay/.film) and retail assets (.map/.yelo/.exe/.dll/.zip).
 *  - Server-derived identity only (Bearer account or verified signed game client).
 */

import {
  CORS_HEADERS,
  checkRateLimit,
  getClientIp,
  jsonResponse,
  nowSec,
  randomTokenHex,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";
import { checkSanctionBlock, getViewerSafetySets, maskPlayerForViewer } from "../_lib/safety.js";
import {
  ALLOWED_CLIP_KINDS,
  ALLOWED_GAME_IDS,
  MAX_CLIPS_PER_USER,
  MAX_D1_BLOB_BYTES,
  MAX_MP4_BYTES,
  MAX_TELEMETRY_BYTES,
  MAX_THUMB_BYTES,
  MEM_CLIPS,
  MEM_CLIP_BLOBS,
  bytesToBase64,
  ensureClipsSchema,
  formatClipPublic,
  isForbiddenFilename,
  isValidBareMapFile,
  magicIsFtheater,
  magicIsMp4,
  sanitizeText,
  scrubProjectJson,
  sniffThumbMime
} from "../_lib/clips_store.js";

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    const r2Enabled = Boolean(env && env.CLIPS_BUCKET);
    if (db) await ensureClipsSchema(db);

    const url = new URL(request.url);
    const gameId = String(url.searchParams.get("game_id") || "").trim().toLowerCase();
    const kind = String(url.searchParams.get("clip_kind") || "").trim().toLowerCase();
    const sort = String(url.searchParams.get("sort") || "newest").trim().toLowerCase();
    const q = sanitizeText(url.searchParams.get("q") || "", 64).toLowerCase();
    const limit = Math.min(Math.max(Number(url.searchParams.get("limit") || 24), 1), 48);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const viewerAcc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const viewerId = viewerAcc ? String(viewerAcc.user_id || "").toUpperCase() : "";
    const safety = viewerId ? await getViewerSafetySets(db, viewerId) : { blockedByOwners: new Set() };

    let rows = [];
    if (db) {
      const clauses = ["hidden = 0", "visibility = 'public'"];
      const binds = [];
      if (gameId && gameId !== "all" && ALLOWED_GAME_IDS.has(gameId)) {
        binds.push(gameId);
        clauses.push(`game_id = ?${binds.length}`);
      }
      if (kind && kind !== "all" && ALLOWED_CLIP_KINDS.has(kind)) {
        binds.push(kind);
        clauses.push(`clip_kind = ?${binds.length}`);
      }
      if (q) {
        binds.push(`%${q}%`);
        clauses.push(`(LOWER(title) LIKE ?${binds.length} OR LOWER(map_file) LIKE ?${binds.length} OR LOWER(author_name) LIKE ?${binds.length})`);
      }
      const orderBy =
        sort === "likes" ? "like_count DESC, created_at DESC" :
        sort === "views" ? "view_count DESC, created_at DESC" :
        "created_at DESC";
      binds.push(limit);
      const sql = `SELECT * FROM shared_clips WHERE ${clauses.join(" AND ")} ORDER BY ${orderBy} LIMIT ?${binds.length}`;
      const res = await db.prepare(sql).bind(...binds).all();
      rows = (res && res.results) || [];
    } else {
      rows = Array.from(MEM_CLIPS.values()).filter((r) => {
        if (Number(r.hidden || 0) !== 0 || r.visibility !== "public") return false;
        if (gameId && gameId !== "all" && r.game_id !== gameId) return false;
        if (kind && kind !== "all" && r.clip_kind !== kind) return false;
        if (q && !(`${r.title} ${r.map_file} ${r.author_name}`.toLowerCase().includes(q))) return false;
        return true;
      });
      if (sort === "likes") rows.sort((a, b) => (b.like_count - a.like_count) || (b.created_at - a.created_at));
      else if (sort === "views") rows.sort((a, b) => (b.view_count - a.view_count) || (b.created_at - a.created_at));
      else rows.sort((a, b) => b.created_at - a.created_at);
      rows = rows.slice(0, limit);
    }

    const clips = rows.map((r) => {
      const pub = formatClipPublic(r);
      if (viewerId && safety.blockedByOwners.size > 0) {
        const masked = maskPlayerForViewer({ player_id: pub.author_id, gamertag: pub.author_name }, viewerId, safety.blockedByOwners);
        pub.author_name = masked.gamertag;
      }
      return pub;
    });

    return jsonResponse({ ok: true, r2_enabled: r2Enabled, clips });
  } catch (err) {
    console.error("GET /api/clips failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load shared clips." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    const bucket = (env && env.CLIPS_BUCKET) || null;
    if (db) await ensureClipsSchema(db);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const contentType = String(request.headers.get("Content-Type") || "").toLowerCase();

    let rawJsonText = "";
    let fields = {};
    let mp4Bytes = null;
    let fthBytes = null;
    let thumbBytes = null;
    let thumbMime = "";

    if (contentType.includes("multipart/form-data")) {
      if (!acc) {
        return jsonResponse({ ok: false, error: "Bearer account session required for multipart clip uploads." }, 401);
      }
      const fd = await request.formData();
      for (const [k, v] of fd.entries()) {
        if (typeof v === "string") {
          fields[k] = v;
        } else if (v && typeof v.arrayBuffer === "function") {
          if (isForbiddenFilename(v.name || "")) {
            return jsonResponse({ ok: false, error: `Forbidden file extension blocked: ${v.name}. Data-only uploads only.` }, 400);
          }
          const ab = new Uint8Array(await v.arrayBuffer());
          if (k === "mp4") mp4Bytes = ab;
          else if (k === "telemetry") fthBytes = ab;
          else if (k === "thumb") thumbBytes = ab;
          else return jsonResponse({ ok: false, error: `Unexpected upload part: ${k}` }, 400);
        }
      }
    } else {
      rawJsonText = await request.text();
      if (rawJsonText.length > 2 * 1024 * 1024) {
        return jsonResponse({ ok: false, error: "JSON payload exceeds 2 MB limit." }, 413);
      }
      try {
        fields = rawJsonText ? JSON.parse(rawJsonText) : {};
      } catch (_) {
        return jsonResponse({ ok: false, error: "Malformed JSON body." }, 400);
      }
      const pid = String(fields.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
      if (!acc) {
        const verify = await verifyGameClientRequest(request, env, "/api/clips", rawJsonText, pid);
        if (!verify.ok || verify.mode === "legacy") {
          return jsonResponse({ ok: false, error: verify.error || "Authentication required." }, verify.status || 401);
        }
        fields._verified_pid = pid;
      }
      if (typeof fields.telemetry_b64 === "string" && fields.telemetry_b64) {
        const bin = atob(fields.telemetry_b64);
        fthBytes = new Uint8Array(bin.length);
        for (let i = 0; i < bin.length; i++) fthBytes[i] = bin.charCodeAt(i);
      }
      if (typeof fields.thumb_b64 === "string" && fields.thumb_b64) {
        const bin = atob(fields.thumb_b64);
        thumbBytes = new Uint8Array(bin.length);
        for (let i = 0; i < bin.length; i++) thumbBytes[i] = bin.charCodeAt(i);
      }
      if (fields.filename && isForbiddenFilename(String(fields.filename))) {
        return jsonResponse({ ok: false, error: "Forbidden file extension blocked (data-only sharing rule)." }, 400);
      }
    }

    // Server-derived author identity (never trust request author_id/author_name)
    const authorId = acc ? `ACCT:${String(acc.user_id || "").toUpperCase()}` : `PID:${fields._verified_pid}`;
    const authorName = sanitizeText(acc ? (acc.profile_name || acc.username || "Spartan") : (fields.gamertag || "Spartan"), 32) || "Spartan";

    const sanction = await checkSanctionBlock(db, authorId.replace(/^(ACCT|PID):/, ""), "social");
    if (sanction.blocked) {
      return jsonResponse({ ok: false, error: sanction.message }, 403);
    }

    // Rate limiting & quota
    const rlUser = await checkRateLimit(db, `clips:up:${authorId}`, 5, 86400);
    const rlIp = await checkRateLimit(db, `clips:upip:${getClientIp(request)}`, 15, 86400);
    if (!rlUser.ok || !rlIp.ok) {
      const ra = Math.max(rlUser.retryAfter || 0, rlIp.retryAfter || 0, 1);
      return jsonResponse({ ok: false, error: "Daily clip upload limit reached." }, 429, { "Retry-After": String(ra) });
    }

    if (db) {
      const cntRow = await db.prepare("SELECT COUNT(*) AS cnt FROM shared_clips WHERE author_id = ?1").bind(authorId).first();
      if (Number((cntRow && cntRow.cnt) || 0) >= MAX_CLIPS_PER_USER) {
        return jsonResponse({ ok: false, error: `Clip quota reached (${MAX_CLIPS_PER_USER} active clips).` }, 400);
      }
    } else {
      const cur = Array.from(MEM_CLIPS.values()).filter((x) => x.author_id === authorId).length;
      if (cur >= MAX_CLIPS_PER_USER) {
        return jsonResponse({ ok: false, error: `Clip quota reached (${MAX_CLIPS_PER_USER} active clips).` }, 400);
      }
    }

    // Validate strict allowlists & bare map filename
    const gameId = String(fields.game_id || "").trim().toLowerCase();
    if (!ALLOWED_GAME_IDS.has(gameId)) {
      return jsonResponse({ ok: false, error: "Invalid game_id." }, 400);
    }
    const mapFile = String(fields.map_file || "").trim();
    if (!isValidBareMapFile(mapFile)) {
      return jsonResponse({ ok: false, error: "map_file must be a bare .map filename without directories." }, 400);
    }
    const clipKind = String(fields.clip_kind || "clip").trim().toLowerCase();
    if (!ALLOWED_CLIP_KINDS.has(clipKind)) {
      return jsonResponse({ ok: false, error: "Invalid clip_kind." }, 400);
    }
    const title = sanitizeText(fields.title || "", 96);
    if (!title) {
      return jsonResponse({ ok: false, error: "Clip title is required." }, 400);
    }
    const description = sanitizeText(fields.description || "", 500);
    const gametype = sanitizeText(fields.gametype || "", 40);
    const mapSha256 = String(fields.map_sha256 || "").trim().toLowerCase().replace(/[^a-f0-9]/g, "").slice(0, 64);
    const durationMs = Math.min(Math.max(Number(fields.duration_ms || 0), 0), 7200000);
    const visibility = String(fields.visibility || "public").trim().toLowerCase() === "unlisted" ? "unlisted" : "public";

    // Validate & scrub project_json
    let cleanProjectJson = "";
    if (fields.project_json !== undefined && fields.project_json !== "") {
      const pjRaw = typeof fields.project_json === "string" ? fields.project_json : JSON.stringify(fields.project_json);
      const scrubbed = scrubProjectJson(pjRaw);
      if (scrubbed === null) {
        return jsonResponse({ ok: false, error: "project_json must be a valid JSON object <= 512 KB." }, 400);
      }
      cleanProjectJson = scrubbed;
    }

    // Validate binary payloads
    if (mp4Bytes && mp4Bytes.length > 0) {
      if (mp4Bytes.length > MAX_MP4_BYTES || !magicIsMp4(mp4Bytes)) {
        return jsonResponse({ ok: false, error: "MP4 must have valid ftyp magic and be <= 50 MB." }, 400);
      }
      if (!bucket) {
        return jsonResponse({
          ok: false,
          code: "R2_NOT_ENABLED",
          error: "R2 storage bucket (CLIPS_BUCKET) is not enabled yet. Upload telemetry/project without MP4 or enable R2 in Cloudflare Dashboard."
        }, 503);
      }
    }
    if (fthBytes && fthBytes.length > 0) {
      if (fthBytes.length > MAX_TELEMETRY_BYTES || !magicIsFtheater(fthBytes)) {
        return jsonResponse({ ok: false, error: "Telemetry must have FTHTR001 magic and be <= 4 MB." }, 400);
      }
      if (!bucket && fthBytes.length > MAX_D1_BLOB_BYTES) {
        return jsonResponse({ ok: false, error: "Telemetry exceeds 900 KB D1 fallback limit until R2 is enabled." }, 503);
      }
    }
    if (thumbBytes && thumbBytes.length > 0) {
      thumbMime = sniffThumbMime(thumbBytes);
      if (!thumbMime || thumbBytes.length > MAX_THUMB_BYTES) {
        return jsonResponse({ ok: false, error: "Thumbnail must be valid PNG/JPEG/WebP <= 1 MB." }, 400);
      }
    }

    const clipId = `clp_${randomTokenHex(8)}`;
    const now = nowSec();
    let mp4Key = "", telKey = "", thumbKey = "";

    if (bucket) {
      if (mp4Bytes && mp4Bytes.length > 0) {
        mp4Key = `clips/${clipId}/clip.mp4`;
        await bucket.put(mp4Key, mp4Bytes, { httpMetadata: { contentType: "video/mp4" } });
      }
      if (fthBytes && fthBytes.length > 0) {
        telKey = `clips/${clipId}/match.ftheater`;
        await bucket.put(telKey, fthBytes, { httpMetadata: { contentType: "application/octet-stream" } });
      }
      if (thumbBytes && thumbBytes.length > 0) {
        const ext = thumbMime === "image/jpeg" ? "jpg" : (thumbMime === "image/webp" ? "webp" : "png");
        thumbKey = `clips/${clipId}/thumb.${ext}`;
        await bucket.put(thumbKey, thumbBytes, { httpMetadata: { contentType: thumbMime } });
      }
    }

    const record = {
      clip_id: clipId,
      author_id: authorId,
      author_name: authorName,
      game_id: gameId,
      title,
      description,
      map_file: mapFile,
      map_sha256: mapSha256,
      gametype,
      clip_kind: clipKind,
      duration_ms: durationMs,
      visibility,
      hidden: 0,
      has_mp4: (mp4Bytes && mp4Bytes.length > 0) ? 1 : 0,
      has_telemetry: (fthBytes && fthBytes.length > 0) ? 1 : 0,
      has_thumb: (thumbBytes && thumbBytes.length > 0) ? 1 : 0,
      mp4_r2_key: mp4Key,
      mp4_bytes: mp4Bytes ? mp4Bytes.length : 0,
      telemetry_r2_key: telKey,
      telemetry_bytes: fthBytes ? fthBytes.length : 0,
      thumb_r2_key: thumbKey,
      thumb_mime: thumbMime,
      project_json: cleanProjectJson,
      like_count: 0,
      view_count: 0,
      report_count: 0,
      created_at: now
    };

    if (db) {
      await db.prepare(
        `INSERT INTO shared_clips (
           clip_id, author_id, author_name, game_id, title, description,
           map_file, map_sha256, gametype, clip_kind, duration_ms, visibility, hidden,
           has_mp4, has_telemetry, has_thumb, mp4_r2_key, mp4_bytes,
           telemetry_r2_key, telemetry_bytes, thumb_r2_key, thumb_mime,
           project_json, like_count, view_count, report_count, created_at
         ) VALUES (
           ?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, 0,
           ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22, 0, 0, 0, ?23
         )`
      ).bind(
        record.clip_id, record.author_id, record.author_name, record.game_id, record.title, record.description,
        record.map_file, record.map_sha256, record.gametype, record.clip_kind, record.duration_ms, record.visibility,
        record.has_mp4, record.has_telemetry, record.has_thumb, record.mp4_r2_key, record.mp4_bytes,
        record.telemetry_r2_key, record.telemetry_bytes, record.thumb_r2_key, record.thumb_mime,
        record.project_json, record.created_at
      ).run();

      if (!bucket) {
        if (fthBytes && fthBytes.length > 0) {
          await db.prepare(
            "INSERT OR REPLACE INTO shared_clip_blobs (clip_id, kind, mime, data_b64, byte_length, created_at) VALUES (?1, 'telemetry', 'application/octet-stream', ?2, ?3, ?4)"
          ).bind(clipId, bytesToBase64(fthBytes), fthBytes.length, now).run();
        }
        if (thumbBytes && thumbBytes.length > 0) {
          await db.prepare(
            "INSERT OR REPLACE INTO shared_clip_blobs (clip_id, kind, mime, data_b64, byte_length, created_at) VALUES (?1, 'thumb', ?2, ?3, ?4, ?5)"
          ).bind(clipId, thumbMime, bytesToBase64(thumbBytes), thumbBytes.length, now).run();
        }
      }
    } else {
      MEM_CLIPS.set(clipId, record);
      if (fthBytes && fthBytes.length > 0) {
        MEM_CLIP_BLOBS.set(`${clipId}|telemetry`, { mime: "application/octet-stream", bytes: fthBytes });
      }
      if (thumbBytes && thumbBytes.length > 0) {
        MEM_CLIP_BLOBS.set(`${clipId}|thumb`, { mime: thumbMime, bytes: thumbBytes });
      }
    }

    return jsonResponse({ ok: true, clip: formatClipPublic(record) }, 200);
  } catch (err) {
    console.error("POST /api/clips failed:", err);
    return jsonResponse({ ok: false, error: "Invalid clip upload request." }, 400);
  }
}
