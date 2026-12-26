import test from "node:test";
import assert from "node:assert/strict";

import { MEM_STORE } from "../functions/_lib/security.js";
import { onRequestGet as themesGet, onRequestPost as themesPost } from "../functions/api/themes.js";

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

function makeReq(url, method = "GET", token = "", body = null) {
  const headers = { "Content-Type": "application/json" };
  if (token) headers.Authorization = `Bearer ${token}`;
  return new Request(url, {
    method,
    headers,
    body: body ? JSON.stringify(body) : undefined
  });
}

const VALID_SHA = "a".repeat(64);
const GH_URL = "https://github.com/SutlabSol/FaberSuite/releases/download/v1.0/pack.zip";

test("themes API supports overlay (<=15 MiB) and faberce_ui (<=128 MiB) with ui_map_name and kind filter", async () => {
  MEM_STORE.accountsByUser.clear();
  MEM_STORE.accountsByToken.clear();
  const userTok = seedUser("u_author", "DEV01", "Author", 0);
  const adminTok = seedUser("u_admin", "DEV02", "Admin", 1);

  // Overlay theme > 15 MiB rejected
  const ovTooBig = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "submit",
      theme_kind: "overlay",
      theme_id: "ov_big_test",
      title: "Too Big Overlay",
      download_url: GH_URL,
      sha256: VALID_SHA,
      size_bytes: 20 * 1024 * 1024
    }),
    env: {}
  });
  assert.equal(ovTooBig.status, 400);

  // Reserved 'default' rejected for faberce_ui
  const fceReserved = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "submit",
      theme_kind: "faberce_ui",
      theme_id: "default",
      title: "Bad Reserved",
      download_url: GH_URL,
      sha256: VALID_SHA,
      size_bytes: 1024
    }),
    env: {}
  });
  assert.equal(fceReserved.status, 400);

  // Valid overlay theme (<= 15 MiB)
  const ovOk = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "submit",
      theme_kind: "overlay",
      theme_id: "ov_slate_test",
      title: "Slate Overlay",
      download_url: GH_URL,
      sha256: VALID_SHA,
      size_bytes: 2 * 1024 * 1024,
      ui_map_name: "maps/should_be_ignored.map"
    }),
    env: {}
  });
  assert.equal(ovOk.status, 200);
  const ovJson = await ovOk.json();
  assert.equal(ovJson.theme_kind, "overlay");
  assert.equal(ovJson.ui_map_name, "");

  // Valid FaberCE UI theme pack with bundled custom UI map (64 MiB OK)
  const fceOk = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "submit",
      theme_kind: "faberce_ui",
      theme_id: "h3_ui_bundle",
      title: "Halo 3 UI Pack",
      download_url: GH_URL,
      sha256: VALID_SHA,
      size_bytes: 64 * 1024 * 1024,
      ui_map_name: "maps/halo3_ui.map"
    }),
    env: {}
  });
  assert.equal(fceOk.status, 200);
  const fceJson = await fceOk.json();
  assert.equal(fceJson.theme_kind, "faberce_ui");
  assert.equal(fceJson.ui_map_name, "maps/halo3_ui.map");

  // FaberCE UI theme > 128 MiB rejected
  const fceTooBig = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "submit",
      theme_kind: "faberce_ui",
      theme_id: "h3_too_big",
      title: "Too Big UI Pack",
      download_url: GH_URL,
      sha256: VALID_SHA,
      size_bytes: 140 * 1024 * 1024
    }),
    env: {}
  });
  assert.equal(fceTooBig.status, 400);

  // Path traversal in ui_map_name stripped cleanly
  const fceTrav = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "submit",
      theme_kind: "faberce_ui",
      theme_id: "h3_trav_test",
      title: "Trav Test",
      download_url: GH_URL,
      sha256: VALID_SHA,
      size_bytes: 1024,
      ui_map_name: "../evil/ui.map"
    }),
    env: {}
  });
  assert.equal(fceTrav.status, 200);
  assert.equal((await fceTrav.json()).ui_map_name, "");

  // Admin approves both
  for (const tid of ["ov_slate_test", "h3_ui_bundle"]) {
    const rev = await themesPost({
      request: makeReq("https://halostats.cc/api/themes", "POST", adminTok, {
        action: "review",
        theme_id: tid,
        decision: "approved"
      }),
      env: {}
    });
    assert.equal(rev.status, 200);
  }

  // Filter ?kind=faberce_ui returns only FaberCE UI pack with ui_map_name
  const gFce = await themesGet({
    request: makeReq("https://halostats.cc/api/themes?kind=faberce_ui"),
    env: {}
  });
  const gFceJson = await gFce.json();
  assert.equal(gFceJson.ok, true);
  assert.ok(gFceJson.themes.some((t) => t.theme_id === "h3_ui_bundle" && t.ui_map_name === "maps/halo3_ui.map"));
  assert.ok(!gFceJson.themes.some((t) => t.theme_id === "ov_slate_test"));

  // Filter ?kind=overlay returns only overlay theme
  const gOv = await themesGet({
    request: makeReq("https://halostats.cc/api/themes?kind=overlay"),
    env: {}
  });
  const gOvJson = await gOv.json();
  assert.equal(gOvJson.ok, true);
  assert.ok(gOvJson.themes.some((t) => t.theme_id === "ov_slate_test"));
  assert.ok(!gOvJson.themes.some((t) => t.theme_id === "h3_ui_bundle"));

  // Record install increments count
  const inst = await themesPost({
    request: makeReq("https://halostats.cc/api/themes", "POST", userTok, {
      action: "record_install",
      theme_id: "h3_ui_bundle"
    }),
    env: {}
  });
  assert.equal(inst.status, 200);
  assert.equal((await inst.json()).install_count, 1);
});
