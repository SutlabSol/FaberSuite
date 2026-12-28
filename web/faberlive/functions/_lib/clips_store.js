/**
 * Shared validation, security scrubbing, magic-byte inspection, D1 schema bootstrap,
 * and in-memory fallback store for FaberTheater /api/clips endpoints.
 *
 * Data-only rule: strictly forbids native binary films (.ocreplay/.h2replay/.film/.blf/.blam)
 * and retail game assets (.map/.yelo/.exe/.dll/.zip/.7z/.rar/.pak/.dds).
 */

export const ALLOWED_GAME_IDS = new Set([
  "faberce",
  "faberh2",
  "faberh3",
  "faberodst",
  "faberhr"
]);

export const ALLOWED_CLIP_KINDS = new Set(["clip", "match", "camera_pack"]);

export const FORBIDDEN_UPLOAD_EXTS = [
  ".map", ".ocreplay", ".h2replay", ".film", ".blf", ".blam",
  ".xex", ".exe", ".dll", ".yelo", ".zip", ".7z", ".rar", ".pak", ".dds"
];

export const MAX_MP4_BYTES = 50 * 1024 * 1024;
export const MAX_TELEMETRY_BYTES = 4 * 1024 * 1024;
export const MAX_D1_BLOB_BYTES = 900 * 1024;
export const MAX_PROJECT_BYTES = 512 * 1024;
export const MAX_THUMB_BYTES = 1024 * 1024;
export const MAX_CLIPS_PER_USER = 50;

export const MEM_CLIPS = new Map();
export const MEM_CLIP_LIKES = new Set();
export const MEM_CLIP_VIEWS = new Set();
export const MEM_CLIP_REPORTS = new Map(); // clip_id -> Set(reporter_id)
export const MEM_CLIP_BLOBS = new Map(); // `${clip_id}|${kind}` -> { mime, bytes }

export function resetMemClips() {
  MEM_CLIPS.clear();
  MEM_CLIP_LIKES.clear();
  MEM_CLIP_VIEWS.clear();
  MEM_CLIP_REPORTS.clear();
  MEM_CLIP_BLOBS.clear();
}

export function isValidClipId(id) {
  return typeof id === "string" && /^[a-z0-9_-]{6,48}$/i.test(id);
}

export function isValidBareMapFile(name) {
  if (typeof name !== "string") return false;
  if (name.includes("/") || name.includes("\\") || name.includes("..")) return false;
  return /^[a-z0-9_.-]{1,64}\.map$/i.test(name);
}

export function isForbiddenFilename(name) {
  if (!name || typeof name !== "string") return false;
  const low = name.trim().toLowerCase();
  return FORBIDDEN_UPLOAD_EXTS.some((ext) => low.endsWith(ext));
}

export function sanitizeText(value, maxLen) {
  if (typeof value !== "string") return "";
  return value.replace(/[\u0000-\u001F\u007F]/g, " ").trim().slice(0, maxLen);
}

export function magicIsMp4(bytes) {
  if (!bytes || bytes.length < 12) return false;
  return bytes[4] === 0x66 && bytes[5] === 0x74 && bytes[6] === 0x79 && bytes[7] === 0x70;
}

export function magicIsFtheater(bytes) {
  if (!bytes || bytes.length < 8) return false;
  return (
    bytes[0] === 0x46 && bytes[1] === 0x54 && bytes[2] === 0x48 && bytes[3] === 0x54 &&
    bytes[4] === 0x52 && bytes[5] === 0x30 && bytes[6] === 0x30 && bytes[7] === 0x31
  );
}

export function sniffThumbMime(bytes) {
  if (!bytes || bytes.length < 12) return "";
  if (bytes[0] === 0x89 && bytes[1] === 0x50 && bytes[2] === 0x4e && bytes[3] === 0x47) return "image/png";
  if (bytes[0] === 0xff && bytes[1] === 0xd8 && bytes[2] === 0xff) return "image/jpeg";
  if (
    bytes[0] === 0x52 && bytes[1] === 0x49 && bytes[2] === 0x46 && bytes[3] === 0x46 &&
    bytes[8] === 0x57 && bytes[9] === 0x45 && bytes[10] === 0x42 && bytes[11] === 0x50
  ) {
    return "image/webp";
  }
  return "";
}

function scrubStringValue(str) {
  let s = str;
  // Strip Windows drive paths, UNC paths, Unix user home paths, and IPv4 literals
  s = s.replace(/[A-Za-z]:\\[^\s"']+/g, "");
  s = s.replace(/\\\\[A-Za-z0-9._-]+\\[^\s"']+/g, "");
  s = s.replace(/\/(?:Users|home|var|tmp|mnt)\/[^\s"']+/g, "");
  s = s.replace(/\b(?:\d{1,3}\.){3}\d{1,3}(?::\d{1,5})?\b/g, "");
  return s;
}

function scrubRecursive(node) {
  if (typeof node === "string") return scrubStringValue(node);
  if (Array.isArray(node)) return node.slice(0, 2000).map(scrubRecursive);
  if (node && typeof node === "object") {
    const out = {};
    for (const [k, v] of Object.entries(node)) {
      if (k === "commentary_track_path" || k === "local_path" || k === "file_path" || k === "source_dir") {
        out[k] = "";
      } else {
        out[k] = scrubRecursive(v);
      }
    }
    return out;
  }
  return node;
}

export function scrubProjectJson(rawText) {
  if (!rawText || typeof rawText !== "string") return "";
  if (rawText.length > MAX_PROJECT_BYTES) return null;
  let parsed;
  try {
    parsed = JSON.parse(rawText);
  } catch (_) {
    return null;
  }
  if (!parsed || typeof parsed !== "object" || Array.isArray(parsed)) return null;
  return JSON.stringify(scrubRecursive(parsed));
}

export function bytesToBase64(bytes) {
  let bin = "";
  const chunk = 0x8000;
  for (let i = 0; i < bytes.length; i += chunk) {
    bin += String.fromCharCode(...bytes.subarray(i, i + chunk));
  }
  return btoa(bin);
}

export function base64ToBytes(b64) {
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}

export async function ensureClipsSchema(db) {
  if (!db) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS shared_clips (
         clip_id TEXT PRIMARY KEY,
         author_id TEXT NOT NULL,
         author_name TEXT NOT NULL,
         game_id TEXT NOT NULL,
         title TEXT NOT NULL,
         description TEXT DEFAULT '',
         map_file TEXT NOT NULL,
         map_sha256 TEXT DEFAULT '',
         gametype TEXT DEFAULT '',
         clip_kind TEXT DEFAULT 'clip',
         duration_ms INTEGER DEFAULT 0,
         visibility TEXT DEFAULT 'public',
         hidden INTEGER DEFAULT 0,
         has_mp4 INTEGER DEFAULT 0,
         has_telemetry INTEGER DEFAULT 0,
         has_thumb INTEGER DEFAULT 0,
         mp4_r2_key TEXT DEFAULT '',
         mp4_bytes INTEGER DEFAULT 0,
         telemetry_r2_key TEXT DEFAULT '',
         telemetry_bytes INTEGER DEFAULT 0,
         thumb_r2_key TEXT DEFAULT '',
         thumb_mime TEXT DEFAULT '',
         project_json TEXT DEFAULT '',
         like_count INTEGER DEFAULT 0,
         view_count INTEGER DEFAULT 0,
         report_count INTEGER DEFAULT 0,
         created_at INTEGER NOT NULL
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_shared_clips_game ON shared_clips(hidden, visibility, game_id, created_at DESC)"),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_shared_clips_likes ON shared_clips(hidden, visibility, like_count DESC)"),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_shared_clips_author ON shared_clips(author_id, created_at DESC)"),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS shared_clip_likes (
         clip_id TEXT NOT NULL,
         voter_id TEXT NOT NULL,
         created_at INTEGER NOT NULL,
         PRIMARY KEY (clip_id, voter_id)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS shared_clip_views (
         clip_id TEXT NOT NULL,
         viewer_key TEXT NOT NULL,
         created_at INTEGER NOT NULL,
         PRIMARY KEY (clip_id, viewer_key)
       )`
    ),
    db.prepare(
      `CREATE TABLE IF NOT EXISTS shared_clip_blobs (
         clip_id TEXT NOT NULL,
         kind TEXT NOT NULL,
         mime TEXT NOT NULL,
         data_b64 TEXT NOT NULL,
         byte_length INTEGER NOT NULL,
         created_at INTEGER NOT NULL,
         PRIMARY KEY (clip_id, kind)
       )`
    )
  ]);
}

export function formatClipPublic(row) {
  const id = String(row.clip_id || "");
  return {
    clip_id: id,
    author_id: String(row.author_id || ""),
    author_name: String(row.author_name || "Spartan"),
    game_id: String(row.game_id || "faberce"),
    title: String(row.title || "Untitled Clip"),
    description: String(row.description || ""),
    map_file: String(row.map_file || ""),
    map_sha256: String(row.map_sha256 || ""),
    gametype: String(row.gametype || ""),
    clip_kind: String(row.clip_kind || "clip"),
    duration_ms: Number(row.duration_ms || 0),
    visibility: String(row.visibility || "public"),
    hidden: Number(row.hidden || 0) ? 1 : 0,
    has_mp4: Number(row.has_mp4 || 0) ? 1 : 0,
    has_telemetry: Number(row.has_telemetry || 0) ? 1 : 0,
    has_thumb: Number(row.has_thumb || 0) ? 1 : 0,
    mp4_bytes: Number(row.mp4_bytes || 0),
    telemetry_bytes: Number(row.telemetry_bytes || 0),
    like_count: Number(row.like_count || 0),
    view_count: Number(row.view_count || 0),
    created_at: Number(row.created_at || 0),
    media: {
      mp4_url: Number(row.has_mp4 || 0) ? `/api/clips/${encodeURIComponent(id)}/media?kind=mp4` : "",
      telemetry_url: Number(row.has_telemetry || 0) ? `/api/clips/${encodeURIComponent(id)}/media?kind=telemetry` : "",
      project_url: row.project_json ? `/api/clips/${encodeURIComponent(id)}/media?kind=project` : "",
      thumb_url: Number(row.has_thumb || 0) ? `/api/clips/${encodeURIComponent(id)}/media?kind=thumb` : ""
    }
  };
}
