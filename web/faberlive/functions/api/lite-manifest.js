/**
 * Cloudflare Pages Function — /api/lite-manifest (FaberOnline v5.5.0)
 * Publishes FaberOnline.exe Hub self-update metadata, FaberOnlineLite.dll runtime
 * version & SHA-256 digests, on-demand cosmetic asset URLs, and official SPV3.4 link.
 */

import { CORS_HEADERS, jsonResponse } from "../_lib/security.js";

const STABLE_MANIFEST = {
  channel: "stable",
  hub_version: "5.5.0",
  hub_release_tag: "v5.5.0",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnline-windows-release.zip",
  hub_zip_sha256: "595bf4ec1f6725c6017e5368007e38766acdc25b935a4dc2efb361c96c1c7041",
  lite_dll_version: "5.5.0",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/latest/download/FaberOnlineLite.dll",
  lite_dll_sha256: "e24af55cd71ebfe34fd7ef23f3e867f2c912937678a8f5a9aaeb45bfc65ab63f"
};

const TESTING_MANIFEST = {
  channel: "testing",
  hub_version: "5.7.3",
  hub_release_tag: "v5.7.3-testing",
  hub_zip_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v5.7.3-testing/FaberOnline-windows-release.zip",
  hub_zip_sha256: "e2d52dc3772caef32a7f9d822baeb46fdf6716decf2f545dbe28b5def0c5f553",
  lite_dll_version: "5.7.3",
  lite_dll_url: "https://github.com/SutlabSol/FaberSuite/releases/download/v5.7.3-testing/FaberOnlineLite.dll",
  lite_dll_sha256: "fb8a0271b3e44bddffd34a376094ae0062b5824d93610a7d22e52ef67764d212"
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
    cosmetics_version: "5.11.0",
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
