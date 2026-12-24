/**
 * Cloudflare Pages Function — /api/seasons
 * Non-expiring MCC-Style Seasons, Credits Wallet & Authoritative Unlock API.
 */

import {
  CORS_HEADERS,
  MEM_STORE,
  jsonResponse,
  resolveAccountByToken,
  verifyGameClientRequest
} from "../_lib/security.js";
import {
  ARMOR_EFFECTS,
  ARMOR_SKINS,
  SEASONS,
  SEASON_ITEMS,
  SEASON_ITEMS_BY_ID,
  SEASON_ITEMS_BY_NP_ID,
  SEASON_ITEMS_BY_EMBLEM_ID,
  SEASON_ITEMS_BY_VISOR_ID,
  SEASON_ITEMS_BY_FX_ID,
  SEASON_ITEMS_BY_WSKIN_ID,
  SEASON_ITEMS_BY_ASKIN_ID,
  VISOR_STYLES,
  WEAPON_SKINS
} from "../_lib/seasons_catalog.js";
import {
  buildSignedReceipt,
  ensureSeasonsSchema,
  getUnlocksAndLedger,
  loadAggregateMetricsForOwner,
  resolveOwnerKey,
  syncEarnedCreditsFromProfile,
  unlockSeasonItem
} from "../_lib/seasons_ledger.js";

function sanitizeEquippedEmblem(raw) {
  const e = (raw && typeof raw === "object") ? raw : {};
  return {
    fg: Math.max(0, Math.min(195, Number(e.fg ?? e.foreground ?? 0))),
    bg: Math.max(0, Math.min(15, Number(e.bg ?? e.background ?? 1))),
    toggle: Number(e.toggle ?? e.secondary_layer ?? 1) ? 1 : 0,
    c1: Math.max(0, Math.min(17, Number(e.c1 ?? e.primary_color ?? 11))),
    c2: Math.max(0, Math.min(17, Number(e.c2 ?? e.secondary_color ?? 0))),
    c3: Math.max(0, Math.min(17, Number(e.c3 ?? e.background_color ?? 3))),
    nameplate: Math.max(0, Math.min(511, Number(e.nameplate ?? 0)))
  };
}

function sanitizeEquippedArmor(raw) {
  const a = (raw && typeof raw === "object") ? raw : {};
  const regs = Array.isArray(a.regions) ? a.regions.slice(0, 8).map((x) => Number(x || 0)) : [0, 0, 0, 0, 0, 0, 0, 0];
  while (regs.length < 8) regs.push(0);
  return {
    species: Number(a.species ?? 0),
    elite_preset: Number(a.elite_preset ?? 0),
    spartan_preset: Number(a.spartan_preset ?? 0),
    primary_color: Number(a.primary_color ?? 11),
    secondary_color: Number(a.secondary_color ?? 0),
    visor_color: Number(a.visor_color ?? 4),
    visor_style: Math.max(0, Math.min(15, Number(a.visor_style ?? 0))),
    armor_fx: Math.max(0, Math.min(15, Number(a.armor_fx ?? 0))),
    weapon_skin: Math.max(0, Math.min(15, Number(a.weapon_skin ?? 0))),
    armor_skin: Math.max(0, Math.min(15, Number(a.armor_skin ?? 0))),
    regions: regs
  };
}

function tryJsonParse(str, fallback) {
  try { return str ? JSON.parse(str) : fallback; } catch (_) { return fallback; }
}

async function resolveEquippedSnapshot(db, qPlayer, acc) {
  let targetPid = qPlayer || "";
  if (!targetPid && acc) {
    if (Array.isArray(acc.linked_devices) && acc.linked_devices.length > 0 && acc.linked_devices[0].device_id) {
      targetPid = String(acc.linked_devices[0].device_id).trim().toUpperCase();
    } else if (db && acc.user_id) {
      try {
        const dRow = await db.prepare("SELECT device_id FROM user_linked_devices WHERE user_id = ?1 ORDER BY linked_at ASC LIMIT 1")
          .bind(acc.user_id).first();
        if (dRow && dRow.device_id) targetPid = String(dRow.device_id).trim().toUpperCase();
      } catch (_) {}
    }
    if (!targetPid && acc.user_id) targetPid = String(acc.user_id).trim().toUpperCase();
  }
  if (!targetPid) return null;

  let presRow = null;
  let spPayload = null;
  if (db) {
    try {
      presRow = await db.prepare("SELECT * FROM social_presence WHERE player_id = ?1").bind(targetPid).first();
    } catch (_) {}
    try {
      const sp = await db.prepare("SELECT payload_json FROM spartan_profiles WHERE player_id = ?1").bind(targetPid).first();
      if (sp && sp.payload_json) spPayload = tryJsonParse(sp.payload_json, null);
    } catch (_) {}
  } else {
    presRow = MEM_STORE.presence.get(targetPid) || null;
  }

  const embRaw = (presRow && presRow.emblem_json) ? tryJsonParse(presRow.emblem_json, null) : (spPayload && spPayload.emblem);
  const armRaw = (presRow && presRow.armor_json) ? tryJsonParse(presRow.armor_json, null) : (spPayload && spPayload.armor_loadout);
  const rev = Math.max(Number((presRow && presRow.cosmetics_rev) || 0), Number((spPayload && spPayload.cosmetics_rev) || 0));
  return {
    player_id: targetPid,
    cosmetics_rev: rev,
    emblem: sanitizeEquippedEmblem(embRaw),
    armor_loadout: sanitizeEquippedArmor(armRaw),
    clan_tag: String((presRow && presRow.clan_tag) || (spPayload && spPayload.clan_tag) || ""),
    country_idx: Math.max(0, Math.min(23, Number(presRow ? presRow.country_idx : ((spPayload && spPayload.country_code_idx) || 0))))
  };
}

export async function onRequestOptions() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

export async function onRequestGet(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureSeasonsSchema(db);

    const url = new URL(request.url);
    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const qPlayer = String(url.searchParams.get("player_id") || url.searchParams.get("player") || "").trim().toUpperCase();

    const compact = url.searchParams.get("compact") === "1";
    const ownerId = await resolveOwnerKey(db, qPlayer, acc);
    if (!ownerId) {
      return jsonResponse({
        ok: true,
        owner_id: "",
        seasons: SEASONS,
        visor_styles: VISOR_STYLES,
        armor_effects: ARMOR_EFFECTS,
        weapon_skins: WEAPON_SKINS,
        armor_skins: ARMOR_SKINS,
        catalog: compact ? [] : SEASON_ITEMS,
        wallet: { credits_balance: 0, lifetime_earned: 0, lifetime_spent: 0 },
        unlocked_ids: [],
        unlocked_np_ids: [],
        unlocked_emblem_ids: [],
        unlocked_visor_ids: [],
        unlocked_fx_ids: [],
        unlocked_wskin_ids: [],
        unlocked_askin_ids: [],
        recent_ledger: [],
        equipped: null
      });
    }

    const metrics = await loadAggregateMetricsForOwner(db, ownerId, qPlayer);
    const { wallet, newly_granted } = await syncEarnedCreditsFromProfile(db, ownerId, metrics);
    const { unlocked_ids, unlocked_np_ids, unlocked_emblem_ids, unlocked_visor_ids, unlocked_fx_ids, unlocked_wskin_ids, unlocked_askin_ids, recent_ledger } = await getUnlocksAndLedger(db, ownerId);
    const receipt = await buildSignedReceipt(env, ownerId, wallet, unlocked_ids);
    const equipped = await resolveEquippedSnapshot(db, qPlayer, acc);

    return jsonResponse({
      ok: true,
      owner_id: ownerId,
      newly_granted,
      seasons: SEASONS,
      visor_styles: VISOR_STYLES,
      armor_effects: ARMOR_EFFECTS,
      weapon_skins: WEAPON_SKINS,
      armor_skins: ARMOR_SKINS,
      catalog: compact ? [] : SEASON_ITEMS,
      wallet,
      unlocked_ids,
      unlocked_np_ids,
      unlocked_emblem_ids,
      unlocked_visor_ids,
      unlocked_fx_ids,
      unlocked_wskin_ids,
      unlocked_askin_ids,
      recent_ledger,
      equipped,
      receipt
    });
  } catch (err) {
    console.error("GET /api/seasons failed:", err);
    return jsonResponse({ ok: false, error: "Failed to load seasons data." }, 500);
  }
}

export async function onRequestPost(context) {
  const { request, env } = context;
  try {
    const db = (env && env.DB) || null;
    if (db) await ensureSeasonsSchema(db);

    const rawBody = await request.text();
    let body = {};
    try { body = rawBody ? JSON.parse(rawBody) : {}; } catch (_) { body = {}; }

    const auth = request.headers.get("Authorization") || "";
    const bearer = auth.replace(/^Bearer\s+/i, "").trim();
    const acc = bearer ? await resolveAccountByToken(env, bearer) : null;
    const reqPlayer = String(body.player_id || request.headers.get("X-Faber-Player") || "").trim().toUpperCase();

    if (!acc) {
      const hasSigHdr = Boolean(
        request.headers.get("X-Faber-Player") ||
        request.headers.get("X-Faber-Sig") ||
        request.headers.get("X-Faber-EdSig")
      );
      if (bearer && !hasSigHdr) {
        return jsonResponse({ ok: false, error: "Your session has expired. Please sign in again." }, 401);
      }
      const verify = await verifyGameClientRequest(request, env, "/api/seasons", rawBody, reqPlayer);
      if (!verify.ok || verify.mode === "legacy" || !reqPlayer) {
        return jsonResponse({ ok: false, error: verify.error || "Bearer account token or signed player headers required." }, verify.status || 401);
      }
    } else if (reqPlayer) {
      const owns = reqPlayer === String(acc.user_id || "").toUpperCase() ||
        (acc.linked_devices || []).some((d) => String(d.device_id || "").toUpperCase() === reqPlayer);
      if (!owns) {
        return jsonResponse({ ok: false, error: "Session token does not own target player_id." }, 403);
      }
    }

    const ownerId = await resolveOwnerKey(db, reqPlayer, acc);
    if (!ownerId) {
      return jsonResponse({ ok: false, error: "Missing player_id or signed-in account." }, 400);
    }

    const metrics = await loadAggregateMetricsForOwner(db, ownerId, reqPlayer);
    const syncRes = await syncEarnedCreditsFromProfile(db, ownerId, metrics);

    const action = String(body.action || "sync").trim().toLowerCase();
    if (action === "unlock") {
      let item = null;
      if (body.item_id) {
        item = SEASON_ITEMS_BY_ID.get(String(body.item_id)) || null;
      } else if (body.emblem_id !== undefined) {
        item = SEASON_ITEMS_BY_EMBLEM_ID.get(Number(body.emblem_id)) || null;
      } else if (body.visor_id !== undefined) {
        item = SEASON_ITEMS_BY_VISOR_ID.get(Number(body.visor_id)) || null;
      } else if (body.fx_id !== undefined) {
        item = SEASON_ITEMS_BY_FX_ID.get(Number(body.fx_id)) || null;
      } else if (body.wskin_id !== undefined) {
        item = SEASON_ITEMS_BY_WSKIN_ID.get(Number(body.wskin_id)) || null;
      } else if (body.askin_id !== undefined) {
        item = SEASON_ITEMS_BY_ASKIN_ID.get(Number(body.askin_id)) || null;
      } else if (body.np_id !== undefined) {
        item = SEASON_ITEMS_BY_NP_ID.get(Number(body.np_id)) || null;
      }
      if (!item) {
        return jsonResponse({ ok: false, error: "Unknown season item." }, 404);
      }
      const unlRes = await unlockSeasonItem(db, ownerId, item);
      if (!unlRes.ok) {
        return jsonResponse({
          ok: false,
          error: unlRes.error,
          wallet: unlRes.wallet
        }, unlRes.status || 400);
      }
      const { unlocked_ids, unlocked_np_ids, unlocked_emblem_ids, unlocked_visor_ids, unlocked_fx_ids, unlocked_wskin_ids, unlocked_askin_ids, recent_ledger } = await getUnlocksAndLedger(db, ownerId);
      const receipt = await buildSignedReceipt(env, ownerId, unlRes.wallet, unlocked_ids);
      return jsonResponse({
        ok: true,
        already_unlocked: Boolean(unlRes.already_unlocked),
        unlocked_item: item,
        wallet: unlRes.wallet,
        unlocked_ids,
        unlocked_np_ids,
        unlocked_emblem_ids,
        unlocked_visor_ids,
        unlocked_fx_ids,
        unlocked_wskin_ids,
        unlocked_askin_ids,
        recent_ledger,
        receipt
      });
    }

    const { unlocked_ids, unlocked_np_ids, unlocked_emblem_ids, unlocked_visor_ids, unlocked_fx_ids, unlocked_wskin_ids, unlocked_askin_ids, recent_ledger } = await getUnlocksAndLedger(db, ownerId);
    const receipt = await buildSignedReceipt(env, ownerId, syncRes.wallet, unlocked_ids);
    return jsonResponse({
      ok: true,
      owner_id: ownerId,
      newly_granted: syncRes.newly_granted,
      wallet: syncRes.wallet,
      unlocked_ids,
      unlocked_np_ids,
      unlocked_emblem_ids,
      unlocked_visor_ids,
      unlocked_fx_ids,
      unlocked_wskin_ids,
      unlocked_askin_ids,
      recent_ledger,
      receipt
    });
  } catch (err) {
    console.error("POST /api/seasons failed:", err);
    return jsonResponse({ ok: false, error: "Season action failed." }, 400);
  }
}
