/**
 * Shared first-party bug report allowlist, third-party upstream redirect map,
 * privacy redaction helpers, and D1 schema guard for FaberOnline (v5.16.0).
 */

export const FIRST_PARTY_BUG_PRODUCTS = {
  faberonline: { name: "FaberOnline Desktop Hub", repo: "SutlabSol/FaberSuite" },
  halostats: { name: "halostats.cc Website & API", repo: "SutlabSol/FaberSuite" },
  faberce: { name: "FaberCE", repo: "SutlabSol/OpenCE-Faber" },
  openforge: { name: "OpenForge Studio", repo: "SutlabSol/OpenForge" },
  xbox: { name: "Original Xbox Mode", repo: "SutlabSol/FaberSuite" },
  spv3: { name: "Halo SPV3.4 Integration", repo: "SutlabSol/FaberSuite" },
  stubbs: { name: "Stubbs the Zombie", repo: "SutlabSol/FaberSuite" },
  faberh2: { name: "FaberH2 (Halo 2)", repo: "SutlabSol/FaberSuite" },
  faberh3: { name: "FaberH3 (Halo 3)", repo: "SutlabSol/FaberSuite" },
  faberodst: { name: "FaberODST (Halo 3: ODST)", repo: "SutlabSol/FaberSuite" },
  faberhr: { name: "FaberHR (Halo: Reach)", repo: "SutlabSol/FaberSuite" }
};

export const THIRD_PARTY_REDIRECTS = {
  opence: {
    name: "OpenCE",
    upstream_url: "https://github.com/OpenCommunityEdition/OpenCE/issues"
  },
  content_evolved: {
    name: "Content Evolved",
    upstream_url: "https://github.com/Watanoge/halo-content-evolved/issues"
  },
  chupathingy: {
    name: "Chupathingy CE",
    upstream_url: "https://github.com/ChupathingyCE/chupathingyce/issues"
  },
  mantlecs: {
    name: "Mantle CS",
    upstream_url: ""
  },
  custom: {
    name: "Custom EXE Shortcut",
    upstream_url: ""
  }
};

export const VALID_BUG_CATEGORIES = [
  "crash",
  "networking",
  "graphics",
  "audio",
  "input",
  "ui",
  "progression",
  "updater",
  "other"
];

export const VALID_BUG_SEVERITIES = ["low", "normal", "high", "blocker"];

export const VALID_BUG_STATUSES = [
  "open",
  "triaged",
  "in_progress",
  "fixed",
  "wontfix",
  "duplicate"
];

export function normalizeBugProduct(raw) {
  const s = String(raw || "").trim().toLowerCase().replace(/[^a-z0-9_]/g, "");
  if (s === "faberonline" || s === "hub" || s === "launcher" || s === "fabersuite") return "faberonline";
  if (s === "halostats" || s === "halostats_cc" || s === "web" || s === "website") return "halostats";
  if (s === "faberce" || s === "halo_ce" || s === "ce" || s === "halo") return "faberce";
  if (s === "openforge" || s === "forge_studio") return "openforge";
  if (s === "xbox" || s === "original_xbox" || s === "originalxbox") return "xbox";
  if (s === "spv3" || s === "spv34") return "spv3";
  if (s === "stubbs" || s === "confluence_stubbs") return "stubbs";
  if (s === "faberh2" || s === "halo2" || s === "h2") return "faberh2";
  if (s === "faberh3" || s === "halo3" || s === "h3") return "faberh3";
  if (s === "faberodst" || s === "halo3odst" || s === "odst") return "faberodst";
  if (s === "faberhr" || s === "haloreach" || s === "reach") return "faberhr";
  if (s === "opence") return "opence";
  if (s === "content_evolved" || s === "contentevolved") return "content_evolved";
  if (s === "chupathingy" || s === "chupathingyce") return "chupathingy";
  if (s === "mantlecs" || s === "mantle_cs") return "mantlecs";
  if (s === "custom" || s === "custom_exe") return "custom";
  return s;
}

export function redactLogSnippet(raw) {
  let s = String(raw || "");
  if (!s) return "";
  // Scrub Windows, macOS, and Linux home-directory usernames.
  s = s.replace(/([A-Za-z]:\\Users\\)[^\\/\r\n"']+/gi, "$1<USER>");
  s = s.replace(/(\/Users\/)[^/\r\n"']+/g, "$1<USER>");
  s = s.replace(/(\/home\/)[^/\r\n"']+/g, "$1<USER>");
  // Scrub auth headers, bearer tokens, session tokens, stats keys, and identity pairs.
  s = s.replace(/(Bearer\s+)[A-Za-z0-9._\-+/=]+/gi, "$1[REDACTED_TOKEN]");
  s = s.replace(/(X-Faber-(?:Sig|EdSig|Enroll|PubKey)\s*[:=]\s*)[^\s\r\n"']+/gi, "$1[REDACTED_TOKEN]");
  s = s.replace(/((?:stats_key|session_token|admin_key|password|token)\s*[:=]\s*["']?)[^\s\r\n"',&]+/gi, "$1[REDACTED_TOKEN]");
  s = s.replace(/\b(FBR-[A-Z0-9-]{4,}):[0-9A-Fa-f]{12,}\b/g, "$1:[REDACTED_TOKEN]");
  if (s.length > 4096) s = s.slice(s.length - 4096);
  return s;
}

const _initializedBugDbs = new WeakSet();

export async function ensureBugReportsSchema(db) {
  if (!db || _initializedBugDbs.has(db)) return;
  await db.batch([
    db.prepare(
      `CREATE TABLE IF NOT EXISTS bug_reports (
         bug_id TEXT PRIMARY KEY,
         reporter_id TEXT NOT NULL,
         reporter_name TEXT DEFAULT '',
         product TEXT NOT NULL,
         category TEXT NOT NULL,
         severity TEXT DEFAULT 'normal',
         title TEXT NOT NULL,
         description TEXT NOT NULL,
         repro_steps TEXT DEFAULT '',
         client_version TEXT DEFAULT '',
         platform_json TEXT DEFAULT '{}',
         log_excerpt TEXT DEFAULT '',
         source TEXT DEFAULT 'desktop',
         status TEXT DEFAULT 'open',
         admin_notes TEXT DEFAULT '',
         reviewer_user_id TEXT DEFAULT '',
         created_at INTEGER NOT NULL,
         updated_at INTEGER NOT NULL
       )`
    ),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_bug_reports_status ON bug_reports(status, created_at DESC)"),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_bug_reports_product ON bug_reports(product, status, created_at DESC)"),
    db.prepare("CREATE INDEX IF NOT EXISTS idx_bug_reports_reporter ON bug_reports(reporter_id, created_at DESC)")
  ]);
  _initializedBugDbs.add(db);
}
