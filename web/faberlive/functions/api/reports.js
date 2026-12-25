/**
 * Cloudflare Pages Function — /api/reports (FaberOnline v5.12.0)
 * Player Reporting (with immutable server-side evidence snapshots & anti-brigading limits)
 * and Human-Reviewed Admin Moderation Queue (no auto-bans from report counts).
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
  VALID_REPORT_CATEGORIES,
  VALID_REPORT_SURFACES,
  VALID_SANCTION_TYPES,
  ensureSafetySchema,
  getActiveSanctions
} from "../_lib/safety.js";

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

function durationToSec(dur) {
  const s = String(dur || "").trim().toLowerCase();
  if (s === "1h") return 3600;
  if (s === "24h" || s === "1d") return 86400;
  if (s === "7d") return 7 * 86400;
  if (s === "30d") return 30 * 86400;
  return 0; // permanent or notice
}

async function resolveAuth(request, env, rawBody, requestedPid) {
  const auth = request.headers.get("Authorization") || "";
  const bearer = auth.replace(/^Bearer\s+/i, "").trim();
  if (bearer) {
    const acc = await resolveAccountByToken(env, bearer);
    if (!acc) return { ok: false, status: 401, error: "Invalid session token." };
    const pid = String(requestedPid || acc.primary_device_id || acc.user_id || "").trim().toUpperCase();
    return { ok: true, playerId: pid, acc, isAdmin: Number(acc.is_admin || 0) === 1 };
  }
  const pid = String(requestedPid || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
  if (!pid) return { ok: false, status: 401, error: "Signed identity or Bearer token required." };
  const verify = await verifyGameClientRequest(request, env, "/api/reports", rawBody, pid);
  if (!verify.ok || verify.mode === "legacy") {
    return { ok: false, status: verify.status || 401, error: verify.error || "Signed identity required." };
  }
  return { ok: true, playerId: pid, acc: null, isAdmin: false };
}

async function captureEvidence(db, surface, contextRef, targetId) {
  const ev = { surface, context_ref: String(contextRef || "").slice(0, 80), captured_at: nowSec(), snippet: "" };
  const idNum = Number(String(contextRef || "").replace(/[^0-9]/g, ""));
  try {
    if ((surface === "dm" || surface === "voice") && idNum > 0) {
      let row = null;
      if (db) {
        row = await db.prepare(
          "SELECT id, from_id, from_name, kind, body, duration_ms, created_at FROM direct_messages WHERE id = ?1"
        ).bind(idNum).first();
      } else {
        row = MEM_STORE.directMessages.find((m) => Number(m.id) === idNum) || null;
      }
      if (row) {
        ev.msg_id = Number(row.id);
        ev.kind = row.kind;
        ev.duration_ms = Number(row.duration_ms || 0);
        ev.snippet = row.kind === "voice"
          ? `[Voice clip ${Math.round(Number(row.duration_ms || 0) / 100) / 10}s] ${row.body || ""}`.trim()
          : String(row.body || "").slice(0, 280);
      }
    } else if (surface === "chat" && db && idNum > 0) {
      const row = await db.prepare(
        "SELECT id, room, sender_name, body, ts FROM social_messages WHERE id = ?1"
      ).bind(idNum).first();
      if (row) {
        ev.msg_id = Number(row.id);
        ev.room = String(row.room || "global");
        ev.snippet = `${row.sender_name}: ${String(row.body || "").slice(0, 220)}`;
      }
    } else if (surface === "profile" && db && targetId) {
      const row = await db.prepare(
        "SELECT gamertag, motto, activity FROM social_presence WHERE player_id = ?1"
      ).bind(targetId).first();
      if (row) {
        ev.snippet = `Profile: ${row.gamertag} | Motto: ${row.motto || "(none)"} | Activity: ${row.activity || ""}`;
      }
    } else if (surface === "lfg" && db && contextRef) {
      const row = await db.prepare(
        "SELECT beacon_id, gamertag, message FROM lfg_beacons WHERE beacon_id = ?1"
      ).bind(String(contextRef)).first();
      if (row) ev.snippet = `LFG (${row.gamertag}): ${String(row.message || "").slice(0, 200)}`;
    } else if (surface === "lobby" && db && contextRef) {
      const row = await db.prepare(
        "SELECT lobby_id, host_gamertag, title, map_name FROM live_lobbies WHERE lobby_id = ?1"
      ).bind(String(contextRef)).first();
      if (row) ev.snippet = `Lobby (${row.host_gamertag}): ${row.title} on ${row.map_name}`;
    }
  } catch (_) {}
  return ev;
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureSafetySchema(db);
    const url = new URL(request.url);
    const reqPid = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    const authRes = await resolveAuth(request, env, "", reqPid);
    if (!authRes.ok) return jsonResponse({ ok: false, error: authRes.error }, authRes.status);
    const now = nowSec();

    if (!authRes.isAdmin) {
      const mySanctions = await getActiveSanctions(db, authRes.playerId, now);
      let myReports = [];
      if (db) {
        const res = await db.prepare(
          `SELECT report_id, target_id, target_name, category, surface, status, resolution_action, created_at, resolved_at
           FROM player_reports WHERE reporter_id = ?1 ORDER BY created_at DESC LIMIT 25`
        ).bind(authRes.playerId).all();
        myReports = res.results || [];
      } else {
        myReports = (MEM_STORE.playerReports || []).filter((r) => r.reporter_id === authRes.playerId);
      }
      return jsonResponse({ ok: true, is_admin: false, my_sanctions: mySanctions, my_reports: myReports });
    }

    // Admin Moderation Queue
    let reports = [];
    let sanctions = [];
    const thirtyDaysAgo = now - 30 * 86400;
    const repeatCounts = {};

    if (db) {
      const [repRes, sanRes] = await Promise.all([
        db.prepare(
          `SELECT report_id, reporter_id, reporter_name, target_id, target_name, category, surface,
                  context_ref, evidence_json, notes, status, reviewer_user_id, resolution_action,
                  resolution_notes, created_at, resolved_at
           FROM player_reports ORDER BY created_at DESC LIMIT 120`
        ).all(),
        db.prepare(
          `SELECT action_id, target_id, target_name, action_type, reason, expires_at, issued_by, active, created_at
           FROM moderation_actions
           WHERE active = 1 AND (expires_at = 0 OR expires_at > ?1)
           ORDER BY created_at DESC LIMIT 100`
        ).bind(now).all()
      ]);
      reports = repRes.results || [];
      sanctions = sanRes.results || [];
    } else {
      reports = [...(MEM_STORE.playerReports || [])].sort((a, b) => b.created_at - a.created_at);
      sanctions = (MEM_STORE.moderationActions || []).filter(
        (a) => Number(a.active) === 1 && (Number(a.expires_at) === 0 || Number(a.expires_at) > now)
      );
    }

    for (const r of reports) {
      if (Number(r.created_at || 0) >= thirtyDaysAgo) {
        const tid = String(r.target_id || "").toUpperCase();
        repeatCounts[tid] = (repeatCounts[tid] || 0) + 1;
      }
    }
    const hydrated = reports.map((r) => {
      let ev = {};
      try { ev = typeof r.evidence_json === "string" ? JSON.parse(r.evidence_json || "{}") : (r.evidence_json || {}); } catch (_) {}
      return {
        ...r,
        evidence: ev,
        repeat_count_30d: repeatCounts[String(r.target_id || "").toUpperCase()] || 1
      };
    });

    const counts = {
      pending: hydrated.filter((r) => r.status === "pending").length,
      sanctioned: hydrated.filter((r) => r.status === "sanctioned").length,
      dismissed: hydrated.filter((r) => r.status === "dismissed").length,
      active_sanctions: sanctions.length
    };
    return jsonResponse({ ok: true, is_admin: true, reports: hydrated, active_sanctions: sanctions, counts });
  } catch (err) {
    console.error("GET /api/reports failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load reports." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureSafetySchema(db);
    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const reqPid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();
    const authRes = await resolveAuth(request, env, rawBody, reqPid);
    if (!authRes.ok) return jsonResponse({ ok: false, error: authRes.error }, authRes.status);
    const playerId = authRes.playerId;
    const now = nowSec();
    const action = String(body.action || "submit").trim().toLowerCase();

    if (action === "submit") {
      const targetId = String(body.target_id || "").trim().toUpperCase();
      const targetName = String(body.target_name || targetId).trim().slice(0, 36);
      const reporterName = String(body.gamertag || (authRes.acc && authRes.acc.profile_name) || "Spartan").trim().slice(0, 36);
      const category = String(body.category || "harassment").trim().toLowerCase();
      const surface = String(body.surface || "chat").trim().toLowerCase();
      const contextRef = String(body.context_ref || "").trim().slice(0, 80);
      const notes = String(body.notes || "").trim().slice(0, 200);
      const alsoBlock = body.also_block === undefined ? true : Boolean(body.also_block);

      if (!targetId) return jsonResponse({ ok: false, error: "target_id is required." }, 400);
      if (targetId === playerId) return jsonResponse({ ok: false, error: "Cannot report yourself." }, 400);
      if (!VALID_REPORT_CATEGORIES.includes(category)) {
        return jsonResponse({ ok: false, error: "Invalid report category." }, 400);
      }
      const normSurface = VALID_REPORT_SURFACES.includes(surface) ? surface : "chat";

      // Anti-brigading rate limits (never auto-bans)
      const dayAgo = now - 86400;
      let dupCount = 0;
      let dayTotal = 0;
      if (db) {
        const [dupRow, totRow] = await Promise.all([
          db.prepare("SELECT COUNT(*) AS cnt FROM player_reports WHERE reporter_id = ?1 AND target_id = ?2 AND created_at > ?3")
            .bind(playerId, targetId, dayAgo).first(),
          db.prepare("SELECT COUNT(*) AS cnt FROM player_reports WHERE reporter_id = ?1 AND created_at > ?2")
            .bind(playerId, dayAgo).first()
        ]);
        dupCount = Number((dupRow && dupRow.cnt) || 0);
        dayTotal = Number((totRow && totRow.cnt) || 0);
      } else {
        const mine = (MEM_STORE.playerReports || []).filter((r) => r.reporter_id === playerId && r.created_at > dayAgo);
        dayTotal = mine.length;
        dupCount = mine.filter((r) => r.target_id === targetId).length;
      }
      if (dupCount >= 1) {
        return jsonResponse({ ok: false, error: "You already reported this player within the last 24 hours." }, 429);
      }
      if (dayTotal >= 5) {
        return jsonResponse({ ok: false, error: "Daily report limit reached (5 per 24 hours)." }, 429);
      }

      const ev = await captureEvidence(db, normSurface, contextRef, targetId);
      if (!ev.snippet && body.evidence_snippet) {
        ev.snippet = String(body.evidence_snippet).trim().slice(0, 260);
      }
      const reportId = `rpt_${randomTokenHex(6)}`;
      const evJson = JSON.stringify(ev);

      if (db) {
        await db.prepare(
          `INSERT INTO player_reports
             (report_id, reporter_id, reporter_name, target_id, target_name, category, surface, context_ref, evidence_json, notes, status, created_at)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, 'pending', ?11)`
        ).bind(reportId, playerId, reporterName, targetId, targetName, category, normSurface, contextRef, evJson, notes, now).run();
        if (alsoBlock) {
          const [ua, ub] = playerId < targetId ? [playerId, targetId] : [targetId, playerId];
          await db.batch([
            db.prepare(
              `INSERT INTO social_blocks (owner_id, target_id, target_name, muted_only, mute_voice, mute_chat, blocked, created_at)
               VALUES (?1, ?2, ?3, 0, 1, 1, 1, ?4)
               ON CONFLICT(owner_id, target_id) DO UPDATE SET
                 target_name = excluded.target_name, muted_only = 0, mute_voice = 1, mute_chat = 1, blocked = 1`
            ).bind(playerId, targetId, targetName, now),
            db.prepare("DELETE FROM social_friends WHERE user_a = ?1 AND user_b = ?2").bind(ua, ub)
          ]);
        }
      } else {
        MEM_STORE.playerReports.push({
          report_id: reportId, reporter_id: playerId, reporter_name: reporterName,
          target_id: targetId, target_name: targetName, category, surface: normSurface,
          context_ref: contextRef, evidence_json: evJson, notes, status: "pending",
          reviewer_user_id: "", resolution_action: "", resolution_notes: "", created_at: now, resolved_at: 0
        });
        if (alsoBlock) {
          MEM_STORE.socialBlocks.set(`${playerId}|${targetId}`, {
            owner_id: playerId, target_id: targetId, target_name: targetName,
            muted_only: 0, mute_voice: 1, mute_chat: 1, blocked: 1, created_at: now
          });
          if (MEM_STORE.socialFriends) {
            const [ua, ub] = playerId < targetId ? [playerId, targetId] : [targetId, playerId];
            MEM_STORE.socialFriends.delete(`${ua}|${ub}`);
          }
        }
      }

      return jsonResponse({ ok: true, report_id: reportId, also_blocked: alsoBlock });
    }

    // Admin actions below
    if (!authRes.isAdmin) {
      return jsonResponse({ ok: false, error: "Admin privileges required." }, 403);
    }

    if (action === "resolve") {
      const reportId = String(body.report_id || "").trim();
      const resAction = String(body.resolution_action || "dismiss").trim().toLowerCase();
      const resNotes = String(body.resolution_notes || "").trim().slice(0, 240);
      const durSec = durationToSec(body.duration || "24h");
      if (!reportId) return jsonResponse({ ok: false, error: "report_id required." }, 400);

      let rep = null;
      if (db) {
        rep = await db.prepare("SELECT report_id, target_id, target_name, category FROM player_reports WHERE report_id = ?1")
          .bind(reportId).first();
      } else {
        rep = (MEM_STORE.playerReports || []).find((r) => r.report_id === reportId) || null;
      }
      if (!rep) return jsonResponse({ ok: false, error: "Report not found." }, 404);

      const isDismiss = resAction === "dismiss";
      if (!isDismiss && !VALID_SANCTION_TYPES.includes(resAction)) {
        return jsonResponse({ ok: false, error: "Invalid resolution_action." }, 400);
      }
      const newStatus = isDismiss ? "dismissed" : "sanctioned";
      const issuedBy = String((authRes.acc && (authRes.acc.username || authRes.acc.user_id)) || "admin");

      if (db) {
        await db.prepare(
          `UPDATE player_reports
           SET status = ?1, reviewer_user_id = ?2, resolution_action = ?3, resolution_notes = ?4, resolved_at = ?5
           WHERE report_id = ?6`
        ).bind(newStatus, issuedBy, resAction, resNotes, now, reportId).run();
      } else {
        rep.status = newStatus;
        rep.reviewer_user_id = issuedBy;
        rep.resolution_action = resAction;
        rep.resolution_notes = resNotes;
        rep.resolved_at = now;
      }

      let actionId = "";
      if (!isDismiss) {
        actionId = `mod_${randomTokenHex(6)}`;
        const expAt = (resAction === "ban" || resAction === "warn") ? 0 : (durSec > 0 ? now + durSec : now + 86400);
        const reasonText = resNotes || `Moderation action (${rep.category})`;
        if (db) {
          await db.prepare(
            `INSERT INTO moderation_actions (action_id, target_id, target_name, action_type, reason, expires_at, issued_by, active, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, 1, ?8)`
          ).bind(actionId, rep.target_id, rep.target_name, resAction, reasonText, expAt, issuedBy, now).run();
        } else {
          MEM_STORE.moderationActions.push({
            action_id: actionId, target_id: rep.target_id, target_name: rep.target_name,
            action_type: resAction, reason: reasonText, expires_at: expAt,
            issued_by: issuedBy, active: 1, created_at: now
          });
        }
      }
      return jsonResponse({ ok: true, report_id: reportId, status: newStatus, action_id: actionId });
    }

    if (action === "lift_sanction") {
      const actionId = String(body.action_id || "").trim();
      if (!actionId) return jsonResponse({ ok: false, error: "action_id required." }, 400);
      if (db) {
        await db.prepare("UPDATE moderation_actions SET active = 0 WHERE action_id = ?1").bind(actionId).run();
      } else {
        const s = (MEM_STORE.moderationActions || []).find((a) => a.action_id === actionId);
        if (s) s.active = 0;
      }
      return jsonResponse({ ok: true, action_id: actionId });
    }

    return jsonResponse({ ok: false, error: "Unknown action." }, 400);
  } catch (err) {
    console.error("POST /api/reports failed:", err);
    return jsonResponse({ ok: false, error: "Failed to process report." }, 500);
  }
}
