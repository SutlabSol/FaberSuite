#include "fs_live_ui_internal.h"
#include "fs_model3d.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void cycle_str_opt(char *dst, size_t cap, const char *const *opts, int count)
{
	int i, cur = -1;
	for (i = 0; i < count; i++)
	{
		if (strcmp(dst, opts[i]) == 0) { cur = i; break; }
	}
	snprintf(dst, cap, "%s", opts[(cur + 1) % count]);
}

static void compute_np_grid(
	float grid_x, float grid_y, float grid_w, float grid_h, float s,
	int *out_cols, int *out_rows, int *out_per_page,
	float *out_gap, float *out_cw, float *out_ch)
{
	int cols = 2, rows = 5;
	float gap = floorf(7.0f * s);
	float cw = floorf((grid_w - gap * (float)(cols - 1)) / (float)cols);
	float ch = floorf((grid_h - gap * (float)(rows - 1)) / (float)rows);
	float max_ch = floorf(44.0f * s);
	(void)grid_x;
	(void)grid_y;
	if (ch > max_ch) ch = max_ch;
	if (ch < floorf(32.0f * s)) ch = floorf(32.0f * s);
	*out_cols = cols;
	*out_rows = rows;
	*out_per_page = cols * rows;
	*out_gap = gap;
	*out_cw = cw;
	*out_ch = ch;
}


static int collect_emblem_ids(int filter, int out_ids[FS_EMBLEM_FG_COUNT])
{
	int i, n = 0;
	int start = 0, end = FS_EMBLEM_FG_COUNT;
	if (filter == 1) { start = 0; end = 24; }
	else if (filter == 2) { start = 24; end = FS_EMBLEM_STOCK_COUNT; }
	else if (filter == 3) { start = FS_EMBLEM_STOCK_COUNT; end = FS_EMBLEM_FG_COUNT; }
	for (i = start; i < end; i++) out_ids[n++] = i;
	return n;
}

static int collect_np_ids_for_pack(
	int pack_tab,
	int filter,
	const struct fs_faberlive_state *live,
	int out_ids[FS_MAX_PACK_NAMEPLATES])
{
	int i, n = 0;
	if (pack_tab <= 0)
	{
		for (i = 0; i < FS_NAMEPLATE_STOCK_COUNT; i++)
		{
			if (filter == 1 && i >= 16) continue;
			if (filter == 2 && (i < 16 || i >= 56)) continue;
			if (filter == 3 && i < 56) continue;
			out_ids[n++] = i;
		}
		return n;
	}
	{
		const struct fs_cosmetic_pack *pk = fs_cosmetics_pack_get(pack_tab - 1);
		if (!pk) return 0;
		for (i = 0; i < pk->item_count && n < FS_MAX_PACK_NAMEPLATES; i++)
		{
			const struct fs_pack_nameplate *it = fs_cosmetics_pack_np_get(pk->first_item + i);
			if (!it) continue;
			if (pk->season_num == 2)
			{
				if (filter == 1 && strcmp(it->category, "Battlefronts") != 0) continue;
				if (filter == 2 && strcmp(it->category, "Factions") != 0) continue;
				if (filter == 3 && strcmp(it->category, "Mythic") != 0) continue;
			}
			else
			{
				if (filter == 1 && strcmp(it->category, "Library") != 0) continue;
				if (filter == 2 && strcmp(it->category, "Terminals") != 0) continue;
				if (filter == 3 && !fs_faberlive_np_is_unlocked(live, it->id)) continue;
			}
			out_ids[n++] = it->id;
		}
	}
	return n;
}

static int collect_season_ids(int season_num, int tier_filter, int out_ids[FS_MAX_PACK_NAMEPLATES])
{
	int i, total = fs_cosmetics_pack_np_count(), n = 0;
	for (i = 0; i < total && n < FS_MAX_PACK_NAMEPLATES; i++)
	{
		const struct fs_pack_nameplate *it = fs_cosmetics_pack_np_get(i);
		const struct fs_cosmetic_pack *pk;
		if (!it) continue;
		pk = fs_cosmetics_pack_get(it->pack_idx);
		if (!pk || pk->season_num != season_num) continue;
		if (tier_filter > 0 && it->tier != tier_filter) continue;
		out_ids[n++] = it->id;
	}
	return n;
}

static int collect_s2_emblem_ids(int tier_filter, int out_ids[FS_EMBLEM_FG_COUNT])
{
	int fg, n = 0;
	for (fg = FS_EMBLEM_STOCK_COUNT; fg < FS_EMBLEM_FG_COUNT; fg++)
	{
		if (tier_filter > 0 && fs_cosmetics_s2_emblem_tier(fg) != tier_filter) continue;
		out_ids[n++] = fg;
	}
	return n;
}

static int collect_visor_ids(int tier_filter, int out_ids[FS_VISOR_STYLE_COUNT])
{
	int v, n = 0;
	for (v = 0; v < FS_VISOR_STYLE_COUNT; v++)
	{
		const struct fs_visor_style_desc *vs = fs_cosmetics_visor_get(v);
		if (tier_filter > 0 && (!vs || vs->tier != tier_filter)) continue;
		out_ids[n++] = v;
	}
	return n;
}

static int collect_armor_fx_ids(int tier_filter, int out_ids[FS_ARMOR_FX_COUNT])
{
	int f, n = 0;
	for (f = 0; f < FS_ARMOR_FX_COUNT; f++)
	{
		const struct fs_armor_fx_desc *fx = fs_cosmetics_armor_fx_get(f);
		if (tier_filter > 0 && (!fx || fx->tier != tier_filter)) continue;
		out_ids[n++] = f;
	}
	return n;
}

static int collect_weapon_skin_ids(int tier_filter, int out_ids[FS_WEAPON_SKIN_COUNT])
{
	int w, n = 0;
	for (w = 0; w < FS_WEAPON_SKIN_COUNT; w++)
	{
		const struct fs_skin_desc *sk = fs_cosmetics_weapon_skin_get(w);
		if (tier_filter > 0 && (!sk || sk->tier != tier_filter)) continue;
		out_ids[n++] = w;
	}
	return n;
}

static int collect_armor_skin_ids(int tier_filter, int out_ids[FS_ARMOR_SKIN_COUNT])
{
	int a, n = 0;
	for (a = 0; a < FS_ARMOR_SKIN_COUNT; a++)
	{
		const struct fs_skin_desc *sk = fs_cosmetics_armor_skin_get(a);
		if (tier_filter > 0 && (!sk || sk->tier != tier_filter)) continue;
		out_ids[n++] = a;
	}
	return n;
}

static void draw_skin_swatch(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const struct fs_skin_desc *sk,
	unsigned char alpha)
{
	if (!art || !sk || w <= 4.0f || h <= 4.0f) return;
	fs_art_fill_rect(art->renderer, x, y, w, h, sk->lo_r, sk->lo_g, sk->lo_b, alpha);
	fs_art_fill_rect(art->renderer, x, y, floorf(w * 0.60f), floorf(h * 0.56f), sk->hi_r, sk->hi_g, sk->hi_b, alpha);
	if (sk->pattern == FS_SKIN_PAT_CAMO)
	{
		fs_art_fill_rect(art->renderer, x + floorf(w * 0.18f), y + floorf(h * 0.42f), floorf(w * 0.28f), floorf(h * 0.32f),
			sk->hi_r, sk->hi_g, sk->hi_b, alpha);
		fs_art_fill_rect(art->renderer, x + floorf(w * 0.64f), y + floorf(h * 0.16f), floorf(w * 0.24f), floorf(h * 0.36f),
			sk->spec_r, sk->spec_g, sk->spec_b, (unsigned char)(alpha * 3 / 4));
	}
	else if (sk->pattern == FS_SKIN_PAT_ALLOY || sk->pattern == FS_SKIN_PAT_MATTE)
	{
		fs_art_fill_rect(art->renderer, x + floorf(w * 0.08f), y + floorf(h * 0.18f), floorf(w * 0.84f), floorf(h * 0.18f),
			sk->spec_r, sk->spec_g, sk->spec_b, (unsigned char)(sk->pattern == FS_SKIN_PAT_ALLOY ? (alpha * 4 / 5) : (alpha / 3)));
	}
	else if (sk->pattern == FS_SKIN_PAT_STRIPE || sk->pattern == FS_SKIN_PAT_HAZARD)
	{
		float sx;
		for (sx = 0.12f; sx < 0.85f; sx += 0.28f)
		{
			fs_art_fill_rect(art->renderer, x + floorf(w * sx), y + 1.0f, floorf(w * 0.13f), h - 2.0f,
				sk->spec_r, sk->spec_g, sk->spec_b, (unsigned char)(alpha * 5 / 6));
		}
	}
	else if (sk->pattern == FS_SKIN_PAT_CIRCUIT)
	{
		fs_art_fill_rect(art->renderer, x + floorf(w * 0.12f), y + floorf(h * 0.38f), floorf(w * 0.76f), 2.0f,
			sk->spec_r, sk->spec_g, sk->spec_b, alpha);
		fs_art_fill_rect(art->renderer, x + floorf(w * 0.48f), y + floorf(h * 0.14f), 2.0f, floorf(h * 0.72f),
			sk->spec_r, sk->spec_g, sk->spec_b, alpha);
	}
	else if (sk->pattern == FS_SKIN_PAT_MYTHIC)
	{
		fs_art_fill_rect(art->renderer, x + floorf(w * 0.15f), y + floorf(h * 0.20f), floorf(w * 0.70f), floorf(h * 0.28f),
			sk->spec_r, sk->spec_g, sk->spec_b, alpha);
		fs_art_fill_rect(art->renderer, x, y + h - 3.0f, w, 3.0f, 56, 189, 248, alpha);
	}
	fs_art_fill_rect(art->renderer, x, y + h - 2.0f, w, 2.0f, sk->spec_r, sk->spec_g, sk->spec_b, (unsigned char)(alpha * 4 / 5));
}

static void draw_armor_fx_swatch(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const struct fs_armor_fx_desc *fx,
	unsigned char alpha)
{
	float cx, cy;
	if (!art || !fx || w <= 8.0f || h <= 8.0f) return;
	cx = x + w * 0.5f;
	cy = y + h * 0.5f;
	fs_art_fill_rect(art->renderer, x, y, w, h, 8, 16, 30, alpha);
	fs_art_fill_rect(art->renderer, x, y + h - 3.0f, w, 3.0f, fx->lo_r, fx->lo_g, fx->lo_b, alpha);
	if (fx->style == FS_FX_NONE)
	{
		fs_art_fill_rect(art->renderer, cx - floorf(w * 0.16f), cy - 1.5f, floorf(w * 0.32f), 3.0f,
			fx->hi_r, fx->hi_g, fx->hi_b, (unsigned char)(alpha * 2 / 3));
		return;
	}
	/* Soft outer halo band */
	fs_art_fill_rect(art->renderer, cx - floorf(h * 0.58f), cy - floorf(h * 0.34f),
		floorf(h * 1.16f), floorf(h * 0.68f), fx->lo_r, fx->lo_g, fx->lo_b, (unsigned char)(alpha / 2));
	if (fx->style == FS_FX_FLAME)
	{
		fs_art_fill_rect(art->renderer, cx - floorf(h * 0.32f), cy - floorf(h * 0.14f),
			floorf(h * 0.64f), floorf(h * 0.44f), fx->lo_r, fx->lo_g, fx->lo_b, alpha);
		fs_art_fill_rect(art->renderer, cx - floorf(h * 0.22f), cy - floorf(h * 0.36f),
			floorf(h * 0.20f), floorf(h * 0.50f), fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx + 2.0f, cy - floorf(h * 0.28f),
			floorf(h * 0.22f), floorf(h * 0.44f), fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx - 3.0f, cy - floorf(h * 0.08f),
			6.0f, floorf(h * 0.28f), 255, 255, 255, (unsigned char)(alpha * 3 / 4));
	}
	else if (fx->style == FS_FX_RING)
	{
		float rw = floorf(h * 0.78f), rh = floorf(h * 0.34f);
		fs_art_draw_rect(art->renderer, cx - rw * 0.5f, cy - rh * 0.5f, rw, rh, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_draw_rect(art->renderer, cx - rw * 0.34f, cy - rh * 0.85f, rw * 0.68f, rh * 0.55f, fx->lo_r, fx->lo_g, fx->lo_b, alpha);
		fs_art_fill_rect(art->renderer, cx - 2.5f, cy - 2.5f, 5.0f, 5.0f, 255, 255, 255, alpha);
	}
	else if (fx->style == FS_FX_LIGHTNING)
	{
		fs_art_fill_rect(art->renderer, cx - floorf(w * 0.24f), cy - 4.0f, floorf(w * 0.26f), 2.5f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx - 3.0f, cy - 4.0f, 6.0f, 8.0f, 255, 255, 255, alpha);
		fs_art_fill_rect(art->renderer, cx, cy + 1.5f, floorf(w * 0.24f), 2.5f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
	}
	else if (fx->style == FS_FX_CONFETTI)
	{
		fs_art_fill_rect(art->renderer, cx - 14.0f, cy - 6.0f, 5.0f, 5.0f, 244, 114, 182, alpha);
		fs_art_fill_rect(art->renderer, cx - 3.0f, cy - 9.0f, 5.0f, 5.0f, 253, 224, 71, alpha);
		fs_art_fill_rect(art->renderer, cx + 8.0f, cy - 4.0f, 5.0f, 5.0f, 56, 189, 248, alpha);
		fs_art_fill_rect(art->renderer, cx - 8.0f, cy + 3.0f, 5.0f, 5.0f, 52, 211, 153, alpha);
		fs_art_fill_rect(art->renderer, cx + 4.0f, cy + 4.0f, 5.0f, 5.0f, 168, 85, 247, alpha);
	}
	else if (fx->style == FS_FX_SPORE)
	{
		fs_art_fill_rect(art->renderer, cx - 11.0f, cy - 5.0f, 6.0f, 6.0f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx + 2.0f, cy - 8.0f, 7.0f, 7.0f, fx->lo_r, fx->lo_g, fx->lo_b, alpha);
		fs_art_fill_rect(art->renderer, cx - 3.0f, cy + 2.0f, 5.0f, 5.0f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx + 9.0f, cy + 1.0f, 4.0f, 4.0f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
	}
	else if (fx->style == FS_FX_SPARKS)
	{
		fs_art_fill_rect(art->renderer, cx - 12.0f, cy + 1.0f, 6.0f, 3.0f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx - 2.0f, cy - 6.0f, 4.0f, 7.0f, 255, 255, 255, alpha);
		fs_art_fill_rect(art->renderer, cx + 7.0f, cy - 2.0f, 7.0f, 3.0f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
	}
	else
	{
		/* AURA / MIST */
		fs_art_fill_rect(art->renderer, cx - floorf(w * 0.28f), cy - 5.0f, floorf(w * 0.56f), 4.0f, fx->hi_r, fx->hi_g, fx->hi_b, alpha);
		fs_art_fill_rect(art->renderer, cx - floorf(w * 0.18f), cy + 1.0f, floorf(w * 0.36f), 4.0f, fx->lo_r, fx->lo_g, fx->lo_b, alpha);
	}
}

static int count_pack_owned(const struct fs_faberlive_state *live, const struct fs_cosmetic_pack *pk)
{
	int i, owned = 0;
	if (!pk) return 0;
	for (i = 0; i < pk->item_count; i++)
	{
		const struct fs_pack_nameplate *it = fs_cosmetics_pack_np_get(pk->first_item + i);
		if (it && fs_faberlive_np_is_unlocked(live, it->id))
			owned++;
	}
	return owned;
}

static void draw_visor_swatch(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const struct fs_visor_style_desc *vs,
	unsigned char alpha)
{
	if (!art || !vs || w <= 4.0f || h <= 4.0f) return;
	fs_art_fill_rect(art->renderer, x, y, w, h, vs->lo_r, vs->lo_g, vs->lo_b, alpha);
	fs_art_fill_rect(art->renderer, x, y, w, floorf(h * 0.56f), vs->hi_r, vs->hi_g, vs->hi_b, alpha);
	fs_art_fill_rect(art->renderer, x + floorf(w * 0.10f), y + floorf(h * 0.22f),
		floorf(w * 0.42f), floorf(h * 0.18f), 255, 255, 255, (unsigned char)(alpha / 2));
}

struct custom_boxes
{
	SDL_FRect subtab[4], btn_save;
	float left_w, right_x, right_w, body_y, body_h;
	SDL_FRect em_slot_btn[3], swatch[FS_HALO_COLOR_COUNT];
	SDL_FRect bg_prev, bg_next, sec_tog;
	SDL_FRect np_disp_tog, np_corner_btn, ctry_prev, ctry_next, clan_in;
	SDL_FRect btn_unlock, btn_back_eq, btn_season_sync;
	SDL_FRect sp_btn[2], preset_btn[5];
	SDL_FRect armor_game_pill[FS_HUB_GAME_COUNT];
	SDL_FRect armor_slot_btn[12];
	SDL_FRect armor_save_btn;
	SDL_FRect filt[4], pack_tab[4], np_subfilt[4], season_cat[7], tier_filt[6], page_prev, page_next;
	float grid_x, grid_y, grid_w, grid_h;
};

static void compute_custom_boxes(const struct fs_live_layout *L, struct custom_boxes *C, int subtab)
{
	float s = L->s;
	int i;
	memset(C, 0, sizeof(*C));
	{
		float gap = floorf(7.0f * s);
		float save_w = floorf(184.0f * s);
		float sw = floorf((L->cw - save_w - gap * 4.0f) / 4.0f);
		for (i = 0; i < 4; i++)
			C->subtab[i] = (SDL_FRect){ L->cx + (float)i * (sw + gap), L->cy, sw, floorf(30.0f * s) };
		C->btn_save = (SDL_FRect){ L->cx + L->cw - save_w, L->cy, save_w, floorf(30.0f * s) };
	}

	C->body_y = L->cy + floorf(38.0f * s);
	C->body_h = L->ch - floorf(38.0f * s);
	C->left_w = floorf(L->cw * 0.34f);
	C->right_x = L->cx + C->left_w + floorf(12.0f * s);
	C->right_w = L->cw - C->left_w - floorf(12.0f * s);

	/* Left panel controls (y anchored below 72*s preview card + 4 summary lines) */
	{
		float lx = L->cx + floorf(12.0f * s), lw = C->left_w - floorf(24.0f * s);
		float py = C->body_y + floorf(162.0f * s);
		float cw = floorf((lw - floorf(8.0f * s)) / 3.0f);
		for (i = 0; i < 3; i++)
			C->em_slot_btn[i] = (SDL_FRect){ lx + (float)i * (cw + floorf(4.0f * s)), py, cw, floorf(26.0f * s) };

		/* 9x2 Halo color swatch grid */
		{
			float sy = py + floorf(34.0f * s);
			float sgap = floorf(4.0f * s);
			float sw_cell = floorf((lw - sgap * 8.0f) / 9.0f);
			float sh_cell = floorf(22.0f * s);
			for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
			{
				int col = i % 9, row = i / 9;
				C->swatch[i] = (SDL_FRect){
					lx + (float)col * (sw_cell + sgap),
					sy + (float)row * (sh_cell + sgap),
					sw_cell, sh_cell
				};
			}
		}

		/* Background & secondary controls near bottom of left panel */
		{
			float bgy = C->body_y + C->body_h - floorf(86.0f * s);
			C->bg_prev = (SDL_FRect){ lx, bgy, floorf(36.0f * s), floorf(28.0f * s) };
			C->bg_next = (SDL_FRect){ lx + lw - floorf(36.0f * s), bgy, floorf(36.0f * s), floorf(28.0f * s) };
			C->sec_tog = (SDL_FRect){ lx, bgy + floorf(36.0f * s), lw, floorf(28.0f * s) };

			/* Nameplate & Clan Tag subtab left controls */
			C->np_disp_tog     = (SDL_FRect){ lx, py, lw, floorf(30.0f * s) };
			C->np_corner_btn   = (SDL_FRect){ lx, py + floorf(38.0f * s), lw, floorf(30.0f * s) };
			C->ctry_prev       = (SDL_FRect){ lx, py + floorf(76.0f * s), floorf(36.0f * s), floorf(28.0f * s) };
			C->ctry_next       = (SDL_FRect){ lx + lw - floorf(36.0f * s), py + floorf(76.0f * s), floorf(36.0f * s), floorf(28.0f * s) };
			C->clan_in         = (SDL_FRect){ lx, py + floorf(130.0f * s), lw, floorf(32.0f * s) };
			C->btn_unlock      = (SDL_FRect){ lx, py + floorf(74.0f * s), lw, floorf(34.0f * s) };
			C->btn_back_eq     = (SDL_FRect){ lx, py + floorf(116.0f * s), lw, floorf(28.0f * s) };
			C->btn_season_sync = (SDL_FRect){ lx, C->body_y + C->body_h - floorf(40.0f * s), lw, floorf(28.0f * s) };
		}
	}

	/* Right panel filter/pagination + grid */
	{
		float rx = C->right_x + floorf(12.0f * s), rw = C->right_w - floorf(24.0f * s);
		float fy = C->body_y + floorf(10.0f * s);
		float pw = floorf(64.0f * s);
		float avail_l, fw, scw;
		C->page_next = (SDL_FRect){ rx + rw - pw, fy, pw, floorf(26.0f * s) };
		C->page_prev = (SDL_FRect){ C->page_next.x - floorf(52.0f * s) - pw, fy, pw, floorf(26.0f * s) };
		avail_l = (C->page_prev.x - floorf(8.0f * s)) - rx;

		fw = floorf((avail_l - floorf(4.0f * s) * 3.0f) / 4.0f);
		if (fw > floorf(92.0f * s)) fw = floorf(92.0f * s);
		for (i = 0; i < 4; i++)
			C->filt[i] = (SDL_FRect){ rx + (float)i * (fw + floorf(4.0f * s)), fy, fw, floorf(26.0f * s) };

		{
			float ptw = floorf((avail_l - floorf(6.0f * s) * 3.0f) / 4.0f);
			if (ptw > floorf(142.0f * s)) ptw = floorf(142.0f * s);
			for (i = 0; i < 4; i++)
				C->pack_tab[i] = (SDL_FRect){ rx + (float)i * (ptw + floorf(6.0f * s)), fy, ptw, floorf(26.0f * s) };
			for (i = 0; i < 4; i++)
				C->np_subfilt[i] = (SDL_FRect){ rx + (float)i * (floorf(90.0f * s) + floorf(5.0f * s)), fy + floorf(32.0f * s), floorf(90.0f * s), floorf(23.0f * s) };
		}
		scw = floorf((avail_l - floorf(4.0f * s) * 4.0f) / 5.0f);
		if (scw > floorf(98.0f * s)) scw = floorf(98.0f * s);
		for (i = 0; i < 5; i++)
			C->season_cat[i] = (SDL_FRect){ rx + (float)i * (scw + floorf(4.0f * s)), fy, scw, floorf(26.0f * s) };
		{
			float scw2 = floorf(96.0f * s);
			C->season_cat[5] = (SDL_FRect){ rx, fy + floorf(30.0f * s), scw2, floorf(24.0f * s) };
			C->season_cat[6] = (SDL_FRect){ rx + scw2 + floorf(5.0f * s), fy + floorf(30.0f * s), scw2, floorf(24.0f * s) };
		}
		{
			float tfw = floorf(58.0f * s);
			for (i = 0; i < 6; i++)
				C->tier_filt[i] = (SDL_FRect){ rx + (float)i * (tfw + floorf(4.0f * s)), fy + floorf(58.0f * s), tfw, floorf(23.0f * s) };
		}

		C->grid_x = rx;
		C->grid_y = (subtab == 2) ? (C->body_y + floorf(94.0f * s)) : ((subtab == 1) ? (C->body_y + floorf(70.0f * s)) : (C->body_y + floorf(44.0f * s)));
		C->grid_w = rw;
		C->grid_h = (subtab == 2) ? (C->body_h - floorf(104.0f * s)) : ((subtab == 1) ? (C->body_h - floorf(80.0f * s)) : (C->body_h - floorf(56.0f * s)));

		/* Biped & Armor subtab right-panel geometry */
		{
			float sg = floorf(10.0f * s);
			float sw2 = floorf((rw - sg) / 2.0f);
			float gp_gap = floorf(6.0f * s);
			float gp_w = floorf((rw - gp_gap * (float)(FS_HUB_GAME_COUNT - 1)) / (float)FS_HUB_GAME_COUNT);
			float sp_y = C->body_y + floorf(66.0f * s);
			float pr_y = C->body_y + floorf(158.0f * s);
			float pg = floorf(8.0f * s);
			float pw3 = floorf((rw - pg * 2.0f) / 3.0f);
			float ph = floorf(33.0f * s);
			float sl_y = C->body_y + floorf(74.0f * s);
			float sl_w = floorf((rw - sg) / 2.0f);
			float sl_h = floorf(34.0f * s);
			float sl_gap = floorf(7.0f * s);
			for (i = 0; i < FS_HUB_GAME_COUNT; i++)
				C->armor_game_pill[i] = (SDL_FRect){ rx + (float)i * (gp_w + gp_gap), C->body_y + floorf(10.0f * s), gp_w, floorf(26.0f * s) };
			C->sp_btn[0] = (SDL_FRect){ rx, sp_y, sw2, floorf(64.0f * s) };
			C->sp_btn[1] = (SDL_FRect){ rx + sw2 + sg, sp_y, sw2, floorf(64.0f * s) };
			for (i = 0; i < 5; i++)
			{
				int row = i / 3;
				int col = i % 3;
				C->preset_btn[i] = (SDL_FRect){
					rx + (float)col * (pw3 + pg),
					pr_y + (float)row * (ph + pg),
					pw3, ph
				};
			}
			for (i = 0; i < 12; i++)
			{
				int row = i / 2;
				int col = i % 2;
				C->armor_slot_btn[i] = (SDL_FRect){
					rx + (float)col * (sl_w + sg),
					sl_y + (float)row * (sl_h + sl_gap),
					sl_w, sl_h
				};
			}
			C->armor_save_btn = (SDL_FRect){ rx + rw - floorf(220.0f * s), C->body_y + C->body_h - floorf(46.0f * s), floorf(220.0f * s), floorf(34.0f * s) };
		}
	}
}

/* Proportional chat room pills. */

static void render_color_swatches(
	struct fs_art_ctx *art,
	const struct custom_boxes *C,
	int selected_color,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	int i;
	for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
	{
		unsigned char cr, cg, cb;
		int sel = (i == selected_color);
		int hov = lu_pt_in_rc(mx, my, &C->swatch[i]);
		fs_cosmetics_color_rgb(i, &cr, &cg, &cb);
		fs_art_draw_rounded_box(art, C->swatch[i].x, C->swatch[i].y, C->swatch[i].w, C->swatch[i].h, 4.0f, cr, cg, cb, 255);
		fs_art_draw_rounded_outline(art, C->swatch[i].x, C->swatch[i].y, C->swatch[i].w, C->swatch[i].h, 4.0f,
			sel ? 255 : (hov ? T->sec_r : T->border_r),
			sel ? 255 : (hov ? T->sec_g : T->border_g),
			sel ? 255 : (hov ? T->sec_b : T->border_b),
			sel ? 255 : 190);
	}
}

static void draw_biped_preview_2d(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float s,
	int is_elite, int pri_idx, int sec_idx, int vis_idx,
	const struct fs_theme_palette *T)
{
	unsigned char pr, pg, pb, sr, sg, sb, vr, vg, vb;
	unsigned char dr, dg, db;
	float cx = x + floorf(w * 0.5f);
	float u = floorf(h * 0.01f);
	float ped_w, ped_h, ped_y;
	if (u < 0.7f * s) u = 0.7f * s;

	fs_cosmetics_color_rgb(pri_idx, &pr, &pg, &pb);
	fs_cosmetics_color_rgb(sec_idx, &sr, &sg, &sb);
	fs_cosmetics_color_rgb(vis_idx, &vr, &vg, &vb);
	dr = (unsigned char)(pr / 2 + 12);
	dg = (unsigned char)(pg / 2 + 16);
	db = (unsigned char)(pb / 2 + 22);

	fs_art_draw_glass_panel(art, x, y, w, h, 9.0f * s,
		T->chrome_r, T->chrome_g, T->chrome_b, 240, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_rounded_vgrad(art, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, 8.0f * s, T->bg_r, T->bg_g, T->bg_b, 20, T->bg_r, T->bg_g, T->bg_b, 150);

	/* Holographic pedestal */
	ped_w = w * 0.64f;
	ped_h = floorf(12.0f * s);
	ped_y = y + h - floorf(20.0f * s);
	fs_art_draw_rounded_box(art, cx - ped_w * 0.5f, ped_y, ped_w, ped_h, ped_h * 0.5f,
		T->pri_r, T->pri_g, T->pri_b, 48);
	fs_art_draw_rounded_outline(art, cx - ped_w * 0.5f, ped_y, ped_w, ped_h, ped_h * 0.5f,
		T->pri_r, T->pri_g, T->pri_b, 185);

	if (!is_elite)
	{
		/* Stylized Spartan-II Mk.V silhouette */
		float head_y = y + h * 0.14f;
		float leg_b = ped_y + floorf(4.0f * s);
		float torso_y = head_y + 22.0f * u;
		/* Legs + greaves */
		fs_art_draw_rounded_box(art, cx - 14.0f * u, torso_y + 24.0f * u, 11.0f * u, leg_b - (torso_y + 24.0f * u), 3.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx + 3.0f * u, torso_y + 24.0f * u, 11.0f * u, leg_b - (torso_y + 24.0f * u), 3.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx - 14.5f * u, leg_b - 10.0f * u, 12.0f * u, 10.0f * u, 3.0f * s, dr, dg, db, 255);
		fs_art_draw_rounded_box(art, cx + 2.5f * u, leg_b - 10.0f * u, 12.0f * u, 10.0f * u, 3.0f * s, dr, dg, db, 255);
		/* Arms & forearms */
		fs_art_draw_rounded_box(art, cx - 28.0f * u, torso_y + 4.0f * u, 9.0f * u, 28.0f * u, 3.5f * s, sr, sg, sb, 255);
		fs_art_draw_rounded_box(art, cx + 19.0f * u, torso_y + 4.0f * u, 9.0f * u, 28.0f * u, 3.5f * s, sr, sg, sb, 255);
		/* Pauldrons */
		fs_art_draw_rounded_box(art, cx - 29.0f * u, torso_y - 2.0f * u, 13.0f * u, 14.0f * u, 5.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx + 16.0f * u, torso_y - 2.0f * u, 13.0f * u, 14.0f * u, 5.0f * s, pr, pg, pb, 255);
		/* Chest plate & belt */
		fs_art_draw_rounded_box(art, cx - 17.0f * u, torso_y, 34.0f * u, 28.0f * u, 5.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx - 12.0f * u, torso_y + 4.0f * u, 24.0f * u, 13.0f * u, 3.0f * s, sr, sg, sb, 220);
		fs_art_draw_rounded_box(art, cx - 14.0f * u, torso_y + 22.0f * u, 28.0f * u, 6.0f * u, 2.0f * s, dr, dg, db, 255);
		/* Helmet + Visor */
		fs_art_draw_rounded_box(art, cx - 10.5f * u, head_y, 21.0f * u, 20.0f * u, 6.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx - 5.0f * u, head_y - 2.0f * u, 10.0f * u, 5.0f * u, 2.0f * s, sr, sg, sb, 240);
		fs_art_draw_rounded_box(art, cx - 8.0f * u, head_y + 6.0f * u, 16.0f * u, 7.5f * u, 3.0f * s, vr, vg, vb, 255);
		fs_art_draw_rounded_outline(art, cx - 8.0f * u, head_y + 6.0f * u, 16.0f * u, 7.5f * u, 3.0f * s, 255, 255, 255, 135);
	}
	else
	{
		/* Stylized Sangheili Elite silhouette */
		float head_y = y + h * 0.12f;
		float leg_b = ped_y + floorf(4.0f * s);
		float torso_y = head_y + 22.0f * u;
		/* Digitigrade legs */
		fs_art_draw_rounded_box(art, cx - 15.0f * u, torso_y + 25.0f * u, 10.0f * u, (leg_b - (torso_y + 25.0f * u)) * 0.58f, 3.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx + 5.0f * u, torso_y + 25.0f * u, 10.0f * u, (leg_b - (torso_y + 25.0f * u)) * 0.58f, 3.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx - 13.0f * u, torso_y + 40.0f * u, 8.5f * u, leg_b - (torso_y + 40.0f * u), 3.0f * s, dr, dg, db, 255);
		fs_art_draw_rounded_box(art, cx + 4.5f * u, torso_y + 40.0f * u, 8.5f * u, leg_b - (torso_y + 40.0f * u), 3.0f * s, dr, dg, db, 255);
		/* Arms */
		fs_art_draw_rounded_box(art, cx - 27.0f * u, torso_y + 4.0f * u, 8.0f * u, 28.0f * u, 3.0f * s, sr, sg, sb, 255);
		fs_art_draw_rounded_box(art, cx + 19.0f * u, torso_y + 4.0f * u, 8.0f * u, 28.0f * u, 3.0f * s, sr, sg, sb, 255);
		/* Swept Elite Pauldrons */
		fs_art_draw_rounded_box(art, cx - 29.0f * u, torso_y - 4.0f * u, 13.0f * u, 15.0f * u, 6.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx + 16.0f * u, torso_y - 4.0f * u, 13.0f * u, 15.0f * u, 6.0f * s, pr, pg, pb, 255);
		/* Tapered Covenant harness */
		fs_art_draw_rounded_box(art, cx - 16.0f * u, torso_y, 32.0f * u, 27.0f * u, 7.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx - 9.0f * u, torso_y + 5.0f * u, 18.0f * u, 14.0f * u, 4.0f * s, sr, sg, sb, 230);
		/* Elongated crested helmet + visor eyes */
		fs_art_draw_rounded_box(art, cx - 9.5f * u, head_y - 4.0f * u, 19.0f * u, 24.0f * u, 8.0f * s, pr, pg, pb, 255);
		fs_art_draw_rounded_box(art, cx - 4.0f * u, head_y - 7.0f * u, 8.0f * u, 10.0f * u, 3.5f * s, sr, sg, sb, 250);
		fs_art_draw_rounded_box(art, cx - 7.0f * u, head_y + 7.0f * u, 5.5f * u, 4.5f * u, 2.0f * s, vr, vg, vb, 255);
		fs_art_draw_rounded_box(art, cx + 1.5f * u, head_y + 7.0f * u, 5.5f * u, 4.5f * u, 2.0f * s, vr, vg, vb, 255);
	}

	fs_art_draw_pill(art, x + 8.0f * s, y + 8.0f * s, w - 16.0f * s, 20.0f * s, "NO MAPS FOUND (2D)",
		T->chrome_r, T->chrome_g, T->chrome_b, 215, T->pri_r, T->pri_g, T->pri_b, 175, T->sec_r, T->sec_g, T->sec_b, 1, lu_px(8.5f, s));
}

void fs_live_ui_render_customize(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	struct custom_boxes C;
	float s = L->s;
	const struct fs_faberce_cosmetics *c = &live->cosmetics;
	static const char *const k_tabs[4] = { "1. EMBLEMS", "2. NAMEPLATES", "3. SEASONS", "4. BIPED & ARMOR" };
	char line[256];
	int i;
	int subtab = (ui->custom_subtab >= 0 && ui->custom_subtab < 4) ? ui->custom_subtab : 0;
	int disp_np = ((subtab == 1 || (subtab == 2 && ui->season_cat_tab < 2)) && ui->np_preview_id >= 0) ? ui->np_preview_id : c->nameplate;
	int disp_fg = ((subtab == 0 || (subtab == 2 && ui->season_cat_tab == 2)) && ui->fg_preview_id >= 0) ? ui->fg_preview_id : c->fg;
	int disp_vs = (subtab == 2 && ui->season_cat_tab == 3 && ui->visor_preview_id >= 0) ? ui->visor_preview_id : c->visor_style;
	int disp_fx = (subtab == 2 && ui->season_cat_tab == 4 && ui->fx_preview_id >= 0) ? ui->fx_preview_id : c->armor_fx;
	int disp_ws = (subtab == 2 && ui->season_cat_tab == 5 && ui->wskin_preview_id >= 0) ? ui->wskin_preview_id : c->weapon_skin;
	int disp_as = (subtab == 2 && ui->season_cat_tab == 6 && ui->askin_preview_id >= 0) ? ui->askin_preview_id : c->armor_skin;
	const struct fs_pack_nameplate *disp_pack = fs_cosmetics_find_pack_np(disp_np);
	const struct fs_visor_style_desc *disp_visor = fs_cosmetics_visor_get(disp_vs);
	const struct fs_armor_fx_desc *disp_armor_fx = fs_cosmetics_armor_fx_get(disp_fx);
	const struct fs_skin_desc *disp_wskin = fs_cosmetics_weapon_skin_get(disp_ws);
	const struct fs_skin_desc *disp_askin = fs_cosmetics_armor_skin_get(disp_as);
	int disp_locked = !fs_faberlive_np_is_unlocked(live, disp_np);
	int disp_fg_locked = !fs_faberlive_emblem_fg_is_unlocked(live, disp_fg);
	int disp_vs_locked = !fs_faberlive_visor_is_unlocked(live, disp_vs);
	int disp_fx_locked = !fs_faberlive_armor_fx_is_unlocked(live, disp_fx);
	int disp_ws_locked = !fs_faberlive_weapon_skin_is_unlocked(live, disp_ws);
	int disp_as_locked = !fs_faberlive_armor_skin_is_unlocked(live, disp_as);
	int any_locked_preview = (subtab == 0) ? disp_fg_locked : (subtab == 1 ? disp_locked : (subtab == 2 ? (disp_locked || disp_fg_locked || disp_vs_locked || disp_fx_locked || disp_ws_locked || disp_as_locked) : 0));

	compute_custom_boxes(L, &C, subtab);

	for (i = 0; i < 4; i++)
	{
		fs_art_pill_button(art, C.subtab[i].x, C.subtab[i].y, C.subtab[i].w, C.subtab[i].h,
			k_tabs[i], lu_pt_in_rc(mx, my, &C.subtab[i]), subtab == i,
			T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
	}
	fs_art_button(art, C.btn_save.x, C.btn_save.y, C.btn_save.w, C.btn_save.h,
		c->dirty_local ? "SAVE & SYNC*" : "SAVE & SYNC",
		lu_pt_in_rc(mx, my, &C.btn_save), 1,
		c->dirty_local ? 245 : 34, c->dirty_local ? 166 : 197, c->dirty_local ? 35 : 94, lu_px(11.0f, s));

	/* Left Live Player Preview + Active Controls */
	fs_art_draw_glass_panel(art, L->cx, C.body_y, C.left_w, C.body_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, T->border_r, T->border_g, T->border_b, 195, 0);
	{
		float px = L->cx + floorf(12.0f * s), py = C.body_y + floorf(12.0f * s), pw = C.left_w - floorf(24.0f * s);
		float ph = floorf(72.0f * s);
		float ems = floorf(56.0f * s);
		char disp_tag[64];

		fs_art_draw_glass_panel(art, px, py, pw, ph, 10.0f * s, T->surf_r, T->surf_g, T->surf_b, 245,
			any_locked_preview ? 245 : disp_visor->hi_r,
			any_locked_preview ? 166 : disp_visor->hi_g,
			any_locked_preview ? 35 : disp_visor->hi_b, 205, 1);
		if (cos_ctx)
			fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, disp_np, px + 1.5f, py + 1.5f, pw - 3.0f, ph - 3.0f, 8.5f * s, 0, any_locked_preview ? 210 : 250);
		fs_art_draw_rounded_box(art, px + 1.5f, py + 1.5f, pw - 3.0f, ph - 3.0f, 8.5f * s, 6, 12, 24, 58);
		if (disp_visor)
		{
			fs_art_fill_rect(art->renderer, px + 8.5f * s, py + ph - 5.0f, pw - 17.0f * s, 3.0f,
				disp_visor->lo_r, disp_visor->lo_g, disp_visor->lo_b, 235);
			fs_art_fill_rect(art->renderer, px + 8.5f * s, py + ph - 5.0f, floorf((pw - 17.0f * s) * 0.62f), 3.0f,
				disp_visor->hi_r, disp_visor->hi_g, disp_visor->hi_b, 245);
		}
		if (cos_ctx)
		{
			fs_cosmetics_draw_emblem(cos_ctx, disp_fg, c->bg, c->secondary_layer,
				c->primary_color, c->secondary_color, c->background_color,
				px + 8.0f * s, py + (ph - ems) * 0.5f, ems, 255);
		}
		if (c->clan_tag[0])
			snprintf(disp_tag, sizeof(disp_tag), "[%s] %s", c->clan_tag, live->gamertag);
		else
			snprintf(disp_tag, sizeof(disp_tag), "%s", live->gamertag);
		fs_art_draw_text(art, FS_FONT_BOLD, disp_tag, px + ems + 18.0f * s, py + 14.0f * s, lu_px(17.0f, s), 255, 255, 255, 255, pw - ems - 26.0f * s);
		{
			const char *sub_note = "FABERONLINE PROFILE  |  LIVE PREVIEW";
			if (ui->overlay_active)
				sub_note = ui->overlay_is_external
					? "FABERONLINE PROFILE  |  OVERLAY ONLY"
					: "LIVE SYNCED VIA FABERONLINE";
			fs_art_draw_text(art, FS_FONT_REGULAR,
				any_locked_preview ? ((disp_pack || disp_fg_locked || disp_vs_locked || disp_fx_locked || disp_ws_locked || disp_as_locked) ? "SEASONAL PREVIEW  |  LOCKED" : "PROGRESSION PREVIEW  |  LOCKED") : sub_note,
				px + ems + 18.0f * s, py + 39.0f * s, lu_px(10.5f, s),
				any_locked_preview ? 56 : 166, any_locked_preview ? 189 : 234, any_locked_preview ? 248 : 255, 255, pw - ems - 26.0f * s);
		}

		snprintf(line, sizeof(line), "%s  |  BG: %s", fs_cosmetics_fg_name(disp_fg), fs_cosmetics_bg_name(c->bg));
		fs_art_draw_text(art, FS_FONT_BOLD, line, px, py + ph + floorf(6.0f * s), lu_px(12.0f, s),
			disp_fg_locked ? 245 : T->txt_r, disp_fg_locked ? 166 : T->txt_g, disp_fg_locked ? 35 : T->txt_b, 255, pw);
		if (disp_pack)
			snprintf(line, sizeof(line), "NP: %s (%s - %d cR)", fs_cosmetics_nameplate_name(disp_np), disp_pack->category, disp_pack->cost_cr);
		else
			snprintf(line, sizeof(line), "NP: %s", fs_cosmetics_nameplate_name(disp_np));
		fs_art_draw_text(art, FS_FONT_REGULAR, line, px, py + ph + floorf(23.0f * s), lu_px(11.0f, s),
			disp_locked ? 245 : T->mut_r, disp_locked ? 166 : T->mut_g, disp_locked ? 35 : T->mut_b, 255, pw);
		if (disp_visor || disp_armor_fx)
		{
			float vy = py + ph + floorf(41.0f * s);
			float half_w = floorf(pw * 0.49f);
			if (disp_visor)
			{
				draw_visor_swatch(art, px, vy + floorf(2.0f * s), floorf(14.0f * s), floorf(9.0f * s), disp_visor, 255);
				snprintf(line, sizeof(line), "Visor: %s", disp_visor->name);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, px + floorf(18.0f * s), vy, lu_px(9.5f, s),
					disp_vs_locked ? 245 : disp_visor->hi_r, disp_vs_locked ? 166 : disp_visor->hi_g, disp_vs_locked ? 35 : disp_visor->hi_b,
					255, half_w - floorf(20.0f * s));
			}
			if (disp_armor_fx)
			{
				float fx_x = px + floorf(pw * 0.51f);
				fs_art_fill_rect(art->renderer, fx_x, vy + floorf(2.0f * s), floorf(10.0f * s), floorf(10.0f * s),
					disp_armor_fx->hi_r, disp_armor_fx->hi_g, disp_armor_fx->hi_b, 255);
				snprintf(line, sizeof(line), "FX: %s", disp_armor_fx->name);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, fx_x + floorf(14.0f * s), vy, lu_px(9.5f, s),
					disp_fx_locked ? 245 : disp_armor_fx->hi_r, disp_fx_locked ? 166 : disp_armor_fx->hi_g, disp_fx_locked ? 35 : disp_armor_fx->hi_b,
					255, pw - floorf(pw * 0.51f) - floorf(16.0f * s));
			}
		}
		if (disp_wskin || disp_askin)
		{
			float wy = py + ph + floorf(57.0f * s);
			float half_w = floorf(pw * 0.49f);
			if (disp_wskin)
			{
				draw_skin_swatch(art, px, wy + floorf(2.0f * s), floorf(14.0f * s), floorf(9.0f * s), disp_wskin, 255);
				snprintf(line, sizeof(line), "Wpn: %s", disp_wskin->name);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, px + floorf(18.0f * s), wy, lu_px(9.5f, s),
					disp_ws_locked ? 245 : disp_wskin->hi_r, disp_ws_locked ? 166 : disp_wskin->hi_g, disp_ws_locked ? 35 : disp_wskin->hi_b,
					255, half_w - floorf(20.0f * s));
			}
			if (disp_askin)
			{
				float ax = px + floorf(pw * 0.51f);
				draw_skin_swatch(art, ax, wy + floorf(2.0f * s), floorf(14.0f * s), floorf(9.0f * s), disp_askin, 255);
				snprintf(line, sizeof(line), "Arm: %s", disp_askin->name);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, ax + floorf(18.0f * s), wy, lu_px(9.5f, s),
					disp_as_locked ? 245 : disp_askin->hi_r, disp_as_locked ? 166 : disp_askin->hi_g, disp_as_locked ? 35 : disp_askin->hi_b,
					255, pw - floorf(pw * 0.51f) - floorf(20.0f * s));
			}
		}

		if (subtab == 0)
		{
			if (disp_fg_locked)
			{
				int em_cost = fs_cosmetics_s2_emblem_cost(disp_fg);
				int em_tier = fs_cosmetics_s2_emblem_tier(disp_fg);
				int afford = (live->seasons.credits_balance >= em_cost);
				float ly = C.np_disp_tog.y;
				fs_art_draw_glass_panel(art, px, ly, pw, floorf(66.0f * s), 9.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 240, 245, 166, 35, 185, 0);
				snprintf(line, sizeof(line), "LOCKED  |  SEASON 2 EMBLEM (T%d)", em_tier);
				fs_art_draw_text(art, FS_FONT_BOLD, line, px + 10.0f * s, ly + 10.0f * s, lu_px(11.0f, s), 245, 166, 35, 255, pw - 20.0f * s);
				snprintf(line, sizeof(line), "Cost: %d cR   |   Wallet: %d cR", em_cost, live->seasons.credits_balance);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, px + 10.0f * s, ly + 32.0f * s, lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
				snprintf(line, sizeof(line), afford ? "UNLOCK FOR %d cR" : "NEED %d MORE cR",
					afford ? em_cost : (em_cost - live->seasons.credits_balance));
				fs_art_button(art, C.btn_unlock.x, C.btn_unlock.y, C.btn_unlock.w, C.btn_unlock.h,
					live->seasons.busy ? "UNLOCKING..." : line,
					lu_pt_in_rc(mx, my, &C.btn_unlock), afford,
					afford ? 34 : 100, afford ? 197 : 116, afford ? 94 : 139, lu_px(11.5f, s));
				fs_art_pill_button(art, C.btn_back_eq.x, C.btn_back_eq.y, C.btn_back_eq.w, C.btn_back_eq.h,
					"BACK TO EQUIPPED", lu_pt_in_rc(mx, my, &C.btn_back_eq), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
				fs_art_draw_text(art, FS_FONT_REGULAR, live->seasons.status_msg,
					px, C.btn_back_eq.y + floorf(38.0f * s), lu_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
			}
			else
			{
				static const char *const k_cslot[3] = { "PRIMARY", "SECOND", "BG COL" };
				int active_col = (ui->emblem_color_slot == 0) ? c->primary_color
					: (ui->emblem_color_slot == 1 ? c->secondary_color : c->background_color);
				for (i = 0; i < 3; i++)
				{
					fs_art_pill_button(art, C.em_slot_btn[i].x, C.em_slot_btn[i].y, C.em_slot_btn[i].w, C.em_slot_btn[i].h,
						k_cslot[i], lu_pt_in_rc(mx, my, &C.em_slot_btn[i]), ui->emblem_color_slot == i, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
				}
				render_color_swatches(art, &C, active_col, mx, my);
			}

			/* Background & Secondary Detail */
			fs_art_button(art, C.bg_prev.x, C.bg_prev.y, C.bg_prev.w, C.bg_prev.h, "<",
				lu_pt_in_rc(mx, my, &C.bg_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));
			snprintf(line, sizeof(line), "BG: %s (%d/%d)", fs_cosmetics_bg_name(c->bg), c->bg + 1, FS_EMBLEM_BG_COUNT);
			fs_art_draw_glass_panel(art, C.bg_prev.x + C.bg_prev.w + 6.0f * s, C.bg_prev.y,
				pw - (C.bg_prev.w + 6.0f * s) * 2.0f, C.bg_prev.h, 7.0f * s, T->surf_r, T->surf_g, T->surf_b, 240, T->border_r, T->border_g, T->border_b, 180, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, line, C.bg_prev.x + C.bg_prev.w + 14.0f * s, C.bg_prev.y + 6.0f * s,
				lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - (C.bg_prev.w + 12.0f * s) * 2.0f);
			fs_art_button(art, C.bg_next.x, C.bg_next.y, C.bg_next.w, C.bg_next.h, ">",
				lu_pt_in_rc(mx, my, &C.bg_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));

			fs_art_pill_button(art, C.sec_tog.x, C.sec_tog.y, C.sec_tog.w, C.sec_tog.h,
				c->secondary_layer ? "DETAIL LAYER: ON" : "DETAIL LAYER: OFF",
				lu_pt_in_rc(mx, my, &C.sec_tog), c->secondary_layer, 34, 197, 94, lu_px(11.0f, s));
			{
				int b_idx, bg_unl = 0;
				char next_req[64] = "";
				for (b_idx = 0; b_idx < FS_EMBLEM_BG_COUNT; b_idx++)
				{
					if (fs_faberlive_emblem_bg_unlocked(live, b_idx, NULL, 0))
						bg_unl++;
					else if (!next_req[0])
						fs_faberlive_emblem_bg_unlocked(live, b_idx, next_req, sizeof(next_req));
				}
				if (next_req[0])
					snprintf(line, sizeof(line), "BGs: %d/16  |  Next: %s", bg_unl, next_req);
				else
					snprintf(line, sizeof(line), "BGs: 16/16 UNLOCKED");
				fs_art_draw_text(art, FS_FONT_REGULAR, line, px, C.sec_tog.y + C.sec_tog.h + floorf(8.0f * s),
					lu_px(10.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
			}
		}
		else if (subtab == 1)
		{
			if (disp_locked && disp_pack)
			{
				const struct fs_cosmetic_pack *dpk = fs_cosmetics_pack_get(disp_pack->pack_idx);
				int snum = dpk ? dpk->season_num : 1;
				float ly = C.np_disp_tog.y;
				int afford = (live->seasons.credits_balance >= disp_pack->cost_cr);
				fs_art_draw_glass_panel(art, px, ly, pw, floorf(66.0f * s), 9.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 240, 245, 166, 35, 185, 0);
				snprintf(line, sizeof(line), "LOCKED  |  SEASON %d (%s T%d)", snum, disp_pack->category, disp_pack->tier);
				fs_art_draw_text(art, FS_FONT_BOLD, line, px + 10.0f * s, ly + 10.0f * s, lu_px(11.0f, s), 245, 166, 35, 255, pw - 20.0f * s);
				snprintf(line, sizeof(line), "Cost: %d cR   |   Wallet: %d cR", disp_pack->cost_cr, live->seasons.credits_balance);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, px + 10.0f * s, ly + 32.0f * s, lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);

				snprintf(line, sizeof(line), afford ? "UNLOCK FOR %d cR" : "NEED %d MORE cR",
					afford ? disp_pack->cost_cr : (disp_pack->cost_cr - live->seasons.credits_balance));
				fs_art_button(art, C.btn_unlock.x, C.btn_unlock.y, C.btn_unlock.w, C.btn_unlock.h,
					live->seasons.busy ? "UNLOCKING..." : line,
					lu_pt_in_rc(mx, my, &C.btn_unlock), afford,
					afford ? 34 : 100, afford ? 197 : 116, afford ? 94 : 139, lu_px(11.5f, s));
				fs_art_pill_button(art, C.btn_back_eq.x, C.btn_back_eq.y, C.btn_back_eq.w, C.btn_back_eq.h,
					"BACK TO EQUIPPED", lu_pt_in_rc(mx, my, &C.btn_back_eq), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
				fs_art_draw_text(art, FS_FONT_REGULAR, live->seasons.status_msg,
					px, C.btn_back_eq.y + floorf(38.0f * s), lu_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
			}
			else if (disp_locked)
			{
				float ly = C.np_disp_tog.y;
				char req[64] = "";
				int cur = 0, tgt = 1;
				float pct = 0.0f;
				fs_faberlive_base_np_unlocked(live, disp_np, req, sizeof(req), &cur, &tgt);
				if (tgt > 0) pct = (float)cur / (float)tgt;
				if (pct < 0.0f) pct = 0.0f;
				if (pct > 1.0f) pct = 1.0f;
				fs_art_draw_glass_panel(art, px, ly, pw, floorf(66.0f * s), 9.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 240, 245, 166, 35, 185, 0);
				fs_art_draw_text(art, FS_FONT_BOLD, "LOCKED  |  PROGRESSION UNLOCK",
					px + 10.0f * s, ly + 10.0f * s, lu_px(11.0f, s), 245, 166, 35, 255, pw - 20.0f * s);
				snprintf(line, sizeof(line), "%s   (%d / %d)", req, cur, tgt);
				fs_art_draw_text(art, FS_FONT_REGULAR, line,
					px + 10.0f * s, ly + 31.0f * s, lu_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
				fs_art_fill_rect(art->renderer, px + 10.0f * s, ly + 52.0f * s, pw - 20.0f * s, floorf(5.0f * s), 18, 28, 48, 220);
				if (pct > 0.0f)
					fs_art_fill_rect(art->renderer, px + 10.0f * s, ly + 52.0f * s, (pw - 20.0f * s) * pct, floorf(5.0f * s), 245, 166, 35, 240);
				fs_art_pill_button(art, C.btn_back_eq.x, C.btn_back_eq.y, C.btn_back_eq.w, C.btn_back_eq.h,
					"BACK TO EQUIPPED", lu_pt_in_rc(mx, my, &C.btn_back_eq), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
			}
			else
			{
				snprintf(line, sizeof(line), "HUD NAMEPLATE DISPLAY: %s", c->nameplate_enabled ? "ON" : "OFF");
				fs_art_pill_button(art, C.np_disp_tog.x, C.np_disp_tog.y, C.np_disp_tog.w, C.np_disp_tog.h,
					line, lu_pt_in_rc(mx, my, &C.np_disp_tog), c->nameplate_enabled, 34, 197, 94, lu_px(11.0f, s));
				snprintf(line, sizeof(line), "HUD CORNER: %s", fs_cosmetics_corner_name(c->nameplate_corner));
				fs_art_pill_button(art, C.np_corner_btn.x, C.np_corner_btn.y, C.np_corner_btn.w, C.np_corner_btn.h,
					line, lu_pt_in_rc(mx, my, &C.np_corner_btn), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.0f, s));

				fs_art_button(art, C.ctry_prev.x, C.ctry_prev.y, C.ctry_prev.w, C.ctry_prev.h, "<",
					lu_pt_in_rc(mx, my, &C.ctry_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));
				snprintf(line, sizeof(line), "Flag: %s", fs_cosmetics_country_name(c->country_idx));
				fs_art_draw_glass_panel(art, C.ctry_prev.x + C.ctry_prev.w + 6.0f * s, C.ctry_prev.y,
					pw - (C.ctry_prev.w + 6.0f * s) * 2.0f, C.ctry_prev.h, 7.0f * s, T->surf_r, T->surf_g, T->surf_b, 240, T->border_r, T->border_g, T->border_b, 180, 0);
				fs_art_draw_text(art, FS_FONT_BOLD, line, C.ctry_prev.x + C.ctry_prev.w + 14.0f * s, C.ctry_prev.y + 6.0f * s,
					lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - (C.ctry_prev.w + 12.0f * s) * 2.0f);
				fs_art_button(art, C.ctry_next.x, C.ctry_next.y, C.ctry_next.w, C.ctry_next.h, ">",
					lu_pt_in_rc(mx, my, &C.ctry_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));

				fs_art_draw_text(art, FS_FONT_BOLD, "CLAN TAG (MAX 4 CHARS, CLICK TO EDIT):",
					px, C.clan_in.y - floorf(17.0f * s), lu_px(10.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, pw);
				fs_art_draw_glass_panel(art, C.clan_in.x, C.clan_in.y, C.clan_in.w, C.clan_in.h, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 245,
					ui->editing_clan ? 245 : T->border_r, ui->editing_clan ? 166 : T->border_g, ui->editing_clan ? 35 : T->border_b, 220, ui->editing_clan);
				{
					const char *show = ui->editing_clan
						? (ui->clan_input[0] ? ui->clan_input : "Type 1-4 chars + Enter...")
						: (c->clan_tag[0] ? c->clan_tag : "(None - click to set clan tag)");
					fs_art_draw_text(art, FS_FONT_BOLD, show, C.clan_in.x + 12.0f * s, C.clan_in.y + 8.0f * s,
						lu_px(12.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, C.clan_in.w - 24.0f * s);
				}
			}

			fs_art_draw_text(art, FS_FONT_REGULAR,
				"Pick Spartan or Sangheili Elite in 4. BIPED & ARMOR — syncs to FaberCE & OpenForge.",
				px, C.body_y + C.body_h - floorf(42.0f * s), lu_px(9.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, pw);
			fs_art_draw_text(art, FS_FONT_REGULAR,
				"GLOBAL — Nameplates & Emblems sync across CE, H2, H3, ODST & Reach.",
				px, C.body_y + C.body_h - floorf(24.0f * s), lu_px(9.5f, s), 74, 222, 128, 255, pw);
		}
		else if (subtab == 3)
		{
			static const char *const k_aslot[3] = { "PRIMARY", "SECONDARY", "VISOR" };
			int active_acol = (ui->armor_color_slot == 0) ? c->armor_primary
				: (ui->armor_color_slot == 1 ? c->armor_secondary : c->armor_visor);
			for (i = 0; i < 3; i++)
			{
				fs_art_pill_button(art, C.em_slot_btn[i].x, C.em_slot_btn[i].y, C.em_slot_btn[i].w, C.em_slot_btn[i].h,
					k_aslot[i], lu_pt_in_rc(mx, my, &C.em_slot_btn[i]), ui->armor_color_slot == i, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
			}
			render_color_swatches(art, &C, active_acol, mx, my);
			snprintf(line, sizeof(line), "Color: %s", fs_cosmetics_color_name(active_acol));
			fs_art_draw_text(art, FS_FONT_BOLD, line,
				px, C.swatch[17].y + C.swatch[17].h + floorf(10.0f * s), lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw);
			fs_art_draw_text(art, FS_FONT_REGULAR,
				"Team Games: Red/Blue Primary (keeps Spartan/Elite biped).",
				px, C.body_y + C.body_h - floorf(42.0f * s), lu_px(9.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, pw);
			fs_art_draw_text(art, FS_FONT_REGULAR,
				"Slayer / FFA / Co-op / Forge: Full custom colors.",
				px, C.body_y + C.body_h - floorf(24.0f * s), lu_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
		}
		else
		{
			/* 3. SEASONS Left Column: Unlock Action (if previewing locked) + S1/S2/S3 Cards + Wallet */
			const struct fs_cosmetic_pack *pk1 = fs_cosmetics_pack_get(0);
			const struct fs_cosmetic_pack *pk2 = fs_cosmetics_pack_get(1);
			int s1_total = pk1 ? pk1->item_count : 57;
			int s1_owned = count_pack_owned(live, pk1);
			int s2_np_tot = pk2 ? pk2->item_count : 24;
			int s2_owned = count_pack_owned(live, pk2) + live->seasons.unlocked_emblems_count + live->seasons.unlocked_visors_count + live->seasons.unlocked_fx_count;
			int s2_total = s2_np_tot + 32 + 12 + 12;
			int s3_owned = live->seasons.unlocked_wskin_count + live->seasons.unlocked_askin_count;
			int s3_total = 24;
			float sy = C.np_disp_tog.y;
			float pct1 = s1_total > 0 ? (float)s1_owned / (float)s1_total : 0.0f;
			float pct2 = s2_total > 0 ? (float)s2_owned / (float)s2_total : 0.0f;
			float pct3 = s3_total > 0 ? (float)s3_owned / (float)s3_total : 0.0f;
			int sel_kind = -1, sel_cost = 0;
			const char *sel_name = NULL;
			if (pct1 > 1.0f) pct1 = 1.0f;
			if (pct2 > 1.0f) pct2 = 1.0f;
			if (pct3 > 1.0f) pct3 = 1.0f;

			if (ui->season_cat_tab < 2 && disp_locked && disp_pack)
			{
				sel_kind = 0; sel_cost = disp_pack->cost_cr; sel_name = disp_pack->name;
			}
			else if (ui->season_cat_tab == 2 && disp_fg_locked)
			{
				sel_kind = 1; sel_cost = fs_cosmetics_s2_emblem_cost(disp_fg); sel_name = fs_cosmetics_fg_name(disp_fg);
			}
			else if (ui->season_cat_tab == 3 && disp_vs_locked && disp_visor)
			{
				sel_kind = 2; sel_cost = disp_visor->cost_cr; sel_name = disp_visor->name;
			}
			else if (ui->season_cat_tab == 4 && disp_fx_locked && disp_armor_fx)
			{
				sel_kind = 3; sel_cost = disp_armor_fx->cost_cr; sel_name = disp_armor_fx->name;
			}
			else if (ui->season_cat_tab == 5 && disp_ws_locked && disp_wskin)
			{
				sel_kind = 4; sel_cost = disp_wskin->cost_cr; sel_name = disp_wskin->name;
			}
			else if (ui->season_cat_tab == 6 && disp_as_locked && disp_askin)
			{
				sel_kind = 5; sel_cost = disp_askin->cost_cr; sel_name = disp_askin->name;
			}

			if (sel_kind >= 0)
			{
				int afford = (live->seasons.credits_balance >= sel_cost);
				float back_w = floorf(64.0f * s);
				float unl_w = pw - back_w - floorf(6.0f * s);
				if (afford)
					snprintf(line, sizeof(line), "UNLOCK %s (%d cR)", sel_name ? sel_name : "ITEM", sel_cost);
				else
					snprintf(line, sizeof(line), "NEED %d MORE cR", sel_cost - live->seasons.credits_balance);
				fs_art_button(art, px, sy, unl_w, floorf(28.0f * s), live->seasons.busy ? "UNLOCKING..." : line,
					lu_pt_in(mx, my, px, sy, unl_w, floorf(28.0f * s)), afford,
					afford ? 34 : 100, afford ? 197 : 116, afford ? 94 : 139, lu_px(10.0f, s));
				fs_art_pill_button(art, px + unl_w + floorf(6.0f * s), sy, back_w, floorf(28.0f * s), "BACK",
					lu_pt_in(mx, my, px + unl_w + floorf(6.0f * s), sy, back_w, floorf(28.0f * s)), 0,
					T->pri_r, T->pri_g, T->pri_b, lu_px(9.5f, s));
				sy += floorf(32.0f * s);
			}

			/* Season 1 Compact Progress Box */
			fs_art_draw_glass_panel(art, px, sy, pw, floorf(46.0f * s), 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 240, 245, 166, 35, 180, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, "SEASON 1: CE ARCHIVES", px + 10.0f * s, sy + 5.0f * s,
				lu_px(10.0f, s), 245, 166, 35, 255, pw - 96.0f * s);
			fs_art_draw_text_right(art, FS_FONT_BOLD, "PERMANENT", px + pw - 10.0f * s, sy + 5.0f * s,
				lu_px(8.0f, s), 52, 211, 153, 255, 86.0f * s);
			snprintf(line, sizeof(line), "%d / %d Plates  |  Library & Terminals", s1_owned, s1_total);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, px + 10.0f * s, sy + 20.0f * s,
				lu_px(9.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
			fs_art_draw_rounded_box(art, px + 10.0f * s, sy + 35.0f * s, pw - 20.0f * s, floorf(5.0f * s), 2.5f * s,
				T->chrome_r, T->chrome_g, T->chrome_b, 235);
			if (s1_owned > 0)
			{
				fs_art_draw_visor_bar(art, px + 11.0f * s, sy + 36.0f * s,
					(pw - 22.0f * s) * pct1 < 8.0f * s ? 8.0f * s : (pw - 22.0f * s) * pct1, floorf(3.0f * s), 245, 166, 35, 255);
			}
			sy += floorf(50.0f * s);

			/* Season 2 Compact Progress Box */
			fs_art_draw_glass_panel(art, px, sy, pw, floorf(46.0f * s), 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 240, 56, 189, 248, 185, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, "SEASON 2: RECLAIMER", px + 10.0f * s, sy + 5.0f * s,
				lu_px(10.0f, s), 56, 189, 248, 255, pw - 96.0f * s);
			fs_art_draw_text_right(art, FS_FONT_BOLD, "PERMANENT", px + pw - 10.0f * s, sy + 5.0f * s,
				lu_px(8.0f, s), 52, 211, 153, 255, 86.0f * s);
			snprintf(line, sizeof(line), "%d / %d Unlocked  |  Plates, Emblems, Visors, FX", s2_owned, s2_total);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, px + 10.0f * s, sy + 20.0f * s,
				lu_px(9.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
			fs_art_draw_rounded_box(art, px + 10.0f * s, sy + 35.0f * s, pw - 20.0f * s, floorf(5.0f * s), 2.5f * s,
				T->chrome_r, T->chrome_g, T->chrome_b, 235);
			if (s2_owned > 0)
			{
				fs_art_draw_visor_bar(art, px + 11.0f * s, sy + 36.0f * s,
					(pw - 22.0f * s) * pct2 < 8.0f * s ? 8.0f * s : (pw - 22.0f * s) * pct2, floorf(3.0f * s), 52, 211, 153, 255);
			}
			sy += floorf(50.0f * s);

			/* Season 3 Compact Progress Box */
			fs_art_draw_glass_panel(art, px, sy, pw, floorf(46.0f * s), 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 240, 244, 114, 182, 185, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, "SEASON 3: SILENT FOUNDRY", px + 10.0f * s, sy + 5.0f * s,
				lu_px(10.0f, s), 244, 114, 182, 255, pw - 96.0f * s);
			fs_art_draw_text_right(art, FS_FONT_BOLD, "LIVE NOW", px + pw - 10.0f * s, sy + 5.0f * s,
				lu_px(8.0f, s), 103, 232, 249, 255, 86.0f * s);
			snprintf(line, sizeof(line), "%d / %d Unlocked  |  Weapon & Armor Skins", s3_owned, s3_total);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, px + 10.0f * s, sy + 20.0f * s,
				lu_px(9.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
			fs_art_draw_rounded_box(art, px + 10.0f * s, sy + 35.0f * s, pw - 20.0f * s, floorf(5.0f * s), 2.5f * s,
				T->chrome_r, T->chrome_g, T->chrome_b, 235);
			if (s3_owned > 0)
			{
				fs_art_draw_visor_bar(art, px + 11.0f * s, sy + 36.0f * s,
					(pw - 22.0f * s) * pct3 < 8.0f * s ? 8.0f * s : (pw - 22.0f * s) * pct3, floorf(3.0f * s), 244, 114, 182, 255);
			}
			sy += floorf(50.0f * s);

			/* Credits Balance & Earn Guide Box */
			if (sy + floorf(66.0f * s) < C.btn_season_sync.y)
			{
				float wh = C.btn_season_sync.y - sy - floorf(6.0f * s);
				fs_art_draw_glass_panel(art, px, sy, pw, wh, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 238, 56, 189, 248, 175, 0);
				snprintf(line, sizeof(line), "%d cR", live->seasons.credits_balance);
				fs_art_draw_text(art, FS_FONT_HALO, line, px + 10.0f * s, sy + 6.0f * s,
					lu_px(16.0f, s), 245, 166, 35, 255, pw * 0.55f);
				snprintf(line, sizeof(line), "Earned %d", live->seasons.lifetime_earned);
				fs_art_draw_text_right(art, FS_FONT_REGULAR, line, px + pw - 10.0f * s, sy + 9.0f * s,
					lu_px(10.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw * 0.42f);
				fs_art_draw_text(art, FS_FONT_REGULAR, "Earn: Challenges +50 | Rank +100 | 50G +25 | Match +15",
					px + 10.0f * s, sy + 30.0f * s, lu_px(9.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
				if (wh >= floorf(62.0f * s))
				{
					fs_art_draw_text(art, FS_FONT_REGULAR, live->seasons.status_msg,
						px + 10.0f * s, sy + 46.0f * s, lu_px(9.0f, s),
						live->seasons.status_ok ? 52 : 251, live->seasons.status_ok ? 211 : 113, live->seasons.status_ok ? 153 : 133, 255, pw - 20.0f * s);
				}
			}

			fs_art_button(art, C.btn_season_sync.x, C.btn_season_sync.y, C.btn_season_sync.w, C.btn_season_sync.h,
				live->seasons.busy ? "SYNCING..." : "SYNC CREDITS & SEASON WALLET",
				lu_pt_in_rc(mx, my, &C.btn_season_sync), 0, 56, 189, 248, lu_px(10.0f, s));
		}
	}

	/* Right Panel */
	fs_art_draw_glass_panel(art, C.right_x, C.body_y, C.right_w, C.body_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, T->border_r, T->border_g, T->border_b, 195, 0);

	if (subtab == 0)
	{
		static const char *const k_efilt[4] = { "ALL (196)", "CLASSIC (24)", "FRAMED (140)", "S2 (32)" };
		int ids[FS_EMBLEM_FG_COUNT], total, per_page = 32, pages, pg, cols = 8, rows = 4;
		float gap = floorf(7.0f * s);
		float cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
		float ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);

		total = collect_emblem_ids(ui->emblem_filter, ids);
		pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
		pg = ui->emblem_page;
		if (pg >= pages) pg = pages - 1;
		if (pg < 0) pg = 0;

		for (i = 0; i < 4; i++)
		{
			fs_art_pill_button(art, C.filt[i].x, C.filt[i].y, C.filt[i].w, C.filt[i].h, k_efilt[i],
				lu_pt_in_rc(mx, my, &C.filt[i]), ui->emblem_filter == i,
				(i == 3) ? 52 : T->pri_r, (i == 3) ? 211 : T->pri_g, (i == 3) ? 153 : T->pri_b, lu_px(9.5f, s));
		}
		fs_art_button(art, C.page_prev.x, C.page_prev.y, C.page_prev.w, C.page_prev.h, "< PREV",
			lu_pt_in_rc(mx, my, &C.page_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
		snprintf(line, sizeof(line), "%d / %d", pg + 1, pages);
		fs_art_draw_text(art, FS_FONT_BOLD, line, C.page_prev.x + C.page_prev.w + 10.0f * s, C.page_prev.y + 5.0f * s,
			lu_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 50.0f * s);
		fs_art_button(art, C.page_next.x, C.page_next.y, C.page_next.w, C.page_next.h, "NEXT >",
			lu_pt_in_rc(mx, my, &C.page_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));

		for (i = 0; i < per_page; i++)
		{
			int idx = pg * per_page + i;
			int col = i % cols, row = i / cols;
			float gx = C.grid_x + (float)col * (cw + gap);
			float gy = C.grid_y + (float)row * (ch + gap);
			int fg_id, sel, prev, locked, hov;
			float isz;
			if (idx >= total) break;
			fg_id = ids[idx];
			sel = (fg_id == c->fg);
			prev = (fg_id == ui->fg_preview_id);
			locked = !fs_faberlive_emblem_fg_is_unlocked(live, fg_id);
			hov = lu_pt_in(mx, my, gx, gy, cw, ch);
			fs_art_draw_glass_panel(art, gx, gy, cw, ch, 8.0f * s,
				(sel || prev) ? T->surf_r : T->chrome_r, (sel || prev) ? T->surf_g : T->chrome_g, (sel || prev) ? T->surf_b : T->chrome_b, (sel || prev) ? 245 : 225,
				sel ? 245 : (prev ? 56 : (locked ? 245 : (hov ? T->pri_r : T->border_r))),
				sel ? 166 : (prev ? 189 : (locked ? 166 : (hov ? T->pri_g : T->border_g))),
				sel ? 35 : (prev ? 248 : (locked ? 35 : (hov ? T->pri_b : T->border_b))),
				(sel || prev) ? 255 : 165, sel || prev);
			isz = floorf((cw < ch - 18.0f * s ? cw : ch - 18.0f * s) - 8.0f * s);
			if (isz > 56.0f * s) isz = 56.0f * s;
			if (cos_ctx)
			{
				fs_cosmetics_draw_emblem(cos_ctx, fg_id, c->bg, c->secondary_layer,
					c->primary_color, c->secondary_color, c->background_color,
					gx + (cw - isz) * 0.5f, gy + 4.0f * s, isz, locked ? 150 : 255);
			}
			if (locked)
			{
				char crb[16];
				snprintf(crb, sizeof(crb), "%dcR", fs_cosmetics_s2_emblem_cost(fg_id));
				fs_art_draw_text_right(art, FS_FONT_BOLD, crb, gx + cw - 4.0f * s, gy + 3.0f * s,
					lu_px(8.0f, s), 245, 166, 35, 255, 36.0f * s);
			}
			fs_art_draw_text(art, FS_FONT_REGULAR, fs_cosmetics_fg_name(fg_id),
				gx + 4.0f * s, gy + ch - floorf(16.0f * s), lu_px(9.5f, s),
				sel ? 245 : (locked ? 245 : T->mut_r), sel ? 166 : (locked ? 166 : T->mut_g), sel ? 35 : (locked ? 35 : T->mut_b), 255, cw - 8.0f * s);
		}
	}
	else if (subtab == 1)
	{
		int pk_cnt = fs_cosmetics_pack_count();
		int tab_cnt = 1 + (pk_cnt > 3 ? 3 : pk_cnt);
		int pack_tab = (ui->np_pack_tab >= 0 && ui->np_pack_tab < tab_cnt) ? ui->np_pack_tab : 0;
		const struct fs_cosmetic_pack *active_pk = (pack_tab > 0) ? fs_cosmetics_pack_get(pack_tab - 1) : NULL;
		int ids[FS_MAX_PACK_NAMEPLATES], total, per_page = 10, pages, pg, cols = 2, rows = 5;
		float gap, cw, ch;
		static const char *const k_base_sub[4] = { "ALL (84)", "CORE (16)", "WEAPONS", "FLAGS/EV" };
		static const char *const k_s1_sub[4]   = { "ALL", "LIBRARY", "TERMINALS", "OWNED" };
		static const char *const k_s2_sub[4]   = { "ALL (24)", "FRONTS", "FACTIONS", "MYTHIC" };
		compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);

		for (i = 0; i < tab_cnt; i++)
		{
			char pblbl[48];
			if (i == 0) snprintf(pblbl, sizeof(pblbl), "BASE GAME (84)");
			else
			{
				const struct fs_cosmetic_pack *pk = fs_cosmetics_pack_get(i - 1);
				snprintf(pblbl, sizeof(pblbl), "%s (%d)", pk ? pk->pack_name : "PACK", pk ? pk->item_count : 0);
			}
			fs_art_pill_button(art, C.pack_tab[i].x, C.pack_tab[i].y, C.pack_tab[i].w, C.pack_tab[i].h, pblbl,
				lu_pt_in_rc(mx, my, &C.pack_tab[i]), pack_tab == i,
				(i == 0) ? T->pri_r : (i == 2 ? 52 : 245), (i == 0) ? T->pri_g : (i == 2 ? 211 : 166), (i == 0) ? T->pri_b : (i == 2 ? 153 : 35), lu_px(9.5f, s));
		}

		total = collect_np_ids_for_pack(pack_tab, ui->np_filter, live, ids);
		pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
		pg = ui->np_page;
		if (pg >= pages) pg = pages - 1;
		if (pg < 0) pg = 0;

		fs_art_button(art, C.page_prev.x, C.page_prev.y, C.page_prev.w, C.page_prev.h, "< PREV",
			lu_pt_in_rc(mx, my, &C.page_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
		snprintf(line, sizeof(line), "%d / %d", pg + 1, pages);
		fs_art_draw_text(art, FS_FONT_BOLD, line, C.page_prev.x + C.page_prev.w + 10.0f * s, C.page_prev.y + 5.0f * s,
			lu_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 50.0f * s);
		fs_art_button(art, C.page_next.x, C.page_next.y, C.page_next.w, C.page_next.h, "NEXT >",
			lu_pt_in_rc(mx, my, &C.page_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));

		for (i = 0; i < 4; i++)
		{
			const char *slbl = (pack_tab == 0) ? k_base_sub[i]
				: ((active_pk && active_pk->season_num == 2) ? k_s2_sub[i] : k_s1_sub[i]);
			fs_art_pill_button(art, C.np_subfilt[i].x, C.np_subfilt[i].y, C.np_subfilt[i].w, C.np_subfilt[i].h,
				slbl, lu_pt_in_rc(mx, my, &C.np_subfilt[i]), ui->np_filter == i, T->pri_r, T->pri_g, T->pri_b, lu_px(9.5f, s));
		}
		if (pack_tab == 0)
			snprintf(line, sizeof(line), "STOCK: %d / 84 UNLOCKED", fs_faberlive_count_base_np_unlocked(live));
		else
		{
			int pk_own = count_pack_owned(live, active_pk);
			snprintf(line, sizeof(line), "SEASON %d: %d / %d UNLOCKED", active_pk ? active_pk->season_num : 1,
				pk_own, active_pk ? active_pk->item_count : 0);
		}
		fs_art_draw_text_right(art, FS_FONT_BOLD, line, C.grid_x + C.grid_w, C.np_subfilt[0].y + 4.0f * s,
			lu_px(10.0f, s), 245, 166, 35, 255, 200.0f * s);

		for (i = 0; i < per_page; i++)
		{
			int idx = pg * per_page + i;
			int col = i % cols, row = i / cols;
			float gx = C.grid_x + (float)col * (cw + gap);
			float gy = C.grid_y + (float)row * (ch + gap);
			int np_id, eq, prev, locked, hov;
			float strip_w, strip_h, info_x, info_w;
			const struct fs_pack_nameplate *pinfo;
			char badge[32];
			if (idx >= total) break;
			np_id = ids[idx];
			eq = (np_id == c->nameplate);
			prev = (np_id == ui->np_preview_id);
			locked = !fs_faberlive_np_is_unlocked(live, np_id);
			pinfo = fs_cosmetics_find_pack_np(np_id);
			hov = lu_pt_in(mx, my, gx, gy, cw, ch);
			fs_art_draw_glass_panel(art, gx, gy, cw, ch, 7.0f * s,
				(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
				eq ? 245 : (prev ? 56 : (hov ? T->pri_r : T->border_r)),
				eq ? 166 : (prev ? 189 : (hov ? T->pri_g : T->border_g)),
				eq ? 35 : (prev ? 248 : (hov ? T->pri_b : T->border_b)),
				(eq || prev) ? 255 : 175, eq || prev);
			strip_h = ch - floorf(8.0f * s);
			strip_w = floorf(strip_h * 5.2f);
			if (strip_w > cw - floorf(104.0f * s)) strip_w = cw - floorf(104.0f * s);
			if (cos_ctx)
				fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, np_id, gx + 4.0f * s, gy + 4.0f * s, strip_w, strip_h, 4.5f * s, 0, locked ? 140 : 255);
			info_x = gx + strip_w + floorf(8.0f * s);
			info_w = (gx + cw - floorf(6.0f * s)) - info_x;
			if (eq) snprintf(badge, sizeof(badge), "EQUIPPED");
			else if (locked && pinfo) snprintf(badge, sizeof(badge), "%d cR", pinfo->cost_cr);
			else if (locked)
			{
				char req_s[64] = "";
				int cur_v = 0, tgt_v = 1;
				fs_faberlive_base_np_unlocked(live, np_id, req_s, sizeof(req_s), &cur_v, &tgt_v);
				if (tgt_v > 1)
					snprintf(badge, sizeof(badge), "LOCKED (%d/%d)", cur_v, tgt_v);
				else
					snprintf(badge, sizeof(badge), "%s", req_s[0] ? req_s : "LOCKED");
			}
			else snprintf(badge, sizeof(badge), "OWNED");
			fs_art_draw_text(art, FS_FONT_BOLD, fs_cosmetics_nameplate_name(np_id),
				info_x, gy + floorf(5.0f * s), lu_px(9.5f, s),
				eq ? 245 : (locked ? T->mut_r : T->txt_r), eq ? 166 : (locked ? T->mut_g : T->txt_g), eq ? 35 : (locked ? T->mut_b : T->txt_b),
				255, info_w);
			fs_art_draw_text(art, FS_FONT_BOLD, badge,
				info_x, gy + floorf(20.0f * s), lu_px(9.0f, s),
				eq ? 245 : (locked ? 245 : 52), eq ? 166 : (locked ? 166 : 211), eq ? 35 : (locked ? 35 : 153),
				255, info_w);
		}
	}
	else if (subtab == 3)
	{
		float rx = C.right_x + floorf(12.0f * s);
		float rw = C.right_w - floorf(24.0f * s);
		static const unsigned char k_gcol[FS_HUB_GAME_COUNT][3] = {
			{56, 189, 248}, {72, 168, 255}, {235, 178, 52}, {245, 196, 48}, {120, 198, 224}
		};
		int ag = (ui->armor_game_tab >= 0 && ui->armor_game_tab < FS_HUB_GAME_COUNT) ? ui->armor_game_tab : 0;
		int is_el = (c->armor_species == 1);
		const char *preset_lbl = is_el
			? fs_cosmetics_elite_preset_name(c->elite_preset)
			: fs_cosmetics_spartan_preset_name(c->spartan_preset);
		static const char *const k_sp_title[2] = { "SPARTAN-II (MJOLNIR MK-V)", "SANGHEILI ELITE (COVENANT)" };
		static const char *const k_sp_sub[2] = {
			"UNSC MJOLNIR Mk-V armor",
			"Covenant armor from local maps"
		};

		/* 5-Game Compartmentalized Armor Selector Pills */
		for (i = 0; i < FS_HUB_GAME_COUNT; i++)
		{
			fs_art_pill_button(art, C.armor_game_pill[i].x, C.armor_game_pill[i].y,
				C.armor_game_pill[i].w, C.armor_game_pill[i].h,
				fs_faberlive_hub_game_label(i),
				lu_pt_in_rc(mx, my, &C.armor_game_pill[i]),
				ag == i,
				k_gcol[i][0], k_gcol[i][1], k_gcol[i][2], lu_px(10.0f, s));
		}

		if (ag != 0)
		{
			const struct fs_hub_game_armor *ga = &live->hubs.games[ag].armor;
			const char *slot_lbls[12];
			const char *slot_vals[12];
			int nslots = 0;
			int si;
			char hdr[96], save_lbl[48];
			float pv_y, pv_h;
			unsigned char pr = 71, pg = 85, pb = 105;
			unsigned char sr = 56, sg = 189, sb = 248;
			unsigned char vr = 245, vg = 176, vb = 65;

			snprintf(hdr, sizeof(hdr), "%s LOADOUT  |  PER-GAME ONLY (ISOLATED)", fs_faberlive_hub_game_label(ag));
			fs_art_draw_text(art, FS_FONT_BOLD, hdr,
				rx, C.body_y + floorf(44.0f * s), lu_px(12.0f, s),
				245, 176, 65, 255, rw);

			if (ag == 1)
			{
				slot_lbls[nslots] = "SPECIES";   slot_vals[nslots++] = ga->species;
				slot_lbls[nslots] = "PRIMARY";   slot_vals[nslots++] = ga->primary_hex;
				slot_lbls[nslots] = "SECONDARY"; slot_vals[nslots++] = ga->secondary_hex;
				slot_lbls[nslots] = "VISOR";     slot_vals[nslots++] = ga->visor;
			}
			else if (ag == 2)
			{
				slot_lbls[nslots] = "SPECIES";    slot_vals[nslots++] = ga->species;
				slot_lbls[nslots] = "HELMET";     slot_vals[nslots++] = ga->helmet;
				slot_lbls[nslots] = "CHEST";      slot_vals[nslots++] = ga->chest;
				slot_lbls[nslots] = "L SHOULDER"; slot_vals[nslots++] = ga->left_shoulder;
				slot_lbls[nslots] = "R SHOULDER"; slot_vals[nslots++] = ga->right_shoulder;
				slot_lbls[nslots] = "PRIMARY";    slot_vals[nslots++] = ga->primary_hex;
				slot_lbls[nslots] = "SECONDARY";  slot_vals[nslots++] = ga->secondary_hex;
				slot_lbls[nslots] = "VISOR";      slot_vals[nslots++] = ga->visor;
			}
			else if (ag == 3)
			{
				slot_lbls[nslots] = "CHARACTER";  slot_vals[nslots++] = ga->character;
				slot_lbls[nslots] = "HELMET";     slot_vals[nslots++] = ga->helmet_toggle[0] ? ga->helmet_toggle : "On";
				slot_lbls[nslots] = "PRIMARY";    slot_vals[nslots++] = ga->primary_hex;
				slot_lbls[nslots] = "TRIM";       slot_vals[nslots++] = ga->trim_hex;
				slot_lbls[nslots] = "VISOR";      slot_vals[nslots++] = ga->visor;
				slot_lbls[nslots] = "VISR COLOR"; slot_vals[nslots++] = ga->visr_color[0] ? ga->visr_color : "Amber (Classic)";
			}
			else
			{
				slot_lbls[nslots] = "SPECIES";    slot_vals[nslots++] = ga->species;
				slot_lbls[nslots] = "HELMET";     slot_vals[nslots++] = ga->helmet;
				slot_lbls[nslots] = "ATTACHMENT"; slot_vals[nslots++] = ga->attachment;
				slot_lbls[nslots] = "CHEST";      slot_vals[nslots++] = ga->chest;
				slot_lbls[nslots] = "L SHOULDER"; slot_vals[nslots++] = ga->left_shoulder;
				slot_lbls[nslots] = "R SHOULDER"; slot_vals[nslots++] = ga->right_shoulder;
				slot_lbls[nslots] = "VISOR";      slot_vals[nslots++] = ga->visor;
				slot_lbls[nslots] = "EFFECT";     slot_vals[nslots++] = ga->effect;
				slot_lbls[nslots] = "VOICE";      slot_vals[nslots++] = ga->voice;
				slot_lbls[nslots] = "PRIMARY";    slot_vals[nslots++] = ga->primary_hex;
				slot_lbls[nslots] = "SECONDARY";  slot_vals[nslots++] = ga->secondary_hex;
			}

			for (si = 0; si < nslots && si < 12; si++)
			{
				SDL_FRect brc = C.armor_slot_btn[si];
				int hov = lu_pt_in_rc(mx, my, &brc);
				char btn_txt[64];
				snprintf(btn_txt, sizeof(btn_txt), "%s: %s", slot_lbls[si], slot_vals[si]);
				fs_art_draw_glass_panel(art, brc.x, brc.y, brc.w, brc.h, 7.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 236,
					hov ? k_gcol[ag][0] : T->border_r,
					hov ? k_gcol[ag][1] : T->border_g,
					hov ? k_gcol[ag][2] : T->border_b,
					hov ? 255 : 175, hov);
				fs_art_draw_text(art, FS_FONT_BOLD, btn_txt,
					brc.x + floorf(10.0f * s), brc.y + floorf(9.0f * s), lu_px(10.5f, s),
					T->txt_r, T->txt_g, T->txt_b, 255, brc.w - floorf(20.0f * s));
			}

			pv_y = C.armor_slot_btn[(nslots > 0 ? nslots - 1 : 0)].y + C.armor_slot_btn[0].h + floorf(12.0f * s);
			pv_h = (C.armor_save_btn.y - floorf(10.0f * s)) - pv_y;
			if (pv_h > floorf(42.0f * s))
			{
				unsigned int tmp = 0;
				if (ga->primary_hex[0] == '#' && sscanf(ga->primary_hex + 1, "%06x", &tmp) == 1)
				{ pr = (unsigned char)((tmp >> 16) & 0xFF); pg = (unsigned char)((tmp >> 8) & 0xFF); pb = (unsigned char)(tmp & 0xFF); }
				if ((ag == 3 ? ga->trim_hex[0] : ga->secondary_hex[0]) == '#' &&
					sscanf((ag == 3 ? ga->trim_hex : ga->secondary_hex) + 1, "%06x", &tmp) == 1)
				{ sr = (unsigned char)((tmp >> 16) & 0xFF); sg = (unsigned char)((tmp >> 8) & 0xFF); sb = (unsigned char)(tmp & 0xFF); }
				if (ga->visor[0] == '#' && sscanf(ga->visor + 1, "%06x", &tmp) == 1)
				{ vr = (unsigned char)((tmp >> 16) & 0xFF); vg = (unsigned char)((tmp >> 8) & 0xFF); vb = (unsigned char)(tmp & 0xFF); }
				else if (_stricmp(ga->visor, "Silver") == 0) { vr = 203; vg = 213; vb = 225; }
				else if (_stricmp(ga->visor, "Blue") == 0) { vr = 56; vg = 189; vb = 248; }
				else if (_stricmp(ga->visor, "Black") == 0) { vr = 30; vg = 41; vb = 59; }

				fs_art_draw_glass_panel(art, rx, pv_y, rw, pv_h, 9.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 228, k_gcol[ag][0], k_gcol[ag][1], k_gcol[ag][2], 180, 0);
				fs_art_draw_rounded_box(art, rx + floorf(14.0f * s), pv_y + floorf(14.0f * s), floorf(28.0f * s), floorf(22.0f * s), 4.0f * s, pr, pg, pb, 255);
				fs_art_draw_rounded_box(art, rx + floorf(50.0f * s), pv_y + floorf(14.0f * s), floorf(28.0f * s), floorf(22.0f * s), 4.0f * s, sr, sg, sb, 255);
				fs_art_draw_rounded_box(art, rx + floorf(86.0f * s), pv_y + floorf(14.0f * s), floorf(28.0f * s), floorf(22.0f * s), 4.0f * s, vr, vg, vb, 255);
				if (ag == 2)
					snprintf(line, sizeof(line), "[%s] Road to Recon: %d/7 Vidmasters (%s)  |  Click any slot to cycle",
						live->hubs.global_service_tag[0] ? live->hubs.global_service_tag : "FABR",
						(int)live->hubs.vidmasters_done,
						live->hubs.recon_unlocked ? "RECON UNLOCKED" : "RECON LOCKED");
				else if (ag == 3)
					snprintf(line, sizeof(line), "[%s] ODST VISR: %s  |  Global Nameplate/Emblem synced",
						live->hubs.global_service_tag[0] ? live->hubs.global_service_tag : "FABR",
						ga->visr_color[0] ? ga->visr_color : "Amber (Classic)");
				else
					snprintf(line, sizeof(line), "[%s] Global Nameplate/Emblem synced  |  Click any slot above to cycle",
						live->hubs.global_service_tag[0] ? live->hubs.global_service_tag : "FABR");
				fs_art_draw_text(art, FS_FONT_REGULAR, line,
					rx + floorf(126.0f * s), pv_y + floorf(16.0f * s), lu_px(10.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, rw - floorf(138.0f * s));
			}

			fs_art_draw_text(art, FS_FONT_REGULAR,
				live->hubs.status_msg[0] ? live->hubs.status_msg : "Click SAVE to persist locally and sync to /api/game_hubs.",
				rx, C.armor_save_btn.y + floorf(10.0f * s), lu_px(10.5f, s),
				live->hubs.status_ok ? 74 : T->mut_r, live->hubs.status_ok ? 222 : T->mut_g, live->hubs.status_ok ? 128 : T->mut_b, 255,
				rw - C.armor_save_btn.w - floorf(12.0f * s));
			snprintf(save_lbl, sizeof(save_lbl), "SAVE %s LOADOUT", fs_faberlive_hub_game_label(ag));
			fs_art_button(art, C.armor_save_btn.x, C.armor_save_btn.y, C.armor_save_btn.w, C.armor_save_btn.h,
				save_lbl, lu_pt_in_rc(mx, my, &C.armor_save_btn), 1,
				k_gcol[ag][0], k_gcol[ag][1], k_gcol[ag][2], lu_px(11.0f, s));
		}
		else
		{
		fs_art_draw_text(art, FS_FONT_BOLD, "PLAYABLE BIPED & ARMOR STUDIO (FABERCE + OPENFORGE)",
			rx, C.body_y + floorf(44.0f * s), lu_px(11.5f, s), 56, 189, 248, 255, rw);

		for (i = 0; i < 2; i++)
		{
			int sel = (c->armor_species == i);
			int hov = lu_pt_in_rc(mx, my, &C.sp_btn[i]);
			int gp_foc = (ui->overlay_active && ui->guide_sub_open && ui->guide_focus_zone == 1 && ui->sub_focus_idx == 0 && sel);
			fs_art_draw_glass_panel(art, C.sp_btn[i].x, C.sp_btn[i].y, C.sp_btn[i].w, C.sp_btn[i].h, 9.0f * s,
				sel ? T->surf_r : T->chrome_r, sel ? T->surf_g : T->chrome_g, sel ? T->surf_b : T->chrome_b, 238,
				gp_foc ? 56 : (sel ? 245 : (hov ? T->pri_r : T->border_r)),
				gp_foc ? 189 : (sel ? 166 : (hov ? T->pri_g : T->border_g)),
				gp_foc ? 248 : (sel ? 35 : (hov ? T->pri_b : T->border_b)),
				(sel || gp_foc) ? 255 : 185, (sel || gp_foc));
			fs_art_draw_text(art, FS_FONT_BOLD, k_sp_title[i],
				C.sp_btn[i].x + floorf(12.0f * s), C.sp_btn[i].y + floorf(10.0f * s), lu_px(12.5f, s),
				sel ? 245 : T->txt_r, sel ? 166 : T->txt_g, sel ? 35 : T->txt_b, 255, C.sp_btn[i].w - floorf(24.0f * s));
			fs_art_draw_text(art, FS_FONT_REGULAR, k_sp_sub[i],
				C.sp_btn[i].x + floorf(12.0f * s), C.sp_btn[i].y + floorf(34.0f * s), lu_px(11.0f, s),
				T->mut_r, T->mut_g, T->mut_b, 255, C.sp_btn[i].w - floorf(24.0f * s));
		}

		fs_art_draw_text(art, FS_FONT_BOLD, is_el ? "SANGHEILI ELITE RANK / PRESET" : "SPARTAN-II ARMOR PRESET",
			rx, C.body_y + floorf(138.0f * s), lu_px(12.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, rw);

		for (i = 0; i < 5; i++)
		{
			const char *pname = is_el ? fs_cosmetics_elite_preset_name(i) : fs_cosmetics_spartan_preset_name(i);
			int active_p = is_el ? (c->elite_preset == i) : (c->spartan_preset == i);
			int gp_foc = (ui->overlay_active && ui->guide_sub_open && ui->guide_focus_zone == 1 && ui->sub_focus_idx == 1 && active_p);
			fs_art_pill_button(art, C.preset_btn[i].x, C.preset_btn[i].y, C.preset_btn[i].w, C.preset_btn[i].h,
				pname, lu_pt_in_rc(mx, my, &C.preset_btn[i]) || gp_foc, active_p,
				is_el ? 56 : 34, is_el ? 189 : 197, is_el ? 248 : 94, lu_px(12.0f, s));
		}

		{
			float sy = C.preset_btn[4].y + C.preset_btn[4].h + floorf(14.0f * s);
			float sh = (C.body_y + C.body_h - floorf(10.0f * s)) - sy;
			if (sh > floorf(48.0f * s))
			{
				float pv_w = (sh >= floorf(84.0f * s) && rw >= floorf(210.0f * s)) ? floorf(rw * 0.54f) : 0.0f;
				float info_x = rx + (pv_w > 0.0f ? (pv_w + floorf(10.0f * s)) : 0.0f);
				float info_w = rw - (pv_w > 0.0f ? (pv_w + floorf(10.0f * s)) : 0.0f);
				unsigned char sw_r, sw_g, sw_b;
				int sw_ids[3];
				static const char *const k_sw_lbl[3] = { "PRIMARY", "SECONDARY", "VISOR" };
				int si;
				if (pv_w > 0.0f)
				{
					if (!fs_model3d_render(art, rx, sy, pv_w, sh, s, is_el,
							is_el ? c->elite_preset : c->spartan_preset,
							c->armor_primary, c->armor_secondary, c->armor_visor, c->visor_style, c->armor_skin, c->armor_fx,
							mx, my, T))
					{
						draw_biped_preview_2d(art, rx, sy, pv_w, sh, s, is_el,
							c->armor_primary, c->armor_secondary, c->armor_visor, T);
					}
				}
				fs_art_draw_glass_panel(art, info_x, sy, info_w, sh, 9.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 232, T->border_r, T->border_g, T->border_b, 175, 0);
				fs_art_draw_text(art, FS_FONT_BOLD, is_el ? "SANGHEILI ELITE" : "SPARTAN-II",
					info_x + floorf(12.0f * s), sy + floorf(10.0f * s), lu_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, info_w - floorf(24.0f * s));
				fs_art_draw_text(art, FS_FONT_BOLD, preset_lbl,
					info_x + floorf(12.0f * s), sy + floorf(28.0f * s), lu_px(12.0f, s), is_el ? 56 : 34, is_el ? 189 : 197, is_el ? 248 : 94, 255, info_w - floorf(24.0f * s));
				sw_ids[0] = c->armor_primary;
				sw_ids[1] = c->armor_secondary;
				sw_ids[2] = c->armor_visor;
				for (si = 0; si < 3; si++)
				{
					float ry_sw = sy + floorf(56.0f * s) + (float)si * floorf(24.0f * s);
					int sw_foc = (ui->overlay_active && ui->guide_sub_open && ui->guide_focus_zone == 1 && ui->sub_focus_idx == (2 + si));
					if (ry_sw + floorf(18.0f * s) > sy + sh - floorf(34.0f * s)) break;
					if (sw_foc)
						fs_art_draw_rounded_outline(art, info_x + floorf(8.0f * s), ry_sw - 2.0f * s, info_w - floorf(16.0f * s), floorf(21.0f * s), 4.0f * s, 56, 189, 248, 235);
					fs_cosmetics_color_rgb(sw_ids[si], &sw_r, &sw_g, &sw_b);
					fs_art_draw_rounded_box(art, info_x + floorf(12.0f * s), ry_sw + 2.0f * s, floorf(14.0f * s), floorf(14.0f * s), 3.0f * s, sw_r, sw_g, sw_b, 255);
					fs_art_draw_rounded_outline(art, info_x + floorf(12.0f * s), ry_sw + 2.0f * s, floorf(14.0f * s), floorf(14.0f * s), 3.0f * s, 255, 255, 255, 160);
					snprintf(line, sizeof(line), "%s: %s", k_sw_lbl[si], fs_cosmetics_color_name(sw_ids[si]));
					fs_art_draw_text(art, FS_FONT_REGULAR, line,
						info_x + floorf(32.0f * s), ry_sw, lu_px(12.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, info_w - floorf(42.0f * s));
				}
				if (sh >= floorf(138.0f * s))
				{
					lu_draw_text_wrapped_2(art, FS_FONT_REGULAR,
						"Live synced via FaberOnline & HaloStats.cc",
						info_x + floorf(12.0f * s), sy + sh - floorf(38.0f * s), lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, info_w - floorf(24.0f * s), floorf(15.0f * s), NULL);
				}
			}
		}
		}
	}
	else
	{
		static const char *const k_scat[7] = { "S1 PLATES", "S2 PLATES", "EMBLEMS", "VISORS", "ARMOR FX", "WPN SKINS", "ARMOR SKINS" };
		static const char *const k_tfilt[6] = { "ALL", "T1:50", "T2:75", "T3:100", "T4:150", "T5:200" };
		int scat = (ui->season_cat_tab >= 0 && ui->season_cat_tab < 7) ? ui->season_cat_tab : 0;
		int ids[FS_MAX_PACK_NAMEPLATES], total = 0, per_page = 10, pages, pg, cols = 2, rows = 5;
		float gap, cw, ch;

		for (i = 0; i < 7; i++)
		{
			unsigned char r = (i == 0) ? 245 : (i >= 5 ? 244 : 52);
			unsigned char g = (i == 0) ? 166 : (i >= 5 ? 114 : 211);
			unsigned char b = (i == 0) ? 35  : (i >= 5 ? 182 : 153);
			fs_art_pill_button(art, C.season_cat[i].x, C.season_cat[i].y, C.season_cat[i].w, C.season_cat[i].h,
				k_scat[i], lu_pt_in_rc(mx, my, &C.season_cat[i]), scat == i,
				r, g, b, lu_px(9.0f, s));
		}
		for (i = 0; i < 6; i++)
		{
			fs_art_pill_button(art, C.tier_filt[i].x, C.tier_filt[i].y, C.tier_filt[i].w, C.tier_filt[i].h,
				k_tfilt[i], lu_pt_in_rc(mx, my, &C.tier_filt[i]), ui->season_tier_filter == i,
				(i == 5) ? 56 : 245, (i == 5) ? 189 : 166, (i == 5) ? 248 : 35, lu_px(9.0f, s));
		}

		if (scat == 2)
		{
			total = collect_s2_emblem_ids(ui->season_tier_filter, ids);
			cols = 8; rows = 4; per_page = 32;
			gap = floorf(7.0f * s);
			cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			snprintf(line, sizeof(line), "S2 EMBLEMS: %d / 32 UNLOCKED", live->seasons.unlocked_emblems_count);
		}
		else if (scat == 3)
		{
			total = collect_visor_ids(ui->season_tier_filter, ids);
			cols = 4; rows = 4; per_page = 16;
			gap = floorf(7.0f * s);
			cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			snprintf(line, sizeof(line), "VISORS: %d / 16 UNLOCKED", 4 + live->seasons.unlocked_visors_count);
		}
		else if (scat == 4)
		{
			total = collect_armor_fx_ids(ui->season_tier_filter, ids);
			cols = 4; rows = 4; per_page = 16;
			gap = floorf(7.0f * s);
			cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			snprintf(line, sizeof(line), "ARMOR FX: %d / 16 UNLOCKED", 4 + live->seasons.unlocked_fx_count);
		}
		else if (scat == 5)
		{
			total = collect_weapon_skin_ids(ui->season_tier_filter, ids);
			cols = 4; rows = 4; per_page = 16;
			gap = floorf(7.0f * s);
			cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			snprintf(line, sizeof(line), "S3 WEAPON SKINS: %d / 16 UNLOCKED", 4 + live->seasons.unlocked_wskin_count);
		}
		else if (scat == 6)
		{
			total = collect_armor_skin_ids(ui->season_tier_filter, ids);
			cols = 4; rows = 4; per_page = 16;
			gap = floorf(7.0f * s);
			cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			snprintf(line, sizeof(line), "S3 ARMOR SKINS: %d / 16 UNLOCKED", 4 + live->seasons.unlocked_askin_count);
		}
		else
		{
			int snum = (scat == 1) ? 2 : 1;
			const struct fs_cosmetic_pack *pk = fs_cosmetics_pack_get(snum - 1);
			total = collect_season_ids(snum, ui->season_tier_filter, ids);
			compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);
			snprintf(line, sizeof(line), "SEASON %d: %d / %d UNLOCKED", snum,
				count_pack_owned(live, pk), pk ? pk->item_count : (snum == 2 ? 24 : 57));
		}
		fs_art_draw_text_right(art, FS_FONT_BOLD, line, C.grid_x + C.grid_w, C.season_cat[5].y + 5.0f * s,
			lu_px(9.5f, s), 56, 189, 248, 255, 240.0f * s);

		pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
		pg = ui->season_page;
		if (pg >= pages) pg = pages - 1;
		if (pg < 0) pg = 0;

		fs_art_button(art, C.page_prev.x, C.page_prev.y, C.page_prev.w, C.page_prev.h, "< PREV",
			lu_pt_in_rc(mx, my, &C.page_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
		snprintf(line, sizeof(line), "%d / %d", pg + 1, pages);
		fs_art_draw_text(art, FS_FONT_BOLD, line, C.page_prev.x + C.page_prev.w + 10.0f * s, C.page_prev.y + 5.0f * s,
			lu_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 50.0f * s);
		fs_art_button(art, C.page_next.x, C.page_next.y, C.page_next.w, C.page_next.h, "NEXT >",
			lu_pt_in_rc(mx, my, &C.page_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));

		for (i = 0; i < per_page; i++)
		{
			int idx = pg * per_page + i;
			int col = i % cols, row = i / cols;
			float gx = C.grid_x + (float)col * (cw + gap);
			float gy = C.grid_y + (float)row * (ch + gap);
			if (idx >= total) break;

			if (scat == 2)
			{
				int fg_id = ids[idx];
				int eq = (fg_id == c->fg);
				int prev = (fg_id == ui->fg_preview_id);
				int unl = fs_faberlive_emblem_fg_is_unlocked(live, fg_id);
				int hov = lu_pt_in(mx, my, gx, gy, cw, ch);
				float isz = floorf((cw < ch - 18.0f * s ? cw : ch - 18.0f * s) - 8.0f * s);
				char badge[16];
				if (isz > 52.0f * s) isz = 52.0f * s;
				fs_art_draw_glass_panel(art, gx, gy, cw, ch, 8.0f * s,
					(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
					eq ? 245 : (prev ? 56 : (hov ? T->pri_r : T->border_r)),
					eq ? 166 : (prev ? 189 : (hov ? T->pri_g : T->border_g)),
					eq ? 35 : (prev ? 248 : (hov ? T->pri_b : T->border_b)),
					(eq || prev) ? 255 : 175, eq || prev);
				if (cos_ctx)
				{
					fs_cosmetics_draw_emblem(cos_ctx, fg_id, c->bg, c->secondary_layer,
						c->primary_color, c->secondary_color, c->background_color,
						gx + (cw - isz) * 0.5f, gy + 4.0f * s, isz, unl ? 255 : 160);
				}
				if (eq) snprintf(badge, sizeof(badge), "EQ");
				else if (unl) snprintf(badge, sizeof(badge), "OWN");
				else snprintf(badge, sizeof(badge), "%d cR", fs_cosmetics_s2_emblem_cost(fg_id));
				fs_art_draw_text_right(art, FS_FONT_BOLD, badge, gx + cw - 4.0f * s, gy + 3.0f * s,
					lu_px(8.0f, s), eq ? 245 : (unl ? 52 : 56), eq ? 166 : (unl ? 211 : 189), eq ? 35 : (unl ? 153 : 248), 255, 36.0f * s);
				fs_art_draw_text(art, FS_FONT_REGULAR, fs_cosmetics_fg_name(fg_id),
					gx + 4.0f * s, gy + ch - floorf(16.0f * s), lu_px(9.5f, s),
					eq ? 245 : (unl ? T->txt_r : T->mut_r), eq ? 166 : (unl ? T->txt_g : T->mut_g), eq ? 35 : (unl ? T->txt_b : T->mut_b), 255, cw - 8.0f * s);
			}
			else if (scat == 3)
			{
				int vid = ids[idx];
				const struct fs_visor_style_desc *vs = fs_cosmetics_visor_get(vid);
				int eq = (vid == c->visor_style);
				int prev = (vid == ui->visor_preview_id);
				int unl = fs_faberlive_visor_is_unlocked(live, vid);
				int hov = lu_pt_in(mx, my, gx, gy, cw, ch);
				float sw_h = floorf(ch * 0.44f);
				char badge[24];
				fs_art_draw_glass_panel(art, gx, gy, cw, ch, 8.0f * s,
					(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
					eq ? 245 : (prev ? 56 : (hov ? vs->hi_r : T->border_r)),
					eq ? 166 : (prev ? 189 : (hov ? vs->hi_g : T->border_g)),
					eq ? 35 : (prev ? 248 : (hov ? vs->hi_b : T->border_b)),
					(eq || prev) ? 255 : 175, eq || prev);
				draw_visor_swatch(art, gx + 6.0f * s, gy + 6.0f * s, cw - 12.0f * s, sw_h, vs, unl ? 255 : 155);
				if (eq) snprintf(badge, sizeof(badge), "EQUIPPED");
				else if (vs->tier == 0) snprintf(badge, sizeof(badge), "STARTER");
				else if (unl) snprintf(badge, sizeof(badge), "OWNED");
				else snprintf(badge, sizeof(badge), "T%d  |  %d cR", vs->tier, vs->cost_cr);
				fs_art_draw_text(art, FS_FONT_BOLD, vs->name,
					gx + 6.0f * s, gy + sw_h + floorf(10.0f * s), lu_px(10.0f, s),
					eq ? 245 : (unl ? T->txt_r : T->mut_r), eq ? 166 : (unl ? T->txt_g : T->mut_g), eq ? 35 : (unl ? T->txt_b : T->mut_b), 255, cw - 12.0f * s);
				fs_art_draw_text(art, FS_FONT_BOLD, badge,
					gx + 6.0f * s, gy + sw_h + floorf(26.0f * s), lu_px(9.0f, s),
					eq ? 245 : (unl ? 52 : 56), eq ? 166 : (unl ? 211 : 189), eq ? 35 : (unl ? 153 : 248), 255, cw - 12.0f * s);
			}
			else if (scat == 4)
			{
				int fid = ids[idx];
				const struct fs_armor_fx_desc *fx = fs_cosmetics_armor_fx_get(fid);
				int eq = (fid == c->armor_fx);
				int prev = (fid == ui->fx_preview_id);
				int unl = fs_faberlive_armor_fx_is_unlocked(live, fid);
				int hov = lu_pt_in(mx, my, gx, gy, cw, ch);
				float sw_h = floorf(ch * 0.44f);
				char badge[24];
				fs_art_draw_glass_panel(art, gx, gy, cw, ch, 8.0f * s,
					(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
					eq ? 245 : (prev ? 56 : (hov ? fx->hi_r : T->border_r)),
					eq ? 166 : (prev ? 189 : (hov ? fx->hi_g : T->border_g)),
					eq ? 35 : (prev ? 248 : (hov ? fx->hi_b : T->border_b)),
					(eq || prev) ? 255 : 175, eq || prev);
				draw_armor_fx_swatch(art, gx + 6.0f * s, gy + 6.0f * s, cw - 12.0f * s, sw_h, fx, unl ? 255 : 155);
				if (eq) snprintf(badge, sizeof(badge), "EQUIPPED");
				else if (fx->tier == 0) snprintf(badge, sizeof(badge), "STARTER");
				else if (unl) snprintf(badge, sizeof(badge), "OWNED");
				else snprintf(badge, sizeof(badge), "T%d  |  %d cR", fx->tier, fx->cost_cr);
				fs_art_draw_text(art, FS_FONT_BOLD, fx->name,
					gx + 6.0f * s, gy + sw_h + floorf(10.0f * s), lu_px(10.0f, s),
					eq ? 245 : (unl ? T->txt_r : T->mut_r), eq ? 166 : (unl ? T->txt_g : T->mut_g), eq ? 35 : (unl ? T->txt_b : T->mut_b), 255, cw - 12.0f * s);
				fs_art_draw_text(art, FS_FONT_BOLD, badge,
					gx + 6.0f * s, gy + sw_h + floorf(26.0f * s), lu_px(9.0f, s),
					eq ? 245 : (unl ? 52 : 56), eq ? 166 : (unl ? 211 : 189), eq ? 35 : (unl ? 153 : 248), 255, cw - 12.0f * s);
			}
			else if (scat == 5 || scat == 6)
			{
				int sid = ids[idx];
				const struct fs_skin_desc *sk = (scat == 5)
					? fs_cosmetics_weapon_skin_get(sid)
					: fs_cosmetics_armor_skin_get(sid);
				int eq = (scat == 5) ? (sid == c->weapon_skin) : (sid == c->armor_skin);
				int prev = (scat == 5) ? (sid == ui->wskin_preview_id) : (sid == ui->askin_preview_id);
				int unl = (scat == 5)
					? fs_faberlive_weapon_skin_is_unlocked(live, sid)
					: fs_faberlive_armor_skin_is_unlocked(live, sid);
				int hov = lu_pt_in(mx, my, gx, gy, cw, ch);
				float sw_h = floorf(ch * 0.44f);
				char badge[24];
				fs_art_draw_glass_panel(art, gx, gy, cw, ch, 8.0f * s,
					(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
					eq ? 245 : (prev ? 56 : (hov ? sk->hi_r : T->border_r)),
					eq ? 166 : (prev ? 189 : (hov ? sk->hi_g : T->border_g)),
					eq ? 35 : (prev ? 248 : (hov ? sk->hi_b : T->border_b)),
					(eq || prev) ? 255 : 175, eq || prev);
				draw_skin_swatch(art, gx + 6.0f * s, gy + 6.0f * s, cw - 12.0f * s, sw_h, sk, unl ? 255 : 155);
				if (eq) snprintf(badge, sizeof(badge), "EQUIPPED");
				else if (sk->tier == 0) snprintf(badge, sizeof(badge), "STARTER");
				else if (unl) snprintf(badge, sizeof(badge), "OWNED");
				else snprintf(badge, sizeof(badge), "T%d  |  %d cR", sk->tier, sk->cost_cr);
				fs_art_draw_text(art, FS_FONT_BOLD, sk->name,
					gx + 6.0f * s, gy + sw_h + floorf(10.0f * s), lu_px(10.0f, s),
					eq ? 245 : (unl ? T->txt_r : T->mut_r), eq ? 166 : (unl ? T->txt_g : T->mut_g), eq ? 35 : (unl ? T->txt_b : T->mut_b), 255, cw - 12.0f * s);
				fs_art_draw_text(art, FS_FONT_BOLD, badge,
					gx + 6.0f * s, gy + sw_h + floorf(26.0f * s), lu_px(9.0f, s),
					eq ? 245 : (unl ? 52 : 56), eq ? 166 : (unl ? 211 : 189), eq ? 35 : (unl ? 153 : 248), 255, cw - 12.0f * s);
			}
			else
			{
				int np_id = ids[idx];
				int eq = (np_id == c->nameplate);
				int prev = (np_id == ui->np_preview_id);
				int unl = fs_faberlive_np_is_unlocked(live, np_id);
				const struct fs_pack_nameplate *pinfo = fs_cosmetics_find_pack_np(np_id);
				int hov = lu_pt_in(mx, my, gx, gy, cw, ch);
				float strip_h = ch - floorf(8.0f * s);
				float strip_w = floorf(strip_h * 5.2f);
				float info_x, info_w;
				char badge[24];
				fs_art_draw_glass_panel(art, gx, gy, cw, ch, 7.0f * s,
					(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
					eq ? 245 : (prev ? 56 : (hov ? T->pri_r : T->border_r)),
					eq ? 166 : (prev ? 189 : (hov ? T->pri_g : T->border_g)),
					eq ? 35 : (prev ? 248 : (hov ? T->pri_b : T->border_b)),
					(eq || prev) ? 255 : 175, eq || prev);
				if (strip_w > cw - floorf(104.0f * s)) strip_w = cw - floorf(104.0f * s);
				if (cos_ctx)
					fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, np_id, gx + 4.0f * s, gy + 4.0f * s, strip_w, strip_h, 4.5f * s, 0, unl ? 255 : 170);
				if (eq) snprintf(badge, sizeof(badge), "EQUIPPED");
				else if (unl) snprintf(badge, sizeof(badge), "OWNED");
				else snprintf(badge, sizeof(badge), "%d cR", pinfo ? pinfo->cost_cr : 50);
				info_x = gx + strip_w + floorf(8.0f * s);
				info_w = (gx + cw - floorf(6.0f * s)) - info_x;
				fs_art_draw_text(art, FS_FONT_BOLD, fs_cosmetics_nameplate_name(np_id),
					info_x, gy + floorf(5.0f * s), lu_px(9.5f, s),
					eq ? 245 : (unl ? T->txt_r : T->mut_r), eq ? 166 : (unl ? T->txt_g : T->mut_g), eq ? 35 : (unl ? T->txt_b : T->mut_b),
					255, info_w);
				fs_art_draw_text(art, FS_FONT_BOLD, badge,
					info_x, gy + floorf(20.0f * s), lu_px(9.0f, s),
					eq ? 245 : (unl ? 52 : 56), eq ? 166 : (unl ? 211 : 189), eq ? 35 : (unl ? 153 : 248),
					255, info_w);
			}
		}
	}
}

int fs_live_ui_click_customize(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my,
	char *out_toast,
	size_t toast_sz)
{
	int i;
		struct custom_boxes C;
		struct fs_faberce_cosmetics *c = &live->cosmetics;
		float s = L->s;
		int subtab = (ui->custom_subtab >= 0 && ui->custom_subtab < 4) ? ui->custom_subtab : 0;
		ui->custom_subtab = subtab;
		compute_custom_boxes(L, &C, subtab);

		for (i = 0; i < 4; i++)
		{
			if (lu_pt_in_rc(mx, my, &C.subtab[i]))
			{
				ui->custom_subtab = i;
				ui->editing_clan = 0;
				ui->np_preview_id = -1;
				ui->fg_preview_id = -1;
				ui->visor_preview_id = -1;
				ui->fx_preview_id = -1;
				if (i == 2) fs_faberlive_seasons_sync_async(live);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (lu_pt_in_rc(mx, my, &C.btn_save))
		{
			fs_faberlive_cosmetics_save(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Saved Emblem, Nameplate, Biped & Armor, Visor & Clan Tag and synced Live.");
			return FS_LIVE_ACT_TOAST;
		}

		if (subtab == 0)
		{
			int ids[FS_EMBLEM_FG_COUNT], total, per_page = 32, pages, pg, cols = 8, rows = 4;
			int disp_fg = (ui->fg_preview_id >= 0) ? ui->fg_preview_id : c->fg;
			int disp_fg_locked = !fs_faberlive_emblem_fg_is_unlocked(live, disp_fg);
			float gap = floorf(7.0f * s);
			float cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			float ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);

			if (disp_fg_locked)
			{
				if (lu_pt_in_rc(mx, my, &C.btn_unlock))
				{
					fs_faberlive_season_unlock_item_async(live, 1, disp_fg);
					if (out_toast) snprintf(out_toast, toast_sz, "Unlocking %s...", fs_cosmetics_fg_name(disp_fg));
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in_rc(mx, my, &C.btn_back_eq))
				{
					ui->fg_preview_id = -1;
					return FS_LIVE_ACT_NONE;
				}
			}
			else
			{
				for (i = 0; i < 3; i++)
				{
					if (lu_pt_in_rc(mx, my, &C.em_slot_btn[i])) { ui->emblem_color_slot = i; return FS_LIVE_ACT_NONE; }
				}
				for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
				{
					if (lu_pt_in_rc(mx, my, &C.swatch[i]))
					{
						if (ui->emblem_color_slot == 0) c->primary_color = i;
						else if (ui->emblem_color_slot == 1) c->secondary_color = i;
						else c->background_color = i;
						c->dirty_local = 1;
						fs_faberlive_cosmetics_save(live);
						return FS_LIVE_ACT_NONE;
					}
				}
			}
			if (lu_pt_in_rc(mx, my, &C.bg_prev))
			{
				int step, cand = c->bg;
				for (step = 1; step <= FS_EMBLEM_BG_COUNT; step++)
				{
					int nxt = (c->bg + FS_EMBLEM_BG_COUNT - step) % FS_EMBLEM_BG_COUNT;
					if (fs_faberlive_emblem_bg_unlocked(live, nxt, NULL, 0)) { cand = nxt; break; }
				}
				c->bg = cand; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE;
			}
			if (lu_pt_in_rc(mx, my, &C.bg_next))
			{
				int step, cand = c->bg;
				for (step = 1; step <= FS_EMBLEM_BG_COUNT; step++)
				{
					int nxt = (c->bg + step) % FS_EMBLEM_BG_COUNT;
					if (fs_faberlive_emblem_bg_unlocked(live, nxt, NULL, 0)) { cand = nxt; break; }
				}
				c->bg = cand; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE;
			}
			if (lu_pt_in_rc(mx, my, &C.sec_tog)) { c->secondary_layer = !c->secondary_layer; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }

			total = collect_emblem_ids(ui->emblem_filter, ids);
			pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
			pg = ui->emblem_page;
			if (pg >= pages) pg = pages - 1;
			if (pg < 0) pg = 0;

			for (i = 0; i < 4; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.filt[i])) { ui->emblem_filter = i; ui->emblem_page = 0; return FS_LIVE_ACT_NONE; }
			}
			if (lu_pt_in_rc(mx, my, &C.page_prev)) { ui->emblem_page = (pg > 0) ? (pg - 1) : (pages - 1); return FS_LIVE_ACT_NONE; }
			if (lu_pt_in_rc(mx, my, &C.page_next)) { ui->emblem_page = (pg + 1 < pages) ? (pg + 1) : 0; return FS_LIVE_ACT_NONE; }

			for (i = 0; i < per_page; i++)
			{
				int idx = pg * per_page + i;
				int col = i % cols, row = i / cols;
				float gx = C.grid_x + (float)col * (cw + gap);
				float gy = C.grid_y + (float)row * (ch + gap);
				if (idx >= total) break;
				if (lu_pt_in(mx, my, gx, gy, cw, ch))
				{
					int picked = ids[idx];
					if (fs_faberlive_emblem_fg_is_unlocked(live, picked))
					{
						c->fg = picked;
						ui->fg_preview_id = -1;
						c->dirty_local = 1;
						fs_faberlive_cosmetics_save(live);
					}
					else
					{
						ui->fg_preview_id = picked;
					}
					return FS_LIVE_ACT_NONE;
				}
			}
		}
		else if (subtab == 1)
		{
			int pk_cnt = fs_cosmetics_pack_count();
			int tab_cnt = 1 + (pk_cnt > 3 ? 3 : pk_cnt);
			int pack_tab = (ui->np_pack_tab >= 0 && ui->np_pack_tab < tab_cnt) ? ui->np_pack_tab : 0;
			int ids[FS_MAX_PACK_NAMEPLATES], total, per_page = 10, pages, pg, cols = 2, rows = 5;
			float gap, cw, ch;
			int disp_np = (ui->np_preview_id >= 0) ? ui->np_preview_id : c->nameplate;
			const struct fs_pack_nameplate *disp_pack = fs_cosmetics_find_pack_np(disp_np);
			int disp_locked = !fs_faberlive_np_is_unlocked(live, disp_np);
			compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);

			if (!disp_locked && lu_pt_in_rc(mx, my, &C.clan_in))
			{
				ui->editing_clan = 1;
				snprintf(ui->clan_input, sizeof(ui->clan_input), "%s", c->clan_tag);
				ui->clan_cursor = (int)strlen(ui->clan_input);
				return FS_LIVE_ACT_NONE;
			}
			ui->editing_clan = 0;

			if (disp_locked)
			{
				if (disp_pack && lu_pt_in_rc(mx, my, &C.btn_unlock))
				{
					fs_faberlive_season_unlock_async(live, disp_np);
					if (out_toast) snprintf(out_toast, toast_sz, "Unlocking %s...", fs_cosmetics_nameplate_name(disp_np));
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in_rc(mx, my, &C.btn_back_eq))
				{
					ui->np_preview_id = -1;
					return FS_LIVE_ACT_NONE;
				}
			}
			else
			{
				if (lu_pt_in_rc(mx, my, &C.np_disp_tog)) { c->nameplate_enabled = !c->nameplate_enabled; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
				if (lu_pt_in_rc(mx, my, &C.np_corner_btn)) { c->nameplate_corner = (c->nameplate_corner + 1) % 4; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
				if (lu_pt_in_rc(mx, my, &C.ctry_prev)) { c->country_idx = (c->country_idx + FS_COUNTRY_COUNT - 1) % FS_COUNTRY_COUNT; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
				if (lu_pt_in_rc(mx, my, &C.ctry_next)) { c->country_idx = (c->country_idx + 1) % FS_COUNTRY_COUNT; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
			}

			for (i = 0; i < tab_cnt; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.pack_tab[i])) { ui->np_pack_tab = i; ui->np_filter = 0; ui->np_page = 0; return FS_LIVE_ACT_NONE; }
			}
			for (i = 0; i < 4; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.np_subfilt[i])) { ui->np_filter = i; ui->np_page = 0; return FS_LIVE_ACT_NONE; }
			}

			total = collect_np_ids_for_pack(pack_tab, ui->np_filter, live, ids);
			pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
			pg = ui->np_page;
			if (pg >= pages) pg = pages - 1;
			if (pg < 0) pg = 0;

			if (lu_pt_in_rc(mx, my, &C.page_prev)) { ui->np_page = (pg > 0) ? (pg - 1) : (pages - 1); return FS_LIVE_ACT_NONE; }
			if (lu_pt_in_rc(mx, my, &C.page_next)) { ui->np_page = (pg + 1 < pages) ? (pg + 1) : 0; return FS_LIVE_ACT_NONE; }

			for (i = 0; i < per_page; i++)
			{
				int idx = pg * per_page + i;
				int col = i % cols, row = i / cols;
				float gx = C.grid_x + (float)col * (cw + gap);
				float gy = C.grid_y + (float)row * (ch + gap);
				if (idx >= total) break;
				if (lu_pt_in(mx, my, gx, gy, cw, ch))
				{
					int picked = ids[idx];
					if (fs_faberlive_np_is_unlocked(live, picked))
					{
						c->nameplate = picked;
						ui->np_preview_id = -1;
						c->dirty_local = 1;
						fs_faberlive_cosmetics_save(live);
					}
					else
					{
						ui->np_preview_id = picked;
					}
					return FS_LIVE_ACT_NONE;
				}
			}
		}
		else if (subtab == 3)
		{
			for (i = 0; i < FS_HUB_GAME_COUNT; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.armor_game_pill[i]))
				{
					ui->armor_game_tab = i;
					return FS_LIVE_ACT_NONE;
				}
			}
			if (ui->armor_game_tab > 0 && ui->armor_game_tab < FS_HUB_GAME_COUNT)
			{
				int ag = ui->armor_game_tab;
				struct fs_hub_game_armor *ga = &live->hubs.games[ag].armor;
				static const char *const k_species[2] = { "Spartan", "Elite" };
				static const char *const k_h3_helm[8] = { "Mark VI", "Recon", "Hayabusa", "EOD", "EVA", "Rogue", "Security", "ODST" };
				static const char *const k_h3_chest[6] = { "Mark VI", "Katana", "CQB", "Scout", "Hayabusa", "EOD" };
				static const char *const k_h3_sh[5] = { "Mark VI", "Hayabusa", "EVA", "Security", "CQB" };
				static const char *const k_odst_char[7] = { "The Rookie", "Buck", "Dare", "Dutch", "Mickey", "Romeo", "Johnson" };
				static const char *const k_hr_helm[7] = { "Mark V [B]", "Recon", "Gungnir", "EVA [C]", "Emile", "Carter", "ODST" };
				static const char *const k_hr_att[5] = { "None", "UA/HUL[3]", "CNM", "TAC/RS/WP", "UA/FC-I[2]" };
				static const char *const k_hr_chest[5] = { "Default", "Tactical/Patrol", "HP/Halo", "UA/Base Security", "Collar/Grenadier" };
				static const char *const k_hr_lsh[5] = { "Default", "FJ/PARA", "Security", "Sniper", "Commando" };
				static const char *const k_hr_rsh[5] = { "Default", "FJ/PARA", "Security", "Kukri", "Operator" };
				static const char *const k_hr_visor[4] = { "Gold", "Silver", "Blue", "Black" };
				static const char *const k_hr_fx[6] = { "None", "Blue Flames", "Inclement Weather", "Grunt Birthday Party", "Pestilence", "Hearts" };
				static const char *const k_hr_voice[8] = { "Noble Six", "Carter", "Kat", "Jun", "Emile", "Jorge", "Buck", "Cortana" };
				static const char *const k_hex_pal[8] = { "#475569", "#2563eb", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#0f172a", "#e2e8f0" };
				static const char *const k_vis_hex[4] = { "#f5b041", "#cbd5e1", "#38bdf8", "#1e293b" };
				int si;
				if (lu_pt_in_rc(mx, my, &C.armor_save_btn))
				{
					fs_faberlive_hubs_save_armor_async(live, ag);
					if (out_toast) snprintf(out_toast, toast_sz, "Saving %s armor loadout...", fs_faberlive_hub_game_label(ag));
					return FS_LIVE_ACT_TOAST;
				}
				for (si = 0; si < 12; si++)
				{
					if (!lu_pt_in_rc(mx, my, &C.armor_slot_btn[si])) continue;
					if (ag == 1)
					{
						if (si == 0) cycle_str_opt(ga->species, sizeof(ga->species), k_species, 2);
						else if (si == 1) cycle_str_opt(ga->primary_hex, sizeof(ga->primary_hex), k_hex_pal, 8);
						else if (si == 2) cycle_str_opt(ga->secondary_hex, sizeof(ga->secondary_hex), k_hex_pal, 8);
						else if (si == 3) cycle_str_opt(ga->visor, sizeof(ga->visor), k_vis_hex, 4);
					}
					else if (ag == 2)
					{
						if (si == 0) cycle_str_opt(ga->species, sizeof(ga->species), k_species, 2);
						else if (si == 1)
						{
							cycle_str_opt(ga->helmet, sizeof(ga->helmet), k_h3_helm, 8);
							if (_stricmp(ga->helmet, "Recon") == 0 && !live->hubs.recon_unlocked)
								cycle_str_opt(ga->helmet, sizeof(ga->helmet), k_h3_helm, 8);
						}
						else if (si == 2) cycle_str_opt(ga->chest, sizeof(ga->chest), k_h3_chest, 6);
						else if (si == 3) cycle_str_opt(ga->left_shoulder, sizeof(ga->left_shoulder), k_h3_sh, 5);
						else if (si == 4) cycle_str_opt(ga->right_shoulder, sizeof(ga->right_shoulder), k_h3_sh, 5);
						else if (si == 5) cycle_str_opt(ga->primary_hex, sizeof(ga->primary_hex), k_hex_pal, 8);
						else if (si == 6) cycle_str_opt(ga->secondary_hex, sizeof(ga->secondary_hex), k_hex_pal, 8);
						else if (si == 7) cycle_str_opt(ga->visor, sizeof(ga->visor), k_vis_hex, 4);
					}
					else if (ag == 3)
					{
						static const char *const k_odst_helm[2] = { "On", "Off" };
						static const char *const k_odst_visr[5] = { "Amber (Classic)", "Tactical Cyan", "Crimson", "Emerald", "Silver" };
						if (si == 0) cycle_str_opt(ga->character, sizeof(ga->character), k_odst_char, 7);
						else if (si == 1) cycle_str_opt(ga->helmet_toggle, sizeof(ga->helmet_toggle), k_odst_helm, 2);
						else if (si == 2) cycle_str_opt(ga->primary_hex, sizeof(ga->primary_hex), k_hex_pal, 8);
						else if (si == 3) cycle_str_opt(ga->trim_hex, sizeof(ga->trim_hex), k_hex_pal, 8);
						else if (si == 4) cycle_str_opt(ga->visor, sizeof(ga->visor), k_vis_hex, 4);
						else if (si == 5) cycle_str_opt(ga->visr_color, sizeof(ga->visr_color), k_odst_visr, 5);
					}
					else if (ag == 4)
					{
						if (si == 0) cycle_str_opt(ga->species, sizeof(ga->species), k_species, 2);
						else if (si == 1) cycle_str_opt(ga->helmet, sizeof(ga->helmet), k_hr_helm, 7);
						else if (si == 2) cycle_str_opt(ga->attachment, sizeof(ga->attachment), k_hr_att, 5);
						else if (si == 3) cycle_str_opt(ga->chest, sizeof(ga->chest), k_hr_chest, 5);
						else if (si == 4) cycle_str_opt(ga->left_shoulder, sizeof(ga->left_shoulder), k_hr_lsh, 5);
						else if (si == 5) cycle_str_opt(ga->right_shoulder, sizeof(ga->right_shoulder), k_hr_rsh, 5);
						else if (si == 6) cycle_str_opt(ga->visor, sizeof(ga->visor), k_hr_visor, 4);
						else if (si == 7) cycle_str_opt(ga->effect, sizeof(ga->effect), k_hr_fx, 6);
						else if (si == 8) cycle_str_opt(ga->voice, sizeof(ga->voice), k_hr_voice, 8);
						else if (si == 9) cycle_str_opt(ga->primary_hex, sizeof(ga->primary_hex), k_hex_pal, 8);
						else if (si == 10) cycle_str_opt(ga->secondary_hex, sizeof(ga->secondary_hex), k_hex_pal, 8);
					}
					fs_faberlive_hubs_save_local(live->suite_root, &live->hubs);
					return FS_LIVE_ACT_NONE;
				}
				return FS_LIVE_ACT_NONE;
			}
			for (i = 0; i < 3; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.em_slot_btn[i])) { ui->armor_color_slot = i; return FS_LIVE_ACT_NONE; }
			}
			for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.swatch[i]))
				{
					if (ui->armor_color_slot == 0) c->armor_primary = i;
					else if (ui->armor_color_slot == 1) c->armor_secondary = i;
					else c->armor_visor = i;
					c->dirty_local = 1;
					fs_faberlive_cosmetics_save(live);
					return FS_LIVE_ACT_NONE;
				}
			}
			for (i = 0; i < 2; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.sp_btn[i]))
				{
					c->armor_species = i;
					c->dirty_local = 1;
					fs_faberlive_cosmetics_save(live);
					return FS_LIVE_ACT_NONE;
				}
			}
			for (i = 0; i < 5; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.preset_btn[i]))
				{
					if (c->armor_species == 1)
						fs_cosmetics_apply_elite_preset(c, i);
					else
						fs_cosmetics_apply_spartan_preset(c, i);
					c->dirty_local = 1;
					fs_faberlive_cosmetics_save(live);
					return FS_LIVE_ACT_NONE;
				}
			}
		}
		else
		{
			int scat = (ui->season_cat_tab >= 0 && ui->season_cat_tab < 7) ? ui->season_cat_tab : 0;
			int ids[FS_MAX_PACK_NAMEPLATES], total = 0, per_page = 10, pages, pg, cols = 2, rows = 5;
			float gap, cw, ch;
			int disp_np = (ui->np_preview_id >= 0) ? ui->np_preview_id : c->nameplate;
			int disp_fg = (ui->fg_preview_id >= 0) ? ui->fg_preview_id : c->fg;
			int disp_vs = (ui->visor_preview_id >= 0) ? ui->visor_preview_id : c->visor_style;
			int disp_fx = (ui->fx_preview_id >= 0) ? ui->fx_preview_id : c->armor_fx;
			int disp_ws = (ui->wskin_preview_id >= 0) ? ui->wskin_preview_id : c->weapon_skin;
			int disp_as = (ui->askin_preview_id >= 0) ? ui->askin_preview_id : c->armor_skin;
			const struct fs_pack_nameplate *disp_pack = fs_cosmetics_find_pack_np(disp_np);
			const struct fs_visor_style_desc *disp_visor = fs_cosmetics_visor_get(disp_vs);
			const struct fs_armor_fx_desc *disp_armor_fx = fs_cosmetics_armor_fx_get(disp_fx);
			const struct fs_skin_desc *disp_wskin = fs_cosmetics_weapon_skin_get(disp_ws);
			const struct fs_skin_desc *disp_askin = fs_cosmetics_armor_skin_get(disp_as);
			int disp_locked = !fs_faberlive_np_is_unlocked(live, disp_np);
			int disp_fg_locked = !fs_faberlive_emblem_fg_is_unlocked(live, disp_fg);
			int disp_vs_locked = !fs_faberlive_visor_is_unlocked(live, disp_vs);
			int disp_fx_locked = !fs_faberlive_armor_fx_is_unlocked(live, disp_fx);
			int disp_ws_locked = !fs_faberlive_weapon_skin_is_unlocked(live, disp_ws);
			int disp_as_locked = !fs_faberlive_armor_skin_is_unlocked(live, disp_as);
			int sel_kind = -1, sel_id = -1;
			const char *sel_name = NULL;

			if (scat < 2 && disp_locked && disp_pack)
			{
				sel_kind = 0; sel_id = disp_np; sel_name = fs_cosmetics_nameplate_name(disp_np);
			}
			else if (scat == 2 && disp_fg_locked)
			{
				sel_kind = 1; sel_id = disp_fg; sel_name = fs_cosmetics_fg_name(disp_fg);
			}
			else if (scat == 3 && disp_vs_locked && disp_visor)
			{
				sel_kind = 2; sel_id = disp_vs; sel_name = disp_visor->name;
			}
			else if (scat == 4 && disp_fx_locked && disp_armor_fx)
			{
				sel_kind = 3; sel_id = disp_fx; sel_name = disp_armor_fx->name;
			}
			else if (scat == 5 && disp_ws_locked && disp_wskin)
			{
				sel_kind = 4; sel_id = disp_ws; sel_name = disp_wskin->name;
			}
			else if (scat == 6 && disp_as_locked && disp_askin)
			{
				sel_kind = 5; sel_id = disp_as; sel_name = disp_askin->name;
			}

			if (lu_pt_in_rc(mx, my, &C.btn_season_sync))
			{
				fs_faberlive_seasons_sync_async(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Syncing Seasons wallet & unlocks...");
				return FS_LIVE_ACT_TOAST;
			}
			if (sel_kind >= 0)
			{
				float px = L->cx + floorf(12.0f * s), pw = C.left_w - floorf(24.0f * s);
				float back_w = floorf(64.0f * s);
				float unl_w = pw - back_w - floorf(6.0f * s);
				if (lu_pt_in(mx, my, px, C.np_disp_tog.y, unl_w, floorf(28.0f * s)))
				{
					fs_faberlive_season_unlock_item_async(live, sel_kind, sel_id);
					if (out_toast) snprintf(out_toast, toast_sz, "Unlocking %s...", sel_name ? sel_name : "item");
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, px + unl_w + floorf(6.0f * s), C.np_disp_tog.y, back_w, floorf(28.0f * s)))
				{
					ui->np_preview_id = -1;
					ui->fg_preview_id = -1;
					ui->visor_preview_id = -1;
					ui->fx_preview_id = -1;
					ui->wskin_preview_id = -1;
					ui->askin_preview_id = -1;
					return FS_LIVE_ACT_NONE;
				}
			}

			for (i = 0; i < 7; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.season_cat[i]))
				{
					ui->season_cat_tab = i;
					ui->season_page = 0;
					ui->np_preview_id = -1;
					ui->fg_preview_id = -1;
					ui->visor_preview_id = -1;
					ui->fx_preview_id = -1;
					ui->wskin_preview_id = -1;
					ui->askin_preview_id = -1;
					return FS_LIVE_ACT_NONE;
				}
			}
			for (i = 0; i < 6; i++)
			{
				if (lu_pt_in_rc(mx, my, &C.tier_filt[i])) { ui->season_tier_filter = i; ui->season_page = 0; return FS_LIVE_ACT_NONE; }
			}

			if (scat == 2)
			{
				total = collect_s2_emblem_ids(ui->season_tier_filter, ids);
				cols = 8; rows = 4; per_page = 32;
				gap = floorf(7.0f * s);
				cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
				ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			}
			else if (scat == 3)
			{
				total = collect_visor_ids(ui->season_tier_filter, ids);
				cols = 4; rows = 4; per_page = 16;
				gap = floorf(7.0f * s);
				cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
				ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			}
			else if (scat == 4)
			{
				total = collect_armor_fx_ids(ui->season_tier_filter, ids);
				cols = 4; rows = 4; per_page = 16;
				gap = floorf(7.0f * s);
				cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
				ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			}
			else if (scat == 5)
			{
				total = collect_weapon_skin_ids(ui->season_tier_filter, ids);
				cols = 4; rows = 4; per_page = 16;
				gap = floorf(7.0f * s);
				cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
				ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			}
			else if (scat == 6)
			{
				total = collect_armor_skin_ids(ui->season_tier_filter, ids);
				cols = 4; rows = 4; per_page = 16;
				gap = floorf(7.0f * s);
				cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
				ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);
			}
			else
			{
				total = collect_season_ids((scat == 1) ? 2 : 1, ui->season_tier_filter, ids);
				compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);
			}

			pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
			pg = ui->season_page;
			if (pg >= pages) pg = pages - 1;
			if (pg < 0) pg = 0;

			if (lu_pt_in_rc(mx, my, &C.page_prev)) { ui->season_page = (pg > 0) ? (pg - 1) : (pages - 1); return FS_LIVE_ACT_NONE; }
			if (lu_pt_in_rc(mx, my, &C.page_next)) { ui->season_page = (pg + 1 < pages) ? (pg + 1) : 0; return FS_LIVE_ACT_NONE; }

			for (i = 0; i < per_page; i++)
			{
				int idx = pg * per_page + i;
				int col = i % cols, row = i / cols;
				float gx = C.grid_x + (float)col * (cw + gap);
				float gy = C.grid_y + (float)row * (ch + gap);
				if (idx >= total) break;
				if (lu_pt_in(mx, my, gx, gy, cw, ch))
				{
					int picked = ids[idx];
					if (scat == 2)
					{
						if (fs_faberlive_emblem_fg_is_unlocked(live, picked))
						{
							c->fg = picked;
							ui->fg_preview_id = -1;
							c->dirty_local = 1;
							fs_faberlive_cosmetics_save(live);
						}
						else
						{
							ui->fg_preview_id = picked;
							ui->np_preview_id = -1;
							ui->visor_preview_id = -1;
							ui->fx_preview_id = -1;
						}
					}
					else if (scat == 3)
					{
						if (fs_faberlive_visor_is_unlocked(live, picked))
						{
							c->visor_style = picked;
							ui->visor_preview_id = -1;
							c->dirty_local = 1;
							fs_faberlive_cosmetics_save(live);
						}
						else
						{
							ui->visor_preview_id = picked;
							ui->np_preview_id = -1;
							ui->fg_preview_id = -1;
							ui->fx_preview_id = -1;
						}
					}
					else if (scat == 4)
					{
						if (fs_faberlive_armor_fx_is_unlocked(live, picked))
						{
							c->armor_fx = picked;
							ui->fx_preview_id = -1;
							c->dirty_local = 1;
							fs_faberlive_cosmetics_save(live);
						}
						else
						{
							ui->fx_preview_id = picked;
							ui->np_preview_id = -1;
							ui->fg_preview_id = -1;
							ui->visor_preview_id = -1;
							ui->wskin_preview_id = -1;
							ui->askin_preview_id = -1;
						}
					}
					else if (scat == 5)
					{
						if (fs_faberlive_weapon_skin_is_unlocked(live, picked))
						{
							c->weapon_skin = picked;
							ui->wskin_preview_id = -1;
							c->dirty_local = 1;
							fs_faberlive_cosmetics_save(live);
						}
						else
						{
							ui->wskin_preview_id = picked;
							ui->np_preview_id = -1;
							ui->fg_preview_id = -1;
							ui->visor_preview_id = -1;
							ui->fx_preview_id = -1;
							ui->askin_preview_id = -1;
						}
					}
					else if (scat == 6)
					{
						if (fs_faberlive_armor_skin_is_unlocked(live, picked))
						{
							c->armor_skin = picked;
							ui->askin_preview_id = -1;
							c->dirty_local = 1;
							fs_faberlive_cosmetics_save(live);
						}
						else
						{
							ui->askin_preview_id = picked;
							ui->np_preview_id = -1;
							ui->fg_preview_id = -1;
							ui->visor_preview_id = -1;
							ui->fx_preview_id = -1;
							ui->wskin_preview_id = -1;
						}
					}
					else
					{
						if (fs_faberlive_np_is_unlocked(live, picked))
						{
							c->nameplate = picked;
							ui->np_preview_id = -1;
							c->dirty_local = 1;
							fs_faberlive_cosmetics_save(live);
						}
						else
						{
							ui->np_preview_id = picked;
							ui->fg_preview_id = -1;
							ui->visor_preview_id = -1;
							ui->fx_preview_id = -1;
							ui->wskin_preview_id = -1;
							ui->askin_preview_id = -1;
						}
					}
					return FS_LIVE_ACT_NONE;
				}
			}
		}

	return FS_LIVE_ACT_NONE;
}
