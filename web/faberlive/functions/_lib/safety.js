/**
 * Shared Social Safety, Granular Voice/Chat Mute, Full Block,
 * Per-Viewer Placeholder Name Masking, Reporting & Moderation helpers.
 */

import { MEM_STORE, nowSec } from "./security.js";

export const VALID_REPORT_CATEGORIES = [
  "harassment",
  "hate_speech",
  "voice_abuse",
  "spam_scam",
  "cheating_exploits",
  "inappropriate_content"
];

export const VALID_REPORT_SURFACES = [
  "chat",
  "dm",
  "voice",
  "fireteam",
  "lobby",
  "lfg",
  "profile",
  "fileshare"
];

export const VALID_SANCTION_TYPES = [
  "warn",
  "chat_mute",
  "voice_mute",
  "social_suspend",
  "ban"
];

export async function ensureSafetySchema(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS social_blocks (
         owner_id TEXT NOT NULL,
         target_id TEXT NOT NULL,
         target_name TEXT DEFAULT '',
         muted_only INTEGER DEFAULT 0,
         mute_voice INTEGER DEFAULT 1,
         mute_chat INTEGER DEFAULT 1,
         blocked INTEGER DEFAULT 1,
         created_at INTEGER NOT NULL,
         PRIMARY KEY (owner_id, target_id)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS player_reports (
         report_id TEXT PRIMARY KEY,
         reporter_id TEXT NOT NULL,
         reporter_name TEXT DEFAULT '',
         target_id TEXT NOT NULL,
         target_name TEXT DEFAULT '',
         category TEXT NOT NULL,
         surface TEXT DEFAULT 'chat',
         context_ref TEXT DEFAULT '',
         evidence_json TEXT DEFAULT '{}',
         notes TEXT DEFAULT '',
         status TEXT DEFAULT 'pending',
         reviewer_user_id TEXT DEFAULT '',
         resolution_action TEXT DEFAULT '',
         resolution_notes TEXT DEFAULT '',
         created_at INTEGER NOT NULL,
         resolved_at INTEGER DEFAULT 0
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_player_reports_status ON player_reports(status, created_at DESC)"),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_player_reports_target ON player_reports(target_id, created_at DESC)"),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS moderation_actions (
         action_id TEXT PRIMARY KEY,
         target_id TEXT NOT NULL,
         target_name TEXT DEFAULT '',
         action_type TEXT NOT NULL,
         reason TEXT DEFAULT '',
         expires_at INTEGER DEFAULT 0,
         issued_by TEXT NOT NULL,
         active INTEGER DEFAULT 1,
         created_at INTEGER NOT NULL
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_mod_actions_target ON moderation_actions(target_id, active, expires_at)")
  ]);
  for (const stmt of [
    "ALTER TABLE social_blocks ADD COLUMN mute_voice INTEGER DEFAULT 1",
    "ALTER TABLE social_blocks ADD COLUMN mute_chat INTEGER DEFAULT 1",
    "ALTER TABLE social_blocks ADD COLUMN blocked INTEGER DEFAULT 1"
  ]) {
    try { await db.prepare(stmt).run(); } catch (_) {}
  }
}

export function normalizeBlockRow(r) {
  const hasGranular = r.blocked !== undefined && r.blocked !== null;
  const legacyMutedOnly = Number(r.muted_only || 0) ? 1 : 0;
  const blocked = hasGranular ? (Number(r.blocked || 0) ? 1 : 0) : (legacyMutedOnly ? 0 : 1);
  const mute_voice = blocked
    ? 1
    : (r.mute_voice !== undefined && r.mute_voice !== null ? (Number(r.mute_voice || 0) ? 1 : 0) : 1);
  const mute_chat = blocked
    ? 1
    : (r.mute_chat !== undefined && r.mute_chat !== null ? (Number(r.mute_chat || 0) ? 1 : 0) : (legacyMutedOnly ? 0 : 1));
  return {
    target_id: String(r.target_id || "").toUpperCase(),
    target_name: String(r.target_name || r.target_id || ""),
    muted_only: blocked ? 0 : 1,
    mute_voice,
    mute_chat,
    blocked,
    created_at: Number(r.created_at || 0)
  };
}

export async function getViewerSafetySets(db, viewerId) {
  const myBlocks = new Set();
  const myVoiceMutes = new Set();
  const myChatMutes = new Set();
  const blockedByOwners = new Set();
  const vid = String(viewerId || "").trim().toUpperCase();
  if (!vid) return { myBlocks, myVoiceMutes, myChatMutes, blockedByOwners };

  if (db) {
    try {
      await ensureSafetySchema(db);
      const [mine, theirs] = await Promise.all([
        db.prepare(
          "SELECT target_id, target_name, muted_only, mute_voice, mute_chat, blocked, created_at FROM social_blocks WHERE owner_id = ?1"
        ).bind(vid).all(),
        db.prepare(
          "SELECT owner_id, muted_only, blocked FROM social_blocks WHERE target_id = ?1"
        ).bind(vid).all()
      ]);
      for (const r of mine.results || []) {
        const n = normalizeBlockRow(r);
        if (n.blocked) {
          myBlocks.add(n.target_id);
          myVoiceMutes.add(n.target_id);
          myChatMutes.add(n.target_id);
        } else {
          if (n.mute_voice) myVoiceMutes.add(n.target_id);
          if (n.mute_chat) myChatMutes.add(n.target_id);
        }
      }
      for (const r of theirs.results || []) {
        const n = normalizeBlockRow({ ...r, target_id: r.owner_id });
        if (n.blocked) blockedByOwners.add(String(r.owner_id || "").toUpperCase());
      }
    } catch (_) {}
  } else {
    for (const r of MEM_STORE.socialBlocks.values()) {
      const own = String(r.owner_id || "").toUpperCase();
      const tgt = String(r.target_id || "").toUpperCase();
      const n = normalizeBlockRow(r);
      if (own === vid) {
        if (n.blocked) {
          myBlocks.add(tgt);
          myVoiceMutes.add(tgt);
          myChatMutes.add(tgt);
        } else {
          if (n.mute_voice) myVoiceMutes.add(tgt);
          if (n.mute_chat) myChatMutes.add(tgt);
        }
      } else if (tgt === vid && n.blocked) {
        blockedByOwners.add(own);
      }
    }
  }
  return { myBlocks, myVoiceMutes, myChatMutes, blockedByOwners };
}

export async function isHardBlockedBy(db, ownerId, senderId) {
  const own = String(ownerId || "").trim().toUpperCase();
  const snd = String(senderId || "").trim().toUpperCase();
  if (!own || !snd) return false;
  if (db) {
    try {
      const row = await db
        .prepare("SELECT muted_only, blocked FROM social_blocks WHERE owner_id = ?1 AND target_id = ?2")
        .bind(own, snd)
        .first();
      if (!row) return false;
      return normalizeBlockRow(row).blocked === 1;
    } catch (_) {
      return false;
    }
  }
  const ex = MEM_STORE.socialBlocks.get(`${own}|${snd}`);
  return Boolean(ex && normalizeBlockRow(ex).blocked === 1);
}

/** Deterministic non-reversible placeholder name (e.g. "Spartan #4821") for a blocked viewer. */
export function computeMaskedName(targetId, viewerId) {
  const seed = `${String(targetId || "").toUpperCase()}|${String(viewerId || "").toUpperCase()}|faber-mask`;
  let h = 2166136261;
  for (let i = 0; i < seed.length; i++) {
    h ^= seed.charCodeAt(i);
    h = Math.imul(h, 16777619) >>> 0;
  }
  const num = 1000 + (h % 9000);
  return `Spartan #${num}`;
}

export function maskPlayerForViewer(row, viewerId, blockedByOwners) {
  if (!row || !viewerId || !blockedByOwners || blockedByOwners.size === 0) return row;
  const pid = String(row.player_id || row.owner_id || row.host_player_id || "").trim().toUpperCase();
  if (!pid || !blockedByOwners.has(pid)) return row;
  const masked = computeMaskedName(pid, viewerId);
  const out = { ...row };
  out.gamertag = masked;
  if ("name" in out) out.name = masked;
  if ("host_gamertag" in out) out.host_gamertag = masked;
  if ("friend_code" in out) out.friend_code = "";
  if ("clan_tag" in out) out.clan_tag = "";
  if ("motto" in out) out.motto = "";
  if ("activity" in out) out.activity = "Offline";
  if ("game_detail" in out) out.game_detail = "";
  if ("join_address" in out) out.join_address = "";
  if ("online" in out) out.online = 0;
  if ("joinable" in out) out.joinable = 0;
  if ("status" in out) out.status = "offline";
  if ("presence_status" in out) out.presence_status = "offline";
  if ("emblem" in out) out.emblem = { fg: 0, bg: 0, toggle: 0, c1: 0, c2: 0, c3: 0, nameplate: 0 };
  if ("emblem_fg" in out) out.emblem_fg = 0;
  if ("emblem_bg" in out) out.emblem_bg = 0;
  if ("nameplate" in out) out.nameplate = 0;
  if ("armor_loadout" in out) out.armor_loadout = null;
  out.masked = 1;
  return out;
}

export async function getActiveSanctions(db, playerId, now = nowSec()) {
  const pid = String(playerId || "").trim().toUpperCase();
  if (!pid) return [];
  if (db) {
    try {
      await ensureSafetySchema(db);
      const res = await db.prepare(
        `SELECT action_id, target_id, target_name, action_type, reason, expires_at, issued_by, active, created_at
         FROM moderation_actions
         WHERE target_id = ?1 AND active = 1 AND (expires_at = 0 OR expires_at > ?2)
         ORDER BY created_at DESC`
      ).bind(pid, now).all();
      return res.results || [];
    } catch (_) {
      return [];
    }
  }
  return (MEM_STORE.moderationActions || []).filter(
    (a) => a.target_id === pid && Number(a.active) === 1 && (Number(a.expires_at) === 0 || Number(a.expires_at) > now)
  );
}

export async function checkSanctionBlock(db, playerId, kind = "any", now = nowSec()) {
  const list = await getActiveSanctions(db, playerId, now);
  for (const s of list) {
    const t = String(s.action_type || "");
    const match =
      t === "ban" ||
      (kind === "chat" && (t === "chat_mute" || t === "social_suspend")) ||
      (kind === "voice" && (t === "voice_mute" || t === "social_suspend")) ||
      (kind === "social" && t === "social_suspend");
    if (match) {
      const expStr = Number(s.expires_at) > 0 ? ` until ${new Date(Number(s.expires_at) * 1000).toISOString()}` : "";
      return {
        blocked: true,
        action_type: t,
        reason: String(s.reason || t),
        expires_at: Number(s.expires_at || 0),
        message: `Account restricted (${t}${expStr}): ${s.reason || "Community Guidelines violation."}`
      };
    }
  }
  return { blocked: false };
}
