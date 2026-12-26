import test from "node:test";
import assert from "node:assert/strict";

import { MEM_STORE, hmacSha256Hex, sha256Hex } from "../functions/_lib/security.js";
import { redactLogSnippet } from "../functions/_lib/bugs.js";
import { onRequestGet as bugsGet, onRequestPost as bugsPost } from "../functions/api/bugs.js";

function seedUser(userId, deviceId, username, isAdmin = 0) {
  const token = `tok_${userId}`;
  const acc = {
    user_id: userId,
    username,
    profile_name: username,
    primary_device_id: deviceId,
    is_admin: isAdmin,
    linked_devices: [{ device_id: deviceId, device_label: "Test PC" }]
  };
  MEM_STORE.accountsByUser.set(username.toLowerCase(), acc);
  MEM_STORE.accountsByToken.set(token, acc);
  return token;
}

function resetStores() {
  MEM_STORE.accountsByUser.clear();
  MEM_STORE.accountsByToken.clear();
  MEM_STORE.signingKeys.clear();
  MEM_STORE.bugReports = [];
}

function makeBearerReq(url, method = "GET", token = "", body = null) {
  const headers = { "Content-Type": "application/json" };
  if (token) headers.Authorization = `Bearer ${token}`;
  return new Request(url, {
    method,
    headers,
    body: body ? JSON.stringify(body) : undefined
  });
}

async function makeSignedReq(url, playerId, secretHex, bodyObj) {
  const rawBody = JSON.stringify(bodyObj);
  const ts = String(Math.floor(Date.now() / 1000));
  const bodyHash = await sha256Hex(rawBody);
  const canonical = `POST\n/api/bugs\n${ts}\n${playerId}\n${bodyHash}`;
  const sig = await hmacSha256Hex(secretHex, canonical);
  return new Request(url, {
    method: "POST",
    headers: {
      "Content-Type": "application/json",
      "X-Faber-Player": playerId,
      "X-Faber-Ts": ts,
      "X-Faber-Enroll": secretHex,
      "X-Faber-Sig": sig
    },
    body: rawBody
  });
}

test("unauthenticated GET/POST /api/bugs rejected with 401", async () => {
  resetStores();
  const r1 = await bugsGet({ request: new Request("https://halostats.cc/api/bugs"), env: {} });
  assert.equal(r1.status, 401);
  const r2 = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", "", {
      action: "submit", product: "faberce", title: "Valid bug title", description: "This is a valid bug description."
    }),
    env: {}
  });
  assert.equal(r2.status, 401);
});

test("third-party clients rejected with HTTP 400 and upstream redirect URL", async () => {
  resetStores();
  const tok = seedUser("U_TP", "FBR-TP-0001", "Spartan");
  const cases = [
    ["opence", "https://github.com/OpenCommunityEdition/OpenCE/issues"],
    ["content_evolved", "https://github.com/Watanoge/halo-content-evolved/issues"],
    ["chupathingy", "https://github.com/ChupathingyCE/chupathingyce/issues"],
    ["mantlecs", ""],
    ["custom", ""]
  ];
  for (const [product, expectedUrl] of cases) {
    const res = await bugsPost({
      request: makeBearerReq("https://halostats.cc/api/bugs", "POST", tok, {
        action: "submit",
        product,
        category: "crash",
        title: `Crash in ${product}`,
        description: `Testing that ${product} is strictly excluded from our tracker.`
      }),
      env: {}
    });
    assert.equal(res.status, 400, `${product} must return 400`);
    const data = await res.json();
    assert.equal(data.ok, false);
    assert.equal(data.third_party, true);
    assert.equal(data.upstream_url, expectedUrl);
  }
  assert.equal(MEM_STORE.bugReports.length, 0, "Zero third-party rows may be inserted");
});

test("signed desktop client submission succeeds and redacts PII/secrets", async () => {
  resetStores();
  const pid = "FBR-SIGN-9901";
  const secret = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  const req = await makeSignedReq("https://halostats.cc/api/bugs", pid, secret, {
    action: "submit",
    player_id: pid,
    gamertag: "NobleSix",
    product: "faberhr",
    category: "networking",
    severity: "high",
    title: "Stale session after RLV1 disconnect",
    description: "Server browser still displays a disconnected host for ~25 seconds.",
    repro_steps: "1. Host lobby\n2. Kill host\n3. Refresh",
    client_version: "FaberHR v0.3.0",
    source: "desktop",
    log_excerpt: "Path: C:\\Users\\LeviB\\AppData\\Local\\FaberOnline\\log.txt\nAuthorization: Bearer super_secret_tok\nX-Faber-Enroll: abc123def456\nFBR-SIGN-9901:deadbeefcafebabe0123"
  });
  const res = await bugsPost({ request: req, env: {} });
  assert.equal(res.status, 200);
  const data = await res.json();
  assert.equal(data.ok, true);
  assert.match(data.bug_id, /^bug_[0-9a-f]{12}$/);
  assert.equal(data.product, "faberhr");
  assert.equal(MEM_STORE.bugReports.length, 1);

  const saved = MEM_STORE.bugReports[0].log_excerpt;
  assert.ok(!saved.includes("LeviB"), "Windows username must be redacted");
  assert.ok(saved.includes("C:\\Users\\<USER>"));
  assert.ok(!saved.includes("super_secret_tok"), "Bearer token must be redacted");
  assert.ok(!saved.includes("abc123def456"), "X-Faber-Enroll must be redacted");
  assert.ok(!saved.includes("deadbeefcafebabe0123"), "Identity secret must be redacted");
});

test("redactLogSnippet caps output at 4096 chars", () => {
  const long = "A".repeat(6000) + "TAIL_MARKER";
  const out = redactLogSnippet(long);
  assert.equal(out.length, 4096);
  assert.ok(out.endsWith("TAIL_MARKER"));
});

test("rate limits: duplicate title within 1h and >5 reports per 24h return 429", async () => {
  resetStores();
  const tok = seedUser("U_RL", "FBR-RL-0001", "RateTester");
  const first = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", tok, {
      action: "submit", product: "faberce", title: "Unique bug title 0",
      description: "Detailed description number zero for testing."
    }),
    env: {}
  });
  assert.equal(first.status, 200);

  const dup = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", tok, {
      action: "submit", product: "faberce", title: "unique bug title 0",
      description: "Duplicate submission should be blocked within 1h."
    }),
    env: {}
  });
  assert.equal(dup.status, 429);

  for (let i = 1; i <= 4; i++) {
    const ok = await bugsPost({
      request: makeBearerReq("https://halostats.cc/api/bugs", "POST", tok, {
        action: "submit", product: "faberce", title: `Unique bug title ${i}`,
        description: `Detailed description number ${i} for daily limit test.`
      }),
      env: {}
    });
    assert.equal(ok.status, 200);
  }
  const sixth = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", tok, {
      action: "submit", product: "faberce", title: "Unique bug title 5",
      description: "Sixth submission within 24 hours must be blocked."
    }),
    env: {}
  });
  assert.equal(sixth.status, 429);
});

test("user ticket visibility and admin-only triage updates", async () => {
  resetStores();
  const userTok = seedUser("U_NORM", "FBR-NORM-11", "PlayerOne", 0);
  const adminTok = seedUser("U_ADM", "FBR-ADM-99", "AdminOne", 1);

  const subRes = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", userTok, {
      action: "submit", product: "openforge", category: "ui", severity: "normal",
      title: "Bake progress bar stalls at 84%",
      description: "UI progress stalls during final bake pass even though it finishes.",
      source: "web"
    }),
    env: {}
  });
  const { bug_id } = await subRes.json();

  // Non-admin cannot update status
  const deny = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", userTok, {
      action: "update_status", bug_id, status: "fixed", admin_notes: "nope"
    }),
    env: {}
  });
  assert.equal(deny.status, 403);

  // Admin lists & filters
  const admList = await bugsGet({
    request: makeBearerReq("https://halostats.cc/api/bugs?status=open&product=openforge", "GET", adminTok),
    env: {}
  });
  const admData = await admList.json();
  assert.equal(admData.is_admin, true);
  assert.equal(admData.bugs.length, 1);
  assert.equal(admData.counts.open, 1);
  assert.equal(admData.counts.by_product.openforge, 1);

  // Admin resolves with note
  const upd = await bugsPost({
    request: makeBearerReq("https://halostats.cc/api/bugs", "POST", adminTok, {
      action: "update_status", bug_id, status: "fixed", admin_notes: "Fixed in OpenForge v1.38.5"
    }),
    env: {}
  });
  assert.equal(upd.status, 200);

  // Reporter sees updated status & admin note in my_bugs
  const mineRes = await bugsGet({
    request: makeBearerReq("https://halostats.cc/api/bugs", "GET", userTok),
    env: {}
  });
  const mineData = await mineRes.json();
  assert.equal(mineData.is_admin, false);
  assert.equal(mineData.my_bugs.length, 1);
  assert.equal(mineData.my_bugs[0].status, "fixed");
  assert.equal(mineData.my_bugs[0].admin_notes, "Fixed in OpenForge v1.38.5");
});
