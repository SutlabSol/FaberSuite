import assert from "node:assert/strict";
import { onRequestPost as statsPost, onRequestGet as statsGet } from "../web/faberlive/functions/api/stats.js";
import { onRequestPost as socialPost, onRequestGet as socialGet } from "../web/faberlive/functions/api/social.js";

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
}

runTests().catch((err) => {
  console.error(err);
  process.exit(1);
});
