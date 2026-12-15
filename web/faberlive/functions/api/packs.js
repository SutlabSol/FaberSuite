/**
 * Cloudflare Pages Function — /api/packs
 * SharedForge Community Asset Pack (.ofpack) Registry, Subscriptions & Admin Review Queue.
 * Large pack binaries are hosted via GitHub Releases (up to 2 GB) and verified by SHA-256.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  resolveAccountByToken
} from "../_lib/security.js";

const MAX_PACK_BYTES = 2147483648; // 2 GiB GitHub Release asset ceiling

const MEM_PACKS = new Map();
const MEM_SUBS = new Map(); // `${user_id}|${pack_id}` -> created_at

async function ensurePacksSchema(db) {
  if (!db) return;
  await db.batch([
    db.prepare(`
      CREATE TABLE IF NOT EXISTS asset_packs (
        pack_id TEXT PRIMARY KEY,
        title TEXT NOT NULL,
        author_name TEXT NOT NULL,
        author_user_id TEXT NOT NULL,
        description TEXT DEFAULT '',
        version TEXT DEFAULT '1.0.0',
        category TEXT DEFAULT 'props',
        download_url TEXT NOT NULL,
        sha256 TEXT NOT NULL,
        size_bytes INTEGER DEFAULT 0,
        tag_count INTEGER DEFAULT 0,
        entry_count INTEGER DEFAULT 0,
        status TEXT DEFAULT 'pending',
        review_notes TEXT DEFAULT '',
        reviewer_user_id TEXT DEFAULT '',
        subscriber_count INTEGER DEFAULT 0,
        created_at INTEGER NOT NULL,
        updated_at INTEGER NOT NULL
      )
    `),
    db.prepare(`
      CREATE TABLE IF NOT EXISTS asset_pack_subscriptions (
        user_id TEXT NOT NULL,
        pack_id TEXT NOT NULL,
        created_at INTEGER NOT NULL,
        PRIMARY KEY (user_id, pack_id)
      )
    `),
    db.prepare(`CREATE INDEX IF NOT EXISTS idx_asset_packs_status ON asset_packs(status, subscriber_count DESC, updated_at DESC)`),
    db.prepare(`CREATE INDEX IF NOT EXISTS idx_asset_pack_subs_user ON asset_pack_subscriptions(user_id, created_at DESC)`)
  ]);
}

function isValidGithubReleaseUrl(raw) {
  const s = String(raw || "").trim();
  if (s.length < 24 || s.length > 500) return false;
  let u;
  try {
    u = new URL(s);
  } catch (_) {
    return false;
  }
  if (u.protocol !== "https:") return false;
  const host = u.hostname.toLowerCase();
  const path = u.pathname;
  const isGhRelease = host === "github.com" && /^\/[^/]+\/[^/]+\/releases\/download\/.+/i.test(path);
  const isGhObject = (host === "objects.githubusercontent.com" || host === "release-assets.githubusercontent.com");
  if (!isGhRelease && !isGhObject) return false;
  if (!path.toLowerCase().endsWith(".ofpack")) return false;
  return true;
}

function normalizePackRow(r) {
  return {
    pack_id: String(r.pack_id || ""),
    title: String(r.title || ""),
    author_name: String(r.author_name || "Spartan"),
    author_user_id: String(r.author_user_id || ""),
    description: String(r.description || ""),
    version: String(r.version || "1.0.0"),
    category: String(r.category || "props"),
    download_url: String(r.download_url || ""),
    sha256: String(r.sha256 || "").toLowerCase(),
    size_bytes: Number(r.size_bytes || 0),
    tag_count: Number(r.tag_count || 0),
    entry_count: Number(r.entry_count || 0),
    status: String(r.status || "pending"),
    review_notes: String(r.review_notes || ""),
    reviewer_user_id: String(r.reviewer_user_id || ""),
    subscriber_count: Number(r.subscriber_count || 0),
    created_at: Number(r.created_at || 0),
    updated_at: Number(r.updated_at || 0)
  };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensurePacksSchema(db);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const isAdmin = Boolean(acc && Number(acc.is_admin || 0) === 1);

    let packs = [];
    let pending_packs = [];
    let my_submissions = [];
    let subscribed_ids = [];

    if (db) {
      const appRes = await db.prepare(
        "SELECT * FROM asset_packs WHERE status = 'approved' ORDER BY subscriber_count DESC, updated_at DESC LIMIT 200"
      ).all();
      packs = (appRes.results || []).map(normalizePackRow);

      if (acc) {
        const subRes = await db.prepare(
          "SELECT pack_id FROM asset_pack_subscriptions WHERE user_id = ?1 ORDER BY created_at DESC"
        ).bind(acc.user_id).all();
        subscribed_ids = (subRes.results || []).map((r) => String(r.pack_id));

        const ownRes = await db.prepare(
          "SELECT * FROM asset_packs WHERE author_user_id = ?1 AND status != 'approved' ORDER BY updated_at DESC"
        ).bind(acc.user_id).all();
        my_submissions = (ownRes.results || []).map(normalizePackRow);
      }

      if (isAdmin) {
        const pendRes = await db.prepare(
          "SELECT * FROM asset_packs WHERE status = 'pending' ORDER BY created_at ASC LIMIT 100"
        ).all();
        pending_packs = (pendRes.results || []).map(normalizePackRow);
      }
    } else {
      const all = Array.from(MEM_PACKS.values()).map(normalizePackRow);
      packs = all.filter((p) => p.status === "approved");
      if (acc) {
        for (const k of MEM_SUBS.keys()) {
          if (k.startsWith(`${acc.user_id}|`)) subscribed_ids.push(k.split("|")[1]);
        }
        my_submissions = all.filter((p) => p.author_user_id === acc.user_id && p.status !== "approved");
      }
      if (isAdmin) pending_packs = all.filter((p) => p.status === "pending");
    }

    return jsonResponse({
      ok: true,
      packs,
      subscribed_ids,
      my_submissions,
      is_admin: isAdmin,
      pending_packs
    });
  } catch (err) {
    console.error("GET /api/packs failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load Asset Packs.", packs: [], subscribed_ids: [] }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensurePacksSchema(db);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    if (!acc) {
      return jsonResponse({ ok: false, error: "Sign in with your FaberOnline account to manage Asset Packs." }, 401);
    }

    const body = await request.json();
    const action = String(body.action || "").trim().toLowerCase();
    const nowSec = Math.floor(Date.now() / 1000);

    if (action === "submit") {
      const packId = String(body.pack_id || "").trim().toLowerCase();
      const title = String(body.title || "").trim().slice(0, 64);
      const version = String(body.version || "1.0.0").trim().slice(0, 24) || "1.0.0";
      const category = String(body.category || "props").trim().toLowerCase().slice(0, 24) || "props";
      const description = String(body.description || "").trim().slice(0, 500);
      const downloadUrl = String(body.download_url || "").trim();
      const sha256 = String(body.sha256 || "").trim().toLowerCase();
      const sizeBytes = Number(body.size_bytes || 0);
      const tagCount = Math.max(0, Math.floor(Number(body.tag_count || 0)));
      const entryCount = Math.max(0, Math.floor(Number(body.entry_count || 0)));

      if (!/^[a-z0-9_-]{3,48}$/.test(packId)) {
        return jsonResponse({ ok: false, error: "pack_id must be 3-48 lowercase letters, digits, _ or -." }, 400);
      }
      if (!title || title.length < 2) {
        return jsonResponse({ ok: false, error: "Pack title is required." }, 400);
      }
      if (!isValidGithubReleaseUrl(downloadUrl)) {
        return jsonResponse({
          ok: false,
          error: "download_url must be a GitHub Release HTTPS link ending in .ofpack (e.g. https://github.com/owner/repo/releases/download/tag/pack.ofpack)."
        }, 400);
      }
      if (!/^[0-9a-f]{64}$/.test(sha256)) {
        return jsonResponse({ ok: false, error: "sha256 must be a valid 64-character hex digest." }, 400);
      }
      if (!Number.isFinite(sizeBytes) || sizeBytes <= 0 || sizeBytes > MAX_PACK_BYTES) {
        return jsonResponse({ ok: false, error: "size_bytes must be between 1 byte and 2 GiB (GitHub Release cap)." }, 400);
      }

      const authorName = String(acc.profile_name || acc.username || "Spartan").slice(0, 40);

      if (db) {
        const existing = await db.prepare("SELECT pack_id, author_user_id FROM asset_packs WHERE pack_id = ?1").bind(packId).first();
        if (existing && existing.author_user_id !== acc.user_id && Number(acc.is_admin || 0) !== 1) {
          return jsonResponse({ ok: false, error: "A pack with this pack_id already belongs to another author." }, 409);
        }
        if (existing) {
          await db.prepare(
            `UPDATE asset_packs SET title = ?2, author_name = ?3, description = ?4, version = ?5,
             category = ?6, download_url = ?7, sha256 = ?8, size_bytes = ?9, tag_count = ?10,
             entry_count = ?11, status = 'pending', review_notes = '', reviewer_user_id = '', updated_at = ?12
             WHERE pack_id = ?1`
          ).bind(packId, title, authorName, description, version, category, downloadUrl, sha256,
            Math.floor(sizeBytes), tagCount, entryCount, nowSec).run();
        } else {
          await db.prepare(
            `INSERT INTO asset_packs
             (pack_id, title, author_name, author_user_id, description, version, category, download_url,
              sha256, size_bytes, tag_count, entry_count, status, review_notes, reviewer_user_id,
              subscriber_count, created_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, 'pending', '', '', 0, ?13, ?13)`
          ).bind(packId, title, authorName, acc.user_id, description, version, category, downloadUrl,
            sha256, Math.floor(sizeBytes), tagCount, entryCount, nowSec).run();
        }
      } else {
        const existing = MEM_PACKS.get(packId);
        if (existing && existing.author_user_id !== acc.user_id && Number(acc.is_admin || 0) !== 1) {
          return jsonResponse({ ok: false, error: "A pack with this pack_id already belongs to another author." }, 409);
        }
        MEM_PACKS.set(packId, {
          pack_id: packId,
          title,
          author_name: authorName,
          author_user_id: acc.user_id,
          description,
          version,
          category,
          download_url: downloadUrl,
          sha256,
          size_bytes: Math.floor(sizeBytes),
          tag_count: tagCount,
          entry_count: entryCount,
          status: "pending",
          review_notes: "",
          reviewer_user_id: "",
          subscriber_count: 0,
          created_at: nowSec,
          updated_at: nowSec
        });
      }

      return jsonResponse({
        ok: true,
        pack_id: packId,
        status: "pending",
        message: "Asset pack submitted for review."
      });
    }

    if (action === "subscribe" || action === "unsubscribe") {
      const packId = String(body.pack_id || "").trim().toLowerCase();
      if (!packId) return jsonResponse({ ok: false, error: "pack_id is required." }, 400);

      if (db) {
        const pack = await db.prepare("SELECT pack_id, status FROM asset_packs WHERE pack_id = ?1").bind(packId).first();
        if (!pack) return jsonResponse({ ok: false, error: "Asset pack not found." }, 404);
        if (action === "subscribe") {
          if (pack.status !== "approved" && Number(acc.is_admin || 0) !== 1) {
            return jsonResponse({ ok: false, error: "Cannot subscribe to an unapproved asset pack." }, 403);
          }
          await db.prepare(
            "INSERT OR IGNORE INTO asset_pack_subscriptions (user_id, pack_id, created_at) VALUES (?1, ?2, ?3)"
          ).bind(acc.user_id, packId, nowSec).run();
        } else {
          await db.prepare(
            "DELETE FROM asset_pack_subscriptions WHERE user_id = ?1 AND pack_id = ?2"
          ).bind(acc.user_id, packId).run();
        }
        const cntRow = await db.prepare(
          "SELECT COUNT(*) AS cnt FROM asset_pack_subscriptions WHERE pack_id = ?1"
        ).bind(packId).first();
        const cnt = Number((cntRow && cntRow.cnt) || 0);
        await db.prepare("UPDATE asset_packs SET subscriber_count = ?2 WHERE pack_id = ?1").bind(packId, cnt).run();
        return jsonResponse({ ok: true, pack_id: packId, subscribed: action === "subscribe", subscriber_count: cnt });
      } else {
        const pack = MEM_PACKS.get(packId);
        if (!pack) return jsonResponse({ ok: false, error: "Asset pack not found." }, 404);
        const key = `${acc.user_id}|${packId}`;
        if (action === "subscribe") MEM_SUBS.set(key, nowSec);
        else MEM_SUBS.delete(key);
        let cnt = 0;
        for (const k of MEM_SUBS.keys()) {
          if (k.endsWith(`|${packId}`)) cnt++;
        }
        pack.subscriber_count = cnt;
        return jsonResponse({ ok: true, pack_id: packId, subscribed: action === "subscribe", subscriber_count: cnt });
      }
    }

    if (action === "review") {
      if (Number(acc.is_admin || 0) !== 1) {
        return jsonResponse({ ok: false, error: "Admin privileges required to review asset packs." }, 403);
      }
      const packId = String(body.pack_id || "").trim().toLowerCase();
      const decision = String(body.decision || "").trim().toLowerCase();
      const reviewNotes = String(body.review_notes || "").trim().slice(0, 240);
      if (!packId || (decision !== "approved" && decision !== "rejected")) {
        return jsonResponse({ ok: false, error: "pack_id and decision ('approved' or 'rejected') are required." }, 400);
      }

      if (db) {
        const existing = await db.prepare("SELECT pack_id FROM asset_packs WHERE pack_id = ?1").bind(packId).first();
        if (!existing) return jsonResponse({ ok: false, error: "Asset pack not found." }, 404);
        await db.prepare(
          "UPDATE asset_packs SET status = ?2, review_notes = ?3, reviewer_user_id = ?4, updated_at = ?5 WHERE pack_id = ?1"
        ).bind(packId, decision, reviewNotes, acc.user_id, nowSec).run();
      } else {
        const p = MEM_PACKS.get(packId);
        if (!p) return jsonResponse({ ok: false, error: "Asset pack not found." }, 404);
        p.status = decision;
        p.review_notes = reviewNotes;
        p.reviewer_user_id = acc.user_id;
        p.updated_at = nowSec;
      }
      return jsonResponse({ ok: true, pack_id: packId, status: decision });
    }

    return jsonResponse({ ok: false, error: "Unknown action." }, 400);
  } catch (err) {
    console.error("POST /api/packs failed:", err);
    return jsonResponse({ ok: false, error: "Asset Pack request failed." }, 500);
  }
}
