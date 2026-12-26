/**
 * Cloudflare Pages Function — /api/bugs (FaberOnline v5.16.0)
 *
 * First-party bug report submission, user ticket status tracker, and Admin Bug Triage Queue.
 * Explicitly rejects and redirects third-party clients (OpenCE, Content Evolved, Chupathingy CE,
 * Mantle CS, and Custom EXEs) upstream with HTTP 400 { third_party: true, upstream_url }.
 *
 * Auth: Bearer account session OR Ed25519/HMAC signed desktop client (no anonymous submissions).
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  nowSec,
  randomTokenHex,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";
import {
  FIRST_PARTY_BUG_PRODUCTS,
  THIRD_PARTY_REDIRECTS,
  VALID_BUG_CATEGORIES,
  VALID_BUG_SEVERITIES,
  VALID_BUG_STATUSES,
  ensureBugReportsSchema,
  normalizeBugProduct,
  redactLogSnippet
} from "../_lib/bugs.js";

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

async function resolveBugAuth(request, env, rawBody, requestedPid) {
  const auth = request.headers.get("Authorization") || "";
  const bearer = auth.replace(/^Bearer\s+/i, "").trim();
  if (bearer) {
    const acc = await resolveAccountByToken(env, bearer);
    if (!acc) return { ok: false, status: 401, error: "Invalid session token." };
    const pid = String(
      requestedPid ||
      (acc.linked_devices && acc.linked_devices[0] && acc.linked_devices[0].device_id) ||
      acc.user_id ||
      ""
    ).trim().toUpperCase();
    return { ok: true, playerId: pid, acc, isAdmin: Number(acc.is_admin || 0) === 1 };
  }
  const pid = String(requestedPid || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
  if (!pid) return { ok: false, status: 401, error: "Sign in or use a signed FaberOnline client to submit bug reports." };
  const verify = await verifyGameClientRequest(request, env, "/api/bugs", rawBody, pid);
  if (!verify.ok || verify.mode === "legacy") {
    return { ok: false, status: verify.status || 401, error: verify.error || "Signed identity required." };
  }
  return { ok: true, playerId: pid, acc: null, isAdmin: false };
}

function safeParseJsonObj(raw) {
  try {
    const obj = typeof raw === "string" ? JSON.parse(raw || "{}") : raw;
    return (obj && typeof obj === "object" && !Array.isArray(obj)) ? obj : {};
  } catch (_) {
    return {};
  }
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureBugReportsSchema(db);
    const url = new URL(request.url);
    const reqPid = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    const authRes = await resolveBugAuth(request, env, "", reqPid);
    if (!authRes.ok) return jsonResponse({ ok: false, error: authRes.error }, authRes.status);

    if (!authRes.isAdmin) {
      let myBugs = [];
      const ownerIds = [authRes.playerId];
      if (authRes.acc && authRes.acc.user_id) {
        const uid = String(authRes.acc.user_id).toUpperCase();
        if (!ownerIds.includes(uid)) ownerIds.push(uid);
        for (const d of authRes.acc.linked_devices || []) {
          const did = String(d.device_id || "").toUpperCase();
          if (did && !ownerIds.includes(did)) ownerIds.push(did);
        }
      }
      if (db) {
        const placeholders = ownerIds.map((_, i) => `?${i + 1}`).join(",");
        const res = await db.prepare(
          `SELECT bug_id, product, category, severity, title, status, admin_notes, created_at, updated_at
           FROM bug_reports WHERE reporter_id IN (${placeholders})
           ORDER BY created_at DESC LIMIT 25`
        ).bind(...ownerIds).all();
        myBugs = res.results || [];
      } else {
        myBugs = (MEM_STORE.bugReports || [])
          .filter((b) => ownerIds.includes(String(b.reporter_id || "").toUpperCase()))
          .sort((a, b) => Number(b.created_at || 0) - Number(a.created_at || 0))
          .slice(0, 25)
          .map((b) => ({
            bug_id: b.bug_id,
            product: b.product,
            category: b.category,
            severity: b.severity,
            title: b.title,
            status: b.status,
            admin_notes: b.admin_notes || "",
            created_at: b.created_at,
            updated_at: b.updated_at
          }));
      }
      return jsonResponse({ ok: true, is_admin: false, my_bugs: myBugs });
    }

    // Admin Bug Triage Queue
    const statusFilter = String(url.searchParams.get("status") || "").trim().toLowerCase();
    const productFilter = normalizeBugProduct(url.searchParams.get("product") || "");
    let allRows = [];

    if (db) {
      const res = await db.prepare(
        `SELECT bug_id, reporter_id, reporter_name, product, category, severity, title, description,
                repro_steps, client_version, platform_json, log_excerpt, source, status,
                admin_notes, reviewer_user_id, created_at, updated_at
         FROM bug_reports ORDER BY created_at DESC LIMIT 150`
      ).all();
      allRows = res.results || [];
    } else {
      allRows = [...(MEM_STORE.bugReports || [])].sort(
        (a, b) => Number(b.created_at || 0) - Number(a.created_at || 0)
      );
    }

    const counts = {
      total: allRows.length,
      open: 0,
      triaged: 0,
      in_progress: 0,
      fixed: 0,
      wontfix: 0,
      duplicate: 0,
      by_product: {}
    };
    for (const r of allRows) {
      if (r.status in counts) counts[r.status] += 1;
      counts.by_product[r.product] = (counts.by_product[r.product] || 0) + 1;
    }

    const filtered = allRows
      .filter((r) => !statusFilter || statusFilter === "all" || r.status === statusFilter)
      .filter((r) => !productFilter || productFilter === "all" || r.product === productFilter)
      .map((r) => ({
        ...r,
        product_name: (FIRST_PARTY_BUG_PRODUCTS[r.product] && FIRST_PARTY_BUG_PRODUCTS[r.product].name) || r.product,
        product_repo: (FIRST_PARTY_BUG_PRODUCTS[r.product] && FIRST_PARTY_BUG_PRODUCTS[r.product].repo) || "SutlabSol/FaberSuite",
        platform: safeParseJsonObj(r.platform_json)
      }));

    return jsonResponse({ ok: true, is_admin: true, bugs: filtered, counts });
  } catch (err) {
    console.error("GET /api/bugs failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load bug reports." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureBugReportsSchema(db);
    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const reqPid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
    const authRes = await resolveBugAuth(request, env, rawBody, reqPid);
    if (!authRes.ok) return jsonResponse({ ok: false, error: authRes.error }, authRes.status);
    const now = nowSec();
    const action = String(body.action || "submit").trim().toLowerCase();

    if (action === "submit") {
      const product = normalizeBugProduct(body.product);
      if (product && THIRD_PARTY_REDIRECTS[product]) {
        const tp = THIRD_PARTY_REDIRECTS[product];
        return jsonResponse({
          ok: false,
          third_party: true,
          product,
          upstream_name: tp.name,
          upstream_url: tp.upstream_url,
          error: `${tp.name} is a third-party client not maintained by FaberSuite. Please report game bugs to its upstream developers, or choose 'FaberOnline Desktop Hub' if the issue is in the launcher.`
        }, 400);
      }
      if (!product || !FIRST_PARTY_BUG_PRODUCTS[product]) {
        return jsonResponse({
          ok: false,
          error: "Unsupported product. Select a first-party FaberSuite product."
        }, 400);
      }

      const categoryRaw = String(body.category || "other").trim().toLowerCase();
      const category = VALID_BUG_CATEGORIES.includes(categoryRaw) ? categoryRaw : "other";
      const severityRaw = String(body.severity || "normal").trim().toLowerCase();
      const severity = VALID_BUG_SEVERITIES.includes(severityRaw) ? severityRaw : "normal";
      const title = String(body.title || "").trim().slice(0, 120);
      const description = String(body.description || "").trim().slice(0, 2000);
      const reproSteps = String(body.repro_steps || "").trim().slice(0, 1500);
      const clientVersion = String(body.client_version || "").trim().slice(0, 64);
      const source = String(body.source || "desktop").trim().toLowerCase() === "web" ? "web" : "desktop";
      const reporterName = String(
        body.gamertag || (authRes.acc && authRes.acc.profile_name) || "Spartan"
      ).trim().slice(0, 36);
      const platformObj = safeParseJsonObj(body.platform);
      let platformJson = JSON.stringify(platformObj);
      if (platformJson.length > 1024) platformJson = "{}";
      const logExcerpt = redactLogSnippet(body.log_excerpt || "");

      if (title.length < 6) {
        return jsonResponse({ ok: false, error: "Title must be at least 6 characters." }, 400);
      }
      if (description.length < 15) {
        return jsonResponse({ ok: false, error: "Description must be at least 15 characters." }, 400);
      }

      // Rate limit: 5 reports per 24h & no duplicate (product + title) within 1h.
      const dayAgo = now - 86400;
      const hourAgo = now - 3600;
      const titleLower = title.toLowerCase();
      let dayCount = 0;
      let dupCount = 0;

      if (db) {
        const [totRow, dupRow] = await Promise.all([
          db.prepare("SELECT COUNT(*) AS cnt FROM bug_reports WHERE reporter_id = ?1 AND created_at > ?2")
            .bind(authRes.playerId, dayAgo).first(),
          db.prepare("SELECT COUNT(*) AS cnt FROM bug_reports WHERE reporter_id = ?1 AND product = ?2 AND lower(title) = ?3 AND created_at > ?4")
            .bind(authRes.playerId, product, titleLower, hourAgo).first()
        ]);
        dayCount = Number((totRow && totRow.cnt) || 0);
        dupCount = Number((dupRow && dupRow.cnt) || 0);
      } else {
        const mine = (MEM_STORE.bugReports || []).filter(
          (b) => String(b.reporter_id || "").toUpperCase() === authRes.playerId && Number(b.created_at || 0) > dayAgo
        );
        dayCount = mine.length;
        dupCount = mine.filter(
          (b) => b.product === product && String(b.title || "").toLowerCase() === titleLower && Number(b.created_at || 0) > hourAgo
        ).length;
      }

      if (dupCount >= 1) {
        return jsonResponse({ ok: false, error: "Duplicate bug report submitted for this product within the last hour." }, 429);
      }
      if (dayCount >= 5) {
        return jsonResponse({ ok: false, error: "Daily bug report limit reached (5 per 24 hours)." }, 429);
      }

      const bugId = `bug_${randomTokenHex(6)}`;
      if (db) {
        await db.prepare(
          `INSERT INTO bug_reports
             (bug_id, reporter_id, reporter_name, product, category, severity, title, description,
              repro_steps, client_version, platform_json, log_excerpt, source, status, created_at, updated_at)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, 'open', ?14, ?14)`
        ).bind(
          bugId, authRes.playerId, reporterName, product, category, severity, title, description,
          reproSteps, clientVersion, platformJson, logExcerpt, source, now
        ).run();
      } else {
        if (!Array.isArray(MEM_STORE.bugReports)) MEM_STORE.bugReports = [];
        MEM_STORE.bugReports.push({
          bug_id: bugId,
          reporter_id: authRes.playerId,
          reporter_name: reporterName,
          product,
          category,
          severity,
          title,
          description,
          repro_steps: reproSteps,
          client_version: clientVersion,
          platform_json: platformJson,
          log_excerpt: logExcerpt,
          source,
          status: "open",
          admin_notes: "",
          reviewer_user_id: "",
          created_at: now,
          updated_at: now
        });
      }

      return jsonResponse({ ok: true, bug_id: bugId, product, status: "open", created_at: now });
    }

    if (action === "update_status") {
      if (!authRes.isAdmin) {
        return jsonResponse({ ok: false, error: "Admin account required to update bug status." }, 403);
      }
      const bugId = String(body.bug_id || "").trim();
      const status = String(body.status || "").trim().toLowerCase();
      const adminNotes = String(body.admin_notes || "").trim().slice(0, 500);
      if (!bugId) return jsonResponse({ ok: false, error: "bug_id is required." }, 400);
      if (!VALID_BUG_STATUSES.includes(status)) {
        return jsonResponse({ ok: false, error: "Invalid bug status." }, 400);
      }
      const reviewerId = String((authRes.acc && authRes.acc.user_id) || authRes.playerId);

      if (db) {
        const res = await db.prepare(
          `UPDATE bug_reports SET status = ?2, admin_notes = ?3, reviewer_user_id = ?4, updated_at = ?5
           WHERE bug_id = ?1`
        ).bind(bugId, status, adminNotes, reviewerId, now).run();
        if (res && res.meta && Number(res.meta.changes || 0) === 0) {
          return jsonResponse({ ok: false, error: "Bug report not found." }, 404);
        }
      } else {
        const found = (MEM_STORE.bugReports || []).find((b) => b.bug_id === bugId);
        if (!found) return jsonResponse({ ok: false, error: "Bug report not found." }, 404);
        found.status = status;
        found.admin_notes = adminNotes;
        found.reviewer_user_id = reviewerId;
        found.updated_at = now;
      }

      return jsonResponse({ ok: true, bug_id: bugId, status, admin_notes: adminNotes, updated_at: now });
    }

    return jsonResponse({ ok: false, error: `Unknown action: ${action}` }, 400);
  } catch (err) {
    console.error("POST /api/bugs failed:", err);
    return jsonResponse({ ok: false, error: "Failed to process bug report request." }, 500);
  }
}
