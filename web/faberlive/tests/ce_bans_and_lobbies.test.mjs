import test from "node:test";
import assert from "node:assert/strict";
import { onRequestGet as getBans } from "../functions/api/blam-live/bans.js";
import { onRequestOptions as optLobbies, onRequestDelete as delLobbies } from "../functions/api/lobbies.js";
import { MEM_STORE } from "../functions/_lib/security.js";
import { webcrypto } from "node:crypto";

test("GET /api/blam-live/bans returns 503 when signing seed is missing", async () => {
  const req = new Request("https://halostats.cc/api/blam-live/bans");
  const res = await getBans({ request: req, env: {} });
  assert.equal(res.status, 503);
});

test("GET /api/blam-live/bans emits valid Ed25519 signature verifiable with raw pubkey", async () => {
  const pair = await webcrypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
  const pkcs8 = new Uint8Array(await webcrypto.subtle.exportKey("pkcs8", pair.privateKey));
  const seed = pkcs8.slice(pkcs8.length - 32);
  const seedHex = Array.from(seed).map((b) => b.toString(16).padStart(2, "0")).join("");
  const rawPub = new Uint8Array(await webcrypto.subtle.exportKey("raw", pair.publicKey));

  const req = new Request("https://halostats.cc/api/blam-live/bans");
  const res = await getBans({ request: req, env: { BLAM_LIVE_BANLIST_SIGNING_SEED: seedHex } });
  assert.equal(res.status, 200);
  const data = await res.json();
  assert.equal(data.ok, true);
  assert.equal(data.alg, "ed25519");
  assert.equal(typeof data.payload, "string");
  assert.match(data.sig_hex, /^[0-9a-f]{128}$/);

  const sigBytes = new Uint8Array(data.sig_hex.match(/.{2}/g).map((h) => parseInt(h, 16)));
  const pubKey = await webcrypto.subtle.importKey("raw", rawPub, { name: "Ed25519" }, false, ["verify"]);
  const ok = await webcrypto.subtle.verify("Ed25519", pubKey, sigBytes, new TextEncoder().encode(data.payload));
  assert.equal(ok, true);
});

test("GET /api/blam-live/bans filters MEM_STORE active bans, drops expired and raw IPs", async () => {
  const pair = await webcrypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
  const pkcs8 = new Uint8Array(await webcrypto.subtle.exportKey("pkcs8", pair.privateKey));
  const seedHex = Array.from(pkcs8.slice(pkcs8.length - 32)).map((b) => b.toString(16).padStart(2, "0")).join("");
  const rawPub = new Uint8Array(await webcrypto.subtle.exportKey("raw", pair.publicKey));
  const now = Math.floor(Date.now() / 1000);
  const prev = MEM_STORE.moderationActions.slice();
  MEM_STORE.moderationActions.length = 0;
  MEM_STORE.moderationActions.push(
    { action_id: "b_ok", target_id: "fbr-ban01", action_type: "ban", reason: "cheating", active: 1, expires_at: 0 },
    { action_id: "b_exp", target_id: "fbr-old02", action_type: "ban", reason: "expired", active: 1, expires_at: now - 60 },
    { action_id: "b_ip", target_id: "203.0.113.55", action_type: "ban", reason: "raw ip", active: 1, expires_at: 0 }
  );
  try {
    const res = await getBans({
      request: new Request("https://halostats.cc/api/blam-live/bans"),
      env: { BLAM_LIVE_BANLIST_SIGNING_SEED: seedHex }
    });
    assert.equal(res.status, 200);
    const data = await res.json();
    assert.equal(data.count, 1);
    assert.equal(data.bans.length, 1);
    assert.equal(data.bans[0].player_id, "FBR-BAN01");
    const sigBytes = new Uint8Array(data.sig_hex.match(/.{2}/g).map((h) => parseInt(h, 16)));
    const pubKey = await webcrypto.subtle.importKey("raw", rawPub, { name: "Ed25519" }, false, ["verify"]);
    assert.equal(await webcrypto.subtle.verify("Ed25519", pubKey, sigBytes, new TextEncoder().encode(data.payload)), true);
  } finally {
    MEM_STORE.moderationActions.length = 0;
    MEM_STORE.moderationActions.push(...prev);
  }
});

test("lobbies OPTIONS advertises DELETE and unauthenticated DELETE is rejected", async () => {
  const optRes = await optLobbies();
  assert.equal(optRes.status, 204);
  assert.match(optRes.headers.get("Access-Control-Allow-Methods") || "", /DELETE/);

  const delRes = await delLobbies({
    request: new Request("https://halostats.cc/api/lobbies?lobby_id=lby_TEST", { method: "DELETE" }),
    env: {}
  });
  assert.equal(delRes.status, 401);
});
