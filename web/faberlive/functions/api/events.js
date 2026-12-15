/**
 * Cloudflare Pages Function — /api/events
 * Limited-time seasonal & admin-controlled event windows synced 1:1 with
 * FaberCE v2.17.0 (port/linux/game/faber_events.c).
 */

import { constTimeEqualExact } from "../_lib/security.js";

const CORS_HEADERS = {
  "Access-Control-Allow-Origin": "*",
  "Access-Control-Allow-Methods": "GET, POST, OPTIONS",
  "Access-Control-Allow-Headers": "Content-Type, Authorization, X-Admin-Key",
  "Content-Type": "application/json; charset=utf-8"
};

const DEFAULT_EVENTS = [
  {
    event_id: "winter_contingency",
    title: "Winter Contingency",
    description: "Complete 5 Firefight Sets during the Winter Contingency window (Dec 15 - Jan 10 UTC).",
    nameplate_id: 56,
    emblem_id: -1,
    start_utc: "12-15",
    end_utc: "01-10",
    override_mode: "auto",
    challenge_type: "ff_sets",
    challenge_target: 5
  },
  {
    event_id: "the_yappening",
    title: "The Yappening",
    description: "Score 250 Headshots across Campaign, Firefight, or MP during The Yappening (Apr 1 - Apr 14 UTC).",
    nameplate_id: 57,
    emblem_id: -1,
    start_utc: "04-01",
    end_utc: "04-14",
    override_mode: "auto",
    challenge_type: "headshots",
    challenge_target: 250
  },
  {
    event_id: "outbreak_night",
    title: "Outbreak Night",
    description: "Clear 10 Firefight Waves during Outbreak Night (Oct 15 - Nov 5 UTC).",
    nameplate_id: 58,
    emblem_id: -1,
    start_utc: "10-15",
    end_utc: "11-05",
    override_mode: "auto",
    challenge_type: "flood_waves",
    challenge_target: 10
  },
  {
    event_id: "anniversary_gold",
    title: "Halo Anniversary Gold",
    description: "Complete 10 Matches in any mode during Halo CE Anniversary Week (Nov 10 - Nov 25 UTC).",
    nameplate_id: 59,
    emblem_id: -1,
    start_utc: "11-10",
    end_utc: "11-25",
    override_mode: "auto",
    challenge_type: "matches",
    challenge_target: 10
  }
];

const MEM_EVENTS = new Map(DEFAULT_EVENTS.map((e) => [e.event_id, { ...e }]));

function jsonResponse(data, status = 200) {
  return new Response(JSON.stringify(data), { status, headers: CORS_HEADERS });
}

function parseUtcWindowKey(str) {
  const s = String(str || "").trim();
  if (!s) return null;
  if (/^\d{2}-\d{2}$/.test(s)) {
    const [m, d] = s.split("-").map(Number);
    return { annual: true, val: m * 100 + d };
  }
  const iso = Date.parse(s);
  if (!Number.isNaN(iso)) {
    return { annual: false, val: iso };
  }
  return null;
}

function evaluateWindowActive(ev, now = new Date()) {
  const ov = String(ev.override_mode || "auto").toLowerCase();
  if (ov === "force_active") return true;
  if (ov === "force_inactive") return false;
  const sKey = parseUtcWindowKey(ev.start_utc);
  const eKey = parseUtcWindowKey(ev.end_utc);
  if (!sKey || !eKey) return false;
  if (sKey.annual && eKey.annual) {
    const curMd = (now.getUTCMonth() + 1) * 100 + now.getUTCDate();
    if (sKey.val <= eKey.val) return curMd >= sKey.val && curMd <= eKey.val;
    return curMd >= sKey.val || curMd <= eKey.val; // Dec->Jan wrap
  }
  const nowMs = now.getTime();
  return nowMs >= sKey.val && nowMs <= eKey.val;
}

async function ensureEventsTable(db) {
  if (!db) return;
  await db.prepare(
    `CREATE TABLE IF NOT EXISTS limited_events (
       event_id TEXT PRIMARY KEY,
       title TEXT NOT NULL,
       description TEXT DEFAULT '',
       nameplate_id INTEGER NOT NULL,
       emblem_id INTEGER DEFAULT -1,
       start_utc TEXT NOT NULL,
       end_utc TEXT NOT NULL,
       override_mode TEXT DEFAULT 'auto',
       challenge_type TEXT DEFAULT 'matches',
       challenge_target INTEGER DEFAULT 1,
       updated_at TEXT DEFAULT (datetime('now'))
     )`
  ).run();
  const row = await db.prepare("SELECT COUNT(*) AS cnt FROM limited_events").first();
  if (!row || Number(row.cnt || 0) === 0) {
    for (const ev of DEFAULT_EVENTS) {
      await db.prepare(
        `INSERT OR IGNORE INTO limited_events
         (event_id, title, description, nameplate_id, emblem_id, start_utc, end_utc, override_mode, challenge_type, challenge_target)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)`
      )
        .bind(
          ev.event_id, ev.title, ev.description, ev.nameplate_id, ev.emblem_id,
          ev.start_utc, ev.end_utc, ev.override_mode, ev.challenge_type, ev.challenge_target
        )
        .run();
    }
  }
}

async function isAdminAuthorized(request, body, env) {
  const headerKey = request.headers.get("X-Admin-Key") || "";
  const bodyKey = (body && body.admin_key) ? String(body.admin_key) : "";
  if (env.ADMIN_KEY && (constTimeEqualExact(headerKey, env.ADMIN_KEY) || constTimeEqualExact(bodyKey, env.ADMIN_KEY))) {
    return true;
  }
  const auth = request.headers.get("Authorization") || "";
  const token = auth.replace(/^Bearer\s+/i, "").trim() || (body && body.token ? String(body.token).trim() : "");
  if (token && env.DB) {
    try {
      const u = await env.DB.prepare("SELECT is_admin FROM user_accounts WHERE session_token = ?1")
        .bind(token)
        .first();
      if (u && Number(u.is_admin || 0) === 1) return true;
    } catch (_) {}
  }
  return false;
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { env } = context;
  try {
    let rows = [];
    if (env.DB) {
      await ensureEventsTable(env.DB);
      const res = await env.DB.prepare(
        "SELECT event_id, title, description, nameplate_id, emblem_id, start_utc, end_utc, override_mode, challenge_type, challenge_target, updated_at FROM limited_events ORDER BY nameplate_id ASC"
      ).all();
      rows = res.results || [];
    } else {
      rows = Array.from(MEM_EVENTS.values());
    }

    const now = new Date();
    const events = rows.map((ev) => ({
      event_id: String(ev.event_id),
      title: String(ev.title),
      description: String(ev.description || ""),
      nameplate_id: Number(ev.nameplate_id || 56),
      emblem_id: Number(ev.emblem_id ?? -1),
      start_utc: String(ev.start_utc),
      end_utc: String(ev.end_utc),
      override_mode: String(ev.override_mode || "auto"),
      challenge_type: String(ev.challenge_type || "matches"),
      challenge_target: Number(ev.challenge_target || 1),
      currently_active: evaluateWindowActive(ev, now),
      updated_at: ev.updated_at || now.toISOString()
    }));
    return jsonResponse({ ok: true, events, server_utc: now.toISOString() });
  } catch (err) {
    console.error("GET /api/events failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load events.", events: [] }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const body = await request.json();
    const allowed = await isAdminAuthorized(request, body, env);
    if (!allowed) {
      return jsonResponse({ ok: false, error: "Admin authorization required (admin account or X-Admin-Key)." }, 403);
    }

    const eventId = String(body.event_id || "").trim().toLowerCase().replace(/[^a-z0-9_]/g, "_").slice(0, 31);
    if (!eventId) {
      return jsonResponse({ ok: false, error: "event_id is required." }, 400);
    }

    if (String(body.action || "") === "delete") {
      if (env.DB) {
        await ensureEventsTable(env.DB);
        await env.DB.prepare("DELETE FROM limited_events WHERE event_id = ?1").bind(eventId).run();
      } else {
        MEM_EVENTS.delete(eventId);
      }
      return jsonResponse({ ok: true, deleted: eventId });
    }

    const overrideMode = ["auto", "force_active", "force_inactive"].includes(String(body.override_mode || "auto"))
      ? String(body.override_mode || "auto")
      : "auto";
    const ev = {
      event_id: eventId,
      title: String(body.title || eventId).trim().slice(0, 47),
      description: String(body.description || "").trim().slice(0, 159),
      nameplate_id: Math.max(0, Math.min(71, Number(body.nameplate_id ?? 56))),
      emblem_id: Number(body.emblem_id ?? -1),
      start_utc: String(body.start_utc || "01-01").trim().slice(0, 23),
      end_utc: String(body.end_utc || "12-31").trim().slice(0, 23),
      override_mode: overrideMode,
      challenge_type: String(body.challenge_type || "matches").trim().slice(0, 23),
      challenge_target: Math.max(1, Number(body.challenge_target || 1))
    };

    if (env.DB) {
      await ensureEventsTable(env.DB);
      await env.DB.prepare(
        `INSERT INTO limited_events
         (event_id, title, description, nameplate_id, emblem_id, start_utc, end_utc, override_mode, challenge_type, challenge_target, updated_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, datetime('now'))
         ON CONFLICT(event_id) DO UPDATE SET
           title = excluded.title,
           description = excluded.description,
           nameplate_id = excluded.nameplate_id,
           emblem_id = excluded.emblem_id,
           start_utc = excluded.start_utc,
           end_utc = excluded.end_utc,
           override_mode = excluded.override_mode,
           challenge_type = excluded.challenge_type,
           challenge_target = excluded.challenge_target,
           updated_at = datetime('now')`
      )
        .bind(
          ev.event_id, ev.title, ev.description, ev.nameplate_id, ev.emblem_id,
          ev.start_utc, ev.end_utc, ev.override_mode, ev.challenge_type, ev.challenge_target
        )
        .run();
    } else {
      MEM_EVENTS.set(eventId, ev);
    }

    return jsonResponse({
      ok: true,
      event: { ...ev, currently_active: evaluateWindowActive(ev) }
    });
  } catch (err) {
    console.error("POST /api/events failed:", err);
    return jsonResponse({ ok: false, error: "Invalid event update request." }, 400);
  }
}
