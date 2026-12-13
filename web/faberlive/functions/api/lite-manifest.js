/**
 * Cloudflare Pages Function — /api/lite-manifest (FaberOnline v4.9.0)
 * Publishes FaberOnline.exe Hub self-update metadata, FaberOnlineLite.dll runtime
 * version & SHA-256 digests, on-demand cosmetic asset URLs, and official SPV3.3 link.
 */

import { CORS_HEADERS, jsonResponse } from "../_lib/security.js";

const STABLE_MANIFEST = {
  channel: "stable",
  hub_version: "4.7.1",
  hub_release_tag: "v4.7.1",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnline-windows-release.zip",
  hub_zip_sha256: "fea84712dbb085a6325033143ad6696cccb51b697cf64b5b2dae24e25bec5c24",
  lite_dll_version: "4.7.1",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnlineLite.dll",
  lite_dll_sha256: "2e1000e4eef202c61d3b94737f7f1332836c8659a72d7a3023a9addc6878ead4"
};

const TESTING_MANIFEST = {
  channel: "testing",
  hub_version: "4.9.0",
  hub_release_tag: "v4.9.0-testing",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v4.9.0-testing/FaberOnline-windows-release.zip",
  hub_zip_sha256: "fea84712dbb085a6325033143ad6696cccb51b697cf64b5b2dae24e25bec5c24",
  lite_dll_version: "4.9.0",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v4.9.0-testing/FaberOnlineLite.dll",
  lite_dll_sha256: "2e1000e4eef202c61d3b94737f7f1332836c8659a72d7a3023a9addc6878ead4"
};

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const rawUrl = (context && context.request && context.request.url)
    ? context.request.url
    : "https://halostats.cc/api/lite-manifest";
  const url = new URL(rawUrl);
  const ch = String(url.searchParams.get("channel") || "stable").trim().toLowerCase() === "testing"
    ? "testing"
    : "stable";
  const active = ch === "testing" ? TESTING_MANIFEST : STABLE_MANIFEST;

  return jsonResponse({
    ok: true,
    service: "FaberOnline",
    channel: ch,
    lite_abi_version: 1,
    hub_version: active.hub_version,
    hub_release_tag: active.hub_release_tag,
    hub_zip_url: active.hub_zip_url,
    hub_zip_sha256: active.hub_zip_sha256,
    lite_dll_version: active.lite_dll_version,
    lite_dll_url: active.lite_dll_url,
    lite_dll_sha256: active.lite_dll_sha256,
    cosmetics_version: "4.9.0",
    emblems_fg_url: "https://halostats.cc/emblems_fg_atlas.png",
    emblems_bg_url: "https://halostats.cc/emblems_bg_atlas.png",
    nameplate_url_template: "https://halostats.cc/nameplates/np_{id}.png",
    spv3_moddb_url: "https://www.moddb.com/mods/spv3-for-halo-ce/downloads/spv330-release",
    channels: {
      stable: STABLE_MANIFEST,
      testing: TESTING_MANIFEST
    }
  });
}
