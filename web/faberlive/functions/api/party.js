/**
 * Cloudflare Pages Function — /api/party (FaberOnline v4.0.0)
 * Pre-game Fireteams (2-8 Spartans), Ready-up state, and Leader launch propagation.
 */

import {
  CORS_HEADERS,
  jsonResponse,
  normalizeGameId,
  nowSec,
  randomTokenHex,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";

import {
  isHardBlockedBy,
  getViewerSafetySets,
  maskPlayerForViewer,
  checkSanctionBlock
} from "../_lib/safety.js";
const MEM_PARTIES = new Map();
const MEM_MEMBER_TO_PARTY = new Map();

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

async function ensurePartyTables(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS fireteam_parties (
         party_id TEXT PRIMARY KEY,
         leader_player_id TEXT NOT NULL,
         target_edition TEXT DEFAULT 'faberce',
         launch_nonce INTEGER DEFAULT 0,
         launch_ts INTEGER DEFAULT 0,
         join_token TEXT DEFAULT '',
         required_packs_json TEXT DEFAULT '[]',
         voice_key_hex TEXT DEFAULT '',
         updated_at INTEGER NOT NULL
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS fireteam_members (
         party_id TEXT NOT NULL,
         player_id TEXT NOT NULL,
         gamertag TEXT NOT NULL,
         nameplate INTEGER DEFAULT 0,
         emblem_fg INTEGER DEFAULT 0,
         emblem_bg INTEGER DEFAULT 0,
         ready INTEGER DEFAULT 0,
         voice_ep TEXT DEFAULT '',
         voice_lan_ep TEXT DEFAULT '',
         voice_muted INTEGER DEFAULT 0,
         updated_at INTEGER NOT NULL,
         PRIMARY KEY (party_id, player_id)
       )`
    )
  ]);
  for (const stmt of [
    "ALTER TABLE fireteam_parties ADD COLUMN required_packs_json TEXT DEFAULT '[]'",
    "ALTER TABLE fireteam_parties ADD COLUMN launch_ts INTEGER DEFAULT 0",
    "ALTER TABLE fireteam_parties ADD COLUMN voice_key_hex TEXT DEFAULT ''",
    "ALTER TABLE fireteam_members ADD COLUMN voice_ep TEXT DEFAULT ''",
    "ALTER TABLE fireteam_members ADD COLUMN voice_lan_ep TEXT DEFAULT ''",
    "ALTER TABLE fireteam_members ADD COLUMN voice_muted INTEGER DEFAULT 0"
  ]) {
    try { await db.prepare(stmt).run(); } catch (_) {}
  }
}

async function fetchPartyForPlayer(db, playerId) {
  const pid = String(playerId || "").trim().toUpperCase();
  if (!pid) return null;
  const cutoff = nowSec() - 600;
  if (!db) {
    const partyId = MEM_MEMBER_TO_PARTY.get(pid);
    if (!partyId) return null;
    const p = MEM_PARTIES.get(partyId);
    if (!p || p.updated_at < cutoff) return null;
    return p;
  }
  const mRow = await db
    .prepare("SELECT party_id FROM fireteam_members WHERE player_id = ?1 AND updated_at > ?2 ORDER BY updated_at DESC LIMIT 1")
    .bind(pid, cutoff)
    .first();
  if (!mRow || !mRow.party_id) return null;
  const party = await db
    .prepare("SELECT party_id, leader_player_id, target_edition, launch_nonce, launch_ts, join_token, required_packs_json, voice_key_hex, updated_at FROM fireteam_parties WHERE party_id = ?1")
    .bind(mRow.party_id)
    .first();
  if (!party) return null;
  let reqPacks = [];
  try { reqPacks = JSON.parse(party.required_packs_json || "[]"); } catch (_) { reqPacks = []; }
  const members = (
    await db
      .prepare(
        `SELECT player_id, gamertag, nameplate, emblem_fg, emblem_bg, ready, voice_ep, voice_lan_ep, voice_muted, updated_at
         FROM fireteam_members WHERE party_id = ?1 AND updated_at > ?2 ORDER BY updated_at ASC LIMIT 8`
      )
      .bind(party.party_id, cutoff)
      .all()
  )?.results || [];
  return {
    party_id: party.party_id,
    leader_player_id: party.leader_player_id,
    target_edition: party.target_edition || "faberce",
    launch_nonce: Number(party.launch_nonce || 0),
    launch_ts: Number(party.launch_ts || 0),
    join_token: party.join_token || "",
    voice_key_hex: party.voice_key_hex || "",
    required_packs: Array.isArray(reqPacks) ? reqPacks : [],
    updated_at: Number(party.updated_at || nowSec()),
    members: members.map((m) => ({
      player_id: m.player_id,
      gamertag: m.gamertag,
      nameplate: Number(m.nameplate || 0),
      emblem_fg: Number(m.emblem_fg || 0),
      emblem_bg: Number(m.emblem_bg || 0),
      ready: Number(m.ready || 0) ? 1 : 0,
      voice_ep: String(m.voice_ep || ""),
      voice_lan_ep: String(m.voice_lan_ep || ""),
      voice_muted: Number(m.voice_muted || 0) ? 1 : 0
    }))
  };
}

function stripPartySecrets(party) {
  if (!party) return null;
  return {
    ...party,
    join_token: "",
    voice_key_hex: "",
    members: (party.members || []).map((m) => ({ ...m, voice_ep: "", voice_lan_ep: "" }))
  };
}

function sanitizeEndpoint(raw) {
  const s = String(raw || "").trim().slice(0, 64);
  if (!s) return "";
  if (!/^[0-9a-fA-F.:\[\]]+:\d{1,5}$/.test(s)) return "";
  return s;
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensurePartyTables(db);
    const url = new URL(request.url);
    const pid = String(url.searchParams.get("player_id") || "").trim().toUpperCase();
    const party = await fetchPartyForPlayer(db, pid);
    if (party) {
      let authorized = false;
      const auth = request.headers.get("Authorization") || "";
      const bearer = auth.replace(/^Bearer\s+/i, "").trim();
      if (bearer) {
        const acc = await resolveAccountByToken(env, bearer);
        if (acc) {
          authorized = pid === String(acc.user_id || "").toUpperCase() ||
            (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === pid);
        }
      } else if (request.headers.get("X-Faber-Sig") || request.headers.get("X-Faber-EdSig")) {
        const verify = await verifyGameClientRequest(request, env, "/api/party", "", pid);
        authorized = Boolean(verify.ok && verify.mode !== "legacy");
      }
      if (!authorized) {
        return jsonResponse({ ok: true, party: stripPartySecrets(party) });
      }
      const safety = await getViewerSafetySets(db, pid);
      if (safety.blockedByOwners.size > 0) {
        party.members = (party.members || []).map((m) => maskPlayerForViewer(m, pid, safety.blockedByOwners));
      }
    }
    return jsonResponse({ ok: true, party });
  } catch (err) {
    console.error("GET /api/party failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load Fireteam state." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensurePartyTables(db);

    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const pid = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const verify = await verifyGameClientRequest(request, env, "/api/party", rawBody, pid);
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

    if (!pid) return jsonResponse({ ok: false, error: "Missing player_id." }, 400);
    const action = String(body.action || "create").trim().toLowerCase();
    const now = nowSec();
    const gamertag = String(body.gamertag || (acc && acc.profile_name) || "Spartan").trim().slice(0, 32);
    const np = Math.max(0, Math.min(511, Number(body.nameplate || 0)));
    const fg = Math.max(0, Math.min(195, Number(body.emblem_fg || 0)));
    const bg = Math.max(0, Math.min(15, Number(body.emblem_bg || 0)));

    if (action === "create") {
      const sanc = await checkSanctionBlock(db, pid, "social", now);
      if (sanc.blocked) return jsonResponse({ ok: false, error: sanc.message }, 403);
      const existing = await fetchPartyForPlayer(db, pid);
      if (existing) return jsonResponse({ ok: true, party: existing });
      const partyId = `ft_${randomTokenHex(6)}`;
      const ed = normalizeGameId(body.target_edition || "faberce");
      const voiceKeyHex = randomTokenHex(32);
      if (db) {
        await db.batch([
          db.prepare(
            `INSERT INTO fireteam_parties (party_id, leader_player_id, target_edition, launch_nonce, launch_ts, join_token, required_packs_json, voice_key_hex, updated_at)
             VALUES (?1, ?2, ?3, 0, 0, '', '[]', ?4, ?5)`
          ).bind(partyId, pid, ed, voiceKeyHex, now),
          db.prepare(
            `INSERT INTO fireteam_members (party_id, player_id, gamertag, nameplate, emblem_fg, emblem_bg, ready, voice_ep, voice_lan_ep, voice_muted, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, 1, '', '', 0, ?7)
             ON CONFLICT(party_id, player_id) DO UPDATE SET
               gamertag = excluded.gamertag, nameplate = excluded.nameplate,
               emblem_fg = excluded.emblem_fg, emblem_bg = excluded.emblem_bg, ready = 1, updated_at = excluded.updated_at`
          ).bind(partyId, pid, gamertag, np, fg, bg, now)
        ]);
      } else {
        MEM_PARTIES.set(partyId, {
          party_id: partyId, leader_player_id: pid, target_edition: ed,
          launch_nonce: 0, launch_ts: 0, join_token: "", required_packs: [],
          voice_key_hex: voiceKeyHex, updated_at: now,
          members: [{ player_id: pid, gamertag, nameplate: np, emblem_fg: fg, emblem_bg: bg, ready: 1, voice_ep: "", voice_lan_ep: "", voice_muted: 0 }]
        });
        MEM_MEMBER_TO_PARTY.set(pid, partyId);
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "join") {
      const sanc = await checkSanctionBlock(db, pid, "social", now);
      if (sanc.blocked) return jsonResponse({ ok: false, error: sanc.message }, 403);
      const targetPartyId = String(body.party_id || "").trim();
      let joinPartyId = targetPartyId;
      if (!joinPartyId && body.leader_player_id) {
        const leaderParty = await fetchPartyForPlayer(db, String(body.leader_player_id));
        if (leaderParty) joinPartyId = leaderParty.party_id;
      }
      if (!joinPartyId) return jsonResponse({ ok: false, error: "Fireteam not found." }, 404);
      // Enforce hard blocks: reject join if leader or any party member has blocked the joiner
      let memIds = [];
      if (db) {
        const mRes = await db.prepare("SELECT player_id FROM fireteam_members WHERE party_id = ?1").bind(joinPartyId).all();
        memIds = (mRes.results || []).map((r) => String(r.player_id || "").toUpperCase());
      } else {
        const ep = MEM_PARTIES.get(joinPartyId);
        if (ep) memIds = (ep.members || []).map((m) => String(m.player_id || "").toUpperCase());
      }
      for (const mid of memIds) {
        if (mid !== pid && (await isHardBlockedBy(db, mid, pid))) {
          return jsonResponse({ ok: false, error: "Cannot join this Fireteam." }, 403);
        }
      }
      if (db) {
        const row = await db.prepare("SELECT party_id FROM fireteam_parties WHERE party_id = ?1").bind(joinPartyId).first();
        if (!row) return jsonResponse({ ok: false, error: "Fireteam no longer active." }, 404);
        await db.prepare("DELETE FROM fireteam_members WHERE player_id = ?1").bind(pid).run();
        await db.prepare(
          `INSERT INTO fireteam_members (party_id, player_id, gamertag, nameplate, emblem_fg, emblem_bg, ready, updated_at)
           VALUES (?1, ?2, ?3, ?4, ?5, ?6, 1, ?7)`
        ).bind(joinPartyId, pid, gamertag, np, fg, bg, now).run();
      } else {
        const p = MEM_PARTIES.get(joinPartyId);
        if (!p) return jsonResponse({ ok: false, error: "Fireteam no longer active." }, 404);
        p.members = p.members.filter((m) => m.player_id !== pid);
        if (p.members.length < 8) {
          p.members.push({ player_id: pid, gamertag, nameplate: np, emblem_fg: fg, emblem_bg: bg, ready: 1, voice_ep: "", voice_lan_ep: "", voice_muted: 0 });
        }
        p.updated_at = now;
        MEM_MEMBER_TO_PARTY.set(pid, joinPartyId);
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "ready") {
      const rdy = body.ready ? 1 : 0;
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: false, error: "Not in a Fireteam." }, 404);
      if (db) {
        await db.prepare("UPDATE fireteam_members SET ready = ?1, updated_at = ?2 WHERE party_id = ?3 AND player_id = ?4")
          .bind(rdy, now, p.party_id, pid).run();
      } else {
        const mem = p.members.find((m) => m.player_id === pid);
        if (mem) mem.ready = rdy;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "set_edition") {
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: false, error: "Not in a Fireteam." }, 404);
      if (p.leader_player_id !== pid) return jsonResponse({ ok: false, error: "Only the Fireteam Leader can change edition." }, 403);
      const ed = normalizeGameId(body.target_edition || p.target_edition || "faberce");
      if (db) {
        await db.prepare("UPDATE fireteam_parties SET target_edition = ?1, updated_at = ?2 WHERE party_id = ?3")
          .bind(ed, now, p.party_id).run();
      } else {
        p.target_edition = ed;
        p.updated_at = now;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "kick") {
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: false, error: "Not in a Fireteam." }, 404);
      if (p.leader_player_id !== pid) return jsonResponse({ ok: false, error: "Only the Fireteam Leader can remove members." }, 403);
      const targetPid = String(body.target_player_id || "").trim().toUpperCase();
      if (!targetPid || targetPid === pid) {
        return jsonResponse({ ok: false, error: "Specify another member target_player_id." }, 400);
      }
      const newKey = randomTokenHex(32);
      if (db) {
        await db.prepare("DELETE FROM fireteam_members WHERE party_id = ?1 AND player_id = ?2").bind(p.party_id, targetPid).run();
        await db.prepare("UPDATE fireteam_parties SET voice_key_hex = ?1, updated_at = ?2 WHERE party_id = ?3").bind(newKey, now, p.party_id).run();
      } else {
        p.members = p.members.filter((m) => m.player_id !== targetPid);
        p.voice_key_hex = newKey;
        MEM_MEMBER_TO_PARTY.delete(targetPid);
        p.updated_at = now;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "promote") {
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: false, error: "Not in a Fireteam." }, 404);
      if (p.leader_player_id !== pid) return jsonResponse({ ok: false, error: "Only the Fireteam Leader can promote." }, 403);
      const targetPid = String(body.target_player_id || "").trim().toUpperCase();
      if (!targetPid || !p.members.some((m) => m.player_id === targetPid)) {
        return jsonResponse({ ok: false, error: "Target Spartan is not in this Fireteam." }, 404);
      }
      if (db) {
        await db.prepare("UPDATE fireteam_parties SET leader_player_id = ?1, updated_at = ?2 WHERE party_id = ?3")
          .bind(targetPid, now, p.party_id).run();
      } else {
        p.leader_player_id = targetPid;
        p.updated_at = now;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "heartbeat") {
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: true, party: null });
      if (db) {
        await db.batch([
          db.prepare("UPDATE fireteam_members SET updated_at = ?1 WHERE party_id = ?2 AND player_id = ?3").bind(now, p.party_id, pid),
          db.prepare("UPDATE fireteam_parties SET updated_at = ?1 WHERE party_id = ?2").bind(now, p.party_id)
        ]);
      } else {
        p.updated_at = now;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "launch") {
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: false, error: "Not in a Fireteam." }, 404);
      if (p.leader_player_id !== pid) return jsonResponse({ ok: false, error: "Only the Fireteam Leader can launch." }, 403);
      const ed = normalizeGameId(body.target_edition || p.target_edition || "faberce");
      const token = String(body.join_token || "").trim().slice(0, 240);
      const reqPacks = Array.isArray(body.required_packs)
        ? body.required_packs.slice(0, 8).map((x) => String(x || "").trim().slice(0, 48)).filter(Boolean)
        : [];
      const nextNonce = Number(p.launch_nonce || 0) + 1;
      if (db) {
        await db.prepare(
          "UPDATE fireteam_parties SET target_edition = ?1, launch_nonce = ?2, launch_ts = ?3, join_token = ?4, required_packs_json = ?5, updated_at = ?6 WHERE party_id = ?7"
        ).bind(ed, nextNonce, now, token, JSON.stringify(reqPacks), now, p.party_id).run();
      } else {
        p.target_edition = ed;
        p.launch_nonce = nextNonce;
        p.launch_ts = now;
        p.join_token = token;
        p.required_packs = reqPacks;
        p.updated_at = now;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "voice_signal") {
      const p = await fetchPartyForPlayer(db, pid);
      if (!p) return jsonResponse({ ok: false, error: "Not in a Fireteam." }, 404);
      const voiceEp = sanitizeEndpoint(body.voice_ep);
      const voiceLanEp = sanitizeEndpoint(body.voice_lan_ep);
      const voiceMuted = body.voice_muted ? 1 : 0;
      const ensureKey = p.voice_key_hex && p.voice_key_hex.length === 64 ? p.voice_key_hex : randomTokenHex(32);
      if (db) {
        await db.batch([
          db.prepare("UPDATE fireteam_members SET voice_ep = ?1, voice_lan_ep = ?2, voice_muted = ?3, updated_at = ?4 WHERE party_id = ?5 AND player_id = ?6")
            .bind(voiceEp, voiceLanEp, voiceMuted, now, p.party_id, pid),
          db.prepare("UPDATE fireteam_parties SET voice_key_hex = ?1, updated_at = ?2 WHERE party_id = ?3")
            .bind(ensureKey, now, p.party_id)
        ]);
      } else {
        const mem = p.members.find((m) => m.player_id === pid);
        if (mem) {
          mem.voice_ep = voiceEp;
          mem.voice_lan_ep = voiceLanEp;
          mem.voice_muted = voiceMuted;
        }
        p.voice_key_hex = ensureKey;
        p.updated_at = now;
      }
      return jsonResponse({ ok: true, party: await fetchPartyForPlayer(db, pid) });
    }

    if (action === "leave") {
      const curParty = await fetchPartyForPlayer(db, pid);
      const rotatedKey = randomTokenHex(32);
      if (db) {
        await db.prepare("DELETE FROM fireteam_members WHERE player_id = ?1").bind(pid).run();
        if (curParty) {
          const rem = (await db.prepare(
            "SELECT player_id FROM fireteam_members WHERE party_id = ?1 ORDER BY updated_at ASC LIMIT 1"
          ).bind(curParty.party_id).first());
          if (!rem || !rem.player_id) {
            await db.prepare("DELETE FROM fireteam_parties WHERE party_id = ?1").bind(curParty.party_id).run();
          } else if (curParty.leader_player_id === pid) {
            await db.prepare("UPDATE fireteam_parties SET leader_player_id = ?1, voice_key_hex = ?2, updated_at = ?3 WHERE party_id = ?4")
              .bind(rem.player_id, rotatedKey, now, curParty.party_id).run();
          } else {
            await db.prepare("UPDATE fireteam_parties SET voice_key_hex = ?1, updated_at = ?2 WHERE party_id = ?3")
              .bind(rotatedKey, now, curParty.party_id).run();
          }
        }
      } else {
        const oldId = MEM_MEMBER_TO_PARTY.get(pid);
        MEM_MEMBER_TO_PARTY.delete(pid);
        const op = oldId && MEM_PARTIES.get(oldId);
        if (op) {
          op.members = op.members.filter((m) => m.player_id !== pid);
          if (op.members.length === 0) {
            MEM_PARTIES.delete(oldId);
          } else {
            if (op.leader_player_id === pid) {
              op.leader_player_id = op.members[0].player_id;
            }
            op.voice_key_hex = rotatedKey;
          }
          op.updated_at = now;
        }
      }
      return jsonResponse({ ok: true, party: null });
    }

    return jsonResponse({ ok: false, error: "Unsupported party action." }, 400);
  } catch (err) {
    console.error("POST /api/party failed:", err);
    return jsonResponse({ ok: false, error: "Fireteam request failed." }, 400);
  }
}
