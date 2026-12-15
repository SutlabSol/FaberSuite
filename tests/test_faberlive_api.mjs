import assert from "node:assert/strict";
import { onRequestPost as statsPost, onRequestGet as statsGet } from "../web/faberlive/functions/api/stats.js";
import { onRequestPost as socialPost, onRequestGet as socialGet } from "../web/faberlive/functions/api/social.js";
import { onRequestPost as seasonsPost, onRequestGet as seasonsGet } from "../web/faberlive/functions/api/seasons.js";
import { onRequestPost as savesPost, onRequestGet as savesGet } from "../web/faberlive/functions/api/saves.js";
import { onRequestPost as filesharePost, onRequestGet as fileshareGet } from "../web/faberlive/functions/api/fileshare.js";
import { onRequestPost as lobbiesPost } from "../web/faberlive/functions/api/lobbies.js";
import { onRequestPost as partyPost, onRequestGet as partyGet } from "../web/faberlive/functions/api/party.js";
import { onRequestPost as challengesPost } from "../web/faberlive/functions/api/challenges.js";

function makeReq(url, method = "GET", bodyObj = null, headers = {}) {
  const opts = { method, headers: { ...headers } };
  if (bodyObj !== null) {
    opts.body = JSON.stringify(bodyObj);
    opts.headers["Content-Type"] = "application/json";
  }
  return new Request(url, opts);
}

async function runTests() {
  const env = {};
  const pid = "A1B2C3D4E5F60708";
  const secretHex = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

  async function signedPost(url, path, obj) {
    const raw = JSON.stringify(obj);
    const ts = Math.floor(Date.now() / 1000);
    const enc = new TextEncoder();
    const bodyHash = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", enc.encode(raw))))
      .map((b) => b.toString(16).padStart(2, "0")).join("");
    const canonical = `POST\n${path}\n${ts}\n${pid}\n${bodyHash}`;
    const key = await crypto.subtle.importKey("raw", enc.encode(secretHex), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
    const sig = Array.from(new Uint8Array(await crypto.subtle.sign("HMAC", key, enc.encode(canonical))))
      .map((b) => b.toString(16).padStart(2, "0")).join("");
    return statsPost({
      request: new Request(url, {
        method: "POST",
        body: raw,
        headers: {
          "Content-Type": "application/json",
          "X-Faber-Player": pid,
          "X-Faber-Ts": String(ts),
          "X-Faber-Enroll": secretHex,
          "X-Faber-Sig": sig
        }
      }),
      env
    });
  }

  async function signedSocialPost(obj) {
    const raw = JSON.stringify(obj);
    const ts = Math.floor(Date.now() / 1000);
    const enc = new TextEncoder();
    const bodyHash = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", enc.encode(raw))))
      .map((b) => b.toString(16).padStart(2, "0")).join("");
    const canonical = `POST\n/api/social\n${ts}\n${pid}\n${bodyHash}`;
    const key = await crypto.subtle.importKey("raw", enc.encode(secretHex), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
    const sig = Array.from(new Uint8Array(await crypto.subtle.sign("HMAC", key, enc.encode(canonical))))
      .map((b) => b.toString(16).padStart(2, "0")).join("");
    return socialPost({
      request: new Request("https://halostats.cc/api/social", {
        method: "POST",
        body: raw,
        headers: {
          "Content-Type": "application/json",
          "X-Faber-Player": pid,
          "X-Faber-Ts": String(ts),
          "X-Faber-Enroll": secretHex,
          "X-Faber-Sig": sig
        }
      }),
      env
    });
  }

  // 1. Reject External clients & Original Xbox on /api/stats (HTTP 403)
  for (const ext of ["opence", "content_evolved", "chupathingy", "xbox"]) {
    const res = await signedPost("https://halostats.cc/api/stats", "/api/stats", {
      player_id: pid, game_id: ext, gamertag: "Spartan", career: { total_kills: 99 }
    });
    assert.equal(res.status, 403, `Expected 403 rejecting telemetry for ${ext}`);
  }
  console.log("[PASS] /api/stats rejects External Clients & Original Xbox telemetry with HTTP 403");

  // 2. Accept First-Party Suite telemetry across all 4 editions and aggregate combined_gamerscore
  let rFce = await signedPost("https://halostats.cc/api/stats", "/api/stats", {
    player_id: pid, game_id: "faberce", gamertag: "Mota-Lev",
    career: { total_matches: 5, total_score: 4200 },
    achievements: { camp_a10: 1, lvl_normal: 1 } // 20G
  });
  assert.equal(rFce.status, 200);

  let rOf = await signedPost("https://halostats.cc/api/stats", "/api/stats", {
    player_id: pid, game_id: "openforge", gamertag: "Mota-Lev",
    stats: { maps_built: 3, ofpacks_published: 2 },
    achievements: { of_first_canvas: 1, of_first_ofpack: 1 } // 75G
  });
  assert.equal(rOf.status, 200);
  const ofJson = await rOf.json();
  assert.equal(ofJson.gamerscore, 75);

  let rSpv = await signedPost("https://halostats.cc/api/stats", "/api/stats", {
    player_id: pid, game_id: "spv3", gamertag: "Mota-Lev",
    stats: { missions_completed: 2, score: 18500 },
    achievements: { spv3_poa: 1 } // 50G
  });
  assert.equal(rSpv.status, 200);

  let rSt = await signedPost("https://halostats.cc/api/stats", "/api/stats", {
    player_id: pid, game_id: "stubbs", gamertag: "Mota-Lev",
    stats: { brains_eaten: 140, missions_completed: 4 },
    achievements: { st_punchbowl: 1 } // 40G
  });
  assert.equal(rSt.status, 200);

  const gAllRes = await statsGet({
    request: makeReq(`https://halostats.cc/api/stats?player=${pid}&game=all`),
    env
  });
  assert.equal(gAllRes.status, 200);
  const gAll = await gAllRes.json();
  assert.equal(gAll.player.combined_gamerscore, 20 + 75 + 50 + 40);
  assert.equal(gAll.player.game_profiles.openforge.stats.ofpacks_published, 2);
  console.log("[PASS] Multi-game telemetry & Combined Suite Gamerscore aggregation (185G across 4 games)");

  // 3. External client presence allowed as display-only & channel=5 multi-room isolation
  const hb = await signedSocialPost({
    action: "heartbeat", player_id: pid, gamertag: "Mota-Lev",
    active_game: "content_evolved", game_detail: "Playing Content Evolved", activity: "Content Evolved"
  });
  assert.equal(hb.status, 200);

  await signedSocialPost({ action: "chat_send", player_id: pid, gamertag: "Mota-Lev", channel: 5, room: "stubbs", body: "Stubbs room msg" });
  await signedSocialPost({ action: "chat_send", player_id: pid, gamertag: "Mota-Lev", channel: 5, room: "openforge", body: "OpenForge room msg" });

  const pollSt = await socialGet({ request: makeReq(`https://halostats.cc/api/social?action=poll&player_id=${pid}&room=stubbs`), env });
  const stJson = await pollSt.json();
  assert.equal(stJson.online_players[0].active_game, "content_evolved");
  assert.ok(stJson.messages.some((m) => m.body === "Stubbs room msg"));
  assert.ok(!stJson.messages.some((m) => m.body === "OpenForge room msg"));
  console.log("[PASS] External presence display-only badge & channel=5 multi-room chat isolation");
  async function signedSeasonsPost(obj) {
    const raw = JSON.stringify(obj);
    const ts = Math.floor(Date.now() / 1000);
    const enc = new TextEncoder();
    const bodyHash = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", enc.encode(raw))))
      .map((b) => b.toString(16).padStart(2, "0")).join("");
    const canonical = `POST\n/api/seasons\n${ts}\n${pid}\n${bodyHash}`;
    const key = await crypto.subtle.importKey("raw", enc.encode(secretHex), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
    const sig = Array.from(new Uint8Array(await crypto.subtle.sign("HMAC", key, enc.encode(canonical))))
      .map((b) => b.toString(16).padStart(2, "0")).join("");
    return seasonsPost({
      request: new Request("https://halostats.cc/api/seasons", {
        method: "POST",
        body: raw,
        headers: {
          "Content-Type": "application/json",
          "X-Faber-Player": pid,
          "X-Faber-Ts": String(ts),
          "X-Faber-Enroll": secretHex,
          "X-Faber-Sig": sig
        }
      }),
      env
    });
  }

  // 4. Phase 2 Seasons: Starter +100 cR + telemetry grants, idempotent re-sync, unlock & insufficient cR guard
  // Existing metrics: 185G (3 * 25 = +75 cR) + 11 total matches (11 * 15 = +165 cR) + 100 starter = 340 cR
  const sGet1 = await seasonsGet({ request: makeReq(`https://halostats.cc/api/seasons?player_id=${pid}`), env });
  assert.equal(sGet1.status, 200);
  const sJson1 = await sGet1.json();
  const bal1 = sJson1.wallet.credits_balance;
  assert.ok(bal1 >= 100, `Expected >= 100 cR, got ${bal1}`);
  const sGet2 = await seasonsGet({ request: makeReq(`https://halostats.cc/api/seasons?player_id=${pid}`), env });
  const sJson2 = await sGet2.json();
  assert.equal(sJson2.wallet.credits_balance, bal1, "Re-sync must be idempotent");

  // Unlock Tier 1 Assault Rifle (np_100 = 50 cR)
  const unl1 = await signedSeasonsPost({ action: "unlock", np_id: 100, player_id: pid });
  assert.equal(unl1.status, 200);
  const uJson1 = await unl1.json();
  assert.equal(uJson1.wallet.credits_balance, bal1 - 50);
  assert.ok(uJson1.unlocked_np_ids.includes(100));

  // Drain/verify insufficient credits guard if cost > balance
  await signedSeasonsPost({ action: "unlock", np_id: 147, player_id: pid }); // 200 cR (bal -> bal1 - 250)
  const poorPidRes = await signedSeasonsPost({ action: "unlock", np_id: 148, player_id: pid }); // 200 cR
  assert.equal(poorPidRes.status, 400);

  // Account creation + 6-digit link_device carries device wallet & unlocks without double starter bonus
  const regRes = await statsPost({
    request: makeReq("https://halostats.cc/api/stats", "POST", {
      action: "register", username: "season_tester", profile_name: "Mota-Lev", password: "test-password-123"
    }),
    env
  });
  assert.equal(regRes.status, 200);
  const regJson = await regRes.json();
  const linkPost = await signedPost("https://halostats.cc/api/stats", "/api/stats", {
    player_id: pid, game_id: "faberce", gamertag: "Mota-Lev", link_code: "654321",
    career: { total_matches: 5, total_score: 4200 }
  });
  assert.equal(linkPost.status, 200);
  const ldRes = await statsPost({
    request: makeReq("https://halostats.cc/api/stats", "POST", {
      action: "link_device", code: "654321", device_label: "Test PC"
    }, { Authorization: `Bearer ${regJson.token}` }),
    env
  });
  assert.equal(ldRes.status, 200);
  const acctSeasons = await seasonsGet({
    request: makeReq("https://halostats.cc/api/seasons", "GET", null, { Authorization: `Bearer ${regJson.token}` }),
    env
  });
  assert.equal(acctSeasons.status, 200);
  const acctJson = await acctSeasons.json();
  assert.ok(acctJson.unlocked_np_ids.includes(100));
  assert.equal(acctJson.wallet.credits_balance, bal1 - 250, "Merged account must not double-grant welcome bonus");
  console.log("[PASS] Seasons wallet, idempotent credit grants, unlock deduction, insufficient-cR 400 & device merge");

  // 5. Phase 3 Cloud Saves Sync (/api/saves): auth enforcement, multi-chunk push/pull, stale cleanup, cross-PC portability & isolation
  const unauthSaves = await savesGet({ request: makeReq("https://halostats.cc/api/saves?action=manifest"), env });
  assert.equal(unauthSaves.status, 401);

  const regRes2 = await statsPost({
    request: makeReq("https://halostats.cc/api/stats", "POST", {
      action: "register", username: "cloud_other", profile_name: "OtherUser", password: "test-password-456"
    }),
    env
  });
  assert.equal(regRes2.status, 200);
  const regJson2 = await regRes2.json();

  const encSave = new TextEncoder().encode("FSV1_FAKE_ZLIB_SAVE_ARCHIVE_BYTES_0123456789");
  const fullSha = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", encSave)))
    .map((b) => b.toString(16).padStart(2, "0")).join("");
  const c0 = Buffer.from(encSave.slice(0, 16)).toString("base64");
  const c1 = Buffer.from(encSave.slice(16, 32)).toString("base64");
  const c2 = Buffer.from(encSave.slice(32)).toString("base64");

  const authHdrA = { Authorization: `Bearer ${regJson.token}` };
  const authHdrB = { Authorization: `Bearer ${regJson2.token}` };

  // 3-chunk push from PC #1
  let cp = await (await savesPost({
    request: makeReq("https://halostats.cc/api/saves", "POST", {
      action: "push_chunk", scope: "faberce", chunk_index: 0, chunk_count: 3, sha256: fullSha,
      raw_size: 1024, comp_size: encSave.length, file_count: 5, profile_name: "Mota-Lev", device_id: "PC_ONE", data_b64: c0
    }, authHdrA), env
  })).json();
  assert.equal(cp.committed, false);
  cp = await (await savesPost({
    request: makeReq("https://halostats.cc/api/saves", "POST", {
      action: "push_chunk", scope: "faberce", chunk_index: 1, chunk_count: 3, sha256: fullSha,
      raw_size: 1024, comp_size: encSave.length, file_count: 5, profile_name: "Mota-Lev", device_id: "PC_ONE", data_b64: c1
    }, authHdrA), env
  })).json();
  assert.equal(cp.committed, false);
  cp = await (await savesPost({
    request: makeReq("https://halostats.cc/api/saves", "POST", {
      action: "push_chunk", scope: "faberce", chunk_index: 2, chunk_count: 3, sha256: fullSha,
      raw_size: 1024, comp_size: encSave.length, file_count: 5, profile_name: "Mota-Lev", device_id: "PC_ONE", data_b64: c2
    }, authHdrA), env
  })).json();
  assert.equal(cp.committed, true);
  assert.equal(cp.revision, 1);

  // Pull on PC #2 using same account Bearer token & reassemble chunks
  const mA = await (await savesGet({ request: makeReq("https://halostats.cc/api/saves?action=manifest", "GET", null, authHdrA), env })).json();
  assert.equal(mA.scopes.length, 1);
  assert.equal(mA.scopes[0].scope, "faberce");
  assert.equal(mA.scopes[0].chunk_count, 3);
  const pulledParts = [];
  for (let ci = 0; ci < 3; ci++) {
    const pr = await (await savesGet({
      request: makeReq(`https://halostats.cc/api/saves?action=pull&scope=faberce&chunk=${ci}`, "GET", null, authHdrA), env
    })).json();
    assert.equal(pr.ok, true);
    pulledParts.push(Buffer.from(pr.data_b64, "base64"));
  }
  assert.equal(Buffer.concat(pulledParts).toString("utf8"), Buffer.from(encSave).toString("utf8"));

  // Account B cannot see or pull Account A's saves
  const mB = await (await savesGet({ request: makeReq("https://halostats.cc/api/saves?action=manifest", "GET", null, authHdrB), env })).json();
  assert.equal(mB.scopes.length, 0);
  const pB = await savesGet({ request: makeReq("https://halostats.cc/api/saves?action=pull&scope=faberce&chunk=0", "GET", null, authHdrB), env });
  assert.equal(pB.status, 404);

  // Shrinking to 1 chunk removes stale trailing chunks and increments revision
  const shrinkPush = await (await savesPost({
    request: makeReq("https://halostats.cc/api/saves", "POST", {
      action: "push", scope: "faberce", chunk_index: 0, chunk_count: 1, sha256: fullSha,
      raw_size: 512, comp_size: 16, file_count: 2, data_b64: c0
    }, authHdrA), env
  })).json();
  assert.equal(shrinkPush.committed, true);
  assert.equal(shrinkPush.revision, 2);
  const staleChunk = await savesGet({ request: makeReq("https://halostats.cc/api/saves?action=pull&scope=faberce&chunk=1", "GET", null, authHdrA), env });
  assert.equal(staleChunk.status, 400);

  // Reject invalid scope
  const badScope = await savesPost({
    request: makeReq("https://halostats.cc/api/saves", "POST", { action: "push", scope: "invalid_scope", data_b64: c0, sha256: fullSha }, authHdrA), env
  });
  assert.equal(badScope.status, 400);
  console.log("[PASS] /api/saves cloud sync (401 auth, 3-chunk push/pull, cross-PC portability, account isolation, stale chunk cleanup)");

  // 6. v5.2.1 Security & Hardening Regressions
  // 6a. Weak <8 char password rejected
  const shortPwRes = await statsPost({
    request: makeReq("https://halostats.cc/api/stats", "POST", { action: "register", username: "weak_pw_user", password: "1234567" }),
    env
  });
  assert.equal(shortPwRes.status, 400);

  // 6b. No global accounts dump in GET /api/stats + unlink_device works
  const statsListRes = await statsGet({ request: makeReq("https://halostats.cc/api/stats", "GET", null, authHdrA), env });
  const statsListJson = await statsListRes.json();
  assert.equal(statsListJson.accounts.length, 1);
  assert.equal(statsListJson.accounts[0].username, "season_tester");

  // 6c. Ed25519 key bind hijack without HMAC proof onto HMAC-enrolled profile -> 403
  const kp = await crypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
  const rawPub = new Uint8Array(await crypto.subtle.exportKey("raw", kp.publicKey));
  const edPubHex = Array.from(rawPub).map((b) => b.toString(16).padStart(2, "0")).join("");
  const edRaw = JSON.stringify({ action: "generate_device_code", device_id: pid });
  const edTs = Math.floor(Date.now() / 1000);
  const enc = new TextEncoder();
  const edBodyHash = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", enc.encode(edRaw))))
    .map((b) => b.toString(16).padStart(2, "0")).join("");
  const edCanon = `POST\n/api/stats\n${edTs}\n${pid}\n${edBodyHash}`;
  const edSig = Array.from(new Uint8Array(await crypto.subtle.sign("Ed25519", kp.privateKey, enc.encode(edCanon))))
    .map((b) => b.toString(16).padStart(2, "0")).join("");
  const hijackRes = await statsPost({
    request: new Request("https://halostats.cc/api/stats", {
      method: "POST",
      body: edRaw,
      headers: {
        "Content-Type": "application/json",
        "X-Faber-Player": pid,
        "X-Faber-Ts": String(edTs),
        "X-Faber-PubKey": `ed25519:${edPubHex}`,
        "X-Faber-EdSig": edSig
      }
    }),
    env
  });
  assert.equal(hijackRes.status, 403);

  // 6d. Unsigned legacy POST rejection across endpoints + strict fileshare base64 XSS check
  const legFs = await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", { action: "upload", player_id: "NEWDEV01", image_b64: "iVBORw0KAAAA" }),
    env
  });
  assert.equal(legFs.status, 401);
  const xssFs = await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", {
      action: "upload", title: "XSS", image_b64: "iVBORw0K\" onerror=\"alert(1)"
    }, authHdrA),
    env
  });
  assert.equal(xssFs.status, 400);
  const legChal = await challengesPost({
    request: makeReq("https://halostats.cc/api/challenges", "POST", { action: "claim", player_id: "NEWDEV02", challenge_id: "community_map_tester" }),
    env
  });
  assert.equal(legChal.status, 401);

  // 6e. Lobbies BOLA protection + Party join_token redaction unauth
  const lbyHost = await lobbiesPost({
    request: makeReq("https://halostats.cc/api/lobbies", "POST", {
      action: "host_heartbeat", lobby_id: "lby_owner_a", player_id: pid, title: "Host A Game"
    }, authHdrA),
    env
  });
  assert.equal(lbyHost.status, 200);
  const lbyBola = await lobbiesPost({
    request: makeReq("https://halostats.cc/api/lobbies", "POST", {
      action: "host_close", lobby_id: "lby_owner_a", player_id: "OTHER999"
    }, authHdrB),
    env
  });
  assert.equal(lbyBola.status, 403);

  await partyPost({
    request: makeReq("https://halostats.cc/api/party", "POST", { action: "create", player_id: pid, gamertag: "Mota-Lev" }, authHdrA),
    env
  });
  await partyPost({
    request: makeReq("https://halostats.cc/api/party", "POST", { action: "launch", player_id: pid, join_token: "SECRET-JOIN-999" }, authHdrA),
    env
  });
  const unauthParty = await (await partyGet({ request: makeReq(`https://halostats.cc/api/party?player_id=${pid}`), env })).json();
  assert.equal(unauthParty.party.join_token, "");
  const authParty = await (await partyGet({ request: makeReq(`https://halostats.cc/api/party?player_id=${pid}`, "GET", null, authHdrA), env })).json();
  assert.equal(authParty.party.join_token, "SECRET-JOIN-999");

  // 6f. Social GET poll DM/invites redaction unauth + signed GET poll access + friend self-accept blocked
  const pidB = "B1B2C3D4E5F60708";
  await signedSocialPost({ action: "heartbeat", player_id: pid, gamertag: "Mota-Lev" });
  const linkPostB = await statsPost({
    request: makeReq("https://halostats.cc/api/stats", "POST", {
      action: "link_device", code: (await (async () => {
        const sc = await statsPost({ request: makeReq("https://halostats.cc/api/stats", "POST", { action: "generate_device_code", device_id: pid }), env });
        return sc.status;
      })())
    }),
    env
  });
  assert.equal(linkPostB.status, 401);
  await socialPost({
    request: makeReq("https://halostats.cc/api/social", "POST", { action: "chat_send", player_id: pid, channel: 2, target_id: pidB, body: "Secret DM" }, authHdrA),
    env
  });
  await socialPost({
    request: makeReq("https://halostats.cc/api/social", "POST", { action: "invite_send", player_id: pid, to_id: pid, map_mode: "Lockout", join_address: "10.0.0.1" }, authHdrA),
    env
  });
  const pollUnauth = await (await socialGet({ request: makeReq(`https://halostats.cc/api/social?action=poll&player_id=${pid}`), env })).json();
  assert.equal(pollUnauth.invites.length, 0);
  assert.ok(!pollUnauth.messages.some((m) => m.body === "Secret DM"));

  // Signed GET poll receives DMs & invites
  const getTs = Math.floor(Date.now() / 1000);
  const emptyHash = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", enc.encode(""))))
    .map((b) => b.toString(16).padStart(2, "0")).join("");
  const getCanon = `GET\n/api/social\n${getTs}\n${pid}\n${emptyHash}`;
  const getKey = await crypto.subtle.importKey("raw", enc.encode(secretHex), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const getSig = Array.from(new Uint8Array(await crypto.subtle.sign("HMAC", getKey, enc.encode(getCanon))))
    .map((b) => b.toString(16).padStart(2, "0")).join("");
  const pollSigned = await (await socialGet({
    request: makeReq(`https://halostats.cc/api/social?action=poll&player_id=${pid}`, "GET", null, {
      "X-Faber-Player": pid, "X-Faber-Ts": String(getTs), "X-Faber-Enroll": secretHex, "X-Faber-Sig": getSig
    }),
    env
  })).json();
  assert.equal(pollSigned.invites.length, 1);
  assert.ok(pollSigned.messages.some((m) => m.body === "Secret DM"));

  // Friend self-accept blocked (sender cannot accept own pending request)
  await socialPost({
    request: makeReq("https://halostats.cc/api/social", "POST", { action: "friend_request", player_id: pid, target_id: pidB }, authHdrA),
    env
  });
  const selfAcc = await socialPost({
    request: makeReq("https://halostats.cc/api/social", "POST", { action: "friend_respond", player_id: pid, from_id: pidB, accept: true }, authHdrA),
    env
  });
  assert.equal(selfAcc.status, 403);

  // 6g. Account B cannot inflate seasons wallet using Account A's player_id fallback
  const bSeasons = await (await seasonsGet({
    request: makeReq(`https://halostats.cc/api/seasons?player_id=${pid}`, "GET", null, authHdrB),
    env
  })).json();
  assert.equal(bSeasons.wallet.credits_balance, 100, "Account B must only get starter 100 cR, never Account A device credits");

  // 6h. Unlink device removes linked_devices entry from Account A
  const unlinkRes = await statsPost({
    request: makeReq("https://halostats.cc/api/stats", "POST", { action: "unlink_device", device_id: pid }, authHdrA),
    env
  });
  assert.equal(unlinkRes.status, 200);
  const unlinkJson = await unlinkRes.json();
  assert.equal(unlinkJson.account.linked_devices.length, 0);

  // 6i. Fileshare per-user like deduplication (duplicate like idempotent, distinct user increments, missing -> 404)
  const fsUpload = await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", {
      action: "upload",
      title: "Clean Shot",
      image_b64: "iVBORw0KAAAA"
    }, authHdrA),
    env
  });
  assert.equal(fsUpload.status, 200);
  const fsUpJson = await fsUpload.json();
  const fsId = fsUpJson.item_id;
  assert.ok(fsId);

  const likeA1 = await (await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", { action: "like", item_id: fsId }, authHdrA),
    env
  })).json();
  assert.equal(likeA1.ok, true);
  assert.equal(likeA1.already_liked, false);
  assert.equal(likeA1.likes, 1);

  const likeA2 = await (await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", { action: "like", item_id: fsId }, authHdrA),
    env
  })).json();
  assert.equal(likeA2.ok, true);
  assert.equal(likeA2.already_liked, true);
  assert.equal(likeA2.likes, 1);

  const likeB1 = await (await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", { action: "like", item_id: fsId }, authHdrB),
    env
  })).json();
  assert.equal(likeB1.ok, true);
  assert.equal(likeB1.already_liked, false);
  assert.equal(likeB1.likes, 2);

  const fsList = await (await fileshareGet({ request: makeReq("https://halostats.cc/api/fileshare"), env })).json();
  const fsListed = fsList.items.find((x) => x.item_id === fsId);
  assert.equal(fsListed.likes, 2);

  const likeMissing = await filesharePost({
    request: makeReq("https://halostats.cc/api/fileshare", "POST", { action: "like", item_id: "fs_nonexistent" }, authHdrA),
    env
  });
  assert.equal(likeMissing.status, 404);
  console.log("[PASS] v5.2.2 security & functional regression suite (11 checks passed)");
}

runTests().catch((err) => {
  console.error(err);
  process.exit(1);
});
