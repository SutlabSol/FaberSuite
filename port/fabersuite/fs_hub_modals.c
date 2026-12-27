#include "fs_app_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

void render_cg_modal(struct fs_app *app, float w, float h, float s)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	float mw = floorf(740.0f * s), mh = floorf(510.0f * s);
	float mx0 = floorf((w - mw) * 0.5f), my0 = floorf((h - mh) * 0.5f);
	float pad = floorf(20.0f * s), fx = mx0 + pad, fw = mw - pad * 2.0f;
	const char *lbls[4] = { "GAME NAME:", "DESCRIPTION:", "EXECUTABLE (.EXE):", "LAUNCH ARGS (OPT):" };
	const char *vals[4] = { app->cg_draft.name, app->cg_draft.description, app->cg_draft.exe_path, app->cg_draft.launch_args };
	static const char *const k_solid_swatches[8] = { "#1C3B5E", "#14532D", "#4C1D95", "#7C2D12", "#831843", "#1E293B", "#0F766E", "#713F12" };
	int i;

	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, h, 4, 8, 16, 190);
	fs_art_draw_glass_panel(&app->art, mx0, my0, mw, mh, 14.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 250, 245, 166, 35, 230, 1);
	fs_art_draw_ce_brackets(&app->art, mx0 + 6.0f * s, my0 + 6.0f * s, mw - 12.0f * s, mh - 12.0f * s, 16.0f * s, 2.0f * s, T->pri_r, T->pri_g, T->pri_b, 190);
	fs_art_draw_text(&app->art, FS_FONT_HALO, app->cg_edit_idx >= 0 ? "EDIT CUSTOM .EXE SHORTCUT" : "ADD CUSTOM .EXE SHORTCUT",
		fx, my0 + 14.0f * s, fs_sc_px(19.0f, s), 245, 166, 35, 255, fw - 140.0f * s);
	fs_art_pill_button(&app->art, mx0 + mw - pad - 108.0f * s, my0 + 14.0f * s, 108.0f * s, 28.0f * s, "CANCEL [ESC]",
		fs_pt_in(app->mx, app->my, mx0 + mw - pad - 108.0f * s, my0 + 14.0f * s, 108.0f * s, 28.0f * s), 0, 239, 68, 68, fs_sc_px(10.5f, s));

	for (i = 0; i < 4; i++)
	{
		float ry = my0 + 56.0f * s + (float)i * floorf(36.0f * s);
		float bw_b = (i == 2) ? floorf(108.0f * s) : 0.0f;
		float box_w = fw - floorf(164.0f * s) - (bw_b > 0.0f ? (bw_b + 8.0f * s) : 0.0f);
		int foc = (app->cg_focus == i + 1);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, lbls[i], fx, ry + 6.0f * s, fs_sc_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, floorf(156.0f * s));
		fs_art_draw_glass_panel(&app->art, fx + floorf(164.0f * s), ry, box_w, floorf(28.0f * s), 6.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 240, foc ? 52 : T->border_r, foc ? 211 : T->border_g, foc ? 153 : T->border_b, foc ? 245 : 180, foc);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, vals[i][0] ? vals[i] : "(click to type...)",
			fx + floorf(172.0f * s), ry + 6.0f * s, fs_sc_px(11.5f, s),
			vals[i][0] ? T->txt_r : T->mut_r, vals[i][0] ? T->txt_g : T->mut_g, vals[i][0] ? T->txt_b : T->mut_b, 255, box_w - 14.0f * s);
		if (i == 2)
		{
			fs_art_button(&app->art, fx + floorf(164.0f * s) + box_w + 8.0f * s, ry, bw_b, floorf(28.0f * s), "BROWSE...",
				fs_pt_in(app->mx, app->my, fx + floorf(164.0f * s) + box_w + 8.0f * s, ry, bw_b, floorf(28.0f * s)), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.5f, s));
		}
	}

	/* Artwork mode selector */
	{
		float ay = my0 + 206.0f * s;
		const char *modes[3] = { "PRESET ARTWORK", "CUSTOM IMAGE", "SOLID COLOR" };
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "CARD ARTWORK:", fx, ay + 6.0f * s, fs_sc_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 156.0f * s);
		for (i = 0; i < 3; i++)
		{
			float mx = fx + floorf(164.0f * s) + (float)i * floorf(142.0f * s);
			fs_art_pill_button(&app->art, mx, ay, floorf(134.0f * s), floorf(28.0f * s), modes[i],
				fs_pt_in(app->mx, app->my, mx, ay, floorf(134.0f * s), floorf(28.0f * s)),
				app->cg_draft.artwork_mode == i, 245, 166, 35, fs_sc_px(10.0f, s));
		}

		if (app->cg_draft.artwork_mode == FS_CUSTOM_ART_PRESET)
		{
			float ty = ay + 40.0f * s, tw = floorf(88.0f * s), th = floorf(52.0f * s), tgap = floorf(8.0f * s);
			for (i = 0; i < FS_CUSTOM_PRESET_COUNT; i++)
			{
				float tx = fx + (float)i * (tw + tgap);
				int sel = (app->cg_draft.preset_id == i);
				if (app->art.preset_tex[i])
					fs_art_draw_cover_texture(&app->art, app->art.preset_tex[i], tx, ty, tw, th, 6.0f * s, 255, 255, 255, 255);
				fs_art_draw_rounded_outline(&app->art, tx, ty, tw, th, 6.0f * s, sel ? 52 : T->border_r, sel ? 211 : T->border_g, sel ? 153 : T->border_b, sel ? 255 : 170);
				fs_art_draw_text(&app->art, FS_FONT_BOLD, fs_custom_preset_name(i), tx + 2.0f * s, ty + th + 4.0f * s, fs_sc_px(9.5f, s),
					sel ? 52 : T->mut_r, sel ? 211 : T->mut_g, sel ? 153 : T->mut_b, 255, tw);
			}
			fs_art_pill_button(&app->art, fx + 6.0f * (tw + tgap), ty + 10.0f * s, floorf(100.0f * s), floorf(30.0f * s), "RANDOM",
				fs_pt_in(app->mx, app->my, fx + 6.0f * (tw + tgap), ty + 10.0f * s, floorf(100.0f * s), floorf(30.0f * s)), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.5f, s));
		}
		else if (app->cg_draft.artwork_mode == FS_CUSTOM_ART_IMAGE)
		{
			float iy = ay + 44.0f * s;
			fs_art_draw_glass_panel(&app->art, fx, iy, fw - 140.0f * s, 32.0f * s, 6.0f * s, T->panel_r, T->panel_g, T->panel_b, 240, T->border_r, T->border_g, T->border_b, 185, 0);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, app->cg_draft.artwork_path[0] ? app->cg_draft.artwork_path : "Pick any PNG / JPG image...",
				fx + 10.0f * s, iy + 8.0f * s, fs_sc_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, fw - 160.0f * s);
			fs_art_button(&app->art, fx + fw - 130.0f * s, iy, 130.0f * s, 32.0f * s, "BROWSE IMAGE",
				fs_pt_in(app->mx, app->my, fx + fw - 130.0f * s, iy, 130.0f * s, 32.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.5f, s));
		}
		else
		{
			float sy = ay + 44.0f * s;
			unsigned char sr, sg, sb;
			fs_custom_parse_solid_rgb(app->cg_draft.solid_color, &sr, &sg, &sb);
			fs_art_draw_rounded_box(&app->art, fx, sy, 48.0f * s, 32.0f * s, 6.0f * s, sr, sg, sb, 255);
			fs_art_draw_glass_panel(&app->art, fx + 58.0f * s, sy, 130.0f * s, 32.0f * s, 6.0f * s, T->panel_r, T->panel_g, T->panel_b, 240,
				app->cg_focus == 5 ? 52 : T->border_r, app->cg_focus == 5 ? 211 : T->border_g, app->cg_focus == 5 ? 153 : T->border_b, 200, app->cg_focus == 5);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, app->cg_draft.solid_color, fx + 68.0f * s, sy + 8.0f * s, fs_sc_px(12.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 110.0f * s);
			for (i = 0; i < 8; i++)
			{
				float swx = fx + 204.0f * s + (float)i * 42.0f * s;
				fs_custom_parse_solid_rgb(k_solid_swatches[i], &sr, &sg, &sb);
				fs_art_draw_rounded_box(&app->art, swx, sy, 34.0f * s, 32.0f * s, 6.0f * s, sr, sg, sb, 255);
				fs_art_draw_rounded_outline(&app->art, swx, sy, 34.0f * s, 32.0f * s, 6.0f * s, 255, 255, 255,
					_stricmp(app->cg_draft.solid_color, k_solid_swatches[i]) == 0 ? 255 : 90);
			}
		}
	}

	fs_art_button(&app->art, fx, my0 + mh - 52.0f * s, 200.0f * s, 36.0f * s, "SAVE SHORTCUT",
		fs_pt_in(app->mx, app->my, fx, my0 + mh - 52.0f * s, 200.0f * s, 36.0f * s), 1, 34, 197, 94, fs_sc_px(12.5f, s));
}

void render_credits_modal(struct fs_app *app, float x, float y, float w, float h, float s)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	int tcount = fs_credits_tab_count();
	int ecount;
	int i;
	float pad = 20.0f * s;
	float tw, list_y;
	int is_lic_tab = (app->credits.tab == 5);

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 248, T->pri_r, T->pri_g, T->pri_b, 210, 1);
	fs_art_draw_ce_brackets(&app->art, x + 6.0f * s, y + 6.0f * s, w - 12.0f * s, h - 12.0f * s, 18.0f * s, 2.0f * s, T->sec_r, T->sec_g, T->sec_b, 185);
	fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERSUITE CREDITS, GIT LINEAGE & LICENSES",
		x + pad, y + 12.0f * s, fs_sc_px(20.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, w - 420.0f * s);
	fs_art_pill_button(&app->art, x + w - pad - 384.0f * s, y + 13.0f * s, 126.0f * s, 28.0f * s, "OPEN CREDITS.MD",
		fs_pt_in(app->mx, app->my, x + w - pad - 384.0f * s, y + 13.0f * s, 126.0f * s, 28.0f * s), 0, T->sec_r, T->sec_g, T->sec_b, fs_sc_px(10.0f, s));
	fs_art_pill_button(&app->art, x + w - pad - 250.0f * s, y + 13.0f * s, 126.0f * s, 28.0f * s, "OPEN LICENSE.TXT",
		fs_pt_in(app->mx, app->my, x + w - pad - 250.0f * s, y + 13.0f * s, 126.0f * s, 28.0f * s), 0, 52, 211, 153, fs_sc_px(10.0f, s));
	fs_art_pill_button(&app->art, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s, "CLOSE [ESC]",
		fs_pt_in(app->mx, app->my, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.5f, s));

	tw = (w - pad * 2.0f - (float)(tcount - 1) * (6.0f * s)) / (float)(tcount > 0 ? tcount : 1);
	for (i = 0; i < tcount; i++)
	{
		float tx = x + pad + (float)i * (tw + 6.0f * s);
		fs_art_pill_button(&app->art, tx, y + 52.0f * s, tw, 32.0f * s, fs_credits_tab_title(i),
			fs_pt_in(app->mx, app->my, tx, y + 52.0f * s, tw, 32.0f * s),
			i == app->credits.tab,
			i == 5 ? 245 : (i == 6 ? 52 : T->pri_r),
			i == 5 ? 184 : (i == 6 ? 211 : T->pri_g),
			i == 5 ? 61 : (i == 6 ? 153 : T->pri_b),
			fs_sc_px(10.5f, s));
	}

	list_y = y + 96.0f * s;
	if (is_lic_tab)
	{
		float bh = 44.0f * s;
		fs_art_draw_glass_panel(&app->art, x + pad, list_y, w - pad * 2.0f, bh, 8.0f * s,
			34, 24, 8, 232, 245, 184, 61, 210, 0);
		fs_art_draw_text(&app->art, FS_FONT_BOLD,
			"AGPL-3.0 §0 LEGAL NOTICE: Copyright (c) 2025-2026 SutlabSol, OpenCE Contributors & upstream authors. NO WARRANTY.",
			x + pad + 12.0f * s, list_y + 6.0f * s, fs_sc_px(11.5f, s), 245, 200, 96, 255, w - pad * 2.0f - 24.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR,
			"FaberOnline / Halo CE / OpenForge: AGPL-3.0-or-later | FaberHR wrapper: MIT (+ ReXGlue/Xenia BSD-3) | Zero retail maps or translated game binaries distributed.",
			x + pad + 12.0f * s, list_y + 24.0f * s, fs_sc_px(10.5f, s), 235, 230, 210, 255, w - pad * 2.0f - 24.0f * s);
		list_y += bh + 8.0f * s;
	}

	ecount = fs_credits_entry_count(app->credits.tab);
	{
		float card_h = 80.0f * s;
		float card_gap = 8.0f * s;
		int max_vis = (int)((y + h - 18.0f * s - list_y) / (card_h + card_gap));
		int start = app->credits.scroll;
		if (max_vis < 1) max_vis = 1;
		if (start > ecount - max_vis) start = ecount - max_vis;
		if (start < 0) start = 0;

		for (i = start; i < ecount && (i - start) < max_vis; i++)
		{
			const struct fs_credit_entry *ce = fs_credits_entry_get(app->credits.tab, i);
			float cy = list_y + (float)(i - start) * (card_h + card_gap);
			float cw = w - pad * 2.0f;
			char line2[320];
			if (!ce) continue;
			fs_art_draw_glass_panel(&app->art, x + pad, cy, cw, card_h, 10.0f * s,
				T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 190, 0);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, ce->component,
				x + pad + 12.0f * s, cy + 7.0f * s, fs_sc_px(14.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 240.0f * s);
			fs_art_draw_pill(&app->art, x + pad + cw - 208.0f * s, cy + 7.0f * s, 196.0f * s, 22.0f * s, ce->license,
				T->chrome_r, T->chrome_g, T->chrome_b, 228, T->pri_r, T->pri_g, T->pri_b, 185, T->sec_r, T->sec_g, T->sec_b, 1, fs_sc_px(10.5f, s));
			snprintf(line2, sizeof(line2), "Chain: %s  |  Author: %s", ce->chain, ce->author);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, line2,
				x + pad + 12.0f * s, cy + 30.0f * s, fs_sc_px(11.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, cw - 130.0f * s);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, ce->notes,
				x + pad + 12.0f * s, cy + 50.0f * s, fs_sc_px(11.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, cw - 134.0f * s);
			if (ce->url && ce->url[0])
				fs_art_pill_button(&app->art, x + pad + cw - 110.0f * s, cy + 42.0f * s, 98.0f * s, 26.0f * s, "COPY URL",
					fs_pt_in(app->mx, app->my, x + pad + cw - 110.0f * s, cy + 42.0f * s, 98.0f * s, 26.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.5f, s));
		}
	}
}

void render_guide_modal_chrome(struct fs_app *app, const struct fs_theme_palette *T,
	const struct fs_chrome_metrics *M, float w)
{
	int loading = fs_faberlive_guide_is_loading();
	int bpx = fs_sc_px(10.5f, M->s);
	fs_art_fill_rect(app->renderer, 0.0f, M->top_h, w, M->body_h, T->bg_r, T->bg_g, T->bg_b, 196);
	fs_art_draw_glass_panel(&app->art, M->guide_modal.x, M->guide_modal.y, M->guide_modal.w, M->guide_modal.h,
		14.0f * M->s, T->chrome_r, T->chrome_g, T->chrome_b, 248, T->pri_r, T->pri_g, T->pri_b, 215, 1);
	fs_art_draw_ce_brackets(&app->art, M->guide_modal.x + 6.0f * M->s, M->guide_modal.y + 6.0f * M->s,
		M->guide_modal.w - 12.0f * M->s, M->guide_modal.h - 12.0f * M->s, 18.0f * M->s, 2.0f * M->s,
		T->sec_r, T->sec_g, T->sec_b, 185);
	fs_art_fill_rect(app->renderer, M->guide_hdr.x + 12.0f * M->s, M->guide_hdr.y + M->guide_hdr.h - 1.0f,
		M->guide_hdr.w - 24.0f * M->s, 1.5f, T->pri_r, T->pri_g, T->pri_b, 145);
	fs_art_draw_text(&app->art, FS_FONT_HALO, "HALOSTATS.CC  //  EMBEDDED WEB GUIDE",
		M->guide_hdr.x + 18.0f * M->s, M->guide_hdr.y + 11.0f * M->s, fs_sc_px(18.0f, M->s),
		T->pri_r, T->pri_g, T->pri_b, 255, M->btn_guide_back.x - M->guide_hdr.x - (loading ? 130.0f : 28.0f) * M->s);
	if (loading)
	{
		fs_art_draw_pill(&app->art, M->btn_guide_back.x - 112.0f * M->s, M->guide_hdr.y + 12.0f * M->s,
			100.0f * M->s, 22.0f * M->s, "LOADING...",
			T->panel_r, T->panel_g, T->panel_b, 235, T->sec_r, T->sec_g, T->sec_b, 210,
			T->sec_r, T->sec_g, T->sec_b, 1, fs_sc_px(10.0f, M->s));
	}
	fs_art_pill_button(&app->art, M->btn_guide_back.x, M->btn_guide_back.y, M->btn_guide_back.w, M->btn_guide_back.h, "< BACK",
		fs_pt_in(app->mx, app->my, M->btn_guide_back.x, M->btn_guide_back.y, M->btn_guide_back.w, M->btn_guide_back.h),
		0, T->pri_r, T->pri_g, T->pri_b, bpx);
	fs_art_pill_button(&app->art, M->btn_guide_reload.x, M->btn_guide_reload.y, M->btn_guide_reload.w, M->btn_guide_reload.h, "RELOAD",
		fs_pt_in(app->mx, app->my, M->btn_guide_reload.x, M->btn_guide_reload.y, M->btn_guide_reload.w, M->btn_guide_reload.h),
		0, T->pri_r, T->pri_g, T->pri_b, bpx);
	fs_art_pill_button(&app->art, M->btn_guide_ext.x, M->btn_guide_ext.y, M->btn_guide_ext.w, M->btn_guide_ext.h, "OPEN BROWSER",
		fs_pt_in(app->mx, app->my, M->btn_guide_ext.x, M->btn_guide_ext.y, M->btn_guide_ext.w, M->btn_guide_ext.h),
		0, T->sec_r, T->sec_g, T->sec_b, bpx);
	fs_art_pill_button(&app->art, M->btn_guide_close.x, M->btn_guide_close.y, M->btn_guide_close.w, M->btn_guide_close.h,
		app->overlay_mode ? "CLOSE [ESC]" : "CLOSE [ESC / F1]",
		fs_pt_in(app->mx, app->my, M->btn_guide_close.x, M->btn_guide_close.y, M->btn_guide_close.w, M->btn_guide_close.h),
		0, 220, 48, 60, bpx);
	fs_art_draw_glass_panel(&app->art, M->guide_content.x, M->guide_content.y, M->guide_content.w, M->guide_content.h,
		8.0f * M->s, T->panel_r, T->panel_g, T->panel_b, 240, T->border_r, T->border_g, T->border_b, 160, 0);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR,
		app->overlay_mode
			? "Embedded HaloStats.cc WebView2 surface  |  Use CLOSE [ESC], press ESC, or click outside this panel to return."
			: "Embedded HaloStats.cc WebView2 surface  |  Use CLOSE [ESC / F1], press ESC / F1, or click outside this panel to return.",
		M->guide_content.x + 24.0f * M->s, M->guide_content.y + M->guide_content.h * 0.48f, fs_sc_px(13.0f, M->s),
		T->mut_r, T->mut_g, T->mut_b, 255, M->guide_content.w - 48.0f * M->s);
}

void fs_x360_toast_push(struct fs_app *app, const struct fs_x360_toast *t)
{
	if (!app || !t) return;
	if (!app->x360_active)
	{
		app->x360_queue[0] = *t;
		app->x360_q_count = 1;
		app->x360_active = 1;
		app->x360_start_ms = fs_now_ms();
		if (app->cfg.x360_bloop_toasts)
			fs_audio_play(&app->audio, FS_SFX_BLOOP);
		return;
	}
	if (app->x360_q_count < 6)
		app->x360_queue[app->x360_q_count++] = *t;
}

static void x360_toast_pop(struct fs_app *app)
{
	if (!app) return;
	if (app->x360_q_count <= 1)
	{
		app->x360_q_count = 0;
		app->x360_active = 0;
		return;
	}
	memmove(&app->x360_queue[0], &app->x360_queue[1], (size_t)(app->x360_q_count - 1) * sizeof(app->x360_queue[0]));
	app->x360_q_count--;
	app->x360_active = 1;
	app->x360_start_ms = fs_now_ms();
	if (app->cfg.x360_bloop_toasts)
		fs_audio_play(&app->audio, FS_SFX_BLOOP);
}

static unsigned long x360_toast_duration_ms(const struct fs_x360_toast *t)
{
	if (!t) return 7500UL;
	if (t->kind == FS_X360_TOAST_FRIEND_REQ || t->kind == FS_X360_TOAST_GAME_INVITE)
		return 10000UL;
	return 7500UL;
}

void poll_friend_request_popup(struct fs_app *app)
{
	struct fs_friend_request rqs[FS_MAX_REQUESTS];
	struct fs_friend_entry frs[FS_MAX_FRIENDS];
	struct fs_invite_entry invs[FS_MAX_INVITES];
	struct fs_dm_entry dm0;
	int rq_cnt = 0, fr_cnt = 0, inv_cnt = 0, dm_cnt = 0, ach_cnt = 0, pseq = 0, dm_seq = 0, i;
	unsigned long now_ms = fs_now_ms();

	if (!app) return;
	if (app->x360_active && !app->preview_bloop)
	{
		unsigned long dur = x360_toast_duration_ms(&app->x360_queue[0]);
		if ((now_ms - app->x360_start_ms) >= dur)
			x360_toast_pop(app);
	}

	memset(&dm0, 0, sizeof(dm0));
#ifdef _WIN32
	if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
	pseq = app->live.poll_seq;
	dm_seq = app->live.dm_poll_seq;
	rq_cnt = app->live.request_count;
	if (rq_cnt > FS_MAX_REQUESTS) rq_cnt = FS_MAX_REQUESTS;
	if (rq_cnt > 0) memcpy(rqs, app->live.requests, (size_t)rq_cnt * sizeof(rqs[0]));

	fr_cnt = app->live.friend_count;
	if (fr_cnt > FS_MAX_FRIENDS) fr_cnt = FS_MAX_FRIENDS;
	if (fr_cnt > 0) memcpy(frs, app->live.friends, (size_t)fr_cnt * sizeof(frs[0]));

	inv_cnt = app->live.invite_count;
	if (inv_cnt > FS_MAX_INVITES) inv_cnt = FS_MAX_INVITES;
	if (inv_cnt > 0) memcpy(invs, app->live.invites, (size_t)inv_cnt * sizeof(invs[0]));

	dm_cnt = app->live.dm_inbox_count;
	if (dm_cnt > 0) dm0 = app->live.dm_inbox[0];
	ach_cnt = app->live.stats.achievements_unlocked;
#ifdef _WIN32
	if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif

	if (pseq <= 0)
		return;

	if (!app->fr_seen_seeded)
	{
		for (i = 0; i < rq_cnt && app->fr_seen_count < FS_MAX_REQUESTS; i++)
		{
			if (!rqs[i].player_id[0]) continue;
			snprintf(app->fr_seen_ids[app->fr_seen_count++], sizeof(app->fr_seen_ids[0]), "%s", rqs[i].player_id);
		}
		app->fr_seen_seeded = 1;
	}
	else
	{
		for (i = 0; i < rq_cnt; i++)
		{
			int j, seen = 0;
			if (!rqs[i].player_id[0]) continue;
			for (j = 0; j < app->fr_seen_count; j++)
			{
				if (_stricmp(app->fr_seen_ids[j], rqs[i].player_id) == 0) { seen = 1; break; }
			}
			if (!seen)
			{
				struct fs_x360_toast t;
				memset(&t, 0, sizeof(t));
				if (app->fr_seen_count < FS_MAX_REQUESTS)
					snprintf(app->fr_seen_ids[app->fr_seen_count++], sizeof(app->fr_seen_ids[0]), "%s", rqs[i].player_id);
				t.kind = FS_X360_TOAST_FRIEND_REQ;
				snprintf(t.title, sizeof(t.title), "FRIEND REQUEST");
				snprintf(t.subtitle, sizeof(t.subtitle), "%s", rqs[i].gamertag[0] ? rqs[i].gamertag : rqs[i].player_id);
				snprintf(t.actor_id, sizeof(t.actor_id), "%s", rqs[i].player_id);
				t.has_emblem = rqs[i].has_emblem;
				t.emblem_fg = rqs[i].emblem_fg; t.emblem_bg = rqs[i].emblem_bg; t.emblem_toggle = rqs[i].emblem_toggle;
				t.emblem_c1 = rqs[i].emblem_c1; t.emblem_c2 = rqs[i].emblem_c2; t.emblem_c3 = rqs[i].emblem_c3;
				fs_x360_toast_push(app, &t);
			}
		}
	}

	/* Friends coming online */
	if (!app->online_seen_seeded)
	{
		app->online_seen_count = 0;
		for (i = 0; i < fr_cnt && app->online_seen_count < FS_MAX_FRIENDS; i++)
		{
			if (frs[i].online && frs[i].player_id[0])
				snprintf(app->online_seen_ids[app->online_seen_count++], sizeof(app->online_seen_ids[0]), "%s", frs[i].player_id);
		}
		app->online_seen_seeded = 1;
	}
	else
	{
		int next_cnt = 0;
		char next_ids[FS_MAX_FRIENDS][24];
		for (i = 0; i < fr_cnt && next_cnt < FS_MAX_FRIENDS; i++)
		{
			int j, was_on = 0;
			if (!frs[i].online || !frs[i].player_id[0]) continue;
			snprintf(next_ids[next_cnt++], sizeof(next_ids[0]), "%s", frs[i].player_id);
			for (j = 0; j < app->online_seen_count; j++)
			{
				if (_stricmp(app->online_seen_ids[j], frs[i].player_id) == 0) { was_on = 1; break; }
			}
			if (!was_on)
			{
				struct fs_x360_toast t;
				memset(&t, 0, sizeof(t));
				t.kind = FS_X360_TOAST_FRIEND_ONLINE;
				snprintf(t.title, sizeof(t.title), "FRIEND ONLINE");
				snprintf(t.subtitle, sizeof(t.subtitle), "%s", frs[i].gamertag[0] ? frs[i].gamertag : frs[i].player_id);
				snprintf(t.actor_id, sizeof(t.actor_id), "%s", frs[i].player_id);
				fs_x360_toast_push(app, &t);
			}
		}
		app->online_seen_count = next_cnt;
		if (next_cnt > 0) memcpy(app->online_seen_ids, next_ids, (size_t)next_cnt * sizeof(next_ids[0]));
	}

	/* Seed / notify new invites, voice DMs, and achievements */
	if (!app->x360_seeded)
	{
		for (i = 0; i < inv_cnt; i++)
			if (invs[i].id > app->last_seen_inv_id) app->last_seen_inv_id = invs[i].id;
		if (dm_seq > 0 && dm_cnt > 0) app->last_seen_dm_id = dm0.id;
		app->last_seen_ach_count = ach_cnt;
		app->x360_seeded = 1;
		return;
	}

	for (i = 0; i < inv_cnt; i++)
	{
		if (!invs[i].dismissed && invs[i].id > app->last_seen_inv_id)
		{
			struct fs_x360_toast t;
			memset(&t, 0, sizeof(t));
			app->last_seen_inv_id = invs[i].id;
			t.kind = FS_X360_TOAST_GAME_INVITE;
			snprintf(t.title, sizeof(t.title), "GAME INVITE");
			snprintf(t.subtitle, sizeof(t.subtitle), "%s - %s",
				invs[i].from_name[0] ? invs[i].from_name : "Friend",
				invs[i].map_mode[0] ? invs[i].map_mode : "Multiplayer Lobby");
			snprintf(t.actor_id, sizeof(t.actor_id), "%s", invs[i].from_id);
			snprintf(t.join_game, sizeof(t.join_game), "%s", invs[i].game_id[0] ? invs[i].game_id : "faberce");
			snprintf(t.join_addr, sizeof(t.join_addr), "%s", invs[i].join_address);
			t.ref_id = invs[i].id;
			fs_x360_toast_push(app, &t);
		}
	}
	if (dm_cnt > 0 && dm0.id > app->last_seen_dm_id && dm0.read_at == 0)
	{
		struct fs_x360_toast t;
		memset(&t, 0, sizeof(t));
		app->last_seen_dm_id = dm0.id;
		t.kind = FS_X360_TOAST_VOICE_MSG;
		snprintf(t.title, sizeof(t.title), dm0.is_voice ? "VOICE MESSAGE" : "NEW MESSAGE");
		snprintf(t.subtitle, sizeof(t.subtitle), "%s%s",
			dm0.from_name[0] ? dm0.from_name : "Spartan",
			dm0.is_voice ? " sent a voice clip" : " sent a message");
		snprintf(t.actor_id, sizeof(t.actor_id), "%s", dm0.from_id);
		t.ref_id = dm0.id;
		fs_x360_toast_push(app, &t);
	}
	if (ach_cnt > app->last_seen_ach_count && app->last_seen_ach_count >= 0)
	{
		struct fs_x360_toast t;
		memset(&t, 0, sizeof(t));
		t.kind = FS_X360_TOAST_ACHIEVEMENT;
		snprintf(t.title, sizeof(t.title), "ACHIEVEMENT UNLOCKED");
		snprintf(t.subtitle, sizeof(t.subtitle), "%d Total Unlocked  -  %d G", ach_cnt, app->live.stats.combined_gamerscore);
		app->last_seen_ach_count = ach_cnt;
		fs_x360_toast_push(app, &t);
	}
}

static int compute_fr_popup_rect(
	const struct fs_app *app,
	float w, float h, float s, float bot_h,
	float *ox, float *oy, float *ow, float *oh,
	float *oexpand, unsigned char *oalpha)
{
	unsigned long elapsed, dur;
	float expand = 1.0f, alpha = 1.0f, full_w, pill_h, cur_w;
	if (!app || !app->x360_active || app->x360_q_count <= 0) return 0;
	dur = x360_toast_duration_ms(&app->x360_queue[0]);
	elapsed = fs_now_ms() - app->x360_start_ms;
	if (!app->preview_bloop && elapsed >= dur) return 0;
	if (elapsed < 280UL)
	{
		float t = (float)elapsed / 280.0f;
		expand = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
	}
	if (!app->preview_bloop && elapsed > dur - 350UL)
		alpha = (float)(dur - elapsed) / 350.0f;
	if (alpha < 0.0f) alpha = 0.0f;
	if (alpha > 1.0f) alpha = 1.0f;

	full_w = floorf(456.0f * s);
	if (full_w > w - floorf(28.0f * s)) full_w = w - floorf(28.0f * s);
	pill_h = floorf(64.0f * s);
	cur_w = floorf(pill_h + (full_w - pill_h) * expand);

	*ow = cur_w;
	*oh = pill_h;
	*ox = floorf((w - cur_w) * 0.5f);
	*oy = h - bot_h - floorf(80.0f * s);
	if (oexpand) *oexpand = expand;
	if (oalpha) *oalpha = (unsigned char)floorf(255.0f * alpha);
	return 1;
}

void render_friend_request_popup(
	struct fs_app *app,
	const struct fs_theme_palette *T,
	float w, float h, float s, float bot_h)
{
	float px, py, pw, ph, expand = 1.0f;
	unsigned char alpha = 255;
	unsigned char ar = 52, ag = 211, ab = 153;
	float rad, badge_d, badge_x, badge_y, ems;
	const struct fs_x360_toast *t;
	if (!compute_fr_popup_rect(app, w, h, s, bot_h, &px, &py, &pw, &ph, &expand, &alpha))
		return;
	t = &app->x360_queue[0];
	if (t->kind == FS_X360_TOAST_VOICE_MSG) { ar = 56; ag = 189; ab = 248; }
	else if (t->kind == FS_X360_TOAST_GAME_INVITE) { ar = 245; ag = 166; ab = 35; }
	else if (t->kind == FS_X360_TOAST_ACHIEVEMENT) { ar = 250; ag = 204; ab = 21; }

	rad = floorf(ph * 0.5f);
	fs_art_draw_shadow(&app->art, px, py, pw, ph, 14.0f * s, rad, (unsigned char)(140 * alpha / 255));
	fs_art_draw_glass_panel(&app->art, px, py, pw, ph, rad,
		T->chrome_r, T->chrome_g, T->chrome_b, (unsigned char)(248 * alpha / 255),
		ar, ag, ab, (unsigned char)(240 * alpha / 255), 1);

	badge_d = floorf(48.0f * s);
	badge_x = px + floorf(8.0f * s);
	badge_y = py + floorf((ph - badge_d) * 0.5f);
	fs_art_draw_rounded_box(&app->art, badge_x, badge_y, badge_d, badge_d, badge_d * 0.5f,
		10, 22, 38, alpha);
	fs_art_draw_rounded_outline(&app->art, badge_x, badge_y, badge_d, badge_d, badge_d * 0.5f,
		ar, ag, ab, alpha);
	ems = badge_d - floorf(8.0f * s);
	if (t->kind == FS_X360_TOAST_FRIEND_REQ || t->kind == FS_X360_TOAST_FRIEND_ONLINE)
	{
		fs_cosmetics_draw_emblem(&app->cosmetics,
			t->has_emblem ? t->emblem_fg : 0, t->has_emblem ? t->emblem_bg : 0,
			t->has_emblem ? t->emblem_toggle : 0, t->has_emblem ? t->emblem_c1 : 0,
			t->has_emblem ? t->emblem_c2 : 1, t->has_emblem ? t->emblem_c3 : 2,
			badge_x + floorf(4.0f * s), badge_y + floorf(4.0f * s), ems, alpha);
	}
	else
	{
		const char *glyph = (t->kind == FS_X360_TOAST_VOICE_MSG) ? "MSG" : (t->kind == FS_X360_TOAST_GAME_INVITE ? "INV" : "G");
		fs_art_draw_text(&app->art, FS_FONT_HALO, glyph,
			badge_x + floorf(t->kind == FS_X360_TOAST_ACHIEVEMENT ? 16.0f : 9.0f) * s,
			badge_y + floorf(14.0f * s), fs_sc_px(t->kind == FS_X360_TOAST_ACHIEVEMENT ? 18.0f : 12.0f, s),
			ar, ag, ab, alpha, badge_d);
	}

	if (expand >= 0.72f)
	{
		float tx = badge_x + badge_d + floorf(12.0f * s);
		int has_btns = (t->kind == FS_X360_TOAST_FRIEND_REQ || t->kind == FS_X360_TOAST_GAME_INVITE || t->kind == FS_X360_TOAST_VOICE_MSG);
		float acc_w = floorf(70.0f * s), dec_w = floorf(70.0f * s), bh = floorf(28.0f * s);
		float by = py + floorf((ph - bh) * 0.5f);
		float dec_x = px + pw - floorf(14.0f * s) - dec_w;
		float acc_x = dec_x - floorf(6.0f * s) - acc_w;
		float txt_max = (has_btns ? acc_x : (px + pw - floorf(18.0f * s))) - tx - floorf(8.0f * s);
		if (txt_max > floorf(40.0f * s))
		{
			fs_art_draw_text(&app->art, FS_FONT_BOLD, t->title,
				tx, py + floorf(13.0f * s), fs_sc_px(10.0f, s), ar, ag, ab, alpha, txt_max);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, t->subtitle,
				tx, py + floorf(29.0f * s), fs_sc_px(12.5f, s), 255, 255, 255, alpha, txt_max);
		}
		if (t->kind == FS_X360_TOAST_FRIEND_REQ)
		{
			fs_art_pill_button(&app->art, acc_x, by, acc_w, bh, "ACCEPT",
				fs_pt_in(app->mx, app->my, acc_x, by, acc_w, bh), 1, 34, 197, 94, fs_sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dec_x, by, dec_w, bh, "DECLINE",
				fs_pt_in(app->mx, app->my, dec_x, by, dec_w, bh), 0, 148, 163, 184, fs_sc_px(9.5f, s));
		}
		else if (t->kind == FS_X360_TOAST_GAME_INVITE)
		{
			fs_art_pill_button(&app->art, acc_x, by, acc_w, bh, "JOIN",
				fs_pt_in(app->mx, app->my, acc_x, by, acc_w, bh), 1, 245, 166, 35, fs_sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dec_x, by, dec_w, bh, "DISMISS",
				fs_pt_in(app->mx, app->my, dec_x, by, dec_w, bh), 0, 148, 163, 184, fs_sc_px(9.5f, s));
		}
		else if (t->kind == FS_X360_TOAST_VOICE_MSG)
		{
			fs_art_pill_button(&app->art, acc_x, by, acc_w, bh, "PLAY",
				fs_pt_in(app->mx, app->my, acc_x, by, acc_w, bh), 1, 56, 189, 248, fs_sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dec_x, by, dec_w, bh, "OPEN",
				fs_pt_in(app->mx, app->my, dec_x, by, dec_w, bh), 0, 148, 163, 184, fs_sc_px(9.5f, s));
		}
	}
}

int handle_friend_request_popup_click(
	struct fs_app *app,
	float w, float h, float s, float bot_h,
	float mx, float my)
{
	float px, py, pw, ph, expand = 1.0f;
	float acc_w, dec_w, bh, by, dec_x, acc_x;
	struct fs_x360_toast t;
	if (!compute_fr_popup_rect(app, w, h, s, bot_h, &px, &py, &pw, &ph, &expand, NULL))
		return 0;
	if (!fs_pt_in(mx, my, px, py, pw, ph))
		return 0;
	if (expand < 0.72f)
		return 1;
	t = app->x360_queue[0];
	acc_w = floorf(70.0f * s);
	dec_w = floorf(70.0f * s);
	bh = floorf(28.0f * s);
	by = py + floorf((ph - bh) * 0.5f);
	dec_x = px + pw - floorf(14.0f * s) - dec_w;
	acc_x = dec_x - floorf(6.0f * s) - acc_w;
	if (t.kind == FS_X360_TOAST_FRIEND_REQ)
	{
		if (fs_pt_in(mx, my, acc_x, by, acc_w, bh))
		{
			char msg[96];
			fs_faberlive_friend_respond(&app->live, t.actor_id, 1);
			snprintf(msg, sizeof(msg), "Accepted friend request from %s.", t.subtitle);
			fs_show_toast(app, msg);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			x360_toast_pop(app);
			return 1;
		}
		if (fs_pt_in(mx, my, dec_x, by, dec_w, bh))
		{
			fs_faberlive_friend_respond(&app->live, t.actor_id, 0);
			fs_audio_play(&app->audio, FS_SFX_BACK);
			x360_toast_pop(app);
			return 1;
		}
	}
	else if (t.kind == FS_X360_TOAST_GAME_INVITE)
	{
		if (fs_pt_in(mx, my, acc_x, by, acc_w, bh))
		{
			if (t.ref_id > 0) fs_faberlive_ack_invite_async(&app->live, t.ref_id);
			fs_launch_join_target(app, t.join_game, t.join_addr);
			x360_toast_pop(app);
			return 1;
		}
		if (fs_pt_in(mx, my, dec_x, by, dec_w, bh))
		{
			if (t.ref_id > 0) fs_faberlive_ack_invite_async(&app->live, t.ref_id);
			fs_audio_play(&app->audio, FS_SFX_BACK);
			x360_toast_pop(app);
			return 1;
		}
	}
	else if (t.kind == FS_X360_TOAST_VOICE_MSG)
	{
		if (fs_pt_in(mx, my, acc_x, by, acc_w, bh))
		{
			if (t.ref_id > 0)
			{
				fs_faberlive_fetch_dm_audio(&app->live, t.ref_id);
				fs_faberlive_dm_mark_read(&app->live, t.ref_id, 0);
			}
			fs_show_toast(app, "Playing voice message...");
			x360_toast_pop(app);
			return 1;
		}
		if (fs_pt_in(mx, my, dec_x, by, dec_w, bh))
		{
			app->hub_panel = FS_PANEL_SPARTAN;
			app->live_ui.active_tab = FS_LIVE_TAB_FRIENDS;
			app->live_ui.friends_subtab = 1;
			x360_toast_pop(app);
			return 1;
		}
	}
	else
	{
		x360_toast_pop(app);
	}
	return 1;
}

void render_talking_hud_pill(
	struct fs_app *app,
	float w, float h, float s,
	int in_overlay)
{
	char names[FS_VOICE_MAX_MEMBERS][40];
	float lvls[FS_VOICE_MAX_MEMBERS];
	int n, i;
	char label[160] = "";
	size_t off = 0;
	float pw, ph, px, py;
	(void)h;
	if (!app || !app->cfg.voice_hud_pill) return;
	n = fs_voice_get_active_talkers(&app->voice, names, lvls, FS_VOICE_MAX_MEMBERS);
	if (n <= 0) return;

	for (i = 0; i < n && i < 3 && off + 44 < sizeof(label); i++)
		off += (size_t)snprintf(label + off, sizeof(label) - off, "%s%s", i > 0 ? ", " : "", names[i]);
	if (n > 3 && off + 10 < sizeof(label))
		snprintf(label + off, sizeof(label) - off, " +%d", n - 3);

	ph = floorf(30.0f * s);
	pw = floorf(74.0f * s) + (float)fs_art_measure_text(&app->art, FS_FONT_BOLD, fs_sc_px(11.0f, s), label);
	if (pw > floorf(340.0f * s)) pw = floorf(340.0f * s);
	px = w - pw - floorf(22.0f * s);
	py = in_overlay ? floorf(18.0f * s) : floorf(66.0f * s);

	fs_art_draw_shadow(&app->art, px, py, pw, ph, 10.0f * s, ph * 0.5f, 110);
	fs_art_draw_glass_panel(&app->art, px, py, pw, ph, ph * 0.5f,
		8, 32, 26, 238, 52, 211, 153, 235, 1);
	for (i = 0; i < 4; i++)
	{
		float amp = (n > 0 ? lvls[0] : 0.5f);
		float bh = floorf((6.0f + amp * (float)(i == 1 || i == 2 ? 12 : 8)) * s);
		fs_art_draw_rounded_box(&app->art, px + (12.0f + (float)i * 5.5f) * s,
			py + (ph - bh) * 0.5f, 3.5f * s, bh, 1.5f, 110, 231, 183, 255);
	}
	fs_art_draw_text(&app->art, FS_FONT_BOLD, label,
		px + 38.0f * s, py + floorf(8.0f * s), fs_sc_px(11.0f, s), 209, 250, 229, 255, pw - 50.0f * s);
}


void render_hub_quick_guide(struct fs_app *app, float w, float h, float s)
{
	float gw = floorf(420.0f * s);
	float bump_cy = floorf(h * 0.255f);
	float bump_r = floorf(26.0f * s);
	float bow = floorf(20.0f * s);
	float pad = floorf(20.0f * s);
	float spine_w = floorf(34.0f * s);
	float inner_w = gw - spine_w - pad * 2.0f;
	float cap_h = floorf(56.0f * s);
	float bot_h = floorf(62.0f * s);
	float card_y = cap_h + floorf(18.0f * s);
	float card_h = floorf(76.0f * s);
	float row_y0 = card_y + card_h + floorf(18.0f * s);
	float row_h = floorf(42.0f * s);
	float row_gap = floorf(4.0f * s);
	static const char *const k_hg_rows[5] = {
		"Switch Profile / Sign In",
		"Fireteam Dock",
		"Friends & Requests",
		"Downloads & Updates",
		"Hub Settings & Themes"
	};
	char clock_str[16], sub_txt[96];
	int i;

	if (gw > w * 0.44f) gw = floorf(w * 0.44f);
	inner_w = gw - spine_w - pad * 2.0f;
	fs_format_local_clock_hhmm(clock_str, sizeof(clock_str));

	/* Dim right side of Hub cleanly */
	fs_art_draw_hgrad(&app->art, 0.0f, 0.0f, w, h, 8, 12, 10, 175, 8, 12, 10, 118);

	/* Sculpted Brushed-Silver Xbox 360 Quick Guide Blade */
	fs_art_draw_curved_guide_shell(&app->art, gw, h, bow, bump_cy, bump_r, 0, 118, 224, 42, s);
	fs_art_draw_text_right(&app->art, FS_FONT_BOLD, clock_str, gw - spine_w - pad, floorf(19.0f * s),
		fs_sc_px(14.5f, s), 244, 248, 244, 255, floorf(64.0f * s));

	/* Focused Frosted Ivory Gamercard */
	fs_art_draw_blades_focus_card(&app->art, pad, card_y, inner_w, card_h, floorf(10.0f * s), 0, 118, 224, 42,
		fs_pt_in(app->mx, app->my, pad, card_y, inner_w, card_h));
	{
		float esz = floorf(50.0f * s);
		fs_cosmetics_draw_emblem(&app->cosmetics,
			app->live.cosmetics.fg, app->live.cosmetics.bg, app->live.cosmetics.secondary_layer,
			app->live.cosmetics.primary_color, app->live.cosmetics.secondary_color, app->live.cosmetics.background_color,
			pad + floorf(12.0f * s), card_y + floorf((card_h - esz) * 0.5f), esz, 255);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, app->live.gamertag[0] ? app->live.gamertag : "Spartan",
			pad + esz + floorf(24.0f * s), card_y + floorf(16.0f * s), fs_sc_px(16.5f, s), 18, 26, 20, 255, inner_w - esz - 36.0f * s);
		snprintf(sub_txt, sizeof(sub_txt), "%s  -  %d G  -  %d cR",
			app->live.presence_mode == FS_PRES_OFFLINE ? "Offline" : (app->live.presence_mode == FS_PRES_AWAY ? "Away" : "Online"),
			app->live.stats.combined_gamerscore, app->live.seasons.credits_balance);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, sub_txt,
			pad + esz + floorf(24.0f * s), card_y + floorf(42.0f * s), fs_sc_px(11.0f, s), 52, 74, 56, 240, inner_w - esz - 36.0f * s);
	}

	/* Clean Menu Rows */
	for (i = 0; i < 5; i++)
	{
		float ry = row_y0 + (float)i * (row_h + row_gap);
		int hov = fs_pt_in(app->mx, app->my, pad, ry, inner_w, row_h);
		char rlbl[80];
		if (i == 1) snprintf(rlbl, sizeof(rlbl), "%s (%d/%d)", k_hg_rows[i], app->social_v4.party_member_count, 8);
		else if (i == 2 && app->live.request_count > 0) snprintf(rlbl, sizeof(rlbl), "%s (%d)", k_hg_rows[i], app->live.request_count);
		else snprintf(rlbl, sizeof(rlbl), "%s", k_hg_rows[i]);
		if (hov)
			fs_art_draw_blades_focus_card(&app->art, pad, ry, inner_w, row_h, floorf(8.0f * s), 0, 118, 224, 42, 1);
		else
			fs_art_fill_rect(app->renderer, pad + 6.0f * s, ry + row_h - 1.0f, inner_w - 12.0f * s, 1.0f, 122, 128, 130, 110);
		fs_art_draw_text(&app->art, hov ? FS_FONT_BOLD : FS_FONT_REGULAR, rlbl,
			pad + floorf(18.0f * s), ry + floorf(12.0f * s), fs_sc_px(13.5f, s), 20, 26, 22, 255, inner_w - 28.0f * s);
	}

	/* Compact Frosted FABERONLINE Footer Badge */
	{
		float fh = floorf(54.0f * s);
		float fy = (h - bot_h) - floorf(16.0f * s) - fh;
		fs_art_draw_rounded_vgrad(&app->art, pad, fy, inner_w, fh, floorf(10.0f * s), 244, 246, 242, 250, 206, 212, 206, 250);
		fs_art_draw_rounded_outline(&app->art, pad, fy, inner_w, fh, floorf(10.0f * s), 255, 255, 255, 255);
		fs_art_draw_ring_emblem(&app->art, pad + floorf(38.0f * s), fy + fh * 0.5f, floorf(15.0f * s), 101, 194, 31, 200, 245, 160);
		fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERONLINE", pad + floorf(66.0f * s), fy + floorf(17.0f * s), fs_sc_px(18.0f, s), 36, 48, 38, 255, inner_w - 78.0f * s);
	}

	/* Bottom Cap Prompts */
	{
		float by1 = h - bot_h + floorf(20.0f * s);
		float by2 = h - bot_h + floorf(42.0f * s);
		float c1 = pad + floorf(8.0f * s), c2 = pad + inner_w * 0.52f, dr = floorf(8.5f * s);
		fs_art_draw_xbox_dot(&app->art, c1, by1, dr, "Y", 234, 179, 8);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "Hub Home", c1 + 16.0f * s, by1 - 7.0f * s, fs_sc_px(10.5f, s), 244, 248, 244, 255, 100.0f * s);
		fs_art_draw_xbox_dot(&app->art, c1, by2, dr, "X", 59, 130, 246);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "Profile", c1 + 16.0f * s, by2 - 7.0f * s, fs_sc_px(10.5f, s), 244, 248, 244, 255, 100.0f * s);
		fs_art_draw_xbox_dot(&app->art, c2, by1, dr, "B", 239, 68, 68);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "Back", c2 + 16.0f * s, by1 - 7.0f * s, fs_sc_px(10.5f, s), 244, 248, 244, 255, 80.0f * s);
		fs_art_draw_xbox_dot(&app->art, c2, by2, dr, "A", 34, 197, 94);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "Select", c2 + 16.0f * s, by2 - 7.0f * s, fs_sc_px(10.5f, s), 244, 248, 244, 255, 80.0f * s);
	}
}

int handle_hub_quick_guide_click(struct fs_app *app, float w, float h, float s, float mx, float my)
{
	float gw = floorf(420.0f * s);
	float pad = floorf(20.0f * s);
	float spine_w = floorf(34.0f * s);
	float inner_w;
	float cap_h = floorf(56.0f * s);
	float card_y = cap_h + floorf(18.0f * s);
	float card_h = floorf(76.0f * s);
	float row_y0 = card_y + card_h + floorf(18.0f * s);
	float row_h = floorf(42.0f * s);
	float row_gap = floorf(4.0f * s);
	int i;

	if (gw > w * 0.44f) gw = floorf(w * 0.44f);
	inner_w = gw - spine_w - pad * 2.0f;

	if (mx > gw)
	{
		app->hub_guide_open = 0;
		fs_audio_play(&app->audio, FS_SFX_BACK);
		return 1;
	}
	if (fs_pt_in(mx, my, pad, card_y, inner_w, card_h))
	{
		app->hub_guide_open = 0;
		fs_switch_hub_panel(app, FS_PANEL_SPARTAN);
		return 1;
	}
	for (i = 0; i < 5; i++)
	{
		float ry = row_y0 + (float)i * (row_h + row_gap);
		if (fs_pt_in(mx, my, pad, ry, inner_w, row_h))
		{
			app->hub_guide_open = 0;
			if (i == 0) { app->screen = FS_SCREEN_WELCOME; SDL_StartTextInput(app->window); }
			else if (i == 1) { fs_switch_hub_panel(app, FS_PANEL_FIRETEAM); }
			else if (i == 2) { fs_switch_hub_panel(app, FS_PANEL_SPARTAN); app->live_ui.active_tab = FS_LIVE_TAB_FRIENDS; }
			else if (i == 3) { app->screen = FS_SCREEN_MAIN; fs_toggle_drawer(app, 1); }
			else if (i == 4) { app->screen = FS_SCREEN_MAIN; fs_toggle_drawer(app, 2); }
			fs_audio_play(&app->audio, FS_SFX_BLADE);
			return 1;
		}
	}
	return 1;
}

static char *cg_active_buf(struct fs_app *app, size_t *out_cap)
{
	switch (app->cg_focus)
	{
	case 1: *out_cap = sizeof(app->cg_draft.name); return app->cg_draft.name;
	case 2: *out_cap = sizeof(app->cg_draft.description); return app->cg_draft.description;
	case 3: *out_cap = sizeof(app->cg_draft.exe_path); return app->cg_draft.exe_path;
	case 4: *out_cap = sizeof(app->cg_draft.launch_args); return app->cg_draft.launch_args;
	case 5: *out_cap = sizeof(app->cg_draft.solid_color); return app->cg_draft.solid_color;
	default: *out_cap = 0; return NULL;
	}
}

void cg_handle_text_input(struct fs_app *app, const char *text)
{
	size_t cap = 0, len;
	char *dst;
	if (!app || !app->cg_modal_open || !text) return;
	dst = cg_active_buf(app, &cap);
	if (!dst || cap == 0) return;
	len = strlen(dst);
	while (*text && len + 1 < cap)
	{
		unsigned char c = (unsigned char)*text++;
		if (c >= 32 && c < 127) dst[len++] = (char)c;
	}
	dst[len] = '\0';
}

void cg_handle_backspace(struct fs_app *app)
{
	size_t cap = 0, len;
	char *dst;
	if (!app || !app->cg_modal_open) return;
	dst = cg_active_buf(app, &cap);
	if (!dst) return;
	len = strlen(dst);
	if (len > 0) dst[len - 1] = '\0';
}

int handle_cg_modal_click(struct fs_app *app, float w, float h, float s, float mx, float my)
{
	float mw = floorf(740.0f * s), mh = floorf(510.0f * s);
	float mx0 = floorf((w - mw) * 0.5f), my0 = floorf((h - mh) * 0.5f);
	float pad = floorf(20.0f * s), fx = mx0 + pad, fw = mw - pad * 2.0f;
	static const char *const k_solid_swatches[8] = { "#1C3B5E", "#14532D", "#4C1D95", "#7C2D12", "#831843", "#1E293B", "#0F766E", "#713F12" };
	int i;

	if (!fs_pt_in(mx, my, mx0, my0, mw, mh) ||
		fs_pt_in(mx, my, mx0 + mw - pad - 108.0f * s, my0 + 14.0f * s, 108.0f * s, 28.0f * s))
	{
		app->cg_modal_open = 0;
		app->cg_focus = 0;
		SDL_StopTextInput(app->window);
		return 1;
	}

	for (i = 0; i < 4; i++)
	{
		float ry = my0 + 56.0f * s + (float)i * floorf(36.0f * s);
		float bw_b = (i == 2) ? floorf(108.0f * s) : 0.0f;
		float box_w = fw - floorf(164.0f * s) - (bw_b > 0.0f ? (bw_b + 8.0f * s) : 0.0f);
		if (fs_pt_in(mx, my, fx + floorf(164.0f * s), ry, box_w, floorf(28.0f * s)))
		{
			app->cg_focus = i + 1;
			return 1;
		}
		if (i == 2 && fs_pt_in(mx, my, fx + floorf(164.0f * s) + box_w + 8.0f * s, ry, bw_b, floorf(28.0f * s)))
		{
			char picked[600];
			if (fs_pick_file_dialog("Executables (*.exe)\0*.exe\0All Files (*.*)\0*.*\0", "Select Game or Tool Executable (.exe)", picked, sizeof(picked)))
			{
				snprintf(app->cg_draft.exe_path, sizeof(app->cg_draft.exe_path), "%s", picked);
				if (!app->cg_draft.name[0])
				{
					const char *fn = strrchr(picked, '\\');
					fn = fn ? (fn + 1) : picked;
					snprintf(app->cg_draft.name, sizeof(app->cg_draft.name), "%s", fn);
					{
						char *dot = strrchr(app->cg_draft.name, '.');
						if (dot) *dot = '\0';
					}
				}
			}
			return 1;
		}
	}

	{
		float ay = my0 + 206.0f * s;
		for (i = 0; i < 3; i++)
		{
			float px = fx + floorf(164.0f * s) + (float)i * floorf(142.0f * s);
			if (fs_pt_in(mx, my, px, ay, floorf(134.0f * s), floorf(28.0f * s)))
			{
				app->cg_draft.artwork_mode = i;
				return 1;
			}
		}

		if (app->cg_draft.artwork_mode == FS_CUSTOM_ART_PRESET)
		{
			float ty = ay + 40.0f * s, tw = floorf(88.0f * s), th = floorf(52.0f * s), tgap = floorf(8.0f * s);
			for (i = 0; i < FS_CUSTOM_PRESET_COUNT; i++)
			{
				if (fs_pt_in(mx, my, fx + (float)i * (tw + tgap), ty, tw, th + 18.0f * s))
				{
					app->cg_draft.preset_id = i;
					return 1;
				}
			}
			if (fs_pt_in(mx, my, fx + 6.0f * (tw + tgap), ty + 10.0f * s, floorf(100.0f * s), floorf(30.0f * s)))
			{
#ifdef _WIN32
				app->cg_draft.preset_id = (int)((GetTickCount() ^ (unsigned long)rand()) % FS_CUSTOM_PRESET_COUNT);
#else
				app->cg_draft.preset_id = (app->cg_draft.preset_id + 1) % FS_CUSTOM_PRESET_COUNT;
#endif
				return 1;
			}
		}
		else if (app->cg_draft.artwork_mode == FS_CUSTOM_ART_IMAGE)
		{
			float iy = ay + 44.0f * s;
			if (fs_pt_in(mx, my, fx + fw - 130.0f * s, iy, 130.0f * s, 32.0f * s))
			{
				char picked[600];
				if (fs_pick_file_dialog("Images (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0All Files (*.*)\0*.*\0",
					"Select Custom Card Image", picked, sizeof(picked)))
				{
					snprintf(app->cg_draft.artwork_path, sizeof(app->cg_draft.artwork_path), "%s", picked);
				}
				return 1;
			}
		}
		else
		{
			float sy = ay + 44.0f * s;
			if (fs_pt_in(mx, my, fx + 58.0f * s, sy, 130.0f * s, 32.0f * s))
			{
				app->cg_focus = 5;
				return 1;
			}
			for (i = 0; i < 8; i++)
			{
				if (fs_pt_in(mx, my, fx + 204.0f * s + (float)i * 42.0f * s, sy, 34.0f * s, 32.0f * s))
				{
					snprintf(app->cg_draft.solid_color, sizeof(app->cg_draft.solid_color), "%s", k_solid_swatches[i]);
					return 1;
				}
			}
		}
	}

	if (fs_pt_in(mx, my, fx, my0 + mh - 52.0f * s, 200.0f * s, 36.0f * s))
	{
		if (!app->cg_draft.name[0] || !app->cg_draft.exe_path[0])
		{
			fs_show_toast(app, "Enter a Name and select an .EXE path first.");
			return 1;
		}
		{
			int saved_idx = fs_custom_games_add_or_update(&app->custom_games, app->cg_edit_idx, &app->cg_draft);
			if (saved_idx >= 0)
			{
				fs_custom_games_save(&app->custom_games);
				app->selected_list_idx = app->vis_count + saved_idx;
				fs_show_toast(app, app->cg_edit_idx >= 0 ? "Updated custom shortcut." : "Added custom .EXE shortcut.");
			}
		}
		app->cg_modal_open = 0;
		app->cg_focus = 0;
		SDL_StopTextInput(app->window);
		return 1;
	}
	app->cg_focus = 0;
	return 1;
}

/* ---------------- First-Party Bug Report Modal ---------------- */

struct bug_submit_ctx
{
	struct fs_app *app;
	char product[32];
	char category[32];
	char severity[24];
	char title[128];
	char desc[1024];
	char repro[512];
	char client_version[64];
	char platform_json[384];
	char log_excerpt[4096];
};

#ifdef _WIN32
static DWORD WINAPI bug_submit_thread_proc(LPVOID param)
{
	struct bug_submit_ctx *ctx = (struct bug_submit_ctx *)param;
	char msg[200] = "";
	int ok;
	if (!ctx || !ctx->app)
	{
		free(ctx);
		return 0;
	}
	ok = fs_faberlive_submit_bug_report(
		&ctx->app->live,
		ctx->product, ctx->category, ctx->severity,
		ctx->title, ctx->desc, ctx->repro,
		ctx->client_version, ctx->platform_json, ctx->log_excerpt,
		msg, sizeof(msg));
	snprintf(ctx->app->bug_report.result_msg, sizeof(ctx->app->bug_report.result_msg), "%s", msg);
	ctx->app->bug_report.submit_ok = ok;
	ctx->app->bug_report.submit_done = 1;
	InterlockedExchange(&ctx->app->bug_report.submitting, 0);
	free(ctx);
	return 0;
}
#endif

static void bug_report_start_submit(struct fs_app *app)
{
	struct fs_bug_report_state *br = &app->bug_report;
	if (br->submitting) return;
	if (strlen(br->title) < 4 || strlen(br->desc) < 8)
	{
		fs_show_toast(app, "Enter a short title (4+ chars) and description (8+ chars).");
		return;
	}
#ifdef _WIN32
	{
		struct bug_submit_ctx *ctx = (struct bug_submit_ctx *)calloc(1, sizeof(*ctx));
		HANDLE th;
		if (!ctx) { fs_show_toast(app, "Out of memory."); return; }
		ctx->app = app;
		snprintf(ctx->product, sizeof(ctx->product), "%s", fs_bug_product_slug(br->product_idx));
		snprintf(ctx->category, sizeof(ctx->category), "%s", fs_bug_category_slug(br->category_idx));
		snprintf(ctx->severity, sizeof(ctx->severity), "%s", fs_bug_severity_slug(br->severity_idx));
		snprintf(ctx->title, sizeof(ctx->title), "%s", br->title);
		snprintf(ctx->desc, sizeof(ctx->desc), "%s", br->desc);
		snprintf(ctx->repro, sizeof(ctx->repro), "%s", br->repro);
		snprintf(ctx->client_version, sizeof(ctx->client_version), "%s", br->client_version);
		snprintf(ctx->platform_json, sizeof(ctx->platform_json), "%s", br->platform_json);
		if (br->attach_diag)
			snprintf(ctx->log_excerpt, sizeof(ctx->log_excerpt), "%s", br->log_excerpt);
		br->submit_done = 0;
		br->submit_ok = 0;
		br->result_msg[0] = '\0';
		InterlockedExchange(&br->submitting, 1);
		th = CreateThread(NULL, 0, bug_submit_thread_proc, ctx, 0, NULL);
		if (th) CloseHandle(th);
		else
		{
			InterlockedExchange(&br->submitting, 0);
			free(ctx);
			fs_show_toast(app, "Could not start bug submission thread.");
		}
	}
#else
	fs_show_toast(app, "Bug submission requires Windows.");
#endif
}

void render_bug_report_modal(struct fs_app *app, float x, float y, float w, float h, float s)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	struct fs_bug_report_state *br = &app->bug_report;
	float pad = floorf(20.0f * s);
	float fx = x + pad, fw = w - pad * 2.0f;
	float cy;
	int i;

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 250, 245, 166, 35, 225, 1);
	fs_art_draw_ce_brackets(&app->art, x + 6.0f * s, y + 6.0f * s, w - 12.0f * s, h - 12.0f * s, 18.0f * s, 2.0f * s, T->sec_r, T->sec_g, T->sec_b, 190);
	fs_art_draw_text(&app->art, FS_FONT_HALO, "REPORT A BUG  //  FIRST-PARTY ONLY",
		fx, y + 12.0f * s, fs_sc_px(19.0f, s), 245, 184, 61, 255, fw - 260.0f * s);
	fs_art_pill_button(&app->art, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s, "CLOSE [ESC]",
		fs_pt_in(app->mx, app->my, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s), 0, 239, 68, 68, fs_sc_px(10.5f, s));

	cy = y + 52.0f * s;

	if (br->third_party_notice)
	{
		float bh = floorf(192.0f * s);
		char head[128], msg[256];
		fs_art_draw_glass_panel(&app->art, fx, cy, fw, bh, 12.0f * s, 44, 24, 10, 242, 245, 166, 35, 230, 1);
		snprintf(head, sizeof(head), "%s IS NOT MAINTAINED BY FABERSUITE", br->third_party_name[0] ? br->third_party_name : "THIS CLIENT");
		fs_art_draw_text(&app->art, FS_FONT_HALO, head, fx + 20.0f * s, cy + 20.0f * s, fs_sc_px(17.0f, s), 245, 184, 61, 255, fw - 40.0f * s);
		snprintf(msg, sizeof(msg),
			"We only accept bug reports for first-party FaberSuite apps (FaberOnline, halostats.cc, FaberCE, OpenForge, Xbox, SPV3.4, Stubbs, FaberH2/H3/ODST/HR). Please report %s issues upstream.",
			br->third_party_name[0] ? br->third_party_name : "third-party client");
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, msg, fx + 20.0f * s, cy + 54.0f * s, fs_sc_px(11.5f, s), 245, 235, 215, 255, fw - 40.0f * s);
		if (br->third_party_url[0])
		{
			fs_art_draw_text(&app->art, FS_FONT_BOLD, br->third_party_url, fx + 20.0f * s, cy + 88.0f * s, fs_sc_px(11.5f, s), 56, 189, 248, 255, fw - 40.0f * s);
			fs_art_button(&app->art, fx + 20.0f * s, cy + 124.0f * s, 244.0f * s, 38.0f * s, "OPEN UPSTREAM ISSUES",
				fs_pt_in(app->mx, app->my, fx + 20.0f * s, cy + 124.0f * s, 244.0f * s, 38.0f * s), 1, 245, 166, 35, fs_sc_px(11.0f, s));
		}
		fs_art_pill_button(&app->art, fx + 278.0f * s, cy + 124.0f * s, 310.0f * s, 38.0f * s,
			"REPORT FABERONLINE HUB BUG INSTEAD",
			fs_pt_in(app->mx, app->my, fx + 278.0f * s, cy + 124.0f * s, 310.0f * s, 38.0f * s),
			0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.5f, s));
		return;
	}

	/* Product selector row (2 compact rows or single wrapping grid) */
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "PRODUCT:", fx, cy + 4.0f * s, fs_sc_px(10.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 86.0f * s);
	{
		float px = fx + 88.0f * s, py = cy, pw_step = floorf((fw - 88.0f * s - 5.0f * 6.0f * s) / 6.0f);
		for (i = 0; i < FS_BUG_PROD_COUNT; i++)
		{
			int col = i % 6, row = i / 6;
			float bx = px + (float)col * (pw_step + 6.0f * s);
			float by = py + (float)row * floorf(28.0f * s);
			fs_art_pill_button(&app->art, bx, by, pw_step, floorf(24.0f * s), fs_bug_product_label(i),
				fs_pt_in(app->mx, app->my, bx, by, pw_step, floorf(24.0f * s)),
				br->product_idx == i, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(9.2f, s));
		}
		cy += floorf(62.0f * s);
	}

	/* Category & Severity row */
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "CATEGORY:", fx, cy + 4.0f * s, fs_sc_px(10.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 86.0f * s);
	{
		float cx0 = fx + 88.0f * s;
		float cw = floorf((fw - 88.0f * s - 8.0f * 4.0f * s) / 9.0f);
		for (i = 0; i < FS_BUG_CAT_COUNT; i++)
		{
			float bx = cx0 + (float)i * (cw + 4.0f * s);
			fs_art_pill_button(&app->art, bx, cy, cw, floorf(24.0f * s), fs_bug_category_label(i),
				fs_pt_in(app->mx, app->my, bx, cy, cw, floorf(24.0f * s)),
				br->category_idx == i, 56, 189, 248, fs_sc_px(8.8f, s));
		}
		cy += floorf(30.0f * s);
	}
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "SEVERITY:", fx, cy + 4.0f * s, fs_sc_px(10.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 86.0f * s);
	{
		float sx0 = fx + 88.0f * s;
		static const unsigned char k_sc[4][3] = { { 148, 163, 184 }, { 52, 211, 153 }, { 245, 166, 35 }, { 239, 68, 68 } };
		for (i = 0; i < FS_BUG_SEV_COUNT; i++)
		{
			float bx = sx0 + (float)i * floorf(96.0f * s);
			fs_art_pill_button(&app->art, bx, cy, floorf(90.0f * s), floorf(24.0f * s), fs_bug_severity_label(i),
				fs_pt_in(app->mx, app->my, bx, cy, floorf(90.0f * s), floorf(24.0f * s)),
				br->severity_idx == i, k_sc[i][0], k_sc[i][1], k_sc[i][2], fs_sc_px(9.5f, s));
		}
		cy += floorf(34.0f * s);
	}

	/* Title, Description, Repro fields */
	{
		const char *flbls[3] = { "TITLE:", "DESCRIPTION:", "REPRO STEPS:" };
		const char *fvals[3] = { br->title, br->desc, br->repro };
		const float fhs[3] = { 28.0f, 58.0f, 44.0f };
		for (i = 0; i < 3; i++)
		{
			float fh = floorf(fhs[i] * s);
			int foc = (br->focus_field == i + 1);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, flbls[i], fx, cy + 6.0f * s, fs_sc_px(10.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 86.0f * s);
			fs_art_draw_glass_panel(&app->art, fx + 88.0f * s, cy, fw - 88.0f * s, fh, 6.0f * s,
				T->panel_r, T->panel_g, T->panel_b, 240, foc ? 52 : T->border_r, foc ? 211 : T->border_g, foc ? 153 : T->border_b, foc ? 245 : 180, foc);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, fvals[i][0] ? fvals[i] : "(click to type...)",
				fx + 96.0f * s, cy + 6.0f * s, fs_sc_px(11.0f, s),
				fvals[i][0] ? T->txt_r : T->mut_r, fvals[i][0] ? T->txt_g : T->mut_g, fvals[i][0] ? T->txt_b : T->mut_b, 255, fw - 106.0f * s);
			cy += fh + floorf(8.0f * s);
		}
	}

	/* Redacted diagnostics toggle & preview */
	{
		float dbtn_w = floorf(320.0f * s);
		fs_art_pill_button(&app->art, fx, cy, dbtn_w, floorf(26.0f * s),
			br->attach_diag ? "[x] ATTACH REDACTED DIAGNOSTICS & 4KB LOG" : "[ ] ATTACH DIAGNOSTICS (OPT-OUT)",
			fs_pt_in(app->mx, app->my, fx, cy, dbtn_w, floorf(26.0f * s)),
			br->attach_diag, 52, 211, 153, fs_sc_px(9.3f, s));
		fs_art_pill_button(&app->art, fx + dbtn_w + 8.0f * s, cy, floorf(138.0f * s), floorf(26.0f * s),
			"COPY DIAGNOSTICS",
			fs_pt_in(app->mx, app->my, fx + dbtn_w + 8.0f * s, cy, floorf(138.0f * s), floorf(26.0f * s)),
			0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(9.2f, s));
		cy += floorf(32.0f * s);
		if (br->attach_diag && cy + floorf(60.0f * s) < y + h - floorf(58.0f * s))
		{
			float ph = (y + h - floorf(58.0f * s)) - cy;
			if (ph > floorf(92.0f * s)) ph = floorf(92.0f * s);
			fs_art_draw_glass_panel(&app->art, fx, cy, fw, ph, 6.0f * s, 8, 14, 22, 232, T->border_r, T->border_g, T->border_b, 150, 0);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, br->diag_summary,
				fx + 10.0f * s, cy + 6.0f * s, fs_sc_px(9.5f, s), 160, 220, 200, 255, fw - 20.0f * s);
		}
	}

	/* Footer submit bar */
	{
		float by = y + h - floorf(48.0f * s);
		fs_art_button(&app->art, fx, by, floorf(220.0f * s), floorf(36.0f * s),
			br->submitting ? "SUBMITTING..." : "SUBMIT BUG REPORT",
			fs_pt_in(app->mx, app->my, fx, by, floorf(220.0f * s), floorf(36.0f * s)),
			!br->submitting, br->submitting ? 120 : 34, br->submitting ? 120 : 197, br->submitting ? 120 : 94, fs_sc_px(11.5f, s));
		if (br->result_msg[0])
		{
			fs_art_draw_text(&app->art, FS_FONT_BOLD, br->result_msg,
				fx + floorf(236.0f * s), by + floorf(10.0f * s), fs_sc_px(11.0f, s),
				br->submit_ok ? 52 : 239, br->submit_ok ? 211 : 68, br->submit_ok ? 153 : 68, 255, fw - 240.0f * s);
		}
		else
		{
			fs_art_draw_text(&app->art, FS_FONT_REGULAR,
				"Tokens & Windows usernames auto-redacted. Signed clients / halostats.cc accounts only.",
				fx + floorf(236.0f * s), by + floorf(11.0f * s), fs_sc_px(9.8f, s), T->mut_r, T->mut_g, T->mut_b, 240, fw - 240.0f * s);
		}
	}
}

int handle_bug_report_modal_click(struct fs_app *app, float x, float y, float w, float h, float s, float mx, float my)
{
	struct fs_bug_report_state *br = &app->bug_report;
	float pad = floorf(20.0f * s);
	float fx = x + pad, fw = w - pad * 2.0f;
	float cy;
	int i;

	if (!fs_pt_in(mx, my, x, y, w, h) || fs_pt_in(mx, my, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s))
	{
		app->screen = FS_SCREEN_MAIN;
		br->focus_field = 0;
		SDL_StopTextInput(app->window);
		return 1;
	}

	cy = y + 52.0f * s;
	if (br->third_party_notice)
	{
		if (br->third_party_url[0] && _strnicmp(br->third_party_url, "https://", 8) == 0 &&
			fs_pt_in(mx, my, fx + 20.0f * s, cy + 124.0f * s, 244.0f * s, 38.0f * s))
		{
#ifdef _WIN32
			ShellExecuteA(NULL, "open", br->third_party_url, NULL, NULL, SW_SHOWNORMAL);
#endif
			fs_show_toast(app, "Opened upstream GitHub Issues.");
			return 1;
		}
		if (fs_pt_in(mx, my, fx + 278.0f * s, cy + 124.0f * s, 310.0f * s, 38.0f * s))
		{
			br->third_party_notice = 0;
			br->product_idx = FS_BUG_PROD_FABERONLINE;
			br->focus_field = 1;
			fs_bug_report_collect_diagnostics(br, app->suite_root, app->rt, "SDL3", app->cfg.hub_theme);
			SDL_StartTextInput(app->window);
			return 1;
		}
		return 1;
	}

	/* Product buttons */
	{
		float px = fx + 88.0f * s, py = cy, pw_step = floorf((fw - 88.0f * s - 5.0f * 6.0f * s) / 6.0f);
		for (i = 0; i < FS_BUG_PROD_COUNT; i++)
		{
			int col = i % 6, row = i / 6;
			float bx = px + (float)col * (pw_step + 6.0f * s);
			float by = py + (float)row * floorf(28.0f * s);
			if (fs_pt_in(mx, my, bx, by, pw_step, floorf(24.0f * s)))
			{
				br->product_idx = i;
				fs_bug_report_collect_diagnostics(br, app->suite_root, app->rt, "SDL3", app->cfg.hub_theme);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				return 1;
			}
		}
		cy += floorf(62.0f * s);
	}

	/* Category buttons */
	{
		float cx0 = fx + 88.0f * s;
		float cw = floorf((fw - 88.0f * s - 8.0f * 4.0f * s) / 9.0f);
		for (i = 0; i < FS_BUG_CAT_COUNT; i++)
		{
			float bx = cx0 + (float)i * (cw + 4.0f * s);
			if (fs_pt_in(mx, my, bx, cy, cw, floorf(24.0f * s)))
			{
				br->category_idx = i;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				return 1;
			}
		}
		cy += floorf(30.0f * s);
	}

	/* Severity buttons */
	{
		float sx0 = fx + 88.0f * s;
		for (i = 0; i < FS_BUG_SEV_COUNT; i++)
		{
			float bx = sx0 + (float)i * floorf(96.0f * s);
			if (fs_pt_in(mx, my, bx, cy, floorf(90.0f * s), floorf(24.0f * s)))
			{
				br->severity_idx = i;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				return 1;
			}
		}
		cy += floorf(34.0f * s);
	}

	/* Input fields */
	{
		const float fhs[3] = { 28.0f, 58.0f, 44.0f };
		for (i = 0; i < 3; i++)
		{
			float fh = floorf(fhs[i] * s);
			if (fs_pt_in(mx, my, fx + 88.0f * s, cy, fw - 88.0f * s, fh))
			{
				br->focus_field = i + 1;
				SDL_StartTextInput(app->window);
				return 1;
			}
			cy += fh + floorf(8.0f * s);
		}
	}

	/* Diagnostics toggle / Copy */
	{
		float dbtn_w = floorf(320.0f * s);
		if (fs_pt_in(mx, my, fx, cy, dbtn_w, floorf(26.0f * s)))
		{
			br->attach_diag ^= 1;
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			return 1;
		}
		if (fs_pt_in(mx, my, fx + dbtn_w + 8.0f * s, cy, floorf(138.0f * s), floorf(26.0f * s)))
		{
			char clip[6144];
			fs_bug_report_format_clipboard(br, clip, sizeof(clip));
			SDL_SetClipboardText(clip);
			fs_show_toast(app, "Copied redacted diagnostics to clipboard.");
			return 1;
		}
	}

	/* Submit button */
	if (fs_pt_in(mx, my, fx, y + h - floorf(48.0f * s), floorf(220.0f * s), floorf(36.0f * s)))
	{
		bug_report_start_submit(app);
		return 1;
	}

	br->focus_field = 0;
	return 1;
}
