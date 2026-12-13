/**
 * Cloudflare Pages Function — /api/lite-manifest (FaberOnline v5.0.1)
 * Publishes FaberOnline.exe Hub self-update metadata, FaberOnlineLite.dll runtime
 * version & SHA-256 digests, on-demand cosmetic asset URLs, and official SPV3.3 link.
 */

import { CORS_HEADERS, jsonResponse } from "../_lib/security.js";

const STABLE_MANIFEST = {
  channel: "stable",
  hub_version: "5.0.1",
  hub_release_tag: "v5.0.1",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnline-windows-release.zip",
  hub_zip_sha256: "f0b1b1333a09dd6331e9a750e6641ed5bd25d5ed5be9b45447e8924ddc26d192",
  lite_dll_version: "5.0.1",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnlineLite.dll",
  lite_dll_sha256: "8dea76fe850b3503ed88fed9cecec2b957ffd29a2315ebdfea64c2a80886b359"
};

const TESTING_MANIFEST = {
  channel: "testing",
  hub_version: "5.0.1",
  hub_release_tag: "v5.0.1-testing",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v5.0.1-testing/FaberOnline-windows-release.zip",
  hub_zip_sha256: "f0b1b1333a09dd6331e9a750e6641ed5bd25d5ed5be9b45447e8924ddc26d192",
  lite_dll_version: "5.0.1",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v5.0.1-testing/FaberOnlineLite.dll",
  lite_dll_sha256: "8dea76fe850b3503ed88fed9cecec2b957ffd29a2315ebdfea64c2a80886b359"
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
    cosmetics_version: "5.0.1",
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
