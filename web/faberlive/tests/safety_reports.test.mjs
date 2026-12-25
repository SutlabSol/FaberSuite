import test from "node:test";
import assert from "node:assert/strict";

import { MEM_STORE } from "../functions/_lib/security.js";
import { computeMaskedName, getViewerSafetySets, maskPlayerForViewer } from "../functions/_lib/safety.js";
import { onRequestGet as messagesGet, onRequestPost as messagesPost } from "../functions/api/messages.js";
import { onRequestGet as socialGet, onRequestPost as socialPost } from "../functions/api/social.js";
import { onRequestGet as partyGet, onRequestPost as partyPost } from "../functions/api/party.js";
import { onRequestGet as lobbiesGet, onRequestPost as lobbiesPost } from "../functions/api/lobbies.js";
import { onRequestGet as statsGet } from "../functions/api/stats.js";
import { onRequestGet as reportsGet, onRequestPost as reportsPost } from "../functions/api/reports.js";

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
  MEM_STORE.presence.set(deviceId, {
    player_id: deviceId,
    gamertag: username,
    friend_code: `FBR-${deviceId.slice(-4)}`,
    activity: "In Blood Gulch",
    presence_status: "online",
    active_game: "faberce",
    motto: `${username} motto`,
    clan_tag: "UNSC",
    last_seen_ts: Math.floor(Date.now() / 1000)
  });
  return token;
}

function makeReq(url, method = "GET", token = "", body = null) {
  const headers = { "Content-Type": "application/json" };
  if (token) headers.Authorization = `Bearer ${token}`;
  return new Request(url, {
    method,
    headers,
    body: body ? JSON.stringify(body) : undefined
  });
}

function resetStores() {
  MEM_STORE.accountsByUser.clear();
  MEM_STORE.accountsByToken.clear();
  MEM_STORE.presence.clear();
  MEM_STORE.socialBlocks.clear();
  MEM_STORE.socialFriends.clear();
  MEM_STORE.directMessages = [];
  MEM_STORE.playerReports = [];
  MEM_STORE.moderationActions = [];
}

test("granular voice-only vs chat-only mute filtering", async () => {
  resetStores();
  const tokA = seedUser("U_A", "PID_AAAA", "Alice");
  const tokB = seedUser("U_B", "PID_BBBB", "Bob");

  // Bob sends a chat message
  let res = await socialPost({
    request: makeReq("https://halostats.cc/api/social", "POST", tokB, {
      action: "chat_send", player_id: "PID_BBBB", gamertag: "Bob", channel: 0, room: "global", body: "hello everyone"
    }),
    env: {}
  });
  assert.equal(res.status, 200);

  // Alice voice-mutes Bob only (chat should stay visible)
  res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokA, {
      action: "safety_set", player_id: "PID_AAAA", target_id: "PID_BBBB", target_name: "Bob",
      mute_voice: true, mute_chat: false, blocked: false
    }),
    env: {}
  });
  assert.equal(res.status, 200);
  let data = await res.json();
  assert.equal(data.mute_voice, 1);
  assert.equal(data.mute_chat, 0);
  assert.equal(data.blocked, 0);

  res = await socialGet({
    request: makeReq("https://halostats.cc/api/social?action=poll&player_id=PID_AAAA&room=global", "GET", tokA),
    env: {}
  });
  data = await res.json();
  assert.ok((data.messages || []).some((m) => m.body === "hello everyone"), "Voice-only mute must NOT hide chat");

  // Alice switches Bob to chat-only mute (chat should now be hidden)
  res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokA, {
      action: "safety_set", player_id: "PID_AAAA", target_id: "PID_BBBB", target_name: "Bob",
      mute_voice: false, mute_chat: true, blocked: false
    }),
    env: {}
  });
  assert.equal(res.status, 200);

  res = await socialGet({
    request: makeReq("https://halostats.cc/api/social?action=poll&player_id=PID_AAAA&room=global", "GET", tokA),
    env: {}
  });
  data = await res.json();
  assert.ok(!(data.messages || []).some((m) => m.body === "hello everyone"), "Chat-only mute must hide chat");
});

test("full block auto-unfriends, rejects DM/party, hides lobbies, and masks blocker identity", async () => {
  resetStores();
  const tokA = seedUser("U_A", "PID_ALICE", "Alice");
  const tokB = seedUser("U_B", "PID_BOBBY", "Bobby");

  // Seed accepted friendship
  MEM_STORE.socialFriends.set("PID_ALICE|PID_BOBBY", {
    user_a: "PID_ALICE", user_b: "PID_BOBBY", status: "accepted", requester_id: "PID_ALICE", created_at: 100
  });

  // Alice creates a lobby
  let res = await lobbiesPost({
    request: makeReq("https://halostats.cc/api/lobbies", "POST", tokA, {
      action: "host_heartbeat", player_id: "PID_ALICE", gamertag: "Alice", edition: "faberce", title: "Alice Match", map_name: "Blood Gulch"
    }),
    env: {}
  });
  assert.equal(res.status, 200);

  // Alice creates a Fireteam party
  res = await partyPost({
    request: makeReq("https://halostats.cc/api/party", "POST", tokA, {
      action: "create", player_id: "PID_ALICE", gamertag: "Alice"
    }),
    env: {}
  });
  assert.equal(res.status, 200);
  const partyId = (await res.json()).party.party_id;

  // Alice blocks Bobby
  res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokA, {
      action: "safety_set", player_id: "PID_ALICE", target_id: "PID_BOBBY", target_name: "Bobby",
      mute_voice: true, mute_chat: true, blocked: true
    }),
    env: {}
  });
  assert.equal(res.status, 200);

  // Auto-unfriended
  assert.equal(MEM_STORE.socialFriends.has("PID_ALICE|PID_BOBBY"), false, "Full block must auto-unfriend");

  // Bobby DM to Alice rejected (403)
  res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokB, {
      action: "send_text", player_id: "PID_BOBBY", to_id: "PID_ALICE", body: "hey!"
    }),
    env: {}
  });
  assert.equal(res.status, 403);

  // Bobby joining Alice's Fireteam rejected (403)
  res = await partyPost({
    request: makeReq("https://halostats.cc/api/party", "POST", tokB, {
      action: "join", player_id: "PID_BOBBY", gamertag: "Bobby", party_id: partyId
    }),
    env: {}
  });
  assert.equal(res.status, 403);

  // Bobby cannot see Alice's lobby in /api/lobbies
  res = await lobbiesGet({
    request: makeReq("https://halostats.cc/api/lobbies?player_id=PID_BOBBY", "GET", tokB),
    env: {}
  });
  const lbData = await res.json();
  assert.ok(!(lbData.lobbies || []).some((l) => l.title === "Alice Match"), "Blocked host lobby must be hidden");

  // Placeholder masking on /api/social?action=profile
  const expectedMask = computeMaskedName("PID_ALICE", "PID_BOBBY");
  assert.match(expectedMask, /^Spartan #\d{4}$/);

  res = await socialGet({
    request: makeReq("https://halostats.cc/api/social?action=profile&target_id=PID_ALICE&viewer_id=PID_BOBBY", "GET", tokB),
    env: {}
  });
  const profData = await res.json();
  assert.equal(profData.ok, true);
  assert.equal(profData.profile.gamertag, expectedMask);
  assert.equal(profData.profile.masked, 1);
  assert.equal(profData.profile.online, 0);

  // Placeholder masking helper for /api/stats
  const sets = await getViewerSafetySets(null, "PID_BOBBY");
  const maskedRow = maskPlayerForViewer({ player_id: "PID_ALICE", gamertag: "Alice", motto: "Secret", online: 1 }, "PID_BOBBY", sets.blockedByOwners);
  assert.equal(maskedRow.gamertag, expectedMask);
  assert.equal(maskedRow.motto, "");
  assert.equal(maskedRow.masked, 1);
  void statsGet;
  void partyGet;
});

test("reports capture immutable evidence, rate-limit brigading, never auto-ban, and enforce admin sanctions", async () => {
  resetStores();
  const tokA = seedUser("U_RPT", "PID_RPT1", "Reporter");
  const tokT = seedUser("U_TGT", "PID_TGT1", "Offender");
  const tokAdm = seedUser("U_ADM", "PID_ADMN", "AdminMod", 1);

  // Offender sends a DM that Reporter will report
  let res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokT, {
      action: "send_text", player_id: "PID_TGT1", to_id: "PID_RPT1", body: "bad message evidence"
    }),
    env: {}
  });
  assert.equal(res.status, 200);
  const msgId = (await res.json()).id;

  // Submit report with default also_block=true
  res = await reportsPost({
    request: makeReq("https://halostats.cc/api/reports", "POST", tokA, {
      action: "submit", player_id: "PID_RPT1", target_id: "PID_TGT1", target_name: "Offender",
      category: "harassment", surface: "dm", context_ref: String(msgId), notes: "harassing DM"
    }),
    env: {}
  });
  assert.equal(res.status, 200);
  const sub = await res.json();
  assert.equal(sub.also_blocked, true);

  // Verify immutable evidence snapshot stored
  const stored = MEM_STORE.playerReports.find((r) => r.report_id === sub.report_id);
  assert.ok(stored);
  assert.match(stored.evidence_json, /bad message evidence/);

  // Offender is NOT auto-banned by report submission alone
  assert.equal(MEM_STORE.moderationActions.length, 0);

  // Anti-brigading: duplicate report same target within 24h => 429
  res = await reportsPost({
    request: makeReq("https://halostats.cc/api/reports", "POST", tokA, {
      action: "submit", player_id: "PID_RPT1", target_id: "PID_TGT1", target_name: "Offender",
      category: "spam_scam", surface: "dm"
    }),
    env: {}
  });
  assert.equal(res.status, 429);

  // Anti-brigading: >5 reports per 24h => 429
  for (let i = 2; i <= 5; i++) {
    res = await reportsPost({
      request: makeReq("https://halostats.cc/api/reports", "POST", tokA, {
        action: "submit", player_id: "PID_RPT1", target_id: `PID_OTHER_${i}`, target_name: `Other${i}`,
        category: "harassment", surface: "chat"
      }),
      env: {}
    });
    assert.equal(res.status, 200);
  }
  res = await reportsPost({
    request: makeReq("https://halostats.cc/api/reports", "POST", tokA, {
      action: "submit", player_id: "PID_RPT1", target_id: "PID_OTHER_6", target_name: "Other6",
      category: "harassment", surface: "chat"
    }),
    env: {}
  });
  assert.equal(res.status, 429);

  // Non-admin sees only own reports and cannot resolve (403)
  res = await reportsGet({
    request: makeReq("https://halostats.cc/api/reports?player_id=PID_RPT1", "GET", tokA),
    env: {}
  });
  let repList = await res.json();
  assert.equal(repList.is_admin, false);
  res = await reportsPost({
    request: makeReq("https://halostats.cc/api/reports", "POST", tokA, {
      action: "resolve", report_id: sub.report_id, resolution_action: "ban"
    }),
    env: {}
  });
  assert.equal(res.status, 403);

  // Admin lists queue and issues chat_mute
  res = await reportsGet({
    request: makeReq("https://halostats.cc/api/reports", "GET", tokAdm),
    env: {}
  });
  repList = await res.json();
  assert.equal(repList.is_admin, true);
  assert.equal(repList.counts.pending, 5);

  res = await reportsPost({
    request: makeReq("https://halostats.cc/api/reports", "POST", tokAdm, {
      action: "resolve", report_id: sub.report_id, resolution_action: "chat_mute", duration: "24h", resolution_notes: "confirmed DM abuse"
    }),
    env: {}
  });
  assert.equal(res.status, 200);
  const resData = await res.json();
  assert.ok(resData.action_id);

  // Offender's DM sending is now blocked by active chat_mute sanction (403)
  res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokT, {
      action: "send_text", player_id: "PID_TGT1", to_id: "PID_ADMN", body: "can I message?"
    }),
    env: {}
  });
  assert.equal(res.status, 403);

  // Admin lifts sanction => Offender can send DMs again
  res = await reportsPost({
    request: makeReq("https://halostats.cc/api/reports", "POST", tokAdm, {
      action: "lift_sanction", action_id: resData.action_id
    }),
    env: {}
  });
  assert.equal(res.status, 200);

  res = await messagesPost({
    request: makeReq("https://halostats.cc/api/messages", "POST", tokT, {
      action: "send_text", player_id: "PID_TGT1", to_id: "PID_ADMN", body: "apologies"
    }),
    env: {}
  });
  assert.equal(res.status, 200);
});
