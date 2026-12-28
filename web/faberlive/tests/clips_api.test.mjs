import assert from "node:assert/strict";
import test from "node:test";

import { MEM_STORE } from "../functions/_lib/security.js";
import { resetMemClips } from "../functions/_lib/clips_store.js";
import * as clipsApi from "../functions/api/clips.js";
import * as clipDetailApi from "../functions/api/clips/[id].js";
import * as clipMediaApi from "../functions/api/clips/[id]/media.js";

function seedUser(token, id, name, isAdmin = 0) {
  const acc = { user_id: id, username: name.toLowerCase(), profile_name: name, is_admin: isAdmin, linked_devices: [] };
  MEM_STORE.accountsByToken.set(token, acc);
  MEM_STORE.accountsByUser.set(name.toLowerCase(), acc);
}

function makeReq(url, { method = "GET", headers = {}, body = null } = {}) {
  const init = { method, headers: { ...headers } };
  if (body !== null) {
    init.body = typeof body === "string" ? body : JSON.stringify(body);
    if (!init.headers["Content-Type"]) init.headers["Content-Type"] = "application/json";
  }
  return new Request(url, init);
}

function validFtheaterB64() {
  const bytes = new Uint8Array(64);
  const magic = "FTHTR001";
  for (let i = 0; i < magic.length; i++) bytes[i] = magic.charCodeAt(i);
  return btoa(String.fromCharCode(...bytes));
}

test("clips API enforces auth, anti-piracy, bare map_file, magic bytes, PII scrub, likes, auto-hide, and ownership delete", async () => {
  MEM_STORE.accountsByToken.clear();
  MEM_STORE.accountsByUser.clear();
  resetMemClips();
  seedUser("tok_alice", "ALICE1", "Alice");
  seedUser("tok_bob", "BOB2", "Bob");
  seedUser("tok_carol", "CAROL3", "Carol");

  // 1. Unauthenticated POST rejected (401)
  const unauth = await clipsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/clips", {
      method: "POST",
      body: { game_id: "faberce", title: "No Auth", map_file: "bloodgulch.map" }
    }),
    env: {}
  });
  assert.equal(unauth.status, 401);

  // 2. Forbidden binary film filename rejected (400)
  const badExt = await clipsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/clips", {
      method: "POST",
      headers: { Authorization: "Bearer tok_alice" },
      body: { game_id: "faberce", title: "Bad", map_file: "bloodgulch.map", filename: "match.ocreplay" }
    }),
    env: {}
  });
  assert.equal(badExt.status, 400);

  // 3. Path traversal map_file rejected (400)
  const badMap = await clipsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/clips", {
      method: "POST",
      headers: { Authorization: "Bearer tok_alice" },
      body: { game_id: "faberce", title: "Traversal", map_file: "../maps/bloodgulch.map" }
    }),
    env: {}
  });
  assert.equal(badMap.status, 400);

  // 4. Bad FTHTR magic rejected (400)
  const badMagic = await clipsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/clips", {
      method: "POST",
      headers: { Authorization: "Bearer tok_alice" },
      body: { game_id: "faberce", title: "Bad Magic", map_file: "bloodgulch.map", telemetry_b64: btoa("NOTVALIDDATA1234") }
    }),
    env: {}
  });
  assert.equal(badMagic.status, 400);

  // 5. Valid data-only upload scrubs local paths & IPs
  const okUp = await clipsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/clips", {
      method: "POST",
      headers: { Authorization: "Bearer tok_alice" },
      body: {
        game_id: "faberce",
        title: "Blood Gulch Double",
        map_file: "bloodgulch.map",
        gametype: "CTF",
        telemetry_b64: validFtheaterB64(),
        project_json: {
          audio: { commentary_track_path: "C:\\Users\\Alice\\Desktop\\mic.wav" },
          note: "hosted at 192.168.1.12",
          clips: [{ start_ms: 1000 }]
        }
      }
    }),
    env: {}
  });
  assert.equal(okUp.status, 200);
  const upJson = await okUp.json();
  assert.equal(upJson.ok, true);
  const clipId = upJson.clip.clip_id;

  // 6. GET /api/clips lists clip with r2_enabled=false
  const listRes = await clipsApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/clips?game_id=faberce"),
    env: {}
  });
  assert.equal(listRes.status, 200);
  const listJson = await listRes.json();
  assert.equal(listJson.r2_enabled, false);
  assert.equal(listJson.clips.length, 1);

  // 7. Media headers enforce nosniff + sandbox + scrubbed project_json
  const projRes = await clipMediaApi.onRequestGet({
    request: makeReq(`https://halostats.cc/api/clips/${clipId}/media?kind=project`),
    env: {},
    params: { id: clipId }
  });
  assert.equal(projRes.status, 200);
  assert.equal(projRes.headers.get("X-Content-Type-Options"), "nosniff");
  assert.equal(projRes.headers.get("Content-Security-Policy"), "sandbox");
  const projText = await projRes.text();
  assert.equal(projText.includes("Alice"), false);
  assert.equal(projText.includes("192.168.1.12"), false);
  assert.equal(projText.includes("start_ms"), true);

  const telRes = await clipMediaApi.onRequestGet({
    request: makeReq(`https://halostats.cc/api/clips/${clipId}/media?kind=telemetry`),
    env: {},
    params: { id: clipId }
  });
  assert.equal(telRes.status, 200);
  assert.equal(telRes.headers.get("X-Content-Type-Options"), "nosniff");

  // 8. Idempotent likes
  const l1 = await (await clipDetailApi.onRequestPost({
    request: makeReq(`https://halostats.cc/api/clips/${clipId}`, { method: "POST", headers: { Authorization: "Bearer tok_bob" }, body: { action: "like" } }),
    env: {}, params: { id: clipId }
  })).json();
  const l2 = await (await clipDetailApi.onRequestPost({
    request: makeReq(`https://halostats.cc/api/clips/${clipId}`, { method: "POST", headers: { Authorization: "Bearer tok_bob" }, body: { action: "like" } }),
    env: {}, params: { id: clipId }
  })).json();
  assert.equal(l1.like_count, 1);
  assert.equal(l2.like_count, 1);
  assert.equal(l2.already_liked, true);

  // 9. Non-owner DELETE rejected (403)
  const badDel = await clipDetailApi.onRequestDelete({
    request: makeReq(`https://halostats.cc/api/clips/${clipId}`, { method: "DELETE", headers: { Authorization: "Bearer tok_bob" } }),
    env: {}, params: { id: clipId }
  });
  assert.equal(badDel.status, 403);

  // 10. 3 unique reporters auto-hide clip
  for (const tok of ["tok_alice", "tok_bob", "tok_carol"]) {
    await clipDetailApi.onRequestPost({
      request: makeReq(`https://halostats.cc/api/clips/${clipId}`, {
        method: "POST", headers: { Authorization: `Bearer ${tok}` }, body: { action: "report", category: "spam_scam" }
      }),
      env: {}, params: { id: clipId }
    });
  }
  const hiddenList = await (await clipsApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/clips"),
    env: {}
  })).json();
  assert.equal(hiddenList.clips.length, 0);

  // 11. Owner DELETE succeeds (200)
  const goodDel = await clipDetailApi.onRequestDelete({
    request: makeReq(`https://halostats.cc/api/clips/${clipId}`, { method: "DELETE", headers: { Authorization: "Bearer tok_alice" } }),
    env: {}, params: { id: clipId }
  });
  assert.equal(goodDel.status, 200);
});
