/**
 * Cloudflare Pages Function — /api/themes (FaberOnline v4.7.0)
 * Community Overlay Themes (.zip) Registry, Install Tracking & Admin Moderation Queue.
 * Theme archives are hosted via GitHub Releases (<= 15 MB), SHA-256 verified, and
 * extracted strictly with an allowlist (.toml, .png, .ttf, .otf, .txt, .md).
 */

import {
  CORS_HEADERS,
  jsonResponse,
  resolveAccountByToken
} from "../_lib/security.js";

const MAX_THEME_BYTES = 15 * 1024 * 1024; // 15 MiB strict cap for Overlay Themes
const MAX_FABERCE_UI_THEME_BYTES = 128 * 1024 * 1024; // 128 MiB cap for FaberCE UI Themes (supports bundled custom ui.map)
const RESERVED_STOCK_THEMES = new Set([
  "halo_ce_classic",
  "forerunner_abyss",
  "unsc_autumn",
  "covenant_plasma",
  "silent_cartographer"
]);

function normalizeThemeKind(raw) {
  const s = String(raw || "").trim().toLowerCase();
  return (s === "faberce_ui" || s === "faberce" || s === "ui") ? "faberce_ui" : "overlay";
}

function sanitizeUiMapName(raw) {
  const s = String(raw || "").replace(/\\/g, "/").trim().slice(0, 96);
  if (!s) return "";
  if (s.startsWith("/") || s.includes(":") || s.split("/").some((p) => p === "..")) return "";
  if (!/^[a-zA-Z0-9 _./-]+$/.test(s)) return "";
  return s;
}

const MEM_THEMES = new Map();
const MEM_THEME_INSTALLS = new Map(); // `${user_id}|${theme_id}` -> created_at

async function ensureThemesSchema(db) {
  if (!db) return;
  await db.batch([
    db.prepare(`
      CREATE TABLE IF NOT EXISTS overlay_themes (
        theme_id TEXT PRIMARY KEY,
        title TEXT NOT NULL,
        author_name TEXT NOT NULL,
        author_user_id TEXT NOT NULL,
        description TEXT DEFAULT '',
        version TEXT DEFAULT '1.0.0',
        download_url TEXT NOT NULL,
        sha256 TEXT NOT NULL,
        size_bytes INTEGER DEFAULT 0,
        primary_color TEXT DEFAULT '#5EC8FA',
        accent_color TEXT DEFAULT '#F5A623',
        theme_kind TEXT DEFAULT 'overlay',
        ui_map_name TEXT DEFAULT '',
        status TEXT DEFAULT 'pending',
        review_notes TEXT DEFAULT '',
        reviewer_user_id TEXT DEFAULT '',
        install_count INTEGER DEFAULT 0,
        created_at INTEGER NOT NULL,
        updated_at INTEGER NOT NULL
      )
    `),
    db.prepare(`
      CREATE TABLE IF NOT EXISTS overlay_theme_installs (
        user_id TEXT NOT NULL,
        theme_id TEXT NOT NULL,
        created_at INTEGER NOT NULL,
        PRIMARY KEY (user_id, theme_id)
      )
    `),
    db.prepare(`CREATE INDEX IF NOT EXISTS idx_overlay_themes_status ON overlay_themes(status, install_count DESC, updated_at DESC)`),
    db.prepare(`CREATE INDEX IF NOT EXISTS idx_overlay_theme_inst_user ON overlay_theme_installs(user_id, created_at DESC)`)
  ]);
  // Idempotent migration for existing D1 tables created prior to FaberOnline v5.13.0
  try {
    await db.prepare("ALTER TABLE overlay_themes ADD COLUMN theme_kind TEXT DEFAULT 'overlay'").run();
  } catch (_) {}
  try {
    await db.prepare("ALTER TABLE overlay_themes ADD COLUMN ui_map_name TEXT DEFAULT ''").run();
  } catch (_) {}
}

function isValidThemeZipUrl(raw) {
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
  if (!path.toLowerCase().endsWith(".zip")) return false;
  return true;
}

function normHexColor(raw, fallback) {
  const s = String(raw || "").trim();
  return /^#[0-9a-fA-F]{6}$/.test(s) ? s.toUpperCase() : fallback;
}

function normalizeThemeRow(r) {
  return {
    theme_id: String(r.theme_id || ""),
    title: String(r.title || ""),
    author_name: String(r.author_name || "Spartan"),
    author_user_id: String(r.author_user_id || ""),
    description: String(r.description || ""),
    version: String(r.version || "1.0.0"),
    download_url: String(r.download_url || ""),
    sha256: String(r.sha256 || "").toLowerCase(),
    size_bytes: Number(r.size_bytes || 0),
    primary_color: normHexColor(r.primary_color, "#5EC8FA"),
    accent_color: normHexColor(r.accent_color, "#F5A623"),
    theme_kind: normalizeThemeKind(r.theme_kind),
    ui_map_name: sanitizeUiMapName(r.ui_map_name),
    status: String(r.status || "pending"),
    review_notes: String(r.review_notes || ""),
    reviewer_user_id: String(r.reviewer_user_id || ""),
    install_count: Number(r.install_count || 0),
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
    if (db) await ensureThemesSchema(db);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const isAdmin = Boolean(acc && Number(acc.is_admin || 0) === 1);
    const reqUrl = new URL(request.url);
    const kindRaw = (reqUrl.searchParams.get("kind") || "").trim().toLowerCase();
    const kindFilter = (kindRaw === "overlay" || kindRaw === "faberce_ui") ? kindRaw : "";

    let themes = [];
    let pending_themes = [];
    let my_submissions = [];
    let installed_ids = [];

    if (db) {
      const appRes = kindFilter
        ? await db.prepare(
            "SELECT * FROM overlay_themes WHERE status = 'approved' AND COALESCE(theme_kind, 'overlay') = ?1 ORDER BY install_count DESC, updated_at DESC LIMIT 200"
          ).bind(kindFilter).all()
        : await db.prepare(
            "SELECT * FROM overlay_themes WHERE status = 'approved' ORDER BY install_count DESC, updated_at DESC LIMIT 200"
          ).all();
      themes = (appRes.results || []).map(normalizeThemeRow);

      if (acc) {
        const instRes = await db.prepare(
          "SELECT theme_id FROM overlay_theme_installs WHERE user_id = ?1 ORDER BY created_at DESC"
        ).bind(acc.user_id).all();
        installed_ids = (instRes.results || []).map((r) => String(r.theme_id));

        const ownRes = await db.prepare(
          "SELECT * FROM overlay_themes WHERE author_user_id = ?1 AND status != 'approved' ORDER BY updated_at DESC"
        ).bind(acc.user_id).all();
        my_submissions = (ownRes.results || []).map(normalizeThemeRow);
      }

      if (isAdmin) {
        const pendRes = await db.prepare(
          "SELECT * FROM overlay_themes WHERE status = 'pending' ORDER BY created_at ASC LIMIT 100"
        ).all();
        pending_themes = (pendRes.results || []).map(normalizeThemeRow);
      }
    } else {
      const all = Array.from(MEM_THEMES.values()).map(normalizeThemeRow);
      themes = all.filter((t) => t.status === "approved" && (!kindFilter || t.theme_kind === kindFilter));
      if (acc) {
        for (const k of MEM_THEME_INSTALLS.keys()) {
          if (k.startsWith(`${acc.user_id}|`)) installed_ids.push(k.split("|")[1]);
        }
        my_submissions = all.filter((t) => t.author_user_id === acc.user_id && t.status !== "approved");
      }
      if (isAdmin) pending_themes = all.filter((t) => t.status === "pending");
    }

    return jsonResponse({
      ok: true,
      themes,
      installed_ids,
      my_submissions,
      is_admin: isAdmin,
      pending_themes
    });
  } catch (err) {
    console.error("GET /api/themes failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load Overlay Themes.", themes: [], installed_ids: [] }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureThemesSchema(db);

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    if (!acc) {
      return jsonResponse({ ok: false, error: "Sign in with your FaberOnline account to manage Overlay Themes." }, 401);
    }

    const body = await request.json();
    const action = String(body.action || "").trim().toLowerCase();
    const nowSec = Math.floor(Date.now() / 1000);

    if (action === "submit") {
      const themeId = String(body.theme_id || "").trim().toLowerCase();
      const title = String(body.title || "").trim().slice(0, 64);
      const version = String(body.version || "1.0.0").trim().slice(0, 24) || "1.0.0";
      const description = String(body.description || "").trim().slice(0, 500);
      const downloadUrl = String(body.download_url || "").trim();
      const sha256 = String(body.sha256 || "").trim().toLowerCase();
      const sizeBytes = Number(body.size_bytes || 0);
      const primaryColor = normHexColor(body.primary_color, "#5EC8FA");
      const accentColor = normHexColor(body.accent_color, "#F5A623");
      const themeKind = normalizeThemeKind(body.theme_kind);
      const uiMapName = themeKind === "faberce_ui" ? sanitizeUiMapName(body.ui_map_name) : "";
      const maxAllowedBytes = themeKind === "faberce_ui" ? MAX_FABERCE_UI_THEME_BYTES : MAX_THEME_BYTES;

      if (!/^[a-z0-9_-]{3,48}$/.test(themeId)) {
        return jsonResponse({ ok: false, error: "theme_id must be 3-48 lowercase letters, digits, _ or -." }, 400);
      }
      if ((themeKind === "overlay" && RESERVED_STOCK_THEMES.has(themeId)) ||
          (themeKind === "faberce_ui" && themeId === "default")) {
        return jsonResponse({ ok: false, error: "That theme_id is reserved for a stock theme preset." }, 400);
      }
      if (!title || title.length < 2) {
        return jsonResponse({ ok: false, error: "Theme title is required." }, 400);
      }
      if (!isValidThemeZipUrl(downloadUrl)) {
        return jsonResponse({
          ok: false,
          error: "download_url must be a GitHub Release HTTPS link ending in .zip."
        }, 400);
      }
      if (!/^[0-9a-f]{64}$/.test(sha256)) {
        return jsonResponse({ ok: false, error: "sha256 must be a valid 64-character hex digest." }, 400);
      }
      if (!Number.isFinite(sizeBytes) || sizeBytes <= 0 || sizeBytes > maxAllowedBytes) {
        return jsonResponse({
          ok: false,
          error: themeKind === "faberce_ui"
            ? "size_bytes must be between 1 byte and 128 MiB (134,217,728 bytes) for FaberCE UI themes."
            : "size_bytes must be between 1 byte and 15 MiB (15,728,640 bytes) for Overlay themes."
        }, 400);
      }

      const authorName = String(acc.profile_name || acc.username || "Spartan").slice(0, 40);

      if (db) {
        const existing = await db.prepare("SELECT theme_id, author_user_id FROM overlay_themes WHERE theme_id = ?1").bind(themeId).first();
        if (existing && existing.author_user_id !== acc.user_id && Number(acc.is_admin || 0) !== 1) {
          return jsonResponse({ ok: false, error: "A theme with this theme_id already belongs to another author." }, 409);
        }
        if (existing) {
          await db.prepare(
            `UPDATE overlay_themes SET title = ?2, author_name = ?3, description = ?4, version = ?5,
             download_url = ?6, sha256 = ?7, size_bytes = ?8, primary_color = ?9, accent_color = ?10,
             theme_kind = ?11, ui_map_name = ?12,
             status = 'pending', review_notes = '', reviewer_user_id = '', updated_at = ?13
             WHERE theme_id = ?1`
          ).bind(themeId, title, authorName, description, version, downloadUrl, sha256,
            Math.floor(sizeBytes), primaryColor, accentColor, themeKind, uiMapName, nowSec).run();
        } else {
          await db.prepare(
            `INSERT INTO overlay_themes
             (theme_id, title, author_name, author_user_id, description, version, download_url,
              sha256, size_bytes, primary_color, accent_color, theme_kind, ui_map_name,
              status, review_notes, reviewer_user_id, install_count, created_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, 'pending', '', '', 0, ?14, ?14)`
          ).bind(themeId, title, authorName, acc.user_id, description, version, downloadUrl,
            sha256, Math.floor(sizeBytes), primaryColor, accentColor, themeKind, uiMapName, nowSec).run();
        }
      } else {
        const existing = MEM_THEMES.get(themeId);
        if (existing && existing.author_user_id !== acc.user_id && Number(acc.is_admin || 0) !== 1) {
          return jsonResponse({ ok: false, error: "A theme with this theme_id already belongs to another author." }, 409);
        }
        MEM_THEMES.set(themeId, {
          theme_id: themeId,
          title,
          author_name: authorName,
          author_user_id: acc.user_id,
          description,
          version,
          download_url: downloadUrl,
          sha256,
          size_bytes: Math.floor(sizeBytes),
          primary_color: primaryColor,
          accent_color: accentColor,
          theme_kind: themeKind,
          ui_map_name: uiMapName,
          status: "pending",
          review_notes: "",
          reviewer_user_id: "",
          install_count: existing ? Number(existing.install_count || 0) : 0,
          created_at: existing ? existing.created_at : nowSec,
          updated_at: nowSec
        });
      }

      return jsonResponse({
        ok: true,
        theme_id: themeId,
        theme_kind: themeKind,
        ui_map_name: uiMapName,
        status: "pending",
        message: themeKind === "faberce_ui"
          ? "FaberCE UI theme pack submitted for admin review."
          : "Overlay theme submitted for admin review."
      });
    }

    if (action === "review") {
      if (Number(acc.is_admin || 0) !== 1) {
        return jsonResponse({ ok: false, error: "Admin privileges required to review overlay themes." }, 403);
      }
      const themeId = String(body.theme_id || "").trim().toLowerCase();
      const decision = String(body.decision || "").trim().toLowerCase();
      const reviewNotes = String(body.review_notes || "").trim().slice(0, 240);
      if (!themeId || (decision !== "approved" && decision !== "rejected")) {
        return jsonResponse({ ok: false, error: "theme_id and decision ('approved' or 'rejected') are required." }, 400);
      }

      if (db) {
        const existing = await db.prepare("SELECT theme_id FROM overlay_themes WHERE theme_id = ?1").bind(themeId).first();
        if (!existing) return jsonResponse({ ok: false, error: "Overlay theme not found." }, 404);
        await db.prepare(
          "UPDATE overlay_themes SET status = ?2, review_notes = ?3, reviewer_user_id = ?4, updated_at = ?5 WHERE theme_id = ?1"
        ).bind(themeId, decision, reviewNotes, acc.user_id, nowSec).run();
      } else {
        const t = MEM_THEMES.get(themeId);
        if (!t) return jsonResponse({ ok: false, error: "Overlay theme not found." }, 404);
        t.status = decision;
        t.review_notes = reviewNotes;
        t.reviewer_user_id = acc.user_id;
        t.updated_at = nowSec;
      }
      return jsonResponse({ ok: true, theme_id: themeId, status: decision });
    }

    if (action === "record_install") {
      const themeId = String(body.theme_id || "").trim().toLowerCase();
      if (!themeId) return jsonResponse({ ok: false, error: "theme_id is required." }, 400);

      if (db) {
        const t = await db.prepare("SELECT theme_id, status FROM overlay_themes WHERE theme_id = ?1").bind(themeId).first();
        if (!t) return jsonResponse({ ok: false, error: "Overlay theme not found." }, 404);
        if (t.status !== "approved" && Number(acc.is_admin || 0) !== 1) {
          return jsonResponse({ ok: false, error: "Cannot record install for unapproved theme." }, 403);
        }
        await db.prepare(
          "INSERT OR IGNORE INTO overlay_theme_installs (user_id, theme_id, created_at) VALUES (?1, ?2, ?3)"
        ).bind(acc.user_id, themeId, nowSec).run();
        const cntRow = await db.prepare(
          "SELECT COUNT(*) AS cnt FROM overlay_theme_installs WHERE theme_id = ?1"
        ).bind(themeId).first();
        const cnt = Number((cntRow && cntRow.cnt) || 0);
        await db.prepare("UPDATE overlay_themes SET install_count = ?2 WHERE theme_id = ?1").bind(themeId, cnt).run();
        return jsonResponse({ ok: true, theme_id: themeId, install_count: cnt });
      } else {
        const t = MEM_THEMES.get(themeId);
        if (!t) return jsonResponse({ ok: false, error: "Overlay theme not found." }, 404);
        if (t.status !== "approved" && Number(acc.is_admin || 0) !== 1) {
          return jsonResponse({ ok: false, error: "Cannot record install for unapproved theme." }, 403);
        }
        MEM_THEME_INSTALLS.set(`${acc.user_id}|${themeId}`, nowSec);
        let cnt = 0;
        for (const k of MEM_THEME_INSTALLS.keys()) {
          if (k.endsWith(`|${themeId}`)) cnt++;
        }
        t.install_count = cnt;
        return jsonResponse({ ok: true, theme_id: themeId, install_count: cnt });
      }
    }

    return jsonResponse({ ok: false, error: "Unknown action." }, 400);
  } catch (err) {
    console.error("POST /api/themes failed:", err);
    return jsonResponse({ ok: false, error: "Overlay Theme request failed." }, 500);
  }
}
