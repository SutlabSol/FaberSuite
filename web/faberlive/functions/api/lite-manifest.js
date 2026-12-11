/**
 * Cloudflare Pages Function — /api/lite-manifest (FaberOnline v4.0.0)
 * Publishes FaberOnlineLite.dll runtime version, on-demand cosmetic asset URLs,
 * and official SPV3.3 distribution link.
 */

import { CORS_HEADERS, jsonResponse } from "../_lib/security.js";

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet() {
  return jsonResponse({
    ok: true,
    service: "FaberOnline",
    lite_abi_version: 1,
    lite_dll_version: "4.0.0",
    lite_dll_url: "https://github.com/SutlabSol/FaberOnline/releases/latest/download/FaberOnlineLite.dll",
    lite_dll_sha256: "",
    cosmetics_version: "4.0.0",
    emblems_fg_url: "https://halostats.cc/emblems_fg_atlas.png",
    emblems_bg_url: "https://halostats.cc/emblems_bg_atlas.png",
    nameplate_url_template: "https://halostats.cc/nameplates/np_{id}.png",
    spv3_moddb_url: "https://www.moddb.com/mods/spv3-for-halo-ce/downloads/spv330-release"
  });
}
