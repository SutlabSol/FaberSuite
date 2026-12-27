/**
 * Standalone Node.js ESM test suite for HaloStats.cc (FaberCE v2.19.0)
 * Exercises security.js, /api/stats, /api/social, and 96-challenge deck rotation
 * against an in-memory SQLite-style D1 mock DB (plus pure-memory mode).
 */

import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const WEB_ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../web/faberlive");
const secUrl = pathToFileURL(path.join(WEB_ROOT, "functions/_lib/security.js")).href;
const statsUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/stats.js")).href;
const socialUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/social.js")).href;
const seasonsUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/seasons.js")).href;
const challengesUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/challenges.js")).href;
const catalogUrl = pathToFileURL(path.join(WEB_ROOT, "functions/_lib/seasons_catalog.js")).href;
const manifestUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/lite-manifest.js")).href;
const partyUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/party.js")).href;
const themesUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/themes.js")).href;
const lobbiesUrl = pathToFileURL(path.join(WEB_ROOT, "functions/api/lobbies.js")).href;

const security = await import(secUrl);
const statsApi = await import(statsUrl);
const socialApi = await import(socialUrl);
const seasonsApi = await import(seasonsUrl);
const challengesApi = await import(challengesUrl);
const seasonsCatalog = await import(catalogUrl);
const manifestApi = await import(manifestUrl);
const partyApi = await import(partyUrl);
const themesApi = await import(themesUrl);
const lobbiesApi = await import(lobbiesUrl);

// Minimal in-memory D1 mock supporting spartan_profiles, user_accounts, user_linked_devices,
// player_signing_keys, match_attestations, social_presence, social_friends, social_messages, social_invites.
function createMockD1() {
  const tables = {
    spartan_profiles: new Map(),
    user_accounts: new Map(),
    user_linked_devices: new Map(),
    user_sessions: new Map(),
    player_signing_keys: new Map(),
    ed25519_challenges: new Map(),
    match_attestations: new Map(),
    social_presence: new Map(),
    social_friends: new Map(),
    social_messages: [],
    social_invites: [],
    user_wallets: new Map(),
    credit_ledger: new Map(),
    user_unlocks: [],
    challenge_claims: [],
    game_profiles: []
  };

  function makeStmt(sql, bound = []) {
    const s = sql.replace(/\s+/g, " ").trim();
    const bindFn = (...args) => makeStmt(sql, args);

    async function run() {
      if (s.startsWith("CREATE TABLE") || s.startsWith("CREATE INDEX") || s.startsWith("ALTER TABLE")) {
        return { success: true };
      }
      if (s.startsWith("INSERT OR REPLACE INTO ed25519_challenges")) {
        tables.ed25519_challenges.set(bound[0], { nonce: bound[0], expires_at: bound[1] });
        return { success: true };
      }
      if (s.startsWith("DELETE FROM ed25519_challenges")) {
        tables.ed25519_challenges.delete(bound[0]);
        return { success: true };
      }
      if (s.startsWith("INSERT INTO player_signing_keys")) {
        if (bound.length >= 5) {
          tables.player_signing_keys.set(bound[0], {
            player_id: bound[0],
            secret_hex: bound[1],
            ed25519_pubkey: bound[2],
            first_seen_ts: bound[3],
            last_seen_ts: bound[4]
          });
        } else {
          tables.player_signing_keys.set(bound[0], {
            player_id: bound[0],
            secret_hex: bound[1],
            ed25519_pubkey: "",
            first_seen_ts: bound[2],
            last_seen_ts: bound[3]
          });
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE player_signing_keys SET last_seen_ts")) {
        if (bound.length >= 3) {
          const r = tables.player_signing_keys.get(bound[2]);
          if (r) {
            r.last_seen_ts = bound[0];
            if (!r.ed25519_pubkey && bound[1]) r.ed25519_pubkey = bound[1];
          }
        } else {
          const r = tables.player_signing_keys.get(bound[1]);
          if (r) r.last_seen_ts = bound[0];
        }
        return { success: true };
      }
      if (s.startsWith("DELETE FROM player_signing_keys")) {
        tables.player_signing_keys.delete(bound[0]);
        return { success: true };
      }
      if (s.startsWith("INSERT OR REPLACE INTO user_sessions") || s.startsWith("INSERT OR IGNORE INTO user_sessions")) {
        if (!s.includes("IGNORE") || !tables.user_sessions.has(bound[0])) {
          tables.user_sessions.set(bound[0], {
            token_hash: bound[0],
            user_id: bound[1],
            label: bound[2],
            created_at: bound[3],
            last_used_at: bound[4]
          });
        }
        return { success: true };
      }
      if (s.startsWith("DELETE FROM user_sessions WHERE user_id = ?1 AND token_hash NOT IN")) {
        const uid = bound[0];
        const mine = Array.from(tables.user_sessions.values())
          .filter((r) => r.user_id === uid)
          .sort((a, b) => (b.last_used_at - a.last_used_at) || (b.created_at - a.created_at));
        for (const extra of mine.slice(16)) {
          tables.user_sessions.delete(extra.token_hash);
        }
        return { success: true };
      }
      if (s.startsWith("DELETE FROM user_sessions WHERE token_hash = ?1")) {
        tables.user_sessions.delete(bound[0]);
        return { success: true };
      }
      if (s.startsWith("DELETE FROM user_sessions WHERE user_id = ?1")) {
        for (const [k, r] of Array.from(tables.user_sessions.entries())) {
          if (r.user_id === bound[0]) tables.user_sessions.delete(k);
        }
        return { success: true };
      }
      if (s.startsWith("INSERT INTO user_accounts")) {
        tables.user_accounts.set(bound[0], {
          user_id: bound[0],
          username: bound[1],
          profile_name: bound[2],
          password_hash: bound[3],
          session_token: bound[4],
          is_admin: 0,
          created_at: bound[5]
        });
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET password_hash = ?1, session_token = ''")) {
        const r = tables.user_accounts.get(bound[1]);
        if (r) {
          r.password_hash = bound[0];
          r.session_token = "";
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET password_hash = ?1 WHERE")) {
        const r = tables.user_accounts.get(bound[1]);
        if (r) r.password_hash = bound[0];
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET session_token = '' WHERE session_token = ?1")) {
        for (const r of tables.user_accounts.values()) {
          if (r.session_token === bound[0]) r.session_token = "";
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET session_token = '' WHERE user_id = ?1")) {
        const r = tables.user_accounts.get(bound[0]);
        if (r) r.session_token = "";
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET session_token = ?1, password_hash = ?2")) {
        const r = tables.user_accounts.get(bound[2]);
        if (r) {
          r.session_token = bound[0];
          r.password_hash = bound[1];
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET session_token = ?1 WHERE")) {
        const r = tables.user_accounts.get(bound[1]);
        if (r) r.session_token = bound[0];
        return { success: true };
      }
      if (s.startsWith("UPDATE user_accounts SET profile_name")) {
        const r = tables.user_accounts.get(bound[1]);
        if (r) r.profile_name = bound[0];
        return { success: true };
      }
      if (s.startsWith("INSERT INTO user_linked_devices")) {
        tables.user_linked_devices.set(String(bound[0]).toUpperCase(), {
          device_id: String(bound[0]).toUpperCase(),
          user_id: bound[1],
          device_label: bound[2],
          linked_at: new Date().toISOString()
        });
        return { success: true };
      }
      if (s.startsWith("DELETE FROM user_linked_devices WHERE upper(device_id)")) {
        tables.user_linked_devices.delete(String(bound[0]).toUpperCase());
        return { success: true };
      }
      if (s.startsWith("INSERT INTO spartan_profiles")) {
        const pid = String(bound[0]).toUpperCase();
        const prev = tables.spartan_profiles.get(pid);
        const ep = Math.max(prev ? Number(prev.reset_epoch || 0) : 0, Number(bound[8] || 0));
        const resetBump = prev && Number(bound[8] || 0) > Number(prev.reset_epoch || 0);
        tables.spartan_profiles.set(pid, {
          player_id: pid,
          gamertag: bound[1] || (prev ? prev.gamertag : ""),
          firefight_score: resetBump ? (bound[2] || 0) : Math.max(prev ? prev.firefight_score : 0, bound[2] || 0),
          total_kills: resetBump ? (bound[3] || 0) : Math.max(prev ? prev.total_kills : 0, bound[3] || 0),
          achievement_score: Math.max(prev ? prev.achievement_score : 0, bound[4] || 0),
          link_code: bound[5] || (prev ? prev.link_code : ""),
          link_code_expires_at: bound[6] > 0 ? bound[6] : (prev ? prev.link_code_expires_at : 0),
          ed25519_pubkey: bound[7] || (prev ? (prev.ed25519_pubkey || "") : ""),
          reset_epoch: ep,
          visibility: (prev && prev.visibility) ? prev.visibility : (bound[9] || "public"),
          payload_json: bound[10],
          updated_at: new Date().toISOString()
        });
        return { success: true };
      }
      if (s.startsWith("UPDATE spartan_profiles SET link_code = ''")) {
        const r = tables.spartan_profiles.get(String(bound[0]).toUpperCase());
        if (r) {
          r.link_code = "";
          r.link_code_expires_at = 0;
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE spartan_profiles SET firefight_score = ?1")) {
        const r = tables.spartan_profiles.get(String(bound[5]).toUpperCase());
        if (r) {
          r.firefight_score = bound[0];
          r.total_kills = bound[1];
          r.achievement_score = bound[2];
          r.reset_epoch = bound[3];
          r.payload_json = bound[4];
          r.updated_at = new Date().toISOString();
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE spartan_profiles SET visibility = ?1")) {
        const r = tables.spartan_profiles.get(String(bound[2]).toUpperCase());
        if (r) {
          r.visibility = bound[0];
          r.payload_json = bound[1];
          r.updated_at = new Date().toISOString();
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE spartan_profiles SET payload_json = ?1")) {
        const r = tables.spartan_profiles.get(String(bound[2]).toUpperCase());
        if (r) {
          r.payload_json = bound[0];
          r.updated_at = bound[1];
        }
        return { success: true };
      }
      if (s.startsWith("DELETE FROM spartan_profiles")) {
        tables.spartan_profiles.delete(String(bound[0]).toUpperCase());
        return { success: true };
      }
      if (s.startsWith("DELETE FROM social_presence")) {
        tables.social_presence.delete(String(bound[0]).toUpperCase());
        return { success: true };
      }
      if (s.startsWith("INSERT INTO match_attestations")) {
        const key = `${bound[0]}|${bound[1]}`;
        tables.match_attestations.set(key, {
          match_id: bound[0],
          player_id: bound[1],
          map_name: bound[2],
          player_count: bound[3],
          won: bound[4],
          kills: bound[5],
          deaths: bound[6],
          score: bound[7],
          is_host: bound[8],
          created_at: bound[9]
        });
        return { success: true };
      }
      if (s.startsWith("INSERT INTO social_presence")) {
        if (bound.length >= 17) {
          tables.social_presence.set(String(bound[0]).toUpperCase(), {
            player_id: String(bound[0]).toUpperCase(),
            gamertag: bound[1],
            friend_code: bound[2],
            activity: bound[3],
            presence_status: bound[4] || "online",
            join_address: bound[5],
            players_cur: bound[6],
            players_max: bound[7],
            country_idx: bound[8],
            clan_tag: bound[9],
            motto: bound[10] || "",
            active_game: bound[11],
            game_detail: bound[12],
            emblem_json: bound[13],
            armor_json: bound[14],
            cosmetics_rev: bound[15] || 0,
            last_seen_ts: bound[16]
          });
        } else if (bound.length >= 16) {
          tables.social_presence.set(String(bound[0]).toUpperCase(), {
            player_id: String(bound[0]).toUpperCase(),
            gamertag: bound[1],
            friend_code: bound[2],
            activity: bound[3],
            presence_status: bound[4] || "online",
            join_address: bound[5],
            players_cur: bound[6],
            players_max: bound[7],
            country_idx: bound[8],
            clan_tag: bound[9],
            active_game: bound[10],
            game_detail: bound[11],
            emblem_json: bound[12],
            armor_json: bound[13],
            cosmetics_rev: bound[14] || 0,
            last_seen_ts: bound[15]
          });
        } else {
          tables.social_presence.set(String(bound[0]).toUpperCase(), {
            player_id: String(bound[0]).toUpperCase(),
            gamertag: bound[1],
            friend_code: bound[2],
            activity: "Offline",
            presence_status: "offline",
            join_address: "",
            players_cur: 1,
            players_max: 1,
            country_idx: bound[3] || 0,
            clan_tag: bound[4] || "",
            active_game: "",
            game_detail: "",
            emblem_json: bound[5] || "{}",
            armor_json: bound[6] || "{}",
            cosmetics_rev: bound[7] || 0,
            last_seen_ts: 0
          });
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE social_presence SET emblem_json")) {
        const r = tables.social_presence.get(String(bound[5]).toUpperCase());
        if (r) {
          r.emblem_json = bound[0];
          r.armor_json = bound[1];
          r.clan_tag = bound[2];
          r.country_idx = bound[3];
          r.cosmetics_rev = bound[4];
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE social_presence SET gamertag")) {
        const r = tables.social_presence.get(String(bound[1]).toUpperCase());
        if (r) r.gamertag = bound[0];
        return { success: true };
      }
      if (s.startsWith("INSERT INTO social_messages")) {
        tables.social_messages.push({
          id: tables.social_messages.length + 1,
          channel: bound[0],
          room: bound[1],
          sender_id: bound[2],
          sender_name: bound[3],
          target_id: bound[4],
          country_idx: bound[5],
          clan_tag: bound[6],
          body: bound[7],
          join_code: bound[8],
          ts: bound[9]
        });
        return { success: true };
      }
      if (s.startsWith("INSERT INTO social_friends")) {
        const k = `${bound[0]}|${bound[1]}`;
        const prev = tables.social_friends.get(k);
        tables.social_friends.set(k, {
          user_a: bound[0],
          user_b: bound[1],
          status: prev && prev.status === "accepted" ? "accepted" : "pending",
          requester_id: bound[2],
          created_at: bound[3]
        });
        return { success: true };
      }
      if (s.startsWith("UPDATE social_friends SET status = 'accepted'")) {
        const r = tables.social_friends.get(`${bound[0]}|${bound[1]}`);
        if (r) r.status = "accepted";
        return { success: true };
      }
      if (s.startsWith("DELETE FROM social_friends WHERE user_a = ?1 OR user_b = ?1")) {
        const pid = String(bound[0]).toUpperCase();
        for (const [k, v] of tables.social_friends.entries()) {
          if (v.user_a === pid || v.user_b === pid) tables.social_friends.delete(k);
        }
        return { success: true };
      }
      if (s.startsWith("DELETE FROM social_friends")) {
        tables.social_friends.delete(`${bound[0]}|${bound[1]}`);
        return { success: true };
      }
      if (s.startsWith("INSERT INTO social_invites")) {
        if (bound.length >= 7) {
          tables.social_invites.push({
            id: tables.social_invites.length + 1,
            from_id: bound[0],
            from_name: bound[1],
            to_id: bound[2],
            game_id: bound[3],
            map_mode: bound[4],
            join_address: bound[5],
            acked: 0,
            created_at: bound[6]
          });
        } else {
          tables.social_invites.push({
            id: tables.social_invites.length + 1,
            from_id: bound[0],
            from_name: bound[1],
            to_id: bound[2],
            game_id: "faberce",
            map_mode: bound[3],
            join_address: bound[4],
            acked: 0,
            created_at: bound[5]
          });
        }
        return { success: true };
      }
      if (s.startsWith("UPDATE social_invites SET acked = 1")) {
        const iv = tables.social_invites.find((x) => x.id === bound[0] && x.to_id === bound[1]);
        if (iv) iv.acked = 1;
        return { success: true };
      }
      if (s.startsWith("INSERT OR IGNORE INTO user_wallets")) {
        if (!tables.user_wallets.has(bound[0])) {
          tables.user_wallets.set(bound[0], {
            owner_id: bound[0],
            credits_balance: 0,
            lifetime_earned: 0,
            lifetime_spent: 0,
            chal_paid: 0,
            rank_paid: 0,
            gs_steps_paid: 0,
            matches_paid: 0,
            daily_match_day: 0,
            daily_match_count: 0
          });
        }
        return { success: true };
      }
      if (s.startsWith("INSERT OR IGNORE INTO credit_ledger")) {
        if (tables.credit_ledger.has(bound[0])) {
          return { success: true, meta: { changes: 0 } };
        }
        tables.credit_ledger.set(bound[0], {
          grant_key: bound[0],
          owner_id: bound[1],
          delta_cr: bound[2],
          reason: bound[3],
          created_at: bound[4]
        });
        return { success: true, meta: { changes: 1 } };
      }
      if (s.includes("UPDATE user_wallets SET credits_balance = credits_balance + ?1")) {
        const w = tables.user_wallets.get(bound[1]);
        if (w) {
          w.credits_balance += Number(bound[0]);
          w.lifetime_earned += Number(bound[0]);
        }
        return { success: true };
      }
      if (s.includes("UPDATE user_wallets SET credits_balance = credits_balance - ?1")) {
        const w = tables.user_wallets.get(bound[1]);
        const cost = Number(bound[0]);
        if (w && w.credits_balance >= cost) {
          w.credits_balance -= cost;
          w.lifetime_spent += cost;
          return { success: true, meta: { changes: 1 } };
        }
        return { success: true, meta: { changes: 0 } };
      }
      if (s.includes("UPDATE user_wallets SET credits_balance = MAX(0, credits_balance + ?1)")) {
        const w = tables.user_wallets.get(bound[2]);
        if (w) {
          w.credits_balance = Math.max(0, w.credits_balance + Number(bound[0]));
          w.lifetime_spent += Number(bound[1]);
        }
        return { success: true };
      }
      if (s.includes("UPDATE user_wallets SET chal_paid = ?1")) {
        const w = tables.user_wallets.get(bound[6]);
        if (w) {
          w.chal_paid = Number(bound[0]);
          w.rank_paid = Number(bound[1]);
          w.gs_steps_paid = Number(bound[2]);
          w.matches_paid = Number(bound[3]);
          w.daily_match_day = Number(bound[4]);
          w.daily_match_count = Number(bound[5]);
        }
        return { success: true };
      }
      if (s.startsWith("INSERT OR IGNORE INTO user_unlocks")) {
        const exists = tables.user_unlocks.some((u) => u.owner_id === bound[0] && u.item_id === bound[1]);
        if (!exists) {
          tables.user_unlocks.push({
            owner_id: bound[0],
            item_id: bound[1],
            season_num: Number(bound[2]),
            cost_paid: Number(bound[3]),
            unlocked_at: Number(bound[4])
          });
        }
        return { success: true };
      }
      if (s.startsWith("INSERT INTO challenge_claims")) {
        const exists = tables.challenge_claims.some((c) => c.owner_id === bound[0] && c.challenge_key === bound[1]);
        if (!exists) {
          tables.challenge_claims.push({
            owner_id: bound[0],
            challenge_key: bound[1],
            reward_cr: Number(bound[2]),
            claimed_at: Number(bound[3])
          });
          return { success: true, meta: { changes: 1 } };
        }
        return { success: true, meta: { changes: 0 } };
      }
      if (s.startsWith("INSERT INTO user_wallets (owner_id, credits_balance, lifetime_earned, lifetime_spent)")) {
        const w = tables.user_wallets.get(bound[0]);
        if (w) {
          w.credits_balance += Number(bound[1]);
          w.lifetime_earned += Number(bound[1]);
        } else {
          tables.user_wallets.set(bound[0], {
            owner_id: bound[0],
            credits_balance: Number(bound[1]),
            lifetime_earned: Number(bound[1]),
            lifetime_spent: 0,
            chal_paid: 0,
            rank_paid: 0,
            gs_steps_paid: 0,
            matches_paid: 0,
            daily_match_day: "",
            daily_match_count: 0
          });
        }
        return { success: true };
      }
      return { success: true };
    }

    async function first() {
      if (s.includes("FROM ed25519_challenges WHERE nonce = ?1")) {
        return tables.ed25519_challenges.get(bound[0]) || null;
      }
      if (s.includes("FROM player_signing_keys WHERE player_id")) {
        return tables.player_signing_keys.get(bound[0]) || null;
      }
      if (s.includes("FROM player_signing_keys WHERE lower(ed25519_pubkey) = ?1")) {
        const want = String(bound[0] || "").toLowerCase();
        for (const row of tables.player_signing_keys.values()) {
          if (String(row.ed25519_pubkey || "").toLowerCase() === want) return { ...row };
        }
        return null;
      }
      if (s.includes("FROM spartan_profiles WHERE lower(ed25519_pubkey) = ?1")) {
        const want = String(bound[0] || "").toLowerCase();
        for (const row of tables.spartan_profiles.values()) {
          if (String(row.ed25519_pubkey || "").toLowerCase() === want) return { ...row };
        }
        return null;
      }
      if (s.includes("FROM user_accounts WHERE lower(username)")) {
        for (const u of tables.user_accounts.values()) {
          if (u.username.toLowerCase() === String(bound[0]).toLowerCase()) return { ...u };
        }
        return null;
      }
      if (s.includes("FROM user_sessions s JOIN user_accounts u")) {
        const sess = tables.user_sessions.get(bound[0]);
        if (!sess) return null;
        const u = tables.user_accounts.get(sess.user_id);
        return u ? { ...u } : null;
      }
      if (s.includes("FROM user_accounts WHERE session_token")) {
        for (const u of tables.user_accounts.values()) {
          if (u.session_token && u.session_token === bound[0]) return { ...u };
        }
        return null;
      }
      if (s.includes("JOIN user_linked_devices")) {
        const d = tables.user_linked_devices.get(String(bound[0]).toUpperCase());
        if (!d) return null;
        const u = tables.user_accounts.get(d.user_id);
        return u ? { ...u } : null;
      }
      if (s.includes("FROM spartan_profiles WHERE link_code = ?1")) {
        for (const p of tables.spartan_profiles.values()) {
          if (p.link_code === bound[0] && p.link_code_expires_at > bound[1]) return { ...p };
        }
        return null;
      }
      if (s.includes("FROM spartan_profiles WHERE player_id = ?1")) {
        return tables.spartan_profiles.get(String(bound[0]).toUpperCase()) || null;
      }
      if (s.includes("FROM spartan_profiles WHERE upper(player_id) = ?1")) {
        for (const p of tables.spartan_profiles.values()) {
          if (p.player_id.toUpperCase() === bound[0] || String(p.gamertag || "").toLowerCase() === bound[1]) {
            return { ...p };
          }
        }
        return null;
      }
      if (s.includes("COUNT(*) AS cnt FROM social_presence")) {
        let cnt = 0;
        for (const p of tables.social_presence.values()) {
          if (p.last_seen_ts >= bound[0] && String(p.presence_status || "online") !== "offline") cnt++;
        }
        return { cnt };
      }
      if (s.includes("FROM social_presence WHERE player_id = ?1")) {
        return tables.social_presence.get(String(bound[0]).toUpperCase()) || null;
      }
      if (s.includes("SELECT emblem_json FROM social_presence WHERE player_id = ?1")) {
        return tables.social_presence.get(String(bound[0]).toUpperCase()) || null;
      }
      if (s.includes("FROM social_presence WHERE upper(player_id) = ?1")) {
        for (const p of tables.social_presence.values()) {
          if (
            p.player_id.toUpperCase() === bound[0] ||
            String(p.friend_code || "").toUpperCase() === bound[0] ||
            String(p.gamertag || "").toLowerCase() === bound[1]
          ) {
            return { ...p };
          }
        }
        return null;
      }
      if (s.includes("FROM social_friends WHERE user_a = ?1 AND user_b = ?2")) {
        return tables.social_friends.get(`${bound[0]}|${bound[1]}`) || null;
      }
      if (s.includes("SELECT user_id FROM user_linked_devices WHERE device_id = ?1")) {
        return tables.user_linked_devices.get(String(bound[0]).toUpperCase()) || null;
      }
      if (s.includes("FROM user_wallets WHERE owner_id = ?1")) {
        return tables.user_wallets.get(bound[0]) || null;
      }
      if (s.includes("FROM user_unlocks WHERE owner_id = ?1 AND item_id = ?2")) {
        return tables.user_unlocks.find((u) => u.owner_id === bound[0] && u.item_id === bound[1]) || null;
      }
      if (s.includes("FROM credit_ledger WHERE grant_key = ?1")) {
        return tables.credit_ledger.get(bound[0]) || null;
      }
      if (s.includes("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1")) {
        return tables.spartan_profiles.get(String(bound[0]).toUpperCase()) || null;
      }
      return null;
    }

    async function all() {
      if (s.includes("FROM user_linked_devices WHERE user_id = ?1")) {
        return {
          results: Array.from(tables.user_linked_devices.values()).filter((d) => d.user_id === bound[0])
        };
      }
      if (s.includes("FROM user_accounts") && !s.includes("WHERE")) {
        return { results: Array.from(tables.user_accounts.values()) };
      }
      if (s.includes("FROM user_linked_devices") && !s.includes("WHERE")) {
        return { results: Array.from(tables.user_linked_devices.values()) };
      }
      if (s.includes("FROM spartan_profiles ORDER BY")) {
        return {
          results: Array.from(tables.spartan_profiles.values())
            .sort((a, b) => b.firefight_score - a.firefight_score)
        };
      }
      if (s.includes("FROM match_attestations WHERE match_id = ?1")) {
        const res = [];
        for (const a of tables.match_attestations.values()) {
          if (a.match_id === bound[0] && a.map_name === bound[1]) res.push({ player_id: a.player_id });
        }
        return { results: res };
      }
      if (s.includes("FROM social_presence WHERE last_seen_ts >=")) {
        const res = [];
        for (const p of tables.social_presence.values()) {
          if (p.last_seen_ts >= bound[0] && String(p.presence_status || "online") !== "offline") res.push({ ...p });
        }
        res.sort((a, b) => {
          const ao = String(a.presence_status || "online") === "online" ? 0 : 1;
          const bo = String(b.presence_status || "online") === "online" ? 0 : 1;
          if (ao !== bo) return ao - bo;
          return Number(b.last_seen_ts || 0) - Number(a.last_seen_ts || 0);
        });
        return { results: res.slice(0, 48) };
      }
      if (s.includes("FROM social_presence ORDER BY")) {
        return { results: Array.from(tables.social_presence.values()) };
      }
      if (s.includes("FROM social_friends WHERE user_a = ?1 OR user_b = ?1")) {
        return {
          results: Array.from(tables.social_friends.values()).filter(
            (r) => r.user_a === bound[0] || r.user_b === bound[0]
          )
        };
      }
      if (s.includes("FROM social_messages")) {
        const pid = bound.length >= 3 ? bound[2] : "";
        const clan = bound.length >= 4 ? String(bound[3] || "").toUpperCase() : "";
        const reqRoom = bound.length >= 5 ? String(bound[4] || "all") : (bound.length === 2 ? String(bound[1] || "all") : "all");
        const since = bound[0] || 0;
        const matched = tables.social_messages.filter((m) =>
          m.id > since && (
            m.channel === 0 ||
            (pid && m.channel === 2 && (m.sender_id === pid || m.target_id === pid)) ||
            (clan && m.channel === 3 && String(m.clan_tag || "").toUpperCase() === clan) ||
            (pid && m.channel === 4) ||
            (m.channel === 5 && (reqRoom === "all" || String(m.room || "global") === reqRoom))
          )
        );
        return { results: [...matched].reverse().slice(0, 96) };
      }
      if (s.includes("FROM social_invites")) {
        return {
          results: tables.social_invites.filter((iv) => iv.to_id === bound[0] && iv.acked === 0)
        };
      }
      if (s.includes("SELECT device_id FROM user_linked_devices WHERE user_id = ?1")) {
        return {
          results: Array.from(tables.user_linked_devices.values())
            .filter((d) => d.user_id === bound[0])
            .map((d) => ({ device_id: d.device_id }))
        };
      }
      if (s.includes("FROM game_profiles WHERE player_id = ?1")) {
        return {
          results: tables.game_profiles.filter((g) => g.player_id === bound[0])
        };
      }
      if (s.includes("FROM user_unlocks WHERE owner_id = ?1")) {
        return {
          results: tables.user_unlocks.filter((u) => u.owner_id === bound[0])
        };
      }
      if (s.includes("FROM credit_ledger WHERE owner_id = ?1")) {
        return {
          results: Array.from(tables.credit_ledger.values())
            .filter((r) => r.owner_id === bound[0])
            .sort((a, b) => b.created_at - a.created_at)
            .slice(0, 20)
        };
      }
      if (s.includes("FROM challenge_claims WHERE owner_id = ?1")) {
        return {
          results: tables.challenge_claims.filter((c) => c.owner_id === bound[0])
        };
      }
      return { results: [] };
    }

    return { bind: bindFn, run, first, all };
  }

  return {
    tables,
    prepare: (sql) => makeStmt(sql),
    batch: async (stmts) => {
      const out = [];
      for (const st of stmts) out.push(await st.run());
      return out;
    }
  };
}

async function makeSignedRequest(apiPath, bodyObj, playerId, statsKey, enrollOverride, tsOverride) {
  const rawBody = JSON.stringify(bodyObj);
  const ts = tsOverride !== undefined ? tsOverride : security.nowSec();
  const wireSecret = await security.sha256Hex(`faber_auth_v1:${statsKey}`);
  const bodyHash = await security.sha256Hex(rawBody);
  const canonical = `POST\n${apiPath}\n${ts}\n${playerId}\n${bodyHash}`;
  const sig = await security.hmacSha256Hex(enrollOverride || wireSecret, canonical);
  const headers = new Headers({
    "Content-Type": "application/json",
    "X-Faber-Player": playerId,
    "X-Faber-Ts": String(ts),
    "X-Faber-Enroll": enrollOverride || wireSecret,
    "X-Faber-Sig": sig
  });
  return { rawBody, wireSecret, headers };
}

async function makeSignedGetRequest(apiPath, playerId, statsKey, enrollOverride, tsOverride) {
  const ts = tsOverride !== undefined ? tsOverride : security.nowSec();
  const wireSecret = await security.sha256Hex(`faber_auth_v1:${statsKey}`);
  const bodyHash = await security.sha256Hex("");
  const canonical = `GET\n${apiPath}\n${ts}\n${playerId}\n${bodyHash}`;
  const sig = await security.hmacSha256Hex(enrollOverride || wireSecret, canonical);
  const headers = new Headers({
    "X-Faber-Player": playerId,
    "X-Faber-Ts": String(ts),
    "X-Faber-Enroll": enrollOverride || wireSecret,
    "X-Faber-Sig": sig
  });
  return { wireSecret, headers };
}

const DB = createMockD1();
const env = { DB };

// 1. Test TOFU signing, tamper rejection, replay rejection, downgrade rejection, and server-side 1,000G recomputation
{
  const p1 = "DEADBEEF00001111";
  const k1 = "0123456789ABCDEF0123456789ABCDEF";
  const payload1 = {
    device_id: p1,
    gamertag: "Chief117",
    link_code: "482910",
    career_xp: 12500,
    achievement_score: 9999, // spoofed! Server must ignore & recompute 20G!
    achievements: { camp_a10: 1, camp_a30: 1, bogus_key: 1 },
    career: { total_matches: 4, total_kills: 80, total_deaths: 5, total_score: 14000, ranked_matches: 2, ranked_wins: 2, ranked_losses: 0, ranked_points: 4 },
    gametypes: {
      slayer: { matches: 3, wins: 2, kills: 45, deaths: 12, assists: 5, score: 4500, modified_matches: 0 },
      swat: { matches: 1, wins: 1, kills: 20, deaths: 4, assists: 2, score: 2000, modified_matches: 1 }
    },
    custom_social: { matches: 2, wins: 1, kills: 30, deaths: 10, assists: 4, score: 3000, modified_matches: 2 },
    challenges: { day_id: 20500, week_id: 2928, total_completed: 5, daily: [{ id: 0, cat: 0, title: "Pillar to Post", progress: 50, target: 50, xp: 2500, done: 1 }], weekly: [] },
    recent_matches: [{ mode: "Custom", map: "bloodgulch", won: 1, kills: 20, deaths: 5, assists: 3, score: 2000, ts: 1700000000, gametype: "slayer", modified: 1, variant_name: "Sticky Fiesta", mod_tags: "Inf Nades,Custom Loadout" }]
  };

  const s1 = await makeSignedRequest("/api/stats", payload1, p1, k1);
  const res1 = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: s1.headers, body: s1.rawBody }),
    env
  });
  assert.equal(res1.status, 200);
  const j1 = await res1.json();
  assert.equal(j1.ok, true);
  assert.equal(j1.trust_tier, "verified");

  // Server must recompute achievement_score = 20 (NOT 9999)
  const stored1 = JSON.parse(DB.tables.spartan_profiles.get(p1).payload_json);
  assert.equal(stored1.achievement_score, 20);
  assert.equal(stored1.gametypes.swat.wins, 1);
  assert.equal(stored1.custom_social.matches, 2);
  assert.equal(stored1.challenges.total_completed, 5);
  assert.equal(stored1.recent_matches[0].mod_tags, "Inf Nades,Custom Loadout");

  // Tampered body with old signature -> 401
  const resTamper = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: s1.headers,
      body: JSON.stringify({ ...payload1, career_xp: 9999999 })
    }),
    env
  });
  assert.equal(resTamper.status, 401);

  // Stale timestamp (>300s) -> 401
  const sStale = await makeSignedRequest("/api/stats", payload1, p1, k1, undefined, security.nowSec() - 400);
  const resStale = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: sStale.headers, body: sStale.rawBody }),
    env
  });
  assert.equal(resStale.status, 401);

  // Downgrade attempt (enrolled profile dropping X-Faber-* headers) -> 401
  const resDowngrade = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload1)
    }),
    env
  });
  assert.equal(resDowngrade.status, 401);
}

// 2. Test Legacy client still allowed for un-enrolled player_id & Plausibility Flagging
{
  const legId = "LEGACY9999888877";
  const rLeg1 = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        player_id: legId,
        gamertag: "OldBuild",
        career_xp: 1000,
        career: { total_matches: 2, total_kills: 20, total_deaths: 10, ranked_matches: 1, ranked_wins: 0, ranked_losses: 1 }
      })
    }),
    env
  });
  assert.equal(rLeg1.status, 200);
  const jLeg1 = await rLeg1.json();
  assert.equal(jLeg1.trust_tier, "legacy");

  // Massive impossible jump < 60s later -> flagged!
  const rLegFlag = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        player_id: legId,
        gamertag: "OldBuild",
        career_xp: 900000,
        career: { total_matches: 3, total_kills: 5000, total_deaths: 10, ranked_matches: 1, ranked_wins: 5, ranked_losses: 0 }
      })
    }),
    env
  });
  assert.equal(rLegFlag.status, 200);
  const jFlag = await rLegFlag.json();
  assert.equal(jFlag.trust_tier, "flagged");
}

// 3. Test 2-Peer Ranked Match Attestation promotion to "attested"
{
  const pA = "ATTESTA000000001", kA = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
  const pB = "ATTESTB000000002", kB = "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB";
  const mid = "rnk_1234abcd_99887766";

  const bodyA = {
    device_id: pA,
    gamertag: "Alpha",
    career: { total_matches: 1, total_kills: 15, ranked_matches: 1, ranked_wins: 1, ranked_losses: 0, ranked_points: 2 },
    match_attestation: { match_id: mid, map: "bloodgulch", player_count: 2, won: 1, kills: 15, deaths: 5, score: 1500, is_host: 1 }
  };
  const bodyB = {
    device_id: pB,
    gamertag: "Bravo",
    career: { total_matches: 1, total_kills: 5, ranked_matches: 1, ranked_wins: 0, ranked_losses: 1, ranked_points: 0 },
    match_attestation: { match_id: mid, map: "bloodgulch", player_count: 2, won: 0, kills: 5, deaths: 15, score: 500, is_host: 0 }
  };

  const sA = await makeSignedRequest("/api/stats", bodyA, pA, kA);
  const rA = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: sA.headers, body: sA.rawBody }),
    env
  });
  assert.equal((await rA.json()).trust_tier, "verified"); // only 1 peer so far

  const sB = await makeSignedRequest("/api/stats", bodyB, pB, kB);
  const rB = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: sB.headers, body: sB.rawBody }),
    env
  });
  assert.equal((await rB.json()).trust_tier, "attested"); // promoted!
  assert.equal(JSON.parse(DB.tables.spartan_profiles.get(pA).payload_json).trust_tier, "attested");
}

// 4. Test PBKDF2 Register + Legacy SHA-256 Login Upgrade + Passwordless 6-Digit login_with_code + Hardened link_device + update_profile social_presence sync
{
  // Passwordless login_with_code using the 6-digit code emitted for p1 ("482910")
  const rCodeLogin = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "login_with_code", code: "482910", profile_name: "SpartanChief117" })
    }),
    env
  });
  assert.equal(rCodeLogin.status, 200);
  const jCode = await rCodeLogin.json();
  assert.equal(jCode.ok, true);
  assert.equal(jCode.device_id, "DEADBEEF00001111");
  assert.ok(jCode.token && jCode.token.length >= 20);
  const webToken = jCode.token;

  // Same code cannot be reused
  const rReuse = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "login_with_code", code: "482910" })
    }),
    env
  });
  assert.equal(rReuse.status, 400);

  // Hardened link_device MUST reject direct device_payload without valid 6-digit code
  const rBypass = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webToken}` },
      body: JSON.stringify({
        action: "link_device",
        token: webToken,
        code: "000000",
        device_payload: { player_id: "SPOOFED123456789" }
      })
    }),
    env
  });
  assert.equal(rBypass.status, 400);

  // Register PBKDF2 account
  const rReg = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "arbiter01", profile_name: "Arbiter", password: "wortwortwort" })
    }),
    env
  });
  assert.equal(rReg.status, 200);
  let arbRow = null;
  for (const u of DB.tables.user_accounts.values()) {
    if (u.username === "arbiter01") arbRow = u;
  }
  assert.ok(arbRow.password_hash.startsWith("pbkdf2_sha256$100000$"));

  // Legacy SHA-256 hash transparently upgrades to PBKDF2 upon login
  const legacyUserId = "USR-LEG001";
  const legHash = await security.sha256Hex("opence_genesis_salt:johnsmith:halo1ce");
  DB.tables.user_accounts.set(legacyUserId, {
    user_id: legacyUserId,
    username: "johnsmith",
    profile_name: "JohnSmith",
    password_hash: legHash,
    session_token: "",
    is_admin: 0,
    created_at: new Date().toISOString()
  });
  const rLegLogin = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "login", username: "johnsmith", password: "halo1ce" })
    }),
    env
  });
  assert.equal(rLegLogin.status, 200);
  const jLeg1 = await rLegLogin.json();
  assert.ok(DB.tables.user_accounts.get(legacyUserId).password_hash.startsWith("pbkdf2_sha256$100000$"));

  // Multi-session concurrency: a second login issues a new token without invalidating the first
  const rLegLogin2 = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "login", username: "johnsmith", password: "halo1ce" })
    }),
    env
  });
  assert.equal(rLegLogin2.status, 200);
  const jLeg2 = await rLegLogin2.json();
  assert.notEqual(jLeg2.token, jLeg1.token);
  assert.equal((await security.resolveAccountByToken(env, jLeg1.token))?.user_id, legacyUserId);
  assert.equal((await security.resolveAccountByToken(env, jLeg2.token))?.user_id, legacyUserId);

  // Single-session logout revokes only the caller's token; expired Bearer on /api/seasons gives a clear 401
  const rLegLogout1 = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", "Authorization": `Bearer ${jLeg1.token}` },
      body: JSON.stringify({ action: "logout" })
    }),
    env
  });
  assert.equal(rLegLogout1.status, 200);
  assert.equal(await security.resolveAccountByToken(env, jLeg1.token), null);
  assert.equal((await security.resolveAccountByToken(env, jLeg2.token))?.user_id, legacyUserId);

  const rExpUnlock = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", {
      method: "POST",
      headers: { "Content-Type": "application/json", "Authorization": `Bearer ${jLeg1.token}` },
      body: JSON.stringify({ action: "unlock", visor_id: 4 })
    }),
    env
  });
  assert.equal(rExpUnlock.status, 401);
  const jExpUnlock = await rExpUnlock.json();
  assert.match(jExpUnlock.error, /session has expired/i);
  assert.doesNotMatch(jExpUnlock.error, /Signed request headers/i);

  // 5. /api/social auth enforcement, heartbeat signature, chat_send w/ Bearer, update_profile sync, integer flags + sender_emblem
  const unauthSocial = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "chat_send", player_id: "DEADBEEF00001111", body: "spoofed!" })
    }),
    env
  });
  assert.equal(unauthSocial.status, 401);

  // Wrong Bearer token owning another player -> 401
  const arbToken = (await rReg.json()).token;
  const mismatchSocial = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${arbToken}` },
      body: JSON.stringify({ action: "chat_send", player_id: "DEADBEEF00001111", body: "impersonate!" })
    }),
    env
  });
  assert.equal(mismatchSocial.status, 401);

  // Valid signed game client heartbeat with nameplate #71
  const hbBody = {
    action: "heartbeat",
    player_id: "DEADBEEF00001111",
    gamertag: "Chief117",
    friend_code: "FBR-1111",
    activity: "In Blood Gulch",
    country_idx: 0,
    emblem: { fg: 2, bg: 4, toggle: 1, c1: 3, c2: 5, c3: 9, nameplate: 71 },
    armor_loadout: { species: 0, spartan_preset: 1, primary_color: 6, secondary_color: 2, visor_color: 4, regions: [1, 0, 0, 0, 0, 0, 0, 0] }
  };
  const sHb = await makeSignedRequest("/api/social", hbBody, "DEADBEEF00001111", "0123456789ABCDEF0123456789ABCDEF");
  const rHb = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: sHb.headers, body: sHb.rawBody }),
    env
  });
  assert.equal(rHb.status, 200);

  // Valid Bearer chat_send from web account linked to DEADBEEF00001111
  const rChat = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webToken}` },
      body: JSON.stringify({ action: "chat_send", player_id: "DEADBEEF00001111", gamertag: "SpartanChief117", channel: 0, country_idx: 0, body: "Hello FaberCE!" })
    }),
    env
  });
  assert.equal(rChat.status, 200);

  // update_profile propagates gamertag to social_presence
  const rUpdProf = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webToken}` },
      body: JSON.stringify({ action: "update_profile", profile_name: "MasterChiefX" })
    }),
    env
  });
  assert.equal(rUpdProf.status, 200);
  assert.equal(DB.tables.social_presence.get("DEADBEEF00001111").gamertag, "MasterChiefX");

  // GET /api/social poll includes sender_emblem with nameplate 71 & integer online=1
  const rPoll = await socialApi.onRequestGet({
    request: new Request("https://halostats.cc/api/social?action=poll&player_id=DEADBEEF00001111&since=0"),
    env
  });
  const jPoll = await rPoll.json();
  assert.equal(jPoll.ok, true);
  assert.equal(jPoll.messages.length, 1);
  assert.equal(jPoll.messages[0].sender_emblem.nameplate, 71);
  assert.equal(jPoll.online_count, 1);

  // GET /api/stats returns presence map
  const rGetStats = await statsApi.onRequestGet({
    request: new Request("https://halostats.cc/api/stats"),
    env
  });
  const jStats = await rGetStats.json();
  assert.equal(jStats.presence.DEADBEEF00001111.online, 1);
  assert.equal(jStats.presence.DEADBEEF00001111.gamertag, "MasterChiefX");
}

// 6. Verify 96-challenge pool & 4-period non-repeating deck rotation in app.js
{
  const appSrc = fs.readFileSync(path.join(WEB_ROOT, "app.js"), "utf8");
  assert.ok(!appSrc.includes("Math.min(9,"), "Nameplate clamp Math.min(9,) must be removed");
  assert.ok(!appSrc.includes("device_payload:"), "device_payload bypass must be removed from app.js");
  assert.ok(!appSrc.includes("JSON.stringify(localPayload)"), "Loopback re-POST must be removed from app.js");

  // Evaluate pure CHALLENGE_POOL + selectActiveChallengeIndices snippet in isolation
  const poolMatch = appSrc.match(/const CHALLENGE_POOL = \[[\s\S]*?\];/);
  const fnMatch = appSrc.match(/function selectActiveChallengeIndices[\s\S]*?\n\}/);
  assert.ok(poolMatch && fnMatch, "CHALLENGE_POOL and selectActiveChallengeIndices must exist in app.js");
  const checker = new Function(`${poolMatch[0]}\n${fnMatch[0]}\nreturn { CHALLENGE_POOL, selectActiveChallengeIndices };`);
  const { CHALLENGE_POOL, selectActiveChallengeIndices } = checker();

  assert.equal(CHALLENGE_POOL.length, 96);
  for (let cat = 0; cat < 3; cat++) {
    for (let per = 0; per < 2; per++) {
      const seen = new Set();
      for (let slot = 0; slot < 4; slot++) {
        const picked = selectActiveChallengeIndices(cat, per, 400 + slot);
        assert.equal(picked.length, 4);
        for (const id of picked) seen.add(id);
      }
      assert.equal(seen.size, 16, `Category ${cat} Period ${per} did not deal 16 unique challenges across 4 periods`);
    }
  }
}

// 7. v2.19.0 Tests: Ed25519 TOFU + challenge login, public K/D strip vs owner 3-way private_combat, reset_epoch, visibility, delete_profile
{
  const kp = await crypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
  const rawPubBytes = new Uint8Array(await crypto.subtle.exportKey("raw", kp.publicKey));
  const edPub = "ed25519:" + Array.from(rawPubBytes, (b) => b.toString(16).padStart(2, "0")).join("");
  const signEdHex = async (msg) => {
    const sig = new Uint8Array(await crypto.subtle.sign({ name: "Ed25519" }, kp.privateKey, new TextEncoder().encode(msg)));
    return Array.from(sig, (b) => b.toString(16).padStart(2, "0")).join("");
  };

  const pidEd = "ED25519TEST00001";
  const secretEd = "FEDCBA9876543210FEDCBA9876543210";
  const bodyEd = {
    device_id: pidEd,
    gamertag: "NobelSix",
    career_xp: 20000,
    career: {
      total_matches: 15,
      total_kills: 210,
      total_deaths: 45,
      total_assists: 24,
      total_score: 45000,
      total_seconds: 5400,
      ff_matches: 7,
      ff_kills: 120,
      ff_deaths: 10,
      ff_assists: 11,
      ff_seconds: 2400,
      mp_matches: 5,
      mp_kills: 60,
      mp_deaths: 22,
      mp_assists: 9,
      mp_score: 6000,
      mp_seconds: 1800,
      ranked_matches: 3,
      ranked_kills: 30,
      ranked_deaths: 13,
      ranked_assists: 4,
      ranked_wins: 2,
      ranked_losses: 1,
      ranked_seconds: 1200,
      reset_epoch: 0
    }
  };
  const sEd = await makeSignedRequest("/api/stats", bodyEd, pidEd, secretEd);
  const tsEd = sEd.headers.get("X-Faber-Ts");
  const bodyHashEd = await security.sha256Hex(sEd.rawBody);
  const canonicalEd = `POST\n/api/stats\n${tsEd}\n${pidEd}\n${bodyHashEd}`;
  sEd.headers.set("X-Faber-PubKey", edPub);
  sEd.headers.set("X-Faber-EdSig", await signEdHex(canonicalEd));

  const rEdSync = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: sEd.headers, body: sEd.rawBody }),
    env
  });
  assert.equal(rEdSync.status, 200);
  const jEdSync = await rEdSync.json();
  assert.equal(jEdSync.trust_tier, "verified");

  // Reject mismatched Ed25519 public key
  const kpOther = await crypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
  const rawOther = new Uint8Array(await crypto.subtle.exportKey("raw", kpOther.publicKey));
  const otherPub = "ed25519:" + Array.from(rawOther, (b) => b.toString(16).padStart(2, "0")).join("");
  const otherSig = new Uint8Array(await crypto.subtle.sign({ name: "Ed25519" }, kpOther.privateKey, new TextEncoder().encode(canonicalEd)));
  const badHdrs = new Headers(sEd.headers);
  badHdrs.set("X-Faber-PubKey", otherPub);
  badHdrs.set("X-Faber-EdSig", Array.from(otherSig, (b) => b.toString(16).padStart(2, "0")).join(""));
  const rMismatch = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: badHdrs, body: sEd.rawBody }),
    env
  });
  assert.equal(rMismatch.status, 401);

  // Public GET /api/stats MUST strip all K/D & death fields + private_combat
  const rPubGet = await statsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/stats?player_id=${pidEd}`),
    env
  });
  const jPubGet = await rPubGet.json();
  assert.equal(jPubGet.player.is_owner, false);
  assert.equal(jPubGet.player.private_combat, undefined);
  assert.equal(jPubGet.player.career.total_kills, undefined);
  assert.equal(jPubGet.player.career.total_deaths, undefined);
  assert.equal(jPubGet.player.career.mp_deaths, undefined);
  assert.equal(jPubGet.player.career.ff_deaths, undefined);
  assert.equal(jPubGet.player.career.ranked_deaths, undefined);

  // Passwordless Ed25519 challenge login -> returns Bearer token
  const rChal = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "ed25519_challenge", pubkey: edPub })
    }),
    env
  });
  const jChal = await rChal.json();
  assert.equal(jChal.ok, true);
  assert.ok(jChal.challenge.startsWith("halostats-ed25519-login:"));

  const rLogin = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        action: "ed25519_login",
        nonce: jChal.nonce,
        pubkey: edPub,
        signature: await signEdHex(jChal.challenge)
      })
    }),
    env
  });
  assert.equal(rLogin.status, 200);
  const jLogin = await rLogin.json();
  assert.equal(jLogin.ok, true);
  assert.equal(jLogin.device_id, pidEd);
  const edToken = jLogin.token;

  // Owner GET /api/stats MUST include private_combat 3-way split
  const rOwnGet = await statsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/stats?player_id=${pidEd}`, {
      headers: { Authorization: `Bearer ${edToken}` }
    }),
    env
  });
  const jOwnGet = await rOwnGet.json();
  assert.equal(jOwnGet.player.is_owner, true);
  assert.equal(jOwnGet.player.private_combat.firefight.kills, 120);
  assert.equal(jOwnGet.player.private_combat.firefight.deaths, 10);
  assert.equal(jOwnGet.player.private_combat.social.kills, 60);
  assert.equal(jOwnGet.player.private_combat.social.deaths, 22);
  assert.equal(jOwnGet.player.private_combat.ranked.kills, 30);
  assert.equal(jOwnGet.player.private_combat.ranked.deaths, 13);

  // Scoped reset ("social") zeroes social MP while preserving Firefight, and increments reset_epoch
  const rReset = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${edToken}` },
      body: JSON.stringify({ action: "reset_stats", player_id: pidEd, scope: "social" })
    }),
    env
  });
  assert.equal(rReset.status, 200);
  const jReset = await rReset.json();
  assert.equal(jReset.reset_epoch, 1);
  assert.equal(jReset.player.private_combat.social.kills, 0);
  assert.equal(jReset.player.private_combat.firefight.kills, 120);

  // Stale telemetry at reset_epoch 0 must be ignored
  const rStaleEpoch = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: sEd.headers, body: sEd.rawBody }),
    env
  });
  const jStaleEpoch = await rStaleEpoch.json();
  assert.equal(jStaleEpoch.ignored, "stale_reset_epoch");
  assert.equal(jStaleEpoch.reset_epoch, 1);

  // Visibility = private hides from public GET /api/stats and /api/social?action=profile
  const rVis = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${edToken}` },
      body: JSON.stringify({ action: "set_visibility", player_id: pidEd, visibility: "private" })
    }),
    env
  });
  assert.equal((await rVis.json()).visibility, "private");
  const rHiddenGet = await statsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/stats?player_id=${pidEd}`),
    env
  });
  assert.equal(rHiddenGet.status, 404);
  const rPrivProf = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=profile&target_id=${pidEd}`),
    env
  });
  assert.equal((await rPrivProf.json()).profile.private, 1);

  // Owner still sees private profile
  const rOwnHidden = await statsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/stats?player_id=${pidEd}`, {
      headers: { Authorization: `Bearer ${edToken}` }
    }),
    env
  });
  assert.equal(rOwnHidden.status, 200);

  // Delete profile removes D1 rows cleanly
  const rDel = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${edToken}` },
      body: JSON.stringify({ action: "delete_profile", player_id: pidEd })
    }),
    env
  });
  assert.equal(rDel.status, 200);
  assert.equal(DB.tables.spartan_profiles.get(pidEd), undefined);
  assert.equal(DB.tables.player_signing_keys.get(pidEd), undefined);
}

// 9. Multi-channel chat isolation: GLOBAL (0), CLAN (3), FRIENDS (4)
{
  const pClanA = "CLANA001", keyClanA = "k_clan_a";
  const pClanB = "CLANB002", keyClanB = "k_clan_b";
  const pFrnd  = "FRNDA003", keyFrnd  = "k_frnd_a";

  for (const [id, key, name, clan] of [
    [pClanA, keyClanA, "Alpha", "UNSC"],
    [pClanB, keyClanB, "Bravo", "ODST"],
    [pFrnd, keyFrnd, "FriendOne", ""]
  ]) {
    const reqHb = await makeSignedRequest("/api/social", {
      action: "heartbeat", player_id: id, gamertag: name, clan_tag: clan, country_idx: 0
    }, id, key);
    const resHb = await socialApi.onRequestPost({
      request: new Request("https://halostats.cc/api/social", { method: "POST", headers: reqHb.headers, body: reqHb.rawBody }),
      env
    });
    assert.equal(resHb.status, 200);
  }

  // Friend A <-> FriendOne accepted
  const reqFr = await makeSignedRequest("/api/social", {
    action: "friend_request", player_id: pClanA, gamertag: "Alpha", target: pFrnd
  }, pClanA, keyClanA);
  await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: reqFr.headers, body: reqFr.rawBody }),
    env
  });
  const reqAcc = await makeSignedRequest("/api/social", {
    action: "friend_respond", player_id: pFrnd, from_id: pClanA, accept: true
  }, pFrnd, keyFrnd);
  await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: reqAcc.headers, body: reqAcc.rawBody }),
    env
  });

  // Alpha sends Clan chat (ch=3, clan=UNSC) & Friends chat (ch=4)
  const sendClan = await makeSignedRequest("/api/social", {
    action: "chat_send", player_id: pClanA, gamertag: "Alpha", channel: 3, clan_tag: "UNSC", body: "Clan UNSC secret"
  }, pClanA, keyClanA);
  assert.equal((await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: sendClan.headers, body: sendClan.rawBody }),
    env
  })).status, 200);

  const sendFr = await makeSignedRequest("/api/social", {
    action: "chat_send", player_id: pClanA, gamertag: "Alpha", channel: 4, body: "Friends broadcast"
  }, pClanA, keyClanA);
  assert.equal((await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: sendFr.headers, body: sendFr.rawBody }),
    env
  })).status, 200);

  const sendDm = await makeSignedRequest("/api/social", {
    action: "chat_send", player_id: pClanA, gamertag: "Alpha", channel: 2, target_id: pFrnd, body: "Private DM secret"
  }, pClanA, keyClanA);
  assert.equal((await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: sendDm.headers, body: sendDm.rawBody }),
    env
  })).status, 200);

  const sendReqPending = await makeSignedRequest("/api/social", {
    action: "friend_request", player_id: pClanB, gamertag: "Bravo", target: pClanA
  }, pClanB, keyClanB);
  assert.equal((await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: sendReqPending.headers, body: sendReqPending.rawBody }),
    env
  })).status, 200);

  const sendInv = await makeSignedRequest("/api/social", {
    action: "invite_send", player_id: pClanA, gamertag: "Alpha", to_id: pFrnd, map_mode: "Blood Gulch", join_address: "10.0.0.2:2302"
  }, pClanA, keyClanA);
  assert.equal((await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: sendInv.headers, body: sendInv.rawBody }),
    env
  })).status, 200);

  // Negative test: unsigned GET /api/social?action=poll must NOT leak private friends, requests, invites, or private messages
  const unauthPollF = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=poll&player_id=${pFrnd}&since=0`),
    env
  });
  assert.equal(unauthPollF.status, 200);
  const unauthFJson = await unauthPollF.json();
  assert.equal(unauthFJson.ok, true);
  assert.equal(unauthFJson.friends.length, 0);
  assert.equal(unauthFJson.requests.length, 0);
  assert.equal(unauthFJson.invites.length, 0);
  assert.equal(unauthFJson.messages.some((m) => ["Friends broadcast", "Clan UNSC secret", "Private DM secret"].includes(m.body)), false);

  const unauthPollA = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=poll&player_id=${pClanA}&since=0&clan_tag=UNSC`),
    env
  });
  assert.equal(unauthPollA.status, 200);
  const unauthAJson = await unauthPollA.json();
  assert.equal(unauthAJson.ok, true);
  assert.equal(unauthAJson.friends.length, 0);
  assert.equal(unauthAJson.requests.length, 0);
  assert.equal(unauthAJson.invites.length, 0);
  assert.equal(unauthAJson.messages.some((m) => ["Friends broadcast", "Clan UNSC secret", "Private DM secret"].includes(m.body)), false);

  // Bravo (different clan ODST, not a friend of Alpha) must NOT see any private message even when signed
  const getSigB = await makeSignedGetRequest("/api/social", pClanB, keyClanB);
  const pollB = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=poll&player_id=${pClanB}&since=0&clan_tag=ODST`, {
      headers: getSigB.headers
    }),
    env
  });
  assert.equal(pollB.status, 200);
  const msgsB = (await pollB.json()).messages.map((m) => m.body);
  assert.equal(msgsB.includes("Clan UNSC secret"), false);
  assert.equal(msgsB.includes("Friends broadcast"), false);
  assert.equal(msgsB.includes("Private DM secret"), false);

  // FriendOne (signed GET) MUST see Friends broadcast, DM, friends, and invite; MUST NOT see Clan UNSC secret
  const getSigF = await makeSignedGetRequest("/api/social", pFrnd, keyFrnd);
  const pollF = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=poll&player_id=${pFrnd}&since=0`, {
      headers: getSigF.headers
    }),
    env
  });
  assert.equal(pollF.status, 200);
  const pollFJson = await pollF.json();
  const msgsF = pollFJson.messages.map((m) => m.body);
  assert.equal(msgsF.includes("Friends broadcast"), true);
  assert.equal(msgsF.includes("Private DM secret"), true);
  assert.equal(msgsF.includes("Clan UNSC secret"), false);
  assert.equal(pollFJson.friends.length, 1);
  assert.equal(pollFJson.invites.length, 1);

  // Alpha (signed GET) MUST see Clan UNSC secret, Friends broadcast, DM, friends, and pending request
  const getSigA = await makeSignedGetRequest("/api/social", pClanA, keyClanA);
  const pollA = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=poll&player_id=${pClanA}&since=0&clan_tag=UNSC`, {
      headers: getSigA.headers
    }),
    env
  });
  assert.equal(pollA.status, 200);
  const pollAJson = await pollA.json();
  const msgsA = pollAJson.messages.map((m) => m.body);
  assert.equal(msgsA.includes("Clan UNSC secret"), true);
  assert.equal(msgsA.includes("Friends broadcast"), true);
  assert.equal(msgsA.includes("Private DM secret"), true);
  assert.equal(pollAJson.friends.length, 1);
  assert.equal(pollAJson.requests.length, 1);
}

// 10. Global Online Players Board & Online / Away / Appear Offline presence status
{
  const pOn = "PRESON01", kOn = "k_pres_on";
  const pAw = "PRESAW02", kAw = "k_pres_aw";
  const pOf = "PRESOF03", kOf = "k_pres_of";

  for (const [id, key, name, st, act, jaddr] of [
    [pOn, kOn, "ActiveSpartan", "online", "Multiplayer Lobby (1/16)", "1.2.3.4:2302"],
    [pAw, kAw, "AwayElite", "away", "Away - Main Menu", ""],
    [pOf, kOf, "GhostNinja", "offline", "Main Menu", "5.6.7.8:2302"]
  ]) {
    const reqHb = await makeSignedRequest("/api/social", {
      action: "heartbeat", player_id: id, gamertag: name, status: st,
      activity: act, join_address: jaddr, players_cur: 1, players_max: 16
    }, id, key);
    const resHb = await socialApi.onRequestPost({
      request: new Request("https://halostats.cc/api/social", { method: "POST", headers: reqHb.headers, body: reqHb.rawBody }),
      env
    });
    assert.equal(resHb.status, 200);
  }

  const pollOn = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=poll&player_id=${pOn}&since=0`),
    env
  });
  const jPoll = await pollOn.json();
  assert.equal(Array.isArray(jPoll.online_players), true);
  const byId = new Map(jPoll.online_players.map((p) => [p.player_id, p]));
  assert.equal(byId.get(pOn).status, "online");
  assert.equal(byId.get(pOn).status_code, 1);
  assert.equal(byId.get(pOn).joinable, 1);
  assert.equal(byId.get(pAw).status, "away");
  assert.equal(byId.get(pAw).status_code, 2);
  assert.equal(byId.get(pAw).joinable, 0);
  assert.equal(byId.has(pOf), false);
  assert.equal(jPoll.online_count, jPoll.online_players.length);

  const profOff = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=profile&target_id=${pOf}`),
    env
  });
  const jOff = await profOff.json();
  assert.equal(jOff.profile.online, 0);
  assert.equal(jOff.profile.status, "offline");

  const statsRes = await statsApi.onRequestGet({
    request: new Request("https://halostats.cc/api/stats"),
    env
  });
  assert.equal(statsRes.status, 200);
  const jStats = await statsRes.json();
  assert.equal(jStats.presence[pOn].online, 1);
  assert.equal(jStats.presence[pOn].status, "online");
  assert.equal(jStats.presence[pAw].online, 1);
  assert.equal(jStats.presence[pAw].status, "away");
  assert.equal(jStats.presence[pOf].online, 0);
  assert.equal(jStats.presence[pOf].status, "offline");
}

// 11. Milestone 1 & 2B: Season 2 catalog (Plates/Emblems/Visors/Armor FX), compact GET, multi-kind cR unlocks
{
  const pSeas = "S2SEASN01", kSeas = "k_s2_seas";
  const seedReq = await makeSignedRequest("/api/stats", {
    device_id: pSeas,
    gamertag: "ReclaimerTwo",
    career_xp: 25000,
    challenges: { total_completed: 5, daily: [], weekly: [] }
  }, pSeas, kSeas);
  const seedRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: seedReq.headers, body: seedReq.rawBody }),
    env
  });
  assert.equal(seedRes.status, 200);

  const getFull = await seasonsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/seasons?player_id=${pSeas}`),
    env
  });
  assert.equal(getFull.status, 200);
  const fullJson = await getFull.json();
  assert.equal(fullJson.seasons.length, 3);
  assert.equal(fullJson.catalog.length, 161);
  assert.equal(fullJson.visor_styles.length, 16);
  assert.equal(seasonsCatalog.VISOR_STYLES.length, 16);
  assert.equal(fullJson.armor_effects.length, 16);
  assert.equal(seasonsCatalog.ARMOR_EFFECTS.length, 16);
  assert.equal(fullJson.weapon_skins.length, 16);
  assert.equal(seasonsCatalog.WEAPON_SKINS.length, 16);
  assert.equal(fullJson.armor_skins.length, 16);
  assert.equal(seasonsCatalog.ARMOR_SKINS.length, 16);
  assert.equal(fullJson.wallet.credits_balance, 350); // 100 starter + 5 * 50 challenges

  const getCompact = await seasonsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/seasons?player_id=${pSeas}&compact=1`),
    env
  });
  const cmpJson = await getCompact.json();
  assert.equal(cmpJson.catalog.length, 0);
  assert.equal(cmpJson.wallet.credits_balance, 350);

  // Unlock Season 2 nameplate (np_id 158, 50 cR)
  const reqNp = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pSeas, np_id: 158 }, pSeas, kSeas);
  const resNp = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqNp.headers, body: reqNp.rawBody }),
    env
  });
  assert.equal(resNp.status, 200);
  const jNp = await resNp.json();
  assert.equal(jNp.wallet.credits_balance, 300);
  assert.equal(jNp.unlocked_np_ids.includes(158), true);

  // Idempotent re-unlock must NOT double-charge
  const reqNpDup = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pSeas, np_id: 158 }, pSeas, kSeas);
  const resNpDup = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqNpDup.headers, body: reqNpDup.rawBody }),
    env
  });
  assert.equal((await resNpDup.json()).wallet.credits_balance, 300);

  // Unlock Season 2 emblem (emblem_id 164, 50 cR)
  const reqEm = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pSeas, emblem_id: 164 }, pSeas, kSeas);
  const resEm = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqEm.headers, body: reqEm.rawBody }),
    env
  });
  assert.equal(resEm.status, 200);
  const jEm = await resEm.json();
  assert.equal(jEm.wallet.credits_balance, 250);
  assert.equal(jEm.unlocked_emblem_ids.includes(164), true);

  // Unlock Season 2 visor (visor_id 7, 75 cR)
  const reqVs = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pSeas, visor_id: 7 }, pSeas, kSeas);
  const resVs = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqVs.headers, body: reqVs.rawBody }),
    env
  });
  assert.equal(resVs.status, 200);
  const jVs = await resVs.json();
  assert.equal(jVs.wallet.credits_balance, 175);
  assert.equal(jVs.unlocked_visor_ids.includes(7), true);

  // Unlock Season 2 Mythic Armor FX (fx_id 13, Blue Flame, 150 cR)
  const reqFx = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pSeas, fx_id: 13 }, pSeas, kSeas);
  const resFx = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqFx.headers, body: reqFx.rawBody }),
    env
  });
  assert.equal(resFx.status, 200);
  const jFx = await resFx.json();
  assert.equal(jFx.wallet.credits_balance, 25);
  assert.equal(jFx.unlocked_fx_ids.includes(13), true);

  // Insufficient cR must reject with 400 (25 cR left vs 200 cR Mythic item np_id 180)
  const reqPoor = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pSeas, np_id: 180 }, pSeas, kSeas);
  const resPoor = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqPoor.headers, body: reqPoor.rawBody }),
    env
  });
  assert.equal(resPoor.status, 400);
  const poorJson = await resPoor.json();
  assert.equal(String(poorJson.error || "").includes("Insufficient credits"), true);
}

// 12. Milestone 1, 2B & 3: Season 2 emblem (fg=195), custom visor_style (14), armor_fx (13), weapon_skin (14), armor_skin (15)
{
  const pVis = "S2VISR003", kVis = "k_s2_vis";
  const reqHb = await makeSignedRequest("/api/social", {
    action: "heartbeat",
    player_id: pVis,
    gamertag: "VisorTest117",
    emblem: { fg: 195, bg: 12, toggle: 1, c1: 9, c2: 0, c3: 1, nameplate: 180 },
    armor_loadout: { species: 0, elite_preset: 0, spartan_preset: 2, primary_color: 6, secondary_color: 5, visor_color: 9, visor_style: 14, armor_fx: 13, weapon_skin: 14, armor_skin: 15, regions: [0,1,2,3,0,1,2,3] }
  }, pVis, kVis);
  const resHb = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: reqHb.headers, body: reqHb.rawBody }),
    env
  });
  assert.equal(resHb.status, 200);

  const profRes = await socialApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/social?action=profile&target_id=${pVis}`),
    env
  });
  const profJson = await profRes.json();
  assert.equal(profJson.profile.emblem.fg, 195);
  assert.equal(profJson.profile.emblem.nameplate, 180);
  assert.equal(profJson.profile.armor_loadout.visor_style, 14);
  assert.equal(profJson.profile.armor_loadout.armor_fx, 13);
  assert.equal(profJson.profile.armor_loadout.weapon_skin, 14);
  assert.equal(profJson.profile.armor_loadout.armor_skin, 15);
}

// 13. Milestone 3: Season 3 weapon/armor skins unlocks & Season 2/3 Challenges in /api/challenges
{
  const pS3 = "S3FNDRY01", kS3 = "k_s3_foundry";
  const seedS3 = await makeSignedRequest("/api/stats", {
    device_id: pS3,
    gamertag: "FoundrySpartan",
    career_xp: 25000,
    career: {
      total_matches: 12,
      total_kills: 300,
      total_headshots: 25
    },
    challenges: { total_completed: 2, daily: [], weekly: [] }
  }, pS3, kS3);
  const seedRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: seedS3.headers, body: seedS3.rawBody }),
    env
  });
  assert.equal(seedRes.status, 200);

  // Sync wallet (100 starter + 2*50 challenges + 12*15 matches = 380 cR)
  const g0 = await seasonsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/seasons?player_id=${pS3}&compact=1`),
    env
  });
  assert.equal((await g0.json()).wallet.credits_balance, 380);

  // Unlock Season 3 Weapon Skin (wskin_id 4, Pillar Alloy, 50 cR) & Armor Skin (askin_id 8, 343 Swamp Recon, 75 cR)
  const reqWs = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pS3, wskin_id: 4 }, pS3, kS3);
  const resWs = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqWs.headers, body: reqWs.rawBody }),
    env
  });
  assert.equal(resWs.status, 200);
  const jWs = await resWs.json();
  assert.equal(jWs.wallet.credits_balance, 330);
  assert.equal(jWs.unlocked_wskin_ids.includes(4), true);

  const reqAs = await makeSignedRequest("/api/seasons", { action: "unlock", player_id: pS3, askin_id: 8 }, pS3, kS3);
  const resAs = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", { method: "POST", headers: reqAs.headers, body: reqAs.rawBody }),
    env
  });
  assert.equal(resAs.status, 200);
  const jAs = await resAs.json();
  assert.equal(jAs.wallet.credits_balance, 255);
  assert.equal(jAs.unlocked_askin_ids.includes(8), true);

  // Challenges endpoint returns 8 challenges (3 weekly + 3 S2/S3 seasonal + H3/ODST weeklies)
  const chGet = await challengesApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/challenges?player_id=${pS3}`),
    env
  });
  assert.equal(chGet.status, 200);
  const chJson = await chGet.json();
  assert.equal(chJson.challenges.length, 8);
  const s3Ch = chJson.challenges.find((c) => c.id === "s3_foundry_arsenal");
  assert.ok(s3Ch);
  assert.equal(s3Ch.group, "season");
  assert.equal(s3Ch.current, 250);
  assert.equal(s3Ch.target, 250);
  assert.equal(s3Ch.reward_cr, 500);
  assert.equal(s3Ch.claimed, 0);

  // Claim Season 3 challenge (+500 cR) & verify idempotency
  const chClaimReq = await makeSignedRequest("/api/challenges", { action: "claim", player_id: pS3, challenge_id: "s3_foundry_arsenal" }, pS3, kS3);
  const chClaimRes = await challengesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/challenges", { method: "POST", headers: chClaimReq.headers, body: chClaimReq.rawBody }),
    env
  });
  assert.equal(chClaimRes.status, 200);
  const chClaimJson = await chClaimRes.json();
  assert.equal(chClaimJson.reward_cr, 500);
  assert.equal(chClaimJson.challenges.find((c) => c.id === "s3_foundry_arsenal").claimed, 1);

  const gAfterClaim = await seasonsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/seasons?player_id=${pS3}&compact=1`),
    env
  });
  assert.equal((await gAfterClaim.json()).wallet.credits_balance, 755);
}

// 14. Goal 1 (v4.5.0): Web Locker update_cosmetics, entitlement check, COSMETICS_REV sync & /api/seasons equipped
{
  const pWeb = "WEBLCK01", kWeb = "k_web_locker";
  const reqStats = await makeSignedRequest("/api/stats", {
    device_id: pWeb,
    gamertag: "WebLockerHero",
    link_code: "739104",
    career_xp: 20000,
    career: { total_matches: 10 }
  }, pWeb, kWeb);
  await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", { method: "POST", headers: reqStats.headers, body: reqStats.rawBody }),
    env
  });

  // Register account & link pWeb via 6-digit code
  const regRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "locker_user", profile_name: "WebLockerHero", password: "pw_locker_99" })
    }),
    env
  });
  const regJson = await regRes.json();
  assert.equal(regRes.status, 200);
  const webTok = regJson.token;

  const linkRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webTok}` },
      body: JSON.stringify({ action: "link_device", code: "739104" })
    }),
    env
  });
  assert.equal(linkRes.status, 200);

  // Seed initial heartbeat with in-game armor regions (must be preserved by update_cosmetics)
  const hbInit = await makeSignedRequest("/api/social", {
    action: "heartbeat",
    player_id: pWeb,
    gamertag: "WebLockerHero",
    cosmetics_rev: 100,
    emblem: { fg: 1, bg: 2, toggle: 1, c1: 3, c2: 4, c3: 5, nameplate: 0 },
    armor_loadout: { species: 0, elite_preset: 1, spartan_preset: 3, primary_color: 6, secondary_color: 7, visor_color: 4, visor_style: 0, armor_fx: 0, weapon_skin: 0, armor_skin: 0, regions: [1, 2, 3, 4, 5, 6, 7, 8] }
  }, pWeb, kWeb);
  const hbInitRes = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: hbInit.headers, body: hbInit.rawBody }),
    env
  });
  assert.equal(hbInitRes.status, 200);

  // Unauthenticated update_cosmetics rejected (401)
  const unauthRes = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "update_cosmetics", player_id: pWeb, emblem: { fg: 2 } })
    }),
    env
  });
  assert.equal(unauthRes.status, 401);

  // Locked Season 3 weapon skin (wskin_id 4) rejected with 403 before unlock
  const lockedRes = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webTok}` },
      body: JSON.stringify({
        action: "update_cosmetics",
        player_id: pWeb,
        emblem: { fg: 2, bg: 1, toggle: 1, c1: 11, c2: 0, c3: 3, nameplate: 0 },
        armor_loadout: { visor_style: 0, armor_fx: 0, weapon_skin: 4, armor_skin: 0 }
      })
    }),
    env
  });
  assert.equal(lockedRes.status, 403);

  // Unlock wskin_id 4 using Bearer token, then save cosmetics
  const unlRes = await seasonsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/seasons", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webTok}` },
      body: JSON.stringify({ action: "unlock", player_id: pWeb, wskin_id: 4 })
    }),
    env
  });
  assert.equal(unlRes.status, 200);

  const updRes = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", {
      method: "POST",
      headers: { "Content-Type": "application/json", Authorization: `Bearer ${webTok}` },
      body: JSON.stringify({
        action: "update_cosmetics",
        player_id: pWeb,
        emblem: { fg: 12, bg: 4, toggle: 0, c1: 9, c2: 1, c3: 2, nameplate: 3 },
        armor_loadout: { visor_style: 2, armor_fx: 1, weapon_skin: 4, armor_skin: 2 },
        clan_tag: "unsc",
        country_idx: 2
      })
    }),
    env
  });
  assert.equal(updRes.status, 200);
  const updJson = await updRes.json();
  assert.ok(updJson.cosmetics_rev > 100);
  assert.equal(updJson.emblem.fg, 12);
  assert.equal(updJson.armor_loadout.weapon_skin, 4);
  assert.deepEqual(updJson.armor_loadout.regions, [1, 2, 3, 4, 5, 6, 7, 8]);
  assert.equal(updJson.clan_tag, "UNSC");

  // GET /api/seasons includes equipped snapshot
  const seasWithEq = await seasonsApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/seasons?player_id=${pWeb}&compact=1`, {
      headers: { Authorization: `Bearer ${webTok}` }
    }),
    env
  });
  const seasEqJson = await seasWithEq.json();
  assert.equal(seasEqJson.equipped.cosmetics_rev, updJson.cosmetics_rev);
  assert.equal(seasEqJson.equipped.emblem.fg, 12);
  assert.equal(seasEqJson.equipped.armor_loadout.weapon_skin, 4);

  // Stale desktop heartbeat (cosmetics_rev=100) must NOT overwrite server rev and must return self_cosmetics
  const hbStale = await makeSignedRequest("/api/social", {
    action: "heartbeat",
    player_id: pWeb,
    gamertag: "WebLockerHero",
    cosmetics_rev: 100,
    emblem: { fg: 1, bg: 2, toggle: 1, c1: 3, c2: 4, c3: 5, nameplate: 0 },
    armor_loadout: { visor_style: 0, armor_fx: 0, weapon_skin: 0, armor_skin: 0 }
  }, pWeb, kWeb);
  const hbStaleRes = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: hbStale.headers, body: hbStale.rawBody }),
    env
  });
  const hbStaleJson = await hbStaleRes.json();
  assert.equal(hbStaleJson.cosmetics_newer, 1);
  assert.equal(hbStaleJson.cosmetics_rev, updJson.cosmetics_rev);
  assert.equal(hbStaleJson.self_cosmetics.emblem.fg, 12);
  assert.equal(hbStaleJson.self_cosmetics.armor_loadout.weapon_skin, 4);

  // Newer desktop heartbeat advances cosmetics_rev
  const newerRev = updJson.cosmetics_rev + 50;
  const hbNewer = await makeSignedRequest("/api/social", {
    action: "heartbeat",
    player_id: pWeb,
    gamertag: "WebLockerHero",
    cosmetics_rev: newerRev,
    emblem: { fg: 18, bg: 5, toggle: 1, c1: 7, c2: 0, c3: 1, nameplate: 2 },
    armor_loadout: { visor_style: 3, armor_fx: 2, weapon_skin: 4, armor_skin: 1 }
  }, pWeb, kWeb);
  const hbNewerRes = await socialApi.onRequestPost({
    request: new Request("https://halostats.cc/api/social", { method: "POST", headers: hbNewer.headers, body: hbNewer.rawBody }),
    env
  });
  const hbNewerJson = await hbNewerRes.json();
  assert.equal(hbNewerJson.cosmetics_newer, 0);
  assert.equal(hbNewerJson.cosmetics_rev, newerRev);
}

// --- SUITE 15: /api/lite-manifest Hub & Lite Runtime Channel Manifest ---
console.log("15. Testing /api/lite-manifest (stable & testing channels)...");
{
  const stableRes = await manifestApi.onRequestGet({
    request: new Request("https://halostats.cc/api/lite-manifest"),
    env
  });
  assert.equal(stableRes.status, 200);
  const stableJson = await stableRes.json();
  assert.equal(stableJson.ok, true);
  assert.equal(stableJson.channel, "stable");
  assert.equal(stableJson.lite_abi_version, 1);
  assert.equal(typeof stableJson.hub_version, "string");
  assert.ok(stableJson.hub_version.length >= 5);
  assert.ok(stableJson.hub_zip_url.startsWith("https://"));
  assert.equal(typeof stableJson.hub_zip_sha256, "string");
  assert.equal(typeof stableJson.lite_dll_version, "string");
  assert.ok(stableJson.lite_dll_url.startsWith("https://"));
  assert.equal(typeof stableJson.lite_dll_sha256, "string");
  assert.ok(stableJson.channels && stableJson.channels.stable && stableJson.channels.testing);
  assert.equal(stableJson.channels.stable.channel, "stable");
  assert.equal(stableJson.channels.testing.channel, "testing");

  const testingRes = await manifestApi.onRequestGet({
    request: new Request("https://halostats.cc/api/lite-manifest?channel=testing"),
    env
  });
  assert.equal(testingRes.status, 200);
  const testingJson = await testingRes.json();
  assert.equal(testingJson.channel, "testing");
  assert.equal(testingJson.lite_abi_version, 1);
  assert.ok(testingJson.hub_release_tag.includes("testing"));
  assert.ok(testingJson.hub_zip_url.includes("testing"));
  assert.ok(testingJson.lite_dll_url.includes("testing"));
}

// --- SUITE 16: /api/party Enhanced Fireteam Actions & Leader Succession ---
console.log("16. Testing /api/party set_edition, required_packs launch, kick, promote & leave succession...");
{
  const memEnv = {};

  // Register three accounts for Bearer authentication
  const accLRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "ft_leader_16", profile_name: "FTLeader", password: "StrongPassword123!" })
    }), env
  });
  const accLJson = await accLRes.json();
  const tokL = accLJson.token;
  const pLead = String(accLJson.account.user_id).toUpperCase();
  const accM1Res = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "ft_mem1_16", profile_name: "FTMem1", password: "StrongPassword123!" })
    }), env
  });
  const accM1Json = await accM1Res.json();
  const tokM1 = accM1Json.token;
  const pMem1 = String(accM1Json.account.user_id).toUpperCase();
  const accM2Res = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "ft_mem2_16", profile_name: "FTMem2", password: "StrongPassword123!" })
    }), env
  });
  const accM2Json = await accM2Res.json();
  const tokM2 = accM2Json.token;
  const pMem2 = String(accM2Json.account.user_id).toUpperCase();
  assert.ok(tokL && tokM1 && tokM2);

  const crRes = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokL}` },
      body: JSON.stringify({ action: "create", player_id: pLead, gamertag: "FTLeader", emblem_fg: 195, target_edition: "faberce" })
    }), env: memEnv
  });
  assert.equal(crRes.status, 200);
  const crJson = await crRes.json();
  assert.equal(crJson.party.members[0].emblem_fg, 195);

  const j1Res = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokM1}` },
      body: JSON.stringify({ action: "join", player_id: pMem1, gamertag: "FTMem1", leader_player_id: pLead })
    }), env: memEnv
  });
  assert.equal(j1Res.status, 200);

  const j2Res = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokM2}` },
      body: JSON.stringify({ action: "join", player_id: pMem2, gamertag: "FTMem2", leader_player_id: pLead })
    }), env: memEnv
  });
  assert.equal(j2Res.status, 200);
  assert.equal((await j2Res.json()).party.members.length, 3);

  // Non-leader cannot set_edition (403)
  const badEdRes = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokM1}` },
      body: JSON.stringify({ action: "set_edition", player_id: pMem1, target_edition: "openforge" })
    }), env: memEnv
  });
  assert.equal(badEdRes.status, 403);

  // Leader sets edition + launches with required_packs
  const edRes = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokL}` },
      body: JSON.stringify({ action: "set_edition", player_id: pLead, target_edition: "openforge" })
    }), env: memEnv
  });
  assert.equal(edRes.status, 200);
  assert.equal((await edRes.json()).party.target_edition, "openforge");

  const lnRes = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokL}` },
      body: JSON.stringify({ action: "launch", player_id: pLead, target_edition: "openforge", join_token: "127.0.0.1:2305", required_packs: ["pack_a", "pack_b"] })
    }), env: memEnv
  });
  const lnJson = await lnRes.json();
  assert.equal(lnJson.party.launch_nonce, 1);
  assert.ok(lnJson.party.launch_ts > 0);
  assert.deepEqual(lnJson.party.required_packs, ["pack_a", "pack_b"]);

  // Leader kicks pMem2, then leaves -> automatic succession promotes pMem1!
  const kickRes = await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokL}` },
      body: JSON.stringify({ action: "kick", player_id: pLead, target_player_id: pMem2 })
    }), env: memEnv
  });
  assert.equal(kickRes.status, 200);
  assert.equal((await kickRes.json()).party.members.length, 2);

  await partyApi.onRequestPost({
    request: new Request("https://halostats.cc/api/party", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${tokL}` },
      body: JSON.stringify({ action: "leave", player_id: pLead })
    }), env: memEnv
  });
  const afterLeave = await partyApi.onRequestGet({
    request: new Request(`https://halostats.cc/api/party?player_id=${pMem1}`),
    env: memEnv
  });
  const afterJson = await afterLeave.json();
  assert.equal(afterJson.party.leader_player_id, pMem1);
  assert.equal(afterJson.party.members.length, 1);
}

// --- SUITE 17: /api/themes Community Overlay Themes Moderation & Caps ---
console.log("17. Testing /api/themes submission validation, 15MB cap & admin review...");
{
  const memEnv = {};
  const userRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "theme_author_17", profile_name: "ThemeAuthor", password: "StrongPassword123!" })
    }), env
  });
  const userTok = (await userRes.json()).token;

  const admRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "theme_admin_17", profile_name: "ThemeAdmin", password: "StrongPassword123!" })
    }), env
  });
  const admTok = (await admRes.json()).token;
  const admAcc = await security.resolveAccountByToken(env, admTok);
  admAcc.is_admin = 1;

  const validSha = "a".repeat(64);
  const validUrl = "https://github.com/SutlabSol/CommunityThemes/releases/download/v1.0/reach_nobles.zip";

  // Reserved stock theme rejected (400)
  const resvRes = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${userTok}` },
      body: JSON.stringify({ action: "submit", theme_id: "halo_ce_classic", title: "Fake", download_url: validUrl, sha256: validSha, size_bytes: 1024 })
    }), env: memEnv
  });
  assert.equal(resvRes.status, 400);

  // > 15 MB rejected (400)
  const bigRes = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${userTok}` },
      body: JSON.stringify({ action: "submit", theme_id: "reach_nobles", title: "Too Big", download_url: validUrl, sha256: validSha, size_bytes: 15 * 1024 * 1024 + 1 })
    }), env: memEnv
  });
  assert.equal(bigRes.status, 400);

  // Non-GitHub or non-.zip rejected (400)
  const badUrlRes = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${userTok}` },
      body: JSON.stringify({ action: "submit", theme_id: "reach_nobles", title: "Evil Link", download_url: "https://evil.example/theme.exe", sha256: validSha, size_bytes: 2048 })
    }), env: memEnv
  });
  assert.equal(badUrlRes.status, 400);

  // Valid submit enters pending queue (not yet in public approved list)
  const subRes = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${userTok}` },
      body: JSON.stringify({ action: "submit", theme_id: "reach_nobles", title: "Reach Noble", version: "1.2.0", download_url: validUrl, sha256: validSha, size_bytes: 204800, primary_color: "#7DD3FC", accent_color: "#F59E0B" })
    }), env: memEnv
  });
  assert.equal(subRes.status, 200);
  assert.equal((await subRes.json()).status, "pending");

  const pubBefore = await (await themesApi.onRequestGet({
    request: new Request("https://halostats.cc/api/themes"), env: memEnv
  })).json();
  assert.equal(pubBefore.themes.length, 0);

  // Non-admin review rejected (403)
  const nonAdmRev = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${userTok}` },
      body: JSON.stringify({ action: "review", theme_id: "reach_nobles", decision: "approved" })
    }), env: memEnv
  });
  assert.equal(nonAdmRev.status, 403);

  // Admin review approves -> appears publicly & record_install increments count
  const admRev = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${admTok}` },
      body: JSON.stringify({ action: "review", theme_id: "reach_nobles", decision: "approved", review_notes: "Clean" })
    }), env: memEnv
  });
  assert.equal(admRev.status, 200);

  const instRes = await themesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/themes", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${userTok}` },
      body: JSON.stringify({ action: "record_install", theme_id: "reach_nobles" })
    }), env: memEnv
  });
  assert.equal(instRes.status, 200);
  assert.equal((await instRes.json()).install_count, 1);

  const pubAfter = await (await themesApi.onRequestGet({
    request: new Request("https://halostats.cc/api/themes"), env: memEnv
  })).json();
  assert.equal(pubAfter.themes.length, 1);
  assert.equal(pubAfter.themes[0].theme_id, "reach_nobles");
  assert.equal(pubAfter.themes[0].install_count, 1);
}

// --- SUITE 18: /api/lobbies Live Lobbies, Required Packs, Private Visibility & LFG Beacons ---
console.log("18. Testing /api/lobbies host_heartbeat, edition filter, required_packs, private & lfg_post...");
{
  const memEnv = {};
  const accRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "lobby_host_18", profile_name: "LobbyHost", password: "StrongPassword123!" })
    }), env
  });
  const accJson = await accRes.json();
  const hostTok = accJson.token;
  const hostPid = String(accJson.account.user_id).toUpperCase();
  assert.ok(hostTok && hostPid);

  const privRes = await statsApi.onRequestPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "register", username: "priv_host_18", profile_name: "PrivHost", password: "StrongPassword123!" })
    }), env
  });
  const privJson = await privRes.json();
  const privTok = privJson.token;
  const privPid = String(privJson.account.user_id).toUpperCase();
  assert.ok(privTok && privPid);

  // Public lobby with required_packs
  const hbRes = await lobbiesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/lobbies", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${hostTok}` },
      body: JSON.stringify({
        action: "host_heartbeat",
        player_id: hostPid,
        gamertag: "LobbyHost",
        edition: "faberce",
        title: "Forged Blood Gulch",
        map_name: "Blood Gulch",
        gametype: "CTF",
        players: 4,
        max_players: 16,
        required_packs: ["reach_props"],
        connect_token: "127.0.0.1:2302",
        is_private: 0
      })
    }), env: memEnv
  });
  assert.equal(hbRes.status, 200);

  // Private lobby must remain hidden from public GET /api/lobbies
  const privHb = await lobbiesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/lobbies", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${privTok}` },
      body: JSON.stringify({
        action: "host_heartbeat",
        player_id: privPid,
        gamertag: "PrivHost",
        edition: "faberce",
        title: "Secret Scrim",
        is_private: 1
      })
    }), env: memEnv
  });
  assert.equal(privHb.status, 200);

  const gFaber = await (await lobbiesApi.onRequestGet({
    request: new Request("https://halostats.cc/api/lobbies?edition=faberce"), env: memEnv
  })).json();
  assert.equal(gFaber.lobbies.length, 1);
  assert.equal(gFaber.lobbies[0].title, "Forged Blood Gulch");
  assert.deepEqual(gFaber.lobbies[0].required_packs, ["reach_props"]);

  const gSpv3 = await (await lobbiesApi.onRequestGet({
    request: new Request("https://halostats.cc/api/lobbies?edition=spv3"), env: memEnv
  })).json();
  assert.equal(gSpv3.lobbies.length, 0);

  // LFG Beacon
  const lfgRes = await lobbiesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/lobbies", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${hostTok}` },
      body: JSON.stringify({ action: "lfg_post", player_id: hostPid, gamertag: "LobbyHost", edition: "faberce", message: "Need 3 for CTF", slots_needed: 3 })
    }), env: memEnv
  });
  assert.equal(lfgRes.status, 200);
  const gAfterLfg = await (await lobbiesApi.onRequestGet({
    request: new Request("https://halostats.cc/api/lobbies"), env: memEnv
  })).json();
  assert.equal(gAfterLfg.lfg.length, 1);
  assert.equal(gAfterLfg.lfg[0].message, "Need 3 for CTF");

  // Close lobby removes it
  const closeRes = await lobbiesApi.onRequestPost({
    request: new Request("https://halostats.cc/api/lobbies", {
      method: "POST", headers: { "Content-Type": "application/json", Authorization: `Bearer ${hostTok}` },
      body: JSON.stringify({ action: "host_close", player_id: hostPid })
    }), env: memEnv
  });
  assert.equal(closeRes.status, 200);
  const gClosed = await (await lobbiesApi.onRequestGet({
    request: new Request("https://halostats.cc/api/lobbies"), env: memEnv
  })).json();
  assert.equal(gClosed.lobbies.length, 0);
}

console.log("ALL HALOSTATS-WEB v4.7.1 SECURITY, ED25519, PRIVACY, SOCIAL, SEASONS, LOCKER, PARTY, THEMES & LOBBIES TESTS PASSED!");
