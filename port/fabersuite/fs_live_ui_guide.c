#include "fs_live_ui_internal.h"
#include "fs_voice.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* =========================================================================
 * 100% Uniform Curved Halo CE [Alt+F1] Guide Blade Overlay
 * Exact same silhouette, rows, quick strip, and CE glass in EVERY program.
 * ========================================================================= */

static void guide_format_clock(char *out, size_t cap)
{
	time_t now = time(NULL);
	struct tm *lt = localtime(&now);
	if (lt)
		snprintf(out, cap, "%02d:%02d", lt->tm_hour, lt->tm_min);
	else
		snprintf(out, cap, "12:00");
}

void fs_live_ui_compute_guide_geom(
	float win_w, float win_h, int sub_open,
	float *out_s, float *out_guide_w,
	float *out_sub_seam_x, float *out_sub_right_x,
	float *out_bump_cy, float *out_bump_r, float *out_bow)
{
	float s = lu_clampf(win_h / 720.0f, 0.85f, 2.20f);
	float gw = floorf((sub_open ? 404.0f : 488.0f) * s);
	float max_gw = floorf(win_w * (sub_open ? 0.36f : 0.44f));
	float seam_x, right_x;
	if (gw > max_gw) gw = max_gw;
	if (gw < floorf(340.0f * s)) gw = floorf(340.0f * s);
	seam_x = gw - floorf(26.0f * s);
	right_x = floorf(win_w * 0.88f);
	if (right_x > gw + floorf(760.0f * s)) right_x = gw + floorf(760.0f * s);
	if (right_x < gw + floorf(420.0f * s) && win_w > gw + floorf(440.0f * s))
		right_x = gw + floorf(420.0f * s);
	if (right_x > win_w - floorf(24.0f * s))
		right_x = win_w - floorf(24.0f * s);

	if (out_s) *out_s = s;
	if (out_guide_w) *out_guide_w = gw;
	if (out_sub_seam_x) *out_sub_seam_x = seam_x;
	if (out_sub_right_x) *out_sub_right_x = right_x;
	if (out_bump_cy) *out_bump_cy = floorf(win_h * 0.255f);
	if (out_bump_r) *out_bump_r = floorf(30.0f * s);
	if (out_bow) *out_bow = floorf(22.0f * s);
}

int fs_live_ui_guide_row_to_tab(int row)
{
	switch (row)
	{
	case 0: return FS_LIVE_TAB_FRIENDS;
	case 1: return FS_LIVE_TAB_CHAT;
	case 2: return FS_LIVE_TAB_GAMES;
	case 3: return FS_LIVE_TAB_CUSTOMIZE;
	case 4: return FS_LIVE_TAB_PROFILE;
	case 5: return FS_LIVE_TAB_THEMES;
	default: return FS_LIVE_TAB_FRIENDS;
	}
}

void fs_live_ui_guide_select_row(struct fs_live_ui_state *ui, int row, int toggle_close)
{
	if (!ui || row < 0 || row >= 6) return;
	if (toggle_close && ui->guide_sub_open && ui->guide_sel_row == row)
	{
		ui->guide_sub_open = 0;
		ui->guide_sub_anim_ms = fs_now_ms();
		ui->guide_sub_anim_t = 0.0f;
		return;
	}
	if (!ui->guide_sub_open)
	{
		ui->guide_sub_anim_ms = fs_now_ms();
		ui->guide_sub_anim_t = 0.0f;
	}
	ui->guide_sel_row = row;
	ui->guide_sub_open = 1;
	ui->guide_focus_zone = 1;
	ui->sub_focus_idx = 0;
	ui->quick_chat_focus = 0;
	ui->active_tab = fs_live_ui_guide_row_to_tab(row);
	ui->editing_tag = 0;
	ui->editing_clan = 0;
	ui->auth_focus = 0;
	ui->friend_input_focus = 0;
}

struct guide_ov_boxes
{
	float s, gw, seam_x, right_x, bump_cy, bump_r, bow;
	float spine_w, inner_w, cap_h, bot_h, pad;
	SDL_FRect card_rc;
	SDL_FRect rows[6];
	SDL_FRect util[4]; /* 0=Status, 1=Mute, 2=Sync, 3=Theme */
	SDL_FRect qchat_rc;
	SDL_FRect footer_rc;
	SDL_FRect sub_top, sub_bot, sub_close, sub_pair_a, sub_pair_b, sub_body;
	int has_pair;
};

static void compute_guide_ov_boxes(
	float mon_w, float mon_h, const struct fs_live_ui_state *ui, struct guide_ov_boxes *G)
{
	int i;
	float cur_y, row_h, row_gap, uw, ugap;
	memset(G, 0, sizeof(*G));
	fs_live_ui_compute_guide_geom(mon_w, mon_h, ui->guide_sub_open,
		&G->s, &G->gw, &G->seam_x, &G->right_x, &G->bump_cy, &G->bump_r, &G->bow);
	G->spine_w = floorf(34.0f * G->s);
	G->cap_h = floorf(56.0f * G->s);
	G->bot_h = floorf(62.0f * G->s);
	G->pad = floorf(20.0f * G->s);
	G->inner_w = G->gw - G->spine_w - G->pad * 2.0f;

	G->card_rc.x = G->pad;
	G->card_rc.y = G->cap_h + floorf(18.0f * G->s);
	G->card_rc.w = G->inner_w;
	G->card_rc.h = floorf(78.0f * G->s);

	cur_y = G->card_rc.y + G->card_rc.h + floorf(16.0f * G->s);
	row_h = floorf(44.0f * G->s);
	row_gap = floorf(4.0f * G->s);
	for (i = 0; i < 6; i++)
	{
		G->rows[i].x = G->pad;
		G->rows[i].y = cur_y + (float)i * (row_h + row_gap);
		G->rows[i].w = G->inner_w;
		G->rows[i].h = row_h;
	}

	cur_y = G->rows[5].y + row_h + floorf(14.0f * G->s);
	ugap = floorf(6.0f * G->s);
	uw = floorf((G->inner_w - ugap * 3.0f) / 4.0f);
	for (i = 0; i < 4; i++)
	{
		G->util[i].x = G->pad + (float)i * (uw + ugap);
		G->util[i].y = cur_y;
		G->util[i].w = uw;
		G->util[i].h = floorf(32.0f * G->s);
	}

	G->qchat_rc.x = G->pad;
	G->qchat_rc.y = cur_y + floorf(38.0f * G->s);
	G->qchat_rc.w = G->inner_w;
	G->qchat_rc.h = floorf(36.0f * G->s);

	G->footer_rc.x = G->pad;
	G->footer_rc.w = G->inner_w;
	G->footer_rc.h = floorf(52.0f * G->s);
	G->footer_rc.y = (mon_h - G->bot_h) - floorf(12.0f * G->s) - G->footer_rc.h;
	if (G->footer_rc.y < G->qchat_rc.y + G->qchat_rc.h + floorf(8.0f * G->s))
		G->footer_rc.y = G->qchat_rc.y + G->qchat_rc.h + floorf(8.0f * G->s);

	if (ui->guide_sub_open)
	{
		float sx = G->seam_x + floorf(52.0f * G->s);
		float sr = G->right_x - floorf(28.0f * G->s);
		G->sub_top.x = sx;
		G->sub_top.y = floorf(64.0f * G->s);
		G->sub_top.w = sr - sx;
		G->sub_top.h = mon_h - floorf(128.0f * G->s);

		G->sub_close.w = floorf(84.0f * G->s);
		G->sub_close.h = floorf(30.0f * G->s);
		G->sub_close.x = sx + G->sub_top.w - G->sub_close.w;
		G->sub_close.y = G->sub_top.y + floorf(14.0f * G->s);

		G->has_pair = (ui->guide_sel_row == 4 || ui->guide_sel_row == 5) ? 1 : 0;
		G->sub_pair_a = (SDL_FRect){ sx, G->sub_top.y + floorf(52.0f * G->s), floorf(168.0f * G->s), floorf(30.0f * G->s) };
		G->sub_pair_b = (SDL_FRect){ sx + floorf(176.0f * G->s), G->sub_top.y + floorf(52.0f * G->s), floorf(182.0f * G->s), floorf(30.0f * G->s) };

		G->sub_body.x = sx;
		G->sub_body.y = G->sub_top.y + floorf((G->has_pair ? 92.0f : 56.0f) * G->s);
		G->sub_body.w = G->sub_top.w;
		G->sub_body.h = G->sub_top.h - floorf((G->has_pair ? 108.0f : 72.0f) * G->s);
	}
}

static void draw_guide_row_icon(struct fs_art_ctx *art, int row, float cx, float cy, float s, unsigned char r, unsigned char g, unsigned char b)
{
	float u = floorf(7.0f * s);
	if (row == 0) /* Friends silhouette */
	{
		fs_art_draw_rounded_box(art, cx - u * 0.45f, cy - u * 0.9f, u * 0.9f, u * 0.9f, u * 0.45f, r, g, b, 245);
		fs_art_draw_rounded_box(art, cx - u * 0.9f, cy + u * 0.1f, u * 1.8f, u * 0.85f, u * 0.42f, r, g, b, 235);
	}
	else if (row == 1) /* Comms speech bubble */
	{
		fs_art_draw_rounded_box(art, cx - u, cy - u * 0.72f, u * 2.0f, u * 1.3f, u * 0.35f, r, g, b, 240);
		fs_art_draw_rounded_box(art, cx - u * 0.5f, cy + u * 0.42f, u * 0.45f, u * 0.5f, u * 0.1f, r, g, b, 240);
	}
	else if (row == 2) /* Fireteam / Games grid */
	{
		fs_art_draw_rounded_box(art, cx - u, cy - u * 0.8f, u * 0.85f, u * 0.8f, 2.0f, r, g, b, 245);
		fs_art_draw_rounded_box(art, cx + u * 0.15f, cy - u * 0.8f, u * 0.85f, u * 0.8f, 2.0f, r, g, b, 245);
		fs_art_draw_rounded_box(art, cx - u, cy + u * 0.15f, u * 0.85f, u * 0.8f, 2.0f, r, g, b, 200);
		fs_art_draw_rounded_box(art, cx + u * 0.15f, cy + u * 0.15f, u * 0.85f, u * 0.8f, 2.0f, r, g, b, 200);
	}
	else if (row == 3) /* Customize visor shield */
	{
		fs_art_draw_rounded_outline(art, cx - u * 0.85f, cy - u * 0.85f, u * 1.7f, u * 1.7f, u * 0.5f, r, g, b, 245);
		fs_art_draw_rounded_box(art, cx - u * 0.5f, cy - u * 0.25f, u, u * 0.55f, 2.0f, r, g, b, 235);
	}
	else if (row == 4) /* Service Record bars */
	{
		fs_art_draw_rounded_box(art, cx - u * 0.9f, cy + u * 0.05f, u * 0.45f, u * 0.8f, 1.5f, r, g, b, 210);
		fs_art_draw_rounded_box(art, cx - u * 0.22f, cy - u * 0.5f, u * 0.45f, u * 1.35f, 1.5f, r, g, b, 245);
		fs_art_draw_rounded_box(art, cx + u * 0.45f, cy - u * 0.9f, u * 0.45f, u * 1.75f, 1.5f, r, g, b, 255);
	}
	else /* Settings / Themes diamond */
	{
		fs_art_draw_rounded_outline(art, cx - u * 0.85f, cy - u * 0.85f, u * 1.7f, u * 1.7f, u * 0.85f, r, g, b, 245);
		fs_art_draw_rounded_box(art, cx - u * 0.32f, cy - u * 0.32f, u * 0.64f, u * 0.64f, u * 0.32f, r, g, b, 250);
	}
}

void fs_live_ui_render_guide_overlay(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	float mon_w, float mon_h,
	int is_preview,
	int ui_muted,
	float mx, float my)
{
	static const char *const k_row_titles[6] = {
		"Friends & Online",
		"Comms & Global Chat",
		"Fireteam & Editions",
		"Customize Spartan",
		"Service Record & Profile",
		"Asset Packs & Themes"
	};
	static const char *const k_sub_titles[6] = {
		"FRIENDS & COMMS",
		"GLOBAL & ROOM CHAT",
		"FIRETEAM & EDITIONS",
		"CUSTOMIZE SPARTAN",
		"PROFILE & SERVICE RECORD",
		"ASSET PACKS & THEMES"
	};
	struct guide_ov_boxes G;
	const struct fs_overlay_theme_entry *ov = ov_themes ? fs_overlay_theme_active(ov_themes) : NULL;
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	int ce_style = (!ov || _stricmp(ov->folder, "Xbox_360_Classic") != 0) ? 1 : 0;
	unsigned char acc_r = ce_style ? 74 : 118;
	unsigned char acc_g = ce_style ? 192 : 224;
	unsigned char acc_b = ce_style ? 255 : 42;
	char clock_str[16], session_lbl[96], game_up[48], sub_txt[96], cr_txt[32], badges[6][24];
	int i;
	size_t gi;

	if (!art || !ui || !live) return;
	compute_guide_ov_boxes(mon_w, mon_h, ui, &G);
	guide_format_clock(clock_str, sizeof(clock_str));

	/* 1. In headless preview mode, render simulated dimmed live game canvas on the right */
	if (is_preview)
	{
		SDL_Texture *bg = art->card_art[ui->overlay_ed_idx >= 0 && ui->overlay_ed_idx < FS_EDITION_COUNT ? ui->overlay_ed_idx : FS_ED_FABERCE];
		if (!bg) bg = art->bg_tex;
		if (bg)
			fs_art_draw_cover_texture(art, bg, 0.0f, 0.0f, mon_w, mon_h, 0.0f, 185, 200, 220, 255);
		fs_art_draw_hgrad(art, G.gw - 40.0f * G.s, 0.0f, mon_w - (G.gw - 40.0f * G.s), mon_h,
			4, 14, 34, 215, 4, 14, 34, 88);
	}

	/* 2. Secondary Curved Sub-Blade (slides out cleanly from behind primary spine) */
	if (ui->guide_sub_open || ui->guide_sub_anim_t > 0.02f)
	{
		struct fs_live_ui_state sub_ui = *ui;
		float anim = ui->guide_sub_anim_t;
		float full_w = G.right_x - G.seam_x;
		float slide_off;
		float sub_top_y = floorf(56.0f * G.s);
		float sub_bot_y = mon_h - floorf(56.0f * G.s);
		SDL_Rect sub_clip;

		if (is_preview || (ui->guide_sub_open && ui->guide_sub_anim_ms == 0))
			anim = 1.0f;
		if (anim < 0.0f) anim = 0.0f;
		if (anim > 1.0f) anim = 1.0f;
		slide_off = -(1.0f - anim) * (full_w + 18.0f * G.s);

		sub_clip.x = (int)(G.seam_x - 20.0f * G.s);
		sub_clip.y = (int)(sub_top_y - 4.0f * G.s);
		sub_clip.w = (int)(mon_w - sub_clip.x);
		sub_clip.h = (int)(sub_bot_y - sub_top_y + 8.0f * G.s);
		if (sub_clip.x < 0) sub_clip.x = 0;
		SDL_SetRenderClipRect(art->renderer, &sub_clip);

		fs_art_draw_curved_subblade_shell(art, G.seam_x + slide_off, G.right_x + slide_off, sub_top_y, sub_bot_y, floorf(20.0f * G.s),
			ce_style, acc_r, acc_g, acc_b, G.s);
		fs_art_draw_text(art, FS_FONT_HALO, k_sub_titles[ui->guide_sel_row >= 0 && ui->guide_sel_row < 6 ? ui->guide_sel_row : 0],
			G.sub_top.x + slide_off, G.sub_top.y + floorf(12.0f * G.s), lu_px(22.5f, G.s),
			T->txt_r, T->txt_g, T->txt_b, 255, G.sub_top.w - G.sub_close.w - 16.0f * G.s);
		fs_art_pill_button(art, G.sub_close.x + slide_off, G.sub_close.y, G.sub_close.w, G.sub_close.h, "< HIDE",
			lu_pt_in_rc(mx, my, &G.sub_close), 0, acc_r, acc_g, acc_b, lu_px(12.0f, G.s));

		if (G.has_pair)
		{
			const char *la = (ui->guide_sel_row == 4) ? "PROFILE & ACCOUNT" : "OVERLAY THEMES";
			const char *lb = (ui->guide_sel_row == 4) ? "SERVICE RECORD" : "ASSET PACKS";
			int is_a = (ui->guide_sel_row == 4) ? (ui->active_tab == FS_LIVE_TAB_PROFILE) : (ui->active_tab == FS_LIVE_TAB_THEMES);
			/* Active pair tab uses bright pill w/ crisp black text; inactive uses readable grey */
			if (is_a)
			{
				fs_art_draw_rounded_box(art, G.sub_pair_a.x + slide_off, G.sub_pair_a.y, G.sub_pair_a.w, G.sub_pair_a.h, floorf(7.0f * G.s), 240, 245, 250, 255);
				fs_art_draw_text(art, FS_FONT_BOLD, la, G.sub_pair_a.x + slide_off + floorf(12.0f * G.s), G.sub_pair_a.y + floorf(7.0f * G.s), lu_px(11.5f, G.s), 11, 15, 20, 255, G.sub_pair_a.w - floorf(20.0f * G.s));
			}
			else
			{
				fs_art_pill_button(art, G.sub_pair_a.x + slide_off, G.sub_pair_a.y, G.sub_pair_a.w, G.sub_pair_a.h, la,
					lu_pt_in_rc(mx, my, &G.sub_pair_a), 0, 154, 165, 180, lu_px(11.5f, G.s));
			}
			if (!is_a)
			{
				fs_art_draw_rounded_box(art, G.sub_pair_b.x + slide_off, G.sub_pair_b.y, G.sub_pair_b.w, G.sub_pair_b.h, floorf(7.0f * G.s), 163, 230, 53, 255);
				fs_art_draw_text(art, FS_FONT_BOLD, lb, G.sub_pair_b.x + slide_off + floorf(14.0f * G.s), G.sub_pair_b.y + floorf(7.0f * G.s), lu_px(11.5f, G.s), 11, 15, 20, 255, G.sub_pair_b.w - floorf(20.0f * G.s));
			}
			else
			{
				fs_art_pill_button(art, G.sub_pair_b.x + slide_off, G.sub_pair_b.y, G.sub_pair_b.w, G.sub_pair_b.h, lb,
					lu_pt_in_rc(mx, my, &G.sub_pair_b), 0, 154, 165, 180, lu_px(11.5f, G.s));
			}
		}
		else
		{
			fs_art_draw_visor_bar(art, G.sub_top.x + slide_off, G.sub_body.y - floorf(8.0f * G.s), G.sub_top.w, 2.0f * G.s, acc_r, acc_g, acc_b, 175);
		}

		sub_ui.hub_embed_mode = 3;
		fs_live_ui_render(art, cos_ctx, ov_themes, packs, &sub_ui, live, cfg, rt, setup,
			G.sub_body.x + slide_off, G.sub_body.y, G.sub_body.w, G.sub_body.h, mx, my);
		SDL_SetRenderClipRect(art->renderer, NULL);
	}

	/* 3. Primary Left-Sliding Curved Guide Blade Shell (100% uniform silhouette in every app) */
	fs_art_draw_curved_guide_shell(art, G.gw, mon_h, G.bow, G.bump_cy, G.bump_r,
		ce_style, acc_r, acc_g, acc_b, G.s);

	/* Top Cap: ONLY per-game session pill + live clock HH:MM */
	{
		const char *raw_g = ui->overlay_game_title[0] ? ui->overlay_game_title : "GAME";
		for (gi = 0; raw_g[gi] && gi + 1 < sizeof(game_up); gi++)
			game_up[gi] = (char)toupper((unsigned char)raw_g[gi]);
		game_up[gi] = '\0';
		snprintf(session_lbl, sizeof(session_lbl), "%s  -  %s", game_up, ui->overlay_is_external ? "OVERLAY" : "LIVE");
		fs_art_draw_pill(art, G.pad, floorf(15.0f * G.s), G.inner_w - floorf(74.0f * G.s), floorf(26.0f * G.s), session_lbl,
			ce_style ? 10 : 54, ce_style ? 30 : 60, ce_style ? 62 : 52, 232,
			acc_r, acc_g, acc_b, 200,
			ce_style ? 210 : 244, ce_style ? 240 : 248, ce_style ? 255 : 244, 1, lu_px(12.0f, G.s));
		fs_art_draw_text_right(art, FS_FONT_BOLD, clock_str, G.gw - G.spine_w - G.pad, floorf(18.0f * G.s),
			lu_px(16.5f, G.s), 244, 250, 255, 255, floorf(70.0f * G.s));
	}

	/* Focused Spartan Gamercard (Frosted CE Ice-Blue with cyan underglow) */
	{
		float em_sz = floorf(52.0f * G.s);
		float em_x = G.card_rc.x + floorf(12.0f * G.s);
		float em_y = G.card_rc.y + floorf((G.card_rc.h - em_sz) * 0.5f);
		float tx = em_x + em_sz + floorf(12.0f * G.s);
		float tw = G.card_rc.w - em_sz - floorf(34.0f * G.s);
		int card_hov = lu_pt_in_rc(mx, my, &G.card_rc);
		fs_art_draw_blades_focus_card(art, G.card_rc.x, G.card_rc.y, G.card_rc.w, G.card_rc.h, floorf(11.0f * G.s),
			ce_style, acc_r, acc_g, acc_b, card_hov);
		if (cos_ctx)
		{
			fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, live->cosmetics.nameplate,
				G.card_rc.x + 3.0f, G.card_rc.y + 3.0f, G.card_rc.w - 6.0f, G.card_rc.h - 6.0f, floorf(9.0f * G.s), 0, 52);
			fs_art_draw_rounded_box(art, em_x - 2.0f, em_y - 2.0f, em_sz + 4.0f, em_sz + 4.0f, floorf(6.0f * G.s), 10, 24, 48, 225);
			fs_cosmetics_draw_emblem(cos_ctx,
				live->cosmetics.fg, live->cosmetics.bg, live->cosmetics.secondary_layer,
				live->cosmetics.primary_color, live->cosmetics.secondary_color, live->cosmetics.background_color,
				em_x, em_y, em_sz, 255);
		}
		fs_art_draw_text(art, FS_FONT_BOLD, live->gamertag[0] ? live->gamertag : "Spartan",
			tx, G.card_rc.y + floorf(14.0f * G.s), lu_px(18.5f, G.s), 10, 26, 46, 255, tw - floorf(78.0f * G.s));
		snprintf(cr_txt, sizeof(cr_txt), "%d cR", live->seasons.credits_balance);
		fs_art_draw_pill(art, G.card_rc.x + G.card_rc.w - floorf(88.0f * G.s), G.card_rc.y + floorf(13.0f * G.s),
			floorf(76.0f * G.s), floorf(24.0f * G.s), cr_txt,
			ce_style ? 14 : 44, ce_style ? 48 : 54, ce_style ? 92 : 44, 228,
			ce_style ? 112 : 120, ce_style ? 210 : 210, ce_style ? 255 : 68, 220,
			236, 248, 255, 1, lu_px(11.5f, G.s));
		if (live->motto[0])
			snprintf(sub_txt, sizeof(sub_txt), "%s", live->motto);
		else
			snprintf(sub_txt, sizeof(sub_txt), "%s  -  %d G",
				live->presence_mode == FS_PRES_OFFLINE ? "Offline" : (live->presence_mode == FS_PRES_AWAY ? "Away" : "Online"),
				live->stats.combined_gamerscore);
		fs_art_draw_text(art, FS_FONT_BOLD, sub_txt,
			tx, G.card_rc.y + floorf(42.0f * G.s), lu_px(13.0f, G.s), 26, 56, 84, 240, tw);
	}

	/* 6 Uniform Guide Menu Rows */
	{
		int dm_unr = (ui->preview_messages && live->dm_inbox_count == 0) ? 2 : live->dm_unread_count;
		if (dm_unr > 0) snprintf(badges[0], sizeof(badges[0]), "%d MSG", dm_unr);
		else snprintf(badges[0], sizeof(badges[0]), "%d", fs_faberlive_other_online_count(live));
	}
	{
		int unr = fs_live_ui_chat_unread_total(ui);
		if (unr > 0)
			snprintf(badges[1], sizeof(badges[1]), "%s (%d)", fs_faberlive_room_get(live->selected_room)->short_label, unr);
		else
			snprintf(badges[1], sizeof(badges[1]), "%s", fs_faberlive_room_get(live->selected_room)->short_label);
	}
	{
		char talk_names[FS_VOICE_MAX_MEMBERS][40];
		float talk_lvls[FS_VOICE_MAX_MEMBERS];
		int tn = ui->voice_ref ? fs_voice_get_active_talkers(ui->voice_ref, talk_names, talk_lvls, FS_VOICE_MAX_MEMBERS) : 0;
		if (tn > 0) snprintf(badges[2], sizeof(badges[2]), "%d VOICE", tn);
		else if (ui->voice_ref && ui->voice_ref->party_active) snprintf(badges[2], sizeof(badges[2]), "PARTY %d", ui->voice_ref->member_count);
		else snprintf(badges[2], sizeof(badges[2]), "%d", live->invite_count);
	}
	badges[3][0] = '\0';
	snprintf(badges[4], sizeof(badges[4]), "%d G", live->stats.combined_gamerscore);
	snprintf(badges[5], sizeof(badges[5]), "%s", ov ? ov->short_name : "HALO CE");

	for (i = 0; i < 6; i++)
	{
		const SDL_FRect *rc = &G.rows[i];
		int active = (ui->guide_sub_open && ui->guide_sel_row == i);
		int hov = lu_pt_in_rc(mx, my, rc);
		if (active || hov)
		{
			fs_art_draw_blades_focus_card(art, rc->x, rc->y, rc->w, rc->h, floorf(8.0f * G.s),
				ce_style, acc_r, acc_g, acc_b, hov);
		}
		else
		{
			fs_art_fill_rect(art->renderer, rc->x + floorf(6.0f * G.s), rc->y + rc->h - 1.0f, rc->w - floorf(12.0f * G.s), 1.0f,
				ce_style ? 96 : 120, ce_style ? 182 : 128, ce_style ? 245 : 132, ce_style ? 62 : 95);
		}
		draw_guide_row_icon(art, i, rc->x + floorf(22.0f * G.s), rc->y + rc->h * 0.5f, G.s,
			(active || hov) ? 10 : (ce_style ? 182 : 34),
			(active || hov) ? 32 : (ce_style ? 228 : 40),
			(active || hov) ? 58 : (ce_style ? 255 : 46));
		fs_art_draw_text(art, (active || hov) ? FS_FONT_BOLD : FS_FONT_REGULAR, k_row_titles[i],
			rc->x + floorf(42.0f * G.s), rc->y + floorf(12.0f * G.s), lu_px(16.5f, G.s),
			(active || hov) ? 10 : (ce_style ? 232 : 24),
			(active || hov) ? 26 : (ce_style ? 244 : 30),
			(active || hov) ? 46 : (ce_style ? 255 : 36), 255, rc->w - floorf(136.0f * G.s));
		if (badges[i][0])
		{
			fs_art_draw_pill(art, rc->x + rc->w - floorf(90.0f * G.s), rc->y + floorf((rc->h - 23.0f * G.s) * 0.5f),
				floorf(82.0f * G.s), floorf(23.0f * G.s), badges[i],
				(active || hov) ? 12 : (ce_style ? 10 : 120),
				(active || hov) ? 44 : (ce_style ? 34 : 128),
				(active || hov) ? 84 : (ce_style ? 68 : 132), 215,
				acc_r, acc_g, acc_b, (active || hov) ? 230 : 140,
				(active || hov) ? 236 : 206, (active || hov) ? 248 : 234, 255, 1, lu_px(11.5f, G.s));
		}
	}

	/* Compact Recessed Quick-Utility Strip */
	{
		const char *pres_lbl = (live->presence_mode == FS_PRES_OFFLINE) ? "Offline" :
			((live->presence_mode == FS_PRES_AWAY) ? "Away" : "Online");
		const char *ulbls[4];
		ulbls[0] = pres_lbl;
		ulbls[1] = ui_muted ? "Muted" : "Audio";
		ulbls[2] = "Sync";
		ulbls[3] = "[T] Theme";
		for (i = 0; i < 4; i++)
		{
			const SDL_FRect *ur = &G.util[i];
			int hov = lu_pt_in_rc(mx, my, ur);
			unsigned char br = (i == 0 && live->presence_mode == FS_PRES_ONLINE) ? 52 : (i == 1 && ui_muted ? 239 : acc_r);
			unsigned char bg = (i == 0 && live->presence_mode == FS_PRES_ONLINE) ? 211 : (i == 1 && ui_muted ? 68 : acc_g);
			unsigned char bb = (i == 0 && live->presence_mode == FS_PRES_ONLINE) ? 153 : (i == 1 && ui_muted ? 68 : acc_b);
			fs_art_pill_button(art, ur->x, ur->y, ur->w, ur->h, ulbls[i], hov, (i == 0 && live->presence_mode == FS_PRES_ONLINE),
				br, bg, bb, lu_px(11.5f, G.s));
		}

		/* Recessed Quick Chat Bar */
		{
			char qc_txt[200];
			int qc_hov = lu_pt_in_rc(mx, my, &G.qchat_rc);
			fs_art_draw_rounded_box(art, G.qchat_rc.x, G.qchat_rc.y, G.qchat_rc.w, G.qchat_rc.h, floorf(7.0f * G.s),
				ce_style ? 6 : 86, ce_style ? 18 : 92, ce_style ? 38 : 96, 232);
			fs_art_draw_rounded_outline(art, G.qchat_rc.x, G.qchat_rc.y, G.qchat_rc.w, G.qchat_rc.h, floorf(7.0f * G.s),
				(ui->quick_chat_focus || qc_hov) ? acc_r : (ce_style ? 56 : 160),
				(ui->quick_chat_focus || qc_hov) ? acc_g : (ce_style ? 128 : 168),
				(ui->quick_chat_focus || qc_hov) ? acc_b : (ce_style ? 196 : 172), 210);
			if (ui->quick_chat_input[0] || ui->quick_chat_focus)
				snprintf(qc_txt, sizeof(qc_txt), "%s%s", ui->quick_chat_input, ui->quick_chat_focus ? "_" : "");
			else
				snprintf(qc_txt, sizeof(qc_txt), "Quick Chat (%s)...", fs_faberlive_room_get(live->selected_room)->short_label);
			fs_art_draw_text(art, FS_FONT_REGULAR, qc_txt,
				G.qchat_rc.x + floorf(12.0f * G.s), G.qchat_rc.y + floorf(9.0f * G.s), lu_px(14.0f, G.s),
				(ui->quick_chat_input[0] || ui->quick_chat_focus) ? 242 : 160,
				(ui->quick_chat_input[0] || ui->quick_chat_focus) ? 250 : 196,
				(ui->quick_chat_input[0] || ui->quick_chat_focus) ? 255 : 228, 255, G.qchat_rc.w - floorf(24.0f * G.s));
		}
	}

	/* Frosted Branded Footer Plate (Echoes 360 Guide's bottom pill in Halo CE glass) */
	{
		float ring_r = floorf(16.0f * G.s);
		fs_art_draw_rounded_vgrad(art, G.footer_rc.x, G.footer_rc.y, G.footer_rc.w, G.footer_rc.h, floorf(10.0f * G.s),
			ce_style ? 24 : 238, ce_style ? 68 : 242, ce_style ? 122 : 244, 240,
			ce_style ? 12 : 202, ce_style ? 42 : 208, ce_style ? 84 : 212, 240);
		fs_art_draw_rounded_top_gloss(art, G.footer_rc.x + 1.5f, G.footer_rc.y + 1.5f, G.footer_rc.w - 3.0f, G.footer_rc.h - 3.0f,
			floorf(8.5f * G.s), 0.45f, 255, 255, 255, ce_style ? 46 : 120, 0);
		fs_art_draw_rounded_outline(art, G.footer_rc.x, G.footer_rc.y, G.footer_rc.w, G.footer_rc.h, floorf(10.0f * G.s),
			acc_r, acc_g, acc_b, 210);
		fs_art_draw_ring_emblem(art, G.footer_rc.x + floorf(42.0f * G.s), G.footer_rc.y + G.footer_rc.h * 0.5f, ring_r,
			acc_r, acc_g, acc_b, 210, 244, 255);
		fs_art_draw_text(art, FS_FONT_HALO, "FABERONLINE",
			G.footer_rc.x + floorf(72.0f * G.s), G.footer_rc.y + floorf(10.0f * G.s), lu_px(18.0f, G.s),
			ce_style ? 236 : 36, ce_style ? 248 : 48, ce_style ? 255 : 42, 255, G.footer_rc.w - floorf(84.0f * G.s));
		fs_art_draw_text(art, FS_FONT_BOLD, ce_style ? "HALO CE OVERLAY" : "360 BLADES",
			G.footer_rc.x + floorf(74.0f * G.s), G.footer_rc.y + floorf(32.0f * G.s), lu_px(11.0f, G.s),
			ce_style ? 154 : 84, ce_style ? 222 : 108, ce_style ? 255 : 92, 235, G.footer_rc.w - floorf(84.0f * G.s));
	}

	/* Bottom Cap 2-Column Prompt Bar */
	{
		float by1 = mon_h - G.bot_h + floorf(18.0f * G.s);
		float by2 = mon_h - G.bot_h + floorf(40.0f * G.s);
		float c1 = G.pad + floorf(8.0f * G.s);
		float c2 = G.pad + G.inner_w * 0.50f;
		float dr = floorf(8.5f * G.s);
		fs_art_draw_xbox_dot(art, c1, by1, dr, "Y", 234, 179, 8);
		fs_art_draw_text(art, FS_FONT_BOLD, "Hub", c1 + floorf(16.0f * G.s), by1 - floorf(8.0f * G.s), lu_px(12.5f, G.s), 236, 246, 255, 255, 110.0f * G.s);
		fs_art_draw_xbox_dot(art, c1, by2, dr, "X", 59, 130, 246);
		fs_art_draw_text(art, FS_FONT_BOLD, "HaloStats Web", c1 + floorf(16.0f * G.s), by2 - floorf(8.0f * G.s), lu_px(12.5f, G.s), 236, 246, 255, 255, 135.0f * G.s);
		fs_art_draw_xbox_dot(art, c2, by1, dr, "B", 239, 68, 68);
		fs_art_draw_text(art, FS_FONT_BOLD, "Resume [ESC]", c2 + floorf(16.0f * G.s), by1 - floorf(8.0f * G.s), lu_px(12.5f, G.s), 236, 246, 255, 255, 135.0f * G.s);
		fs_art_draw_xbox_dot(art, c2, by2, dr, "A", 34, 197, 94);
		fs_art_draw_text(art, FS_FONT_BOLD, "Select  [Alt+F1]", c2 + floorf(16.0f * G.s), by2 - floorf(8.0f * G.s), lu_px(12.5f, G.s), 236, 246, 255, 255, 145.0f * G.s);
	}
}

int fs_live_ui_handle_guide_overlay_click(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	struct fs_config *cfg,
	const char *toml_path,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	float mx, float my,
	float mon_w, float mon_h,
	int *out_edition_idx,
	char *out_toast,
	size_t toast_sz)
{
	struct guide_ov_boxes G;
	int i;
	if (!ui || !live) return FS_GUIDE_ACT_NONE;
	compute_guide_ov_boxes(mon_w, mon_h, ui, &G);

	/* 1. Bottom Cap Prompt Hits (Y Hub, X Web Guide, B Resume) */
	if (my >= mon_h - G.bot_h && mx <= G.gw)
	{
		if (mx < G.pad + G.inner_w * 0.50f)
			return (my < mon_h - G.bot_h * 0.5f) ? FS_GUIDE_ACT_RETURN_HUB : FS_GUIDE_ACT_WEB_GUIDE;
		return FS_GUIDE_ACT_RESUME;
	}

	/* 2. Gamercard opens Profile & Service Record sub-blade */
	if (lu_pt_in_rc(mx, my, &G.card_rc))
	{
		fs_live_ui_guide_select_row(ui, 4, 1);
		return FS_GUIDE_ACT_SUB_TOGGLED;
	}

	/* 3. 6 Uniform Guide Rows */
	for (i = 0; i < 6; i++)
	{
		if (lu_pt_in_rc(mx, my, &G.rows[i]))
		{
			fs_live_ui_guide_select_row(ui, i, 1);
			if (ui->active_tab == FS_LIVE_TAB_PACKS && packs && !packs->catalog_loaded)
				fs_pack_workshop_refresh_async(packs, live);
			return FS_GUIDE_ACT_SUB_TOGGLED;
		}
	}

	/* 4. Quick-Utility Strip */
	if (lu_pt_in_rc(mx, my, &G.util[0]))
	{
		fs_faberlive_set_status_mode(live, (live->presence_mode + 1) % 3);
		if (out_toast) snprintf(out_toast, toast_sz, "Presence set to %s.",
			live->presence_mode == FS_PRES_OFFLINE ? "Offline" : (live->presence_mode == FS_PRES_AWAY ? "Away" : "Online"));
		return FS_GUIDE_ACT_TOAST;
	}
	if (lu_pt_in_rc(mx, my, &G.util[1])) return FS_GUIDE_ACT_TOGGLE_MUTE;
	if (lu_pt_in_rc(mx, my, &G.util[2]))
	{
		fs_faberlive_poll_async(live);
		fs_faberlive_refresh_stats_async(live);
		if (out_toast) snprintf(out_toast, toast_sz, "Syncing FaberLive profile, friends & stats...");
		return FS_GUIDE_ACT_TOAST;
	}
	if (lu_pt_in_rc(mx, my, &G.util[3])) return FS_GUIDE_ACT_CYCLE_THEME;

	/* 5. Quick Chat Input */
	if (lu_pt_in_rc(mx, my, &G.qchat_rc))
	{
		ui->quick_chat_focus = 1;
		return FS_GUIDE_ACT_NONE;
	}
	ui->quick_chat_focus = 0;

	/* 6. Expanded Secondary Sub-Blade Hits */
	if (ui->guide_sub_open && mx > G.seam_x)
	{
		if (lu_pt_in_rc(mx, my, &G.sub_close))
		{
			ui->guide_sub_open = 0;
			ui->guide_sub_anim_ms = fs_now_ms();
			ui->guide_sub_anim_t = 0.0f;
			return FS_GUIDE_ACT_SUB_TOGGLED;
		}
		if (G.has_pair)
		{
			if (lu_pt_in_rc(mx, my, &G.sub_pair_a))
			{
				ui->active_tab = (ui->guide_sel_row == 4) ? FS_LIVE_TAB_PROFILE : FS_LIVE_TAB_THEMES;
				return FS_GUIDE_ACT_NONE;
			}
			if (lu_pt_in_rc(mx, my, &G.sub_pair_b))
			{
				ui->active_tab = (ui->guide_sel_row == 4) ? FS_LIVE_TAB_STATS : FS_LIVE_TAB_PACKS;
				if (ui->active_tab == FS_LIVE_TAB_PACKS && packs && !packs->catalog_loaded)
					fs_pack_workshop_refresh_async(packs, live);
				return FS_GUIDE_ACT_NONE;
			}
		}
		if (mx <= G.right_x)
		{
			int prev_embed = ui->hub_embed_mode;
			int act;
			ui->hub_embed_mode = 3;
			act = fs_live_ui_handle_click(ui, live, ov_themes, packs, cfg, toml_path, rt,
				mx, my, G.sub_body.x, G.sub_body.y, G.sub_body.w, G.sub_body.h,
				out_edition_idx, out_toast, toast_sz);
			ui->hub_embed_mode = prev_embed;
			if (act == FS_LIVE_ACT_OPEN_GUIDE) return FS_GUIDE_ACT_WEB_GUIDE;
			if (act == FS_LIVE_ACT_CLOSE) { ui->guide_sub_open = 0; ui->guide_sub_anim_ms = fs_now_ms(); ui->guide_sub_anim_t = 0.0f; return FS_GUIDE_ACT_SUB_TOGGLED; }
			if (act == FS_LIVE_ACT_THEME_CHANGED) return FS_GUIDE_ACT_THEME_CHANGED;
			if (act == FS_LIVE_ACT_JOIN_FRIEND) return FS_GUIDE_ACT_JOIN_FRIEND;
			if (act == FS_LIVE_ACT_TOAST) return FS_GUIDE_ACT_TOAST;
			return FS_GUIDE_ACT_NONE;
		}
		return FS_GUIDE_ACT_RESUME;
	}

	/* Clicking outside the Guide Blade dismisses the overlay */
	if (mx > G.gw)
		return FS_GUIDE_ACT_RESUME;

	return FS_GUIDE_ACT_NONE;
}

int fs_live_ui_handle_guide_nav(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	struct fs_config *cfg,
	const char *toml_path,
	int cmd,
	char *out_toast,
	size_t toast_sz)
{
	if (!ui || !live) return FS_GUIDE_ACT_NONE;
	if (out_toast && toast_sz) out_toast[0] = '\0';

	if (cmd == FS_NAV_Y_HUB) return FS_GUIDE_ACT_RETURN_HUB;
	if (cmd == FS_NAV_X_WEB) return FS_GUIDE_ACT_WEB_GUIDE;

	/* Zone 0: Primary Guide Blade rows (0..5) */
	if (!ui->guide_sub_open || ui->guide_focus_zone == 0)
	{
		ui->guide_focus_zone = 0;
		if (cmd == FS_NAV_UP)
		{
			ui->guide_sel_row = (ui->guide_sel_row + 5) % 6;
			ui->active_tab = fs_live_ui_guide_row_to_tab(ui->guide_sel_row);
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_DOWN)
		{
			ui->guide_sel_row = (ui->guide_sel_row + 1) % 6;
			ui->active_tab = fs_live_ui_guide_row_to_tab(ui->guide_sel_row);
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_RIGHT || cmd == FS_NAV_ACCEPT)
		{
			ui->guide_sub_open = 1;
			ui->guide_sub_anim_ms = fs_now_ms();
			ui->guide_sub_anim_t = 0.0f;
			ui->guide_focus_zone = 1;
			ui->sub_focus_idx = 0;
			ui->sub_focus_col = 0;
			ui->active_tab = fs_live_ui_guide_row_to_tab(ui->guide_sel_row);
			if (ui->active_tab == FS_LIVE_TAB_PACKS && packs && !packs->catalog_loaded)
				fs_pack_workshop_refresh_async(packs, live);
			return FS_GUIDE_ACT_SUB_TOGGLED;
		}
		if (cmd == FS_NAV_BACK || cmd == FS_NAV_LEFT)
			return FS_GUIDE_ACT_RESUME;
		return FS_GUIDE_ACT_NONE;
	}

	/* Zone 1: Active Sub-Blade */
	if (cmd == FS_NAV_BACK)
	{
		ui->guide_focus_zone = 0;
		ui->guide_sub_open = 0;
		ui->guide_sub_anim_ms = fs_now_ms();
		ui->guide_sub_anim_t = 0.0f;
		return FS_GUIDE_ACT_SUB_TOGGLED;
	}

	if (cmd == FS_NAV_LB || cmd == FS_NAV_RB)
	{
		int step = (cmd == FS_NAV_RB) ? 1 : -1;
		if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
		{
			ui->custom_subtab = (ui->custom_subtab + step + 4) % 4;
			ui->sub_focus_idx = 0;
			if (ui->custom_subtab == 2) fs_faberlive_seasons_sync_async(live);
			return FS_GUIDE_ACT_NONE;
		}
		if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
		{
			ui->friends_subtab = (ui->friends_subtab + step + 3) % 3;
			ui->sub_focus_idx = 0;
			if (ui->friends_subtab > 0) fs_faberlive_messages_poll_async(live);
			return FS_GUIDE_ACT_NONE;
		}
		if (ui->active_tab == FS_LIVE_TAB_CHAT)
		{
			live->selected_room = (live->selected_room + step + FS_ROOM_COUNT) % FS_ROOM_COUNT;
			ui->chat_scroll = 0;
			ui->chat_pinned_bottom = 1;
			ui->chat_unread[live->selected_room] = 0;
			fs_faberlive_poll_async(live);
			return FS_GUIDE_ACT_NONE;
		}
		if (ui->guide_sel_row == 4)
		{
			ui->active_tab = (ui->active_tab == FS_LIVE_TAB_PROFILE) ? FS_LIVE_TAB_STATS : FS_LIVE_TAB_PROFILE;
			return FS_GUIDE_ACT_NONE;
		}
		if (ui->guide_sel_row == 5)
		{
			ui->active_tab = (ui->active_tab == FS_LIVE_TAB_THEMES) ? FS_LIVE_TAB_PACKS : FS_LIVE_TAB_THEMES;
			if (ui->active_tab == FS_LIVE_TAB_PACKS && packs && !packs->catalog_loaded)
				fs_pack_workshop_refresh_async(packs, live);
			return FS_GUIDE_ACT_NONE;
		}
		return FS_GUIDE_ACT_NONE;
	}

	if (ui->active_tab == FS_LIVE_TAB_FRIENDS)
	{
		int other_idx[FS_MAX_FRIENDS];
		int other_n = lu_collect_other_online(live, other_idx);
		int cnt = (ui->sub_focus_col == 1) ? other_n : live->friend_count;
		if (cmd == FS_NAV_LEFT) { ui->sub_focus_col = 0; ui->sub_focus_idx = 0; return FS_GUIDE_ACT_NONE; }
		if (cmd == FS_NAV_RIGHT) { ui->sub_focus_col = 1; ui->sub_focus_idx = 0; return FS_GUIDE_ACT_NONE; }
		if (cmd == FS_NAV_UP && ui->sub_focus_idx > 0)
		{
			ui->sub_focus_idx--;
			if (ui->sub_focus_col == 1 && ui->sub_focus_idx < ui->online_scroll) ui->online_scroll = ui->sub_focus_idx;
			else if (ui->sub_focus_col == 0 && ui->sub_focus_idx < ui->friends_scroll) ui->friends_scroll = ui->sub_focus_idx;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_DOWN && ui->sub_focus_idx + 1 < cnt)
		{
			ui->sub_focus_idx++;
			if (ui->sub_focus_col == 1 && ui->sub_focus_idx > ui->online_scroll + 4) ui->online_scroll = ui->sub_focus_idx - 4;
			else if (ui->sub_focus_col == 0 && ui->sub_focus_idx > ui->friends_scroll + 4) ui->friends_scroll = ui->sub_focus_idx - 4;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_ACCEPT && cnt > 0 && ui->sub_focus_idx >= 0 && ui->sub_focus_idx < cnt)
		{
			if (ui->sub_focus_col == 0)
			{
				ui->guide_sel_row = 1;
				ui->active_tab = FS_LIVE_TAB_CHAT;
				return FS_GUIDE_ACT_NONE;
			}
			else
			{
				const struct fs_friend_entry *fe = &live->online_players[other_idx[ui->sub_focus_idx]];
				if (!lu_is_existing_friend(live, fe) &&
					!fs_faberlive_is_self_id(live, fe->player_id, fe->friend_code, fe->gamertag))
				{
					fs_faberlive_friend_add(live, fe->player_id);
					if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", fe->gamertag);
					return FS_GUIDE_ACT_TOAST;
				}
			}
		}
		return FS_GUIDE_ACT_NONE;
	}

	if (ui->active_tab == FS_LIVE_TAB_CHAT)
	{
		if (cmd == FS_NAV_LEFT || cmd == FS_NAV_RIGHT)
		{
			int step = (cmd == FS_NAV_RIGHT) ? 1 : -1;
			live->selected_room = (live->selected_room + step + FS_ROOM_COUNT) % FS_ROOM_COUNT;
			ui->chat_scroll = 0;
			ui->chat_pinned_bottom = 1;
			ui->chat_unread[live->selected_room] = 0;
			fs_faberlive_poll_async(live);
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_UP)
		{
			ui->chat_pinned_bottom = 0;
			if (ui->chat_scroll > 0) ui->chat_scroll--;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_DOWN)
		{
			if (ui->chat_scroll + 1 < live->message_count) ui->chat_scroll++;
			else ui->chat_pinned_bottom = 1;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_ACCEPT)
		{
			ui->chat_pinned_bottom = 1;
			return FS_GUIDE_ACT_NONE;
		}
		return FS_GUIDE_ACT_NONE;
	}

	if (ui->active_tab == FS_LIVE_TAB_CUSTOMIZE)
	{
		struct fs_faberce_cosmetics *c = &live->cosmetics;
		if (ui->custom_subtab == 3)
		{
			if (cmd == FS_NAV_UP) { ui->sub_focus_idx = (ui->sub_focus_idx + 4) % 5; return FS_GUIDE_ACT_NONE; }
			if (cmd == FS_NAV_DOWN) { ui->sub_focus_idx = (ui->sub_focus_idx + 1) % 5; return FS_GUIDE_ACT_NONE; }
			if (cmd == FS_NAV_LEFT || cmd == FS_NAV_RIGHT)
			{
				int step = (cmd == FS_NAV_RIGHT) ? 1 : -1;
				if (ui->sub_focus_idx == 0)
					c->armor_species = c->armor_species ? 0 : 1;
				else if (ui->sub_focus_idx == 1)
				{
					if (c->armor_species == 1)
						fs_cosmetics_apply_elite_preset(c, (c->elite_preset + step + 5) % 5);
					else
						fs_cosmetics_apply_spartan_preset(c, (c->spartan_preset + step + 5) % 5);
				}
				else if (ui->sub_focus_idx == 2)
					c->armor_primary = (c->armor_primary + step + FS_HALO_COLOR_COUNT) % FS_HALO_COLOR_COUNT;
				else if (ui->sub_focus_idx == 3)
					c->armor_secondary = (c->armor_secondary + step + FS_HALO_COLOR_COUNT) % FS_HALO_COLOR_COUNT;
				else if (ui->sub_focus_idx == 4)
					c->armor_visor = (c->armor_visor + step + FS_HALO_COLOR_COUNT) % FS_HALO_COLOR_COUNT;
				c->dirty_local = 1;
				return FS_GUIDE_ACT_NONE;
			}
		}
		else if (cmd == FS_NAV_LEFT || cmd == FS_NAV_RIGHT)
		{
			int step = (cmd == FS_NAV_RIGHT) ? 1 : -1;
			if (ui->custom_subtab == 0)
			{
				ui->emblem_page += step;
				if (ui->emblem_page < 0) ui->emblem_page = 0;
				if (ui->emblem_page > 6) ui->emblem_page = 6;
			}
			else if (ui->custom_subtab == 1)
			{
				ui->np_page += step;
				if (ui->np_page < 0) ui->np_page = 0;
				if (ui->np_page > 16) ui->np_page = 16;
			}
			else if (ui->custom_subtab == 2)
			{
				ui->season_page += step;
				if (ui->season_page < 0) ui->season_page = 0;
				if (ui->season_page > 16) ui->season_page = 16;
			}
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_ACCEPT)
		{
			c->dirty_local = 1;
			fs_faberlive_cosmetics_save(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Saved Emblem, Biped & Armor and synced Live.");
			return FS_GUIDE_ACT_TOAST;
		}
		return FS_GUIDE_ACT_NONE;
	}

	if (ui->active_tab == FS_LIVE_TAB_THEMES && ov_themes && ov_themes->count > 0)
	{
		if (cmd == FS_NAV_UP && ui->sub_focus_idx > 0)
		{
			ui->sub_focus_idx--;
			if (ui->sub_focus_idx < ui->themes_scroll) ui->themes_scroll = ui->sub_focus_idx;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_DOWN && ui->sub_focus_idx + 1 < ov_themes->count)
		{
			ui->sub_focus_idx++;
			if (ui->sub_focus_idx > ui->themes_scroll + 4) ui->themes_scroll = ui->sub_focus_idx - 4;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_ACCEPT)
		{
			const struct fs_overlay_theme_entry *th = fs_overlay_theme_get(ov_themes, ui->sub_focus_idx);
			fs_overlay_theme_select_index(ov_themes, ui->sub_focus_idx);
			if (th && cfg)
			{
				snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "%s", th->folder);
				if (toml_path && toml_path[0])
					fs_config_save(cfg, toml_path);
				if (out_toast) snprintf(out_toast, toast_sz, "Theme set to %s.", th->name);
			}
			return FS_GUIDE_ACT_THEME_CHANGED;
		}
		return FS_GUIDE_ACT_NONE;
	}

	if (ui->active_tab == FS_LIVE_TAB_STATS)
	{
		if (cmd == FS_NAV_UP)
		{
			ui->stats_game_sel = (ui->stats_game_sel + 6) % 7;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_DOWN)
		{
			ui->stats_game_sel = (ui->stats_game_sel + 1) % 7;
			return FS_GUIDE_ACT_NONE;
		}
		if (cmd == FS_NAV_ACCEPT)
		{
			fs_faberlive_refresh_stats_async(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Refreshing service record stats...");
			return FS_GUIDE_ACT_TOAST;
		}
		return FS_GUIDE_ACT_NONE;
	}
	if (ui->active_tab == FS_LIVE_TAB_PROFILE && cmd == FS_NAV_ACCEPT)
	{
		fs_faberlive_refresh_stats_async(live);
		if (out_toast) snprintf(out_toast, toast_sz, "Refreshing service record stats...");
		return FS_GUIDE_ACT_TOAST;
	}
	return FS_GUIDE_ACT_NONE;
}
