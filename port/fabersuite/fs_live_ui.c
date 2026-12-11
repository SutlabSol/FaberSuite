#include "fs_live_ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

struct fs_live_tab_desc
{
	const char *name;
	const char *tag3;
	const char *sub;
	unsigned char r;
	unsigned char g;
	unsigned char b;
};

static const struct fs_live_tab_desc k_live_tabs[FS_LIVE_TAB_COUNT] = {
	{ "PROFILE",   "PRO", "Spartan Identity, Account Sign-In & 4,000G Card",        56, 189, 248 },
	{ "CUSTOMIZE", "CUS", "Emblem, Nameplate & Armor Studio",                   74, 192, 255 },
	{ "FRIENDS",   "FRN", "Friends List, Requests & Online Spartans",               34, 197,  94 },
	{ "GAMES",     "GAM", "Unified Edition Library & Per-Game Scoring",            249, 115,  22 },
	{ "STATS",     "STA", "Service Record KPIs & 4-Game Progress",                  96, 165, 250 },
	{ "CHAT",      "CHT", "Multi-Room Comms (#Global & Edition Channels)",         167, 139, 250 },
	{ "PACKS",     "PCK", "SharedForge Community Asset Packs & Review (.ofpack)",   52, 211, 153 },
	{ "THEMES",    "THM", "Overlay-Only Folder Themes (theme.toml + 9-Slice PNG)", 236,  72, 153 }
};

struct fs_live_layout
{
	float s;
	float tab_w;
	float gap;
	float active_x;
	float active_y;
	float active_w;
	float active_h;
	float top_h;
	float cx;
	float cy;
	float cw;
	float ch;
	int hub_embed_mode;
	SDL_FRect spine[FS_LIVE_TAB_COUNT];
	SDL_FRect top_tab[FS_LIVE_TAB_COUNT];
	SDL_FRect btn_cr;
	SDL_FRect btn_sync;
	SDL_FRect btn_guide;
	SDL_FRect btn_close;
};

static int pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int pt_in_rc(float mx, float my, const SDL_FRect *rc)
{
	return pt_in(mx, my, rc->x, rc->y, rc->w, rc->h);
}

static int lu_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 9 ? 9 : v;
}

static float clampf_lu(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static void draw_live_panel(
	const struct fs_live_ui_state *ui,
	const struct fs_overlay_theme_mgr *ov_themes,
	struct fs_art_ctx *art,
	int bmp_slot,
	float x, float y, float w, float h, float rad,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow)
{
	if (ui && ui->overlay_active && ov_themes)
		fs_overlay_theme_draw_9slice(ov_themes, art, bmp_slot, x, y, w, h, rad,
			bg_r, bg_g, bg_b, bg_a, br_r, br_g, br_b, br_a, glow);
	else
		fs_art_draw_glass_panel(art, x, y, w, h, rad, bg_r, bg_g, bg_b, bg_a, br_r, br_g, br_b, br_a, glow);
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

static void compute_fs_live_layout(float x, float y, float w, float h, int active, int hub_embed_mode, struct fs_live_layout *L)
{
	float sx = w / 1232.0f;
	float sy = h / 612.0f;
	float s = clampf_lu(sx < sy ? sx : sy, 0.85f, 1.85f);
	int left_n, right_n, i;
	float left_w, right_w;
	float pad, tx, avail_tabs, tw, tgap;

	if (active < 0) active = 0;
	if (active >= FS_LIVE_TAB_COUNT) active = FS_LIVE_TAB_COUNT - 1;

	memset(L, 0, sizeof(*L));
	L->s = s;
	L->hub_embed_mode = hub_embed_mode;
	pad = floorf(16.0f * s);

	if (hub_embed_mode == 2)
	{
		L->active_x = x;
		L->active_y = y;
		L->active_w = w;
		L->active_h = h;
		L->top_h = 0.0f;
		L->cx = x + floorf(10.0f * s);
		L->cy = y + floorf(8.0f * s);
		L->cw = w - floorf(20.0f * s);
		L->ch = h - floorf(16.0f * s);
		return;
	}

	if (hub_embed_mode == 1)
	{
		static const int hub_tabs[5] = {
			FS_LIVE_TAB_PROFILE, FS_LIVE_TAB_CUSTOMIZE, FS_LIVE_TAB_STATS, FS_LIVE_TAB_FRIENDS, FS_LIVE_TAB_CHAT
		};
		float tab_bar_w;
		L->active_x = x;
		L->active_y = y;
		L->active_w = w;
		L->active_h = h;
		L->top_h = floorf(52.0f * s);
		L->cx = x + pad;
		L->cy = y + L->top_h + floorf(10.0f * s);
		L->cw = w - pad * 2.0f;
		L->ch = h - L->top_h - floorf(20.0f * s);

		L->btn_guide.w = floorf(122.0f * s);
		L->btn_guide.h = floorf(28.0f * s);
		L->btn_guide.x = x + w - pad - L->btn_guide.w;
		L->btn_guide.y = y + floorf(12.0f * s);

		L->btn_sync.w = floorf(80.0f * s);
		L->btn_sync.h = floorf(28.0f * s);
		L->btn_sync.x = L->btn_guide.x - floorf(7.0f * s) - L->btn_sync.w;
		L->btn_sync.y = L->btn_guide.y;

		L->btn_cr.w = floorf(98.0f * s);
		L->btn_cr.h = floorf(28.0f * s);
		L->btn_cr.x = L->btn_sync.x - floorf(7.0f * s) - L->btn_cr.w;
		L->btn_cr.y = L->btn_guide.y;

		tab_bar_w = (L->btn_cr.x - L->cx) - floorf(14.0f * s);
		tgap = floorf(6.0f * s);
		tw = floorf((tab_bar_w - tgap * 4.0f) / 5.0f);
		if (tw > floorf(128.0f * s)) tw = floorf(128.0f * s);
		tx = L->cx;
		for (i = 0; i < 5; i++)
		{
			int tid = hub_tabs[i];
			L->top_tab[tid].x = tx;
			L->top_tab[tid].y = y + floorf(11.0f * s);
			L->top_tab[tid].w = tw;
			L->top_tab[tid].h = floorf(30.0f * s);
			tx += tw + tgap;
		}
		return;
	}

	L->tab_w = floorf(34.0f * s);
	L->gap = floorf(4.0f * s);

	left_n = active;
	right_n = (FS_LIVE_TAB_COUNT - 1) - active;
	left_w = (float)left_n * (L->tab_w + L->gap);
	right_w = (float)right_n * (L->tab_w + L->gap);

	for (i = 0; i < active; i++)
	{
		float step = (float)(active - i) * floorf(6.0f * s);
		L->spine[i].x = x + (float)i * (L->tab_w + L->gap);
		L->spine[i].y = y + step;
		L->spine[i].w = L->tab_w;
		L->spine[i].h = h - step * 2.0f;
	}
	for (i = active + 1; i < FS_LIVE_TAB_COUNT; i++)
	{
		int r_ord = i - (active + 1);
		float step = (float)(i - active) * floorf(6.0f * s);
		float r_start = x + w - right_w + L->gap;
		L->spine[i].x = r_start + (float)r_ord * (L->tab_w + L->gap);
		L->spine[i].y = y + step;
		L->spine[i].w = L->tab_w;
		L->spine[i].h = h - step * 2.0f;
	}

	L->active_x = x + left_w;
	L->active_y = y;
	L->active_w = w - left_w - right_w;
	L->active_h = h;
	L->spine[active].x = L->active_x;
	L->spine[active].y = L->active_y;
	L->spine[active].w = L->active_w;
	L->spine[active].h = L->active_h;

	L->top_h = floorf(88.0f * s);
	L->cx = L->active_x + pad;
	L->cy = L->active_y + L->top_h + floorf(10.0f * s);
	L->cw = L->active_w - pad * 2.0f;
	L->ch = L->active_h - L->top_h - floorf(22.0f * s);

	L->btn_close.w = floorf(104.0f * s);
	L->btn_close.h = floorf(28.0f * s);
	L->btn_close.x = L->active_x + L->active_w - pad - L->btn_close.w;
	L->btn_close.y = L->active_y + floorf(12.0f * s);

	L->btn_guide.w = floorf(126.0f * s);
	L->btn_guide.h = floorf(28.0f * s);
	L->btn_guide.x = L->btn_close.x - floorf(6.0f * s) - L->btn_guide.w;
	L->btn_guide.y = L->btn_close.y;

	L->btn_sync.w = floorf(80.0f * s);
	L->btn_sync.h = floorf(28.0f * s);
	L->btn_sync.x = L->btn_guide.x - floorf(6.0f * s) - L->btn_sync.w;
	L->btn_sync.y = L->btn_close.y;

	L->btn_cr.w = floorf(98.0f * s);
	L->btn_cr.h = floorf(28.0f * s);
	L->btn_cr.x = L->btn_sync.x - floorf(6.0f * s) - L->btn_cr.w;
	L->btn_cr.y = L->btn_close.y;

	avail_tabs = L->cw;
	tgap = floorf(5.0f * s);
	tw = floorf((avail_tabs - (float)(FS_LIVE_TAB_COUNT - 1) * tgap) / (float)FS_LIVE_TAB_COUNT);
	tx = L->cx;
	for (i = 0; i < FS_LIVE_TAB_COUNT; i++)
	{
		L->top_tab[i].x = tx;
		L->top_tab[i].y = L->active_y + floorf(48.0f * s);
		L->top_tab[i].w = tw;
		L->top_tab[i].h = floorf(29.0f * s);
		tx += tw + tgap;
	}
}

/* ---------- Profile Geometry ---------- */

struct profile_boxes
{
	float left_w, right_x, right_w;
	float hero_h, auth_y, auth_h;
	float em_sz, em_x, em_y, info_x, info_w, bar_y;
	SDL_FRect btn_edit_tag;
	SDL_FRect pres_btn[3];
	SDL_FRect btn_copy_code, btn_copy_key, btn_open_cust;
	SDL_FRect btn_restore_hw;
	SDL_FRect tog_signin, tog_create, tog_code;
	SDL_FRect in_user, in_pass, in_prof, in_code, btn_auth_submit, btn_link_pc, btn_sync_saves, btn_sign_out;
	SDL_FRect c_in_user, c_in_code, c_in_pass, btn_gen_code, btn_copy_dev_code, btn_code_login, btn_code_reset;
	SDL_FRect btn_jump_games, btn_full_prof;
};

static void compute_profile_boxes(const struct fs_live_layout *L, struct profile_boxes *P)
{
	float s = L->s;
	int i;
	memset(P, 0, sizeof(*P));
	P->left_w = floorf(L->cw * 0.54f);
	P->right_x = L->cx + P->left_w + floorf(14.0f * s);
	P->right_w = L->cw - P->left_w - floorf(14.0f * s);
	P->hero_h = floorf(226.0f * s);
	P->auth_y = L->cy + P->hero_h + floorf(12.0f * s);
	P->auth_h = L->ch - P->hero_h - floorf(12.0f * s);

	P->em_sz = floorf(84.0f * s);
	P->em_x = L->cx + floorf(16.0f * s);
	P->em_y = L->cy + floorf(16.0f * s);
	P->info_x = P->em_x + P->em_sz + floorf(16.0f * s);
	P->info_w = P->left_w - P->em_sz - floorf(48.0f * s);
	P->bar_y = P->em_y + P->em_sz + floorf(16.0f * s);

	P->btn_edit_tag = (SDL_FRect){ P->info_x + P->info_w - floorf(88.0f * s), P->em_y, floorf(88.0f * s), floorf(28.0f * s) };
	{
		float pw = floorf(86.0f * s), py = P->em_y + floorf(58.0f * s);
		for (i = 0; i < 3; i++)
			P->pres_btn[i] = (SDL_FRect){ P->info_x + (float)i * (pw + floorf(7.0f * s)), py, pw, floorf(25.0f * s) };
	}
	{
		float by = P->bar_y + floorf(46.0f * s);
		float bw = floorf((P->left_w - floorf(32.0f * s) - floorf(16.0f * s)) / 3.0f);
		P->btn_copy_code = (SDL_FRect){ P->em_x, by, bw, floorf(29.0f * s) };
		P->btn_copy_key  = (SDL_FRect){ P->em_x + bw + floorf(8.0f * s), by, bw, floorf(29.0f * s) };
		P->btn_open_cust = (SDL_FRect){ P->em_x + (bw + floorf(8.0f * s)) * 2.0f, by, bw, floorf(29.0f * s) };
	}

	/* Lower-Left HaloStats.cc Account & HW ID card */
	{
		float ax = L->cx + floorf(16.0f * s);
		float aw = P->left_w - floorf(32.0f * s);
		float ay = P->auth_y;
		float half = floorf((aw - floorf(8.0f * s)) * 0.5f);
		float cg = floorf(6.0f * s);
		P->btn_restore_hw = (SDL_FRect){ ax + aw - floorf(128.0f * s), ay + floorf(10.0f * s), floorf(128.0f * s), floorf(24.0f * s) };
		P->tog_code   = (SDL_FRect){ ax + aw - floorf(102.0f * s), ay + floorf(64.0f * s), floorf(102.0f * s), floorf(24.0f * s) };
		P->tog_create = (SDL_FRect){ P->tog_code.x - floorf(80.0f * s), ay + floorf(64.0f * s), floorf(74.0f * s), floorf(24.0f * s) };
		P->tog_signin = (SDL_FRect){ P->tog_create.x - floorf(76.0f * s), ay + floorf(64.0f * s), floorf(70.0f * s), floorf(24.0f * s) };

		P->in_user = (SDL_FRect){ ax, ay + floorf(94.0f * s), half, floorf(32.0f * s) };
		P->in_pass = (SDL_FRect){ ax + half + floorf(8.0f * s), ay + floorf(94.0f * s), aw - half - floorf(8.0f * s), floorf(32.0f * s) };
		P->in_prof = (SDL_FRect){ ax, ay + floorf(134.0f * s), floorf(aw * 0.45f), floorf(32.0f * s) };
		P->btn_auth_submit = (SDL_FRect){ ax + floorf(aw * 0.45f) + floorf(8.0f * s), ay + floorf(134.0f * s), aw - floorf(aw * 0.45f) - floorf(8.0f * s), floorf(32.0f * s) };

		/* 6-Digit Hardware Code / Lost Password Reset Mode */
		{
			float w_u = floorf(aw * 0.34f);
			float w_c = floorf(aw * 0.24f);
			float w_p = aw - w_u - w_c - cg * 2.0f;
			float b_gen = floorf(aw * 0.32f);
			float b_cpy = floorf(aw * 0.14f);
			float b_log = floorf(aw * 0.25f);
			float b_rst = aw - b_gen - b_cpy - b_log - cg * 3.0f;
			P->c_in_user = (SDL_FRect){ ax, ay + floorf(94.0f * s), w_u, floorf(32.0f * s) };
			P->c_in_code = (SDL_FRect){ ax + w_u + cg, ay + floorf(94.0f * s), w_c, floorf(32.0f * s) };
			P->c_in_pass = (SDL_FRect){ ax + w_u + w_c + cg * 2.0f, ay + floorf(94.0f * s), w_p, floorf(32.0f * s) };
			P->btn_gen_code      = (SDL_FRect){ ax, ay + floorf(134.0f * s), b_gen, floorf(32.0f * s) };
			P->btn_copy_dev_code = (SDL_FRect){ ax + b_gen + cg, ay + floorf(134.0f * s), b_cpy, floorf(32.0f * s) };
			P->btn_code_login    = (SDL_FRect){ ax + b_gen + b_cpy + cg * 2.0f, ay + floorf(134.0f * s), b_log, floorf(32.0f * s) };
			P->btn_code_reset    = (SDL_FRect){ ax + b_gen + b_cpy + b_log + cg * 3.0f, ay + floorf(134.0f * s), b_rst, floorf(32.0f * s) };
		}

		/* Signed-in action buttons */
		{
			float gap = floorf(6.0f * s);
			float b_link = floorf(aw * 0.34f);
			float b_sync = floorf(aw * 0.42f);
			float b_out  = aw - b_link - b_sync - gap * 2.0f;
			P->btn_link_pc    = (SDL_FRect){ ax, ay + floorf(124.0f * s), b_link, floorf(30.0f * s) };
			P->btn_sync_saves = (SDL_FRect){ ax + b_link + gap, ay + floorf(124.0f * s), b_sync, floorf(30.0f * s) };
			P->btn_sign_out   = (SDL_FRect){ ax + b_link + b_sync + gap * 2.0f, ay + floorf(124.0f * s), b_out, floorf(30.0f * s) };
		}
	}

	/* Right column bottom CTA buttons */
	{
		float qy = L->cy + L->ch - floorf(48.0f * s);
		float qw = (P->right_w - floorf(44.0f * s)) * 0.5f;
		P->btn_jump_games = (SDL_FRect){ P->right_x + floorf(16.0f * s), qy, qw, floorf(34.0f * s) };
		P->btn_full_prof  = (SDL_FRect){ P->right_x + floorf(26.0f * s) + qw, qy, qw, floorf(34.0f * s) };
	}
}

/* ---------- Customize Tab Helpers ---------- */

static int collect_emblem_ids(int filter, int out_ids[FS_EMBLEM_FG_COUNT])
{
	int i, n = 0;
	int start = (filter == 2) ? 47 : 0;
	int end = (filter == 1) ? 47 : FS_EMBLEM_FG_COUNT;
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
			if (filter == 1 && strcmp(it->category, "Library") != 0) continue;
			if (filter == 2 && strcmp(it->category, "Terminals") != 0) continue;
			if (filter == 3 && !fs_faberlive_np_is_unlocked(live, it->id)) continue;
			out_ids[n++] = it->id;
		}
	}
	return n;
}

static int collect_season_ids(int tier_filter, int out_ids[FS_MAX_PACK_NAMEPLATES])
{
	int i, total = fs_cosmetics_pack_np_count(), n = 0;
	for (i = 0; i < total && n < FS_MAX_PACK_NAMEPLATES; i++)
	{
		const struct fs_pack_nameplate *it = fs_cosmetics_pack_np_get(i);
		if (!it) continue;
		if (tier_filter > 0 && it->tier != tier_filter) continue;
		out_ids[n++] = it->id;
	}
	return n;
}

struct custom_boxes
{
	SDL_FRect subtab[4], btn_save;
	float left_w, right_x, right_w, body_y, body_h;
	SDL_FRect em_slot_btn[3], swatch[FS_HALO_COLOR_COUNT];
	SDL_FRect bg_prev, bg_next, sec_tog;
	SDL_FRect np_disp_tog, np_corner_btn, ctry_prev, ctry_next;
	SDL_FRect btn_unlock, btn_back_eq, btn_season_sync;
	SDL_FRect sp_spartan, sp_elite, preset_prev, preset_next, clan_in;
	SDL_FRect filt[4], pack_tab[4], np_subfilt[4], tier_filt[6], page_prev, page_next;
	float grid_x, grid_y, grid_w, grid_h;
	SDL_FRect ar_slots[8];
	SDL_FRect ar_col_btn[3];
};

static void compute_custom_boxes(const struct fs_live_layout *L, struct custom_boxes *C, int subtab)
{
	float s = L->s;
	int i;
	memset(C, 0, sizeof(*C));
	{
		float gap = floorf(7.0f * s);
		float save_w = floorf(192.0f * s);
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

	/* Left panel controls (y anchored below 74*s preview card + summary) */
	{
		float lx = L->cx + floorf(12.0f * s), lw = C->left_w - floorf(24.0f * s);
		float py = C->body_y + floorf(138.0f * s);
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

			/* Nameplate subtab left controls */
			C->np_disp_tog   = (SDL_FRect){ lx, py, lw, floorf(30.0f * s) };
			C->np_corner_btn = (SDL_FRect){ lx, py + floorf(38.0f * s), lw, floorf(30.0f * s) };
			C->ctry_prev     = (SDL_FRect){ lx, py + floorf(82.0f * s), floorf(36.0f * s), floorf(28.0f * s) };
			C->ctry_next     = (SDL_FRect){ lx + lw - floorf(36.0f * s), py + floorf(82.0f * s), floorf(36.0f * s), floorf(28.0f * s) };
			C->btn_unlock    = (SDL_FRect){ lx, py + floorf(74.0f * s), lw, floorf(34.0f * s) };
			C->btn_back_eq   = (SDL_FRect){ lx, py + floorf(116.0f * s), lw, floorf(28.0f * s) };
			C->btn_season_sync = (SDL_FRect){ lx, C->body_y + C->body_h - floorf(42.0f * s), lw, floorf(30.0f * s) };

			/* Armor subtab left controls */
			C->sp_spartan  = (SDL_FRect){ lx, py, floorf((lw - floorf(6.0f * s)) * 0.5f), floorf(28.0f * s) };
			C->sp_elite    = (SDL_FRect){ lx + floorf((lw - floorf(6.0f * s)) * 0.5f) + floorf(6.0f * s), py, floorf((lw - floorf(6.0f * s)) * 0.5f), floorf(28.0f * s) };
			C->preset_prev = (SDL_FRect){ lx, py + floorf(44.0f * s), floorf(36.0f * s), floorf(28.0f * s) };
			C->preset_next = (SDL_FRect){ lx + lw - floorf(36.0f * s), py + floorf(44.0f * s), floorf(36.0f * s), floorf(28.0f * s) };
			C->clan_in     = (SDL_FRect){ lx, py + floorf(96.0f * s), lw, floorf(32.0f * s) };
		}
	}

	/* Right panel filter/pagination + grid */
	{
		float rx = C->right_x + floorf(12.0f * s), rw = C->right_w - floorf(24.0f * s);
		float fy = C->body_y + floorf(10.0f * s);
		float pw = floorf(68.0f * s), fw = floorf(94.0f * s);
		for (i = 0; i < 4; i++)
			C->filt[i] = (SDL_FRect){ rx + (float)i * (fw + floorf(5.0f * s)), fy, fw, floorf(26.0f * s) };
		{
			float ptw = floorf(148.0f * s);
			for (i = 0; i < 4; i++)
				C->pack_tab[i] = (SDL_FRect){ rx + (float)i * (ptw + floorf(6.0f * s)), fy, ptw, floorf(26.0f * s) };
			for (i = 0; i < 4; i++)
				C->np_subfilt[i] = (SDL_FRect){ rx + (float)i * (floorf(90.0f * s) + floorf(5.0f * s)), fy + floorf(32.0f * s), floorf(90.0f * s), floorf(23.0f * s) };
		}
		{
			float tfw = floorf(58.0f * s);
			for (i = 0; i < 6; i++)
				C->tier_filt[i] = (SDL_FRect){ rx + (float)i * (tfw + floorf(4.0f * s)), fy, tfw, floorf(26.0f * s) };
		}
		C->page_next = (SDL_FRect){ rx + rw - pw, fy, pw, floorf(26.0f * s) };
		C->page_prev = (SDL_FRect){ C->page_next.x - floorf(58.0f * s) - pw, fy, pw, floorf(26.0f * s) };

		C->grid_x = rx;
		C->grid_y = (subtab == 1) ? (C->body_y + floorf(70.0f * s)) : (C->body_y + floorf(44.0f * s));
		C->grid_w = rw;
		C->grid_h = (subtab == 1) ? (C->body_h - floorf(80.0f * s)) : (C->body_h - floorf(56.0f * s));

		/* Armor subtab right boxes */
		{
			float sw = floorf((rw - floorf(8.0f * s)) * 0.5f);
			float sh = floorf(40.0f * s);
			for (i = 0; i < 8; i++)
			{
				int col = i % 2, row = i / 2;
				C->ar_slots[i] = (SDL_FRect){ rx + (float)col * (sw + floorf(8.0f * s)), C->grid_y + (float)row * (sh + floorf(8.0f * s)), sw, sh };
			}
			{
				float cy2 = C->grid_y + (sh + floorf(8.0f * s)) * 4.0f + floorf(10.0f * s);
				float acw = floorf((rw - floorf(10.0f * s)) / 3.0f);
				for (i = 0; i < 3; i++)
					C->ar_col_btn[i] = (SDL_FRect){ rx + (float)i * (acw + floorf(5.0f * s)), cy2, acw, floorf(28.0f * s) };
			}
		}
	}
}

/* ---------- Proportional Chat Room Pills ---------- */

static void compute_chat_room_pills(const struct fs_live_layout *L, SDL_FRect out_rc[FS_ROOM_COUNT])
{
	float s = L->s;
	float gap = floorf(5.0f * s);
	float avail = L->cw - gap * (float)(FS_ROOM_COUNT - 1);
	int weights[FS_ROOM_COUNT], wsum = 0, i;
	float x = L->cx;
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const char *lbl = fs_faberlive_room_get(i)->short_label;
		weights[i] = (int)strlen(lbl ? lbl : "room") + 4;
		wsum += weights[i];
	}
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		float rw = (i == FS_ROOM_COUNT - 1)
			? (L->cx + L->cw - x)
			: floorf(avail * (float)weights[i] / (float)wsum);
		out_rc[i] = (SDL_FRect){ x, L->cy, rw, floorf(30.0f * s) };
		x += rw + gap;
	}
}

void fs_live_ui_init(struct fs_live_ui_state *ui)
{
	if (!ui) return;
	memset(ui, 0, sizeof(*ui));
	ui->active_tab = FS_LIVE_TAB_PROFILE;
	ui->np_preview_id = -1;
}

static void draw_text_wrapped_2(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float x, float y,
	int px_size,
	unsigned char r, unsigned char g, unsigned char b,
	float max_w,
	float line_h,
	int *out_lines)
{
	char line1[220], line2[220];
	size_t len, split;
	int lines = 1;
	if (!text || !text[0]) { if (out_lines) *out_lines = 1; return; }
	if ((float)fs_art_measure_text(art, font_id, px_size, text) <= max_w)
	{
		fs_art_draw_text(art, font_id, text, x, y, px_size, r, g, b, 255, max_w);
		if (out_lines) *out_lines = 1;
		return;
	}
	len = strlen(text);
	if (len >= sizeof(line1)) len = sizeof(line1) - 1;
	memcpy(line1, text, len);
	line1[len] = '\0';
	split = len;
	while (split > 8)
	{
		size_t cand = split - 1;
		line1[cand] = '\0';
		if ((float)fs_art_measure_text(art, font_id, px_size, line1) <= max_w)
		{
			size_t ws = cand;
			while (ws > 6 && line1[ws - 1] != ' ') ws--;
			split = (ws > 6) ? ws : cand;
			break;
		}
		split = cand;
	}
	memcpy(line1, text, split);
	line1[split] = '\0';
	snprintf(line2, sizeof(line2), "%s", text + split + (text[split] == ' ' ? 1 : 0));
	fs_art_draw_text(art, font_id, line1, x, y, px_size, r, g, b, 255, max_w);
	if (line2[0])
	{
		fs_art_draw_text(art, font_id, line2, x + 10.0f, y + line_h, px_size, r, g, b, 255, max_w - 10.0f);
		lines = 2;
	}
	if (out_lines) *out_lines = lines;
}

static void render_profile_tab(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	struct profile_boxes P;
	float s = L->s;
	int total_gs = live->stats.combined_gamerscore;
	char line[256], short_pk[64];
	const struct fs_faberce_cosmetics *c = &live->cosmetics;
	int i;

	compute_profile_boxes(L, &P);

	/* Top-Left: Gamercard Hero Panel */
	fs_art_draw_glass_panel(art, L->cx, L->cy, P.left_w, P.hero_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 240, T->pri_r, T->pri_g, T->pri_b, 210, 1);

	/* Live FaberCE Emblem Tile + Nameplate Accent Strip */
	if (cos_ctx)
		fs_cosmetics_draw_nameplate(cos_ctx, c->nameplate, L->cx + 2.0f, L->cy + 2.0f, P.left_w - 4.0f, floorf(56.0f * s), 70);
	fs_art_draw_glass_panel(art, P.em_x, P.em_y, P.em_sz, P.em_sz, 12.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 245, T->pri_r, T->pri_g, T->pri_b, 225, 1);
	if (cos_ctx)
	{
		fs_cosmetics_draw_emblem(cos_ctx, c->fg, c->bg, c->secondary_layer,
			c->primary_color, c->secondary_color, c->background_color,
			P.em_x + 6.0f * s, P.em_y + 6.0f * s, P.em_sz - 12.0f * s, 255);
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_HALO, "S", P.em_x + floorf(26.0f * s), P.em_y + floorf(20.0f * s),
			lu_px(40.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, P.em_sz);
	}

	/* Gamertag / Inline Editor */
	if (ui->editing_tag)
	{
		fs_art_draw_glass_panel(art, P.info_x, P.em_y, P.info_w - 94.0f * s, 32.0f * s, 8.0f * s,
			T->surf_r, T->surf_g, T->surf_b, 250, T->sec_r, T->sec_g, T->sec_b, 230, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, ui->tag_input[0] ? ui->tag_input : "Enter Gamertag...",
			P.info_x + 10.0f * s, P.em_y + 7.0f * s, lu_px(15.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, P.info_w - 110.0f * s);
		fs_art_button(art, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, 32.0f * s, "SAVE",
			pt_in(mx, my, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, 32.0f * s), 1, 34, 197, 94, lu_px(11.5f, s));
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_BOLD, live->gamertag[0] ? live->gamertag : "Spartan",
			P.info_x, P.em_y + 1.0f * s, lu_px(22.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, P.info_w - 96.0f * s);
		fs_art_pill_button(art, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, P.btn_edit_tag.h, "EDIT TAG",
			pt_in_rc(mx, my, &P.btn_edit_tag), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.0f, s));
	}

	snprintf(line, sizeof(line), "%s  |  MCC Tour %d Rank %d  |  %s",
		live->friend_code[0] ? live->friend_code : "FBR-0000",
		live->stats.mcc_tour > 0 ? live->stats.mcc_tour : 1,
		live->stats.mcc_rank > 0 ? live->stats.mcc_rank : 1,
		live->game_detail[0] ? live->game_detail : "In FaberOnline Hub");
	fs_art_draw_text(art, FS_FONT_REGULAR, line, P.info_x, P.em_y + floorf(32.0f * s), lu_px(12.0f, s),
		T->mut_r, T->mut_g, T->mut_b, 255, P.info_w);

	{
		static const char *const k_pres[3] = { "ONLINE", "AWAY", "OFFLINE" };
		static const unsigned char pr_c[3][3] = { {34, 197, 94}, {245, 166, 35}, {148, 163, 184} };
		for (i = 0; i < 3; i++)
		{
			fs_art_pill_button(art, P.pres_btn[i].x, P.pres_btn[i].y, P.pres_btn[i].w, P.pres_btn[i].h,
				k_pres[i], pt_in_rc(mx, my, &P.pres_btn[i]), live->presence_mode == i,
				pr_c[i][0], pr_c[i][1], pr_c[i][2], lu_px(10.5f, s));
		}
	}

	/* 4,000G Visor Bar */
	{
		float bar_w = P.left_w - floorf(32.0f * s);
		float pct = (float)total_gs / 4000.0f;
		if (pct < 0.0f) pct = 0.0f;
		if (pct > 1.0f) pct = 1.0f;
		snprintf(line, sizeof(line), "SUITE GAMERSCORE: %d / 4,000 G", total_gs);
		fs_art_draw_text(art, FS_FONT_BOLD, line, P.em_x, P.bar_y, lu_px(14.0f, s), 245, 166, 35, 255, bar_w * 0.68f);
		snprintf(line, sizeof(line), "%d Achievements", live->stats.achievements_unlocked);
		fs_art_draw_text_right(art, FS_FONT_REGULAR, line, P.em_x + bar_w, P.bar_y + 2.0f * s,
			lu_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, bar_w * 0.34f);
		fs_art_draw_rounded_box(art, P.em_x, P.bar_y + 22.0f * s, bar_w, 12.0f * s, 6.0f * s, T->surf_r, T->surf_g, T->surf_b, 240);
		if (total_gs > 0)
		{
			float fw = bar_w * pct;
			if (fw < 12.0f * s) fw = 12.0f * s;
			fs_art_draw_visor_bar(art, P.em_x + 2.0f, P.bar_y + 24.0f * s, fw - 4.0f, 8.0f * s, 245, 166, 35, 255);
		}
		fs_art_pill_button(art, P.btn_copy_code.x, P.btn_copy_code.y, P.btn_copy_code.w, P.btn_copy_code.h,
			"COPY FRIEND CODE", pt_in_rc(mx, my, &P.btn_copy_code), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
		fs_art_pill_button(art, P.btn_copy_key.x, P.btn_copy_key.y, P.btn_copy_key.w, P.btn_copy_key.h,
			"COPY ED25519 KEY", pt_in_rc(mx, my, &P.btn_copy_key), 0, 34, 197, 94, lu_px(10.5f, s));
		fs_art_pill_button(art, P.btn_open_cust.x, P.btn_open_cust.y, P.btn_open_cust.w, P.btn_open_cust.h,
			"EDIT EMBLEM >>", pt_in_rc(mx, my, &P.btn_open_cust), 0, 245, 166, 35, lu_px(10.5f, s));
	}

	/* Lower-Left: HaloStats.cc Account Sign-In & Hardware Identity */
	{
		float ax = L->cx + floorf(16.0f * s), aw = P.left_w - floorf(32.0f * s), ay = P.auth_y;
		size_t pk_len = strlen(live->ed25519_pubkey);
		if (pk_len > 22)
			snprintf(short_pk, sizeof(short_pk), "%.16s...%s", live->ed25519_pubkey, live->ed25519_pubkey + pk_len - 6);
		else
			snprintf(short_pk, sizeof(short_pk), "%s", live->ed25519_pubkey[0] ? live->ed25519_pubkey : "local-key");

		fs_art_draw_glass_panel(art, L->cx, ay, P.left_w, P.auth_h, 12.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 195, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "PC DEVICE IDENTITY & HALOSTATS.CC ACCOUNT",
			ax, ay + floorf(12.0f * s), lu_px(12.5f, s), T->pri_r, T->pri_g, T->pri_b, 255, aw - floorf(136.0f * s));
		fs_art_pill_button(art, P.btn_restore_hw.x, P.btn_restore_hw.y, P.btn_restore_hw.w, P.btn_restore_hw.h,
			"RESTORE HW ID", pt_in_rc(mx, my, &P.btn_restore_hw), 0, T->sec_r, T->sec_g, T->sec_b, lu_px(10.0f, s));

		snprintf(line, sizeof(line), "PC ID: %s  |  Key: %s  |  %s",
			live->player_id, short_pk, live->status_banner);
		fs_art_draw_text(art, FS_FONT_REGULAR, line, ax, ay + floorf(37.0f * s), lu_px(11.5f, s),
			T->mut_r, T->mut_g, T->mut_b, 255, aw);
		fs_art_fill_rect(art->renderer, ax, ay + floorf(57.0f * s), aw, 1.0f, T->border_r, T->border_g, T->border_b, 120);

		if (live->account_signed_in && live->account_username[0])
		{
			fs_art_draw_text(art, FS_FONT_BOLD, "HALOSTATS.CC ACCOUNT CONNECTED  |  UNIFIED SUITE PROFILE",
				ax, ay + floorf(60.0f * s), lu_px(11.5f, s), 34, 197, 94, 255, aw);
			snprintf(line, sizeof(line), "Handle: %s   |   Main Profile: %s   |   Linked PCs: %d",
				live->account_username, fs_faberlive_active_profile_id(live),
				live->linked_device_count > 0 ? live->linked_device_count : 1);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, ax, ay + floorf(79.0f * s), lu_px(12.0f, s),
				T->txt_r, T->txt_g, T->txt_b, 255, aw);
			fs_art_draw_text(art, FS_FONT_REGULAR,
				live->cloud_status_msg[0] ? live->cloud_status_msg : "Cloud Saves ready (all Suite games linked).",
				ax, ay + floorf(99.0f * s), lu_px(11.0f, s),
				live->cloud_sync_ok ? T->pri_r : 245,
				live->cloud_sync_ok ? T->pri_g : 166,
				live->cloud_sync_ok ? T->pri_b : 35,
				255, aw);

			fs_art_button(art, P.btn_link_pc.x, P.btn_link_pc.y, P.btn_link_pc.w, P.btn_link_pc.h,
				live->this_pc_linked ? "PC LINKED" : "LINK THIS PC",
				pt_in_rc(mx, my, &P.btn_link_pc), !live->this_pc_linked,
				live->this_pc_linked ? 34 : T->pri_r, live->this_pc_linked ? 197 : T->pri_g, live->this_pc_linked ? 94 : T->pri_b, lu_px(10.5f, s));
			fs_art_button(art, P.btn_sync_saves.x, P.btn_sync_saves.y, P.btn_sync_saves.w, P.btn_sync_saves.h,
				live->cloud_sync_busy ? "SYNCING SAVES..." : "SYNC CLOUD SAVES",
				pt_in_rc(mx, my, &P.btn_sync_saves), 1,
				56, 189, 248, lu_px(10.5f, s));
			fs_art_pill_button(art, P.btn_sign_out.x, P.btn_sign_out.y, P.btn_sign_out.w, P.btn_sign_out.h,
				"SIGN OUT", pt_in_rc(mx, my, &P.btn_sign_out), 0, 239, 68, 68, lu_px(10.5f, s));
		}
		else
		{
			char masked[68];
			size_t plen = strlen(ui->auth_pass_input), k;
			for (k = 0; k < plen && k < 28; k++) masked[k] = '*';
			masked[k] = '\0';

			fs_art_draw_text(art, FS_FONT_BOLD, "OFFLINE LOCAL PROFILE  |  FABERONLINE LOGIN (OPT)",
				ax, ay + floorf(66.0f * s), lu_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, P.tog_signin.x - ax - 6.0f * s);
			fs_art_pill_button(art, P.tog_signin.x, P.tog_signin.y, P.tog_signin.w, P.tog_signin.h,
				"SIGN IN", pt_in_rc(mx, my, &P.tog_signin), !ui->auth_code_mode && !ui->auth_register_mode, T->pri_r, T->pri_g, T->pri_b, lu_px(9.5f, s));
			fs_art_pill_button(art, P.tog_create.x, P.tog_create.y, P.tog_create.w, P.tog_create.h,
				"NEW ACC", pt_in_rc(mx, my, &P.tog_create), !ui->auth_code_mode && ui->auth_register_mode, 245, 166, 35, lu_px(9.5f, s));
			fs_art_pill_button(art, P.tog_code.x, P.tog_code.y, P.tog_code.w, P.tog_code.h,
				"6-DIGIT CODE", pt_in_rc(mx, my, &P.tog_code), ui->auth_code_mode, 34, 197, 94, lu_px(9.5f, s));

			if (ui->auth_code_mode)
			{
				char gen_lbl[32];
				const char *dcode = live->generated_device_code[0] ? live->generated_device_code : live->active_link_code;
				if (dcode[0]) snprintf(gen_lbl, sizeof(gen_lbl), "CODE: %s", dcode);
				else snprintf(gen_lbl, sizeof(gen_lbl), "GEN 6-DIGIT CODE");

				fs_art_draw_glass_panel(art, P.c_in_user.x, P.c_in_user.y, P.c_in_user.w, P.c_in_user.h, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 245,
					ui->auth_focus == 1 ? T->pri_r : T->border_r, ui->auth_focus == 1 ? T->pri_g : T->border_g,
					ui->auth_focus == 1 ? T->pri_b : T->border_b, 220, ui->auth_focus == 1);
				fs_art_draw_text(art, FS_FONT_REGULAR,
					ui->auth_user_input[0] ? ui->auth_user_input : "Username (reset)...",
					P.c_in_user.x + 8.0f * s, P.c_in_user.y + 8.0f * s, lu_px(11.0f, s),
					ui->auth_user_input[0] ? T->txt_r : T->mut_r, ui->auth_user_input[0] ? T->txt_g : T->mut_g,
					ui->auth_user_input[0] ? T->txt_b : T->mut_b, 255, P.c_in_user.w - 16.0f * s);

				fs_art_draw_glass_panel(art, P.c_in_code.x, P.c_in_code.y, P.c_in_code.w, P.c_in_code.h, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 245,
					ui->auth_focus == 4 ? 34 : T->border_r, ui->auth_focus == 4 ? 197 : T->border_g,
					ui->auth_focus == 4 ? 94 : T->border_b, 220, ui->auth_focus == 4);
				fs_art_draw_text(art, FS_FONT_BOLD,
					ui->auth_code_input[0] ? ui->auth_code_input : "6-Digit Code...",
					P.c_in_code.x + 8.0f * s, P.c_in_code.y + 8.0f * s, lu_px(11.0f, s),
					ui->auth_code_input[0] ? 52 : T->mut_r, ui->auth_code_input[0] ? 211 : T->mut_g,
					ui->auth_code_input[0] ? 153 : T->mut_b, 255, P.c_in_code.w - 16.0f * s);

				fs_art_draw_glass_panel(art, P.c_in_pass.x, P.c_in_pass.y, P.c_in_pass.w, P.c_in_pass.h, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 245,
					ui->auth_focus == 2 ? 245 : T->border_r, ui->auth_focus == 2 ? 166 : T->border_g,
					ui->auth_focus == 2 ? 35 : T->border_b, 220, ui->auth_focus == 2);
				fs_art_draw_text(art, FS_FONT_REGULAR,
					masked[0] ? masked : "New Password (reset)...",
					P.c_in_pass.x + 8.0f * s, P.c_in_pass.y + 8.0f * s, lu_px(11.0f, s),
					masked[0] ? T->txt_r : T->mut_r, masked[0] ? T->txt_g : T->mut_g,
					masked[0] ? T->txt_b : T->mut_b, 255, P.c_in_pass.w - 16.0f * s);

				fs_art_button(art, P.btn_gen_code.x, P.btn_gen_code.y, P.btn_gen_code.w, P.btn_gen_code.h,
					gen_lbl, pt_in_rc(mx, my, &P.btn_gen_code), 1, 34, 197, 94, lu_px(10.0f, s));
				fs_art_pill_button(art, P.btn_copy_dev_code.x, P.btn_copy_dev_code.y, P.btn_copy_dev_code.w, P.btn_copy_dev_code.h,
					"COPY", pt_in_rc(mx, my, &P.btn_copy_dev_code), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
				fs_art_button(art, P.btn_code_login.x, P.btn_code_login.y, P.btn_code_login.w, P.btn_code_login.h,
					"LOGIN CODE", pt_in_rc(mx, my, &P.btn_code_login), 1, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
				fs_art_button(art, P.btn_code_reset.x, P.btn_code_reset.y, P.btn_code_reset.w, P.btn_code_reset.h,
					"RESET PW", pt_in_rc(mx, my, &P.btn_code_reset), 1, 245, 166, 35, lu_px(10.0f, s));
			}
			else
			{
				/* Username & Password inputs */
				fs_art_draw_glass_panel(art, P.in_user.x, P.in_user.y, P.in_user.w, P.in_user.h, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 245,
					ui->auth_focus == 1 ? T->pri_r : T->border_r, ui->auth_focus == 1 ? T->pri_g : T->border_g,
					ui->auth_focus == 1 ? T->pri_b : T->border_b, 220, ui->auth_focus == 1);
				fs_art_draw_text(art, FS_FONT_REGULAR,
					ui->auth_user_input[0] ? ui->auth_user_input : "HaloStats Username...",
					P.in_user.x + 10.0f * s, P.in_user.y + 8.0f * s, lu_px(12.0f, s),
					ui->auth_user_input[0] ? T->txt_r : T->mut_r, ui->auth_user_input[0] ? T->txt_g : T->mut_g,
					ui->auth_user_input[0] ? T->txt_b : T->mut_b, 255, P.in_user.w - 20.0f * s);

				fs_art_draw_glass_panel(art, P.in_pass.x, P.in_pass.y, P.in_pass.w, P.in_pass.h, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 245,
					ui->auth_focus == 2 ? T->pri_r : T->border_r, ui->auth_focus == 2 ? T->pri_g : T->border_g,
					ui->auth_focus == 2 ? T->pri_b : T->border_b, 220, ui->auth_focus == 2);
				fs_art_draw_text(art, FS_FONT_REGULAR,
					masked[0] ? masked : "Password...",
					P.in_pass.x + 10.0f * s, P.in_pass.y + 8.0f * s, lu_px(12.0f, s),
					masked[0] ? T->txt_r : T->mut_r, masked[0] ? T->txt_g : T->mut_g,
					masked[0] ? T->txt_b : T->mut_b, 255, P.in_pass.w - 20.0f * s);

				if (ui->auth_register_mode)
				{
					fs_art_draw_glass_panel(art, P.in_prof.x, P.in_prof.y, P.in_prof.w, P.in_prof.h, 8.0f * s,
						T->surf_r, T->surf_g, T->surf_b, 245,
						ui->auth_focus == 3 ? 245 : T->border_r, ui->auth_focus == 3 ? 166 : T->border_g,
						ui->auth_focus == 3 ? 35 : T->border_b, 220, ui->auth_focus == 3);
					fs_art_draw_text(art, FS_FONT_REGULAR,
						ui->auth_prof_input[0] ? ui->auth_prof_input : "Display Tag...",
						P.in_prof.x + 10.0f * s, P.in_prof.y + 8.0f * s, lu_px(12.0f, s),
						ui->auth_prof_input[0] ? T->txt_r : T->mut_r, ui->auth_prof_input[0] ? T->txt_g : T->mut_g,
						ui->auth_prof_input[0] ? T->txt_b : T->mut_b, 255, P.in_prof.w - 20.0f * s);
					fs_art_button(art, P.btn_auth_submit.x, P.btn_auth_submit.y, P.btn_auth_submit.w, P.btn_auth_submit.h,
						live->auth_busy ? "CONNECTING..." : "CREATE & LINK PC",
						pt_in_rc(mx, my, &P.btn_auth_submit), 1, 245, 166, 35, lu_px(11.5f, s));
				}
				else
				{
					fs_art_button(art, ax, P.in_prof.y, aw, P.btn_auth_submit.h,
						live->auth_busy ? "SIGNING IN & LINKING THIS PC..." : "SIGN IN & AUTO-LINK THIS PC",
						pt_in(mx, my, ax, P.in_prof.y, aw, P.btn_auth_submit.h), 1, T->pri_r, T->pri_g, T->pri_b, lu_px(11.5f, s));
				}
			}
		}

		fs_art_draw_text(art, FS_FONT_REGULAR,
			live->auth_feedback[0]
				? live->auth_feedback
				: "Tip: Same HaloStats.cc account links across PCs. Original PC stats also restore via HW ID.",
			ax, ay + P.auth_h - floorf(26.0f * s), lu_px(11.0f, s),
			live->auth_feedback[0] ? (live->auth_feedback_ok ? 52 : 251) : T->sec_r,
			live->auth_feedback[0] ? (live->auth_feedback_ok ? 211 : 113) : T->sec_g,
			live->auth_feedback[0] ? (live->auth_feedback_ok ? 153 : 133) : T->sec_b,
			255, aw);
	}

	/* Right Column: Dynamic 4-Game Gamerscore Breakdown */
	fs_art_draw_glass_panel(art, P.right_x, L->cy, P.right_w, L->ch, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 195, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "FIRST-PARTY SUITE GAMERSCORE (4 x 1,000 G)",
		P.right_x + floorf(16.0f * s), L->cy + floorf(12.0f * s), lu_px(13.5f, s), 245, 166, 35, 255, P.right_w - floorf(32.0f * s));
	{
		static const char *const k_gnames[4] = { "FaberCE", "OpenForge Studio", "Halo SPV3", "Stubbs the Zombie" };
		static const char *const k_gsub[4] = { "Multiplayer Forge & Firefight", "Map Studio & Campaigns", "SPV3 Campaign (Net v14)", "Confluence Engine (Net v12)" };
		static const unsigned char g_c[4][3] = { {56, 189, 248}, {245, 166, 35}, {167, 139, 250}, {34, 197, 94} };
		float cards_top = L->cy + floorf(44.0f * s);
		float cards_bot = P.btn_jump_games.y - floorf(12.0f * s);
		float gap = floorf(8.0f * s);
		float card_h = floorf((cards_bot - cards_top - gap * 3.0f) / 4.0f);
		float bx = P.right_x + floorf(16.0f * s), bw = P.right_w - floorf(32.0f * s);

		for (i = 0; i < 4; i++)
		{
			float ry = cards_top + (float)i * (card_h + gap);
			int gs = live->stats.games[i].gamerscore;
			float gp = (float)gs / 1000.0f;
			if (gp < 0.0f) gp = 0.0f;
			if (gp > 1.0f) gp = 1.0f;

			fs_art_draw_glass_panel(art, bx, ry, bw, card_h, 9.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 232, g_c[i][0], g_c[i][1], g_c[i][2], 145, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, k_gnames[i], bx + 12.0f * s, ry + floorf(7.0f * s),
				lu_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, bw - 128.0f * s);
			snprintf(line, sizeof(line), "%d / 1,000 G", gs);
			fs_art_draw_text_right(art, FS_FONT_BOLD, line, bx + bw - 12.0f * s, ry + floorf(8.0f * s),
				lu_px(12.5f, s), g_c[i][0], g_c[i][1], g_c[i][2], 255, 114.0f * s);
			fs_art_draw_text(art, FS_FONT_REGULAR, k_gsub[i], bx + 12.0f * s, ry + floorf(26.0f * s),
				lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, bw - 24.0f * s);
			fs_art_draw_rounded_box(art, bx + 12.0f * s, ry + card_h - floorf(14.0f * s), bw - 24.0f * s, floorf(6.0f * s),
				3.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 240);
			if (gs > 0)
			{
				fs_art_draw_rounded_box(art, bx + 12.0f * s, ry + card_h - floorf(14.0f * s),
					(bw - 24.0f * s) * gp, floorf(6.0f * s), 3.0f * s, g_c[i][0], g_c[i][1], g_c[i][2], 255);
			}
		}
	}

	fs_art_button(art, P.btn_jump_games.x, P.btn_jump_games.y, P.btn_jump_games.w, P.btn_jump_games.h,
		"JUMP TO GAMES", pt_in_rc(mx, my, &P.btn_jump_games), 1, 245, 166, 35, lu_px(11.5f, s));
	fs_art_button(art, P.btn_full_prof.x, P.btn_full_prof.y, P.btn_full_prof.w, P.btn_full_prof.h,
		"FULL PROFILE [F1]", pt_in_rc(mx, my, &P.btn_full_prof), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.5f, s));
}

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
		int hov = pt_in_rc(mx, my, &C->swatch[i]);
		fs_cosmetics_color_rgb(i, &cr, &cg, &cb);
		fs_art_draw_rounded_box(art, C->swatch[i].x, C->swatch[i].y, C->swatch[i].w, C->swatch[i].h, 4.0f, cr, cg, cb, 255);
		fs_art_draw_rounded_outline(art, C->swatch[i].x, C->swatch[i].y, C->swatch[i].w, C->swatch[i].h, 4.0f,
			sel ? 255 : (hov ? T->sec_r : T->border_r),
			sel ? 255 : (hov ? T->sec_g : T->border_g),
			sel ? 255 : (hov ? T->sec_b : T->border_b),
			sel ? 255 : 190);
	}
}

static void render_customize_tab(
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
	static const char *const k_tabs[4] = { "1. EMBLEMS", "2. NAMEPLATES", "3. ARMOR & CLAN", "4. SEASONS" };
	char line[256];
	int i;
	int disp_np = ((ui->custom_subtab == 1 || ui->custom_subtab == 3) && ui->np_preview_id >= 0) ? ui->np_preview_id : c->nameplate;
	const struct fs_pack_nameplate *disp_pack = fs_cosmetics_find_pack_np(disp_np);
	int disp_locked = (disp_np >= FS_NAMEPLATE_STOCK_COUNT && !fs_faberlive_np_is_unlocked(live, disp_np));

	compute_custom_boxes(L, &C, ui->custom_subtab);

	for (i = 0; i < 4; i++)
	{
		fs_art_pill_button(art, C.subtab[i].x, C.subtab[i].y, C.subtab[i].w, C.subtab[i].h,
			k_tabs[i], pt_in_rc(mx, my, &C.subtab[i]), ui->custom_subtab == i,
			T->pri_r, T->pri_g, T->pri_b, lu_px(11.0f, s));
	}
	fs_art_button(art, C.btn_save.x, C.btn_save.y, C.btn_save.w, C.btn_save.h,
		c->dirty_local ? "SAVE & SYNC*" : "SAVE & SYNC",
		pt_in_rc(mx, my, &C.btn_save), 1,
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
			disp_locked ? 245 : 245, disp_locked ? 166 : 166, disp_locked ? 35 : 35, 200, 1);
		if (cos_ctx)
			fs_cosmetics_draw_nameplate(cos_ctx, disp_np, px + 2.0f, py + 2.0f, pw - 4.0f, ph - 4.0f, disp_locked ? 210 : 250);
		fs_art_fill_rect(art->renderer, px + 2.0f, py + 2.0f, pw - 4.0f, ph - 4.0f, 6, 12, 24, 58);
		if (cos_ctx)
		{
			fs_cosmetics_draw_emblem(cos_ctx, c->fg, c->bg, c->secondary_layer,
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
				disp_locked ? "SEASONAL PREVIEW  |  LOCKED" : sub_note,
				px + ems + 18.0f * s, py + 39.0f * s, lu_px(10.5f, s),
				disp_locked ? 56 : 166, disp_locked ? 189 : 234, disp_locked ? 248 : 255, 255, pw - ems - 26.0f * s);
		}

		snprintf(line, sizeof(line), "%s  |  BG: %s", fs_cosmetics_fg_name(c->fg), fs_cosmetics_bg_name(c->bg));
		fs_art_draw_text(art, FS_FONT_BOLD, line, px, py + ph + floorf(8.0f * s), lu_px(12.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw);
		if (disp_pack)
			snprintf(line, sizeof(line), "NP: %s (%s - %d cR)", fs_cosmetics_nameplate_name(disp_np), disp_pack->category, disp_pack->cost_cr);
		else
			snprintf(line, sizeof(line), "NP: %s", fs_cosmetics_nameplate_name(disp_np));
		fs_art_draw_text(art, FS_FONT_REGULAR, line, px, py + ph + floorf(26.0f * s), lu_px(11.5f, s),
			disp_locked ? 245 : T->mut_r, disp_locked ? 166 : T->mut_g, disp_locked ? 35 : T->mut_b, 255, pw);

		if (ui->custom_subtab == 0)
		{
			static const char *const k_cslot[3] = { "PRIMARY", "SECOND", "BG COL" };
			int active_col = (ui->emblem_color_slot == 0) ? c->primary_color
				: (ui->emblem_color_slot == 1 ? c->secondary_color : c->background_color);
			for (i = 0; i < 3; i++)
			{
				fs_art_pill_button(art, C.em_slot_btn[i].x, C.em_slot_btn[i].y, C.em_slot_btn[i].w, C.em_slot_btn[i].h,
					k_cslot[i], pt_in_rc(mx, my, &C.em_slot_btn[i]), ui->emblem_color_slot == i, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
			}
			render_color_swatches(art, &C, active_col, mx, my);

			/* Background & Secondary Detail */
			fs_art_button(art, C.bg_prev.x, C.bg_prev.y, C.bg_prev.w, C.bg_prev.h, "<",
				pt_in_rc(mx, my, &C.bg_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));
			snprintf(line, sizeof(line), "BG: %s (%d/%d)", fs_cosmetics_bg_name(c->bg), c->bg + 1, FS_EMBLEM_BG_COUNT);
			fs_art_draw_glass_panel(art, C.bg_prev.x + C.bg_prev.w + 6.0f * s, C.bg_prev.y,
				pw - (C.bg_prev.w + 6.0f * s) * 2.0f, C.bg_prev.h, 7.0f * s, T->surf_r, T->surf_g, T->surf_b, 240, T->border_r, T->border_g, T->border_b, 180, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, line, C.bg_prev.x + C.bg_prev.w + 14.0f * s, C.bg_prev.y + 6.0f * s,
				lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - (C.bg_prev.w + 12.0f * s) * 2.0f);
			fs_art_button(art, C.bg_next.x, C.bg_next.y, C.bg_next.w, C.bg_next.h, ">",
				pt_in_rc(mx, my, &C.bg_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));

			fs_art_pill_button(art, C.sec_tog.x, C.sec_tog.y, C.sec_tog.w, C.sec_tog.h,
				c->secondary_layer ? "DETAIL LAYER: ON" : "DETAIL LAYER: OFF",
				pt_in_rc(mx, my, &C.sec_tog), c->secondary_layer, 34, 197, 94, lu_px(11.0f, s));
		}
		else if (ui->custom_subtab == 1)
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
					pt_in_rc(mx, my, &C.btn_unlock), afford,
					afford ? 34 : 100, afford ? 197 : 116, afford ? 94 : 139, lu_px(11.5f, s));
				fs_art_pill_button(art, C.btn_back_eq.x, C.btn_back_eq.y, C.btn_back_eq.w, C.btn_back_eq.h,
					"BACK TO EQUIPPED", pt_in_rc(mx, my, &C.btn_back_eq), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
				fs_art_draw_text(art, FS_FONT_REGULAR, live->seasons.status_msg,
					px, C.btn_back_eq.y + floorf(38.0f * s), lu_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
			}
			else
			{
				snprintf(line, sizeof(line), "HUD NAMEPLATE DISPLAY: %s", c->nameplate_enabled ? "ON" : "OFF");
				fs_art_pill_button(art, C.np_disp_tog.x, C.np_disp_tog.y, C.np_disp_tog.w, C.np_disp_tog.h,
					line, pt_in_rc(mx, my, &C.np_disp_tog), c->nameplate_enabled, 34, 197, 94, lu_px(11.0f, s));
				snprintf(line, sizeof(line), "HUD CORNER: %s", fs_cosmetics_corner_name(c->nameplate_corner));
				fs_art_pill_button(art, C.np_corner_btn.x, C.np_corner_btn.y, C.np_corner_btn.w, C.np_corner_btn.h,
					line, pt_in_rc(mx, my, &C.np_corner_btn), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.0f, s));

				fs_art_button(art, C.ctry_prev.x, C.ctry_prev.y, C.ctry_prev.w, C.ctry_prev.h, "<",
					pt_in_rc(mx, my, &C.ctry_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));
				snprintf(line, sizeof(line), "Flag: %s", fs_cosmetics_country_name(c->country_idx));
				fs_art_draw_glass_panel(art, C.ctry_prev.x + C.ctry_prev.w + 6.0f * s, C.ctry_prev.y,
					pw - (C.ctry_prev.w + 6.0f * s) * 2.0f, C.ctry_prev.h, 7.0f * s, T->surf_r, T->surf_g, T->surf_b, 240, T->border_r, T->border_g, T->border_b, 180, 0);
				fs_art_draw_text(art, FS_FONT_BOLD, line, C.ctry_prev.x + C.ctry_prev.w + 14.0f * s, C.ctry_prev.y + 6.0f * s,
					lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - (C.ctry_prev.w + 12.0f * s) * 2.0f);
				fs_art_button(art, C.ctry_next.x, C.ctry_next.y, C.ctry_next.w, C.ctry_next.h, ">",
					pt_in_rc(mx, my, &C.ctry_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));
			}

			fs_art_draw_text(art, FS_FONT_REGULAR,
				"Syncs across FaberOnline, FaberCE, OpenForge, SPV3 & Stubbs scoreboards.",
				px, C.body_y + C.body_h - floorf(28.0f * s), lu_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
		}
		else if (ui->custom_subtab == 2)
		{
			int preset = (c->armor_species == 1) ? c->elite_preset : c->spartan_preset;
			const char *pname = (c->armor_species == 1)
				? fs_cosmetics_elite_preset_name(preset)
				: fs_cosmetics_spartan_preset_name(preset);

			fs_art_pill_button(art, C.sp_spartan.x, C.sp_spartan.y, C.sp_spartan.w, C.sp_spartan.h,
				"SPARTAN-II", pt_in_rc(mx, my, &C.sp_spartan), c->armor_species == 0, 56, 189, 248, lu_px(11.0f, s));
			fs_art_pill_button(art, C.sp_elite.x, C.sp_elite.y, C.sp_elite.w, C.sp_elite.h,
				"SANGHEILI ELITE", pt_in_rc(mx, my, &C.sp_elite), c->armor_species == 1, 167, 139, 250, lu_px(11.0f, s));

			fs_art_button(art, C.preset_prev.x, C.preset_prev.y, C.preset_prev.w, C.preset_prev.h, "<",
				pt_in_rc(mx, my, &C.preset_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));
			fs_art_draw_glass_panel(art, C.preset_prev.x + C.preset_prev.w + 6.0f * s, C.preset_prev.y,
				pw - (C.preset_prev.w + 6.0f * s) * 2.0f, C.preset_prev.h, 7.0f * s, T->surf_r, T->surf_g, T->surf_b, 240, T->border_r, T->border_g, T->border_b, 180, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, pname, C.preset_prev.x + C.preset_prev.w + 14.0f * s, C.preset_prev.y + 6.0f * s,
				lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - (C.preset_prev.w + 12.0f * s) * 2.0f);
			fs_art_button(art, C.preset_next.x, C.preset_next.y, C.preset_next.w, C.preset_next.h, ">",
				pt_in_rc(mx, my, &C.preset_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(13.0f, s));

			fs_art_draw_text(art, FS_FONT_BOLD, "CLAN TAG (MAX 4 CHARS, CLICK TO EDIT):",
				px, C.clan_in.y - floorf(18.0f * s), lu_px(10.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, pw);
			fs_art_draw_glass_panel(art, C.clan_in.x, C.clan_in.y, C.clan_in.w, C.clan_in.h, 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 245,
				ui->editing_clan ? 245 : T->border_r, ui->editing_clan ? 166 : T->border_g, ui->editing_clan ? 35 : T->border_b, 220, ui->editing_clan);
			{
				const char *show = ui->editing_clan
					? (ui->clan_input[0] ? ui->clan_input : "Type 1-4 chars + Enter...")
					: (c->clan_tag[0] ? c->clan_tag : "(None - click to set clan tag)");
				fs_art_draw_text(art, FS_FONT_BOLD, show, C.clan_in.x + 12.0f * s, C.clan_in.y + 8.0f * s,
					lu_px(12.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, C.clan_in.w - 24.0f * s);
			}
			fs_art_draw_text(art, FS_FONT_REGULAR,
				"Xbox Elite models auto-extract inside FaberCE from stock donor maps.",
				px, C.body_y + C.body_h - floorf(30.0f * s), lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw);
		}
		else
		{
			/* 4. SEASONS Left Column: Unlock Action (if previewing locked) + Active Season Card + Wallet */
			const struct fs_cosmetic_pack *pk = fs_cosmetics_pack_get(0);
			int s1_total = pk ? pk->item_count : 57;
			int s1_owned = live->seasons.unlocked_count;
			float sy = C.np_disp_tog.y;
			float pct = s1_total > 0 ? (float)s1_owned / (float)s1_total : 0.0f;
			if (pct > 1.0f) pct = 1.0f;

			if (disp_locked && disp_pack)
			{
				int afford = (live->seasons.credits_balance >= disp_pack->cost_cr);
				if (afford)
					snprintf(line, sizeof(line), "UNLOCK %s (%d cR)", disp_pack->name, disp_pack->cost_cr);
				else
					snprintf(line, sizeof(line), "NEED %d MORE cR", disp_pack->cost_cr - live->seasons.credits_balance);
				fs_art_button(art, px, sy, pw, floorf(30.0f * s), live->seasons.busy ? "UNLOCKING..." : line,
					pt_in(mx, my, px, sy, pw, floorf(30.0f * s)), afford,
					afford ? 34 : 100, afford ? 197 : 116, afford ? 94 : 139, lu_px(10.5f, s));
				sy += floorf(36.0f * s);
			}

			/* Season 1 Progress Box */
			fs_art_draw_glass_panel(art, px, sy, pw, floorf(84.0f * s), 9.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 240, 245, 166, 35, 180, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, "SEASON 1: CE ARCHIVES", px + 10.0f * s, sy + 8.0f * s,
				lu_px(11.5f, s), 245, 166, 35, 255, pw - 96.0f * s);
			fs_art_draw_text_right(art, FS_FONT_BOLD, "NEVER EXPIRES", px + pw - 10.0f * s, sy + 9.0f * s,
				lu_px(9.5f, s), 52, 211, 153, 255, 86.0f * s);
			snprintf(line, sizeof(line), "%d / %d Unlocked  |  Library & Terminals", s1_owned, s1_total);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, px + 10.0f * s, sy + 27.0f * s,
				lu_px(10.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
			fs_art_draw_rounded_box(art, px + 10.0f * s, sy + 46.0f * s, pw - 20.0f * s, floorf(7.0f * s), 3.5f * s,
				T->chrome_r, T->chrome_g, T->chrome_b, 235);
			if (s1_owned > 0)
			{
				fs_art_draw_visor_bar(art, px + 11.0f * s, sy + 47.0f * s,
					(pw - 22.0f * s) * pct < 10.0f * s ? 10.0f * s : (pw - 22.0f * s) * pct, floorf(5.0f * s), 245, 166, 35, 255);
			}
			fs_art_draw_text(art, FS_FONT_REGULAR, "Next Drops: S2 Armor & Visors  |  S3 Mythic FX",
				px + 10.0f * s, sy + 61.0f * s, lu_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw - 20.0f * s);
			sy += floorf(92.0f * s);

			/* Credits Balance & Earn Guide Box */
			if (sy + floorf(88.0f * s) < C.btn_season_sync.y)
			{
				float wh = C.btn_season_sync.y - sy - floorf(8.0f * s);
				fs_art_draw_glass_panel(art, px, sy, pw, wh, 9.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 238, 56, 189, 248, 175, 0);
				snprintf(line, sizeof(line), "%d cR", live->seasons.credits_balance);
				fs_art_draw_text(art, FS_FONT_HALO, line, px + 10.0f * s, sy + 8.0f * s,
					lu_px(18.0f, s), 245, 166, 35, 255, pw * 0.55f);
				snprintf(line, sizeof(line), "Earned %d", live->seasons.lifetime_earned);
				fs_art_draw_text_right(art, FS_FONT_REGULAR, line, px + pw - 10.0f * s, sy + 11.0f * s,
					lu_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw * 0.42f);
				fs_art_draw_text(art, FS_FONT_REGULAR, "Earn: Challenges +50 | Rank +100 | 50G +25 | Match +15",
					px + 10.0f * s, sy + 36.0f * s, lu_px(9.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 20.0f * s);
				if (wh >= floorf(74.0f * s))
				{
					fs_art_draw_text(art, FS_FONT_REGULAR, live->seasons.status_msg,
						px + 10.0f * s, sy + 54.0f * s, lu_px(9.5f, s),
						live->seasons.status_ok ? 52 : 251, live->seasons.status_ok ? 211 : 113, live->seasons.status_ok ? 153 : 133, 255, pw - 20.0f * s);
				}
			}

			fs_art_button(art, C.btn_season_sync.x, C.btn_season_sync.y, C.btn_season_sync.w, C.btn_season_sync.h,
				live->seasons.busy ? "SYNCING..." : "SYNC CREDITS & SEASON WALLET",
				pt_in_rc(mx, my, &C.btn_season_sync), 0, 56, 189, 248, lu_px(10.5f, s));
		}
	}

	/* Right Panel */
	fs_art_draw_glass_panel(art, C.right_x, C.body_y, C.right_w, C.body_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, T->border_r, T->border_g, T->border_b, 195, 0);

	if (ui->custom_subtab == 0)
	{
		static const char *const k_efilt[3] = { "ALL (164)", "HALO 3 (47)", "HALO 4 (117)" };
		int ids[FS_EMBLEM_FG_COUNT], total, per_page = 32, pages, pg, cols = 8, rows = 4;
		float gap = floorf(7.0f * s);
		float cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
		float ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);

		total = collect_emblem_ids(ui->emblem_filter, ids);
		pages = (total + per_page - 1) / per_page;
		pg = ui->emblem_page;
		if (pg >= pages) pg = pages - 1;
		if (pg < 0) pg = 0;

		for (i = 0; i < 3; i++)
		{
			fs_art_pill_button(art, C.filt[i].x, C.filt[i].y, C.filt[i].w, C.filt[i].h, k_efilt[i],
				pt_in_rc(mx, my, &C.filt[i]), ui->emblem_filter == i, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
		}
		fs_art_button(art, C.page_prev.x, C.page_prev.y, C.page_prev.w, C.page_prev.h, "< PREV",
			pt_in_rc(mx, my, &C.page_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));
		snprintf(line, sizeof(line), "%d / %d", pg + 1, pages);
		fs_art_draw_text(art, FS_FONT_BOLD, line, C.page_prev.x + C.page_prev.w + 14.0f * s, C.page_prev.y + 5.0f * s,
			lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, 56.0f * s);
		fs_art_button(art, C.page_next.x, C.page_next.y, C.page_next.w, C.page_next.h, "NEXT >",
			pt_in_rc(mx, my, &C.page_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, s));

		for (i = 0; i < per_page; i++)
		{
			int idx = pg * per_page + i;
			int col = i % cols, row = i / cols;
			float gx = C.grid_x + (float)col * (cw + gap);
			float gy = C.grid_y + (float)row * (ch + gap);
			int fg_id, sel, hov;
			float isz;
			if (idx >= total) break;
			fg_id = ids[idx];
			sel = (fg_id == c->fg);
			hov = pt_in(mx, my, gx, gy, cw, ch);
			fs_art_draw_glass_panel(art, gx, gy, cw, ch, 8.0f * s,
				sel ? T->surf_r : T->chrome_r, sel ? T->surf_g : T->chrome_g, sel ? T->surf_b : T->chrome_b, sel ? 245 : 225,
				sel ? 245 : (hov ? T->pri_r : T->border_r), sel ? 166 : (hov ? T->pri_g : T->border_g),
				sel ? 35 : (hov ? T->pri_b : T->border_b), sel ? 255 : 165, sel);
			isz = floorf((cw < ch - 18.0f * s ? cw : ch - 18.0f * s) - 8.0f * s);
			if (isz > 56.0f * s) isz = 56.0f * s;
			if (cos_ctx)
			{
				fs_cosmetics_draw_emblem(cos_ctx, fg_id, c->bg, c->secondary_layer,
					c->primary_color, c->secondary_color, c->background_color,
					gx + (cw - isz) * 0.5f, gy + 4.0f * s, isz, 255);
			}
			fs_art_draw_text(art, FS_FONT_REGULAR, fs_cosmetics_fg_name(fg_id),
				gx + 4.0f * s, gy + ch - floorf(16.0f * s), lu_px(9.5f, s),
				sel ? 245 : T->mut_r, sel ? 166 : T->mut_g, sel ? 35 : T->mut_b, 255, cw - 8.0f * s);
		}
	}
	else if (ui->custom_subtab == 1)
	{
		int pk_cnt = fs_cosmetics_pack_count();
		int tab_cnt = 1 + (pk_cnt > 3 ? 3 : pk_cnt);
		int pack_tab = (ui->np_pack_tab >= 0 && ui->np_pack_tab < tab_cnt) ? ui->np_pack_tab : 0;
		int ids[FS_MAX_PACK_NAMEPLATES], total, per_page = 10, pages, pg, cols = 2, rows = 5;
		float gap, cw, ch;
		static const char *const k_base_sub[4] = { "ALL (84)", "CORE (16)", "WEAPONS", "FLAGS/EV" };
		static const char *const k_pack_sub[4] = { "ALL", "LIBRARY", "TERMINALS", "OWNED" };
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
				pt_in_rc(mx, my, &C.pack_tab[i]), pack_tab == i,
				(i == 0) ? T->pri_r : 245, (i == 0) ? T->pri_g : 166, (i == 0) ? T->pri_b : 35, lu_px(10.0f, s));
		}

		total = collect_np_ids_for_pack(pack_tab, ui->np_filter, live, ids);
		pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
		pg = ui->np_page;
		if (pg >= pages) pg = pages - 1;
		if (pg < 0) pg = 0;

		fs_art_button(art, C.page_prev.x, C.page_prev.y, C.page_prev.w, C.page_prev.h, "< PREV",
			pt_in_rc(mx, my, &C.page_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
		snprintf(line, sizeof(line), "%d / %d", pg + 1, pages);
		fs_art_draw_text(art, FS_FONT_BOLD, line, C.page_prev.x + C.page_prev.w + 10.0f * s, C.page_prev.y + 5.0f * s,
			lu_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 50.0f * s);
		fs_art_button(art, C.page_next.x, C.page_next.y, C.page_next.w, C.page_next.h, "NEXT >",
			pt_in_rc(mx, my, &C.page_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));

		for (i = 0; i < 4; i++)
		{
			fs_art_pill_button(art, C.np_subfilt[i].x, C.np_subfilt[i].y, C.np_subfilt[i].w, C.np_subfilt[i].h,
				pack_tab == 0 ? k_base_sub[i] : k_pack_sub[i],
				pt_in_rc(mx, my, &C.np_subfilt[i]), ui->np_filter == i, T->pri_r, T->pri_g, T->pri_b, lu_px(9.5f, s));
		}
		if (pack_tab == 0)
			snprintf(line, sizeof(line), "STOCK: 84 / 84");
		else
		{
			const struct fs_cosmetic_pack *pk = fs_cosmetics_pack_get(pack_tab - 1);
			snprintf(line, sizeof(line), "SEASON %d: %d / %d UNLOCKED", pk ? pk->season_num : 1,
				live->seasons.unlocked_count, pk ? pk->item_count : 0);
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
			char badge[24];
			if (idx >= total) break;
			np_id = ids[idx];
			eq = (np_id == c->nameplate);
			prev = (np_id == ui->np_preview_id);
			locked = (np_id >= FS_NAMEPLATE_STOCK_COUNT && !fs_faberlive_np_is_unlocked(live, np_id));
			pinfo = fs_cosmetics_find_pack_np(np_id);
			hov = pt_in(mx, my, gx, gy, cw, ch);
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
				fs_cosmetics_draw_nameplate(cos_ctx, np_id, gx + 4.0f * s, gy + 4.0f * s, strip_w, strip_h, locked ? 150 : 255);
			info_x = gx + strip_w + floorf(8.0f * s);
			info_w = (gx + cw - floorf(6.0f * s)) - info_x;
			if (eq) snprintf(badge, sizeof(badge), "EQUIPPED");
			else if (locked && pinfo) snprintf(badge, sizeof(badge), "%d cR", pinfo->cost_cr);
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
	else if (ui->custom_subtab == 2)
	{
		int slot_n = (c->armor_species == 1) ? 4 : 8;
		int max_p = (c->armor_species == 1) ? 2 : 4;
		static const char *const k_aclbl[3] = { "ARMOR PRIMARY", "ARMOR SECOND", "VISOR / PLASMA" };
		int acol = (ui->armor_color_slot == 0) ? c->armor_primary
			: (ui->armor_color_slot == 1 ? c->armor_secondary : c->armor_visor);

		fs_art_draw_text(art, FS_FONT_BOLD, "MODULAR ARMOR REGION PERMUTATIONS (CLICK TO CYCLE):",
			C.grid_x, C.body_y + floorf(14.0f * s), lu_px(12.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, C.grid_w);

		for (i = 0; i < slot_n; i++)
		{
			const SDL_FRect *rc = &C.ar_slots[i];
			int hov = pt_in_rc(mx, my, rc);
			int perm = c->armor_regions[i] % max_p;
			fs_art_draw_glass_panel(art, rc->x, rc->y, rc->w, rc->h, 8.0f * s,
				hov ? T->surf_r : T->chrome_r, hov ? T->surf_g : T->chrome_g, hov ? T->surf_b : T->chrome_b, 232,
				hov ? T->pri_r : T->border_r, hov ? T->pri_g : T->border_g, hov ? T->pri_b : T->border_b, 190, hov);
			fs_art_draw_text(art, FS_FONT_BOLD, fs_cosmetics_armor_slot_name(c->armor_species, i),
				rc->x + 12.0f * s, rc->y + 11.0f * s, lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, rc->w - 94.0f * s);
			snprintf(line, sizeof(line), "PERM %d/%d", perm + 1, max_p);
			fs_art_draw_text_right(art, FS_FONT_BOLD, line, rc->x + rc->w - 12.0f * s, rc->y + 11.0f * s,
				lu_px(11.5f, s), 245, 166, 35, 255, 76.0f * s);
		}

		for (i = 0; i < 3; i++)
		{
			fs_art_pill_button(art, C.ar_col_btn[i].x, C.ar_col_btn[i].y, C.ar_col_btn[i].w, C.ar_col_btn[i].h,
				k_aclbl[i], pt_in_rc(mx, my, &C.ar_col_btn[i]), ui->armor_color_slot == i, 245, 166, 35, lu_px(10.5f, s));
		}

		/* Right-aligned 9x2 swatch grid for Armor colors */
		{
			float sy = C.ar_col_btn[0].y + floorf(38.0f * s);
			float sgap = floorf(6.0f * s);
			float sw_cell = floorf((C.grid_w - sgap * 8.0f) / 9.0f);
			float sh_cell = floorf(32.0f * s);
			for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
			{
				int col = i % 9, row = i / 9;
				SDL_FRect sr = { C.grid_x + (float)col * (sw_cell + sgap), sy + (float)row * (sh_cell + sgap), sw_cell, sh_cell };
				unsigned char cr, cg, cb;
				int sel = (i == acol), hov = pt_in_rc(mx, my, &sr);
				fs_cosmetics_color_rgb(i, &cr, &cg, &cb);
				fs_art_draw_rounded_box(art, sr.x, sr.y, sr.w, sr.h, 5.0f, cr, cg, cb, 255);
				fs_art_draw_rounded_outline(art, sr.x, sr.y, sr.w, sr.h, 5.0f,
					sel ? 255 : (hov ? T->sec_r : T->border_r),
					sel ? 255 : (hov ? T->sec_g : T->border_g),
					sel ? 255 : (hov ? T->sec_b : T->border_b), sel ? 255 : 190);
			}
		}
	}
	else
	{
		static const char *const k_tfilt[6] = { "ALL", "T1:50", "T2:75", "T3:100", "T4:150", "T5:200" };
		int ids[FS_MAX_PACK_NAMEPLATES], total, per_page = 10, pages, pg, cols = 2, rows = 5;
		float gap, cw, ch;
		compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);

		for (i = 0; i < 6; i++)
		{
			fs_art_pill_button(art, C.tier_filt[i].x, C.tier_filt[i].y, C.tier_filt[i].w, C.tier_filt[i].h,
				k_tfilt[i], pt_in_rc(mx, my, &C.tier_filt[i]), ui->season_tier_filter == i,
				(i == 5) ? 56 : 245, (i == 5) ? 189 : 166, (i == 5) ? 248 : 35, lu_px(9.5f, s));
		}

		total = collect_season_ids(ui->season_tier_filter, ids);
		pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
		pg = ui->season_page;
		if (pg >= pages) pg = pages - 1;
		if (pg < 0) pg = 0;

		fs_art_button(art, C.page_prev.x, C.page_prev.y, C.page_prev.w, C.page_prev.h, "< PREV",
			pt_in_rc(mx, my, &C.page_prev), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
		snprintf(line, sizeof(line), "%d / %d", pg + 1, pages);
		fs_art_draw_text(art, FS_FONT_BOLD, line, C.page_prev.x + C.page_prev.w + 10.0f * s, C.page_prev.y + 5.0f * s,
			lu_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 50.0f * s);
		fs_art_button(art, C.page_next.x, C.page_next.y, C.page_next.w, C.page_next.h, "NEXT >",
			pt_in_rc(mx, my, &C.page_next), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));

		for (i = 0; i < per_page; i++)
		{
			int idx = pg * per_page + i;
			int col = i % cols, row = i / cols;
			float gx = C.grid_x + (float)col * (cw + gap);
			float gy = C.grid_y + (float)row * (ch + gap);
			int np_id, eq, prev, unl, hov;
			float bh;
			const struct fs_pack_nameplate *pinfo;
			char badge[24];
			if (idx >= total) break;
			np_id = ids[idx];
			eq = (np_id == c->nameplate);
			prev = (np_id == ui->np_preview_id);
			unl = fs_faberlive_np_is_unlocked(live, np_id);
			pinfo = fs_cosmetics_find_pack_np(np_id);
			hov = pt_in(mx, my, gx, gy, cw, ch);

			fs_art_draw_glass_panel(art, gx, gy, cw, ch, 7.0f * s,
				(eq || prev) ? T->surf_r : T->chrome_r, (eq || prev) ? T->surf_g : T->chrome_g, (eq || prev) ? T->surf_b : T->chrome_b, 232,
				eq ? 245 : (prev ? 56 : (hov ? T->pri_r : T->border_r)),
				eq ? 166 : (prev ? 189 : (hov ? T->pri_g : T->border_g)),
				eq ? 35 : (prev ? 248 : (hov ? T->pri_b : T->border_b)),
				(eq || prev) ? 255 : 175, eq || prev);
			{
				float strip_h = ch - floorf(8.0f * s);
				float strip_w = floorf(strip_h * 5.2f);
				float info_x, info_w;
				if (strip_w > cw - floorf(104.0f * s)) strip_w = cw - floorf(104.0f * s);
				if (cos_ctx)
					fs_cosmetics_draw_nameplate(cos_ctx, np_id, gx + 4.0f * s, gy + 4.0f * s, strip_w, strip_h, unl ? 255 : 170);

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
			(void)bh;
		}
	}
}

static void render_friends_tab(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float add_h = floorf(42.0f * s);
	float add_btn_w = floorf(146.0f * s);
	float req_h = (live->request_count > 0) ? floorf(56.0f * s) : 0.0f;
	float top_off = add_h + (req_h > 0.0f ? req_h + floorf(10.0f * s) : 0.0f) + floorf(12.0f * s);
	float half_w = floorf((L->cw - floorf(14.0f * s)) * 0.5f);
	float col_y = L->cy + top_off;
	float col_h = L->ch - top_off;
	int i;
	char hdr[96], line[180];

	fs_art_draw_glass_panel(art, L->cx, L->cy, L->cw - add_btn_w - 10.0f * s, add_h, 10.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 242,
		ui->friend_input_focus ? 34 : T->border_r, ui->friend_input_focus ? 197 : T->border_g,
		ui->friend_input_focus ? 94 : T->border_b, 220, ui->friend_input_focus);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		ui->friend_input[0] ? ui->friend_input : "Click here & enter Friend Code (FBR-XXXX) or Gamertag to add friend...",
		L->cx + floorf(14.0f * s), L->cy + floorf(12.0f * s), lu_px(13.0f, s),
		ui->friend_input[0] ? T->txt_r : T->mut_r, ui->friend_input[0] ? T->txt_g : T->mut_g,
		ui->friend_input[0] ? T->txt_b : T->mut_b, 255, L->cw - add_btn_w - floorf(38.0f * s));
	fs_art_button(art, L->cx + L->cw - add_btn_w, L->cy, add_btn_w, add_h, "ADD FRIEND",
		pt_in(mx, my, L->cx + L->cw - add_btn_w, L->cy, add_btn_w, add_h), 1, 34, 197, 94, lu_px(12.0f, s));

	if (live->request_count > 0)
	{
		float ry = L->cy + add_h + floorf(10.0f * s);
		const struct fs_friend_request *rq = &live->requests[0];
		fs_art_draw_glass_panel(art, L->cx, ry, L->cw, req_h, 10.0f * s, T->surf_r, T->surf_g, T->surf_b, 236, 34, 197, 94, 210, 0);
		snprintf(line, sizeof(line), "FRIEND REQUEST (%d): %s  [%s]", live->request_count, rq->gamertag, rq->friend_code);
		fs_art_draw_text(art, FS_FONT_BOLD, line, L->cx + 14.0f * s, ry + 18.0f * s, lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, L->cw - 246.0f * s);
		fs_art_button(art, L->cx + L->cw - 216.0f * s, ry + 11.0f * s, 98.0f * s, 32.0f * s, "ACCEPT",
			pt_in(mx, my, L->cx + L->cw - 216.0f * s, ry + 11.0f * s, 98.0f * s, 32.0f * s), 1, 34, 197, 94, lu_px(11.0f, s));
		fs_art_pill_button(art, L->cx + L->cw - 110.0f * s, ry + 11.0f * s, 96.0f * s, 32.0f * s, "DECLINE",
			pt_in(mx, my, L->cx + L->cw - 110.0f * s, ry + 11.0f * s, 96.0f * s, 32.0f * s), 0, 239, 68, 68, lu_px(11.0f, s));
	}

	/* Left: Friends List */
	fs_art_draw_glass_panel(art, L->cx, col_y, half_w, col_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236, 34, 197, 94, 165, 0);
	snprintf(hdr, sizeof(hdr), "MY FRIENDS (%d)", live->friend_count);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 16.0f * s, col_y + 12.0f * s, lu_px(14.0f, s), 34, 197, 94, 255, half_w - 32.0f * s);
	if (live->friend_count == 0)
	{
		snprintf(line, sizeof(line), "Your Friend Code: %s  -  Share it or add a Spartan above.", live->friend_code);
		draw_text_wrapped_2(art, FS_FONT_REGULAR, line, L->cx + 16.0f * s, col_y + 46.0f * s,
			lu_px(13.0f, s), T->mut_r, T->mut_g, T->mut_b, half_w - 32.0f * s, floorf(20.0f * s), NULL);
	}
	else
	{
		int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
		int start = ui->friends_scroll;
		if (start > live->friend_count - max_r) start = live->friend_count - max_r;
		if (start < 0) start = 0;
		for (i = 0; i < max_r && (start + i) < live->friend_count; i++)
		{
			const struct fs_friend_entry *fe = &live->friends[start + i];
			float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
			float rw = half_w - 28.0f * s;
			fs_art_draw_glass_panel(art, L->cx + 14.0f * s, ry, rw, 46.0f * s, 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 232,
				fe->online ? 34 : T->border_r, fe->online ? 197 : T->border_g, fe->online ? 94 : T->border_b, 170, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag[0] ? fe->gamertag : fe->player_id,
				L->cx + 26.0f * s, ry + 7.0f * s, lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - 114.0f * s);
			snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : (fe->online ? "fabersuite" : "offline"), fe->activity);
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				L->cx + 26.0f * s, ry + 25.0f * s, lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - 114.0f * s);
			fs_art_pill_button(art, L->cx + 14.0f * s + rw - 88.0f * s, ry + 10.0f * s, 78.0f * s, 26.0f * s, "CHAT",
				pt_in(mx, my, L->cx + 14.0f * s + rw - 88.0f * s, ry + 10.0f * s, 78.0f * s, 26.0f * s), 0, 167, 139, 250, lu_px(11.0f, s));
		}
	}

	/* Right: Online Spartans Roster */
	{
		float rx = L->cx + half_w + floorf(14.0f * s);
		int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
		fs_art_draw_glass_panel(art, rx, col_y, half_w, col_h, 12.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, T->pri_r, T->pri_g, T->pri_b, 165, 0);
		snprintf(hdr, sizeof(hdr), "ONLINE SPARTANS (%d)", live->online_count);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, rx + 16.0f * s, col_y + 12.0f * s, lu_px(14.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, half_w - 32.0f * s);
		if (live->online_player_count == 0)
		{
			snprintf(line, sizeof(line), "%s  [FABERSUITE]  %s", live->gamertag, live->game_detail);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, rx + 16.0f * s, col_y + 46.0f * s, lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, half_w - 32.0f * s);
		}
		else
		{
			int start = ui->online_scroll;
			if (start > live->online_player_count - max_r) start = live->online_player_count - max_r;
			if (start < 0) start = 0;
			for (i = 0; i < max_r && (start + i) < live->online_player_count; i++)
			{
				const struct fs_friend_entry *fe = &live->online_players[start + i];
				float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
				float rw = half_w - 28.0f * s;
				fs_art_draw_glass_panel(art, rx + 14.0f * s, ry, rw, 46.0f * s, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 232, T->pri_r, T->pri_g, T->pri_b, 145, 0);
				fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag[0] ? fe->gamertag : fe->player_id,
					rx + 26.0f * s, ry + 7.0f * s, lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - 114.0f * s);
				snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : "faberce", fe->activity);
				fs_art_draw_text(art, FS_FONT_REGULAR, line,
					rx + 26.0f * s, ry + 25.0f * s, lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - 114.0f * s);
				fs_art_pill_button(art, rx + 14.0f * s + rw - 88.0f * s, ry + 10.0f * s, 78.0f * s, 26.0f * s, "+ ADD",
					pt_in(mx, my, rx + 14.0f * s + rw - 88.0f * s, ry + 10.0f * s, 78.0f * s, 26.0f * s), 0, 34, 197, 94, lu_px(11.0f, s));
			}
		}
	}
}

static void render_games_tab(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float gap = floorf(12.0f * s);
	float foot_h = floorf(34.0f * s);
	float grid_h = L->ch - foot_h - floorf(10.0f * s);
	float cw = floorf((L->cw - gap * 3.0f) / 4.0f);
	float ch = floorf((grid_h - gap) * 0.5f);
	int i;
	char foot[256];

	for (i = 0; i < FS_ED_MANTLECS; i++)
	{
		const struct fs_edition_desc *ed = fs_editions_get(i);
		const struct fs_edition_runtime *r = &rt[i];
		int col = i % 4, row = i / 4;
		float gx = L->cx + (float)col * (cw + gap);
		float gy = L->cy + (float)row * (ch + gap);
		unsigned char ar, ag, ab;
		int is_running = (ui && ui->overlay_active && ui->overlay_ed_idx == i);
		int hov = pt_in(mx, my, gx, gy, cw, ch);
		int can_play = (r->exe_present && r->data_ready);
		const char *score_lbl = ed->is_external ? "External (Display Only)"
			: (i == FS_ED_XBOX ? "Unified Profile (Xbox)" : "1,000 G Scored");

		fs_art_edition_accent(i, &ar, &ag, &ab);
		fs_art_draw_glass_panel(art, gx, gy, cw, ch, 11.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 240,
			is_running ? 34 : (hov ? ar : T->border_r),
			is_running ? 197 : (hov ? ag : T->border_g),
			is_running ? 94 : (hov ? ab : T->border_b),
			is_running ? 255 : (hov ? 235 : 185), hov || is_running);
		if (art->card_art[i])
			fs_art_draw_cover_texture(art, art->card_art[i], gx + 2.0f, gy + 2.0f, cw - 4.0f, ch * 0.52f, 9.0f * s, 255, 255, 255, 240);
		fs_art_draw_vgrad(art, gx + 2.0f, gy + ch * 0.24f, cw - 4.0f, ch * 0.36f, T->panel_r, T->panel_g, T->panel_b, 20, 245);

		fs_art_draw_pill(art, gx + 10.0f * s, gy + 10.0f * s, floorf(120.0f * s), floorf(21.0f * s),
			is_running ? "RUNNING NOW" : r->status_label, T->chrome_r, T->chrome_g, T->chrome_b, 232,
			(is_running || can_play) ? 34 : 245, (is_running || can_play) ? 197 : 166, (is_running || can_play) ? 94 : 35, 210,
			(is_running || can_play) ? 134 : 253, (is_running || can_play) ? 239 : 224, (is_running || can_play) ? 172 : 120, 1, lu_px(9.5f, s));

		fs_art_draw_text(art, FS_FONT_BOLD, ed->title,
			gx + 12.0f * s, gy + ch * 0.53f, lu_px(14.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 24.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, score_lbl,
			gx + 12.0f * s, gy + ch * 0.53f + 22.0f * s, lu_px(11.0f, s), ar, ag, ab, 255, cw - 24.0f * s);
		fs_art_button(art, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s),
			is_running ? "RUNNING NOW" : ((ui && ui->overlay_active) ? "IN GAME" : (can_play ? "PLAY NOW" : "CONTENT SETUP")),
			pt_in(mx, my, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s)),
			is_running || can_play,
			is_running ? 34 : (can_play ? 34 : ar),
			is_running ? 197 : (can_play ? 197 : ag),
			is_running ? 94 : (can_play ? 94 : ab), lu_px(11.0f, s));
	}

	snprintf(foot, sizeof(foot),
		"GAME MAPS:  maps:%d  |  custom_maps:%d  |  mcc_maps:%d  |  yelo_maps:%d  |  spv3_maps:%d  |  stubbs_maps:%d",
		setup->xbox_maps_count, setup->custom_maps_count, setup->mcc_maps_count,
		setup->yelo_maps_count, setup->spv3_maps_count, setup->stubbs_maps_count);
	fs_art_draw_glass_panel(art, L->cx, L->cy + L->ch - foot_h, L->cw, foot_h, 9.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->pri_r, T->pri_g, T->pri_b, 145, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR, foot,
		L->cx + 14.0f * s, L->cy + L->ch - foot_h + floorf(9.0f * s), lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, L->cw - 28.0f * s);
}

static void render_stats_tab(
	struct fs_art_ctx *art,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float gap = floorf(12.0f * s);
	float bot_h = floorf(42.0f * s);
	float kh = floorf((L->ch - bot_h - floorf(26.0f * s)) * 0.28f);
	float mid_y = L->cy + kh * 2.0f + gap + floorf(12.0f * s);
	float mid_h = L->ch - (kh * 2.0f + gap + floorf(12.0f * s)) - bot_h - floorf(12.0f * s);
	float cw = floorf((L->cw - gap * 2.0f) / 3.0f);
	char vals[6][48], subs[6][64];
	static const char *const k_labels[6] = {
		"COMBINED GAMERSCORE", "CAREER PROGRESSION", "MATCHES & TIME",
		"ACHIEVEMENTS", "MEDALS & BEST SPREE", "RANKED RECORD"
	};
	static const unsigned char kc[6][3] = {
		{245, 166, 35}, {56, 189, 248}, {96, 165, 250},
		{34, 197, 94}, {167, 139, 250}, {56, 189, 248}
	};
	int i;

	snprintf(vals[0], sizeof(vals[0]), "%d / 4,000 G", live->stats.combined_gamerscore);
	snprintf(subs[0], sizeof(subs[0]), "4 First-Party Titles (1,000 G each)");

	snprintf(vals[1], sizeof(vals[1]), "%d XP", live->stats.career_xp);
	snprintf(subs[1], sizeof(subs[1]), "MCC Tour %d  |  Rank %d",
		live->stats.mcc_tour > 0 ? live->stats.mcc_tour : 1, live->stats.mcc_rank > 0 ? live->stats.mcc_rank : 1);

	snprintf(vals[2], sizeof(vals[2]), "%d Matches", live->stats.total_matches);
	snprintf(subs[2], sizeof(subs[2]), "%.1f Hours Logged  |  %d Assists",
		(double)live->stats.total_seconds / 3600.0, live->stats.total_assists);

	snprintf(vals[3], sizeof(vals[3]), "%d Unlocked", live->stats.achievements_unlocked);
	snprintf(subs[3], sizeof(subs[3]), "Positive-Progression Suite System");

	snprintf(vals[4], sizeof(vals[4]), "%d Medals", live->stats.total_medals);
	snprintf(subs[4], sizeof(subs[4]), "Best Killing Spree: %d", live->stats.best_spree);

	snprintf(vals[5], sizeof(vals[5]), "%dW - %dL", live->stats.ranked_wins, live->stats.ranked_losses);
	snprintf(subs[5], sizeof(subs[5]), "Ranked Skill Points: %d", live->stats.ranked_points);

	for (i = 0; i < 6; i++)
	{
		int col = i % 3, row = i / 3;
		float kx = L->cx + (float)col * (cw + gap);
		float ky = L->cy + (float)row * (kh + gap);
		fs_art_draw_glass_panel(art, kx, ky, cw, kh, 11.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 238, kc[i][0], kc[i][1], kc[i][2], 185, 0);
		fs_art_draw_visor_bar(art, kx + 14.0f * s, ky + 4.0f * s, cw - 28.0f * s, 2.5f * s, kc[i][0], kc[i][1], kc[i][2], 180);
		fs_art_draw_text(art, FS_FONT_BOLD, k_labels[i], kx + 16.0f * s, ky + 12.0f * s, lu_px(11.5f, s), kc[i][0], kc[i][1], kc[i][2], 255, cw - 32.0f * s);
		fs_art_draw_text(art, FS_FONT_BOLD, vals[i], kx + 16.0f * s, ky + 34.0f * s, lu_px(23.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 32.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, subs[i], kx + 16.0f * s, ky + kh - floorf(26.0f * s), lu_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, cw - 32.0f * s);
	}

	fs_art_draw_glass_panel(art, L->cx, mid_y, L->cw, mid_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236, T->pri_r, T->pri_g, T->pri_b, 170, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "PER-TITLE GAMERSCORE BREAKDOWN",
		L->cx + 16.0f * s, mid_y + 12.0f * s, lu_px(13.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, L->cw - 32.0f * s);
	{
		static const char *const k_gn[4] = { "FABERCE", "OPENFORGE", "HALO SPV3", "STUBBS" };
		static const char *const k_net[4] = { "Forge & Firefight", "Map Studio Tags", "SPV3 Net v14", "Confluence v12" };
		float bw = (L->cw - 32.0f * s - gap * 3.0f) / 4.0f;
		float by = mid_y + 40.0f * s;
		float bh = mid_h - 52.0f * s;
		for (i = 0; i < 4; i++)
		{
			float bx = L->cx + 16.0f * s + (float)i * (bw + gap);
			char gtxt[40];
			float pct = (float)live->stats.games[i].gamerscore / 1000.0f;
			if (pct < 0.0f) pct = 0.0f;
			if (pct > 1.0f) pct = 1.0f;
			snprintf(gtxt, sizeof(gtxt), "%d / 1,000 G", live->stats.games[i].gamerscore);
			fs_art_draw_glass_panel(art, bx, by, bw, bh, 9.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 232, T->border_r, T->border_g, T->border_b, 185, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, k_gn[i], bx + 12.0f * s, by + 10.0f * s, lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, bw - 24.0f * s);
			fs_art_draw_text(art, FS_FONT_BOLD, gtxt, bx + 12.0f * s, by + 31.0f * s, lu_px(15.0f, s), 245, 166, 35, 255, bw - 24.0f * s);
			if (bh > 84.0f * s)
				fs_art_draw_text(art, FS_FONT_REGULAR, k_net[i], bx + 12.0f * s, by + 54.0f * s, lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, bw - 24.0f * s);
			fs_art_draw_rounded_box(art, bx + 12.0f * s, by + bh - 16.0f * s, bw - 24.0f * s, 8.0f * s, 4.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 240);
			if (live->stats.games[i].gamerscore > 0)
				fs_art_draw_visor_bar(art, bx + 12.0f * s, by + bh - 16.0f * s, (bw - 24.0f * s) * pct, 8.0f * s, T->pri_r, T->pri_g, T->pri_b, 255);
		}
	}

	{
		float ay = L->cy + L->ch - bot_h + floorf(4.0f * s);
		fs_art_button(art, L->cx, ay, floorf(196.0f * s), floorf(36.0f * s), "REFRESH LIVE STATS",
			pt_in(mx, my, L->cx, ay, floorf(196.0f * s), floorf(36.0f * s)), 1, T->pri_r, T->pri_g, T->pri_b, lu_px(12.0f, s));
		fs_art_button(art, L->cx + floorf(208.0f * s), ay, floorf(276.0f * s), floorf(36.0f * s), "OPEN HALOSTATS.CC LEADERBOARD [F1]",
			pt_in(mx, my, L->cx + floorf(208.0f * s), ay, floorf(276.0f * s), floorf(36.0f * s)), 0, 245, 166, 35, lu_px(11.5f, s));
	}
}

static void render_chat_tab(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float room_h = floorf(30.0f * s);
	float left_w = floorf(L->cw * 0.71f);
	float right_x = L->cx + left_w + floorf(14.0f * s);
	float right_w = L->cw - left_w - floorf(14.0f * s);
	float chat_y = L->cy + room_h + floorf(12.0f * s);
	float input_h = floorf(38.0f * s);
	float log_h = L->ch - room_h - floorf(12.0f * s) - input_h - floorf(10.0f * s);
	float input_y = chat_y + log_h + floorf(10.0f * s);
	float send_w = floorf(108.0f * s);
	SDL_FRect room_rc[FS_ROOM_COUNT];
	int i;
	char hdr[112], line[260];

	compute_chat_room_pills(L, room_rc);
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(i);
		fs_art_pill_button(art, room_rc[i].x, room_rc[i].y, room_rc[i].w, room_rc[i].h, rm->short_label,
			pt_in_rc(mx, my, &room_rc[i]), i == live->selected_room, 167, 139, 250, lu_px(11.0f, s));
	}

	/* Left: Room Chat Log */
	fs_art_draw_glass_panel(art, L->cx, chat_y, left_w, log_h, 11.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, 167, 139, 250, 175, 0);
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(live->selected_room);
		float line_step = floorf(21.0f * s);
		float y_cur = chat_y + floorf(38.0f * s);
		float y_lim = chat_y + log_h - floorf(14.0f * s);
		int start = ui->chat_scroll;
		snprintf(hdr, sizeof(hdr), "ROOM %s   |   %d online", rm->label, live->online_count);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 16.0f * s, chat_y + 12.0f * s, lu_px(13.0f, s), 167, 139, 250, 255, left_w - 32.0f * s);
		if (live->message_count == 0)
			fs_art_draw_text(art, FS_FONT_REGULAR, "No messages in this room yet. Type below and press Enter to send!",
				L->cx + 16.0f * s, chat_y + 44.0f * s, lu_px(13.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, left_w - 32.0f * s);
		if (start < 0) start = 0;
		for (i = start; i < live->message_count && y_cur + line_step <= y_lim; i++)
		{
			int used = 1;
			snprintf(line, sizeof(line), "%s: %s", live->messages[i].sender_name, live->messages[i].body);
			draw_text_wrapped_2(art, FS_FONT_REGULAR, line, L->cx + 16.0f * s, y_cur, lu_px(13.0f, s),
				T->txt_r, T->txt_g, T->txt_b, left_w - 32.0f * s, line_step, &used);
			y_cur += (float)used * line_step + 3.0f * s;
		}
	}

	/* Chat Input & SEND */
	fs_art_draw_glass_panel(art, L->cx, input_y, left_w - send_w - 8.0f * s, input_h, 9.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 246, 167, 139, 250, 195, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		ui->chat_input[0] ? ui->chat_input : "Type message into active room (Enter to send)...",
		L->cx + 14.0f * s, input_y + 10.0f * s, lu_px(13.0f, s),
		ui->chat_input[0] ? T->txt_r : T->mut_r, ui->chat_input[0] ? T->txt_g : T->mut_g,
		ui->chat_input[0] ? T->txt_b : T->mut_b, 255, left_w - send_w - 32.0f * s);
	fs_art_button(art, L->cx + left_w - send_w, input_y, send_w, input_h, "SEND",
		pt_in(mx, my, L->cx + left_w - send_w, input_y, send_w, input_h), 1, 167, 139, 250, lu_px(12.0f, s));

	/* Right: Channel Roster */
	fs_art_draw_glass_panel(art, right_x, chat_y, right_w, L->ch - room_h - floorf(12.0f * s), 11.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236, T->pri_r, T->pri_g, T->pri_b, 160, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SPARTANS IN CHANNEL", right_x + 14.0f * s, chat_y + 12.0f * s, lu_px(13.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, right_w - 28.0f * s);
	if (live->online_player_count == 0)
	{
		snprintf(line, sizeof(line), "%s  [FABERSUITE]", live->gamertag);
		fs_art_draw_text(art, FS_FONT_REGULAR, line, right_x + 14.0f * s, chat_y + 42.0f * s, lu_px(12.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, right_w - 28.0f * s);
	}
	else
	{
		int shown = live->online_player_count > 12 ? 12 : live->online_player_count;
		for (i = 0; i < shown; i++)
		{
			const struct fs_friend_entry *fe = &live->online_players[i];
			snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : "faberce", fe->gamertag);
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				right_x + 14.0f * s, chat_y + 42.0f * s + (float)i * floorf(24.0f * s), lu_px(12.0f, s),
				T->txt_r, T->txt_g, T->txt_b, 255, right_w - 28.0f * s);
		}
	}
}

static void render_themes_tab(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_overlay_theme_mgr *ov_themes,
	const struct fs_config *cfg,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float top_h = floorf(38.0f * s);
	float row_h = floorf(66.0f * s);
	float list_y = L->cy + top_h + floorf(8.0f * s);
	float list_h = L->ch - top_h - floorf(8.0f * s);
	int count = ov_themes ? ov_themes->count : 0;
	int max_vis = (int)((list_h - 12.0f * s) / row_h);
	int start, i;
	char hdr[200];

	draw_live_panel(ui, ov_themes, art, FS_OV_BMP_CARD_BG, L->cx, L->cy, L->cw, top_h, 9.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 180, 0);
	snprintf(hdr, sizeof(hdr),
		"OVERLAY THEMES FOLDER (Suite\\OverlayThemes\\)  |  Active: %s  |  Applies strictly to [Alt+F1] Overlay",
		(cfg && cfg->overlay_theme[0]) ? cfg->overlay_theme : "Halo_CE_Classic");
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 12.0f * s, L->cy + 11.0f * s,
		lu_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, L->cw - floorf(300.0f * s));
	fs_art_pill_button(art, L->cx + L->cw - floorf(284.0f * s), L->cy + 5.0f * s, floorf(122.0f * s), floorf(28.0f * s),
		"RESCAN FOLDERS", pt_in(mx, my, L->cx + L->cw - floorf(284.0f * s), L->cy + 5.0f * s, floorf(122.0f * s), floorf(28.0f * s)),
		0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
	fs_art_pill_button(art, L->cx + L->cw - floorf(154.0f * s), L->cy + 5.0f * s, floorf(144.0f * s), floorf(28.0f * s),
		"OPEN THEMES FOLDER", pt_in(mx, my, L->cx + L->cw - floorf(154.0f * s), L->cy + 5.0f * s, floorf(144.0f * s), floorf(28.0f * s)),
		0, 236, 72, 153, lu_px(10.0f, s));

	draw_live_panel(ui, ov_themes, art, FS_OV_BMP_CARD_BG, L->cx, list_y, L->cw, list_h, 10.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 185, 0);
	if (count == 0)
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "No theme folders found in Suite\\OverlayThemes\\. Click OPEN THEMES FOLDER or RESCAN FOLDERS.",
			L->cx + 16.0f * s, list_y + 20.0f * s, lu_px(12.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, L->cw - 32.0f * s);
		return;
	}

	start = ui->themes_scroll;
	if (start > count - max_vis) start = count - max_vis;
	if (start < 0) start = 0;

	for (i = 0; i < max_vis && (start + i) < count; i++)
	{
		int tidx = start + i;
		const struct fs_overlay_theme_entry *th = fs_overlay_theme_get(ov_themes, tidx);
		float ry = list_y + 8.0f * s + (float)i * row_h;
		float rw = L->cw - 16.0f * s;
		float rh = row_h - 6.0f * s;
		int is_act = (ov_themes->active_idx == tidx);
		int hov = pt_in(mx, my, L->cx + 8.0f * s, ry, rw, rh);
		char meta[220];
		float sw_x;
		if (!th) continue;

		draw_live_panel(ui, ov_themes, art, is_act ? FS_OV_BMP_BTN_ACTIVE : FS_OV_BMP_CARD_BG,
			L->cx + 8.0f * s, ry, rw, rh, 9.0f * s,
			is_act ? T->surf_r : T->chrome_r, is_act ? T->surf_g : T->chrome_g, is_act ? T->surf_b : T->chrome_b, 235,
			is_act ? th->palette.pri_r : (hov ? T->sec_r : T->border_r),
			is_act ? th->palette.pri_g : (hov ? T->sec_g : T->border_g),
			is_act ? th->palette.pri_b : (hov ? T->sec_b : T->border_b),
			is_act ? 255 : 175, is_act);

		sw_x = L->cx + 18.0f * s;
		fs_art_draw_rounded_box(art, sw_x, ry + 8.0f * s, floorf(22.0f * s), rh - 16.0f * s, 4.0f * s,
			th->palette.bg_r, th->palette.bg_g, th->palette.bg_b, 255);
		fs_art_draw_rounded_box(art, sw_x + floorf(26.0f * s), ry + 8.0f * s, floorf(12.0f * s), rh - 16.0f * s, 3.0f * s,
			th->palette.pri_r, th->palette.pri_g, th->palette.pri_b, 255);
		fs_art_draw_rounded_box(art, sw_x + floorf(42.0f * s), ry + 8.0f * s, floorf(8.0f * s), rh - 16.0f * s, 2.0f * s,
			th->palette.sec_r, th->palette.sec_g, th->palette.sec_b, 255);

		snprintf(meta, sizeof(meta), "%s  (%s)", th->name, th->folder);
		fs_art_draw_text(art, FS_FONT_BOLD, meta,
			sw_x + floorf(60.0f * s), ry + 8.0f * s, lu_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - floorf(230.0f * s));
		snprintf(meta, sizeof(meta), "v%s by %s  |  %s%s",
			th->version, th->author, th->description, th->use_9slice_bitmaps ? "  [9-SLICE PNG + theme.toml]" : "  [theme.toml]");
		fs_art_draw_text(art, FS_FONT_REGULAR, meta,
			sw_x + floorf(60.0f * s), ry + 29.0f * s, lu_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - floorf(230.0f * s));

		fs_art_button(art, L->cx + 8.0f * s + rw - floorf(138.0f * s), ry + floorf(14.0f * s), floorf(124.0f * s), floorf(30.0f * s),
			is_act ? "ACTIVE THEME" : "APPLY THEME",
			pt_in(mx, my, L->cx + 8.0f * s + rw - floorf(138.0f * s), ry + floorf(14.0f * s), floorf(124.0f * s), floorf(30.0f * s)),
			is_act, th->palette.pri_r, th->palette.pri_g, th->palette.pri_b, lu_px(10.5f, s));
	}
}

void fs_live_ui_render(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	float x, float y, float w, float h,
	float mx, float my)
{
	struct fs_live_layout L;
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	int i;
	const struct fs_live_tab_desc *act;
	const struct fs_overlay_theme_entry *ov_act = (ui && ui->overlay_active && ov_themes) ? fs_overlay_theme_active(ov_themes) : NULL;

	if (!art || !ui || !live) return;
	compute_fs_live_layout(x, y, w, h, ui->active_tab, ui->hub_embed_mode, &L);
	act = &k_live_tabs[ui->active_tab];

	if (ui->hub_embed_mode == 2)
	{
		render_customize_tab(art, cos_ctx, ui, live, &L, mx, my);
		return;
	}

	if (ui->hub_embed_mode == 0)
	{
		/* 1. Stepped Guide Side Spines */
		for (i = 0; i < FS_LIVE_TAB_COUNT; i++)
		{
			const SDL_FRect *rc = &L.spine[i];
			const struct fs_live_tab_desc *bd = &k_live_tabs[i];
			int hov;
			char num_str[4];
			if (i == ui->active_tab) continue;
			hov = pt_in_rc(mx, my, rc);
			draw_live_panel(ui, ov_themes, art, FS_OV_BMP_TAB_IDLE, rc->x, rc->y, rc->w, rc->h, 11.0f * L.s,
				T->chrome_r, T->chrome_g, T->chrome_b, hov ? 244 : 228,
				bd->r, bd->g, bd->b, hov ? 235 : 165, hov);
			fs_art_draw_rounded_box(art, rc->x + floorf(3.0f * L.s), rc->y + floorf(12.0f * L.s),
				floorf(3.0f * L.s), rc->h - floorf(24.0f * L.s), 1.5f * L.s, bd->r, bd->g, bd->b, 230);
			snprintf(num_str, sizeof(num_str), "%d", i + 1);
			fs_art_draw_text(art, FS_FONT_HALO, num_str,
				rc->x + floorf(10.0f * L.s), rc->y + floorf(16.0f * L.s), lu_px(17.0f, L.s), bd->r, bd->g, bd->b, 255, rc->w - 8.0f * L.s);
			fs_art_draw_text(art, FS_FONT_BOLD, bd->tag3,
				rc->x + floorf(5.0f * L.s), rc->y + rc->h * 0.5f - floorf(8.0f * L.s), lu_px(10.0f, L.s),
				hov ? 255 : T->txt_r, hov ? 255 : T->txt_g, hov ? 255 : T->txt_b, 255, rc->w - 6.0f * L.s);
		}

		/* 2. Active Central Overlay Frame */
		draw_live_panel(ui, ov_themes, art, FS_OV_BMP_PANEL_BG, L.active_x, L.active_y, L.active_w, L.active_h, 14.0f * L.s,
			T->chrome_r, T->chrome_g, T->chrome_b, 246, act->r, act->g, act->b, 225, 1);
		fs_art_draw_scanlines(art, L.active_x + 4.0f, L.active_y + 4.0f, L.active_w - 8.0f, L.top_h, 3.0f, ov_act ? ov_act->scanline_alpha : 150);
		fs_art_draw_ce_brackets(art, L.active_x + 6.0f * L.s, L.active_y + 6.0f * L.s, L.active_w - 12.0f * L.s, L.active_h - 12.0f * L.s,
			18.0f * L.s, 2.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 175);

		/* Active Panel Header */
		{
			char title[96], cr_lbl[32];
			int title_px = lu_px(20.0f, L.s);
			float title_w, sub_x, sub_max;
			const char *hdr_prefix = (ov_act && ov_act->strings.title[0]) ? ov_act->strings.title : "FABERLIVE";
			snprintf(title, sizeof(title), "%s // %s", hdr_prefix, act->name);
			title_w = (float)fs_art_measure_text(art, FS_FONT_HALO, title_px, title);
			if (title_w > L.btn_cr.x - L.cx - floorf(14.0f * L.s))
				title_w = L.btn_cr.x - L.cx - floorf(14.0f * L.s);
			fs_art_draw_text(art, FS_FONT_HALO, title,
				L.cx, L.active_y + floorf(12.0f * L.s), title_px, act->r, act->g, act->b, 255, title_w + floorf(8.0f * L.s));
			sub_x = L.cx + floorf(title_w) + floorf(14.0f * L.s);
			sub_max = L.btn_cr.x - floorf(14.0f * L.s) - sub_x;
			if (sub_max >= 72.0f * L.s)
			{
				fs_art_draw_text(art, FS_FONT_REGULAR, act->sub,
					sub_x, L.active_y + floorf(17.0f * L.s), lu_px(11.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, sub_max);
			}

			snprintf(cr_lbl, sizeof(cr_lbl), "%d cR", live->seasons.credits_balance);
			fs_art_pill_button(art, L.btn_cr.x, L.btn_cr.y, L.btn_cr.w, L.btn_cr.h, cr_lbl,
				pt_in_rc(mx, my, &L.btn_cr), (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->custom_subtab == 3),
				245, 166, 35, lu_px(10.5f, L.s));
			fs_art_pill_button(art, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h, "SYNC",
				pt_in_rc(mx, my, &L.btn_sync), 0, act->r, act->g, act->b, lu_px(10.5f, L.s));
			fs_art_pill_button(art, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h,
				(ov_act && ov_act->strings.guide_btn[0]) ? ov_act->strings.guide_btn : "WEB GUIDE [F1]",
				pt_in_rc(mx, my, &L.btn_guide), 0, T->sec_r, T->sec_g, T->sec_b, lu_px(10.5f, L.s));
			fs_art_pill_button(art, L.btn_close.x, L.btn_close.y, L.btn_close.w, L.btn_close.h,
				ui->overlay_active ? ((ov_act && ov_act->strings.close_btn[0]) ? ov_act->strings.close_btn : "RESUME [ESC]") : "CLOSE [ESC]",
				pt_in_rc(mx, my, &L.btn_close), 0, 239, 68, 68, lu_px(10.5f, L.s));
		}

		/* 3. Horizontal Tab Switcher + Visor Bar */
		for (i = 0; i < FS_LIVE_TAB_COUNT; i++)
		{
			const struct fs_live_tab_desc *bd = &k_live_tabs[i];
			const SDL_FRect *tr = &L.top_tab[i];
			const char *lbl = bd->name;
			if (ov_act)
			{
				if (i == FS_LIVE_TAB_PROFILE && ov_act->strings.tab_profile[0]) lbl = ov_act->strings.tab_profile;
				else if (i == FS_LIVE_TAB_CUSTOMIZE && ov_act->strings.tab_customize[0]) lbl = ov_act->strings.tab_customize;
				else if (i == FS_LIVE_TAB_FRIENDS && ov_act->strings.tab_friends[0]) lbl = ov_act->strings.tab_friends;
				else if (i == FS_LIVE_TAB_PACKS && ov_act->strings.tab_packs[0]) lbl = ov_act->strings.tab_packs;
				else if (i == FS_LIVE_TAB_STATS && ov_act->strings.tab_stats[0]) lbl = ov_act->strings.tab_stats;
				else if (i == FS_LIVE_TAB_CHAT && ov_act->strings.tab_chat[0]) lbl = ov_act->strings.tab_chat;
				else if (i == FS_LIVE_TAB_THEMES && ov_act->strings.tab_themes[0]) lbl = ov_act->strings.tab_themes;
			}
			fs_art_pill_button(art, tr->x, tr->y, tr->w, tr->h, lbl,
				pt_in_rc(mx, my, tr), i == ui->active_tab, bd->r, bd->g, bd->b, lu_px(10.5f, L.s));
		}
		fs_art_draw_visor_bar(art, L.cx, L.active_y + L.top_h - 3.0f * L.s, L.cw, 2.5f * L.s, act->r, act->g, act->b, 175);
	}
	else
	{
		/* Hub 05 SPARTAN Embedded Sub-Tab Bar */
		static const int hub_tabs[5] = { FS_LIVE_TAB_PROFILE, FS_LIVE_TAB_CUSTOMIZE, FS_LIVE_TAB_STATS, FS_LIVE_TAB_FRIENDS, FS_LIVE_TAB_CHAT };
		char cr_lbl[32];
		for (i = 0; i < 5; i++)
		{
			int tid = hub_tabs[i];
			const struct fs_live_tab_desc *bd = &k_live_tabs[tid];
			const SDL_FRect *tr = &L.top_tab[tid];
			fs_art_pill_button(art, tr->x, tr->y, tr->w, tr->h, bd->name,
				pt_in_rc(mx, my, tr), tid == ui->active_tab, bd->r, bd->g, bd->b, lu_px(11.0f, L.s));
		}
		snprintf(cr_lbl, sizeof(cr_lbl), "%d cR", live->seasons.credits_balance);
		fs_art_pill_button(art, L.btn_cr.x, L.btn_cr.y, L.btn_cr.w, L.btn_cr.h, cr_lbl,
			pt_in_rc(mx, my, &L.btn_cr), 0, 245, 166, 35, lu_px(10.5f, L.s));
		fs_art_pill_button(art, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h, "SYNC",
			pt_in_rc(mx, my, &L.btn_sync), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, L.s));
		fs_art_pill_button(art, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h, "WEB GUIDE [F1]",
			pt_in_rc(mx, my, &L.btn_guide), 0, T->sec_r, T->sec_g, T->sec_b, lu_px(10.5f, L.s));
		fs_art_draw_visor_bar(art, L.cx, L.active_y + L.top_h - 3.0f * L.s, L.cw, 2.0f * L.s, T->pri_r, T->pri_g, T->pri_b, 150);
	}

	/* 4. Active Panel Body */
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
		render_profile_tab(art, cos_ctx, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
		render_customize_tab(art, cos_ctx, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
		render_friends_tab(art, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_GAMES)
		render_games_tab(art, ui, rt, setup, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_STATS)
		render_stats_tab(art, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
		render_chat_tab(art, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
		fs_pack_workshop_render(art, ui->overlay_active ? ov_themes : NULL, packs, live, L.cx, L.cy, L.cw, L.ch, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_THEMES)
		render_themes_tab(art, ui, ov_themes, cfg, &L, mx, my);
}

int fs_live_ui_handle_click(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	struct fs_config *cfg,
	const char *toml_path,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	float mx, float my,
	float x, float y, float w, float h,
	int *out_edition_idx,
	char *out_toast,
	size_t toast_sz)
{
	struct fs_live_layout L;
	int i;

	if (out_edition_idx) *out_edition_idx = -1;
	if (out_toast && toast_sz) out_toast[0] = '\0';
	if (!ui || !live) return FS_LIVE_ACT_NONE;

	compute_fs_live_layout(x, y, w, h, ui->active_tab, ui->hub_embed_mode, &L);

	if (ui->hub_embed_mode == 0)
	{
		if (pt_in_rc(mx, my, &L.btn_close))
			return FS_LIVE_ACT_CLOSE;
	}
	if (ui->hub_embed_mode != 2)
	{
		if (pt_in_rc(mx, my, &L.btn_guide))
			return FS_LIVE_ACT_OPEN_GUIDE;
		if (pt_in_rc(mx, my, &L.btn_cr))
		{
			ui->active_tab = FS_LIVE_TAB_CUSTOMIZE;
			ui->custom_subtab = 3;
			fs_faberlive_seasons_sync_async(live);
			return FS_LIVE_ACT_NONE;
		}
		if (pt_in_rc(mx, my, &L.btn_sync))
		{
			fs_faberlive_poll_async(live);
			fs_faberlive_refresh_stats_async(live);
			if (live->account_signed_in)
				fs_faberlive_cloud_sync_async(live);
			if (out_toast) snprintf(out_toast, toast_sz,
				live->account_signed_in ? "Syncing FaberLive profile, stats & cloud saves..." : "Syncing FaberLive profile, roster, stats & Credits...");
			return FS_LIVE_ACT_TOAST;
		}

		for (i = 0; i < FS_LIVE_TAB_COUNT; i++)
		{
			int hit = pt_in_rc(mx, my, &L.top_tab[i]);
			if (!hit && ui->hub_embed_mode == 0 && i != ui->active_tab)
				hit = pt_in_rc(mx, my, &L.spine[i]);
			if (hit)
			{
				ui->active_tab = i;
				ui->editing_tag = 0;
				ui->editing_clan = 0;
				ui->auth_focus = 0;
				ui->friend_input_focus = 0;
				if (i == FS_LIVE_TAB_PACKS && packs && !packs->catalog_loaded)
					fs_pack_workshop_refresh_async(packs, live);
				return FS_LIVE_ACT_NONE;
			}
		}
	}

	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		struct profile_boxes P;
		compute_profile_boxes(&L, &P);

		if (ui->editing_tag)
		{
			if (pt_in(mx, my, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, 32.0f * L.s))
			{
				ui->editing_tag = 0;
				if (ui->tag_input[0])
				{
					fs_faberlive_set_gamertag(live, ui->tag_input);
					if (out_toast) snprintf(out_toast, toast_sz, "Updated Gamertag to %s.", ui->tag_input);
					return FS_LIVE_ACT_TOAST;
				}
				return FS_LIVE_ACT_NONE;
			}
		}
		else if (pt_in_rc(mx, my, &P.btn_edit_tag))
		{
			ui->editing_tag = 1;
			ui->auth_focus = 0;
			snprintf(ui->tag_input, sizeof(ui->tag_input), "%s", live->gamertag);
			ui->tag_cursor = (int)strlen(ui->tag_input);
			return FS_LIVE_ACT_NONE;
		}

		for (i = 0; i < 3; i++)
		{
			if (pt_in_rc(mx, my, &P.pres_btn[i]))
			{
				fs_faberlive_set_status_mode(live, i);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (pt_in_rc(mx, my, &P.btn_copy_code))
		{
			SDL_SetClipboardText(live->friend_code);
			if (out_toast) snprintf(out_toast, toast_sz, "Copied Friend Code: %s", live->friend_code);
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in_rc(mx, my, &P.btn_copy_key))
		{
			SDL_SetClipboardText(live->ed25519_pubkey);
			if (out_toast) snprintf(out_toast, toast_sz, "Copied Ed25519 public key.");
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in_rc(mx, my, &P.btn_open_cust))
		{
			ui->active_tab = FS_LIVE_TAB_CUSTOMIZE;
			return FS_LIVE_ACT_NONE;
		}
		if (pt_in_rc(mx, my, &P.btn_restore_hw))
		{
			if (fs_faberlive_restore_pc_hardware_identity(live))
			{
				if (out_toast) snprintf(out_toast, toast_sz, "Restored PC Hardware Identity: %s", live->player_id);
			}
			else if (out_toast)
			{
				snprintf(out_toast, toast_sz, "Unable to read hardware SMBIOS/MachineGuid on this system.");
			}
			return FS_LIVE_ACT_TOAST;
		}

		if (live->account_signed_in && live->account_username[0])
		{
			if (pt_in_rc(mx, my, &P.btn_link_pc))
			{
				fs_faberlive_auth_link_this_pc(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Linking this PC (%s) to %s...", live->player_id, live->account_username);
				return FS_LIVE_ACT_TOAST;
			}
			if (pt_in_rc(mx, my, &P.btn_sync_saves))
			{
				fs_faberlive_cloud_sync_async(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Syncing account saves across all Suite games...");
				return FS_LIVE_ACT_TOAST;
			}
			if (pt_in_rc(mx, my, &P.btn_sign_out))
			{
				fs_faberlive_auth_sign_out(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Signed out of HaloStats.cc.");
				return FS_LIVE_ACT_TOAST;
			}
		}
		else
		{
			if (pt_in_rc(mx, my, &P.tog_signin)) { ui->auth_code_mode = 0; ui->auth_register_mode = 0; ui->auth_focus = 0; return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &P.tog_create)) { ui->auth_code_mode = 0; ui->auth_register_mode = 1; ui->auth_focus = 0; return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &P.tog_code))   { ui->auth_code_mode = 1; ui->auth_focus = 0; return FS_LIVE_ACT_NONE; }

			if (ui->auth_code_mode)
			{
				if (pt_in_rc(mx, my, &P.c_in_user)) { ui->auth_focus = 1; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (pt_in_rc(mx, my, &P.c_in_code)) { ui->auth_focus = 4; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (pt_in_rc(mx, my, &P.c_in_pass)) { ui->auth_focus = 2; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				ui->auth_focus = 0;
				if (pt_in_rc(mx, my, &P.btn_gen_code))
				{
					fs_faberlive_auth_generate_device_code(live);
					if (out_toast) snprintf(out_toast, toast_sz, "Generating 6-digit hardware device code...");
					return FS_LIVE_ACT_TOAST;
				}
				if (pt_in_rc(mx, my, &P.btn_copy_dev_code))
				{
					const char *dcode = live->generated_device_code[0] ? live->generated_device_code : live->active_link_code;
					if (dcode[0])
					{
						SDL_SetClipboardText(dcode);
						snprintf(ui->auth_code_input, sizeof(ui->auth_code_input), "%s", dcode);
						ui->auth_code_cursor = (int)strlen(ui->auth_code_input);
						if (out_toast) snprintf(out_toast, toast_sz, "Copied 6-digit code %s.", dcode);
					}
					else if (out_toast)
					{
						snprintf(out_toast, toast_sz, "Click GEN 6-DIGIT CODE first.");
					}
					return FS_LIVE_ACT_TOAST;
				}
				if (pt_in_rc(mx, my, &P.btn_code_login))
				{
					const char *use_c = ui->auth_code_input[0] ? ui->auth_code_input
						: (live->generated_device_code[0] ? live->generated_device_code : live->active_link_code);
					if (!use_c[0])
					{
						if (out_toast) snprintf(out_toast, toast_sz, "Enter or generate a 6-digit code first.");
						return FS_LIVE_ACT_TOAST;
					}
					fs_faberlive_auth_login_by_code(live, use_c);
					return FS_LIVE_ACT_NONE;
				}
				if (pt_in_rc(mx, my, &P.btn_code_reset))
				{
					const char *use_c = ui->auth_code_input[0] ? ui->auth_code_input
						: (live->generated_device_code[0] ? live->generated_device_code : live->active_link_code);
					if (!ui->auth_user_input[0] || !use_c[0] || !ui->auth_pass_input[0])
					{
						if (out_toast) snprintf(out_toast, toast_sz, "Enter Username, 6-Digit Code, and New Password.");
						return FS_LIVE_ACT_TOAST;
					}
					fs_faberlive_auth_reset_password_by_code(live, ui->auth_user_input, use_c, ui->auth_pass_input);
					memset(ui->auth_pass_input, 0, sizeof(ui->auth_pass_input));
					ui->auth_pass_cursor = 0;
					return FS_LIVE_ACT_NONE;
				}
			}
			else
			{
				if (pt_in_rc(mx, my, &P.in_user)) { ui->auth_focus = 1; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (pt_in_rc(mx, my, &P.in_pass)) { ui->auth_focus = 2; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (ui->auth_register_mode && pt_in_rc(mx, my, &P.in_prof))
				{
					ui->auth_focus = 3; ui->editing_tag = 0; return FS_LIVE_ACT_NONE;
				}
				ui->auth_focus = 0;
				if ((ui->auth_register_mode && pt_in_rc(mx, my, &P.btn_auth_submit)) ||
					(!ui->auth_register_mode && pt_in(mx, my, L.cx + floorf(16.0f * L.s), P.in_prof.y, P.left_w - floorf(32.0f * L.s), P.btn_auth_submit.h)))
				{
					if (!ui->auth_user_input[0] || !ui->auth_pass_input[0])
					{
						if (out_toast) snprintf(out_toast, toast_sz, "Enter your HaloStats.cc Username and Password first.");
						return FS_LIVE_ACT_TOAST;
					}
					if (ui->auth_register_mode)
						fs_faberlive_auth_register(live, ui->auth_user_input, ui->auth_prof_input, ui->auth_pass_input);
					else
						fs_faberlive_auth_login(live, ui->auth_user_input, ui->auth_pass_input);
					memset(ui->auth_pass_input, 0, sizeof(ui->auth_pass_input));
					ui->auth_pass_cursor = 0;
					return FS_LIVE_ACT_NONE;
				}
			}
		}

		if (pt_in_rc(mx, my, &P.btn_jump_games)) { ui->active_tab = FS_LIVE_TAB_GAMES; return FS_LIVE_ACT_NONE; }
		if (pt_in_rc(mx, my, &P.btn_full_prof)) return FS_LIVE_ACT_OPEN_GUIDE;
	}
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
	{
		struct custom_boxes C;
		struct fs_faberce_cosmetics *c = &live->cosmetics;
		float s = L.s;
		compute_custom_boxes(&L, &C, ui->custom_subtab);

		for (i = 0; i < 4; i++)
		{
			if (pt_in_rc(mx, my, &C.subtab[i]))
			{
				ui->custom_subtab = i;
				ui->editing_clan = 0;
				if (i == 3) fs_faberlive_seasons_sync_async(live);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (pt_in_rc(mx, my, &C.btn_save))
		{
			fs_faberlive_cosmetics_save(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Saved Emblem, Nameplate & Armor to FaberCE and synced Live.");
			return FS_LIVE_ACT_TOAST;
		}

		if (ui->custom_subtab == 0)
		{
			int ids[FS_EMBLEM_FG_COUNT], total, per_page = 32, pages, pg, cols = 8, rows = 4;
			float gap = floorf(7.0f * s);
			float cw = floorf((C.grid_w - gap * (float)(cols - 1)) / (float)cols);
			float ch = floorf((C.grid_h - gap * (float)(rows - 1)) / (float)rows);

			for (i = 0; i < 3; i++)
			{
				if (pt_in_rc(mx, my, &C.em_slot_btn[i])) { ui->emblem_color_slot = i; return FS_LIVE_ACT_NONE; }
			}
			for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
			{
				if (pt_in_rc(mx, my, &C.swatch[i]))
				{
					if (ui->emblem_color_slot == 0) c->primary_color = i;
					else if (ui->emblem_color_slot == 1) c->secondary_color = i;
					else c->background_color = i;
					c->dirty_local = 1;
					fs_faberlive_cosmetics_save(live);
					return FS_LIVE_ACT_NONE;
				}
			}
			if (pt_in_rc(mx, my, &C.bg_prev)) { c->bg = (c->bg + FS_EMBLEM_BG_COUNT - 1) % FS_EMBLEM_BG_COUNT; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.bg_next)) { c->bg = (c->bg + 1) % FS_EMBLEM_BG_COUNT; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.sec_tog)) { c->secondary_layer = !c->secondary_layer; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }

			total = collect_emblem_ids(ui->emblem_filter, ids);
			pages = (total + per_page - 1) / per_page;
			pg = ui->emblem_page;
			if (pg >= pages) pg = pages - 1;
			if (pg < 0) pg = 0;

			for (i = 0; i < 3; i++)
			{
				if (pt_in_rc(mx, my, &C.filt[i])) { ui->emblem_filter = i; ui->emblem_page = 0; return FS_LIVE_ACT_NONE; }
			}
			if (pt_in_rc(mx, my, &C.page_prev)) { ui->emblem_page = (pg > 0) ? (pg - 1) : (pages - 1); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.page_next)) { ui->emblem_page = (pg + 1 < pages) ? (pg + 1) : 0; return FS_LIVE_ACT_NONE; }

			for (i = 0; i < per_page; i++)
			{
				int idx = pg * per_page + i;
				int col = i % cols, row = i / cols;
				float gx = C.grid_x + (float)col * (cw + gap);
				float gy = C.grid_y + (float)row * (ch + gap);
				if (idx >= total) break;
				if (pt_in(mx, my, gx, gy, cw, ch))
				{
					c->fg = ids[idx];
					c->dirty_local = 1;
					fs_faberlive_cosmetics_save(live);
					return FS_LIVE_ACT_NONE;
				}
			}
		}
		else if (ui->custom_subtab == 1)
		{
			int pk_cnt = fs_cosmetics_pack_count();
			int tab_cnt = 1 + (pk_cnt > 3 ? 3 : pk_cnt);
			int pack_tab = (ui->np_pack_tab >= 0 && ui->np_pack_tab < tab_cnt) ? ui->np_pack_tab : 0;
			int ids[FS_MAX_PACK_NAMEPLATES], total, per_page = 10, pages, pg, cols = 2, rows = 5;
			float gap, cw, ch;
			int disp_np = (ui->np_preview_id >= 0) ? ui->np_preview_id : c->nameplate;
			int disp_locked = (disp_np >= FS_NAMEPLATE_STOCK_COUNT && !fs_faberlive_np_is_unlocked(live, disp_np));
			compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);

			if (disp_locked)
			{
				if (pt_in_rc(mx, my, &C.btn_unlock))
				{
					fs_faberlive_season_unlock_async(live, disp_np);
					if (out_toast) snprintf(out_toast, toast_sz, "Unlocking %s...", fs_cosmetics_nameplate_name(disp_np));
					return FS_LIVE_ACT_TOAST;
				}
				if (pt_in_rc(mx, my, &C.btn_back_eq))
				{
					ui->np_preview_id = -1;
					return FS_LIVE_ACT_NONE;
				}
			}
			else
			{
				if (pt_in_rc(mx, my, &C.np_disp_tog)) { c->nameplate_enabled = !c->nameplate_enabled; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
				if (pt_in_rc(mx, my, &C.np_corner_btn)) { c->nameplate_corner = (c->nameplate_corner + 1) % 4; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
				if (pt_in_rc(mx, my, &C.ctry_prev)) { c->country_idx = (c->country_idx + FS_COUNTRY_COUNT - 1) % FS_COUNTRY_COUNT; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
				if (pt_in_rc(mx, my, &C.ctry_next)) { c->country_idx = (c->country_idx + 1) % FS_COUNTRY_COUNT; c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
			}

			for (i = 0; i < tab_cnt; i++)
			{
				if (pt_in_rc(mx, my, &C.pack_tab[i])) { ui->np_pack_tab = i; ui->np_filter = 0; ui->np_page = 0; return FS_LIVE_ACT_NONE; }
			}
			for (i = 0; i < 4; i++)
			{
				if (pt_in_rc(mx, my, &C.np_subfilt[i])) { ui->np_filter = i; ui->np_page = 0; return FS_LIVE_ACT_NONE; }
			}

			total = collect_np_ids_for_pack(pack_tab, ui->np_filter, live, ids);
			pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
			pg = ui->np_page;
			if (pg >= pages) pg = pages - 1;
			if (pg < 0) pg = 0;

			if (pt_in_rc(mx, my, &C.page_prev)) { ui->np_page = (pg > 0) ? (pg - 1) : (pages - 1); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.page_next)) { ui->np_page = (pg + 1 < pages) ? (pg + 1) : 0; return FS_LIVE_ACT_NONE; }

			for (i = 0; i < per_page; i++)
			{
				int idx = pg * per_page + i;
				int col = i % cols, row = i / cols;
				float gx = C.grid_x + (float)col * (cw + gap);
				float gy = C.grid_y + (float)row * (ch + gap);
				if (idx >= total) break;
				if (pt_in(mx, my, gx, gy, cw, ch))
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
		else if (ui->custom_subtab == 2)
		{
			int slot_n = (c->armor_species == 1) ? 4 : 8;
			int max_p = (c->armor_species == 1) ? 2 : 4;
			if (pt_in_rc(mx, my, &C.sp_spartan)) { fs_cosmetics_apply_spartan_preset(c, c->spartan_preset); c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.sp_elite))   { fs_cosmetics_apply_elite_preset(c, c->elite_preset); c->dirty_local = 1; fs_faberlive_cosmetics_save(live); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.preset_prev))
			{
				if (c->armor_species == 1) fs_cosmetics_apply_elite_preset(c, (c->elite_preset + 4) % 5);
				else fs_cosmetics_apply_spartan_preset(c, (c->spartan_preset + 4) % 5);
				c->dirty_local = 1;
				fs_faberlive_cosmetics_save(live);
				return FS_LIVE_ACT_NONE;
			}
			if (pt_in_rc(mx, my, &C.preset_next))
			{
				if (c->armor_species == 1) fs_cosmetics_apply_elite_preset(c, (c->elite_preset + 1) % 5);
				else fs_cosmetics_apply_spartan_preset(c, (c->spartan_preset + 1) % 5);
				c->dirty_local = 1;
				fs_faberlive_cosmetics_save(live);
				return FS_LIVE_ACT_NONE;
			}
			if (pt_in_rc(mx, my, &C.clan_in))
			{
				ui->editing_clan = 1;
				snprintf(ui->clan_input, sizeof(ui->clan_input), "%s", c->clan_tag);
				ui->clan_cursor = (int)strlen(ui->clan_input);
				return FS_LIVE_ACT_NONE;
			}
			ui->editing_clan = 0;

			for (i = 0; i < slot_n; i++)
			{
				if (pt_in_rc(mx, my, &C.ar_slots[i]))
				{
					c->armor_regions[i] = (c->armor_regions[i] + 1) % max_p;
					c->dirty_local = 1;
					fs_faberlive_cosmetics_save(live);
					return FS_LIVE_ACT_NONE;
				}
			}
			for (i = 0; i < 3; i++)
			{
				if (pt_in_rc(mx, my, &C.ar_col_btn[i])) { ui->armor_color_slot = i; return FS_LIVE_ACT_NONE; }
			}
			{
				float sy = C.ar_col_btn[0].y + floorf(38.0f * s);
				float sgap = floorf(6.0f * s);
				float sw_cell = floorf((C.grid_w - sgap * 8.0f) / 9.0f);
				float sh_cell = floorf(32.0f * s);
				for (i = 0; i < FS_HALO_COLOR_COUNT; i++)
				{
					int col = i % 9, row = i / 9;
					if (pt_in(mx, my, C.grid_x + (float)col * (sw_cell + sgap), sy + (float)row * (sh_cell + sgap), sw_cell, sh_cell))
					{
						if (ui->armor_color_slot == 0) c->armor_primary = i;
						else if (ui->armor_color_slot == 1) c->armor_secondary = i;
						else c->armor_visor = i;
						c->dirty_local = 1;
						fs_faberlive_cosmetics_save(live);
						return FS_LIVE_ACT_NONE;
					}
				}
			}
		}
		else
		{
			int ids[FS_MAX_PACK_NAMEPLATES], total, per_page = 10, pages, pg, cols = 2, rows = 5;
			float gap, cw, ch;
			int disp_np = (ui->np_preview_id >= 0) ? ui->np_preview_id : c->nameplate;
			int disp_locked = (disp_np >= FS_NAMEPLATE_STOCK_COUNT && !fs_faberlive_np_is_unlocked(live, disp_np));
			compute_np_grid(C.grid_x, C.grid_y, C.grid_w, C.grid_h, s, &cols, &rows, &per_page, &gap, &cw, &ch);

			if (pt_in_rc(mx, my, &C.btn_season_sync))
			{
				fs_faberlive_seasons_sync_async(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Syncing Seasons wallet & unlocks...");
				return FS_LIVE_ACT_TOAST;
			}
			if (disp_locked && pt_in(mx, my, L.cx + floorf(12.0f * s), C.np_disp_tog.y, C.left_w - floorf(24.0f * s), floorf(30.0f * s)))
			{
				fs_faberlive_season_unlock_async(live, disp_np);
				if (out_toast) snprintf(out_toast, toast_sz, "Unlocking %s...", fs_cosmetics_nameplate_name(disp_np));
				return FS_LIVE_ACT_TOAST;
			}

			for (i = 0; i < 6; i++)
			{
				if (pt_in_rc(mx, my, &C.tier_filt[i])) { ui->season_tier_filter = i; ui->season_page = 0; return FS_LIVE_ACT_NONE; }
			}

			total = collect_season_ids(ui->season_tier_filter, ids);
			pages = (total > 0) ? ((total + per_page - 1) / per_page) : 1;
			pg = ui->season_page;
			if (pg >= pages) pg = pages - 1;
			if (pg < 0) pg = 0;

			if (pt_in_rc(mx, my, &C.page_prev)) { ui->season_page = (pg > 0) ? (pg - 1) : (pages - 1); return FS_LIVE_ACT_NONE; }
			if (pt_in_rc(mx, my, &C.page_next)) { ui->season_page = (pg + 1 < pages) ? (pg + 1) : 0; return FS_LIVE_ACT_NONE; }

			for (i = 0; i < per_page; i++)
			{
				int idx = pg * per_page + i;
				int col = i % cols, row = i / cols;
				float gx = C.grid_x + (float)col * (cw + gap);
				float gy = C.grid_y + (float)row * (ch + gap);
				if (idx >= total) break;
				if (pt_in(mx, my, gx, gy, cw, ch))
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
	}
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
	{
		float s = L.s;
		float add_h = floorf(42.0f * s), add_btn_w = floorf(146.0f * s);
		float req_h = (live->request_count > 0) ? floorf(56.0f * s) : 0.0f;
		float top_off = add_h + (req_h > 0.0f ? req_h + floorf(10.0f * s) : 0.0f) + floorf(12.0f * s);
		float half_w = floorf((L.cw - floorf(14.0f * s)) * 0.5f);
		float col_y = L.cy + top_off, col_h = L.ch - top_off;

		if (pt_in(mx, my, L.cx, L.cy, L.cw - add_btn_w - 10.0f * s, add_h))
		{
			ui->friend_input_focus = 1;
			return FS_LIVE_ACT_NONE;
		}
		ui->friend_input_focus = 0;
		if (pt_in(mx, my, L.cx + L.cw - add_btn_w, L.cy, add_btn_w, add_h) && ui->friend_input[0])
		{
			fs_faberlive_friend_add(live, ui->friend_input);
			if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", ui->friend_input);
			ui->friend_input[0] = '\0';
			ui->friend_cursor = 0;
			return FS_LIVE_ACT_TOAST;
		}
		if (live->request_count > 0)
		{
			float ry = L.cy + add_h + floorf(10.0f * s);
			if (pt_in(mx, my, L.cx + L.cw - 216.0f * s, ry + 11.0f * s, 98.0f * s, 32.0f * s))
			{
				fs_faberlive_friend_respond(live, live->requests[0].player_id, 1);
				if (out_toast) snprintf(out_toast, toast_sz, "Accepted friend request from %s.", live->requests[0].gamertag);
				return FS_LIVE_ACT_TOAST;
			}
			if (pt_in(mx, my, L.cx + L.cw - 110.0f * s, ry + 11.0f * s, 96.0f * s, 32.0f * s))
			{
				fs_faberlive_friend_respond(live, live->requests[0].player_id, 0);
				if (out_toast) snprintf(out_toast, toast_sz, "Declined friend request.");
				return FS_LIVE_ACT_TOAST;
			}
		}
		{
			int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
			int start = ui->friends_scroll;
			if (start > live->friend_count - max_r) start = live->friend_count - max_r;
			if (start < 0) start = 0;
			for (i = 0; i < max_r && (start + i) < live->friend_count; i++)
			{
				float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
				float rw = half_w - 28.0f * s;
				if (pt_in(mx, my, L.cx + 14.0f * s + rw - 88.0f * s, ry + 10.0f * s, 78.0f * s, 26.0f * s))
				{
					ui->active_tab = FS_LIVE_TAB_CHAT;
					return FS_LIVE_ACT_NONE;
				}
			}
		}
		{
			float rx = L.cx + half_w + floorf(14.0f * s);
			int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
			int start = ui->online_scroll;
			if (start > live->online_player_count - max_r) start = live->online_player_count - max_r;
			if (start < 0) start = 0;
			for (i = 0; i < max_r && (start + i) < live->online_player_count; i++)
			{
				float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
				float rw = half_w - 28.0f * s;
				if (pt_in(mx, my, rx + 14.0f * s + rw - 88.0f * s, ry + 10.0f * s, 78.0f * s, 26.0f * s))
				{
					fs_faberlive_friend_add(live, live->online_players[start + i].player_id);
					if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", live->online_players[start + i].gamertag);
					return FS_LIVE_ACT_TOAST;
				}
			}
		}
	}
	else if (ui->active_tab == FS_LIVE_TAB_GAMES)
	{
		float s = L.s;
		float gap = floorf(12.0f * s), foot_h = floorf(34.0f * s);
		float grid_h = L.ch - foot_h - floorf(10.0f * s);
		float cw = floorf((L.cw - gap * 3.0f) / 4.0f);
		float ch = floorf((grid_h - gap) * 0.5f);
		for (i = 0; i < FS_ED_MANTLECS; i++)
		{
			int col = i % 4, row = i / 4;
			float gx = L.cx + (float)col * (cw + gap);
			float gy = L.cy + (float)row * (ch + gap);
			if (pt_in(mx, my, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s)))
			{
				if (ui->overlay_active)
				{
					if (out_toast) snprintf(out_toast, toast_sz, "Close the running game first (or press F9) to launch another edition.");
					return FS_LIVE_ACT_TOAST;
				}
				if (rt[i].exe_present && rt[i].data_ready)
				{
					if (out_edition_idx) *out_edition_idx = i;
					return FS_LIVE_ACT_LAUNCH_EDITION;
				}
				return FS_LIVE_ACT_OPEN_SETUP;
			}
		}
	}
	else if (ui->active_tab == FS_LIVE_TAB_STATS)
	{
		float s = L.s, bot_h = floorf(42.0f * s);
		float ay = L.cy + L.ch - bot_h + floorf(4.0f * s);
		if (pt_in(mx, my, L.cx, ay, floorf(196.0f * s), floorf(36.0f * s)))
		{
			fs_faberlive_refresh_stats_async(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Refreshing service record stats...");
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in(mx, my, L.cx + floorf(208.0f * s), ay, floorf(276.0f * s), floorf(36.0f * s)))
			return FS_LIVE_ACT_OPEN_GUIDE;
	}
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
	{
		float s = L.s, room_h = floorf(30.0f * s);
		float left_w = floorf(L.cw * 0.71f);
		float chat_y = L.cy + room_h + floorf(12.0f * s);
		float input_h = floorf(38.0f * s);
		float log_h = L.ch - room_h - floorf(12.0f * s) - input_h - floorf(10.0f * s);
		float input_y = chat_y + log_h + floorf(10.0f * s);
		float send_w = floorf(108.0f * s);
		SDL_FRect room_rc[FS_ROOM_COUNT];

		compute_chat_room_pills(&L, room_rc);
		for (i = 0; i < FS_ROOM_COUNT; i++)
		{
			if (pt_in_rc(mx, my, &room_rc[i]))
			{
				live->selected_room = i;
				ui->chat_scroll = 0;
				fs_faberlive_poll_async(live);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (pt_in(mx, my, L.cx + left_w - send_w, input_y, send_w, input_h) && ui->chat_input[0])
		{
			fs_faberlive_send_chat(live, live->selected_room, ui->chat_input);
			ui->chat_input[0] = '\0';
			ui->chat_cursor = 0;
			return FS_LIVE_ACT_NONE;
		}
	}
	else if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		if (fs_pack_workshop_handle_click(packs, live, mx, my, L.cx, L.cy, L.cw, L.ch, out_toast, toast_sz))
			return (out_toast && out_toast[0]) ? FS_LIVE_ACT_TOAST : FS_LIVE_ACT_NONE;
	}
	else if (ui->active_tab == FS_LIVE_TAB_THEMES && ov_themes)
	{
		float s = L.s;
		float top_h = floorf(38.0f * s);
		float row_h = floorf(66.0f * s);
		float list_y = L.cy + top_h + floorf(8.0f * s);
		float list_h = L.ch - top_h - floorf(8.0f * s);
		int max_vis = (int)((list_h - 12.0f * s) / row_h);
		int start = ui->themes_scroll;

		if (pt_in(mx, my, L.cx + L.cw - floorf(284.0f * s), L.cy + 5.0f * s, floorf(122.0f * s), floorf(28.0f * s)))
		{
			fs_overlay_theme_rescan(ov_themes, cfg ? cfg->overlay_theme : "Halo_CE_Classic");
			if (out_toast) snprintf(out_toast, toast_sz, "Rescanned Suite\\OverlayThemes (%d found).", ov_themes->count);
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in(mx, my, L.cx + L.cw - floorf(154.0f * s), L.cy + 5.0f * s, floorf(144.0f * s), floorf(28.0f * s)))
		{
			fs_overlay_theme_open_folder(ov_themes);
			return FS_LIVE_ACT_NONE;
		}

		if (start > ov_themes->count - max_vis) start = ov_themes->count - max_vis;
		if (start < 0) start = 0;
		for (i = 0; i < max_vis && (start + i) < ov_themes->count; i++)
		{
			int tidx = start + i;
			float ry = list_y + 8.0f * s + (float)i * row_h;
			float rw = L.cw - 16.0f * s;
			float rh = row_h - 6.0f * s;
			if (pt_in(mx, my, L.cx + 8.0f * s, ry, rw, rh))
			{
				const struct fs_overlay_theme_entry *th = fs_overlay_theme_get(ov_themes, tidx);
				fs_overlay_theme_select_index(ov_themes, tidx);
				if (th && cfg)
				{
					snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "%s", th->folder);
					if (toml_path && toml_path[0])
						fs_config_save(cfg, toml_path);
					if (out_toast) snprintf(out_toast, toast_sz, "Overlay theme set to %s (Overlay only).", th->name);
				}
				return FS_LIVE_ACT_THEME_CHANGED;
			}
		}
	}

	return FS_LIVE_ACT_NONE;
}

int fs_live_ui_text_active(const struct fs_live_ui_state *ui, const struct fs_pack_workshop_state *packs)
{
	if (!ui) return 0;
	if (ui->active_tab == FS_LIVE_TAB_PROFILE && (ui->editing_tag || ui->auth_focus != 0)) return 1;
	if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->editing_clan) return 1;
	if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->friend_input_focus) return 1;
	if (ui->active_tab == FS_LIVE_TAB_CHAT) return 1;
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs) return fs_pack_workshop_text_active(packs);
	return 0;
}

static void append_chars(char *buf, int *cursor, int cap, const char *text, int alnum_upper_only)
{
	const char *t = text;
	while (*t && *cursor + 1 < cap)
	{
		unsigned char ch = (unsigned char)*t++;
		if (ch < 0x20 || ch >= 0x7F) continue;
		if (alnum_upper_only)
		{
			if (!isalnum(ch)) continue;
			ch = (unsigned char)toupper(ch);
		}
		buf[(*cursor)++] = (char)ch;
	}
	buf[*cursor] = '\0';
}

void fs_live_ui_handle_text_input(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs, const char *text)
{
	if (!ui || !text) return;
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		fs_pack_workshop_handle_text(packs, text);
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		if (ui->editing_tag)
			append_chars(ui->tag_input, &ui->tag_cursor, (int)sizeof(ui->tag_input), text, 0);
		else if (ui->auth_focus == 1)
			append_chars(ui->auth_user_input, &ui->auth_user_cursor, (int)sizeof(ui->auth_user_input), text, 0);
		else if (ui->auth_focus == 2)
			append_chars(ui->auth_pass_input, &ui->auth_pass_cursor, (int)sizeof(ui->auth_pass_input), text, 0);
		else if (ui->auth_focus == 3)
			append_chars(ui->auth_prof_input, &ui->auth_prof_cursor, (int)sizeof(ui->auth_prof_input), text, 0);
		else if (ui->auth_focus == 4)
			append_chars(ui->auth_code_input, &ui->auth_code_cursor, 7, text, 1);
	}
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->editing_clan)
	{
		append_chars(ui->clan_input, &ui->clan_cursor, 5, text, 1);
	}
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->friend_input_focus)
	{
		append_chars(ui->friend_input, &ui->friend_cursor, (int)sizeof(ui->friend_input), text, 0);
	}
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
	{
		append_chars(ui->chat_input, &ui->chat_cursor, (int)sizeof(ui->chat_input), text, 0);
	}
}

void fs_live_ui_handle_backspace(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs)
{
	if (!ui) return;
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		fs_pack_workshop_handle_backspace(packs);
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		if (ui->editing_tag && ui->tag_cursor > 0) ui->tag_input[--ui->tag_cursor] = '\0';
		else if (ui->auth_focus == 1 && ui->auth_user_cursor > 0) ui->auth_user_input[--ui->auth_user_cursor] = '\0';
		else if (ui->auth_focus == 2 && ui->auth_pass_cursor > 0) ui->auth_pass_input[--ui->auth_pass_cursor] = '\0';
		else if (ui->auth_focus == 3 && ui->auth_prof_cursor > 0) ui->auth_prof_input[--ui->auth_prof_cursor] = '\0';
		else if (ui->auth_focus == 4 && ui->auth_code_cursor > 0) ui->auth_code_input[--ui->auth_code_cursor] = '\0';
	}
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->editing_clan && ui->clan_cursor > 0)
		ui->clan_input[--ui->clan_cursor] = '\0';
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->friend_input_focus && ui->friend_cursor > 0)
		ui->friend_input[--ui->friend_cursor] = '\0';
	else if (ui->active_tab == FS_LIVE_TAB_CHAT && ui->chat_cursor > 0)
		ui->chat_input[--ui->chat_cursor] = '\0';
}

void fs_live_ui_handle_tab(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs)
{
	if (!ui) return;
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		fs_pack_workshop_handle_tab(packs);
		return;
	}
	if (ui->active_tab != FS_LIVE_TAB_PROFILE || ui->auth_focus == 0) return;
	if (ui->auth_register_mode)
		ui->auth_focus = (ui->auth_focus % 3) + 1;
	else
		ui->auth_focus = (ui->auth_focus == 1) ? 2 : 1;
}

void fs_live_ui_handle_paste(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs, const char *clip)
{
	if (!ui || !clip || !clip[0]) return;
	fs_live_ui_handle_text_input(ui, packs, clip);
}

void fs_live_ui_handle_wheel(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs, int wheel_y)
{
	int d = (wheel_y > 0) ? -1 : (wheel_y < 0 ? 1 : 0);
	if (!ui || d == 0) return;
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		fs_pack_workshop_handle_wheel(packs, wheel_y);
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_THEMES)
	{
		ui->themes_scroll += d;
		if (ui->themes_scroll < 0) ui->themes_scroll = 0;
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
	{
		if (ui->custom_subtab == 0)
		{
			ui->emblem_page += d;
			if (ui->emblem_page < 0) ui->emblem_page = 0;
			if (ui->emblem_page > 5) ui->emblem_page = 5;
		}
		else if (ui->custom_subtab == 1)
		{
			ui->np_page += d;
			if (ui->np_page < 0) ui->np_page = 0;
			if (ui->np_page > 16) ui->np_page = 16;
		}
		else if (ui->custom_subtab == 3)
		{
			ui->season_page += d;
			if (ui->season_page < 0) ui->season_page = 0;
			if (ui->season_page > 16) ui->season_page = 16;
		}
	}
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
	{
		ui->friends_scroll += d;
		if (ui->friends_scroll < 0) ui->friends_scroll = 0;
	}
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
	{
		ui->chat_scroll += d;
		if (ui->chat_scroll < 0) ui->chat_scroll = 0;
	}
}

int fs_live_ui_handle_return(struct fs_live_ui_state *ui, struct fs_faberlive_state *live)
{
	if (!ui || !live) return 0;
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		if (ui->editing_tag)
		{
			ui->editing_tag = 0;
			if (ui->tag_input[0]) fs_faberlive_set_gamertag(live, ui->tag_input);
			return 1;
		}
		if (ui->auth_focus != 0 && ui->auth_user_input[0] && ui->auth_pass_input[0])
		{
			if (ui->auth_register_mode)
				fs_faberlive_auth_register(live, ui->auth_user_input, ui->auth_prof_input, ui->auth_pass_input);
			else
				fs_faberlive_auth_login(live, ui->auth_user_input, ui->auth_pass_input);
			memset(ui->auth_pass_input, 0, sizeof(ui->auth_pass_input));
			ui->auth_pass_cursor = 0;
			ui->auth_focus = 0;
			return 1;
		}
	}
	if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->editing_clan)
	{
		ui->editing_clan = 0;
		snprintf(live->cosmetics.clan_tag, sizeof(live->cosmetics.clan_tag), "%s", ui->clan_input);
		live->cosmetics.dirty_local = 1;
		fs_faberlive_cosmetics_save(live);
		return 1;
	}
	if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->friend_input_focus && ui->friend_input[0])
	{
		fs_faberlive_friend_add(live, ui->friend_input);
		ui->friend_input[0] = '\0';
		ui->friend_cursor = 0;
		ui->friend_input_focus = 0;
		return 1;
	}
	if (ui->active_tab == FS_LIVE_TAB_CHAT && ui->chat_input[0])
	{
		fs_faberlive_send_chat(live, live->selected_room, ui->chat_input);
		ui->chat_input[0] = '\0';
		ui->chat_cursor = 0;
		return 1;
	}
	return 0;
}
