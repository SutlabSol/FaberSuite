/**
 * Cloudflare Pages Function — /api/lite-manifest (FaberOnline v5.2.2)
 * Publishes FaberOnline.exe Hub self-update metadata, FaberOnlineLite.dll runtime
 * version & SHA-256 digests, on-demand cosmetic asset URLs, and official SPV3.4 link.
 */

import { CORS_HEADERS, jsonResponse } from "../_lib/security.js";

const STABLE_MANIFEST = {
  channel: "stable",
  hub_version: "5.2.2",
  hub_release_tag: "v5.2.2",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnline-windows-release.zip",
  hub_zip_sha256: "ed3126e0a53a6cc2dd28af796468042f752a20061f094257d8560c8f326e40dd",
  lite_dll_version: "5.2.2",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnlineLite.dll",
  lite_dll_sha256: "de09598d7fa6a58b30631985abedbe095e044dc340a4b3c82ab70e0097ff8bce"
};

const TESTING_MANIFEST = {
  channel: "testing",
  hub_version: "5.2.2",
  hub_release_tag: "v5.2.2-testing",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v5.2.2-testing/FaberOnline-windows-release.zip",
  hub_zip_sha256: "ed3126e0a53a6cc2dd28af796468042f752a20061f094257d8560c8f326e40dd",
  lite_dll_version: "5.2.2",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v5.2.2-testing/FaberOnlineLite.dll",
  lite_dll_sha256: "de09598d7fa6a58b30631985abedbe095e044dc340a4b3c82ab70e0097ff8bce"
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
    cosmetics_version: "5.2.2",
    emblems_fg_url: "https://halostats.cc/emblems_fg_atlas.png",
    emblems_bg_url: "https://halostats.cc/emblems_bg_atlas.png",
    nameplate_url_template: "https://halostats.cc/nameplates/np_{id}.png",
    spv3_download_url: "https://www.mediafire.com/folder/thwyn9vvbyakx/12-13-26",
    spv3_moddb_url: "https://www.mediafire.com/folder/thwyn9vvbyakx/12-13-26",
    channels: {
      stable: STABLE_MANIFEST,
      testing: TESTING_MANIFEST
    }
  });
}
