// SPDX-License-Identifier: MIT
// Unit tests for halostats.cc /api/blam-live/{ticket,pgcr,match,lobbies} using an in-memory SQLite D1 shim.

import test from 'node:test';
import assert from 'node:assert/strict';
import { DatabaseSync } from 'node:sqlite';
import { fileURLToPath } from 'node:url';
import { resolve } from 'node:path';

const WEB = resolve(fileURLToPath(new URL('../web/faberlive/functions', import.meta.url)));

const { onRequestPost: ticketPost } = await import(`file:///${WEB}/api/blam-live/ticket.js`.replace(/\\/g, '/'));
const { onRequestPost: pgcrPost } = await import(`file:///${WEB}/api/blam-live/pgcr.js`.replace(/\\/g, '/'));
const { onRequestPost: matchPost } = await import(`file:///${WEB}/api/blam-live/match.js`.replace(/\\/g, '/'));
const { onRequestPost: lobbiesPost } = await import(`file:///${WEB}/api/blam-live/lobbies.js`.replace(/\\/g, '/'));
const { onRequestGet: lobbiesGet } = await import(`file:///${WEB}/api/lobbies.js`.replace(/\\/g, '/'));
const { deriveXuidFromPlayerId } = await import(`file:///${WEB}/_lib/blam_live.js`.replace(/\\/g, '/'));
const { createAccountSession } = await import(`file:///${WEB}/_lib/security.js`.replace(/\\/g, '/'));

function createD1Shim() {
  const sqlite = new DatabaseSync(':memory:');
  sqlite.exec(`
    CREATE TABLE IF NOT EXISTS user_accounts (
      user_id TEXT PRIMARY KEY,
      username TEXT UNIQUE NOT NULL,
      profile_name TEXT NOT NULL,
      password_hash TEXT NOT NULL,
      session_token TEXT DEFAULT '',
      is_admin INTEGER DEFAULT 0,
      created_at TEXT DEFAULT (datetime('now'))
    );
    CREATE TABLE IF NOT EXISTS user_linked_devices (
      device_id TEXT PRIMARY KEY,
      user_id TEXT NOT NULL,
      device_label TEXT DEFAULT '',
      linked_at TEXT DEFAULT (datetime('now'))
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
  `);

  function wrapStmt(sql, params = []) {
    return {
      bind(...args) {
        return wrapStmt(sql, args);
      },
      async first() {
        return sqlite.prepare(sql).get(...params) ?? null;
      },
      async all() {
        return { results: sqlite.prepare(sql).all(...params) };
      },
      async run() {
        const info = sqlite.prepare(sql).run(...params);
        return { meta: { changes: Number(info.changes ?? 0) } };
      },
    };
  }

  return {
    sqlite,
    prepare(sql) {
      return wrapStmt(sql);
    },
    async batch(stmts) {
      const out = [];
      for (const s of stmts) out.push(await s.run());
      return out;
    },
  };
}

function makeReq(url, { method = 'POST', headers = {}, body = undefined } = {}) {
  const init = { method, headers: { 'CF-Connecting-IP': '198.51.100.10', ...headers } };
  if (body !== undefined) {
    init.body = JSON.stringify(body);
    init.headers['Content-Type'] = 'application/json';
  }
  return new Request(url, init);
}

test('blam-live Pages Functions fail closed (503) without secrets and reject bad tokens (401)', async () => {
  const db = createD1Shim();
  const envEmpty = { DB: db };
  assert.equal((await ticketPost({ request: makeReq('https://halostats.cc/api/blam-live/ticket', { body: {} }), env: envEmpty })).status, 503);
  assert.equal((await pgcrPost({ request: makeReq('https://halostats.cc/api/blam-live/pgcr', { body: {} }), env: envEmpty })).status, 503);
  assert.equal((await matchPost({ request: makeReq('https://halostats.cc/api/blam-live/match', { body: {} }), env: envEmpty })).status, 503);
  assert.equal((await lobbiesPost({ request: makeReq('https://halostats.cc/api/blam-live/lobbies', { body: {} }), env: envEmpty })).status, 503);

  const envArmed = { DB: db, BLAM_LIVE_WEBHOOK_TOKEN: 'wh-secret', BLAM_LIVE_TICKET_SECRET: 'tk-secret' };
  assert.equal((await ticketPost({ request: makeReq('https://halostats.cc/api/blam-live/ticket', { body: {} }), env: envArmed })).status, 401);
  assert.equal((await pgcrPost({ request: makeReq('https://halostats.cc/api/blam-live/pgcr', { body: {} }), env: envArmed })).status, 401);
  assert.equal((await matchPost({ request: makeReq('https://halostats.cc/api/blam-live/match', { body: {} }), env: envArmed })).status, 401);
  assert.equal((await lobbiesPost({ request: makeReq('https://halostats.cc/api/blam-live/lobbies', { body: {} }), env: envArmed })).status, 401);
});

test('Full D1 cycle: ticket -> xuid link -> lobbies -> pgcr (idempotent + anti-grief) -> MM-only TrueSkill', async () => {
  const db = createD1Shim();
  const env = {
    DB: db,
    BLAM_LIVE_WEBHOOK_TOKEN: 'wh-secret-32byte',
    BLAM_LIVE_TICKET_SECRET: 'tk-secret-32byte',
  };

  // Seed 2 linked accounts
  db.sqlite.prepare("INSERT INTO user_accounts (user_id, username, profile_name, password_hash) VALUES ('u1', 'chief', 'Master Chief', 'x')").run();
  db.sqlite.prepare("INSERT INTO user_linked_devices (device_id, user_id) VALUES ('SPARTAN117', 'u1')").run();
  db.sqlite.prepare("INSERT INTO user_accounts (user_id, username, profile_name, password_hash) VALUES ('u2', 'arbiter', 'Arbiter', 'x')").run();
  db.sqlite.prepare("INSERT INTO user_linked_devices (device_id, user_id) VALUES ('ARBITER001', 'u2')").run();
  await createAccountSession(env, { user_id: 'u1', username: 'chief', profile_name: 'Master Chief', linked_devices: [{ device_id: 'SPARTAN117' }] }, 'tok_u1');
  await createAccountSession(env, { user_id: 'u2', username: 'arbiter', profile_name: 'Arbiter', linked_devices: [{ device_id: 'ARBITER001' }] }, 'tok_u2');

  // 1. Mint tickets
  const t1Res = await ticketPost({
    request: makeReq('https://halostats.cc/api/blam-live/ticket', {
      headers: { Authorization: 'Bearer tok_u1' },
      body: { player_id: 'SPARTAN117', gamertag: 'Master Chief' },
    }),
    env,
  });
  assert.equal(t1Res.status, 200);
  const t1 = await t1Res.json();
  assert.equal(t1.xuid, deriveXuidFromPlayerId('SPARTAN117').toString());
  assert.ok(t1.ticket.startsWith('v1.'));

  const t2Res = await ticketPost({
    request: makeReq('https://halostats.cc/api/blam-live/ticket', {
      headers: { Authorization: 'Bearer tok_u2' },
      body: { player_id: 'ARBITER001', gamertag: 'Arbiter' },
    }),
    env,
  });
  const t2 = await t2Res.json();

  // 2. Mirror lobby -> visible in GET /api/lobbies without host IP
  const lbRes = await lobbiesPost({
    request: makeReq('https://halostats.cc/api/blam-live/lobbies', {
      headers: { Authorization: 'Bearer wh-secret-32byte' },
      body: {
        action: 'upsert',
        titleKey: 'halo2',
        sessionId: '8011223344556677',
        hostGamertag: 'Master Chief',
        mapName: 'Lockout',
        gametype: 'Team Slayer',
        players: 2,
        maxPlayers: 8,
        transport: 'direct',
      },
    }),
    env,
  });
  assert.equal(lbRes.status, 200);
  const listRes = await lobbiesGet({ request: makeReq('https://halostats.cc/api/lobbies', { method: 'GET' }), env });
  const listJson = await listRes.json();
  assert.equal(listJson.lobbies.length, 1);
  assert.equal(listJson.lobbies[0].edition, 'faberh2');
  assert.equal(listJson.lobbies[0].connect_token, 'blamlive://8011223344556677');

  // 3. Forged/unverified PGCR must ingest 0 players
  const forgeRes = await pgcrPost({
    request: makeReq('https://halostats.cc/api/blam-live/pgcr', {
      headers: { Authorization: 'Bearer wh-secret-32byte' },
      body: {
        titleKey: 'halo2',
        sha256: '1'.repeat(64),
        durationSec: 300,
        verifiedParticipant: false,
        plausible: true,
        players: [{ xuid: t1.xuid, gamertag: 'Master Chief', kills: 50, deaths: 0, won: true }],
      },
    }),
    env,
  });
  assert.equal((await forgeRes.json()).ingested_players, 0);

  // 4. Valid PGCR populates match_history + game_profiles + credit_ledger; duplicate is idempotent
  const validPgcr = {
    titleKey: 'halo2',
    sha256: '2'.repeat(64),
    matchFingerprint: '3'.repeat(64),
    hopperId: 1,
    playerCount: 2,
    durationSec: 360,
    mapName: 'Lockout',
    gametype: 'Team Slayer',
    verifiedParticipant: true,
    plausible: true,
    players: [
      { xuid: t1.xuid, gamertag: 'Master Chief', kills: 20, deaths: 8, assists: 5, headshots: 10, score: 20, won: true, medals: { double_kill: 2, killing_spree: 1 }, weapons: { battle_rifle: 15 } },
      { xuid: t2.xuid, gamertag: 'Arbiter', kills: 8, deaths: 20, assists: 2, headshots: 3, score: 8, won: false, medals: {}, weapons: { plasma_rifle: 5 } },
    ],
  };
  const p1Res = await pgcrPost({ request: makeReq('https://halostats.cc/api/blam-live/pgcr', { headers: { Authorization: 'Bearer wh-secret-32byte' }, body: validPgcr }), env });
  const p1Json = await p1Res.json();
  assert.equal(p1Json.ingested_players, 2);
  assert.ok(p1Json.credits_granted > 0);

  // Byte-tweaked replay with SAME matchFingerprint must NOT double-credit!
  const replay = { ...validPgcr, sha256: '4'.repeat(64) };
  const pDupRes = await pgcrPost({ request: makeReq('https://halostats.cc/api/blam-live/pgcr', { headers: { Authorization: 'Bearer wh-secret-32byte' }, body: replay }), env });
  const pDupJson = await pDupRes.json();
  assert.equal(pDupJson.ingested_players, 0);
  assert.equal(pDupJson.credits_granted, 0);

  // 5. Custom Game (usesMatchmaking: false) must NOT update TrueSkill; Matchmaking DOES
  const cgMatch = await matchPost({
    request: makeReq('https://halostats.cc/api/blam-live/match', {
      headers: { Authorization: 'Bearer wh-secret-32byte' },
      body: {
        titleKey: 'halo2',
        sessionId: '8000000000000001',
        usesMatchmaking: false,
        ratings: [
          { xuid: t1.xuid, skill: 50, mu: 45, sigma: 2, leaderboardId: 0 },
          { xuid: t2.xuid, skill: 1, mu: 5, sigma: 2, leaderboardId: 0 },
        ],
      },
    }),
    env,
  });
  assert.equal((await cgMatch.json()).profiles_updated, 0);

  const mmMatch = await matchPost({
    request: makeReq('https://halostats.cc/api/blam-live/match', {
      headers: { Authorization: 'Bearer wh-secret-32byte' },
      body: {
        titleKey: 'halo2',
        sessionId: '8000000000000002',
        usesMatchmaking: true,
        ratings: [
          { xuid: t1.xuid, skill: 18, mu: 28.5, sigma: 6.2, leaderboardId: 0 },
          { xuid: t2.xuid, skill: 12, mu: 21.5, sigma: 6.2, leaderboardId: 0 },
        ],
      },
    }),
    env,
  });
  assert.equal((await mmMatch.json()).profiles_updated, 2);

  const gp1 = db.sqlite.prepare("SELECT stats_json FROM game_profiles WHERE player_id = 'SPARTAN117' AND game_id = 'faberh2'").get();
  const st1 = JSON.parse(gp1.stats_json);
  assert.equal(st1.trueskill_highest, 18);
  assert.equal(st1.medals.double_kill, 2);
});
