import assert from "node:assert/strict";
import test from "node:test";

import { MEM_STORE } from "../functions/_lib/security.js";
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

test("social heartbeat sanitizes and exposes installed_games for friend filtering", async () => {
  resetMem();
  seedAccount("tok_a", "PLAYER_A", "Alpha");
  seedAccount("tok_b", "PLAYER_B", "Bravo");

  // Heartbeat with mixed valid, uppercase, duplicate, and invalid tokens
  const hbA = await socialApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/social", {
      method: "POST",
      headers: { Authorization: "Bearer tok_a" },
      body: {
        action: "heartbeat",
        player_id: "PLAYER_A",
        gamertag: "Alpha",
        active_game: "faberce",
        installed_games: "FaberCE, faberh2, bad;token, faberce, openforge",
      },
    }),
    env: {},
  });
  assert.equal(hbA.status, 200);

  const hbB = await socialApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/social", {
      method: "POST",
      headers: { Authorization: "Bearer tok_b" },
      body: {
        action: "heartbeat",
        player_id: "PLAYER_B",
        gamertag: "Bravo",
        active_game: "faberh3",
        installed_games: ["faberh3", "faberodst"],
      },
    }),
    env: {},
  });
  assert.equal(hbB.status, 200);

  const pA = MEM_STORE.presence.get("PLAYER_A");
  const pB = MEM_STORE.presence.get("PLAYER_B");
  assert.ok(pA, "PLAYER_A presence recorded");
  assert.ok(pB, "PLAYER_B presence recorded");
  assert.equal(pA.installed_games.includes("faberce"), true);
  assert.equal(pA.installed_games.includes("faberh2"), true);
  assert.equal(pA.installed_games.includes("openforge"), true);
  assert.equal(pA.installed_games.includes(";"), false);
  assert.equal(pB.installed_games.includes("faberh3"), true);
  assert.equal(pB.installed_games.includes("faberodst"), true);
  assert.equal(pB.installed_games.includes("faberce"), false);
});
