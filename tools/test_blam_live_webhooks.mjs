/**
 * Automated tests for /api/blam-live/match and /api/blam-live/pgcr
 * Covers pure-memory mode, mock D1 mode, auth failure modes, validation,
 * idempotent deduplication, and live loopback integration with FaberBlamLive.
 */

import assert from "node:assert/strict";
import http from "node:http";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const TOOLS_DIR = path.dirname(fileURLToPath(import.meta.url));
const WEB_ROOT = path.resolve(TOOLS_DIR, "../web/faberlive");
const BRIDGE_PATH = path.resolve(TOOLS_DIR, "../../../FaberBlamLive/src/services/halostats_bridge.mjs");

const matchApi = await import(pathToFileURL(path.join(WEB_ROOT, "functions/api/blam-live/match.js")).href);
const pgcrApi = await import(pathToFileURL(path.join(WEB_ROOT, "functions/api/blam-live/pgcr.js")).href);
const { createHalostatsBridge } = await import(pathToFileURL(BRIDGE_PATH).href);

const TOKEN = "test-webhook-secret-9988";
const SAMPLE_SHA = "a".repeat(64);
const SAMPLE_SHA_2 = "b".repeat(64);

function createMockD1() {
  const matches = [];
  const pgcrs = [];
  const buckets = new Map();

  function makeStmt(sql, bound = []) {
    const s = sql.replace(/\s+/g, " ").trim();
    return {
      bind(...args) {
        return makeStmt(sql, args);
      },
      async run() {
        if (s.startsWith("CREATE TABLE") || s.startsWith("CREATE INDEX") || s.startsWith("ALTER TABLE")) {
          return { success: true, meta: { changes: 0 } };
        }
        if (s.startsWith("INSERT OR REPLACE INTO rate_limit_buckets")) {
          buckets.set(bound[0], { count: 1, reset_at: bound[1] });
          return { success: true, meta: { changes: 1 } };
        }
        if (s.startsWith("UPDATE rate_limit_buckets SET count = count + 1")) {
          const b = buckets.get(bound[0]);
          if (b) b.count += 1;
          return { success: true, meta: { changes: b ? 1 : 0 } };
        }
        if (s.startsWith("INSERT OR IGNORE INTO blam_live_matches")) {
          const [title_key, game_id, session_id, updated_stats, updated_ratings, ratings_json, created_at] = bound;
          if (matches.some((r) => r.title_key === title_key && r.session_id === session_id)) {
            return { success: true, meta: { changes: 0 } };
          }
          matches.unshift({ title_key, game_id, session_id, updated_stats, updated_ratings, ratings_json, created_at });
          return { success: true, meta: { changes: 1 } };
        }
        if (s.startsWith("INSERT OR IGNORE INTO blam_live_pgcrs")) {
          const [title_key, game_id, sha256, byte_length, hopper_id, player_count, created_at] = bound;
          if (pgcrs.some((r) => r.title_key === title_key && r.sha256 === sha256)) {
            return { success: true, meta: { changes: 0 } };
          }
          pgcrs.unshift({ title_key, game_id, sha256, byte_length, hopper_id, player_count, created_at });
          return { success: true, meta: { changes: 1 } };
        }
        return { success: true, meta: { changes: 0 } };
      },
      async first() {
        if (s.startsWith("SELECT count, reset_at FROM rate_limit_buckets")) {
          return buckets.get(bound[0]) || null;
        }
        return null;
      },
      async all() {
        if (s.includes("FROM blam_live_matches")) {
          const filtered = s.includes("WHERE title_key = ?1")
            ? matches.filter((r) => r.title_key === bound[0]).slice(0, bound[1])
            : matches.slice(0, bound[0]);
          return { results: filtered };
        }
        if (s.includes("FROM blam_live_pgcrs")) {
          const filtered = s.includes("WHERE title_key = ?1")
            ? pgcrs.filter((r) => r.title_key === bound[0]).slice(0, bound[1])
            : pgcrs.slice(0, bound[0]);
          return { results: filtered };
        }
        return { results: [] };
      }
    };
  }

  return {
    prepare(sql) {
      return makeStmt(sql);
    },
    async batch(stmts) {
      const out = [];
      for (const st of stmts) out.push(await st.run());
      return out;
    }
  };
}

function makeReq(url, { method = "GET", headers = {}, body = undefined } = {}) {
  return new Request(url, { method, headers, body });
}

async function runSuite(label, env) {
  // 1. Fail closed 503 when token is missing
  {
    const noTokEnv = { ...env, BLAM_LIVE_WEBHOOK_TOKEN: "" };
    const r1 = await matchApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/match", {
        method: "POST",
        body: JSON.stringify({ titleKey: "halo3", sessionId: "00112233:44556677" })
      }),
      env: noTokEnv
    });
    assert.equal(r1.status, 503, `${label}: match 503 when unconfigured`);
    const r2 = await pgcrApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/pgcr", {
        method: "POST",
        body: JSON.stringify({ titleKey: "halo3", sha256: SAMPLE_SHA })
      }),
      env: noTokEnv
    });
    assert.equal(r2.status, 503, `${label}: pgcr 503 when unconfigured`);
  }

  // 2. 401 when missing or wrong bearer token
  {
    const r1 = await matchApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/match", {
        method: "POST",
        headers: { Authorization: "Bearer wrong-token" },
        body: JSON.stringify({ titleKey: "halo3", sessionId: "00112233:44556677" })
      }),
      env
    });
    assert.equal(r1.status, 401, `${label}: match 401 bad token`);
    const r2 = await pgcrApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/pgcr", {
        method: "POST",
        body: JSON.stringify({ titleKey: "halo3", sha256: SAMPLE_SHA })
      }),
      env
    });
    assert.equal(r2.status, 401, `${label}: pgcr 401 missing token`);
  }

  // 3. 400 on malformed JSON / invalid fields
  {
    const authHdr = { Authorization: `Bearer ${TOKEN}`, "Content-Type": "application/json" };
    const badJson = await matchApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/match", { method: "POST", headers: authHdr, body: "{bad" }),
      env
    });
    assert.equal(badJson.status, 400, `${label}: match 400 bad JSON`);
    const badSid = await matchApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/match", {
        method: "POST",
        headers: authHdr,
        body: JSON.stringify({ titleKey: "halo3", sessionId: "" })
      }),
      env
    });
    assert.equal(badSid.status, 400, `${label}: match 400 missing sessionId`);
    const badSha = await pgcrApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/pgcr", {
        method: "POST",
        headers: authHdr,
        body: JSON.stringify({ titleKey: "halo3", sha256: "not-a-sha" })
      }),
      env
    });
    assert.equal(badSha.status, 400, `${label}: pgcr 400 invalid sha256`);
  }

  // 4. Valid POST + idempotent duplicate POST
  {
    const authHdr = { Authorization: `Bearer ${TOKEN}`, "Content-Type": "application/json" };
    const matchBody = JSON.stringify({
      titleKey: "halo3",
      sessionId: `AA00BB11:${label}`,
      updatedStats: 4,
      updatedRatings: 2,
      ratings: [{ xuid: "0009000000000001", mu: 25.5, sigma: 7.9, trueskill: 12 }]
    });
    const m1 = await matchApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/match", { method: "POST", headers: authHdr, body: matchBody }),
      env
    });
    assert.equal(m1.status, 200);
    const j1 = await m1.json();
    assert.equal(j1.ok, true);
    assert.equal(j1.inserted, true);
    assert.equal(j1.duplicate, false);
    assert.equal(j1.game_id, "faberh3");

    const m2 = await matchApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/match", { method: "POST", headers: authHdr, body: matchBody }),
      env
    });
    assert.equal(m2.status, 200);
    const j2 = await m2.json();
    assert.equal(j2.inserted, false);
    assert.equal(j2.duplicate, true);

    const pgcrBody = JSON.stringify({
      titleKey: "odst",
      sha256: SAMPLE_SHA.toUpperCase(),
      byteLength: 4096,
      hopperId: 12,
      playerCount: 4
    });
    const p1 = await pgcrApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/pgcr", { method: "POST", headers: authHdr, body: pgcrBody }),
      env
    });
    assert.equal(p1.status, 200);
    const pj1 = await p1.json();
    assert.equal(pj1.inserted, true);
    assert.equal(pj1.sha256, SAMPLE_SHA);
    assert.equal(pj1.game_id, "faberodst");

    const p2 = await pgcrApi.onRequestPost({
      request: makeReq("https://halostats.cc/api/blam-live/pgcr", { method: "POST", headers: authHdr, body: pgcrBody }),
      env
    });
    assert.equal(p2.status, 200);
    assert.equal((await p2.json()).duplicate, true);

    // 5. GET filtering
    const gm = await matchApi.onRequestGet({
      request: makeReq("https://halostats.cc/api/blam-live/match?title=halo3&limit=10"),
      env
    });
    assert.equal(gm.status, 200);
    const gmj = await gm.json();
    assert.equal(gmj.ok, true);
    assert.ok(gmj.matches.some((x) => x.session_id === `AA00BB11:${label}`));

    const gp = await pgcrApi.onRequestGet({
      request: makeReq("https://halostats.cc/api/blam-live/pgcr?title=odst&limit=10"),
      env
    });
    assert.equal(gp.status, 200);
    const gpj = await gp.json();
    assert.equal(gpj.ok, true);
    assert.ok(gpj.pgcrs.some((x) => x.sha256 === SAMPLE_SHA));
  }
}

await runSuite("memory", { BLAM_LIVE_WEBHOOK_TOKEN: TOKEN });
await runSuite("d1", { DB: createMockD1(), BLAM_LIVE_WEBHOOK_TOKEN: TOKEN });

// 6. End-to-end loopback test with FaberBlamLive halostats_bridge.mjs
const d1Env = { DB: createMockD1(), BLAM_LIVE_WEBHOOK_TOKEN: TOKEN };
const srv = http.createServer(async (req, res) => {
  const chunks = [];
  for await (const ch of req) chunks.push(ch);
  const raw = Buffer.concat(chunks);
  const url = `http://127.0.0.1${req.url}`;
  const webReq = new Request(url, {
    method: req.method,
    headers: req.headers,
    body: req.method === "GET" || req.method === "HEAD" ? undefined : raw
  });
  let webRes;
  if (req.url.startsWith("/api/blam-live/match")) {
    webRes = req.method === "POST"
      ? await matchApi.onRequestPost({ request: webReq, env: d1Env })
      : await matchApi.onRequestGet({ request: webReq, env: d1Env });
  } else if (req.url.startsWith("/api/blam-live/pgcr")) {
    webRes = req.method === "POST"
      ? await pgcrApi.onRequestPost({ request: webReq, env: d1Env })
      : await pgcrApi.onRequestGet({ request: webReq, env: d1Env });
  } else {
    res.writeHead(404);
    res.end("not found");
    return;
  }
  const text = await webRes.text();
  res.writeHead(webRes.status, Object.fromEntries(webRes.headers.entries()));
  res.end(text);
});

await new Promise((resolve) => srv.listen(0, "127.0.0.1", resolve));
const { port } = srv.address();
try {
  const bridge = createHalostatsBridge({
    baseUrl: `http://127.0.0.1:${port}`,
    token: TOKEN,
    timeoutMs: 3000,
    version: "0.5.0"
  });
  bridge.notifyMatchFinalized({
    titleKey: "halo2",
    sessionId: "DEADBEEF:01020304",
    updatedStats: 6,
    updatedRatings: 4,
    ratings: [{ xuid: "0009000000000002", mu: 28.0, sigma: 6.5, trueskill: 15 }]
  });
  bridge.notifyPgcrUpload({
    titleKey: "halo2",
    sha256: SAMPLE_SHA_2,
    byteLength: 2048,
    hopperId: 3,
    playerCount: 8
  });
  await bridge.drain();
  const st = bridge.stats();
  assert.equal(st.sent, 2, `Expected 2 bridge sends, got ${JSON.stringify(st)}`);
  assert.equal(st.failed, 0);

  const gm = await (await fetch(`http://127.0.0.1:${port}/api/blam-live/match?title=halo2`)).json();
  assert.equal(gm.matches.length, 1);
  assert.equal(gm.matches[0].session_id, "DEADBEEF:01020304");
  assert.equal(gm.matches[0].game_id, "faberh2");

  const gp = await (await fetch(`http://127.0.0.1:${port}/api/blam-live/pgcr?title=halo2`)).json();
  assert.equal(gp.pgcrs.length, 1);
  assert.equal(gp.pgcrs[0].sha256, SAMPLE_SHA_2);
  assert.equal(gp.pgcrs[0].game_id, "faberh2");
} finally {
  await new Promise((resolve) => srv.close(resolve));
}

console.log("PASS: test_blam_live_webhooks (memory + d1 + FaberBlamLive bridge loopback)");
