CREATE TABLE IF NOT EXISTS match_history (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  match_id TEXT NOT NULL,
  player_id TEXT NOT NULL,
  game_id TEXT NOT NULL,
  mode TEXT NOT NULL,
  map_name TEXT NOT NULL,
  gametype TEXT NOT NULL,
  difficulty TEXT DEFAULT '',
  won INTEGER DEFAULT 0,
  score INTEGER DEFAULT 0,
  kills INTEGER DEFAULT 0,
  deaths INTEGER DEFAULT 0,
  assists INTEGER DEFAULT 0,
  headshots INTEGER DEFAULT 0,
  best_spree INTEGER DEFAULT 0,
  duration_sec INTEGER DEFAULT 0,
  sets_completed INTEGER DEFAULT 0,
  waves_completed INTEGER DEFAULT 0,
  skulls_mask INTEGER DEFAULT 0,
  par_met INTEGER DEFAULT 0,
  medals_json TEXT DEFAULT '{}',
  weapons_json TEXT DEFAULT '{}',
  players_json TEXT DEFAULT '[]',
  created_at TEXT NOT NULL,
  UNIQUE(match_id, player_id, game_id)
);
CREATE INDEX IF NOT EXISTS idx_match_history_player ON match_history(player_id, game_id, created_at DESC);

-- Canonical BlamLive XUID <-> FaberOnline player_id link table (auto-created by ticket.js/pgcr.js too)
CREATE TABLE IF NOT EXISTS blam_live_xuid_links (
  xuid_dec TEXT PRIMARY KEY,
  player_id TEXT NOT NULL,
  gamertag TEXT NOT NULL,
  updated_at TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_blam_live_xuid_player ON blam_live_xuid_links(player_id);

-- Cloudflare D1 Schema for https://halostats.cc (FaberCE)
CREATE TABLE IF NOT EXISTS spartan_profiles (
  player_id TEXT PRIMARY KEY,
  gamertag TEXT DEFAULT '',
  firefight_score INTEGER DEFAULT 0,
  campaign_score INTEGER DEFAULT 0,
  multiplayer_wins INTEGER DEFAULT 0,
  ranked_csr INTEGER DEFAULT 1200,
  total_kills INTEGER DEFAULT 0,
  achievement_score INTEGER DEFAULT 0,
  link_code TEXT DEFAULT '',
  link_code_expires_at INTEGER DEFAULT 0,
  ed25519_pubkey TEXT DEFAULT '',
  reset_epoch INTEGER DEFAULT 0,
  visibility TEXT DEFAULT 'public',
  payload_json TEXT NOT NULL,
  updated_at TEXT DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS user_accounts (
  user_id TEXT PRIMARY KEY,
  username TEXT UNIQUE NOT NULL,
  profile_name TEXT NOT NULL,
  password_hash TEXT NOT NULL,
  session_token TEXT DEFAULT '',
  is_admin INTEGER DEFAULT 0,
  created_at TEXT DEFAULT (datetime('now'))
);
-- Note: on an existing D1 database created before v2.17.0, run once:
-- ALTER TABLE user_accounts ADD COLUMN is_admin INTEGER DEFAULT 0;

CREATE TABLE IF NOT EXISTS user_linked_devices (
  device_id TEXT PRIMARY KEY,
  user_id TEXT NOT NULL,
  device_label TEXT DEFAULT '',
  linked_at TEXT DEFAULT (datetime('now')),
  FOREIGN KEY (user_id) REFERENCES user_accounts(user_id) ON DELETE CASCADE
);

CREATE TABLE IF NOT EXISTS user_sessions (
  token_hash TEXT PRIMARY KEY,
  user_id TEXT NOT NULL,
  label TEXT DEFAULT '',
  created_at INTEGER NOT NULL,
  last_used_at INTEGER NOT NULL,
  FOREIGN KEY (user_id) REFERENCES user_accounts(user_id) ON DELETE CASCADE
);

-- Limited-Time Seasonal & Admin-Controlled Events (synced 1:1 with faber_events.c)
CREATE TABLE IF NOT EXISTS limited_events (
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
);

INSERT OR IGNORE INTO limited_events
  (event_id, title, description, nameplate_id, emblem_id, start_utc, end_utc, override_mode, challenge_type, challenge_target)
VALUES
  ('winter_contingency', 'Winter Contingency', 'Complete 5 Firefight Sets during the Winter Contingency window (Dec 15 - Jan 10 UTC).', 56, -1, '12-15', '01-10', 'auto', 'ff_sets', 5),
  ('the_yappening', 'The Yappening', 'Score 250 Headshots across Campaign, Firefight, or MP during The Yappening (Apr 1 - Apr 14 UTC).', 57, -1, '04-01', '04-14', 'auto', 'headshots', 250),
  ('outbreak_night', 'Outbreak Night', 'Clear 10 Firefight Waves during Outbreak Night (Oct 15 - Nov 5 UTC).', 58, -1, '10-15', '11-05', 'auto', 'flood_waves', 10),
  ('anniversary_gold', 'Halo Anniversary Gold', 'Complete 10 Matches in any mode during Halo CE Anniversary Week (Nov 10 - Nov 25 UTC).', 59, -1, '11-10', '11-25', 'auto', 'matches', 10);

-- Built-In Social System: Presence, Friends, Global/Party/DM Chat, Invites
CREATE TABLE IF NOT EXISTS social_presence (
  player_id TEXT PRIMARY KEY,
  gamertag TEXT DEFAULT '',
  friend_code TEXT DEFAULT '',
  activity TEXT DEFAULT 'Online',
  presence_status TEXT DEFAULT 'online',
  join_address TEXT DEFAULT '',
  players_cur INTEGER DEFAULT 1,
  players_max INTEGER DEFAULT 1,
  country_idx INTEGER DEFAULT 0,
  clan_tag TEXT DEFAULT '',
  active_game TEXT DEFAULT 'faberce',
  game_detail TEXT DEFAULT '',
  emblem_json TEXT DEFAULT '{}',
  armor_json TEXT DEFAULT '{}',
  cosmetics_rev INTEGER DEFAULT 0,
  last_seen_ts INTEGER DEFAULT 0
);

CREATE TABLE IF NOT EXISTS social_friends (
  user_a TEXT NOT NULL,
  user_b TEXT NOT NULL,
  status TEXT DEFAULT 'pending',
  requester_id TEXT NOT NULL,
  created_at INTEGER DEFAULT 0,
  PRIMARY KEY (user_a, user_b)
);

CREATE TABLE IF NOT EXISTS social_messages (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  channel INTEGER DEFAULT 0,
  sender_id TEXT NOT NULL,
  sender_name TEXT DEFAULT '',
  target_id TEXT DEFAULT '',
  country_idx INTEGER DEFAULT 0,
  clan_tag TEXT DEFAULT '',
  room TEXT DEFAULT 'global',
  body TEXT NOT NULL,
  join_code TEXT DEFAULT '',
  ts INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS social_invites (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  from_id TEXT NOT NULL,
  from_name TEXT DEFAULT '',
  to_id TEXT NOT NULL,
  game_id TEXT DEFAULT 'faberce',
  map_mode TEXT DEFAULT '',
  join_address TEXT DEFAULT '',
  acked INTEGER DEFAULT 0,
  created_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_spartan_ff_score ON spartan_profiles(firefight_score DESC);
CREATE INDEX IF NOT EXISTS idx_spartan_camp_score ON spartan_profiles(campaign_score DESC);
CREATE INDEX IF NOT EXISTS idx_spartan_ranked_csr ON spartan_profiles(ranked_csr DESC);
CREATE INDEX IF NOT EXISTS idx_spartan_ach_score ON spartan_profiles(achievement_score DESC);
CREATE INDEX IF NOT EXISTS idx_spartan_link_code ON spartan_profiles(link_code);
CREATE INDEX IF NOT EXISTS idx_user_devices_user ON user_linked_devices(user_id);
CREATE INDEX IF NOT EXISTS idx_user_sessions_user ON user_sessions(user_id);
CREATE INDEX IF NOT EXISTS idx_social_presence_seen ON social_presence(last_seen_ts DESC);
CREATE INDEX IF NOT EXISTS idx_social_messages_ts ON social_messages(id DESC);
CREATE INDEX IF NOT EXISTS idx_social_invites_to ON social_invites(to_id, acked);

-- v2.18.0 / v2.19.0 Anti-Spoofing Key Enrollment (TOFU HMAC + Ed25519) & Peer Ranked Attestation
CREATE TABLE IF NOT EXISTS player_signing_keys (
  player_id TEXT PRIMARY KEY,
  secret_hex TEXT NOT NULL DEFAULT '',
  ed25519_pubkey TEXT DEFAULT '',
  first_seen_ts INTEGER DEFAULT 0,
  last_seen_ts INTEGER DEFAULT 0
);

CREATE TABLE IF NOT EXISTS ed25519_challenges (
  nonce TEXT PRIMARY KEY,
  expires_at INTEGER DEFAULT 0
);

CREATE TABLE IF NOT EXISTS match_attestations (
  match_id TEXT NOT NULL,
  player_id TEXT NOT NULL,
  map_name TEXT DEFAULT '',
  player_count INTEGER DEFAULT 0,
  won INTEGER DEFAULT 0,
  kills INTEGER DEFAULT 0,
  deaths INTEGER DEFAULT 0,
  score INTEGER DEFAULT 0,
  is_host INTEGER DEFAULT 0,
  created_at INTEGER DEFAULT 0,
  PRIMARY KEY (match_id, player_id)
);

CREATE INDEX IF NOT EXISTS idx_match_att_id ON match_attestations(match_id);

-- v2.27.0 FaberSuite Multi-Game Service Records & Phase 6 Cross-Game Gamerscore
CREATE TABLE IF NOT EXISTS game_profiles (
  player_id TEXT NOT NULL,
  game_id TEXT NOT NULL,
  stats_json TEXT NOT NULL DEFAULT '{}',
  gamerscore INTEGER DEFAULT 0,
  unlocked_json TEXT NOT NULL DEFAULT '{}',
  pinned_json TEXT NOT NULL DEFAULT '[]',
  updated_at TEXT DEFAULT (datetime('now')),
  PRIMARY KEY (player_id, game_id)
);

CREATE INDEX IF NOT EXISTS idx_game_profiles_game_gs ON game_profiles(game_id, gamerscore DESC);
CREATE INDEX IF NOT EXISTS idx_social_messages_room ON social_messages(channel, room, id DESC);

-- v2.31.0 Non-Expiring MCC-Style Seasons, Credits Ledger & Authoritative Unlocks
CREATE TABLE IF NOT EXISTS user_wallets (
  owner_id TEXT PRIMARY KEY,
  credits_balance INTEGER DEFAULT 0,
  lifetime_earned INTEGER DEFAULT 0,
  lifetime_spent INTEGER DEFAULT 0,
  chal_paid INTEGER DEFAULT 0,
  rank_paid INTEGER DEFAULT 0,
  gs_steps_paid INTEGER DEFAULT 0,
  matches_paid INTEGER DEFAULT 0,
  daily_match_day TEXT DEFAULT '',
  daily_match_count INTEGER DEFAULT 0,
  updated_at TEXT DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS credit_ledger (
  grant_key TEXT PRIMARY KEY,
  owner_id TEXT NOT NULL,
  delta_cr INTEGER NOT NULL,
  reason TEXT DEFAULT '',
  created_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS user_unlocks (
  owner_id TEXT NOT NULL,
  item_id TEXT NOT NULL,
  season_num INTEGER NOT NULL,
  cost_paid INTEGER DEFAULT 0,
  unlocked_at INTEGER NOT NULL,
  PRIMARY KEY (owner_id, item_id)
);

CREATE INDEX IF NOT EXISTS idx_credit_ledger_owner ON credit_ledger(owner_id, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_user_unlocks_owner ON user_unlocks(owner_id, season_num);

-- v2.32.0 Account-Linked Cross-PC Cloud Save Sync (FSV1 zlib archives, chunked)
CREATE TABLE IF NOT EXISTS cloud_saves (
  owner_id TEXT NOT NULL,
  scope TEXT NOT NULL,
  profile_name TEXT DEFAULT '',
  revision INTEGER DEFAULT 1,
  sha256 TEXT NOT NULL,
  raw_size INTEGER DEFAULT 0,
  comp_size INTEGER DEFAULT 0,
  chunk_count INTEGER DEFAULT 0,
  file_count INTEGER DEFAULT 0,
  device_id TEXT DEFAULT '',
  updated_at INTEGER NOT NULL,
  PRIMARY KEY (owner_id, scope)
);

CREATE TABLE IF NOT EXISTS cloud_save_chunks (
  owner_id TEXT NOT NULL,
  scope TEXT NOT NULL,
  chunk_index INTEGER NOT NULL,
  data_b64 TEXT NOT NULL,
  PRIMARY KEY (owner_id, scope, chunk_index)
);

CREATE INDEX IF NOT EXISTS idx_cloud_saves_owner ON cloud_saves(owner_id, updated_at DESC);

-- v2.34.0 SharedForge Community Asset Pack Catalog & Subscriptions (GitHub Releases <= 2 GB)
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
);

CREATE TABLE IF NOT EXISTS asset_pack_subscriptions (
  user_id TEXT NOT NULL,
  pack_id TEXT NOT NULL,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (user_id, pack_id)
);

CREATE INDEX IF NOT EXISTS idx_asset_packs_status ON asset_packs(status, subscriber_count DESC, updated_at DESC);
CREATE INDEX IF NOT EXISTS idx_asset_pack_subs_user ON asset_pack_subscriptions(user_id, created_at DESC);

-- v4.0.0 Unified Custom Games Browser, LFG Beacons, Fireteams, Challenges & F10 File Share
CREATE TABLE IF NOT EXISTS live_lobbies (
  lobby_id TEXT PRIMARY KEY,
  host_player_id TEXT NOT NULL,
  host_gamertag TEXT NOT NULL,
  edition TEXT DEFAULT 'faberce',
  title TEXT NOT NULL,
  map_name TEXT DEFAULT 'Blood Gulch',
  gametype TEXT DEFAULT 'CTF',
  players INTEGER DEFAULT 1,
  max_players INTEGER DEFAULT 16,
  region TEXT DEFAULT 'Global',
  required_packs_json TEXT DEFAULT '[]',
  connect_token TEXT DEFAULT '',
  is_private INTEGER DEFAULT 0,
  expires_at INTEGER NOT NULL,
  updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS lfg_beacons (
  beacon_id TEXT PRIMARY KEY,
  player_id TEXT NOT NULL,
  gamertag TEXT NOT NULL,
  edition TEXT DEFAULT 'faberce',
  message TEXT NOT NULL,
  slots_needed INTEGER DEFAULT 2,
  expires_at INTEGER NOT NULL,
  created_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS fireteam_parties (
  party_id TEXT PRIMARY KEY,
  leader_player_id TEXT NOT NULL,
  target_edition TEXT DEFAULT 'faberce',
  launch_nonce INTEGER DEFAULT 0,
  launch_ts INTEGER DEFAULT 0,
  join_token TEXT DEFAULT '',
  required_packs_json TEXT DEFAULT '[]',
  updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS fireteam_members (
  party_id TEXT NOT NULL,
  player_id TEXT NOT NULL,
  gamertag TEXT NOT NULL,
  nameplate INTEGER DEFAULT 0,
  emblem_fg INTEGER DEFAULT 0,
  emblem_bg INTEGER DEFAULT 0,
  ready INTEGER DEFAULT 0,
  updated_at INTEGER NOT NULL,
  PRIMARY KEY (party_id, player_id)
);

CREATE TABLE IF NOT EXISTS challenge_claims (
  owner_id TEXT NOT NULL,
  challenge_key TEXT NOT NULL,
  reward_cr INTEGER DEFAULT 0,
  claimed_at INTEGER NOT NULL,
  PRIMARY KEY (owner_id, challenge_key)
);

CREATE TABLE IF NOT EXISTS fileshare_items (
  item_id TEXT PRIMARY KEY,
  owner_id TEXT NOT NULL,
  gamertag TEXT NOT NULL,
  title TEXT NOT NULL,
  edition TEXT DEFAULT 'faberce',
  image_b64 TEXT NOT NULL,
  likes INTEGER DEFAULT 0,
  created_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS fileshare_likes (
  item_id TEXT NOT NULL,
  player_id TEXT NOT NULL,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (item_id, player_id)
);

CREATE INDEX IF NOT EXISTS idx_live_lobbies_exp ON live_lobbies(expires_at DESC, updated_at DESC);
CREATE INDEX IF NOT EXISTS idx_lfg_beacons_exp ON lfg_beacons(expires_at DESC, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_fileshare_created ON fileshare_items(created_at DESC);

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
);

CREATE TABLE IF NOT EXISTS overlay_theme_installs (
  user_id TEXT NOT NULL,
  theme_id TEXT NOT NULL,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (user_id, theme_id)
);

CREATE INDEX IF NOT EXISTS idx_overlay_themes_status ON overlay_themes(status, install_count DESC, updated_at DESC);

CREATE TABLE IF NOT EXISTS direct_messages (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  from_id TEXT NOT NULL,
  from_name TEXT NOT NULL,
  to_id TEXT NOT NULL,
  kind TEXT DEFAULT 'text',
  body TEXT DEFAULT '',
  audio_b64 TEXT DEFAULT '',
  duration_ms INTEGER DEFAULT 0,
  read_at INTEGER DEFAULT 0,
  created_at INTEGER NOT NULL,
  expires_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_direct_messages_to ON direct_messages(to_id, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_direct_messages_from ON direct_messages(from_id, created_at DESC);

CREATE TABLE IF NOT EXISTS social_blocks (
  owner_id TEXT NOT NULL,
  target_id TEXT NOT NULL,
  target_name TEXT DEFAULT '',
  muted_only INTEGER DEFAULT 0,
  mute_voice INTEGER DEFAULT 1,
  mute_chat INTEGER DEFAULT 1,
  blocked INTEGER DEFAULT 1,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (owner_id, target_id)
);

-- v5.12.0 Player Reports (immutable evidence snapshot) & Human-Reviewed Moderation Actions
CREATE TABLE IF NOT EXISTS player_reports (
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
);

CREATE INDEX IF NOT EXISTS idx_player_reports_status ON player_reports(status, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_player_reports_target ON player_reports(target_id, created_at DESC);

CREATE TABLE IF NOT EXISTS moderation_actions (
  action_id TEXT PRIMARY KEY,
  target_id TEXT NOT NULL,
  target_name TEXT DEFAULT '',
  action_type TEXT NOT NULL,
  reason TEXT DEFAULT '',
  expires_at INTEGER DEFAULT 0,
  issued_by TEXT NOT NULL,
  active INTEGER DEFAULT 1,
  created_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_mod_actions_target ON moderation_actions(target_id, active, expires_at);

CREATE TABLE IF NOT EXISTS recent_players (
  owner_id TEXT NOT NULL,
  peer_id TEXT NOT NULL,
  peer_name TEXT NOT NULL,
  game_id TEXT DEFAULT 'faberce',
  map_mode TEXT DEFAULT '',
  last_met_ts INTEGER NOT NULL,
  PRIMARY KEY (owner_id, peer_id)
);

-- v5.9.0 Multi-Game Hubs: Global Identity (shared Nameplate/Emblem/Service Tag)
-- and Per-Game Character Customization Loadouts (strictly isolated per title)
CREATE TABLE IF NOT EXISTS player_global_identity (
  player_id TEXT PRIMARY KEY,
  identity_json TEXT NOT NULL DEFAULT '{}',
  updated_at TEXT DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS game_armor_loadouts (
  player_id TEXT NOT NULL,
  game_id TEXT NOT NULL,
  armor_json TEXT NOT NULL DEFAULT '{}',
  updated_at TEXT DEFAULT (datetime('now')),
  PRIMARY KEY (player_id, game_id)
);

CREATE INDEX IF NOT EXISTS idx_game_armor_game ON game_armor_loadouts(game_id);

-- v5.16.0 First-Party Bug Report Tracker (OpenCE, Content Evolved, Chupathingy CE, MantleCS & Custom excluded)
CREATE TABLE IF NOT EXISTS bug_reports (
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
);

CREATE INDEX IF NOT EXISTS idx_bug_reports_status ON bug_reports(status, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_bug_reports_product ON bug_reports(product, status, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_bug_reports_reporter ON bug_reports(reporter_id, created_at DESC);

-- v5.21.0 FaberBlamLive Webhook Receivers (match finalization & PGCR upload audit)
CREATE TABLE IF NOT EXISTS blam_live_matches (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  title_key TEXT NOT NULL,
  game_id TEXT NOT NULL,
  session_id TEXT NOT NULL,
  updated_stats INTEGER DEFAULT 0,
  updated_ratings INTEGER DEFAULT 0,
  ratings_json TEXT DEFAULT '[]',
  created_at TEXT NOT NULL,
  UNIQUE(title_key, session_id)
);

CREATE INDEX IF NOT EXISTS idx_blam_live_matches_title ON blam_live_matches(title_key, created_at DESC);

CREATE TABLE IF NOT EXISTS blam_live_pgcrs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  title_key TEXT NOT NULL,
  game_id TEXT NOT NULL,
  sha256 TEXT NOT NULL,
  byte_length INTEGER DEFAULT 0,
  hopper_id INTEGER DEFAULT -1,
  player_count INTEGER DEFAULT 0,
  created_at TEXT NOT NULL,
  UNIQUE(title_key, sha256)
);

CREATE INDEX IF NOT EXISTS idx_blam_live_pgcrs_title ON blam_live_pgcrs(title_key, created_at DESC);

-- v5.23.0 FaberTheater Hardened Data-Only Online Clip & Replay Sharing
-- Strictly stores metadata, telemetry (.ftheater), path-scrubbed edits (.ftproj),
-- thumbnails, and optional R2-backed .mp4 clips (NO native binary films or retail maps).
CREATE TABLE IF NOT EXISTS shared_clips (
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
);
CREATE INDEX IF NOT EXISTS idx_shared_clips_game ON shared_clips(hidden, visibility, game_id, created_at DESC);
CREATE INDEX IF NOT EXISTS idx_shared_clips_likes ON shared_clips(hidden, visibility, like_count DESC);
CREATE INDEX IF NOT EXISTS idx_shared_clips_author ON shared_clips(author_id, created_at DESC);

CREATE TABLE IF NOT EXISTS shared_clip_likes (
  clip_id TEXT NOT NULL,
  voter_id TEXT NOT NULL,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (clip_id, voter_id)
);

CREATE TABLE IF NOT EXISTS shared_clip_views (
  clip_id TEXT NOT NULL,
  viewer_key TEXT NOT NULL,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (clip_id, viewer_key)
);

CREATE TABLE IF NOT EXISTS shared_clip_blobs (
  clip_id TEXT NOT NULL,
  kind TEXT NOT NULL,
  mime TEXT NOT NULL,
  data_b64 TEXT NOT NULL,
  byte_length INTEGER NOT NULL,
  created_at INTEGER NOT NULL,
  PRIMARY KEY (clip_id, kind)
);

-- Per-game live world population map (coarse 1.5 deg grid, zero IP storage, 180s TTL)
CREATE TABLE IF NOT EXISTS population_pings (
  session_key TEXT NOT NULL,
  game_id TEXT NOT NULL,
  lat_bucket REAL NOT NULL,
  lon_bucket REAL NOT NULL,
  last_seen_ts INTEGER NOT NULL,
  PRIMARY KEY (session_key, game_id)
);
CREATE INDEX IF NOT EXISTS idx_pop_game_seen ON population_pings(game_id, last_seen_ts);
