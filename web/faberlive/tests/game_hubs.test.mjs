import assert from "node:assert/strict";
import test from "node:test";

import { ACHIEVEMENT_CATALOGS, MEM_STORE } from "../functions/_lib/security.js";
import * as gameHubsApi from "../functions/api/game_hubs.js";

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
  MEM_STORE.gameProfiles.clear();
  MEM_STORE.gameArmor.clear();
  MEM_STORE.globalIdentities.clear();
}

function seedAccount(token, playerId, gamertag) {
  const acc = {
    user_id: playerId,
    username: gamertag.toLowerCase(),
    profile_name: gamertag,
    linked_devices: [{ device_id: playerId, device_label: "PC" }]
  };
  MEM_STORE.accountsByUser.set(gamertag.toLowerCase(), acc);
  MEM_STORE.accountsByToken.set(token, acc);
  MEM_STORE.presence.set(playerId, {
    player_id: playerId,
    gamertag,
    presence_status: "online",
    active_game: "faberh3",
    emblem_json: "{}",
    clan_tag: "",
    cosmetics_rev: 0,
    last_seen_ts: Math.floor(Date.now() / 1000)
  });
}

test("all 5 playable Halo catalogs sum to exactly 1,000G", () => {
  for (const gid of ["faberce", "faberh2", "faberh3", "faberodst", "faberhr"]) {
    const cat = ACHIEVEMENT_CATALOGS[gid];
    assert.ok(cat && Object.keys(cat).length > 10, `missing catalog for ${gid}`);
    const total = Object.values(cat).reduce((a, b) => a + b, 0);
    assert.equal(total, 1000, `${gid} expected 1000G, got ${total}`);
  }
});

test("game_hubs enforces auth, syncs global identity, isolates per-game armor, and recomputes Gamerscore", async () => {
  resetMem();
  seedAccount("tok_h", "SPARTAN117", "Chief117");
  const hdr = { Authorization: "Bearer tok_h" };

  // Unauthenticated POST rejected
  const unauth = await gameHubsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/game_hubs", {
      method: "POST",
      body: { action: "save_global_identity", player_id: "SPARTAN117", identity: { nameplate: 12 } }
    }),
    env: {}
  });
  assert.equal(unauth.status, 401);

  // Save global identity -> mirrors into social_presence
  const saveId = await gameHubsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/game_hubs", {
      method: "POST",
      headers: hdr,
      body: {
        action: "save_global_identity",
        player_id: "SPARTAN117",
        identity: { nameplate: 12, emblem_fg: 5, emblem_c1: 4, emblem_c2: 5, emblem_c3: 10, service_tag: "s117!" }
      }
    }),
    env: {}
  });
  assert.equal(saveId.status, 200);
  const idJson = await saveId.json();
  assert.equal(idJson.global_identity.nameplate, 12);
  assert.equal(idJson.global_identity.service_tag, "S117");
  const pr = MEM_STORE.presence.get("SPARTAN117");
  assert.equal(pr.clan_tag, "S117");
  assert.equal(JSON.parse(pr.emblem_json).nameplate, 12);
  assert.equal(pr.cosmetics_rev, 1);

  // Save Halo 3 armor with Recon before 7/7 Vidmasters -> rejected with 403
  const reconBlocked = await gameHubsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/game_hubs", {
      method: "POST",
      headers: hdr,
      body: {
        action: "save_game_armor",
        player_id: "SPARTAN117",
        game_id: "faberh3",
        armor: { species: "Spartan", helmet: "Recon", chest: "Katana" }
      }
    }),
    env: {}
  });
  assert.equal(reconBlocked.status, 403);

  // Save Halo 3 armor with valid + invalid option -> sanitized & isolated to faberh3
  const saveH3 = await gameHubsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/game_hubs", {
      method: "POST",
      headers: hdr,
      body: {
        action: "save_game_armor",
        player_id: "SPARTAN117",
        game_id: "faberh3",
        armor: { species: "Elite", helmet: "Hayabusa", chest: "Katana", primary: "#INVALID" }
      }
    }),
    env: {}
  });
  assert.equal(saveH3.status, 200);
  const h3Json = await saveH3.json();
  assert.equal(h3Json.armor.helmet, "Hayabusa");
  assert.equal(h3Json.armor.chest, "Katana");
  assert.equal(h3Json.armor.primary, "#475569"); // sanitized default

  // Save Halo 2 stats with fake gamerscore -> server recomputes strictly from catalog
  const saveH2Stats = await gameHubsApi.onRequestPost({
    request: makeReq("https://halostats.cc/api/game_hubs", {
      method: "POST",
      headers: hdr,
      body: {
        action: "save_game_stats",
        player_id: "SPARTAN117",
        game_id: "faberh2",
        gamerscore: 999999,
        achievements: { h2_legendary: 1, h2_skill_40: 1, bogus_key: 1 },
        stats: { skills: { "Team Hardcore": 44 } }
      }
    }),
    env: {}
  });
  assert.equal(saveH2Stats.status, 200);
  const h2StatsJson = await saveH2Stats.json();
  assert.equal(h2StatsJson.gamerscore, 130); // 80 + 50
  assert.equal("bogus_key" in h2StatsJson.achievements, false);

  // GET verifies global identity, per-game isolation, and combined gamerscore
  const getRes = await gameHubsApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/game_hubs?game=all&player_id=SPARTAN117"),
    env: {}
  });
  assert.equal(getRes.status, 200);
  const getJson = await getRes.json();
  assert.equal(getJson.global_identity.nameplate, 12);
  assert.equal(getJson.armor_loadouts.faberh3.helmet, "Hayabusa");
  assert.equal(getJson.armor_loadouts.faberh2.species, "Spartan"); // untouched!
  assert.equal(getJson.armor_loadouts.faberhr.helmet, "Mark V [B]"); // untouched!
  assert.equal(getJson.combined_gamerscore, 130);
});

test("game_hubs rejects unknown game_id cleanly", async () => {
  resetMem();
  seedAccount("tok_x", "SPARTAN007", "Noble6");
  const badGet = await gameHubsApi.onRequestGet({
    request: makeReq("https://halostats.cc/api/game_hubs?game=unknown_title"),
    env: {}
  });
  assert.equal(badGet.status, 400);
});
