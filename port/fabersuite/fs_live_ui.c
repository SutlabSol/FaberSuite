#include "fs_live_ui_internal.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static const struct fs_live_tab_desc k_live_tabs[FS_LIVE_TAB_COUNT] = {
	{ "PROFILE",   "PRO", "Spartan Identity, Account Sign-In & 4,000G Card",        56, 189, 248 },
	{ "CUSTOMIZE", "CUS", "Emblem, Nameplate & Clan Studio",                   74, 192, 255 },
	{ "FRIENDS",   "FRN", "Friends List, Requests & Online Spartans",               34, 197,  94 },
	{ "GAMES",     "GAM", "Unified Edition Library & Per-Game Scoring",            249, 115,  22 },
	{ "STATS",     "STA", "Service Record KPIs & 4-Game Progress",                  96, 165, 250 },
	{ "CHAT",      "CHT", "Multi-Room Comms (#Global & Edition Channels)",         167, 139, 250 },
	{ "PACKS",     "PCK", "SharedForge Community Asset Packs & Review (.ofpack)",   52, 211, 153 },
	{ "THEMES",    "THM", "Hub & Overlay Folder Themes (theme.toml + 9-Slice PNG)", 236,  72, 153 }
};

int lu_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

int lu_pt_in_rc(float mx, float my, const SDL_FRect *rc)
{
	return lu_pt_in(mx, my, rc->x, rc->y, rc->w, rc->h);
}

int lu_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 12 ? 12 : v;
}

int lu_collect_other_online(const struct fs_faberlive_state *live, int out_idx[FS_MAX_FRIENDS])
{
	int i, n = 0;
	if (!live) return 0;
	for (i = 0; i < live->online_player_count && n < FS_MAX_FRIENDS; i++)
	{
		const struct fs_friend_entry *fe = &live->online_players[i];
		if (!fs_faberlive_is_self_id(live, fe->player_id, fe->friend_code, fe->gamertag))
			out_idx[n++] = i;
	}
	return n;
}

int lu_is_existing_friend(const struct fs_faberlive_state *live, const struct fs_friend_entry *fe)
{
	int i;
	if (!live || !fe || !fe->player_id[0]) return 0;
	for (i = 0; i < live->friend_count; i++)
	{
		if (live->friends[i].player_id[0] && _stricmp(live->friends[i].player_id, fe->player_id) == 0)
			return 1;
	}
	return 0;
}

float lu_clampf(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

void lu_draw_live_panel(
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

void lu_compute_layout(float x, float y, float w, float h, int active, int hub_embed_mode, struct fs_live_layout *L)
{
	float sx = w / 1232.0f;
	float sy = h / 612.0f;
	float s = lu_clampf(sx < sy ? sx : sy, 0.85f, 1.85f);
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

	if (hub_embed_mode == 3)
	{
		/* Embedded cleanly inside the secondary curved Halo CE Guide sub-blade with generous legible scale */
		sx = w / 760.0f;
		sy = h / 540.0f;
		s = lu_clampf(sx < sy ? sx : sy, 0.94f, 2.20f);
		L->s = s;
		L->active_x = x;
		L->active_y = y;
		L->active_w = w;
		L->active_h = h;
		L->top_h = 0.0f;
		L->cx = x;
		L->cy = y;
		L->cw = w;
		L->ch = h;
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

/* Profile geometry helpers. */

static void compute_profile_boxes(const struct fs_live_layout *L, struct profile_boxes *P)
{
	float s = L->s;
	int i;
	memset(P, 0, sizeof(*P));
	P->left_w = floorf(L->cw * 0.54f);
	P->right_x = L->cx + P->left_w + floorf(14.0f * s);
	P->right_w = L->cw - P->left_w - floorf(14.0f * s);
	P->hero_h = floorf(262.0f * s);
	P->auth_y = L->cy + P->hero_h + floorf(12.0f * s);
	P->auth_h = L->ch - P->hero_h - floorf(12.0f * s);

	P->em_sz = floorf(84.0f * s);
	P->em_x = L->cx + floorf(16.0f * s);
	P->em_y = L->cy + floorf(16.0f * s);
	P->info_x = P->em_x + P->em_sz + floorf(16.0f * s);
	P->info_w = P->left_w - P->em_sz - floorf(48.0f * s);
	P->bar_y = P->em_y + P->em_sz + floorf(50.0f * s);

	P->btn_edit_tag = (SDL_FRect){ P->info_x + P->info_w - floorf(88.0f * s), P->em_y, floorf(88.0f * s), floorf(28.0f * s) };
	{
		float pw = floorf(86.0f * s), py = P->em_y + floorf(56.0f * s);
		for (i = 0; i < 3; i++)
			P->pres_btn[i] = (SDL_FRect){ P->info_x + (float)i * (pw + floorf(7.0f * s)), py, pw, floorf(26.0f * s) };
	}
	{
		float by = P->bar_y + floorf(46.0f * s);
		float bw = floorf((P->left_w - floorf(32.0f * s) - floorf(10.0f * s)) * 0.5f);
		P->btn_copy_code = (SDL_FRect){ P->em_x, by, bw, floorf(31.0f * s) };
		P->btn_copy_key  = (SDL_FRect){ 0.0f, 0.0f, 0.0f, 0.0f };
		P->btn_open_cust = (SDL_FRect){ P->em_x + bw + floorf(10.0f * s), by, bw, floorf(31.0f * s) };
	}

	/* Lower-Left HaloStats.cc Account & Cloud Saves card */
	{
		float ax = L->cx + floorf(16.0f * s);
		float aw = P->left_w - floorf(32.0f * s);
		float ay = P->auth_y;
		float half = floorf((aw - floorf(8.0f * s)) * 0.5f);
		float cg = floorf(6.0f * s);
		P->btn_restore_hw = (SDL_FRect){ 0.0f, 0.0f, 0.0f, 0.0f };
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

/* Customize tab helpers. */


void fs_live_ui_init(struct fs_live_ui_state *ui)
{
	if (!ui) return;
	memset(ui, 0, sizeof(*ui));
	ui->active_tab = FS_LIVE_TAB_PROFILE;
	ui->np_preview_id = -1;
	ui->fg_preview_id = -1;
	ui->visor_preview_id = -1;
	ui->fx_preview_id = -1;
	ui->wskin_preview_id = -1;
	ui->askin_preview_id = -1;
	ui->season_cat_tab = 0;
	ui->chat_pinned_bottom = 1;
	ui->chat_selected_player = -1;
	ui->friends_safety_idx = -1;
	ui->report_also_block = 1;
}

void fs_live_ui_tick(struct fs_live_ui_state *ui, const struct fs_faberlive_state *live)
{
	int rm, i, unread = 0;
	long max_id = 0;
	int viewing_chat;
	if (!ui || !live) return;
	rm = live->selected_room;
	if (rm < 0 || rm >= FS_ROOM_COUNT) return;
	viewing_chat = (ui->active_tab == FS_LIVE_TAB_CHAT && (!ui->overlay_active || ui->guide_sub_open)) ? 1 : 0;
	for (i = 0; i < live->message_count; i++)
	{
		if (live->messages[i].id > max_id)
			max_id = live->messages[i].id;
		if (live->messages[i].id > ui->chat_last_seen_id[rm])
			unread++;
	}
	if (viewing_chat && ui->chat_pinned_bottom)
	{
		if (max_id > ui->chat_last_seen_id[rm])
			ui->chat_last_seen_id[rm] = max_id;
		ui->chat_unread[rm] = 0;
	}
	else if (ui->chat_last_seen_id[rm] == 0 && max_id > 0 && !viewing_chat)
	{
		ui->chat_last_seen_id[rm] = max_id;
		ui->chat_unread[rm] = 0;
	}
	else if (unread > 0)
	{
		ui->chat_unread[rm] = unread;
	}
}

void lu_draw_text_wrapped_2(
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


void lu_draw_text_wrapped_n(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float x, float y,
	int px_size,
	unsigned char r, unsigned char g, unsigned char b,
	float max_w,
	float line_h,
	int max_lines,
	int *out_lines)
{
	char line_buf[256];
	const char *p = text;
	int lines = 0;
	if (max_lines < 1) max_lines = 1;
	if (!p || !p[0]) { if (out_lines) *out_lines = 1; return; }
	while (*p && lines < max_lines)
	{
		size_t len = strlen(p);
		size_t fit = len;
		if (len >= sizeof(line_buf)) len = sizeof(line_buf) - 1;
		memcpy(line_buf, p, len);
		line_buf[len] = '\0';
		if (lines == max_lines - 1 || (float)fs_art_measure_text(art, font_id, px_size, line_buf) <= max_w)
		{
			fs_art_draw_text(art, font_id, line_buf, x, y + (float)lines * line_h, px_size, r, g, b, 255, max_w);
			lines++;
			break;
		}
		fit = len;
		while (fit > 6)
		{
			size_t cand = fit - 1;
			line_buf[cand] = '\0';
			if ((float)fs_art_measure_text(art, font_id, px_size, line_buf) <= max_w)
			{
				size_t ws = cand;
				while (ws > 4 && line_buf[ws - 1] != ' ') ws--;
				fit = (ws > 4) ? ws : cand;
				break;
			}
			fit = cand;
		}
		memcpy(line_buf, p, fit);
		line_buf[fit] = '\0';
		fs_art_draw_text(art, font_id, line_buf, x, y + (float)lines * line_h, px_size, r, g, b, 255, max_w);
		lines++;
		p += fit;
		while (*p == ' ') p++;
	}
	if (out_lines) *out_lines = (lines > 0 ? lines : 1);
}

void lu_draw_scrollbar(
	struct fs_art_ctx *art,
	float x, float y, float h, float s,
	int scroll_idx, int visible_cnt, int total_cnt,
	unsigned char r, unsigned char g, unsigned char b)
{
	float tw, th, ty, frac, max_scroll;
	if (!art || total_cnt <= visible_cnt || visible_cnt <= 0 || h <= 16.0f * s)
		return;
	tw = floorf(5.0f * s);
	if (tw < 4.0f) tw = 4.0f;
	fs_art_draw_rounded_box(art, x, y, tw, h, tw * 0.5f, 255, 255, 255, 28);
	th = floorf(h * ((float)visible_cnt / (float)total_cnt));
	if (th < floorf(22.0f * s)) th = floorf(22.0f * s);
	max_scroll = (float)(total_cnt - visible_cnt);
	frac = (max_scroll > 0.0f) ? ((float)scroll_idx / max_scroll) : 0.0f;
	if (frac < 0.0f) frac = 0.0f;
	if (frac > 1.0f) frac = 1.0f;
	ty = y + floorf((h - th) * frac);
	fs_art_draw_rounded_box(art, x, ty, tw, th, tw * 0.5f, r, g, b, 210);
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
	int total_ach = live->stats.achievements_unlocked;
	int sum_hub_ach = 0;
	char line[256], short_pk[64];
	const struct fs_faberce_cosmetics *c = &live->cosmetics;
	int i;

	if (live->hubs.loaded)
	{
		if (live->hubs.combined_gamerscore > total_gs)
			total_gs = live->hubs.combined_gamerscore;
		for (i = 0; i < FS_HUB_GAME_COUNT; i++)
			sum_hub_ach += live->hubs.games[i].ach_unlocked;
		if (sum_hub_ach > total_ach)
			total_ach = sum_hub_ach;
	}

	compute_profile_boxes(L, &P);

	/* Top-Left: Gamercard Hero Panel */
	fs_art_draw_glass_panel(art, L->cx, L->cy, P.left_w, P.hero_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 240, T->pri_r, T->pri_g, T->pri_b, 210, 1);

	/* Live FaberCE Emblem Tile + Rounded Nameplate Header Strip (zero corner leaks!) */
	if (cos_ctx)
	{
		float np_h = floorf(62.0f * s);
		fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, c->nameplate,
			L->cx + 1.5f, L->cy + 1.5f, P.left_w - 3.0f, np_h, 11.0f * s, 1, 108);
		fs_art_draw_vgrad(art, L->cx + 2.0f, L->cy + np_h * 0.42f, P.left_w - 4.0f, np_h * 0.60f,
			T->panel_r, T->panel_g, T->panel_b, 0, 232);
	}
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
			lu_pt_in(mx, my, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, 32.0f * s), 1, 34, 197, 94, lu_px(11.5f, s));
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_BOLD, live->gamertag[0] ? live->gamertag : "Spartan",
			P.info_x, P.em_y + 1.0f * s, lu_px(22.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, P.info_w - 96.0f * s);
		fs_art_pill_button(art, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, P.btn_edit_tag.h, "EDIT TAG",
			lu_pt_in_rc(mx, my, &P.btn_edit_tag), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.0f, s));
	}

	snprintf(line, sizeof(line), "%s  |  MCC Tour %d Rank %d  |  %s",
		live->friend_code[0] ? live->friend_code : "FBR-0000",
		live->stats.mcc_tour > 0 ? live->stats.mcc_tour : 1,
		live->stats.mcc_rank > 0 ? live->stats.mcc_rank : 1,
		live->game_detail[0] ? live->game_detail : "In FaberOnline Hub");
	fs_art_draw_text(art, FS_FONT_REGULAR, line, P.info_x, P.em_y + floorf(32.0f * s), lu_px(12.0f, s),
		T->mut_r, T->mut_g, T->mut_b, 255, P.info_w);

	/* Inline Editable Gamercard Motto (cleanly below emblem & status pills) */
	{
		float my_row = P.em_y + P.em_sz + floorf(14.0f * s);
		float mw = P.left_w - floorf(32.0f * s);
		float btn_w = floorf(92.0f * s);
		if (ui->editing_motto)
		{
			fs_art_draw_glass_panel(art, P.em_x, my_row, mw - btn_w - 8.0f * s, 26.0f * s, 6.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 250, 56, 189, 248, 225, 0);
			fs_art_draw_text(art, FS_FONT_REGULAR, ui->motto_input[0] ? ui->motto_input : "Type motto (max 64 chars)...",
				P.em_x + 8.0f * s, my_row + 5.0f * s, lu_px(12.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, mw - btn_w - 24.0f * s);
			fs_art_pill_button(art, P.em_x + mw - btn_w, my_row, btn_w, 26.0f * s, "SAVE MOTTO",
				lu_pt_in(mx, my, P.em_x + mw - btn_w, my_row, btn_w, 26.0f * s), 1, 34, 197, 94, lu_px(10.5f, s));
		}
		else
		{
			char motto_disp[96];
			if (live->motto[0]) snprintf(motto_disp, sizeof(motto_disp), "Motto: \"%s\"", live->motto);
			else snprintf(motto_disp, sizeof(motto_disp), "Motto: Click EDIT MOTTO to set your Spartan tagline");
			fs_art_draw_text(art, FS_FONT_REGULAR, motto_disp, P.em_x, my_row + 5.0f * s, lu_px(12.5f, s),
				live->motto[0] ? 56 : T->mut_r, live->motto[0] ? 189 : T->mut_g, live->motto[0] ? 248 : T->mut_b, 245, mw - btn_w - 12.0f * s);
			fs_art_pill_button(art, P.em_x + mw - btn_w, my_row, btn_w, 26.0f * s, "EDIT MOTTO",
				lu_pt_in(mx, my, P.em_x + mw - btn_w, my_row, btn_w, 26.0f * s), 0, 56, 189, 248, lu_px(10.5f, s));
		}
	}

	{
		static const char *const k_pres[3] = { "ONLINE", "AWAY", "OFFLINE" };
		static const unsigned char pr_c[3][3] = { {34, 197, 94}, {245, 166, 35}, {148, 163, 184} };
		for (i = 0; i < 3; i++)
		{
			fs_art_pill_button(art, P.pres_btn[i].x, P.pres_btn[i].y, P.pres_btn[i].w, P.pres_btn[i].h,
				k_pres[i], lu_pt_in_rc(mx, my, &P.pres_btn[i]), live->presence_mode == i,
				pr_c[i][0], pr_c[i][1], pr_c[i][2], lu_px(10.5f, s));
		}
	}

	/* 5,000G Visor Bar */
	{
		float bar_w = P.left_w - floorf(32.0f * s);
		snprintf(line, sizeof(line), "SUITE GAMERSCORE: %d / 5,000 G", total_gs);
		fs_art_draw_text(art, FS_FONT_BOLD, line, P.em_x, P.bar_y, lu_px(14.0f, s), 245, 166, 35, 255, bar_w * 0.68f);
		snprintf(line, sizeof(line), "%d Achievements", total_ach);
		fs_art_draw_text_right(art, FS_FONT_REGULAR, line, P.em_x + bar_w, P.bar_y + 2.0f * s,
			lu_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, bar_w * 0.34f);
		fs_art_draw_rounded_box(art, P.em_x, P.bar_y + 22.0f * s, bar_w, 12.0f * s, 6.0f * s, T->surf_r, T->surf_g, T->surf_b, 240);
		if (total_gs > 0)
		{
			float fw = bar_w * ((float)total_gs / 5000.0f);
			if (fw > bar_w) fw = bar_w;
			if (fw < 12.0f * s) fw = 12.0f * s;
			fs_art_draw_visor_bar(art, P.em_x + 2.0f, P.bar_y + 24.0f * s, fw - 4.0f, 8.0f * s, 245, 166, 35, 255);
		}
		fs_art_pill_button(art, P.btn_copy_code.x, P.btn_copy_code.y, P.btn_copy_code.w, P.btn_copy_code.h,
			"COPY FRIEND CODE", lu_pt_in_rc(mx, my, &P.btn_copy_code), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.5f, s));
		fs_art_pill_button(art, P.btn_open_cust.x, P.btn_open_cust.y, P.btn_open_cust.w, P.btn_open_cust.h,
			"CUSTOMIZE SPARTAN >>", lu_pt_in_rc(mx, my, &P.btn_open_cust), 0, 245, 166, 35, lu_px(11.5f, s));
	}

	/* Lower-Left: HaloStats.cc Account & Cloud Saves (raw device ID/key moved to Settings Diagnostics) */
	{
		float ax = L->cx + floorf(16.0f * s), aw = P.left_w - floorf(32.0f * s), ay = P.auth_y;
		(void)short_pk;

		fs_art_draw_glass_panel(art, L->cx, ay, P.left_w, P.auth_h, 12.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 195, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "HALOSTATS.CC ACCOUNT & CLOUD SAVES",
			ax, ay + floorf(12.0f * s), lu_px(13.5f, s), T->pri_r, T->pri_g, T->pri_b, 255, aw);

		snprintf(line, sizeof(line), "Status: %s   (Device ID & Ed25519 key in Settings > Health)",
			live->status_banner[0] ? live->status_banner : "Offline Local Profile");
		fs_art_draw_text(art, FS_FONT_REGULAR, line, ax, ay + floorf(36.0f * s), lu_px(12.0f, s),
			T->mut_r, T->mut_g, T->mut_b, 240, aw);
		fs_art_fill_rect(art->renderer, ax, ay + floorf(57.0f * s), aw, 1.0f, T->border_r, T->border_g, T->border_b, 120);

		if (live->account_signed_in && live->account_username[0])
		{
			fs_art_draw_text(art, FS_FONT_BOLD, "HALOSTATS.CC ACCOUNT CONNECTED  |  UNIFIED SUITE PROFILE",
				ax, ay + floorf(62.0f * s), lu_px(12.0f, s), 34, 197, 94, 255, aw);
			snprintf(line, sizeof(line), "Handle: %s   |   Linked PCs: %d",
				live->account_username,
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
				lu_pt_in_rc(mx, my, &P.btn_link_pc), !live->this_pc_linked,
				live->this_pc_linked ? 34 : T->pri_r, live->this_pc_linked ? 197 : T->pri_g, live->this_pc_linked ? 94 : T->pri_b, lu_px(10.5f, s));
			fs_art_button(art, P.btn_sync_saves.x, P.btn_sync_saves.y, P.btn_sync_saves.w, P.btn_sync_saves.h,
				live->cloud_sync_busy ? "SYNCING SAVES..." : "SYNC CLOUD SAVES",
				lu_pt_in_rc(mx, my, &P.btn_sync_saves), 1,
				56, 189, 248, lu_px(10.5f, s));
			fs_art_pill_button(art, P.btn_sign_out.x, P.btn_sign_out.y, P.btn_sign_out.w, P.btn_sign_out.h,
				"SIGN OUT", lu_pt_in_rc(mx, my, &P.btn_sign_out), 0, 239, 68, 68, lu_px(10.5f, s));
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
				"SIGN IN", lu_pt_in_rc(mx, my, &P.tog_signin), !ui->auth_code_mode && !ui->auth_register_mode, T->pri_r, T->pri_g, T->pri_b, lu_px(9.5f, s));
			fs_art_pill_button(art, P.tog_create.x, P.tog_create.y, P.tog_create.w, P.tog_create.h,
				"NEW ACC", lu_pt_in_rc(mx, my, &P.tog_create), !ui->auth_code_mode && ui->auth_register_mode, 245, 166, 35, lu_px(9.5f, s));
			fs_art_pill_button(art, P.tog_code.x, P.tog_code.y, P.tog_code.w, P.tog_code.h,
				"6-DIGIT CODE", lu_pt_in_rc(mx, my, &P.tog_code), ui->auth_code_mode, 34, 197, 94, lu_px(9.5f, s));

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
					gen_lbl, lu_pt_in_rc(mx, my, &P.btn_gen_code), 1, 34, 197, 94, lu_px(10.0f, s));
				fs_art_pill_button(art, P.btn_copy_dev_code.x, P.btn_copy_dev_code.y, P.btn_copy_dev_code.w, P.btn_copy_dev_code.h,
					"COPY", lu_pt_in_rc(mx, my, &P.btn_copy_dev_code), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
				fs_art_button(art, P.btn_code_login.x, P.btn_code_login.y, P.btn_code_login.w, P.btn_code_login.h,
					"LOGIN CODE", lu_pt_in_rc(mx, my, &P.btn_code_login), 1, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
				fs_art_button(art, P.btn_code_reset.x, P.btn_code_reset.y, P.btn_code_reset.w, P.btn_code_reset.h,
					"RESET PW", lu_pt_in_rc(mx, my, &P.btn_code_reset), 1, 245, 166, 35, lu_px(10.0f, s));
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
						lu_pt_in_rc(mx, my, &P.btn_auth_submit), 1, 245, 166, 35, lu_px(11.5f, s));
				}
				else
				{
					fs_art_button(art, ax, P.in_prof.y, aw, P.btn_auth_submit.h,
						live->auth_busy ? "SIGNING IN & LINKING THIS PC..." : "SIGN IN & AUTO-LINK THIS PC",
						lu_pt_in(mx, my, ax, P.in_prof.y, aw, P.btn_auth_submit.h), 1, T->pri_r, T->pri_g, T->pri_b, lu_px(11.5f, s));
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

	/* Right Column: Dynamic 5-Game Suite Gamerscore */
	fs_art_draw_glass_panel(art, P.right_x, L->cy, P.right_w, L->ch, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 195, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "FIRST-PARTY SUITE GAMERSCORE (5 x 1,000 G)",
		P.right_x + floorf(16.0f * s), L->cy + floorf(12.0f * s), lu_px(13.5f, s), 245, 166, 35, 255, P.right_w - floorf(32.0f * s));
	{
		static const char *const k_gnames[5] = { "FaberCE", "Halo 3 (FaberH3)", "Halo 3: ODST", "Halo SPV3", "Stubbs the Zombie" };
		static const char *const k_gsub[5] = { "Multiplayer Forge & Firefight", "Halo 3 Campaign & Multiplayer", "Campaign & ODST Firefight", "SPV3 Campaign (Net v14)", "Confluence Engine (Net v12)" };
		static const unsigned char g_c[5][3] = { {56, 189, 248}, {235, 178, 52}, {245, 196, 48}, {167, 139, 250}, {34, 197, 94} };
		int g_scores[5];
		float cards_top = L->cy + floorf(42.0f * s);
		float cards_bot = P.btn_jump_games.y - floorf(12.0f * s);
		float gap = floorf(7.0f * s);
		float card_h = floorf((cards_bot - cards_top - gap * 4.0f) / 5.0f);
		float bx = P.right_x + floorf(16.0f * s), bw = P.right_w - floorf(32.0f * s);

		g_scores[0] = (live->hubs.loaded && live->hubs.games[0].gamerscore > live->stats.games[0].gamerscore)
			? live->hubs.games[0].gamerscore : live->stats.games[0].gamerscore;
		g_scores[1] = live->hubs.games[2].gamerscore;
		g_scores[2] = live->hubs.games[3].gamerscore;
		g_scores[3] = live->stats.games[2].gamerscore;
		g_scores[4] = live->stats.games[3].gamerscore;

		for (i = 0; i < 5; i++)
		{
			float ry = cards_top + (float)i * (card_h + gap);
			int gs = g_scores[i];
			float gp = (float)gs / 1000.0f;
			if (gp < 0.0f) gp = 0.0f;
			if (gp > 1.0f) gp = 1.0f;

			fs_art_draw_glass_panel(art, bx, ry, bw, card_h, 9.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 232, g_c[i][0], g_c[i][1], g_c[i][2], 145, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, k_gnames[i], bx + 12.0f * s, ry + floorf(6.0f * s),
				lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, bw - 134.0f * s);
			snprintf(line, sizeof(line), "%d / 1,000 G", gs);
			fs_art_draw_text_right(art, FS_FONT_BOLD, line, bx + bw - 12.0f * s, ry + floorf(7.0f * s),
				lu_px(11.5f, s), g_c[i][0], g_c[i][1], g_c[i][2], 255, 126.0f * s);
			fs_art_draw_text(art, FS_FONT_REGULAR, k_gsub[i], bx + 12.0f * s, ry + floorf(25.0f * s),
				lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, bw - 24.0f * s);
			fs_art_draw_rounded_box(art, bx + 12.0f * s, ry + card_h - floorf(12.0f * s), bw - 24.0f * s, floorf(5.0f * s),
				2.5f * s, T->chrome_r, T->chrome_g, T->chrome_b, 240);
			if (gs > 0)
			{
				fs_art_draw_rounded_box(art, bx + 12.0f * s, ry + card_h - floorf(12.0f * s),
					(bw - 24.0f * s) * gp, floorf(5.0f * s), 2.5f * s, g_c[i][0], g_c[i][1], g_c[i][2], 255);
			}
		}
	}

	fs_art_button(art, P.btn_jump_games.x, P.btn_jump_games.y, P.btn_jump_games.w, P.btn_jump_games.h,
		"JUMP TO GAMES", lu_pt_in_rc(mx, my, &P.btn_jump_games), 1, 245, 166, 35, lu_px(11.5f, s));
	fs_art_button(art, P.btn_full_prof.x, P.btn_full_prof.y, P.btn_full_prof.w, P.btn_full_prof.h,
		ui->overlay_active ? "FULL PROFILE" : "FULL PROFILE [F1]",
		lu_pt_in_rc(mx, my, &P.btn_full_prof), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(11.5f, s));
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
		int hov = lu_pt_in(mx, my, gx, gy, cw, ch);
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
			fs_art_draw_rounded_top_texture(art, art->card_art[i], gx + 1.5f, gy + 1.5f, cw - 3.0f, ch * 0.52f, 10.0f * s, 255, 255, 255, 240);
		fs_art_draw_vgrad(art, gx + 1.5f, gy + ch * 0.24f, cw - 3.0f, ch * 0.30f, T->panel_r, T->panel_g, T->panel_b, 16, 248);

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
			lu_pt_in(mx, my, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s)),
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
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	/* Clean 2-column split: ZERO horizontal side-scroll for game names!
	 * Left vertical rail shows all 7 entries simultaneously (OVERALL + 6 Suite titles). */
	static const char *const k_rail_names[7] = {
		"OVERALL", "FABERCE", "OPENFORGE", "FABER H2", "FABER H3", "FABER ODST", "FABER REACH"
	};
	static const char *const k_rail_titles[7] = {
		"OVERALL SUITE CAREER", "HALO: COMBAT EVOLVED", "OPENFORGE STUDIO",
		"HALO 2 (FABERH2)", "HALO 3 (FABERH3)", "HALO 3: ODST", "HALO: REACH"
	};
	static const unsigned char k_gc[7][3] = {
		{163, 230, 53}, {56, 189, 248}, {52, 211, 153},
		{96, 165, 250}, {235, 178, 52}, {245, 196, 48}, {120, 198, 224}
	};
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float gap = floorf(10.0f * s);
	float rail_w = floorf(154.0f * s);
	float bot_h = floorf(42.0f * s);
	float rx = L->cx + rail_w + floorf(12.0f * s);
	float rw = L->cw - rail_w - floorf(12.0f * s);
	float body_h = L->ch - bot_h - floorf(10.0f * s);
	float row_h = floorf((body_h - gap * 0.5f * 6.0f) / 7.0f);
	float card_h = floorf((body_h - gap * 2.0f) * 0.30f);
	float prog_y = L->cy + card_h * 2.0f + gap * 2.0f;
	float prog_h = body_h - (card_h * 2.0f + gap * 2.0f);
	float cw3 = floorf((rw - gap * 2.0f) / 3.0f);
	int sel = (ui ? ui->stats_game_sel : 0);
	int gs_vals[7], ach_done[7], ach_tot[7], matches_vals[7], xp_vals[7];
	int i;
	char k_lbl[6][36], k_val[6][48], k_sub[6][64], g_badge[24];
	int cur_gs, cur_done, cur_tot;
	float pct;

	if (sel < 0 || sel >= 7) sel = 0;

	/* Populate all 7 vertical rail records from live->hubs + live->stats */
	gs_vals[0] = live->hubs.loaded ? live->hubs.combined_gamerscore : live->stats.combined_gamerscore;
	ach_done[0] = live->stats.achievements_unlocked;
	ach_tot[0] = 500;
	matches_vals[0] = live->stats.total_matches;
	xp_vals[0] = live->stats.career_xp;

	gs_vals[1] = live->hubs.games[0].gamerscore > 0 ? live->hubs.games[0].gamerscore : live->stats.games[0].gamerscore;
	ach_done[1] = live->hubs.games[0].ach_unlocked > 0 ? live->hubs.games[0].ach_unlocked : live->stats.games[0].achievements_unlocked;
	ach_tot[1] = live->hubs.games[0].ach_total > 0 ? live->hubs.games[0].ach_total : 100;
	matches_vals[1] = live->stats.games[0].matches;
	xp_vals[1] = live->stats.games[0].career_xp;

	gs_vals[2] = live->stats.games[1].gamerscore;
	ach_done[2] = live->stats.games[1].achievements_unlocked;
	ach_tot[2] = 60;
	matches_vals[2] = live->stats.games[1].matches;
	xp_vals[2] = live->stats.games[1].career_xp;

	for (i = 0; i < 4; i++)
	{
		int dst = i + 3; /* H2=3, H3=4, ODST=5, Reach=6 -> hubs.games[1..4] */
		int src = i + 1;
		gs_vals[dst] = live->hubs.games[src].gamerscore;
		ach_done[dst] = live->hubs.games[src].ach_unlocked;
		ach_tot[dst] = live->hubs.games[src].ach_total > 0 ? live->hubs.games[src].ach_total : 100;
		matches_vals[dst] = 0;
		xp_vals[dst] = 0;
	}

	/* Left Vertical Game Rail (all 7 visible at once, black active / readable grey inactive) */
	for (i = 0; i < 7; i++)
	{
		float ry = L->cy + (float)i * (row_h + gap * 0.5f);
		int is_sel = (i == sel);
		int hov = lu_pt_in(mx, my, L->cx, ry, rail_w, row_h);
		snprintf(g_badge, sizeof(g_badge), "%dG", gs_vals[i]);
		if (is_sel)
		{
			fs_art_draw_rounded_box(art, L->cx, ry, rail_w, row_h, floorf(7.0f * s), 163, 230, 53, 255);
			fs_art_draw_text(art, FS_FONT_BOLD, k_rail_names[i],
				L->cx + floorf(10.0f * s), ry + floorf((row_h - 14.0f * s) * 0.5f),
				lu_px(12.0f, s), 11, 15, 20, 255, rail_w - floorf(56.0f * s));
			fs_art_draw_text_right(art, FS_FONT_BOLD, g_badge,
				L->cx + rail_w - floorf(8.0f * s), ry + floorf((row_h - 13.0f * s) * 0.5f),
				lu_px(11.0f, s), 11, 15, 20, 215, floorf(48.0f * s));
		}
		else
		{
			fs_art_draw_rounded_box(art, L->cx, ry, rail_w, row_h, floorf(7.0f * s),
				T->surf_r, T->surf_g, T->surf_b, hov ? 245 : 195);
			fs_art_draw_rounded_outline(art, L->cx, ry, rail_w, row_h, floorf(7.0f * s),
				hov ? k_gc[i][0] : T->border_r, hov ? k_gc[i][1] : T->border_g, hov ? k_gc[i][2] : T->border_b, hov ? 210 : 120);
			fs_art_draw_text(art, FS_FONT_BOLD, k_rail_names[i],
				L->cx + floorf(10.0f * s), ry + floorf((row_h - 14.0f * s) * 0.5f),
				lu_px(12.0f, s), hov ? 242 : 154, hov ? 248 : 165, hov ? 255 : 180, 255, rail_w - floorf(56.0f * s));
			fs_art_draw_text_right(art, FS_FONT_REGULAR, g_badge,
				L->cx + rail_w - floorf(8.0f * s), ry + floorf((row_h - 13.0f * s) * 0.5f),
				lu_px(11.0f, s), 132, 144, 158, 255, floorf(48.0f * s));
		}
	}
	fs_art_fill_rect(art->renderer, L->cx + rail_w + floorf(5.0f * s), L->cy, 1.0f, body_h, 255, 255, 255, 36);

	/* Right Detail Column: 6 Game-Tailored KPI Tiles + Achievements Progress Card */
	cur_gs = gs_vals[sel];
	cur_done = ach_done[sel];
	cur_tot = ach_tot[sel] > 0 ? ach_tot[sel] : 100;
	pct = (sel == 0) ? ((float)cur_gs / 5000.0f) : ((float)cur_gs / 1000.0f);
	if (pct < 0.0f) pct = 0.0f;
	if (pct > 1.0f) pct = 1.0f;

	snprintf(k_lbl[0], sizeof(k_lbl[0]), "GAMERSCORE");
	snprintf(k_val[0], sizeof(k_val[0]), sel == 0 ? "%d / 5,000 G" : "%d / 1,000 G", cur_gs);
	snprintf(k_sub[0], sizeof(k_sub[0]), "%s", k_rail_titles[sel]);

	snprintf(k_lbl[1], sizeof(k_lbl[1]), "CAREER PROGRESSION");
	snprintf(k_val[1], sizeof(k_val[1]), "%d XP", xp_vals[sel]);
	snprintf(k_sub[1], sizeof(k_sub[1]), "MCC Tour %d | Rank %d",
		live->stats.mcc_tour > 0 ? live->stats.mcc_tour : 1, live->stats.mcc_rank > 0 ? live->stats.mcc_rank : 1);

	snprintf(k_lbl[2], sizeof(k_lbl[2]), "SESSIONS LOGGED");
	snprintf(k_val[2], sizeof(k_val[2]), "%d Matches", matches_vals[sel]);
	snprintf(k_sub[2], sizeof(k_sub[2]), sel == 0 ? "%.1f Hours Logged" : "Synced via halostats.cc",
		(double)live->stats.total_seconds / 3600.0);

	snprintf(k_lbl[3], sizeof(k_lbl[3]), "ACHIEVEMENTS");
	snprintf(k_val[3], sizeof(k_val[3]), "%d / %d", cur_done, cur_tot);
	snprintf(k_sub[3], sizeof(k_sub[3]), "MCC-Mirrored Tracking");

	if (sel == 0)
	{
		snprintf(k_lbl[4], sizeof(k_lbl[4]), "MEDALS & SPREE");
		snprintf(k_val[4], sizeof(k_val[4]), "%d Medals", live->stats.total_medals);
		snprintf(k_sub[4], sizeof(k_sub[4]), "Best Spree: %d", live->stats.best_spree);
		snprintf(k_lbl[5], sizeof(k_lbl[5]), "RANKED RECORD");
		snprintf(k_val[5], sizeof(k_val[5]), "%dW - %dL", live->stats.ranked_wins, live->stats.ranked_losses);
		snprintf(k_sub[5], sizeof(k_sub[5]), "Skill Points: %d", live->stats.ranked_points);
	}
	else if (sel == 2)
	{
		snprintf(k_lbl[4], sizeof(k_lbl[4]), "FORGE STUDIO");
		snprintf(k_val[4], sizeof(k_val[4]), "%d Runs", matches_vals[sel]);
		snprintf(k_sub[4], sizeof(k_sub[4]), "Maps, Packs & Lightmaps");
		snprintf(k_lbl[5], sizeof(k_lbl[5]), "ONLINE STATUS");
		snprintf(k_val[5], sizeof(k_val[5]), "SharedForge");
		snprintf(k_sub[5], sizeof(k_sub[5]), "Local + Cloud Verified");
	}
	else
	{
		int hidx = (sel == 1) ? 0 : (sel - 2);
		snprintf(k_lbl[4], sizeof(k_lbl[4]), "ONLINE PLAYERS");
		snprintf(k_val[4], sizeof(k_val[4]), "%d Online", live->hubs.games[hidx].online_count);
		snprintf(k_sub[4], sizeof(k_sub[4]), "Active right now");
		snprintf(k_lbl[5], sizeof(k_lbl[5]), "OPEN LOBBIES");
		snprintf(k_val[5], sizeof(k_val[5]), "%d Lobbies", live->hubs.games[hidx].lobby_count);
		snprintf(k_sub[5], sizeof(k_sub[5]), "Direct / Punch / Relay");
	}

	for (i = 0; i < 6; i++)
	{
		int col = i % 3, row = i / 3;
		float kx = rx + (float)col * (cw3 + gap);
		float ky = L->cy + (float)row * (card_h + gap);
		fs_art_draw_glass_panel(art, kx, ky, cw3, card_h, 10.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, k_gc[sel][0], k_gc[sel][1], k_gc[sel][2], 175, 0);
		fs_art_draw_visor_bar(art, kx + 12.0f * s, ky + 3.0f * s, cw3 - 24.0f * s, 2.5f * s, k_gc[sel][0], k_gc[sel][1], k_gc[sel][2], 185);
		fs_art_draw_text(art, FS_FONT_BOLD, k_lbl[i], kx + 14.0f * s, ky + 11.0f * s, lu_px(11.0f, s), k_gc[sel][0], k_gc[sel][1], k_gc[sel][2], 255, cw3 - 28.0f * s);
		fs_art_draw_text(art, FS_FONT_BOLD, k_val[i], kx + 14.0f * s, ky + 30.0f * s, lu_px(19.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw3 - 28.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, k_sub[i], kx + 14.0f * s, ky + card_h - floorf(22.0f * s), lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, cw3 - 28.0f * s);
	}

	/* Bottom Progress Panel */
	fs_art_draw_glass_panel(art, rx, prog_y, rw, prog_h, 10.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236, k_gc[sel][0], k_gc[sel][1], k_gc[sel][2], 175, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, k_rail_titles[sel],
		rx + 16.0f * s, prog_y + 12.0f * s, lu_px(13.0f, s), k_gc[sel][0], k_gc[sel][1], k_gc[sel][2], 255, rw - 160.0f * s);
	{
		char pct_txt[32];
		snprintf(pct_txt, sizeof(pct_txt), "%d%% Complete", (int)(pct * 100.0f + 0.5f));
		fs_art_draw_text_right(art, FS_FONT_BOLD, pct_txt,
			rx + rw - 16.0f * s, prog_y + 12.0f * s, lu_px(12.5f, s), 245, 196, 48, 255, 120.0f * s);
	}
	fs_art_draw_rounded_box(art, rx + 16.0f * s, prog_y + 38.0f * s, rw - 32.0f * s, 10.0f * s, 5.0f * s,
		T->chrome_r, T->chrome_g, T->chrome_b, 240);
	if (pct > 0.005f)
		fs_art_draw_visor_bar(art, rx + 16.0f * s, prog_y + 38.0f * s, (rw - 32.0f * s) * pct, 10.0f * s,
			k_gc[sel][0], k_gc[sel][1], k_gc[sel][2], 255);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		"Use Up/Down or click any game on the left rail to switch records. Emblem & Nameplate stay shared across all Suite titles.",
		rx + 16.0f * s, prog_y + 58.0f * s, lu_px(11.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - 32.0f * s);

	{
		float ay = L->cy + L->ch - bot_h + floorf(4.0f * s);
		fs_art_button(art, rx, ay, floorf(192.0f * s), floorf(34.0f * s), "REFRESH LIVE STATS",
			lu_pt_in(mx, my, rx, ay, floorf(192.0f * s), floorf(34.0f * s)), 1, T->pri_r, T->pri_g, T->pri_b, lu_px(11.5f, s));
		fs_art_button(art, rx + floorf(204.0f * s), ay, floorf(268.0f * s), floorf(34.0f * s), "OPEN HALOSTATS.CC LEADERBOARD [F1]",
			lu_pt_in(mx, my, rx + floorf(204.0f * s), ay, floorf(268.0f * s), floorf(34.0f * s)), 0, 245, 166, 35, lu_px(11.5f, s));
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

	lu_draw_live_panel(ui, ov_themes, art, FS_OV_BMP_CARD_BG, L->cx, L->cy, L->cw, top_h, 9.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 180, 0);
	snprintf(hdr, sizeof(hdr),
		"OVERLAY THEMES FOLDER (Suite\\OverlayThemes\\)  |  Active: %s  |  Applies strictly to [Alt+F1] Overlay",
		(cfg && cfg->overlay_theme[0]) ? cfg->overlay_theme : "Halo_CE_Classic");
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 12.0f * s, L->cy + 11.0f * s,
		lu_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, L->cw - floorf(300.0f * s));
	fs_art_pill_button(art, L->cx + L->cw - floorf(284.0f * s), L->cy + 5.0f * s, floorf(122.0f * s), floorf(28.0f * s),
		"RESCAN FOLDERS", lu_pt_in(mx, my, L->cx + L->cw - floorf(284.0f * s), L->cy + 5.0f * s, floorf(122.0f * s), floorf(28.0f * s)),
		0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.0f, s));
	fs_art_pill_button(art, L->cx + L->cw - floorf(154.0f * s), L->cy + 5.0f * s, floorf(144.0f * s), floorf(28.0f * s),
		"OPEN THEMES FOLDER", lu_pt_in(mx, my, L->cx + L->cw - floorf(154.0f * s), L->cy + 5.0f * s, floorf(144.0f * s), floorf(28.0f * s)),
		0, 236, 72, 153, lu_px(10.0f, s));

	lu_draw_live_panel(ui, ov_themes, art, FS_OV_BMP_CARD_BG, L->cx, list_y, L->cw, list_h, 10.0f * s,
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
		int hov = lu_pt_in(mx, my, L->cx + 8.0f * s, ry, rw, rh);
		int gp_foc = (ui->overlay_active && ui->guide_sub_open && ui->guide_focus_zone == 1 && ui->sub_focus_idx == tidx);
		char meta[220];
		float sw_x;
		if (!th) continue;

		lu_draw_live_panel(ui, ov_themes, art, is_act ? FS_OV_BMP_BTN_ACTIVE : FS_OV_BMP_CARD_BG,
			L->cx + 8.0f * s, ry, rw, rh, 9.0f * s,
			is_act ? T->surf_r : T->chrome_r, is_act ? T->surf_g : T->chrome_g, is_act ? T->surf_b : T->chrome_b, 235,
			gp_foc ? 56 : (is_act ? th->palette.pri_r : (hov ? T->sec_r : T->border_r)),
			gp_foc ? 189 : (is_act ? th->palette.pri_g : (hov ? T->sec_g : T->border_g)),
			gp_foc ? 248 : (is_act ? th->palette.pri_b : (hov ? T->sec_b : T->border_b)),
			(is_act || gp_foc) ? 255 : 175, (is_act || gp_foc));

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
			lu_pt_in(mx, my, L->cx + 8.0f * s + rw - floorf(138.0f * s), ry + floorf(14.0f * s), floorf(124.0f * s), floorf(30.0f * s)),
			is_act, th->palette.pri_r, th->palette.pri_g, th->palette.pri_b, lu_px(10.5f, s));
	}
}


static const char *const k_report_cat_labels[6] = {
	"Harassment", "Hate Speech", "Voice Abuse", "Spam / Scam", "Cheating", "Inappropriate"
};
static const char *const k_report_cat_keys[6] = {
	"harassment", "hate_speech", "voice_abuse", "spam_scam", "cheating_exploits", "inappropriate_content"
};

void fs_live_ui_open_report(
	struct fs_live_ui_state *ui,
	const char *target_id,
	const char *target_name,
	const char *surface,
	const char *context_ref)
{
	if (!ui || !target_id || !target_id[0]) return;
	ui->report_open = 1;
	snprintf(ui->report_target_id, sizeof(ui->report_target_id), "%s", target_id);
	snprintf(ui->report_target_name, sizeof(ui->report_target_name), "%s",
		(target_name && target_name[0]) ? target_name : target_id);
	snprintf(ui->report_surface, sizeof(ui->report_surface), "%s",
		(surface && surface[0]) ? surface : "chat");
	snprintf(ui->report_context_ref, sizeof(ui->report_context_ref), "%s",
		context_ref ? context_ref : "");
	ui->report_category = 0;
	ui->report_notes[0] = '\0';
	ui->report_notes_cursor = 0;
	ui->report_also_block = 1;
}

void fs_live_ui_render_report_modal(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	float x, float y, float w, float h, float s,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float mw, mh, m_x, m_y, pad, cw, ch, cgap, gx, gy, ny, nh, ay, by, bw;
	char hdr[96], note_lbl[240];
	int i;

	if (!art || !ui || !ui->report_open) return;
	if (s < 0.85f) s = 0.85f;
	if (s > 1.45f) s = 1.45f;
	mw = floorf(476.0f * s);
	mh = floorf(378.0f * s);
	if (mw > w - 24.0f) mw = w - 24.0f;
	if (mh > h - 24.0f) mh = h - 24.0f;
	m_x = x + floorf((w - mw) * 0.5f);
	m_y = y + floorf((h - mh) * 0.5f);
	pad = floorf(18.0f * s);

	fs_art_draw_rounded_box(art, x, y, w, h, 0.0f, 3, 7, 14, 185);
	fs_art_draw_glass_panel(art, m_x, m_y, mw, mh, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 250, 239, 68, 68, 220, 1);

	snprintf(hdr, sizeof(hdr), "REPORT PLAYER: %s", ui->report_target_name[0] ? ui->report_target_name : ui->report_target_id);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, m_x + pad, m_y + floorf(14.0f * s), lu_px(15.0f, s),
		248, 113, 113, 255, mw - pad * 2.0f - 32.0f * s);
	fs_art_pill_button(art, m_x + mw - pad - 26.0f * s, m_y + floorf(12.0f * s), 26.0f * s, 24.0f * s, "X",
		lu_pt_in(mx, my, m_x + mw - pad - 26.0f * s, m_y + floorf(12.0f * s), 26.0f * s, 24.0f * s),
		0, 239, 68, 68, lu_px(11.0f, s));

	fs_art_draw_text(art, FS_FONT_REGULAR, "Select a reason (immutable evidence captured server-side):",
		m_x + pad, m_y + floorf(42.0f * s), lu_px(11.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, mw - pad * 2.0f);

	cgap = floorf(8.0f * s);
	cw = floorf((mw - pad * 2.0f - cgap * 2.0f) / 3.0f);
	ch = floorf(30.0f * s);
	gx = m_x + pad;
	gy = m_y + floorf(66.0f * s);
	for (i = 0; i < 6; i++)
	{
		float px = gx + (float)(i % 3) * (cw + cgap);
		float py = gy + (float)(i / 3) * (ch + cgap);
		fs_art_pill_button(art, px, py, cw, ch, k_report_cat_labels[i],
			lu_pt_in(mx, my, px, py, cw, ch), ui->report_category == i,
			ui->report_category == i ? 239 : 148,
			ui->report_category == i ? 68 : 163,
			ui->report_category == i ? 68 : 184, lu_px(10.5f, s));
	}

	ny = gy + (ch + cgap) * 2.0f + floorf(10.0f * s);
	nh = floorf(82.0f * s);
	fs_art_draw_glass_panel(art, m_x + pad, ny, mw - pad * 2.0f, nh, 8.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 248, 245, 166, 35, 195, 0);
	snprintf(note_lbl, sizeof(note_lbl), "%s",
		ui->report_notes[0] ? ui->report_notes : "Optional context (200 chars max)...");
	lu_draw_text_wrapped_n(art, FS_FONT_REGULAR, note_lbl,
		m_x + pad + 10.0f * s, ny + 10.0f * s, lu_px(12.0f, s),
		ui->report_notes[0] ? T->txt_r : T->mut_r,
		ui->report_notes[0] ? T->txt_g : T->mut_g,
		ui->report_notes[0] ? T->txt_b : T->mut_b,
		mw - pad * 2.0f - 20.0f * s, floorf(17.0f * s), 4, NULL);

	ay = ny + nh + floorf(12.0f * s);
	fs_art_pill_button(art, m_x + pad, ay, mw - pad * 2.0f, floorf(30.0f * s),
		ui->report_also_block ? "[X] Also Block & Mute this player (hides lobbies + masks name)"
							  : "[ ] Also Block & Mute this player (hides lobbies + masks name)",
		lu_pt_in(mx, my, m_x + pad, ay, mw - pad * 2.0f, floorf(30.0f * s)),
		ui->report_also_block, ui->report_also_block ? 239 : 148,
		ui->report_also_block ? 68 : 163, ui->report_also_block ? 68 : 184, lu_px(10.5f, s));

	fs_art_draw_text(art, FS_FONT_REGULAR, "Evidence captured automatically. Reviewed by a human moderator.",
		m_x + pad, ay + floorf(40.0f * s), lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 240, mw - pad * 2.0f);

	by = m_y + mh - floorf(48.0f * s);
	bw = floorf((mw - pad * 2.0f - floorf(12.0f * s)) * 0.5f);
	fs_art_pill_button(art, m_x + pad, by, bw, floorf(34.0f * s), "CANCEL",
		lu_pt_in(mx, my, m_x + pad, by, bw, floorf(34.0f * s)), 0, 148, 163, 184, lu_px(12.0f, s));
	fs_art_button(art, m_x + pad + bw + floorf(12.0f * s), by, bw, floorf(34.0f * s), "SUBMIT REPORT",
		lu_pt_in(mx, my, m_x + pad + bw + floorf(12.0f * s), by, bw, floorf(34.0f * s)),
		1, 239, 68, 68, lu_px(12.0f, s));
}

int fs_live_ui_click_report_modal(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	float x, float y, float w, float h, float s,
	float mx, float my,
	char *out_toast,
	size_t toast_sz)
{
	float mw, mh, m_x, m_y, pad, cw, ch, cgap, gx, gy, ny, nh, ay, by, bw;
	int i;

	if (!ui || !ui->report_open) return FS_LIVE_ACT_NONE;
	if (s < 0.85f) s = 0.85f;
	if (s > 1.45f) s = 1.45f;
	mw = floorf(476.0f * s);
	mh = floorf(378.0f * s);
	if (mw > w - 24.0f) mw = w - 24.0f;
	if (mh > h - 24.0f) mh = h - 24.0f;
	m_x = x + floorf((w - mw) * 0.5f);
	m_y = y + floorf((h - mh) * 0.5f);
	pad = floorf(18.0f * s);
	cgap = floorf(8.0f * s);
	cw = floorf((mw - pad * 2.0f - cgap * 2.0f) / 3.0f);
	ch = floorf(30.0f * s);
	gx = m_x + pad;
	gy = m_y + floorf(66.0f * s);
	ny = gy + (ch + cgap) * 2.0f + floorf(10.0f * s);
	nh = floorf(82.0f * s);
	ay = ny + nh + floorf(12.0f * s);
	by = m_y + mh - floorf(48.0f * s);
	bw = floorf((mw - pad * 2.0f - floorf(12.0f * s)) * 0.5f);

	/* Outside click or X or CANCEL */
	if (!lu_pt_in(mx, my, m_x, m_y, mw, mh) ||
		lu_pt_in(mx, my, m_x + mw - pad - 26.0f * s, m_y + floorf(12.0f * s), 26.0f * s, 24.0f * s) ||
		lu_pt_in(mx, my, m_x + pad, by, bw, floorf(34.0f * s)))
	{
		ui->report_open = 0;
		return FS_LIVE_ACT_NONE;
	}

	for (i = 0; i < 6; i++)
	{
		float px = gx + (float)(i % 3) * (cw + cgap);
		float py = gy + (float)(i / 3) * (ch + cgap);
		if (lu_pt_in(mx, my, px, py, cw, ch))
		{
			ui->report_category = i;
			return FS_LIVE_ACT_NONE;
		}
	}

	if (lu_pt_in(mx, my, m_x + pad, ay, mw - pad * 2.0f, floorf(30.0f * s)))
	{
		ui->report_also_block = ui->report_also_block ? 0 : 1;
		return FS_LIVE_ACT_NONE;
	}

	if (lu_pt_in(mx, my, m_x + pad + bw + floorf(12.0f * s), by, bw, floorf(34.0f * s)))
	{
		int cat = (ui->report_category >= 0 && ui->report_category < 6) ? ui->report_category : 0;
		int also = ui->report_also_block;
		fs_faberlive_submit_report(live, ui->report_target_id, ui->report_target_name,
			k_report_cat_keys[cat], ui->report_surface, ui->report_context_ref, ui->report_notes, also);
		ui->report_open = 0;
		if (out_toast)
		{
			snprintf(out_toast, toast_sz, "%s", also
				? "Report submitted for moderation review & player blocked."
				: "Report submitted for moderation review.");
		}
		return FS_LIVE_ACT_TOAST;
	}

	return FS_LIVE_ACT_NONE;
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
	lu_compute_layout(x, y, w, h, ui->active_tab, ui->hub_embed_mode, &L);
	act = &k_live_tabs[ui->active_tab];

	if (ui->hub_embed_mode == 2)
	{
		fs_live_ui_render_customize(art, cos_ctx, ui, live, &L, mx, my);
		if (ui->report_open) fs_live_ui_render_report_modal(art, ui, x, y, w, h, L.s, mx, my);
		return;
	}

	if (ui->hub_embed_mode == 3)
	{
		if (ui->active_tab == FS_LIVE_TAB_PROFILE)
			render_profile_tab(art, cos_ctx, ui, live, &L, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
			fs_live_ui_render_customize(art, cos_ctx, ui, live, &L, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
			fs_live_ui_render_friends(art, ui, live, &L, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_GAMES)
			render_games_tab(art, ui, rt, setup, &L, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_STATS)
			render_stats_tab(art, ui, live, &L, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_CHAT)
			fs_live_ui_render_chat(art, ui, live, &L, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
			fs_pack_workshop_render(art, ov_themes, packs, live, L.cx, L.cy, L.cw, L.ch, mx, my);
		else if (ui->active_tab == FS_LIVE_TAB_THEMES)
			render_themes_tab(art, ui, ov_themes, cfg, &L, mx, my);
		if (ui->report_open) fs_live_ui_render_report_modal(art, ui, x, y, w, h, L.s, mx, my);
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
			hov = lu_pt_in_rc(mx, my, rc);
			lu_draw_live_panel(ui, ov_themes, art, FS_OV_BMP_TAB_IDLE, rc->x, rc->y, rc->w, rc->h, 11.0f * L.s,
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
		lu_draw_live_panel(ui, ov_themes, art, FS_OV_BMP_PANEL_BG, L.active_x, L.active_y, L.active_w, L.active_h, 14.0f * L.s,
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
				lu_pt_in_rc(mx, my, &L.btn_cr), (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->custom_subtab == 2),
				245, 166, 35, lu_px(10.5f, L.s));
			fs_art_pill_button(art, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h, "SYNC",
				lu_pt_in_rc(mx, my, &L.btn_sync), 0, act->r, act->g, act->b, lu_px(10.5f, L.s));
			fs_art_pill_button(art, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h,
				ui->overlay_active ? "HALOSTATS WEB"
					: ((ov_act && ov_act->strings.guide_btn[0]) ? ov_act->strings.guide_btn : "WEB GUIDE [F1]"),
				lu_pt_in_rc(mx, my, &L.btn_guide), 0, T->sec_r, T->sec_g, T->sec_b, lu_px(10.5f, L.s));
			fs_art_pill_button(art, L.btn_close.x, L.btn_close.y, L.btn_close.w, L.btn_close.h,
				ui->overlay_active ? ((ov_act && ov_act->strings.close_btn[0]) ? ov_act->strings.close_btn : "RESUME [ESC]") : "CLOSE [ESC]",
				lu_pt_in_rc(mx, my, &L.btn_close), 0, 239, 68, 68, lu_px(10.5f, L.s));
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
				lu_pt_in_rc(mx, my, tr), i == ui->active_tab, bd->r, bd->g, bd->b, lu_px(10.5f, L.s));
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
				lu_pt_in_rc(mx, my, tr), tid == ui->active_tab, bd->r, bd->g, bd->b, lu_px(11.0f, L.s));
		}
		snprintf(cr_lbl, sizeof(cr_lbl), "%d cR", live->seasons.credits_balance);
		fs_art_pill_button(art, L.btn_cr.x, L.btn_cr.y, L.btn_cr.w, L.btn_cr.h, cr_lbl,
			lu_pt_in_rc(mx, my, &L.btn_cr), 0, 245, 166, 35, lu_px(10.5f, L.s));
		fs_art_pill_button(art, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h, "SYNC",
			lu_pt_in_rc(mx, my, &L.btn_sync), 0, T->pri_r, T->pri_g, T->pri_b, lu_px(10.5f, L.s));
		fs_art_pill_button(art, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h,
			ui->overlay_active ? "HALOSTATS WEB" : "WEB GUIDE [F1]",
			lu_pt_in_rc(mx, my, &L.btn_guide), 0, T->sec_r, T->sec_g, T->sec_b, lu_px(10.5f, L.s));
		fs_art_draw_visor_bar(art, L.cx, L.active_y + L.top_h - 3.0f * L.s, L.cw, 2.0f * L.s, T->pri_r, T->pri_g, T->pri_b, 150);
	}

	/* 4. Active Panel Body */
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
		render_profile_tab(art, cos_ctx, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
		fs_live_ui_render_customize(art, cos_ctx, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
		fs_live_ui_render_friends(art, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_GAMES)
		render_games_tab(art, ui, rt, setup, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_STATS)
		render_stats_tab(art, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
		fs_live_ui_render_chat(art, ui, live, &L, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
		fs_pack_workshop_render(art, ui->overlay_active ? ov_themes : NULL, packs, live, L.cx, L.cy, L.cw, L.ch, mx, my);
	else if (ui->active_tab == FS_LIVE_TAB_THEMES)
		render_themes_tab(art, ui, ov_themes, cfg, &L, mx, my);

	if (ui->report_open)
		fs_live_ui_render_report_modal(art, ui, x, y, w, h, L.s, mx, my);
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

	lu_compute_layout(x, y, w, h, ui->active_tab, ui->hub_embed_mode, &L);

	if (ui->report_open)
		return fs_live_ui_click_report_modal(ui, live, x, y, w, h, L.s, mx, my, out_toast, toast_sz);

	if (ui->hub_embed_mode == 0)
	{
		if (lu_pt_in_rc(mx, my, &L.btn_close))
			return FS_LIVE_ACT_CLOSE;
	}
	if (ui->hub_embed_mode != 2 && ui->hub_embed_mode != 3)
	{
		if (lu_pt_in_rc(mx, my, &L.btn_guide))
			return FS_LIVE_ACT_OPEN_GUIDE;
		if (lu_pt_in_rc(mx, my, &L.btn_cr))
		{
			ui->active_tab = FS_LIVE_TAB_CUSTOMIZE;
			ui->custom_subtab = 2;
			fs_faberlive_seasons_sync_async(live);
			return FS_LIVE_ACT_NONE;
		}
		if (lu_pt_in_rc(mx, my, &L.btn_sync))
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
			int hit = lu_pt_in_rc(mx, my, &L.top_tab[i]);
			if (!hit && ui->hub_embed_mode == 0 && i != ui->active_tab)
				hit = lu_pt_in_rc(mx, my, &L.spine[i]);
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
			if (lu_pt_in(mx, my, P.btn_edit_tag.x, P.btn_edit_tag.y, P.btn_edit_tag.w, 32.0f * L.s))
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
		else if (lu_pt_in_rc(mx, my, &P.btn_edit_tag))
		{
			ui->editing_tag = 1;
			ui->editing_motto = 0;
			ui->auth_focus = 0;
			snprintf(ui->tag_input, sizeof(ui->tag_input), "%s", live->gamertag);
			ui->tag_cursor = (int)strlen(ui->tag_input);
			return FS_LIVE_ACT_NONE;
		}
		{
			float my_row = P.em_y + P.em_sz + floorf(14.0f * L.s);
			float mw = P.left_w - floorf(32.0f * L.s);
			float btn_w = floorf(92.0f * L.s);
			if (lu_pt_in(mx, my, P.em_x + mw - btn_w, my_row, btn_w, 26.0f * L.s))
			{
				if (ui->editing_motto)
				{
					ui->editing_motto = 0;
					fs_faberlive_set_motto(live, ui->motto_input);
					if (out_toast) snprintf(out_toast, toast_sz, "Updated Gamercard motto.");
					return FS_LIVE_ACT_TOAST;
				}
				else
				{
					ui->editing_motto = 1;
					ui->editing_tag = 0;
					ui->auth_focus = 0;
					snprintf(ui->motto_input, sizeof(ui->motto_input), "%s", live->motto);
					ui->motto_cursor = (int)strlen(ui->motto_input);
					return FS_LIVE_ACT_NONE;
				}
			}
		}

		for (i = 0; i < 3; i++)
		{
			if (lu_pt_in_rc(mx, my, &P.pres_btn[i]))
			{
				fs_faberlive_set_status_mode(live, i);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (lu_pt_in_rc(mx, my, &P.btn_copy_code))
		{
			SDL_SetClipboardText(live->friend_code);
			if (out_toast) snprintf(out_toast, toast_sz, "Copied Friend Code: %s", live->friend_code);
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in_rc(mx, my, &P.btn_copy_key))
		{
			SDL_SetClipboardText(live->ed25519_pubkey);
			if (out_toast) snprintf(out_toast, toast_sz, "Copied Ed25519 public key.");
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in_rc(mx, my, &P.btn_open_cust))
		{
			ui->active_tab = FS_LIVE_TAB_CUSTOMIZE;
			return FS_LIVE_ACT_NONE;
		}
		if (lu_pt_in_rc(mx, my, &P.btn_restore_hw))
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
			if (lu_pt_in_rc(mx, my, &P.btn_link_pc))
			{
				fs_faberlive_auth_link_this_pc(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Linking this PC (%s) to %s...", live->player_id, live->account_username);
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in_rc(mx, my, &P.btn_sync_saves))
			{
				fs_faberlive_cloud_sync_async(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Syncing account saves across all Suite games...");
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in_rc(mx, my, &P.btn_sign_out))
			{
				fs_faberlive_auth_sign_out(live);
				if (out_toast) snprintf(out_toast, toast_sz, "Signed out of HaloStats.cc.");
				return FS_LIVE_ACT_TOAST;
			}
		}
		else
		{
			if (lu_pt_in_rc(mx, my, &P.tog_signin)) { ui->auth_code_mode = 0; ui->auth_register_mode = 0; ui->auth_focus = 0; return FS_LIVE_ACT_NONE; }
			if (lu_pt_in_rc(mx, my, &P.tog_create)) { ui->auth_code_mode = 0; ui->auth_register_mode = 1; ui->auth_focus = 0; return FS_LIVE_ACT_NONE; }
			if (lu_pt_in_rc(mx, my, &P.tog_code))   { ui->auth_code_mode = 1; ui->auth_focus = 0; return FS_LIVE_ACT_NONE; }

			if (ui->auth_code_mode)
			{
				if (lu_pt_in_rc(mx, my, &P.c_in_user)) { ui->auth_focus = 1; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (lu_pt_in_rc(mx, my, &P.c_in_code)) { ui->auth_focus = 4; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (lu_pt_in_rc(mx, my, &P.c_in_pass)) { ui->auth_focus = 2; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				ui->auth_focus = 0;
				if (lu_pt_in_rc(mx, my, &P.btn_gen_code))
				{
					fs_faberlive_auth_generate_device_code(live);
					if (out_toast) snprintf(out_toast, toast_sz, "Generating 6-digit hardware device code...");
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in_rc(mx, my, &P.btn_copy_dev_code))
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
				if (lu_pt_in_rc(mx, my, &P.btn_code_login))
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
				if (lu_pt_in_rc(mx, my, &P.btn_code_reset))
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
				if (lu_pt_in_rc(mx, my, &P.in_user)) { ui->auth_focus = 1; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (lu_pt_in_rc(mx, my, &P.in_pass)) { ui->auth_focus = 2; ui->editing_tag = 0; return FS_LIVE_ACT_NONE; }
				if (ui->auth_register_mode && lu_pt_in_rc(mx, my, &P.in_prof))
				{
					ui->auth_focus = 3; ui->editing_tag = 0; return FS_LIVE_ACT_NONE;
				}
				ui->auth_focus = 0;
				if ((ui->auth_register_mode && lu_pt_in_rc(mx, my, &P.btn_auth_submit)) ||
					(!ui->auth_register_mode && lu_pt_in(mx, my, L.cx + floorf(16.0f * L.s), P.in_prof.y, P.left_w - floorf(32.0f * L.s), P.btn_auth_submit.h)))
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

		if (lu_pt_in_rc(mx, my, &P.btn_jump_games)) { ui->active_tab = FS_LIVE_TAB_GAMES; return FS_LIVE_ACT_NONE; }
		if (lu_pt_in_rc(mx, my, &P.btn_full_prof)) return FS_LIVE_ACT_OPEN_GUIDE;
	}
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
		return fs_live_ui_click_customize(ui, live, &L, mx, my, out_toast, toast_sz);
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
		return fs_live_ui_click_friends(ui, live, &L, mx, my, out_toast, toast_sz);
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
			if (lu_pt_in(mx, my, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s)))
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
		float gap = floorf(10.0f * s);
		float rail_w = floorf(154.0f * s);
		float rx = L.cx + rail_w + floorf(12.0f * s);
		float body_h = L.ch - bot_h - floorf(10.0f * s);
		float row_h = floorf((body_h - gap * 0.5f * 6.0f) / 7.0f);
		float ay = L.cy + L.ch - bot_h + floorf(4.0f * s);
		for (i = 0; i < 7; i++)
		{
			float ry = L.cy + (float)i * (row_h + gap * 0.5f);
			if (lu_pt_in(mx, my, L.cx, ry, rail_w, row_h))
			{
				ui->stats_game_sel = i;
				return FS_LIVE_ACT_NONE;
			}
		}
		if (lu_pt_in(mx, my, rx, ay, floorf(192.0f * s), floorf(34.0f * s)))
		{
			fs_faberlive_refresh_stats_async(live);
			fs_faberlive_hubs_sync_async(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Refreshing 5-game stats & hubs...");
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, rx + floorf(204.0f * s), ay, floorf(268.0f * s), floorf(34.0f * s)))
			return FS_LIVE_ACT_OPEN_GUIDE;
	}
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
		return fs_live_ui_click_chat(ui, live, &L, mx, my, out_toast, toast_sz);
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

		if (lu_pt_in(mx, my, L.cx + L.cw - floorf(284.0f * s), L.cy + 5.0f * s, floorf(122.0f * s), floorf(28.0f * s)))
		{
			fs_overlay_theme_rescan(ov_themes, cfg ? cfg->overlay_theme : "Halo_CE_Classic");
			if (out_toast) snprintf(out_toast, toast_sz, "Rescanned Suite\\OverlayThemes (%d found).", ov_themes->count);
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, L.cx + L.cw - floorf(154.0f * s), L.cy + 5.0f * s, floorf(144.0f * s), floorf(28.0f * s)))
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
			if (lu_pt_in(mx, my, L.cx + 8.0f * s, ry, rw, rh))
			{
				const struct fs_overlay_theme_entry *th = fs_overlay_theme_get(ov_themes, tidx);
				fs_overlay_theme_select_index(ov_themes, tidx);
				if (th && cfg)
				{
					snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "%s", th->folder);
					if (toml_path && toml_path[0])
						fs_config_save(cfg, toml_path);
					if (out_toast) snprintf(out_toast, toast_sz, "Theme set to %s.", th->name);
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
	if (ui->report_open) return 1;
	if (ui->overlay_active && ui->quick_chat_focus) return 1;
	if (ui->overlay_active && !ui->guide_sub_open) return 0;
	if (ui->active_tab == FS_LIVE_TAB_PROFILE && (ui->editing_tag || ui->editing_motto || ui->auth_focus != 0)) return 1;
	if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->editing_clan) return 1;
	if (ui->active_tab == FS_LIVE_TAB_FRIENDS && (ui->friend_input_focus || ui->dm_input_focus)) return 1;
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
	if (ui->report_open)
	{
		append_chars(ui->report_notes, &ui->report_notes_cursor, (int)sizeof(ui->report_notes), text, 0);
		return;
	}
	if (ui->overlay_active && ui->quick_chat_focus)
	{
		append_chars(ui->quick_chat_input, &ui->quick_chat_cursor, (int)sizeof(ui->quick_chat_input), text, 0);
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		fs_pack_workshop_handle_text(packs, text);
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		if (ui->editing_tag)
			append_chars(ui->tag_input, &ui->tag_cursor, (int)sizeof(ui->tag_input), text, 0);
		else if (ui->editing_motto)
			append_chars(ui->motto_input, &ui->motto_cursor, 65, text, 0);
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
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->dm_input_focus)
	{
		append_chars(ui->dm_input, &ui->dm_cursor, (int)sizeof(ui->dm_input), text, 0);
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
	if (ui->report_open)
	{
		if (ui->report_notes_cursor > 0) ui->report_notes[--ui->report_notes_cursor] = '\0';
		return;
	}
	if (ui->overlay_active && ui->quick_chat_focus)
	{
		if (ui->quick_chat_cursor > 0) ui->quick_chat_input[--ui->quick_chat_cursor] = '\0';
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_PACKS && packs)
	{
		fs_pack_workshop_handle_backspace(packs);
		return;
	}
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		if (ui->editing_tag && ui->tag_cursor > 0) ui->tag_input[--ui->tag_cursor] = '\0';
		else if (ui->editing_motto && ui->motto_cursor > 0) ui->motto_input[--ui->motto_cursor] = '\0';
		else if (ui->auth_focus == 1 && ui->auth_user_cursor > 0) ui->auth_user_input[--ui->auth_user_cursor] = '\0';
		else if (ui->auth_focus == 2 && ui->auth_pass_cursor > 0) ui->auth_pass_input[--ui->auth_pass_cursor] = '\0';
		else if (ui->auth_focus == 3 && ui->auth_prof_cursor > 0) ui->auth_prof_input[--ui->auth_prof_cursor] = '\0';
		else if (ui->auth_focus == 4 && ui->auth_code_cursor > 0) ui->auth_code_input[--ui->auth_code_cursor] = '\0';
	}
	else if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE && ui->editing_clan && ui->clan_cursor > 0)
		ui->clan_input[--ui->clan_cursor] = '\0';
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->dm_input_focus && ui->dm_cursor > 0)
		ui->dm_input[--ui->dm_cursor] = '\0';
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
			if (ui->emblem_page > 6) ui->emblem_page = 6;
		}
		else if (ui->custom_subtab == 1)
		{
			ui->np_page += d;
			if (ui->np_page < 0) ui->np_page = 0;
			if (ui->np_page > 16) ui->np_page = 16;
		}
		else if (ui->custom_subtab == 2)
		{
			ui->season_page += d;
			if (ui->season_page < 0) ui->season_page = 0;
			if (ui->season_page > 16) ui->season_page = 16;
		}
	}
	else if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
	{
		if (ui->friends_subtab == 1)
		{
			ui->dm_scroll += d;
			if (ui->dm_scroll < 0) ui->dm_scroll = 0;
		}
		else if (ui->friends_subtab == 2)
		{
			if (ui->sub_focus_col == 1)
			{
				ui->blocked_scroll += d;
				if (ui->blocked_scroll < 0) ui->blocked_scroll = 0;
			}
			else
			{
				ui->recent_scroll += d;
				if (ui->recent_scroll < 0) ui->recent_scroll = 0;
			}
		}
		else if (ui->sub_focus_col == 1)
		{
			ui->online_scroll += d;
			if (ui->online_scroll < 0) ui->online_scroll = 0;
		}
		else
		{
			ui->friends_scroll += d;
			if (ui->friends_scroll < 0) ui->friends_scroll = 0;
		}
	}
	else if (ui->active_tab == FS_LIVE_TAB_CHAT)
	{
		if (d < 0)
		{
			ui->chat_pinned_bottom = 0;
			ui->chat_scroll += d;
			if (ui->chat_scroll < 0) ui->chat_scroll = 0;
		}
		else
		{
			ui->chat_scroll += d;
			if (ui->chat_scroll >= FS_MAX_CHAT_MSGS - 1)
				ui->chat_pinned_bottom = 1;
		}
	}
}

int fs_live_ui_handle_return(struct fs_live_ui_state *ui, struct fs_faberlive_state *live)
{
	if (!ui || !live) return 0;
	if (ui->report_open)
	{
		int cat = (ui->report_category >= 0 && ui->report_category < 6) ? ui->report_category : 0;
		fs_faberlive_submit_report(live, ui->report_target_id, ui->report_target_name,
			k_report_cat_keys[cat], ui->report_surface, ui->report_context_ref, ui->report_notes, ui->report_also_block);
		ui->report_open = 0;
		return 1;
	}
	if (ui->overlay_active && ui->quick_chat_focus && ui->quick_chat_input[0])
	{
		fs_faberlive_send_chat(live, live->selected_room, ui->quick_chat_input);
		ui->quick_chat_input[0] = '\0';
		ui->quick_chat_cursor = 0;
		return 1;
	}
	if (ui->active_tab == FS_LIVE_TAB_PROFILE)
	{
		if (ui->editing_tag)
		{
			ui->editing_tag = 0;
			if (ui->tag_input[0]) fs_faberlive_set_gamertag(live, ui->tag_input);
			return 1;
		}
		if (ui->editing_motto)
		{
			ui->editing_motto = 0;
			fs_faberlive_set_motto(live, ui->motto_input);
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
	if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->dm_input_focus && ui->dm_input[0])
	{
		const char *to = ui->dm_target_id[0] ? ui->dm_target_id : (live->friend_count > 0 ? live->friends[0].player_id : "");
		if (to[0])
			fs_faberlive_send_dm_text(live, to, ui->dm_input);
		ui->dm_input[0] = '\0';
		ui->dm_cursor = 0;
		return 1;
	}
	if (ui->active_tab == FS_LIVE_TAB_FRIENDS && ui->friend_input_focus && ui->friend_input[0])
	{
		if (!fs_faberlive_is_self_id(live, ui->friend_input, ui->friend_input, ui->friend_input))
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

