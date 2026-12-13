/**
 * Cloudflare Pages Function — /api/seasons
 * Non-expiring MCC-Style Seasons, Credits Wallet & Authoritative Unlock API.
 */

import {
  CORS_HEADERS,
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
        recent_ledger: []
      });
    }

    const metrics = await loadAggregateMetricsForOwner(db, ownerId, qPlayer);
    const { wallet, newly_granted } = await syncEarnedCreditsFromProfile(db, ownerId, metrics);
    const { unlocked_ids, unlocked_np_ids, unlocked_emblem_ids, unlocked_visor_ids, unlocked_fx_ids, unlocked_wskin_ids, unlocked_askin_ids, recent_ledger } = await getUnlocksAndLedger(db, ownerId);
    const receipt = await buildSignedReceipt(env, ownerId, wallet, unlocked_ids);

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
      receipt
    });
  } catch (err) {
    return jsonResponse({ ok: false, error: err.message }, 500);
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
      const verify = await verifyGameClientRequest(request, env, "/api/seasons", rawBody, reqPlayer);
      if (!verify.ok) {
        return jsonResponse({ ok: false, error: verify.error || "Authentication required." }, verify.status || 401);
      }
      if (verify.mode === "legacy" && !reqPlayer) {
        return jsonResponse({ ok: false, error: "Bearer account token or signed player headers required." }, 401);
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
    return jsonResponse({ ok: false, error: err.message }, 400);
  }
}
