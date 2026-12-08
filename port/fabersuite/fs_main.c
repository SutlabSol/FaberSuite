#include "fs_version.h"
#include "fs_config.h"
#include "fs_editions.h"
#include "fs_credits.h"
#include "fs_credits_generated.h"
#include "fs_faberlive.h"
#include "fs_art.h"
#include "fs_setup.h"
#include "fs_updater.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

enum fs_active_screen
{
	FS_SCREEN_MAIN = 0,
	FS_SCREEN_SETUP = 1,
	FS_SCREEN_CREDITS = 2
};

struct fs_app
{
	SDL_Window *window;
	SDL_Renderer *renderer;
	int win_w;
	int win_h;
	float mx;
	float my;

	char suite_root[600];
	char toml_path[600];
	struct fs_config cfg;
	struct fs_edition_runtime rt[FS_EDITION_COUNT];

	int vis_indices[FS_EDITION_COUNT];
	int vis_count;
	int selected_vis;
	int vert_scroll;

	int screen;
	int social_open;
	char chat_input[180];
	int chat_cursor;

	struct fs_faberlive_state live;
	struct fs_art_ctx art;
	struct fs_setup_state setup;
	struct fs_credits_state credits;

	char toast[192];
	unsigned long toast_until_ms;
};

static int pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static void show_toast(struct fs_app *app, const char *msg)
{
	snprintf(app->toast, sizeof(app->toast), "%s", msg ? msg : "");
#ifdef _WIN32
	app->toast_until_ms = GetTickCount() + 5000UL;
#else
	app->toast_until_ms = 5000UL;
#endif
}

static void resolve_suite_root(char *out, size_t cap)
{
#ifdef _WIN32
	char exe[600], dir[600];
	char *slash;
	DWORD len = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe) - 1);
	exe[len < sizeof(exe) ? len : sizeof(exe) - 1] = '\0';
	snprintf(dir, sizeof(dir), "%s", exe);
	slash = strrchr(dir, '\\');
	if (slash) *slash = '\0';

	/* If Suite\ subfolder sits next to exe, exe_dir IS the suite root (portable release layout). */
	{
		char probe[600];
		snprintf(probe, sizeof(probe), "%s\\Suite", dir);
		if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
		{
			snprintf(out, cap, "%s", dir);
			return;
		}
		snprintf(probe, sizeof(probe), "%s\\..\\..\\port\\fabersuite", dir);
		if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
		{
			snprintf(out, cap, "%s", dir);
			return;
		}
	}
	snprintf(out, cap, "%s", dir);
#else
	snprintf(out, cap, ".");
#endif
}

static void rebuild_visible_list(struct fs_app *app)
{
	int i;
	app->vis_count = 0;
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (fs_edition_is_visible(i, &app->cfg))
			app->vis_indices[app->vis_count++] = i;
	}
	if (app->vis_count == 0)
	{
		app->vis_indices[0] = FS_ED_XBOX;
		app->vis_indices[1] = FS_ED_FABERCE;
		app->vis_count = 2;
	}
	if (app->selected_vis >= app->vis_count)
		app->selected_vis = app->vis_count - 1;
	if (app->selected_vis < 0)
		app->selected_vis = 0;
}

static void supervisor_idle_tick(const char *active_game, const char *detail, int is_external, void *user)
{
	struct fs_app *app = (struct fs_app *)user;
	SDL_Event ev;
	while (SDL_PollEvent(&ev))
	{
	}
	fs_faberlive_set_presence(&app->live, active_game, detail, is_external);
	fs_faberlive_tick(&app->live);
}

static void launch_edition_index(struct fs_app *app, int vis_pos)
{
	int ed_idx;
	const struct fs_edition_desc *ed;
	char err[256] = "";
	int ok;

	if (vis_pos < 0 || vis_pos >= app->vis_count) return;
	ed_idx = app->vis_indices[vis_pos];
	ed = fs_editions_get(ed_idx);
	if (!ed) return;

	if (!app->rt[ed_idx].installed && !app->rt[ed_idx].exe_present)
	{
		show_toast(app, "Edition not installed yet - opening Content Setup.");
		app->screen = FS_SCREEN_SETUP;
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}
	if (!app->rt[ed_idx].data_ready)
	{
		show_toast(app, "Missing maps\\ui.map - use IMPORT MAPS FOLDER or IMPORT XBOX .ISO in Content Setup.");
		app->screen = FS_SCREEN_SETUP;
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}

	fs_faberlive_set_presence(&app->live, ed->slug, ed->title, ed->is_external);
	SDL_MinimizeWindow(app->window);
	ok = fs_launch_and_supervise(ed_idx, app->suite_root, &app->cfg, supervisor_idle_tick, app, err, sizeof(err));
	SDL_RestoreWindow(app->window);
	SDL_RaiseWindow(app->window);

	fs_faberlive_set_presence(&app->live, "fabersuite", "In FaberSuite Hub", 0);
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	rebuild_visible_list(app);
	if (!ok && err[0])
		show_toast(app, err);
	else
		show_toast(app, "Returned cleanly to FaberSuite Hub.");
}

static float clampf_val(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static float compute_ui_scale(float w, float h)
{
	float sx = w / 1280.0f;
	float sy = h / 720.0f;
	return clampf_val(sx < sy ? sx : sy, 0.85f, 1.85f);
}

static int sc_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 9 ? 9 : v;
}

struct fs_chrome_metrics
{
	float s;
	float top_h;
	float bot_h;
	float social_w;
	float body_w;
	float body_h;
	float sw_x, sw_y, sw_w, sw_h, sw_btn_w, sw_btn_h;
	SDL_FRect btn_live, btn_guide, btn_setup, btn_credits;
	SDL_FRect setup_modal, credits_modal, social_drawer;
};

static void compute_chrome_metrics(float w, float h, int social_open, struct fs_chrome_metrics *M)
{
	float s = compute_ui_scale(w, h);
	float btn_y, btn_h, gap;
	float total_right_w, cur_x;

	M->s = s;
	M->top_h = floorf(68.0f * s);
	M->bot_h = floorf(36.0f * s);
	M->social_w = floorf(392.0f * s);
	if (M->social_w > w * 0.34f) M->social_w = floorf(w * 0.34f);
	M->body_w = social_open ? (w - M->social_w) : w;
	M->body_h = h - M->top_h - M->bot_h;

	/* Center segmented layout switcher */
	M->sw_btn_w = floorf(104.0f * s);
	M->sw_btn_h = floorf(32.0f * s);
	gap = floorf(4.0f * s);
	M->sw_w = M->sw_btn_w * 3.0f + gap * 2.0f + floorf(12.0f * s);
	M->sw_h = M->sw_btn_h + floorf(10.0f * s);
	M->sw_x = floorf(w * 0.5f - M->sw_w * 0.5f);
	/* Keep center switcher clear of wordmark on narrower windows */
	if (M->sw_x < floorf(300.0f * s)) M->sw_x = floorf(300.0f * s);
	M->sw_y = floorf((M->top_h - M->sw_h) * 0.5f);

	/* Right top bar action pills */
	btn_h = floorf(34.0f * s);
	btn_y = floorf((M->top_h - btn_h) * 0.5f);
	M->btn_live.w = floorf(112.0f * s);    M->btn_live.h = btn_h;
	M->btn_guide.w = floorf(94.0f * s);    M->btn_guide.h = btn_h;
	M->btn_setup.w = floorf(130.0f * s);   M->btn_setup.h = btn_h;
	M->btn_credits.w = floorf(94.0f * s);  M->btn_credits.h = btn_h;
	{
		float pgap = floorf(8.0f * s);
		total_right_w = M->btn_live.w + M->btn_guide.w + M->btn_setup.w + M->btn_credits.w + pgap * 3.0f;
		cur_x = w - floorf(20.0f * s) - total_right_w;
		if (cur_x < M->sw_x + M->sw_w + floorf(12.0f * s))
		{
			float avail = w - floorf(20.0f * s) - (M->sw_x + M->sw_w + floorf(12.0f * s));
			float shrink = avail > 200.0f ? (avail / total_right_w) : 0.7f;
			M->btn_live.w = floorf(M->btn_live.w * shrink);
			M->btn_guide.w = floorf(M->btn_guide.w * shrink);
			M->btn_setup.w = floorf(M->btn_setup.w * shrink);
			M->btn_credits.w = floorf(M->btn_credits.w * shrink);
			pgap = floorf(pgap * shrink);
			total_right_w = M->btn_live.w + M->btn_guide.w + M->btn_setup.w + M->btn_credits.w + pgap * 3.0f;
			cur_x = w - floorf(14.0f * s) - total_right_w;
		}
		M->btn_live.x = cur_x; M->btn_live.y = btn_y; cur_x += M->btn_live.w + pgap;
		M->btn_guide.x = cur_x; M->btn_guide.y = btn_y; cur_x += M->btn_guide.w + pgap;
		M->btn_setup.x = cur_x; M->btn_setup.y = btn_y; cur_x += M->btn_setup.w + pgap;
		M->btn_credits.x = cur_x; M->btn_credits.y = btn_y;
	}

	{
		float mx = floorf(56.0f * s);
		float my = floorf(16.0f * s);
		M->setup_modal.x = mx;
		M->setup_modal.y = M->top_h + my;
		M->setup_modal.w = w - mx * 2.0f;
		M->setup_modal.h = M->body_h - my * 2.0f;

		M->credits_modal.x = floorf(72.0f * s);
		M->credits_modal.y = M->top_h + floorf(18.0f * s);
		M->credits_modal.w = w - floorf(144.0f * s);
		M->credits_modal.h = M->body_h - floorf(36.0f * s);

		M->social_drawer.x = w - M->social_w + floorf(4.0f * s);
		M->social_drawer.y = M->top_h + floorf(8.0f * s);
		M->social_drawer.w = M->social_w - floorf(12.0f * s);
		M->social_drawer.h = M->body_h - floorf(16.0f * s);
	}
}

static void hidden_pill_rect(float ax, float ay, float aw, float ah, float s, SDL_FRect *out)
{
	float max_pw = 540.0f * s;
	float pw = (aw - 32.0f * s) < max_pw ? (aw - 32.0f * s) : max_pw;
	out->w = pw;
	out->h = 32.0f * s;
	out->x = ax + (aw - pw) * 0.5f;
	out->y = ay + ah - 42.0f * s;
}

static void compute_grid_card_rect(int idx, int count, float area_x, float area_y, float area_w, float area_h, SDL_FRect *out)
{
	int cols = 2, rows = 1;
	float pad_x, pad_y, gap;
	float cw, ch, total_w, total_h, start_x, start_y;
	int col, row;

	if (count <= 2)      { cols = count > 0 ? count : 1; rows = 1; }
	else if (count == 3) { cols = 3; rows = 1; }
	else if (count == 4) { cols = 2; rows = 2; }
	else if (count <= 6) { cols = 3; rows = 2; }
	else                 { cols = 4; rows = 2; }

	pad_x = clampf_val(area_w * 0.026f, 20.0f, 64.0f);
	pad_y = clampf_val(area_h * 0.032f, 16.0f, 44.0f);
	gap = clampf_val(area_w * 0.017f, 16.0f, 34.0f);

	cw = (area_w - pad_x * 2.0f - gap * (float)(cols - 1)) / (float)cols;
	ch = (area_h - pad_y * 2.0f - gap * (float)(rows - 1)) / (float)rows;
	if (cw > ch * 1.92f) cw = ch * 1.92f;
	if (ch > cw * 0.92f) ch = cw * 0.92f;

	total_w = (float)cols * cw + (float)(cols - 1) * gap;
	total_h = (float)rows * ch + (float)(rows - 1) * gap;
	start_x = area_x + (area_w - total_w) * 0.5f;
	start_y = area_y + (area_h - total_h) * 0.5f;

	col = idx % cols;
	row = idx / cols;
	out->x = start_x + (float)col * (cw + gap);
	out->y = start_y + (float)row * (ch + gap);
	out->w = cw;
	out->h = ch;
}

struct fs_carousel_layout
{
	float cw, ch, cx, cy;
	float side_w, side_h, side_y, side_gap;
	float chev_sz, chev_ly, chev_lx, chev_rx;
};

static void compute_carousel_layout(float ax, float ay, float aw, float eff_h, float s, struct fs_carousel_layout *C)
{
	C->ch = eff_h * 0.78f;
	if (C->ch < 240.0f) C->ch = 240.0f;
	C->cw = aw * 0.45f;
	if (C->cw > C->ch * 1.32f) C->cw = C->ch * 1.32f;
	C->cx = ax + (aw - C->cw) * 0.5f;
	C->cy = ay + (eff_h - C->ch) * 0.42f;

	C->side_h = C->ch * 0.70f;
	C->side_w = aw * 0.23f;
	if (C->side_w > C->cw * 0.66f) C->side_w = C->cw * 0.66f;
	C->side_y = ay + (eff_h - C->side_h) * 0.42f;
	C->side_gap = clampf_val(aw * 0.024f, 22.0f, 56.0f);

	C->chev_sz = 44.0f * s;
	C->chev_ly = C->cy + C->ch * 0.5f - C->chev_sz * 0.5f;
	C->chev_lx = ax + 16.0f * s;
	C->chev_rx = ax + aw - C->chev_sz - 16.0f * s;
}

static void render_card_status_pill(struct fs_app *app, int ed_idx, float x, float y, float cs, unsigned char ar, unsigned char ag, unsigned char ab)
{
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	int ready = (r->exe_present && r->data_ready);
	const char *pill = ready ? "READY" : (!r->exe_present ? (ed->is_external ? "UNINSTALLED" : "MISSING EXE") : "SETUP MAPS");
	unsigned char pr = ready ? 16 : 245;
	unsigned char pg = ready ? 185 : 158;
	unsigned char pb = ready ? 129 : 11;
	if (ed->is_external && !r->exe_present) { pr = 148; pg = 163; pb = 184; }
	if (r->update_available) { pill = "UPDATE READY"; pr = ar; pg = ag; pb = ab; }
	fs_art_draw_pill(&app->art, x, y, 108.0f * cs, 22.0f * cs, pill, 10, 15, 25, 228, pr, pg, pb, 215, pr, pg, pb, 1, sc_px(10.0f, cs));
}

static void card_cta_rect(float x, float y, float w, float h, SDL_FRect *out)
{
	float cs = clampf_val(h / 260.0f, 0.88f, 1.65f);
	out->x = x + 14.0f * cs;
	out->h = 34.0f * cs;
	out->y = y + h - 46.0f * cs;
	out->w = w - 28.0f * cs;
}

static void render_edition_card(struct fs_app *app, int vis_pos, float x, float y, float w, float h, int selected, int compact)
{
	int ed_idx = app->vis_indices[vis_pos];
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	unsigned char ar, ag, ab;
	int hov = pt_in(app->mx, app->my, x, y, w, h);
	float cs = clampf_val(h / 260.0f, 0.88f, 1.65f);
	int has_cta = (h >= 190.0f);
	float title_y = has_cta ? (y + h - (compact ? 94.0f : 102.0f) * cs) : (y + h - 56.0f * cs);
	float sub_y = title_y + (compact ? 22.0f : 27.0f) * cs;
	float rad = 12.0f * cs;
	int ready = (r->exe_present && r->data_ready);

	fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
	fs_art_draw_shadow(&app->art, x, y, w, h, ((selected || hov) ? 14.0f : 9.0f) * cs, rad, (selected || hov) ? 155 : 95);
	fs_art_draw_rounded_box(&app->art, x, y, w, h, rad, 9, 13, 22, 245);

	if (app->art.card_art[ed_idx])
	{
		fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx],
			x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, rad - 1.0f,
			255, 255, 255, (selected || hov) ? 255 : 230);
	}

	/* Top vignette & deep bottom glass scrim for crystal-clear typography */
	fs_art_draw_vgrad(&app->art, x + 2.0f, y + 2.0f, w - 4.0f, 52.0f * cs, 6, 10, 18, 150, 0);
	fs_art_draw_vgrad(&app->art, x + 2.0f, y + h * 0.34f, w - 4.0f, h * 0.65f, 6, 10, 18, 12, 244);

	if (selected || hov)
	{
		fs_art_draw_rounded_outline(&app->art, x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, rad + 2.0f, ar, ag, ab, 72);
		fs_art_draw_rounded_outline(&app->art, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, rad + 1.0f, ar, ag, ab, 130);
	}
	fs_art_draw_rounded_outline(&app->art, x, y, w, h, rad,
		(selected || hov) ? ar : 64, (selected || hov) ? ag : 86, (selected || hov) ? ab : 118,
		(selected || hov) ? 240 : 175);

	render_card_status_pill(app, ed_idx, x + 12.0f * cs, y + 12.0f * cs, cs, ar, ag, ab);
	if (ed->is_external)
	{
		float ew = 110.0f * cs;
		fs_art_draw_pill(&app->art, x + w - ew - 12.0f * cs, y + 12.0f * cs, ew, 22.0f * cs, "EXTERNAL CLIENT",
			12, 18, 28, 224, 148, 163, 184, 185, 210, 220, 232, 0, sc_px(10.0f, cs));
	}

	fs_art_draw_text(&app->art, FS_FONT_BOLD, ed->title,
		x + 16.0f * cs, title_y, sc_px(compact ? 15.0f : 19.0f, cs), 248, 251, 255, 255, w - 32.0f * cs);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle,
		x + 16.0f * cs, sub_y, sc_px(compact ? 11.0f : 13.0f, cs), 198, 212, 232, 255, w - 32.0f * cs);

	if (has_cta)
	{
		SDL_FRect cta_rc;
		const char *cta = ready ? "LAUNCH EDITION" : (!r->exe_present && ed->is_external ? "INSTALL CLIENT" : "SETUP MAPS");
		card_cta_rect(x, y, w, h, &cta_rc);
		fs_art_button(&app->art, cta_rc.x, cta_rc.y, cta_rc.w, cta_rc.h, cta, hov, selected, ar, ag, ab, sc_px(compact ? 12.0f : 13.0f, cs));
	}
}

static void render_hidden_editions_pill(struct fs_app *app, float ax, float ay, float aw, float ah, float s)
{
	int hidden = FS_EDITION_COUNT - app->vis_count;
	SDL_FRect rc;
	char msg[128];
	int hov;
	if (hidden <= 0) return;
	hidden_pill_rect(ax, ay, aw, ah, s, &rc);
	hov = pt_in(app->mx, app->my, rc.x, rc.y, rc.w, rc.h);
	snprintf(msg, sizeof(msg), "+ %d MORE EDITIONS (OPENFORGE & EXTERNAL)  -  OPEN CONTENT SETUP", hidden);
	fs_art_pill_button(&app->art, rc.x, rc.y, rc.w, rc.h, msg, hov, 0, 56, 189, 248, sc_px(11.0f, s));
}

static void render_main_grid(struct fs_app *app, float ax, float ay, float aw, float ah, float s)
{
	float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (ah - 48.0f * s) : ah;
	int i;
	for (i = 0; i < app->vis_count; i++)
	{
		SDL_FRect rc;
		compute_grid_card_rect(i, app->vis_count, ax, ay, aw, eff_h, &rc);
		render_edition_card(app, i, rc.x, rc.y, rc.w, rc.h, i == app->selected_vis, app->vis_count >= 5);
	}
	render_hidden_editions_pill(app, ax, ay, aw, ah, s);
}

static void render_main_vertical(struct fs_app *app, float ax, float ay, float aw, float ah, float s)
{
	float list_w = aw * 0.36f;
	float det_x = ax + list_w + 22.0f * s;
	float det_w = aw - list_w - 46.0f * s;
	float list_x = ax + 24.0f * s;
	float row_h = 68.0f * s;
	float row_gap = 8.0f * s;
	int i;

	/* Vertical list clamp */
	{
		int max_rows = (int)((ah - 56.0f * s) / (row_h + row_gap));
		if (max_rows < 1) max_rows = 1;
		if (app->selected_vis < app->vert_scroll) app->vert_scroll = app->selected_vis;
		if (app->selected_vis >= app->vert_scroll + max_rows) app->vert_scroll = app->selected_vis - max_rows + 1;
		if (app->vert_scroll < 0) app->vert_scroll = 0;
	}
	fs_art_draw_glass_panel(&app->art, list_x, ay + 18.0f * s, list_w - 16.0f * s, ah - 36.0f * s, 12.0f * s, 10, 15, 26, 228, 48, 66, 94, 180, 0);
	for (i = 0; i < app->vis_count; i++)
	{
		int ed_idx = app->vis_indices[i];
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &app->rt[ed_idx];
		float ry = ay + 28.0f * s + (float)(i - app->vert_scroll) * (row_h + row_gap);
		unsigned char ar, ag, ab;
		int sel = (i == app->selected_vis);
		int hov;
		if (ry < ay + 20.0f * s || ry + row_h > ay + ah - 18.0f * s) continue;

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		hov = pt_in(app->mx, app->my, list_x + 10.0f * s, ry, list_w - 36.0f * s, row_h);
		fs_art_draw_glass_panel(&app->art, list_x + 10.0f * s, ry, list_w - 36.0f * s, row_h, 10.0f * s,
			sel ? 24 : (hov ? 20 : 15), sel ? 35 : (hov ? 29 : 22), sel ? 54 : (hov ? 44 : 35), 240,
			(sel || hov) ? ar : 48, (sel || hov) ? ag : 64, (sel || hov) ? ab : 88,
			(sel || hov) ? 240 : 160, sel);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx],
				list_x + 17.0f * s, ry + 8.0f * s, 92.0f * s, 52.0f * s, 6.0f * s, 255, 255, 255, 255);
		}
		fs_art_draw_text(&app->art, FS_FONT_BOLD, ed->title,
			list_x + 120.0f * s, ry + 11.0f * s, sc_px(14.0f, s), 244, 248, 255, 255, list_w - 168.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, r->status_label,
			list_x + 120.0f * s, ry + 34.0f * s, sc_px(12.0f, s), ar, ag, ab, 255, list_w - 168.0f * s);
	}

	/* Right detail panel */
	if (app->selected_vis >= 0 && app->selected_vis < app->vis_count)
	{
		int ed_idx = app->vis_indices[app->selected_vis];
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &app->rt[ed_idx];
		unsigned char ar, ag, ab;
		float det_y = ay + 18.0f * s, det_h = ah - 36.0f * s;
		SDL_FRect hero_rc = { det_x + 18.0f * s, det_y + 18.0f * s, det_w - 36.0f * s, (det_h - 36.0f * s) * 0.56f };
		char meta[256];
		int ready = (r->exe_present && r->data_ready);

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_glass_panel(&app->art, det_x, det_y, det_w, det_h, 14.0f * s, 11, 17, 29, 240, ar, ag, ab, 210, 1);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx], hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 10.0f * s, 255, 255, 255, 255);
			fs_art_draw_vgrad(&app->art, hero_rc.x, hero_rc.y + hero_rc.h * 0.55f, hero_rc.w, hero_rc.h * 0.45f, 10, 15, 26, 0, 225);
			fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 10.0f * s, ar, ag, ab, 140);
		}
		render_card_status_pill(app, ed_idx, det_x + 30.0f * s, det_y + 30.0f * s, s, ar, ag, ab);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, ed->title,
			det_x + 20.0f * s, hero_rc.y + hero_rc.h + 14.0f * s, sc_px(24.0f, s), 246, 250, 255, 255, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle,
			det_x + 20.0f * s, hero_rc.y + hero_rc.h + 46.0f * s, sc_px(15.0f, s), 190, 204, 224, 255, det_w - 40.0f * s);
		snprintf(meta, sizeof(meta), "Directory: %s\\%s   |   Version: %s   |   %s",
			app->suite_root, ed->install_subdir,
			r->installed_version[0] ? r->installed_version : FABERSUITE_VERSION_STRING,
			ed->is_external ? "External Client (Zero Stat Scoring)"
				: (ed_idx == FS_ED_XBOX ? "Display-Only Presence (Zero Stats)" : "FaberLive Telemetry Enabled"));
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, meta,
			det_x + 20.0f * s, hero_rc.y + hero_rc.h + 74.0f * s, sc_px(13.0f, s), ar, ag, ab, 255, det_w - 40.0f * s);
		fs_art_button(&app->art, det_x + 20.0f * s, det_y + det_h - 58.0f * s, 240.0f * s, 40.0f * s,
			ready ? "LAUNCH EDITION" : "OPEN CONTENT SETUP",
			pt_in(app->mx, app->my, det_x + 20.0f * s, det_y + det_h - 58.0f * s, 240.0f * s, 40.0f * s), 1, ar, ag, ab, sc_px(14.0f, s));
	}
}

static void render_main_horizontal(struct fs_app *app, float ax, float ay, float aw, float ah, float s)
{
	float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (ah - 48.0f * s) : ah;
	struct fs_carousel_layout C;
	SDL_Rect clip = { (int)ax, (int)ay, (int)aw, (int)ah };
	int i;

	compute_carousel_layout(ax, ay, aw, eff_h, s, &C);
	SDL_SetRenderClipRect(app->renderer, &clip);
	if (app->selected_vis > 0)
		render_edition_card(app, app->selected_vis - 1, C.cx - C.side_w - C.side_gap, C.side_y, C.side_w, C.side_h, 0, 1);
	if (app->selected_vis + 1 < app->vis_count)
		render_edition_card(app, app->selected_vis + 1, C.cx + C.cw + C.side_gap, C.side_y, C.side_w, C.side_h, 0, 1);
	render_edition_card(app, app->selected_vis, C.cx, C.cy, C.cw, C.ch, 1, 0);

	/* Left / Right glass chevron pills */
	fs_art_pill_button(&app->art, C.chev_lx, C.chev_ly, C.chev_sz, C.chev_sz, "<",
		pt_in(app->mx, app->my, C.chev_lx, C.chev_ly, C.chev_sz, C.chev_sz), 0, 56, 189, 248, sc_px(18.0f, s));
	fs_art_pill_button(&app->art, C.chev_rx, C.chev_ly, C.chev_sz, C.chev_sz, ">",
		pt_in(app->mx, app->my, C.chev_rx, C.chev_ly, C.chev_sz, C.chev_sz), 0, 56, 189, 248, sc_px(18.0f, s));
	SDL_SetRenderClipRect(app->renderer, NULL);

	/* Capsule pagination indicators */
	{
		float gap = 8.0f * s;
		float active_w = 26.0f * s;
		float dot_w = 10.0f * s;
		float dot_h = 8.0f * s;
		float total = 0.0f;
		float dx, dy = C.cy + C.ch + 16.0f * s;
		for (i = 0; i < app->vis_count; i++)
			total += (i == app->selected_vis ? active_w : dot_w) + (i + 1 < app->vis_count ? gap : 0.0f);
		dx = ax + (aw - total) * 0.5f;
		for (i = 0; i < app->vis_count; i++)
		{
			float dw = (i == app->selected_vis) ? active_w : dot_w;
			unsigned char ar, ag, ab;
			fs_art_edition_accent(app->vis_indices[i], &ar, &ag, &ab);
			fs_art_draw_rounded_box(&app->art, dx, dy, dw, dot_h, dot_h * 0.5f,
				i == app->selected_vis ? ar : 64,
				i == app->selected_vis ? ag : 82,
				i == app->selected_vis ? ab : 108,
				i == app->selected_vis ? 255 : 210);
			dx += dw + gap;
		}
	}
	render_hidden_editions_pill(app, ax, ay, aw, ah, s);
}

static void render_social_drawer(struct fs_app *app, float x, float y, float w, float h, float s)
{
	int i;
	float pad = 14.0f * s;
	float room_y = y + 66.0f * s;
	float friends_y = y + 162.0f * s;
	float roster_h = 146.0f * s;
	float chat_y = friends_y + roster_h + 10.0f * s;
	float input_y = y + h - 46.0f * s;
	float send_w = 60.0f * s;
	float box_h = 32.0f * s;
	char head[96];

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f * s, 9, 13, 24, 244, 56, 189, 248, 205, 1);
	snprintf(head, sizeof(head), "FABERLIVE  |  %s", app->live.friend_code);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, head, x + pad, y + 12.0f * s, sc_px(16.0f, s), 245, 166, 35, 255, w - 60.0f * s);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, app->live.status_banner, x + pad, y + 36.0f * s, sc_px(12.0f, s), 148, 163, 184, 255, w - pad * 2.0f);

	/* Multi-room selector pills (3x3 grid) */
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(i);
		int col = i % 3, row = i / 3;
		float gap = 6.0f * s;
		float pw = (w - pad * 2.0f - gap * 2.0f) / 3.0f;
		float px = x + pad + (float)col * (pw + gap);
		float py = room_y + (float)row * (28.0f * s);
		fs_art_pill_button(&app->art, px, py, pw, 24.0f * s, rm->label,
			pt_in(app->mx, app->my, px, py, pw, 24.0f * s),
			i == app->live.selected_room, 56, 189, 248, sc_px(11.0f, s));
	}

	/* Online Roster with [GAME] badges */
	fs_art_draw_glass_panel(&app->art, x + pad, friends_y, w - pad * 2.0f, roster_h, 10.0f * s, 13, 19, 32, 230, 48, 66, 94, 180, 0);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "ONLINE SPARTANS", x + pad + 10.0f * s, friends_y + 8.0f * s, sc_px(12.0f, s), 56, 189, 248, 255, w - pad * 2.0f - 20.0f * s);
	if (app->live.online_player_count == 0)
	{
		char self_line[128];
		snprintf(self_line, sizeof(self_line), "%s  [FABERSUITE]  %s", app->live.gamertag, app->live.game_detail);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, self_line, x + pad + 10.0f * s, friends_y + 32.0f * s, sc_px(12.0f, s), 226, 234, 244, 255, w - pad * 2.0f - 20.0f * s);
	}
	else
	{
		int shown = app->live.online_player_count > 5 ? 5 : app->live.online_player_count;
		for (i = 0; i < shown; i++)
		{
			const struct fs_friend_entry *fe = &app->live.online_players[i];
			char row_txt[140];
			snprintf(row_txt, sizeof(row_txt), "[%s] %s - %s",
				fe->active_game[0] ? fe->active_game : "faberce", fe->gamertag, fe->activity);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, row_txt, x + pad + 10.0f * s, friends_y + 30.0f * s + (float)i * (21.0f * s), sc_px(12.0f, s), 226, 234, 244, 255, w - pad * 2.0f - 20.0f * s);
		}
	}

	/* Room chat log */
	fs_art_draw_glass_panel(&app->art, x + pad, chat_y, w - pad * 2.0f, input_y - chat_y - 10.0f * s, 10.0f * s, 13, 19, 32, 230, 48, 66, 94, 180, 0);
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(app->live.selected_room);
		char hdr[80];
		float y_off = 32.0f * s;
		float line_step = 20.0f * s;
		int max_rows = (int)((input_y - chat_y - 50.0f * s) / line_step);
		int start = (max_rows > 0 && app->live.message_count > max_rows) ? app->live.message_count - max_rows : 0;
		snprintf(hdr, sizeof(hdr), "ROOM %s", rm->label);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, hdr, x + pad + 10.0f * s, chat_y + 8.0f * s, sc_px(12.0f, s), 245, 166, 35, 255, w - pad * 2.0f - 20.0f * s);
		if (app->live.message_count == 0)
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, "No messages in this room yet. Type below to send!", x + pad + 10.0f * s, chat_y + 34.0f * s, sc_px(12.0f, s), 148, 163, 184, 255, w - pad * 2.0f - 20.0f * s);
		for (i = start; i < app->live.message_count; i++)
		{
			char line[260];
			snprintf(line, sizeof(line), "%s: %s", app->live.messages[i].sender_name, app->live.messages[i].body);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, line, x + pad + 10.0f * s, chat_y + y_off, sc_px(12.0f, s), 230, 236, 246, 255, w - pad * 2.0f - 20.0f * s);
			y_off += line_step;
		}
	}

	/* Input box */
	fs_art_draw_glass_panel(&app->art, x + pad, input_y, w - pad * 2.0f - send_w - 6.0f * s, box_h, 8.0f * s, 16, 23, 36, 245, 56, 189, 248, 180, 0);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR,
		app->chat_input[0] ? app->chat_input : "Type chat message (Enter)...",
		x + pad + 10.0f * s, input_y + 7.0f * s, sc_px(13.0f, s),
		app->chat_input[0] ? 242 : 120, app->chat_input[0] ? 248 : 136, app->chat_input[0] ? 255 : 158, 255, w - pad * 2.0f - send_w - 24.0f * s);
	fs_art_button(&app->art, x + w - pad - send_w, input_y, send_w, box_h, "SEND",
		pt_in(app->mx, app->my, x + w - pad - send_w, input_y, send_w, box_h), 1, 245, 166, 35, sc_px(12.0f, s));
}

static void render_credits_modal(struct fs_app *app, float x, float y, float w, float h, float s)
{
	int tcount = fs_credits_tab_count();
	int ecount;
	int i;
	float pad = 20.0f * s;
	float tw;

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f * s, 9, 13, 24, 246, 245, 166, 35, 190, 1);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "FABERSUITE CREDITS & UPSTREAM ATTRIBUTION",
		x + pad, y + 14.0f * s, sc_px(20.0f, s), 245, 166, 35, 255, w - 220.0f * s);
	fs_art_pill_button(&app->art, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s, "CLOSE [ESC]",
		pt_in(app->mx, app->my, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s), 0, 245, 166, 35, sc_px(11.0f, s));

	tw = (w - pad * 2.0f - (float)(tcount - 1) * (8.0f * s)) / (float)(tcount > 0 ? tcount : 1);
	for (i = 0; i < tcount; i++)
	{
		float tx = x + pad + (float)i * (tw + 8.0f * s);
		fs_art_pill_button(&app->art, tx, y + 52.0f * s, tw, 32.0f * s, fs_credits_tab_title(i),
			pt_in(app->mx, app->my, tx, y + 52.0f * s, tw, 32.0f * s),
			i == app->credits.tab, 245, 166, 35, sc_px(12.0f, s));
	}

	ecount = fs_credits_entry_count(app->credits.tab);
	{
		float list_y = y + 98.0f * s;
		float card_h = 84.0f * s;
		float card_gap = 10.0f * s;
		int max_vis = (int)((h - 140.0f * s) / (card_h + card_gap));
		int start = app->credits.scroll;
		if (start > ecount - max_vis) start = ecount - max_vis;
		if (start < 0) start = 0;

		for (i = start; i < ecount && (i - start) < max_vis; i++)
		{
			const struct fs_credit_entry *ce = fs_credits_entry_get(app->credits.tab, i);
			float cy = list_y + (float)(i - start) * (card_h + card_gap);
			float cw = w - pad * 2.0f;
			char line2[256];
			if (!ce) continue;
			fs_art_draw_glass_panel(&app->art, x + pad, cy, cw, card_h, 10.0f * s, 14, 20, 34, 236, 52, 72, 104, 190, 0);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, ce->component,
				x + pad + 12.0f * s, cy + 8.0f * s, sc_px(15.0f, s), 244, 248, 255, 255, cw - 240.0f * s);
			fs_art_draw_pill(&app->art, x + pad + cw - 196.0f * s, cy + 8.0f * s, 184.0f * s, 22.0f * s, ce->license,
				12, 18, 28, 228, 56, 189, 248, 175, 125, 211, 252, 1, sc_px(11.0f, s));
			snprintf(line2, sizeof(line2), "Chain: %s  |  Author: %s", ce->chain, ce->author);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, line2,
				x + pad + 12.0f * s, cy + 32.0f * s, sc_px(12.0f, s), 245, 166, 35, 255, cw - 24.0f * s);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, ce->notes,
				x + pad + 12.0f * s, cy + 53.0f * s, sc_px(12.0f, s), 182, 196, 216, 255, cw - 134.0f * s);
			if (ce->url && ce->url[0])
				fs_art_pill_button(&app->art, x + pad + cw - 110.0f * s, cy + 44.0f * s, 98.0f * s, 28.0f * s, "COPY URL",
					pt_in(app->mx, app->my, x + pad + cw - 110.0f * s, cy + 44.0f * s, 98.0f * s, 28.0f * s), 0, 56, 189, 248, sc_px(11.0f, s));
		}
	}
}

static void render_frame(struct fs_app *app)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	char maps_hint[640];

	compute_chrome_metrics(w, h, app->social_open, &M);
	fs_art_begin_frame(&app->art);
	SDL_SetRenderDrawColor(app->renderer, 6, 10, 18, 255);
	SDL_RenderClear(app->renderer);

	if (app->art.bg_tex)
		fs_art_draw_cover_texture(&app->art, app->art.bg_tex, 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 255);

	/* Ambient subtle selected-edition backdrop wash + dark vignette */
	if (app->selected_vis >= 0 && app->selected_vis < app->vis_count)
	{
		int sel_ed = app->vis_indices[app->selected_vis];
		if (app->art.card_art[sel_ed])
			fs_art_draw_cover_texture(&app->art, app->art.card_art[sel_ed], 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 34);
	}
	fs_art_draw_vgrad(&app->art, 0.0f, 0.0f, w, h * 0.45f, 5, 9, 17, 170, 35);
	fs_art_draw_vgrad(&app->art, 0.0f, h * 0.45f, w, h * 0.55f, 5, 9, 17, 35, 200);

	/* Frosted Glass Top Bar */
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, M.top_h, 8, 13, 24, 234);
	fs_art_fill_rect(app->renderer, 0.0f, M.top_h - 1.0f, w, 1.0f, 56, 189, 248, 125);
	fs_art_draw_vgrad(&app->art, 0.0f, M.top_h, w, 12.0f * M.s, 0, 0, 0, 110, 0);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "FABERSUITE",
		20.0f * M.s, 11.0f * M.s, sc_px(22.0f, M.s), 248, 251, 255, 255, 165.0f * M.s);
	fs_art_draw_pill(&app->art, 164.0f * M.s, 14.0f * M.s, 64.0f * M.s, 20.0f * M.s, "v" FABERSUITE_VERSION_STRING,
		18, 32, 52, 235, 245, 166, 35, 210, 250, 190, 75, 1, sc_px(10.0f, M.s));
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, "MULTI-EDITION HUB  //  UNIFIED LAUNCHER",
		20.0f * M.s, 40.0f * M.s, sc_px(11.0f, M.s), 165, 184, 210, 255, 280.0f * M.s);

	/* Center Segmented Glass Layout Switcher */
	{
		const char *lbl[3] = { "GRID", "VERTICAL", "CAROUSEL" };
		float pgap = floorf(4.0f * M.s);
		int i;
		fs_art_draw_glass_panel(&app->art, M.sw_x, M.sw_y, M.sw_w, M.sw_h, 11.0f * M.s, 11, 17, 30, 235, 48, 68, 98, 190, 0);
		for (i = 0; i < 3; i++)
		{
			float bx = M.sw_x + floorf(6.0f * M.s) + (float)i * (M.sw_btn_w + pgap);
			float by = M.sw_y + floorf(5.0f * M.s);
			fs_art_button(&app->art, bx, by, M.sw_btn_w, M.sw_btn_h, lbl[i],
				pt_in(app->mx, app->my, bx, by, M.sw_btn_w, M.sw_btn_h),
				app->cfg.layout == i, 56, 189, 248, sc_px(12.0f, M.s));
		}
	}

	/* Right Top Bar Action Pills */
	{
		char live_lbl[32];
		int apx = sc_px(11.0f, M.s);
		snprintf(live_lbl, sizeof(live_lbl), "[F10] LIVE (%d)", app->live.online_count);
		fs_art_pill_button(&app->art, M.btn_live.x, M.btn_live.y, M.btn_live.w, M.btn_live.h, live_lbl,
			pt_in(app->mx, app->my, M.btn_live.x, M.btn_live.y, M.btn_live.w, M.btn_live.h), app->social_open, 56, 189, 248, apx);
		fs_art_pill_button(&app->art, M.btn_guide.x, M.btn_guide.y, M.btn_guide.w, M.btn_guide.h, "[F1] GUIDE",
			pt_in(app->mx, app->my, M.btn_guide.x, M.btn_guide.y, M.btn_guide.w, M.btn_guide.h), fs_faberlive_guide_is_open(), 245, 166, 35, apx);
		fs_art_pill_button(&app->art, M.btn_setup.x, M.btn_setup.y, M.btn_setup.w, M.btn_setup.h, "CONTENT SETUP",
			pt_in(app->mx, app->my, M.btn_setup.x, M.btn_setup.y, M.btn_setup.w, M.btn_setup.h), app->screen == FS_SCREEN_SETUP, 34, 197, 94, apx);
		fs_art_pill_button(&app->art, M.btn_credits.x, M.btn_credits.y, M.btn_credits.w, M.btn_credits.h, "CREDITS",
			pt_in(app->mx, app->my, M.btn_credits.x, M.btn_credits.y, M.btn_credits.w, M.btn_credits.h), app->screen == FS_SCREEN_CREDITS, 245, 166, 35, apx);
	}

	/* Main body */
	if (app->cfg.layout == FS_LAYOUT_VERTICAL)
		render_main_vertical(app, 0.0f, M.top_h, M.body_w, M.body_h, M.s);
	else if (app->cfg.layout == FS_LAYOUT_HORIZONTAL)
		render_main_horizontal(app, 0.0f, M.top_h, M.body_w, M.body_h, M.s);
	else
		render_main_grid(app, 0.0f, M.top_h, M.body_w, M.body_h, M.s);

	/* Drawers & Modals */
	if (app->social_open)
		render_social_drawer(app, M.social_drawer.x, M.social_drawer.y, M.social_drawer.w, M.social_drawer.h, M.s);
	if (app->screen == FS_SCREEN_SETUP)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, 4, 7, 14, 165);
		fs_setup_render(&app->art, &app->setup, M.setup_modal.x, M.setup_modal.y, M.setup_modal.w, M.setup_modal.h,
			app->mx, app->my, app->suite_root, &app->cfg, app->rt);
	}
	if (app->screen == FS_SCREEN_CREDITS)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, 4, 7, 14, 165);
		render_credits_modal(app, M.credits_modal.x, M.credits_modal.y, M.credits_modal.w, M.credits_modal.h, M.s);
	}

	/* Bottom Bar */
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, M.bot_h, 8, 13, 24, 240);
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, 1.0f, 56, 189, 248, 85);
	snprintf(maps_hint, sizeof(maps_hint), "Shared GAME MAPS: %s\\%s   |   Visible Editions: %d/%d   |   [TAB] Layout   [ENTER] Launch",
		app->suite_root, app->cfg.maps_dir, app->vis_count, FS_EDITION_COUNT);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, maps_hint,
		18.0f * M.s, h - M.bot_h + 9.0f * M.s, sc_px(12.0f, M.s), 162, 178, 200, 255, w - 380.0f * M.s);

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, w - 420.0f * M.s, h - M.bot_h + 5.0f * M.s, 404.0f * M.s, 26.0f * M.s, app->toast,
			16, 24, 40, 238, 245, 166, 35, 200, 250, 190, 75, 1, sc_px(11.0f, M.s));
	}

	SDL_RenderPresent(app->renderer);
}

static void handle_mouse_click(struct fs_app *app, float mx, float my)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	int i;

	compute_chrome_metrics(w, h, app->social_open, &M);
	app->mx = mx;
	app->my = my;

	/* Top Bar buttons */
	{
		float pgap = floorf(4.0f * M.s);
		for (i = 0; i < 3; i++)
		{
			float bx = M.sw_x + floorf(6.0f * M.s) + (float)i * (M.sw_btn_w + pgap);
			float by = M.sw_y + floorf(5.0f * M.s);
			if (pt_in(mx, my, bx, by, M.sw_btn_w, M.sw_btn_h))
			{
				app->cfg.layout = i;
				fs_config_save(&app->cfg, app->toml_path);
				return;
			}
		}
		if (pt_in(mx, my, M.btn_live.x, M.btn_live.y, M.btn_live.w, M.btn_live.h))
		{
			app->social_open = !app->social_open;
			if (app->social_open) SDL_StartTextInput(app->window);
			else SDL_StopTextInput(app->window);
			return;
		}
		if (pt_in(mx, my, M.btn_guide.x, M.btn_guide.y, M.btn_guide.w, M.btn_guide.h))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			else
			{
				int gw = (int)(80.0f * M.s), gh = (int)(M.top_h + 6.0f * M.s);
				fs_faberlive_guide_open(&app->live, app->window, gw, gh, app->win_w - gw * 2, app->win_h - gh - (int)(44.0f * M.s));
			}
			return;
		}
		if (pt_in(mx, my, M.btn_setup.x, M.btn_setup.y, M.btn_setup.w, M.btn_setup.h))
		{
			app->screen = (app->screen == FS_SCREEN_SETUP) ? FS_SCREEN_MAIN : FS_SCREEN_SETUP;
			if (app->screen == FS_SCREEN_SETUP) fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
			return;
		}
		if (pt_in(mx, my, M.btn_credits.x, M.btn_credits.y, M.btn_credits.w, M.btn_credits.h))
		{
			app->screen = (app->screen == FS_SCREEN_CREDITS) ? FS_SCREEN_MAIN : FS_SCREEN_CREDITS;
			return;
		}
	}

	if (app->screen == FS_SCREEN_SETUP)
	{
		float sx = M.setup_modal.x, sy = M.setup_modal.y, sw = M.setup_modal.w, sh = M.setup_modal.h;
		float mpad = 20.0f * clampf_val((sw / 1168.0f) < (sh / 590.0f) ? (sw / 1168.0f) : (sh / 590.0f), 0.85f, 1.85f);
		float ms = mpad / 20.0f;
		if (!pt_in(mx, my, sx, sy, sw, sh) || pt_in(mx, my, sx + sw - mpad - 116.0f * ms, sy + 13.0f * ms, 116.0f * ms, 28.0f * ms))
		{
			app->screen = FS_SCREEN_MAIN;
			return;
		}
		if (fs_setup_handle_click(&app->setup, mx, my, sx, sy, sw, sh,
			app->suite_root, app->toml_path, &app->cfg, app->rt))
		{
			rebuild_visible_list(app);
		}
		return;
	}
	if (app->screen == FS_SCREEN_CREDITS)
	{
		float x = M.credits_modal.x, y = M.credits_modal.y, mw = M.credits_modal.w, mh = M.credits_modal.h;
		float pad = 20.0f * M.s;
		int tcount = fs_credits_tab_count();
		float tw = (mw - pad * 2.0f - (float)(tcount - 1) * (8.0f * M.s)) / (float)(tcount > 0 ? tcount : 1);
		int ecount;
		if (!pt_in(mx, my, x, y, mw, mh) || pt_in(mx, my, x + mw - pad - 116.0f * M.s, y + 13.0f * M.s, 116.0f * M.s, 28.0f * M.s))
		{
			app->screen = FS_SCREEN_MAIN;
			return;
		}
		for (i = 0; i < tcount; i++)
		{
			if (pt_in(mx, my, x + pad + (float)i * (tw + 8.0f * M.s), y + 52.0f * M.s, tw, 32.0f * M.s))
			{
				app->credits.tab = i;
				app->credits.scroll = 0;
				return;
			}
		}
		ecount = fs_credits_entry_count(app->credits.tab);
		{
			float list_y = y + 98.0f * M.s, card_h = 84.0f * M.s, card_gap = 10.0f * M.s;
			int max_vis = (int)((mh - 140.0f * M.s) / (card_h + card_gap));
			int start = app->credits.scroll;
			if (start > ecount - max_vis) start = ecount - max_vis;
			if (start < 0) start = 0;
			for (i = start; i < ecount && (i - start) < max_vis; i++)
			{
				const struct fs_credit_entry *ce = fs_credits_entry_get(app->credits.tab, i);
				float cy = list_y + (float)(i - start) * (card_h + card_gap);
				float cw = mw - pad * 2.0f;
				if (ce && ce->url && ce->url[0] &&
					pt_in(mx, my, x + pad + cw - 110.0f * M.s, cy + 44.0f * M.s, 98.0f * M.s, 28.0f * M.s))
				{
					SDL_SetClipboardText(ce->url);
					show_toast(app, "Copied upstream URL to clipboard.");
					return;
				}
			}
		}
		return;
	}

	if (app->social_open && mx >= M.social_drawer.x)
	{
		float sx = M.social_drawer.x, sy = M.social_drawer.y, sw = M.social_drawer.w, sh = M.social_drawer.h;
		float pad = 14.0f * M.s, room_y = sy + 66.0f * M.s, input_y = sy + sh - 46.0f * M.s;
		float send_w = 60.0f * M.s, box_h = 32.0f * M.s;
		for (i = 0; i < FS_ROOM_COUNT; i++)
		{
			int col = i % 3, row = i / 3;
			float gap = 6.0f * M.s;
			float pw = (sw - pad * 2.0f - gap * 2.0f) / 3.0f;
			if (pt_in(mx, my, sx + pad + (float)col * (pw + gap), room_y + (float)row * (28.0f * M.s), pw, 24.0f * M.s))
			{
				app->live.selected_room = i;
				fs_faberlive_poll_async(&app->live);
				return;
			}
		}
		if (pt_in(mx, my, sx + sw - pad - send_w, input_y, send_w, box_h) && app->chat_input[0])
		{
			fs_faberlive_send_chat(&app->live, app->live.selected_room, app->chat_input);
			app->chat_input[0] = '\0';
			app->chat_cursor = 0;
		}
		return;
	}

	if (app->cfg.layout != FS_LAYOUT_VERTICAL && app->vis_count < FS_EDITION_COUNT)
	{
		SDL_FRect hrc;
		hidden_pill_rect(0.0f, M.top_h, M.body_w, M.body_h, M.s, &hrc);
		if (pt_in(mx, my, hrc.x, hrc.y, hrc.w, hrc.h))
		{
			app->screen = FS_SCREEN_SETUP;
			fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
			return;
		}
	}

	if (app->cfg.layout == FS_LAYOUT_GRID)
	{
		float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (M.body_h - 48.0f * M.s) : M.body_h;
		for (i = 0; i < app->vis_count; i++)
		{
			SDL_FRect rc, cta;
			compute_grid_card_rect(i, app->vis_count, 0.0f, M.top_h, M.body_w, eff_h, &rc);
			if (pt_in(mx, my, rc.x, rc.y, rc.w, rc.h))
			{
				card_cta_rect(rc.x, rc.y, rc.w, rc.h, &cta);
				if (pt_in(mx, my, cta.x, cta.y, cta.w, cta.h) || app->selected_vis == i)
					launch_edition_index(app, i);
				else
					app->selected_vis = i;
				return;
			}
		}
	}
	else if (app->cfg.layout == FS_LAYOUT_VERTICAL)
	{
		float list_w = M.body_w * 0.36f, list_x = 24.0f * M.s, row_h = 68.0f * M.s, row_gap = 8.0f * M.s;
		float det_x = list_w + 22.0f * M.s, det_y = M.top_h + 18.0f * M.s, det_h = M.body_h - 36.0f * M.s;
		for (i = 0; i < app->vis_count; i++)
		{
			float ry = M.top_h + 28.0f * M.s + (float)(i - app->vert_scroll) * (row_h + row_gap);
			if (pt_in(mx, my, list_x + 10.0f * M.s, ry, list_w - 36.0f * M.s, row_h))
			{
				app->selected_vis = i;
				return;
			}
		}
		if (pt_in(mx, my, det_x + 20.0f * M.s, det_y + det_h - 58.0f * M.s, 240.0f * M.s, 40.0f * M.s))
			launch_edition_index(app, app->selected_vis);
	}
	else if (app->cfg.layout == FS_LAYOUT_HORIZONTAL)
	{
		float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (M.body_h - 48.0f * M.s) : M.body_h;
		struct fs_carousel_layout C;
		compute_carousel_layout(0.0f, M.top_h, M.body_w, eff_h, M.s, &C);

		if (pt_in(mx, my, C.chev_lx, C.chev_ly, C.chev_sz, C.chev_sz) && app->selected_vis > 0)
			{ app->selected_vis--; return; }
		if (pt_in(mx, my, C.chev_rx, C.chev_ly, C.chev_sz, C.chev_sz) && app->selected_vis + 1 < app->vis_count)
			{ app->selected_vis++; return; }
		if (app->selected_vis > 0 && pt_in(mx, my, C.cx - C.side_w - C.side_gap, C.side_y, C.side_w, C.side_h))
			{ app->selected_vis--; return; }
		if (app->selected_vis + 1 < app->vis_count && pt_in(mx, my, C.cx + C.cw + C.side_gap, C.side_y, C.side_w, C.side_h))
			{ app->selected_vis++; return; }
		if (pt_in(mx, my, C.cx, C.cy, C.cw, C.ch))
			{ launch_edition_index(app, app->selected_vis); return; }
	}
}

int main(int argc, char **argv)
{
	struct fs_app *app;
	const char *dump_path = NULL;
	int cli_layout = -1, cli_screen = -1, cli_show_all = 0, cli_open_social = 0;
	int init_w = 1280, init_h = 720;
	int i, running = 1;
	SDL_Event ev;

#ifdef _WIN32
	/* Ensure native PerMonitorV2 DPI scaling even if system policy ignores manifest */
	{
		HMODULE u32 = GetModuleHandleA("user32.dll");
		if (u32)
		{
			typedef BOOL (WINAPI *pfn_spdap)(HANDLE);
			typedef BOOL (WINAPI *pfn_spda)(void);
			pfn_spdap spdac = (pfn_spdap)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
			if (!spdac || !spdac((HANDLE)(intptr_t)-4))
			{
				pfn_spda spda = (pfn_spda)GetProcAddress(u32, "SetProcessDPIAware");
				if (spda) spda();
			}
		}
	}
#endif

	for (i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--dump-frame") == 0 && i + 1 < argc) dump_path = argv[++i];
		else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc)
		{
			int sw = 0, sh = 0;
			if (sscanf(argv[++i], "%dx%d", &sw, &sh) == 2)
			{
				if (sw < 800) sw = 800; if (sw > 3840) sw = 3840;
				if (sh < 500) sh = 500; if (sh > 2160) sh = 2160;
				init_w = sw;
				init_h = sh;
			}
		}
		else if (strcmp(argv[i], "--layout") == 0 && i + 1 < argc) cli_layout = fs_layout_from_string(argv[++i]);
		else if (strcmp(argv[i], "--screen") == 0 && i + 1 < argc)
		{
			const char *sc = argv[++i];
			if (strcmp(sc, "setup") == 0) cli_screen = FS_SCREEN_SETUP;
			else if (strcmp(sc, "credits") == 0) cli_screen = FS_SCREEN_CREDITS;
			else cli_screen = FS_SCREEN_MAIN;
		}
		else if (strcmp(argv[i], "--show-all") == 0) cli_show_all = 1;
		else if (strcmp(argv[i], "--open-social") == 0) cli_open_social = 1;
	}

	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
		return 1;

	app = (struct fs_app *)calloc(1, sizeof(*app));
	if (!app) { SDL_Quit(); return 1; }
	app->win_w = init_w;
	app->win_h = init_h;

	resolve_suite_root(app->suite_root, sizeof(app->suite_root));
	snprintf(app->toml_path, sizeof(app->toml_path), "%s\\fabersuite.toml", app->suite_root);
	fs_config_set_defaults(&app->cfg);
	fs_config_load(&app->cfg, app->toml_path);
	fs_credits_init(&app->credits);

	if (cli_layout >= 0) app->cfg.layout = cli_layout;
	if (cli_screen >= 0) app->screen = cli_screen;
	if (cli_open_social) app->social_open = 1;
	if (cli_show_all)
	{
		app->cfg.show_openforge = 1;
		app->cfg.show_spv3 = 1;
		app->cfg.show_stubbs = 1;
		app->cfg.show_opence = 1;
		app->cfg.show_content_evolved = 1;
		app->cfg.show_chupathingy = 1;
	}

	app->window = SDL_CreateWindow(
		"FaberSuite " FABERSUITE_VERSION_STRING,
		app->win_w, app->win_h,
		(dump_path ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE) | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!app->window) { free(app); SDL_Quit(); return 1; }

	app->renderer = SDL_CreateRenderer(app->window, NULL);
	if (!app->renderer) { SDL_DestroyWindow(app->window); free(app); SDL_Quit(); return 1; }

	{
		int pw = 0, ph = 0;
		if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
		{
			app->win_w = pw;
			app->win_h = ph;
		}
	}

	fs_art_init(&app->art, app->renderer, app->suite_root);
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	rebuild_visible_list(app);
	if (!dump_path)
		fs_faberlive_init(&app->live, app->suite_root, app->cfg.api_base_url);
	else
	{
		snprintf(app->live.suite_root, sizeof(app->live.suite_root), "%s", app->suite_root);
		snprintf(app->live.player_id, sizeof(app->live.player_id), "0123456789ABCDEF");
		snprintf(app->live.friend_code, sizeof(app->live.friend_code), "FBR-CDEF");
		snprintf(app->live.gamertag, sizeof(app->live.gamertag), "Spartan-CDEF");
		snprintf(app->live.game_detail, sizeof(app->live.game_detail), "In FaberSuite Hub");
		snprintf(app->live.status_banner, sizeof(app->live.status_banner), "FaberLive preview (offline)");
	}

	if (dump_path)
	{
		SDL_Surface *surf;
		render_frame(app);
		render_frame(app);
		surf = SDL_RenderReadPixels(app->renderer, NULL);
		if (surf)
		{
			SDL_SaveBMP(surf, dump_path);
			SDL_DestroySurface(surf);
		}
		fs_art_shutdown(&app->art);
		SDL_DestroyRenderer(app->renderer);
		SDL_DestroyWindow(app->window);
		free(app);
		SDL_Quit();
		return 0;
	}

	while (running)
	{
		while (SDL_PollEvent(&ev))
		{
			if (ev.type == SDL_EVENT_QUIT)
				running = 0;
			else if (ev.type == SDL_EVENT_WINDOW_RESIZED ||
					 ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
					 ev.type == SDL_EVENT_WINDOW_MAXIMIZED)
			{
				int pw = 0, ph = 0;
				if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
				{
					app->win_w = pw;
					app->win_h = ph;
				}
				else
				{
					app->win_w = ev.window.data1;
					app->win_h = ev.window.data2;
				}
				fs_faberlive_guide_resize(80, 74, app->win_w - 160, app->win_h - 114, 1);
			}
			else if (ev.type == SDL_EVENT_MOUSE_MOTION)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				app->mx = ev.motion.x;
				app->my = ev.motion.y;
			}
			else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				handle_mouse_click(app, ev.button.x, ev.button.y);
			}
			else if (ev.type == SDL_EVENT_MOUSE_WHEEL)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				if (app->screen == FS_SCREEN_CREDITS)
				{
					app->credits.scroll -= (int)ev.wheel.y;
					if (app->credits.scroll < 0) app->credits.scroll = 0;
				}
				else if (app->cfg.layout == FS_LAYOUT_VERTICAL)
				{
					app->selected_vis -= (int)ev.wheel.y;
					if (app->selected_vis < 0) app->selected_vis = 0;
					if (app->selected_vis >= app->vis_count) app->selected_vis = app->vis_count - 1;
				}
				else if (app->cfg.layout == FS_LAYOUT_HORIZONTAL)
				{
					app->selected_vis -= (int)ev.wheel.y;
					if (app->selected_vis < 0) app->selected_vis = 0;
					if (app->selected_vis >= app->vis_count) app->selected_vis = app->vis_count - 1;
				}
			}
			else if (ev.type == SDL_EVENT_TEXT_INPUT && app->social_open && app->screen == FS_SCREEN_MAIN)
			{
				const char *t = ev.text.text;
				while (*t && app->chat_cursor + 1 < (int)sizeof(app->chat_input))
					app->chat_input[app->chat_cursor++] = *t++;
				app->chat_input[app->chat_cursor] = '\0';
			}
			else if (ev.type == SDL_EVENT_KEY_DOWN)
			{
				SDL_Keycode k = ev.key.key;
				if (k == SDLK_ESCAPE)
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					else if (app->screen != FS_SCREEN_MAIN) app->screen = FS_SCREEN_MAIN;
					else if (app->social_open) { app->social_open = 0; SDL_StopTextInput(app->window); }
				}
				else if (k == SDLK_F10)
				{
					app->social_open = !app->social_open;
					if (app->social_open) SDL_StartTextInput(app->window);
					else SDL_StopTextInput(app->window);
				}
				else if (k == SDLK_F1)
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					else fs_faberlive_guide_open(&app->live, app->window, 80, 74, app->win_w - 160, app->win_h - 114);
				}
				else if (k == SDLK_TAB && app->screen == FS_SCREEN_MAIN)
				{
					app->cfg.layout = (app->cfg.layout + 1) % 3;
					fs_config_save(&app->cfg, app->toml_path);
				}
				else if (k == SDLK_BACKSPACE && app->social_open && app->chat_cursor > 0)
				{
					app->chat_input[--app->chat_cursor] = '\0';
				}
				else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER))
				{
					if (app->social_open && app->chat_input[0])
					{
						fs_faberlive_send_chat(&app->live, app->live.selected_room, app->chat_input);
						app->chat_input[0] = '\0';
						app->chat_cursor = 0;
					}
					else if (app->screen == FS_SCREEN_MAIN)
					{
						launch_edition_index(app, app->selected_vis);
					}
				}
				else if ((k == SDLK_LEFT || k == SDLK_UP) && app->screen == FS_SCREEN_MAIN)
				{
					if (app->selected_vis > 0) app->selected_vis--;
				}
				else if ((k == SDLK_RIGHT || k == SDLK_DOWN) && app->screen == FS_SCREEN_MAIN)
				{
					if (app->selected_vis + 1 < app->vis_count) app->selected_vis++;
				}
			}
		}

		fs_faberlive_tick(&app->live);
		render_frame(app);
		SDL_Delay(16);
	}

	fs_faberlive_shutdown(&app->live);
	fs_art_shutdown(&app->art);
	SDL_DestroyRenderer(app->renderer);
	SDL_DestroyWindow(app->window);
	free(app);
	SDL_Quit();
	return 0;
}
