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
		show_toast(app, "Edition not installed yet — opening Content Setup.");
		app->screen = FS_SCREEN_SETUP;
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

static void hidden_pill_rect(float ax, float ay, float aw, float ah, SDL_FRect *out)
{
	float pw = aw < 560.0f ? (aw - 32.0f) : 520.0f;
	out->w = pw;
	out->h = 32.0f;
	out->x = ax + (aw - pw) * 0.5f;
	out->y = ay + ah - 42.0f;
}

static void compute_grid_card_rect(int idx, int count, float area_x, float area_y, float area_w, float area_h, SDL_FRect *out)
{
	int cols = 2, rows = 1;
	float gap = 22.0f;
	float max_cw = 520.0f;
	float cw, ch, total_w, total_h, start_x, start_y;
	int col, row;

	if (count <= 2)      { cols = count > 0 ? count : 1; rows = 1; max_cw = 520.0f; }
	else if (count == 3) { cols = 3; rows = 1; max_cw = 370.0f; }
	else if (count == 4) { cols = 2; rows = 2; max_cw = 490.0f; }
	else if (count <= 6) { cols = 3; rows = 2; max_cw = 370.0f; }
	else                 { cols = 4; rows = 2; max_cw = 288.0f; }

	cw = (area_w - gap * (float)(cols + 1)) / (float)cols;
	if (cw > max_cw) cw = max_cw;
	ch = (rows == 1) ? 400.0f : ((area_h - gap * (float)(rows + 1)) / (float)rows);
	if (rows == 1 && ch > area_h - 32.0f) ch = area_h - 32.0f;
	if (rows == 2 && ch > 268.0f) ch = 268.0f;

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

static void render_card_status_pill(struct fs_app *app, int ed_idx, float x, float y, unsigned char ar, unsigned char ag, unsigned char ab)
{
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	const char *pill = r->installed ? "READY" : (ed->is_external ? "UNINSTALLED" : "SETUP MAPS");
	unsigned char pr = r->installed ? 16 : 245;
	unsigned char pg = r->installed ? 185 : 158;
	unsigned char pb = r->installed ? 129 : 11;
	if (ed->is_external && !r->installed) { pr = 148; pg = 163; pb = 184; }
	if (r->update_available) { pill = "UPDATE READY"; pr = ar; pg = ag; pb = ab; }
	fs_art_draw_pill(&app->art, x, y, 108.0f, 22.0f, pill, 10, 15, 25, 228, pr, pg, pb, 215, pr, pg, pb, 1, 10);
}

static void render_edition_card(struct fs_app *app, int vis_pos, float x, float y, float w, float h, int selected, int compact)
{
	int ed_idx = app->vis_indices[vis_pos];
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	unsigned char ar, ag, ab;
	int hov = pt_in(app->mx, app->my, x, y, w, h);
	int has_cta = (h >= 210.0f);
	float title_y = has_cta ? (y + h - (compact ? 94.0f : 102.0f)) : (y + h - 56.0f);
	float sub_y = title_y + (compact ? 22.0f : 27.0f);

	fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
	fs_art_draw_shadow(&app->art, x, y, w, h, (selected || hov) ? 14.0f : 9.0f, 12.0f, (selected || hov) ? 155 : 95);
	fs_art_draw_rounded_box(&app->art, x, y, w, h, 12.0f, 9, 13, 22, 245);

	if (app->art.card_art[ed_idx])
	{
		fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx],
			x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, 11.0f,
			255, 255, 255, (selected || hov) ? 255 : 230);
	}

	/* Top vignette & deep bottom glass scrim for crystal-clear typography */
	fs_art_draw_vgrad(&app->art, x + 2.0f, y + 2.0f, w - 4.0f, 52.0f, 6, 10, 18, 150, 0);
	fs_art_draw_vgrad(&app->art, x + 2.0f, y + h * 0.34f, w - 4.0f, h * 0.65f, 6, 10, 18, 12, 244);

	if (selected || hov)
	{
		fs_art_draw_rounded_outline(&app->art, x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, 14.0f, ar, ag, ab, 72);
		fs_art_draw_rounded_outline(&app->art, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, 13.0f, ar, ag, ab, 130);
	}
	fs_art_draw_rounded_outline(&app->art, x, y, w, h, 12.0f,
		(selected || hov) ? ar : 64, (selected || hov) ? ag : 86, (selected || hov) ? ab : 118,
		(selected || hov) ? 240 : 175);

	render_card_status_pill(app, ed_idx, x + 12.0f, y + 12.0f, ar, ag, ab);
	if (ed->is_external)
	{
		fs_art_draw_pill(&app->art, x + w - 122.0f, y + 12.0f, 110.0f, 22.0f, "EXTERNAL CLIENT",
			12, 18, 28, 224, 148, 163, 184, 185, 210, 220, 232, 0, 10);
	}

	fs_art_draw_text(&app->art, FS_FONT_BOLD, ed->title, x + 16.0f, title_y, compact ? 15 : 20, 248, 251, 255, 255, w - 32.0f);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle, x + 16.0f, sub_y, compact ? 11 : 13, 198, 212, 232, 255, w - 32.0f);

	if (has_cta)
	{
		float by = y + h - 46.0f;
		const char *cta = r->installed ? "LAUNCH EDITION" : (ed->is_external ? "INSTALL CLIENT" : "SETUP CONTENT");
		fs_art_button(&app->art, x + 14.0f, by, w - 28.0f, 34.0f, cta, hov, selected, ar, ag, ab, compact ? 12 : 13);
	}
}

static void render_hidden_editions_pill(struct fs_app *app, float ax, float ay, float aw, float ah)
{
	int hidden = FS_EDITION_COUNT - app->vis_count;
	SDL_FRect rc;
	char msg[128];
	int hov;
	if (hidden <= 0) return;
	hidden_pill_rect(ax, ay, aw, ah, &rc);
	hov = pt_in(app->mx, app->my, rc.x, rc.y, rc.w, rc.h);
	snprintf(msg, sizeof(msg), "+ %d MORE EDITIONS (OPENFORGE & EXTERNAL)  -  OPEN CONTENT SETUP", hidden);
	fs_art_pill_button(&app->art, rc.x, rc.y, rc.w, rc.h, msg, hov, 0, 56, 189, 248, 11);
}

static void render_main_grid(struct fs_app *app, float ax, float ay, float aw, float ah)
{
	float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (ah - 48.0f) : ah;
	int i;
	for (i = 0; i < app->vis_count; i++)
	{
		SDL_FRect rc;
		compute_grid_card_rect(i, app->vis_count, ax, ay, aw, eff_h, &rc);
		render_edition_card(app, i, rc.x, rc.y, rc.w, rc.h, i == app->selected_vis, app->vis_count >= 5);
	}
	render_hidden_editions_pill(app, ax, ay, aw, ah);
}

static void render_main_vertical(struct fs_app *app, float ax, float ay, float aw, float ah)
{
	float list_w = aw * 0.36f;
	float det_x = ax + list_w + 22.0f;
	float det_w = aw - list_w - 46.0f;
	float list_x = ax + 24.0f;
	float row_h = 68.0f;
	int i;

	/* Vertical list clamp */
	{
		int max_rows = (int)((ah - 56.0f) / (row_h + 8.0f));
		if (max_rows < 1) max_rows = 1;
		if (app->selected_vis < app->vert_scroll) app->vert_scroll = app->selected_vis;
		if (app->selected_vis >= app->vert_scroll + max_rows) app->vert_scroll = app->selected_vis - max_rows + 1;
		if (app->vert_scroll < 0) app->vert_scroll = 0;
	}
	fs_art_draw_glass_panel(&app->art, list_x, ay + 18.0f, list_w - 16.0f, ah - 36.0f, 12.0f, 10, 15, 26, 228, 48, 66, 94, 180, 0);
	for (i = 0; i < app->vis_count; i++)
	{
		int ed_idx = app->vis_indices[i];
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &app->rt[ed_idx];
		float ry = ay + 28.0f + (float)(i - app->vert_scroll) * (row_h + 8.0f);
		unsigned char ar, ag, ab;
		int sel = (i == app->selected_vis);
		int hov;
		if (ry < ay + 20.0f || ry + row_h > ay + ah - 18.0f) continue;

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		hov = pt_in(app->mx, app->my, list_x + 10.0f, ry, list_w - 36.0f, row_h);
		fs_art_draw_glass_panel(&app->art, list_x + 10.0f, ry, list_w - 36.0f, row_h, 10.0f,
			sel ? 24 : (hov ? 20 : 15), sel ? 35 : (hov ? 29 : 22), sel ? 54 : (hov ? 44 : 35), 240,
			(sel || hov) ? ar : 48, (sel || hov) ? ag : 64, (sel || hov) ? ab : 88,
			(sel || hov) ? 240 : 160, sel);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx], list_x + 17.0f, ry + 8.0f, 92.0f, 52.0f, 6.0f, 255, 255, 255, 255);
		}
		fs_art_draw_text(&app->art, FS_FONT_BOLD, ed->title, list_x + 120.0f, ry + 11.0f, 14, 244, 248, 255, 255, list_w - 168.0f);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, r->status_label, list_x + 120.0f, ry + 34.0f, 12, ar, ag, ab, 255, list_w - 168.0f);
	}

	/* Right detail panel */
	if (app->selected_vis >= 0 && app->selected_vis < app->vis_count)
	{
		int ed_idx = app->vis_indices[app->selected_vis];
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &app->rt[ed_idx];
		unsigned char ar, ag, ab;
		float det_y = ay + 18.0f, det_h = ah - 36.0f;
		SDL_FRect hero_rc = { det_x + 18.0f, det_y + 18.0f, det_w - 36.0f, (det_h - 36.0f) * 0.56f };
		char meta[256];

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_glass_panel(&app->art, det_x, det_y, det_w, det_h, 14.0f, 11, 17, 29, 240, ar, ag, ab, 210, 1);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx], hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 10.0f, 255, 255, 255, 255);
			fs_art_draw_vgrad(&app->art, hero_rc.x, hero_rc.y + hero_rc.h * 0.55f, hero_rc.w, hero_rc.h * 0.45f, 10, 15, 26, 0, 225);
			fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 10.0f, ar, ag, ab, 140);
		}
		render_card_status_pill(app, ed_idx, det_x + 30.0f, det_y + 30.0f, ar, ag, ab);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, ed->title, det_x + 20.0f, hero_rc.y + hero_rc.h + 14.0f, 24, 246, 250, 255, 255, det_w - 40.0f);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle, det_x + 20.0f, hero_rc.y + hero_rc.h + 46.0f, 15, 190, 204, 224, 255, det_w - 40.0f);
		snprintf(meta, sizeof(meta), "Directory: %s\\%s   |   Version: %s   |   %s",
			app->suite_root, ed->install_subdir,
			r->installed_version[0] ? r->installed_version : FABERSUITE_VERSION_STRING,
			ed->is_external ? "External Client (Zero Stat Scoring)"
				: (ed_idx == FS_ED_XBOX ? "Display-Only Presence (Zero Stats)" : "FaberLive Telemetry Enabled"));
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, meta, det_x + 20.0f, hero_rc.y + hero_rc.h + 74.0f, 13, ar, ag, ab, 255, det_w - 40.0f);
		fs_art_button(&app->art, det_x + 20.0f, det_y + det_h - 58.0f, 240.0f, 40.0f,
			r->installed ? "LAUNCH EDITION" : "OPEN CONTENT SETUP",
			pt_in(app->mx, app->my, det_x + 20.0f, det_y + det_h - 58.0f, 240.0f, 40.0f), 1, ar, ag, ab, 14);
	}
}

static void render_main_horizontal(struct fs_app *app, float ax, float ay, float aw, float ah)
{
	float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (ah - 48.0f) : ah;
	float cw = aw < 950.0f ? 360.0f : 440.0f;
	float ch = aw < 950.0f ? 365.0f : 395.0f;
	float cx = ax + (aw - cw) * 0.5f;
	float cy = ay + (eff_h - ch) * 0.42f;
	float side_w = aw < 950.0f ? 210.0f : 275.0f;
	float side_h = aw < 950.0f ? 240.0f : 275.0f;
	float side_y = ay + (eff_h - side_h) * 0.42f;
	SDL_Rect clip = { (int)ax, (int)ay, (int)aw, (int)ah };
	int i;

	SDL_SetRenderClipRect(app->renderer, &clip);
	if (app->selected_vis > 0)
		render_edition_card(app, app->selected_vis - 1, cx - side_w - 28.0f, side_y, side_w, side_h, 0, 1);
	if (app->selected_vis + 1 < app->vis_count)
		render_edition_card(app, app->selected_vis + 1, cx + cw + 28.0f, side_y, side_w, side_h, 0, 1);
	render_edition_card(app, app->selected_vis, cx, cy, cw, ch, 1, 0);

	/* Left / Right glass chevron pills */
	fs_art_pill_button(&app->art, ax + 16.0f, cy + ch * 0.5f - 22.0f, 44.0f, 44.0f, "<",
		pt_in(app->mx, app->my, ax + 16.0f, cy + ch * 0.5f - 22.0f, 44.0f, 44.0f), 0, 56, 189, 248, 18);
	fs_art_pill_button(&app->art, ax + aw - 60.0f, cy + ch * 0.5f - 22.0f, 44.0f, 44.0f, ">",
		pt_in(app->mx, app->my, ax + aw - 60.0f, cy + ch * 0.5f - 22.0f, 44.0f, 44.0f), 0, 56, 189, 248, 18);
	SDL_SetRenderClipRect(app->renderer, NULL);

	/* Capsule pagination indicators */
	{
		float gap = 8.0f;
		float total = 0.0f;
		float dx, dy = cy + ch + 18.0f;
		for (i = 0; i < app->vis_count; i++)
			total += (i == app->selected_vis ? 26.0f : 10.0f) + (i + 1 < app->vis_count ? gap : 0.0f);
		dx = ax + (aw - total) * 0.5f;
		for (i = 0; i < app->vis_count; i++)
		{
			float dw = (i == app->selected_vis) ? 26.0f : 10.0f;
			unsigned char ar, ag, ab;
			fs_art_edition_accent(app->vis_indices[i], &ar, &ag, &ab);
			fs_art_draw_rounded_box(&app->art, dx, dy, dw, 8.0f, 4.0f,
				i == app->selected_vis ? ar : 64,
				i == app->selected_vis ? ag : 82,
				i == app->selected_vis ? ab : 108,
				i == app->selected_vis ? 255 : 210);
			dx += dw + gap;
		}
	}
	render_hidden_editions_pill(app, ax, ay, aw, ah);
}

static void render_social_drawer(struct fs_app *app, float x, float y, float w, float h)
{
	int i;
	float pad = 14.0f;
	float room_y = y + 66.0f;
	float friends_y = y + 162.0f;
	float chat_y = y + 318.0f;
	float input_y = y + h - 46.0f;
	char head[96];

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f, 9, 13, 24, 244, 56, 189, 248, 205, 1);
	snprintf(head, sizeof(head), "FABERLIVE  |  %s", app->live.friend_code);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, head, x + pad, y + 12.0f, 16, 245, 166, 35, 255, w - 60.0f);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, app->live.status_banner, x + pad, y + 36.0f, 12, 148, 163, 184, 255, w - 28.0f);

	/* Multi-room selector pills (3x3 grid) */
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(i);
		int col = i % 3, row = i / 3;
		float pw = (w - pad * 2.0f - 12.0f) / 3.0f;
		float px = x + pad + (float)col * (pw + 6.0f);
		float py = room_y + (float)row * 28.0f;
		fs_art_pill_button(&app->art, px, py, pw, 24.0f, rm->label,
			pt_in(app->mx, app->my, px, py, pw, 24.0f),
			i == app->live.selected_room, 56, 189, 248, 11);
	}

	/* Online Roster with [GAME] badges */
	fs_art_draw_glass_panel(&app->art, x + pad, friends_y, w - pad * 2.0f, 146.0f, 10.0f, 13, 19, 32, 230, 48, 66, 94, 180, 0);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "ONLINE SPARTANS", x + pad + 10.0f, friends_y + 8.0f, 12, 56, 189, 248, 255, w - 48.0f);
	if (app->live.online_player_count == 0)
	{
		char self_line[128];
		snprintf(self_line, sizeof(self_line), "%s  [FABERSUITE]  %s", app->live.gamertag, app->live.game_detail);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, self_line, x + pad + 10.0f, friends_y + 32.0f, 12, 226, 234, 244, 255, w - 48.0f);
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
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, row_txt, x + pad + 10.0f, friends_y + 30.0f + (float)i * 21.0f, 12, 226, 234, 244, 255, w - 48.0f);
		}
	}

	/* Room chat log */
	fs_art_draw_glass_panel(&app->art, x + pad, chat_y, w - pad * 2.0f, input_y - chat_y - 10.0f, 10.0f, 13, 19, 32, 230, 48, 66, 94, 180, 0);
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(app->live.selected_room);
		char hdr[80];
		int y_off = 32;
		int max_rows = (int)((input_y - chat_y - 50.0f) / 20.0f);
		int start = app->live.message_count > max_rows ? app->live.message_count - max_rows : 0;
		snprintf(hdr, sizeof(hdr), "ROOM %s", rm->label);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, hdr, x + pad + 10.0f, chat_y + 8.0f, 12, 245, 166, 35, 255, w - 48.0f);
		if (app->live.message_count == 0)
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, "No messages in this room yet. Type below to send!", x + pad + 10.0f, chat_y + 34.0f, 12, 148, 163, 184, 255, w - 48.0f);
		for (i = start; i < app->live.message_count; i++)
		{
			char line[260];
			snprintf(line, sizeof(line), "%s: %s", app->live.messages[i].sender_name, app->live.messages[i].body);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, line, x + pad + 10.0f, chat_y + (float)y_off, 12, 230, 236, 246, 255, w - 48.0f);
			y_off += 20;
		}
	}

	/* Input box */
	fs_art_draw_glass_panel(&app->art, x + pad, input_y, w - pad * 2.0f - 66.0f, 32.0f, 8.0f, 16, 23, 36, 245, 56, 189, 248, 180, 0);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR,
		app->chat_input[0] ? app->chat_input : "Type chat message (Enter)...",
		x + pad + 10.0f, input_y + 7.0f, 13,
		app->chat_input[0] ? 242 : 120, app->chat_input[0] ? 248 : 136, app->chat_input[0] ? 255 : 158, 255, w - pad * 2.0f - 84.0f);
	fs_art_button(&app->art, x + w - pad - 60.0f, input_y, 60.0f, 32.0f, "SEND",
		pt_in(app->mx, app->my, x + w - pad - 60.0f, input_y, 60.0f, 32.0f), 1, 245, 166, 35, 12);
}

static void render_credits_modal(struct fs_app *app, float x, float y, float w, float h)
{
	int tcount = fs_credits_tab_count();
	int ecount;
	int i;
	float pad = 20.0f;
	float tw;

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f, 9, 13, 24, 246, 245, 166, 35, 190, 1);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "FABERSUITE CREDITS & UPSTREAM ATTRIBUTION", x + pad, y + 14.0f, 20, 245, 166, 35, 255, w - 220.0f);
	fs_art_pill_button(&app->art, x + w - pad - 116.0f, y + 13.0f, 116.0f, 28.0f, "CLOSE [ESC]",
		pt_in(app->mx, app->my, x + w - pad - 116.0f, y + 13.0f, 116.0f, 28.0f), 0, 245, 166, 35, 11);

	tw = (w - pad * 2.0f - (float)(tcount - 1) * 8.0f) / (float)(tcount > 0 ? tcount : 1);
	for (i = 0; i < tcount; i++)
	{
		float tx = x + pad + (float)i * (tw + 8.0f);
		fs_art_pill_button(&app->art, tx, y + 52.0f, tw, 32.0f, fs_credits_tab_title(i),
			pt_in(app->mx, app->my, tx, y + 52.0f, tw, 32.0f),
			i == app->credits.tab, 245, 166, 35, 12);
	}

	ecount = fs_credits_entry_count(app->credits.tab);
	{
		float list_y = y + 98.0f;
		float card_h = 84.0f;
		int max_vis = (int)((h - 140.0f) / (card_h + 10.0f));
		int start = app->credits.scroll;
		if (start > ecount - max_vis) start = ecount - max_vis;
		if (start < 0) start = 0;

		for (i = start; i < ecount && (i - start) < max_vis; i++)
		{
			const struct fs_credit_entry *ce = fs_credits_entry_get(app->credits.tab, i);
			float cy = list_y + (float)(i - start) * (card_h + 10.0f);
			float cw = w - pad * 2.0f;
			char line2[256];
			if (!ce) continue;
			fs_art_draw_glass_panel(&app->art, x + pad, cy, cw, card_h, 10.0f, 14, 20, 34, 236, 52, 72, 104, 190, 0);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, ce->component, x + pad + 12.0f, cy + 8.0f, 15, 244, 248, 255, 255, cw - 240.0f);
			fs_art_draw_pill(&app->art, x + pad + cw - 196.0f, cy + 8.0f, 184.0f, 22.0f, ce->license,
				12, 18, 28, 228, 56, 189, 248, 175, 125, 211, 252, 1, 11);
			snprintf(line2, sizeof(line2), "Chain: %s  |  Author: %s", ce->chain, ce->author);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, line2, x + pad + 12.0f, cy + 32.0f, 12, 245, 166, 35, 255, cw - 24.0f);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, ce->notes, x + pad + 12.0f, cy + 53.0f, 12, 182, 196, 216, 255, cw - 134.0f);
			if (ce->url && ce->url[0])
				fs_art_pill_button(&app->art, x + pad + cw - 110.0f, cy + 44.0f, 98.0f, 28.0f, "COPY URL",
					pt_in(app->mx, app->my, x + pad + cw - 110.0f, cy + 44.0f, 98.0f, 28.0f), 0, 56, 189, 248, 11);
		}
	}
}

static void render_frame(struct fs_app *app)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	float top_h = 68.0f;
	float bot_h = 36.0f;
	float body_w = app->social_open ? (w - 392.0f) : w;
	float body_h = h - top_h - bot_h;
	char maps_hint[640];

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
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, top_h, 8, 13, 24, 234);
	fs_art_fill_rect(app->renderer, 0.0f, top_h - 1.0f, w, 1.0f, 56, 189, 248, 125);
	fs_art_draw_vgrad(&app->art, 0.0f, top_h, w, 12.0f, 0, 0, 0, 110, 0);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, "FABERSUITE", 20.0f, 11.0f, 22, 248, 251, 255, 255, 165.0f);
	fs_art_draw_pill(&app->art, 164.0f, 14.0f, 64.0f, 20.0f, "v" FABERSUITE_VERSION_STRING,
		18, 32, 52, 235, 245, 166, 35, 210, 250, 190, 75, 1, 10);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, "MULTI-EDITION HUB  //  UNIFIED LAUNCHER", 20.0f, 40.0f, 11, 165, 184, 210, 255, 280.0f);

	/* Center Segmented Glass Layout Switcher */
	{
		float sx = w * 0.5f - 166.0f;
		const char *lbl[3] = { "GRID", "VERTICAL", "CAROUSEL" };
		int i;
		fs_art_draw_glass_panel(&app->art, sx, 13.0f, 332.0f, 42.0f, 11.0f, 11, 17, 30, 235, 48, 68, 98, 190, 0);
		for (i = 0; i < 3; i++)
		{
			float bx = sx + 6.0f + (float)i * 108.0f;
			fs_art_button(&app->art, bx, 18.0f, 104.0f, 32.0f, lbl[i],
				pt_in(app->mx, app->my, bx, 18.0f, 104.0f, 32.0f),
				app->cfg.layout == i, 56, 189, 248, 12);
		}
	}

	/* Right Top Bar Action Pills */
	{
		char live_lbl[32];
		snprintf(live_lbl, sizeof(live_lbl), "[F10] LIVE (%d)", app->live.online_count);
		fs_art_pill_button(&app->art, w - 474.0f, 17.0f, 112.0f, 34.0f, live_lbl,
			pt_in(app->mx, app->my, w - 474.0f, 17.0f, 112.0f, 34.0f), app->social_open, 56, 189, 248, 11);
		fs_art_pill_button(&app->art, w - 354.0f, 17.0f, 94.0f, 34.0f, "[F1] GUIDE",
			pt_in(app->mx, app->my, w - 354.0f, 17.0f, 94.0f, 34.0f), fs_faberlive_guide_is_open(), 245, 166, 35, 11);
		fs_art_pill_button(&app->art, w - 252.0f, 17.0f, 130.0f, 34.0f, "CONTENT SETUP",
			pt_in(app->mx, app->my, w - 252.0f, 17.0f, 130.0f, 34.0f), app->screen == FS_SCREEN_SETUP, 34, 197, 94, 11);
		fs_art_pill_button(&app->art, w - 114.0f, 17.0f, 94.0f, 34.0f, "CREDITS",
			pt_in(app->mx, app->my, w - 114.0f, 17.0f, 94.0f, 34.0f), app->screen == FS_SCREEN_CREDITS, 245, 166, 35, 11);
	}

	/* Main body */
	if (app->cfg.layout == FS_LAYOUT_VERTICAL)
		render_main_vertical(app, 0.0f, top_h, body_w, body_h);
	else if (app->cfg.layout == FS_LAYOUT_HORIZONTAL)
		render_main_horizontal(app, 0.0f, top_h, body_w, body_h);
	else
		render_main_grid(app, 0.0f, top_h, body_w, body_h);

	/* Drawers & Modals */
	if (app->social_open)
		render_social_drawer(app, w - 388.0f, top_h + 8.0f, 380.0f, body_h - 16.0f);
	if (app->screen == FS_SCREEN_SETUP)
	{
		fs_art_fill_rect(app->renderer, 0.0f, top_h, w, body_h, 4, 7, 14, 165);
		fs_setup_render(&app->art, &app->setup, 56.0f, top_h + 16.0f, w - 112.0f, body_h - 32.0f, app->mx, app->my, app->suite_root, &app->cfg, app->rt);
	}
	if (app->screen == FS_SCREEN_CREDITS)
	{
		fs_art_fill_rect(app->renderer, 0.0f, top_h, w, body_h, 4, 7, 14, 165);
		render_credits_modal(app, 72.0f, top_h + 18.0f, w - 144.0f, body_h - 36.0f);
	}

	/* Bottom Bar */
	fs_art_fill_rect(app->renderer, 0.0f, h - bot_h, w, bot_h, 8, 13, 24, 240);
	fs_art_fill_rect(app->renderer, 0.0f, h - bot_h, w, 1.0f, 56, 189, 248, 85);
	snprintf(maps_hint, sizeof(maps_hint), "Shared GAME MAPS: %s\\%s   |   Visible Editions: %d/%d   |   [TAB] Layout   [ENTER] Launch",
		app->suite_root, app->cfg.maps_dir, app->vis_count, FS_EDITION_COUNT);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, maps_hint, 18.0f, h - bot_h + 9.0f, 12, 162, 178, 200, 255, w - 360.0f);

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, w - 420.0f, h - bot_h + 5.0f, 404.0f, 26.0f, app->toast,
			16, 24, 40, 238, 245, 166, 35, 200, 250, 190, 75, 1, 11);
	}

	SDL_RenderPresent(app->renderer);
}

static void handle_mouse_click(struct fs_app *app, float mx, float my)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	float top_h = 68.0f;
	float bot_h = 36.0f;
	float body_w = app->social_open ? (w - 392.0f) : w;
	float body_h = h - top_h - bot_h;
	int i;

	app->mx = mx;
	app->my = my;

	/* Top Bar buttons */
	{
		float sx = w * 0.5f - 166.0f;
		for (i = 0; i < 3; i++)
		{
			if (pt_in(mx, my, sx + 6.0f + (float)i * 108.0f, 18.0f, 104.0f, 32.0f))
			{
				app->cfg.layout = i;
				fs_config_save(&app->cfg, app->toml_path);
				return;
			}
		}
		if (pt_in(mx, my, w - 474.0f, 17.0f, 112.0f, 34.0f))
		{
			app->social_open = !app->social_open;
			if (app->social_open) SDL_StartTextInput(app->window);
			else SDL_StopTextInput(app->window);
			return;
		}
		if (pt_in(mx, my, w - 354.0f, 17.0f, 94.0f, 34.0f))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			else fs_faberlive_guide_open(&app->live, app->window, 80, 74, app->win_w - 160, app->win_h - 114);
			return;
		}
		if (pt_in(mx, my, w - 252.0f, 17.0f, 130.0f, 34.0f))
		{
			app->screen = (app->screen == FS_SCREEN_SETUP) ? FS_SCREEN_MAIN : FS_SCREEN_SETUP;
			if (app->screen == FS_SCREEN_SETUP) fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
			return;
		}
		if (pt_in(mx, my, w - 114.0f, 17.0f, 94.0f, 34.0f))
		{
			app->screen = (app->screen == FS_SCREEN_CREDITS) ? FS_SCREEN_MAIN : FS_SCREEN_CREDITS;
			return;
		}
	}

	if (app->screen == FS_SCREEN_SETUP)
	{
		float sx = 56.0f, sy = top_h + 16.0f, sw = w - 112.0f, sh = body_h - 32.0f;
		if (!pt_in(mx, my, sx, sy, sw, sh) || pt_in(mx, my, sx + sw - 20.0f - 116.0f, sy + 13.0f, 116.0f, 28.0f))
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
		float x = 72.0f, y = top_h + 18.0f, mw = w - 144.0f, mh = body_h - 36.0f;
		float pad = 20.0f;
		int tcount = fs_credits_tab_count();
		float tw = (mw - pad * 2.0f - (float)(tcount - 1) * 8.0f) / (float)(tcount > 0 ? tcount : 1);
		int ecount;
		if (!pt_in(mx, my, x, y, mw, mh) || pt_in(mx, my, x + mw - pad - 116.0f, y + 13.0f, 116.0f, 28.0f))
		{
			app->screen = FS_SCREEN_MAIN;
			return;
		}
		for (i = 0; i < tcount; i++)
		{
			if (pt_in(mx, my, x + pad + (float)i * (tw + 8.0f), y + 52.0f, tw, 32.0f))
			{
				app->credits.tab = i;
				app->credits.scroll = 0;
				return;
			}
		}
		ecount = fs_credits_entry_count(app->credits.tab);
		{
			float list_y = y + 98.0f, card_h = 84.0f;
			int max_vis = (int)((mh - 140.0f) / (card_h + 10.0f));
			int start = app->credits.scroll;
			if (start > ecount - max_vis) start = ecount - max_vis;
			if (start < 0) start = 0;
			for (i = start; i < ecount && (i - start) < max_vis; i++)
			{
				const struct fs_credit_entry *ce = fs_credits_entry_get(app->credits.tab, i);
				float cy = list_y + (float)(i - start) * (card_h + 10.0f);
				float cw = mw - pad * 2.0f;
				if (ce && ce->url && ce->url[0] &&
					pt_in(mx, my, x + pad + cw - 110.0f, cy + 44.0f, 98.0f, 28.0f))
				{
					SDL_SetClipboardText(ce->url);
					show_toast(app, "Copied upstream URL to clipboard.");
					return;
				}
			}
		}
		return;
	}

	if (app->social_open && mx >= w - 388.0f)
	{
		float sx = w - 388.0f, sy = top_h + 8.0f, sw = 380.0f, sh = body_h - 16.0f, pad = 14.0f;
		float room_y = sy + 66.0f, input_y = sy + sh - 46.0f;
		for (i = 0; i < FS_ROOM_COUNT; i++)
		{
			int col = i % 3, row = i / 3;
			float pw = (sw - pad * 2.0f - 12.0f) / 3.0f;
			if (pt_in(mx, my, sx + pad + (float)col * (pw + 6.0f), room_y + (float)row * 28.0f, pw, 24.0f))
			{
				app->live.selected_room = i;
				fs_faberlive_poll_async(&app->live);
				return;
			}
		}
		if (pt_in(mx, my, sx + sw - pad - 60.0f, input_y, 60.0f, 32.0f) && app->chat_input[0])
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
		hidden_pill_rect(0.0f, top_h, body_w, body_h, &hrc);
		if (pt_in(mx, my, hrc.x, hrc.y, hrc.w, hrc.h))
		{
			app->screen = FS_SCREEN_SETUP;
			fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
			return;
		}
	}

	if (app->cfg.layout == FS_LAYOUT_GRID)
	{
		float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (body_h - 48.0f) : body_h;
		for (i = 0; i < app->vis_count; i++)
		{
			SDL_FRect rc;
			compute_grid_card_rect(i, app->vis_count, 0.0f, top_h, body_w, eff_h, &rc);
			if (pt_in(mx, my, rc.x, rc.y, rc.w, rc.h))
			{
				if (pt_in(mx, my, rc.x + 14.0f, rc.y + rc.h - 46.0f, rc.w - 28.0f, 34.0f) || app->selected_vis == i)
					launch_edition_index(app, i);
				else
					app->selected_vis = i;
				return;
			}
		}
	}
	else if (app->cfg.layout == FS_LAYOUT_VERTICAL)
	{
		float list_w = body_w * 0.36f, list_x = 24.0f, row_h = 68.0f;
		float det_x = list_w + 22.0f, det_y = top_h + 18.0f, det_h = body_h - 36.0f;
		for (i = 0; i < app->vis_count; i++)
		{
			float ry = top_h + 28.0f + (float)(i - app->vert_scroll) * (row_h + 8.0f);
			if (pt_in(mx, my, list_x + 10.0f, ry, list_w - 36.0f, row_h))
			{
				app->selected_vis = i;
				return;
			}
		}
		if (pt_in(mx, my, det_x + 20.0f, det_y + det_h - 58.0f, 240.0f, 40.0f))
			launch_edition_index(app, app->selected_vis);
	}
	else if (app->cfg.layout == FS_LAYOUT_HORIZONTAL)
	{
		float eff_h = (app->vis_count < FS_EDITION_COUNT) ? (body_h - 48.0f) : body_h;
		float cw = body_w < 950.0f ? 360.0f : 440.0f, ch = body_w < 950.0f ? 365.0f : 395.0f;
		float cx = (body_w - cw) * 0.5f;
		float cy = top_h + (eff_h - ch) * 0.42f;
		float side_w = body_w < 950.0f ? 210.0f : 275.0f, side_h = body_w < 950.0f ? 240.0f : 275.0f;
		float side_y = top_h + (eff_h - side_h) * 0.42f;

		if (pt_in(mx, my, 16.0f, cy + ch * 0.5f - 22.0f, 44.0f, 44.0f) && app->selected_vis > 0)
			{ app->selected_vis--; return; }
		if (pt_in(mx, my, body_w - 60.0f, cy + ch * 0.5f - 22.0f, 44.0f, 44.0f) && app->selected_vis + 1 < app->vis_count)
			{ app->selected_vis++; return; }
		if (app->selected_vis > 0 && pt_in(mx, my, cx - side_w - 28.0f, side_y, side_w, side_h))
			{ app->selected_vis--; return; }
		if (app->selected_vis + 1 < app->vis_count && pt_in(mx, my, cx + cw + 28.0f, side_y, side_w, side_h))
			{ app->selected_vis++; return; }
		if (pt_in(mx, my, cx, cy, cw, ch))
			{ launch_edition_index(app, app->selected_vis); return; }
	}
}

int main(int argc, char **argv)
{
	struct fs_app *app;
	const char *dump_path = NULL;
	int cli_layout = -1, cli_screen = -1, cli_show_all = 0, cli_open_social = 0;
	int i, running = 1;
	SDL_Event ev;

	for (i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--dump-frame") == 0 && i + 1 < argc) dump_path = argv[++i];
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
	app->win_w = 1280;
	app->win_h = 720;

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
		dump_path ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE);
	if (!app->window) { free(app); SDL_Quit(); return 1; }

	app->renderer = SDL_CreateRenderer(app->window, NULL);
	if (!app->renderer) { SDL_DestroyWindow(app->window); free(app); SDL_Quit(); return 1; }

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
			else if (ev.type == SDL_EVENT_WINDOW_RESIZED)
			{
				app->win_w = ev.window.data1;
				app->win_h = ev.window.data2;
				fs_faberlive_guide_resize(80, 74, app->win_w - 160, app->win_h - 114, 1);
			}
			else if (ev.type == SDL_EVENT_MOUSE_MOTION)
			{
				app->mx = ev.motion.x;
				app->my = ev.motion.y;
			}
			else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT)
			{
				handle_mouse_click(app, ev.button.x, ev.button.y);
			}
			else if (ev.type == SDL_EVENT_MOUSE_WHEEL)
			{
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
