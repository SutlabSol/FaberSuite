/**
 * Cloudflare Pages Function — /api/clips/:id
 * GET: metadata + unique view count + safety masking
 * POST: like (idempotent) or report (auto-hide at >= 3 unique reporters)
 * DELETE: owner or admin hard delete (R2 + D1)
 */

import {
  CORS_HEADERS,
  getClientIp,
  jsonResponse,
  nowSec,
  randomTokenHex,
  resolveAccountByToken
} from "../../_lib/security.js";
import { ensureSafetySchema, getViewerSafetySets, maskPlayerForViewer } from "../../_lib/safety.js";
import {
  MEM_CLIPS,
  MEM_CLIP_BLOBS,
  MEM_CLIP_LIKES,
  MEM_CLIP_REPORTS,
  MEM_CLIP_VIEWS,
  ensureClipsSchema,
  formatClipPublic,
  isValidClipId,
  sanitizeText
} from "../../_lib/clips_store.js";

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

async function resolveViewer(request, env) {
  const auth = request.headers.get("Authorization") || "";
  const bearer = auth.replace(/^Bearer\s+/i, "").trim();
  return bearer ? await resolveAccountByToken(env, bearer) : null;
}

export async function onRequestGet(context) {
  const { request, env, params } = context;
  const id = String((params && params.id) || "");
  if (!isValidClipId(id)) return jsonResponse({ ok: false, error: "Invalid clip_id." }, 400);

  const db = (env && env.DB) || null;
  if (db) await ensureClipsSchema(db);
  const viewer = await resolveViewer(request, env);
  const viewerId = viewer ? `ACCT:${String(viewer.user_id || "").toUpperCase()}` : "";
  const isAdmin = Boolean(viewer && Number(viewer.is_admin || 0) === 1);

  const row = db
    ? await db.prepare("SELECT * FROM shared_clips WHERE clip_id = ?1").bind(id).first()
    : MEM_CLIPS.get(id) || null;
  if (!row) return jsonResponse({ ok: false, error: "Clip not found." }, 404);
  if (Number(row.hidden || 0) === 1 && row.author_id !== viewerId && !isAdmin) {
    return jsonResponse({ ok: false, error: "Clip unavailable." }, 404);
  }

  // Unique view counter
  const vkey = viewerId || `IP:${getClientIp(request)}`;
  if (db) {
    const ins = await db
      .prepare("INSERT OR IGNORE INTO shared_clip_views (clip_id, viewer_key, created_at) VALUES (?1, ?2, ?3)")
      .bind(id, vkey, nowSec())
      .run();
    if (Number((ins && ins.meta && ins.meta.changes) || 0) === 1) {
      await db.prepare("UPDATE shared_clips SET view_count = view_count + 1 WHERE clip_id = ?1").bind(id).run();
      row.view_count = Number(row.view_count || 0) + 1;
    }
  } else {
    const k = `${id}|${vkey}`;
    if (!MEM_CLIP_VIEWS.has(k)) {
      MEM_CLIP_VIEWS.add(k);
      row.view_count = Number(row.view_count || 0) + 1;
    }
  }

  const pub = formatClipPublic(row);
  if (viewer) {
    const safety = await getViewerSafetySets(db, viewer.user_id);
    const masked = maskPlayerForViewer({ player_id: pub.author_id, gamertag: pub.author_name }, viewer.user_id, safety.blockedByOwners);
    pub.author_name = masked.gamertag;
  }
  return jsonResponse({ ok: true, clip: pub });
}

export async function onRequestPost(context) {
  const { request, env, params } = context;
  const id = String((params && params.id) || "");
  if (!isValidClipId(id)) return jsonResponse({ ok: false, error: "Invalid clip_id." }, 400);

  const acc = await resolveViewer(request, env);
  if (!acc) return jsonResponse({ ok: false, error: "Sign in required." }, 401);
  const voterId = `ACCT:${String(acc.user_id || "").toUpperCase()}`;

  const db = (env && env.DB) || null;
  if (db) await ensureClipsSchema(db);
  const row = db
    ? await db.prepare("SELECT * FROM shared_clips WHERE clip_id = ?1").bind(id).first()
    : MEM_CLIPS.get(id) || null;
  if (!row) return jsonResponse({ ok: false, error: "Clip not found." }, 404);

  let body = {};
  try { body = await request.json(); } catch (_) { body = {}; }
  const action = String(body.action || "").trim().toLowerCase();
  const now = nowSec();

  if (action === "like") {
    if (db) {
      const ins = await db
        .prepare("INSERT OR IGNORE INTO shared_clip_likes (clip_id, voter_id, created_at) VALUES (?1, ?2, ?3)")
        .bind(id, voterId, now)
        .run();
      const added = Number((ins && ins.meta && ins.meta.changes) || 0) === 1;
      if (added) {
        await db.prepare("UPDATE shared_clips SET like_count = like_count + 1 WHERE clip_id = ?1").bind(id).run();
      }
      return jsonResponse({ ok: true, clip_id: id, already_liked: !added, like_count: Number(row.like_count || 0) + (added ? 1 : 0) });
    }
    const lk = `${id}|${voterId}`;
    const added = !MEM_CLIP_LIKES.has(lk);
    if (added) {
      MEM_CLIP_LIKES.add(lk);
      row.like_count = Number(row.like_count || 0) + 1;
    }
    return jsonResponse({ ok: true, clip_id: id, already_liked: !added, like_count: Number(row.like_count || 0) });
  }

  if (action === "report") {
    const category = sanitizeText(body.category || "inappropriate_content", 32) || "inappropriate_content";
    const details = sanitizeText(body.details || "", 400);
    let reportCount = 0;
    if (db) {
      await ensureSafetySchema(db);
      const rid = `rep_${randomTokenHex(6)}`;
      await db.prepare(
        `INSERT INTO player_reports (report_id, reporter_id, reporter_name, target_id, target_name, category, surface, context_ref, notes, status, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, 'fileshare', ?7, ?8, 'pending', ?9)`
      ).bind(rid, voterId, acc.profile_name || "Spartan", row.author_id, row.author_name, category, `clip:${id}`, details, now).run();
      const cntRow = await db.prepare(
        "SELECT COUNT(DISTINCT reporter_id) AS cnt FROM player_reports WHERE context_ref = ?1"
      ).bind(`clip:${id}`).first();
      reportCount = Number((cntRow && cntRow.cnt) || 1);
      const hide = reportCount >= 3 ? 1 : Number(row.hidden || 0);
      await db.prepare("UPDATE shared_clips SET report_count = ?1, hidden = ?2 WHERE clip_id = ?3").bind(reportCount, hide, id).run();
      return jsonResponse({ ok: true, clip_id: id, report_count: reportCount, hidden: hide });
    }
    if (!MEM_CLIP_REPORTS.has(id)) MEM_CLIP_REPORTS.set(id, new Set());
    MEM_CLIP_REPORTS.get(id).add(voterId);
    reportCount = MEM_CLIP_REPORTS.get(id).size;
    row.report_count = reportCount;
    if (reportCount >= 3) row.hidden = 1;
    return jsonResponse({ ok: true, clip_id: id, report_count: reportCount, hidden: Number(row.hidden || 0) });
  }

  return jsonResponse({ ok: false, error: "Unsupported action." }, 400);
}

export async function onRequestDelete(context) {
  const { request, env, params } = context;
  const id = String((params && params.id) || "");
  if (!isValidClipId(id)) return jsonResponse({ ok: false, error: "Invalid clip_id." }, 400);

  const acc = await resolveViewer(request, env);
  if (!acc) return jsonResponse({ ok: false, error: "Sign in required." }, 401);
  const callerId = `ACCT:${String(acc.user_id || "").toUpperCase()}`;
  const isAdmin = Number(acc.is_admin || 0) === 1;

  const db = (env && env.DB) || null;
  const bucket = (env && env.CLIPS_BUCKET) || null;
  if (db) await ensureClipsSchema(db);
  const row = db
    ? await db.prepare("SELECT * FROM shared_clips WHERE clip_id = ?1").bind(id).first()
    : MEM_CLIPS.get(id) || null;
  if (!row) return jsonResponse({ ok: false, error: "Clip not found." }, 404);
  if (row.author_id !== callerId && !isAdmin) {
    return jsonResponse({ ok: false, error: "Only the clip owner or an admin can delete this clip." }, 403);
  }

  if (bucket) {
    for (const k of [row.mp4_r2_key, row.telemetry_r2_key, row.thumb_r2_key]) {
      if (k) { try { await bucket.delete(k); } catch (_) {} }
    }
  }
  if (db) {
    await db.batch([
      db.prepare("DELETE FROM shared_clips WHERE clip_id = ?1").bind(id),
      db.prepare("DELETE FROM shared_clip_likes WHERE clip_id = ?1").bind(id),
      db.prepare("DELETE FROM shared_clip_views WHERE clip_id = ?1").bind(id),
      db.prepare("DELETE FROM shared_clip_blobs WHERE clip_id = ?1").bind(id)
    ]);
  } else {
    MEM_CLIPS.delete(id);
    MEM_CLIP_BLOBS.delete(`${id}|telemetry`);
    MEM_CLIP_BLOBS.delete(`${id}|thumb`);
    MEM_CLIP_REPORTS.delete(id);
  }
  return jsonResponse({ ok: true, deleted: id });
}
