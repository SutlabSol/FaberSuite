import assert from "node:assert/strict";
import test from "node:test";

import { MEM_STORE } from "../functions/_lib/security.js";
import * as messagesApi from "../functions/api/messages.js";
import * as partyApi from "../functions/api/party.js";
import * as socialApi from "../functions/api/social.js";

function makeReq(url, { method = "GET", headers = {}, body = null } = {}) {
  const init = { method, headers: { ...headers } };
  if (body !== null) {
    init.body = typeof body === "string" ? body : JSON.stringify(body);
    if (!init.headers["Content-Type"]) init.headers["Content-Type"] = "application/json";
  }
  return new Request(url, init);
}

function resetMem() {
  MEM_STORE.signingKeys.clear();
  MEM_STORE.accountsByUser.clear();
  MEM_STORE.accountsByToken.clear();
  MEM_STORE.presence.clear();
  MEM_STORE.socialBlocks.clear();
  MEM_STORE.directMessages = [];
  MEM_STORE.recentPlayers.clear();
  MEM_STORE.nextDmId = 1;
}

function seedAccount(token, playerId, gamertag) {
  const acc = {
    user_id: playerId,
    username: gamertag.toLowerCase(),
    profile_name: gamertag,
    primary_device_id: playerId,
    linked_devices: [{ device_id: playerId, label: "PC" }],
  };
  MEM_STORE.accountsByUser.set(gamertag.toLowerCase(), acc);
  MEM_STORE.accountsByToken.set(token, acc);
}

test("messages API enforces auth, validates voice OggS magic/size, supports inbox/audio/blocks/recent", async () => {
  resetMem();
  seedAccount("tok_a", "PLAYER01", "Chief117");
  seedAccount("tok_b", "PLAYER02", "Arbiter04");
  const hdrA = { Authorization: "Bearer tok_a" };
  const hdrB = { Authorization: "Bearer tok_b" };

  // Unauthenticated request rejected (401/403)
  const unauth = await messagesApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/messages?player_id=PLAYER01"),
    env: {},
  });
  assert.ok(unauth.status === 401 || unauth.status === 403, `expected 401/403, got ${unauth.status}`);

  // Send text DM A -> B
  const sendTxt = await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrA,
      body: { action: "send_text", to_id: "PLAYER02", body: "Meet on Blood Gulch!" },
    }),
    env: {},
  });
  assert.equal(sendTxt.status, 200);
  const txtJson = await sendTxt.json();
  assert.equal(txtJson.ok, true);

  // Reject invalid OggS magic
  const badMagic = await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrA,
      body: { action: "send_voice", to_id: "PLAYER02", audio_b64: "AAAA", duration_ms: 1200 },
    }),
    env: {},
  });
  assert.equal(badMagic.status, 400);

  // Reject oversized voice payload (> 90000 b64 chars)
  const tooBig = await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrA,
      body: { action: "send_voice", to_id: "PLAYER02", audio_b64: "T2dnUw" + "A".repeat(90005), duration_ms: 15000 },
    }),
    env: {},
  });
  assert.equal(tooBig.status, 413);

  // Send valid OggS voice clip A -> B
  const validB64 = Buffer.concat([Buffer.from("OggS\x00\x02"), Buffer.alloc(48, 0x33)]).toString("base64");
  const sendVoice = await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrA,
      body: { action: "send_voice", to_id: "PLAYER02", audio_b64: validB64, duration_ms: 2500, body: "GG!" },
    }),
    env: {},
  });
  assert.equal(sendVoice.status, 200);
  const voiceJson = await sendVoice.json();
  assert.equal(voiceJson.ok, true);

  // Fetch B inbox (audio_b64 omitted from list)
  const inboxRes = await messagesApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/messages?action=inbox", { headers: hdrB }),
    env: {},
  });
  const inboxJson = await inboxRes.json();
  assert.equal(inboxJson.unread_count, 2);
  assert.equal(inboxJson.inbox.length, 2);
  assert.equal("audio_b64" in inboxJson.inbox[0], false);

  // Fetch voice audio (raw audio/ogg & JSON)
  const audioRaw = await messagesApi.onRequestGet({
    request: makeReq(`https://halostats.cc/api/messages?action=audio&msg_id=${voiceJson.id}`, { headers: hdrB }),
    env: {},
  });
  assert.equal(audioRaw.status, 200);
  assert.equal(audioRaw.headers.get("Content-Type"), "audio/ogg");

  const audioJsonRes = await messagesApi.onRequestGet({
    request: makeReq(`https://halostats.cc/api/messages?action=audio&msg_id=${voiceJson.id}&format=json`, { headers: hdrB }),
    env: {},
  });
  const audioJson = await audioJsonRes.json();
  assert.equal(audioJson.audio_b64, validB64);

  // Block A from B -> sending DMs & invites from A to B is rejected
  await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrB,
      body: { action: "block", target_id: "PLAYER01", target_name: "Chief117" },
    }),
    env: {},
  });
  const blockedDm = await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrA,
      body: { action: "send_text", to_id: "PLAYER02", body: "Still blocked?" },
    }),
    env: {},
  });
  assert.equal(blockedDm.status, 403);

  const blockedInv = await socialApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/social", {
      method: "POST",
      headers: hdrA,
      body: { action: "invite_send", player_id: "PLAYER01", to_id: "PLAYER02", game_id: "faberce", map_mode: "Blood Gulch", join_address: "127.0.0.1:2302" },
    }),
    env: {},
  });
  assert.equal(blockedInv.status, 403);

  // Unblock and record recent player
  await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrB,
      body: { action: "unblock", target_id: "PLAYER01" },
    }),
    env: {},
  });
  const recRes = await messagesApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/messages", {
      method: "POST",
      headers: hdrB,
      body: { action: "record_recent", peers: [{ player_id: "PLAYER01", gamertag: "Chief117", game_id: "faberce", map_mode: "Sidewinder" }] },
    }),
    env: {},
  });
  assert.equal(recRes.status, 200);
});

test("party API generates voice_key_hex, strips secrets on unauth GET, rotates key on leave, sanitizes voice_signal", async () => {
  resetMem();
  seedAccount("tok_l", "LEAD0001", "Leader");
  seedAccount("tok_m", "MEMB0002", "Member");
  const hdrL = { Authorization: "Bearer tok_l" };
  const hdrM = { Authorization: "Bearer tok_m" };

  const createRes = await partyApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/party", {
      method: "POST",
      headers: hdrL,
      body: { action: "create", player_id: "LEAD0001", gamertag: "Leader", target_edition: "faberce" },
    }),
    env: {},
  });
  const created = await createRes.json();
  assert.equal(created.ok, true);
  assert.match(created.party.voice_key_hex, /^[0-9a-f]{64}$/);
  const key1 = created.party.voice_key_hex;

  await partyApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/party", {
      method: "POST",
      headers: hdrM,
      body: { action: "join", player_id: "MEMB0002", gamertag: "Member", leader_player_id: "LEAD0001" },
    }),
    env: {},
  });

  // voice_signal stores valid IP:port and strips invalid garbage
  const sigRes = await partyApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/party", {
      method: "POST",
      headers: hdrM,
      body: { action: "voice_signal", player_id: "MEMB0002", voice_ep: "203.0.113.5:48200", voice_lan_ep: "not-an-endpoint!!", voice_muted: 1 },
    }),
    env: {},
  });
  const sigJson = await sigRes.json();
  const memb = sigJson.party.members.find((m) => m.player_id === "MEMB0002");
  assert.equal(memb.voice_ep, "203.0.113.5:48200");
  assert.equal(memb.voice_lan_ep, "");
  assert.equal(memb.voice_muted, 1);

  // Unauthenticated GET strips voice_key_hex and endpoints
  const pubGet = await partyApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/party?player_id=LEAD0001"),
    env: {},
  });
  const pubJson = await pubGet.json();
  assert.equal(pubJson.party.voice_key_hex, "");
  for (const m of pubJson.party.members) {
    assert.equal(m.voice_ep, "");
    assert.equal(m.voice_lan_ep, "");
  }

  // Member leaves -> voice_key_hex rotates
  await partyApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/party", {
      method: "POST",
      headers: hdrM,
      body: { action: "leave", player_id: "MEMB0002" },
    }),
    env: {},
  });
  const authGet = await partyApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/party?player_id=LEAD0001", { headers: hdrL }),
    env: {},
  });
  const authJson = await authGet.json();
  assert.match(authJson.party.voice_key_hex, /^[0-9a-f]{64}$/);
  assert.notEqual(authJson.party.voice_key_hex, key1);
});

test("social API saves motto and preserves 240-char invite join_address", async () => {
  resetMem();
  seedAccount("tok_s1", "SOC00001", "SpartanOne");
  seedAccount("tok_s2", "SOC00002", "SpartanTwo");
  const hdr1 = { Authorization: "Bearer tok_s1" };

  const mottoRes = await socialApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/social", {
      method: "POST",
      headers: hdr1,
      body: { action: "set_motto", player_id: "SOC00001", gamertag: "SpartanOne", motto: "Finish the Fight" },
    }),
    env: {},
  });
  const mottoJson = await mottoRes.json();
  assert.equal(mottoJson.ok, true);
  assert.equal(mottoJson.motto, "Finish the Fight");

  const longAddr = "webrtc://offer/" + "x".repeat(180);
  const invRes = await socialApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/social", {
      method: "POST",
      headers: hdr1,
      body: { action: "invite_send", player_id: "SOC00001", gamertag: "SpartanOne", to_id: "SOC00002", game_id: "faberce", map_mode: "Blood Gulch", join_address: longAddr },
    }),
    env: {},
  });
  assert.equal(invRes.status, 200);
  const invPoll = await socialApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/social?action=poll&player_id=SOC00002&room=global", {
      headers: { Authorization: "Bearer tok_s2" },
    }),
    env: {},
  });
  const invPollJson = await invPoll.json();
  assert.equal(invPollJson.invites.length, 1);
  assert.equal(invPollJson.invites[0].join_address.length, longAddr.length);
});
