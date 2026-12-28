/**
 * Cloudflare Pages Function — /api/clips/:id/media?kind=mp4|telemetry|project|thumb
 * Serves R2 objects with HTTP 206 Range support (for .mp4 seeking) or D1 fallback blobs,
 * strictly enforcing X-Content-Type-Options: nosniff and Content-Security-Policy: sandbox.
 */

import { CORS_HEADERS, jsonResponse } from "../../../_lib/security.js";
import {
  MEM_CLIPS,
  MEM_CLIP_BLOBS,
  base64ToBytes,
  ensureClipsSchema,
  isValidClipId
} from "../../../_lib/clips_store.js";

function mediaHeaders(mime, inline, filename) {
  return {
    ...CORS_HEADERS,
    "Content-Type": mime,
    "Content-Disposition": inline ? `inline; filename="${filename}"` : `attachment; filename="${filename}"`,
    "X-Content-Type-Options": "nosniff",
    "Content-Security-Policy": "sandbox",
    "Accept-Ranges": "bytes",
    "Cache-Control": "public, max-age=300"
  };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { request, env, params } = context;
  const id = String((params && params.id) || "");
  if (!isValidClipId(id)) return jsonResponse({ ok: false, error: "Invalid clip_id." }, 400);

  const url = new URL(request.url);
  const kind = String(url.searchParams.get("kind") || "").trim().toLowerCase();
  if (!["mp4", "telemetry", "project", "thumb"].includes(kind)) {
    return jsonResponse({ ok: false, error: "Invalid media kind." }, 400);
  }

  const db = (env && env.DB) || null;
  const bucket = (env && env.CLIPS_BUCKET) || null;
  if (db) await ensureClipsSchema(db);
  const row = db
    ? await db.prepare("SELECT * FROM shared_clips WHERE clip_id = ?1").bind(id).first()
    : MEM_CLIPS.get(id) || null;
  if (!row || Number(row.hidden || 0) === 1) {
    return jsonResponse({ ok: false, error: "Clip media not found." }, 404);
  }

  if (kind === "project") {
    if (!row.project_json) return jsonResponse({ ok: false, error: "No project edits attached." }, 404);
    return new Response(row.project_json, {
      status: 200,
      headers: mediaHeaders("application/json; charset=utf-8", false, `${id}.ftproj`)
    });
  }

  if (kind === "mp4") {
    if (!bucket || !row.mp4_r2_key) {
      return jsonResponse({ ok: false, error: "MP4 video unavailable." }, 404);
    }
    const rangeHdr = request.headers.get("Range") || "";
    const m = /^bytes=(\d+)-(\d*)$/.exec(rangeHdr);
    if (m) {
      const start = Number(m[1]);
      const obj = await bucket.get(row.mp4_r2_key, { range: { offset: start, length: m[2] ? Number(m[2]) - start + 1 : undefined } });
      if (!obj) return jsonResponse({ ok: false, error: "MP4 missing." }, 404);
      const total = Number(obj.size || row.mp4_bytes || 0);
      const end = m[2] ? Math.min(Number(m[2]), total - 1) : total - 1;
      return new Response(obj.body, {
        status: 206,
        headers: {
          ...mediaHeaders("video/mp4", true, `${id}.mp4`),
          "Content-Range": `bytes ${start}-${end}/${total}`,
          "Content-Length": String(Math.max(0, end - start + 1))
        }
      });
    }
    const obj = await bucket.get(row.mp4_r2_key);
    if (!obj) return jsonResponse({ ok: false, error: "MP4 missing." }, 404);
    return new Response(obj.body, { status: 200, headers: mediaHeaders("video/mp4", true, `${id}.mp4`) });
  }

  // telemetry or thumb: try R2 first, then D1 shared_clip_blobs fallback
  const r2Key = kind === "telemetry" ? row.telemetry_r2_key : row.thumb_r2_key;
  const isInline = kind === "thumb";
  const defaultMime = kind === "telemetry" ? "application/octet-stream" : (row.thumb_mime || "image/png");
  const dlName = kind === "telemetry" ? `${id}.ftheater` : `${id}_thumb.${defaultMime.includes("jpeg") ? "jpg" : defaultMime.includes("webp") ? "webp" : "png"}`;

  if (bucket && r2Key) {
    const obj = await bucket.get(r2Key);
    if (obj) {
      return new Response(obj.body, { status: 200, headers: mediaHeaders(defaultMime, isInline, dlName) });
    }
  }

  if (db) {
    const blob = await db
      .prepare("SELECT mime, data_b64 FROM shared_clip_blobs WHERE clip_id = ?1 AND kind = ?2")
      .bind(id, kind)
      .first();
    if (blob && blob.data_b64) {
      const bytes = base64ToBytes(blob.data_b64);
      return new Response(bytes, { status: 200, headers: mediaHeaders(blob.mime || defaultMime, isInline, dlName) });
    }
  } else {
    const mem = MEM_CLIP_BLOBS.get(`${id}|${kind}`);
    if (mem) {
      return new Response(mem.bytes, { status: 200, headers: mediaHeaders(mem.mime || defaultMime, isInline, dlName) });
    }
  }
  return jsonResponse({ ok: false, error: "Media not found." }, 404);
}
