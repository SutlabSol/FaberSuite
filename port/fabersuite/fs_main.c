#include "fs_version.h"
#include "fs_config.h"
#include "fs_editions.h"
#include "fs_credits.h"
#include "fs_credits_generated.h"
#include "fs_faberlive.h"
#include "fs_cloud_saves.h"
#include "fs_cosmetics.h"
#include "fs_live_ui.h"
#include "fs_art.h"
#include "fs_setup.h"
#include "fs_updater.h"

#include <SDL3/SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <fcntl.h>
#include <windows.h>

__attribute__((constructor))
static void fs_win32_dll_startup(void)
{
	char exe[600], probe[600], dll_dir[600];
	char *slash;
	DWORD len = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe) - 1);
	_set_fmode(_O_BINARY);
	if (len == 0 || len >= sizeof(exe)) return;
	exe[len] = '\0';
	slash = strrchr(exe, '\\');
	if (!slash) slash = strrchr(exe, '/');
	if (!slash) return;
	*slash = '\0';
	snprintf(probe, sizeof(probe), "%s\\SDL3.dll", exe);
	if (GetFileAttributesA(probe) == INVALID_FILE_ATTRIBUTES)
	{
		snprintf(dll_dir, sizeof(dll_dir), "%s\\Suite\\FaberCE", exe);
		snprintf(probe, sizeof(probe), "%s\\SDL3.dll", dll_dir);
		if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
			SetDllDirectoryA(dll_dir);
	}
}
#endif

enum fs_active_screen
{
	FS_SCREEN_MAIN = 0,
	FS_SCREEN_SETUP = 1,
	FS_SCREEN_CREDITS = 2,
	FS_SCREEN_LIVE = 3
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

	struct fs_faberlive_state live;
	struct fs_cosmetics_ctx cosmetics;
	struct fs_live_ui_state live_ui;
	struct fs_art_ctx art;
	struct fs_setup_state setup;
	struct fs_credits_state credits;

	int preview_guide;
	int preview_setup_progress;
	int preview_overlay_ed;

	SDL_Gamepad *gamepads[4];
	int gamepad_count;
	int prev_gp_guide;
	int prev_gp_back_ls;

	int overlay_mode;
	int overlay_visible;
	int overlay_ed_idx;
	struct fs_game_session session;
	int saved_hub_x, saved_hub_y, saved_hub_w, saved_hub_h;
	int saved_hub_pos_valid;
	int prev_global_f10;
	int prev_global_shift_tab;
	unsigned long last_overlay_toggle_ms;
#ifdef _WIN32
	HANDLE ev_overlay_toggle;
	HANDLE ev_overlay_guide;
	unsigned long overlay_host_pid;
#endif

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

static void refresh_open_gamepads(struct fs_app *app)
{
	SDL_JoystickID *ids;
	int count = 0;
	int i;
	for (i = 0; i < app->gamepad_count; i++)
	{
		if (app->gamepads[i])
			SDL_CloseGamepad(app->gamepads[i]);
		app->gamepads[i] = NULL;
	}
	app->gamepad_count = 0;
	ids = SDL_GetGamepads(&count);
	if (!ids)
		return;
	for (i = 0; i < count && app->gamepad_count < 4; i++)
	{
		SDL_Gamepad *gp = SDL_OpenGamepad(ids[i]);
		if (gp)
			app->gamepads[app->gamepad_count++] = gp;
	}
	SDL_free(ids);
}

#ifdef _WIN32
static HWND fs_get_app_hwnd(SDL_Window *win)
{
	if (!win)
		return NULL;
	return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

static void fs_force_foreground_hwnd(HWND target)
{
	HWND fg;
	DWORD fg_tid, cur_tid;
	if (!target || !IsWindow(target))
		return;
	fg = GetForegroundWindow();
	fg_tid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
	cur_tid = GetCurrentThreadId();
	if (fg_tid && fg_tid != cur_tid)
		AttachThreadInput(cur_tid, fg_tid, TRUE);
	SetForegroundWindow(target);
	SetFocus(target);
	if (fg_tid && fg_tid != cur_tid)
		AttachThreadInput(cur_tid, fg_tid, FALSE);
}

static void overlay_apply_window_style(struct fs_app *app, int enable_overlay)
{
	HWND hwnd = fs_get_app_hwnd(app->window);
	if (enable_overlay)
	{
		HWND ghwnd = (HWND)fs_session_get_game_hwnd(&app->session);
		HMONITOR mon;
		MONITORINFO mi;
		int mx = 0, my = 0, mw = app->win_w, mh = app->win_h;
		if (!app->saved_hub_pos_valid)
		{
			SDL_GetWindowPosition(app->window, &app->saved_hub_x, &app->saved_hub_y);
			SDL_GetWindowSize(app->window, &app->saved_hub_w, &app->saved_hub_h);
			app->saved_hub_pos_valid = 1;
		}
		mon = MonitorFromWindow((ghwnd && IsWindow(ghwnd)) ? ghwnd : hwnd, MONITOR_DEFAULTTONEAREST);
		memset(&mi, 0, sizeof(mi));
		mi.cbSize = sizeof(mi);
		if (mon && GetMonitorInfoA(mon, &mi))
		{
			mx = (int)mi.rcMonitor.left;
			my = (int)mi.rcMonitor.top;
			mw = (int)(mi.rcMonitor.right - mi.rcMonitor.left);
			mh = (int)(mi.rcMonitor.bottom - mi.rcMonitor.top);
		}
		SDL_SetWindowBordered(app->window, false);
		SDL_SetWindowAlwaysOnTop(app->window, true);
		SDL_SetWindowPosition(app->window, mx, my);
		SDL_SetWindowSize(app->window, mw, mh);
		if (hwnd)
		{
			LONG_PTR ex = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
			SetWindowLongPtrA(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED | WS_EX_TOPMOST);
			SetLayeredWindowAttributes(hwnd, 0, 238, LWA_ALPHA);
			SetWindowPos(hwnd, HWND_TOPMOST, mx, my, mw, mh, SWP_NOACTIVATE | SWP_FRAMECHANGED);
		}
		{
			int pw = 0, ph = 0;
			if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
			{
				app->win_w = pw;
				app->win_h = ph;
			}
		}
	}
	else
	{
		if (hwnd)
		{
			LONG_PTR ex = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
			SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
			SetWindowLongPtrA(hwnd, GWL_EXSTYLE, ex & ~(LONG_PTR)(WS_EX_LAYERED | WS_EX_TOPMOST));
			SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
		}
		SDL_SetWindowAlwaysOnTop(app->window, false);
		SDL_SetWindowBordered(app->window, true);
		if (app->saved_hub_pos_valid)
		{
			SDL_SetWindowSize(app->window, app->saved_hub_w, app->saved_hub_h);
			SDL_SetWindowPosition(app->window, app->saved_hub_x, app->saved_hub_y);
			app->saved_hub_pos_valid = 0;
		}
		{
			int pw = 0, ph = 0;
			if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
			{
				app->win_w = pw;
				app->win_h = ph;
			}
		}
	}
}
#endif

static void guide_open_or_sync(struct fs_app *app, int do_open);

static void overlay_show(struct fs_app *app, int open_guide)
{
#ifdef _WIN32
	DWORD now = GetTickCount();
	if (now - app->last_overlay_toggle_ms < 180UL)
		return;
	app->last_overlay_toggle_ms = now;
#endif
	app->overlay_visible = 1;
	app->screen = FS_SCREEN_LIVE;
#ifdef _WIN32
	overlay_apply_window_style(app, 1);
#endif
	SDL_ShowWindow(app->window);
	SDL_RaiseWindow(app->window);
#ifdef _WIN32
	fs_force_foreground_hwnd(fs_get_app_hwnd(app->window));
#endif
	SDL_StartTextInput(app->window);
	fs_faberlive_poll_async(&app->live);
	if (!app->live_ui.overlay_is_external)
		fs_faberlive_refresh_stats_async(&app->live);
	if (open_guide)
		guide_open_or_sync(app, 1);
}

static void overlay_hide(struct fs_app *app)
{
#ifdef _WIN32
	app->last_overlay_toggle_ms = GetTickCount();
#endif
	if (fs_faberlive_guide_is_open())
		fs_faberlive_guide_close(&app->live);
	SDL_StopTextInput(app->window);
	app->overlay_visible = 0;
	SDL_HideWindow(app->window);
#ifdef _WIN32
	fs_force_foreground_hwnd((HWND)fs_session_get_game_hwnd(&app->session));
#endif
}

static void overlay_exit_to_hub(struct fs_app *app, int exited_ok, const char *err)
{
	int ended_ed = app->overlay_ed_idx;
	const struct fs_edition_desc *ed = fs_editions_get(ended_ed);
	int sync_scope = fs_cloud_scope_for_edition(ended_ed);

	if (fs_faberlive_guide_is_open())
		fs_faberlive_guide_close(&app->live);
	SDL_StopTextInput(app->window);

	app->overlay_mode = 0;
	app->overlay_visible = 0;
	app->overlay_ed_idx = -1;
	app->live.suppress_auto_heartbeat = 0;
	app->live_ui.overlay_active = 0;
	app->live_ui.overlay_ed_idx = -1;
	app->live_ui.overlay_is_external = 0;
	app->live_ui.overlay_game_title[0] = '\0';
	app->screen = FS_SCREEN_MAIN;

#ifdef _WIN32
	overlay_apply_window_style(app, 0);
#endif
	SDL_ShowWindow(app->window);
	SDL_RestoreWindow(app->window);
	SDL_RaiseWindow(app->window);

	fs_faberlive_set_presence(&app->live, "fabersuite", "In FaberSuite Hub", 0);
	if (exited_ok && sync_scope >= 0 && ed && !ed->is_external && app->live.account_signed_in)
	{
		fs_faberlive_cloud_push_scope_async(&app->live, sync_scope);
		fs_faberlive_cloud_push_scope_async(&app->live, FS_CLOUD_SCOPE_SUITE);
	}
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	rebuild_visible_list(app);

	if (!exited_ok && err && err[0])
		show_toast(app, err);
	else if (app->live.account_signed_in && sync_scope >= 0 && ed && !ed->is_external)
		show_toast(app, "Returned cleanly to FaberSuite Hub - syncing saves to HaloStats.cc...");
	else
		show_toast(app, "Returned cleanly to FaberSuite Hub.");
}

static void launch_edition_index(struct fs_app *app, int vis_pos)
{
	int ed_idx;
	const struct fs_edition_desc *ed;
	char err[256] = "";
	unsigned long host_pid = 0;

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
		if (ed_idx == FS_ED_SPV3)
			show_toast(app, "Missing SPV3 maps - use IMPORT SPV3 (.ZIP) or IMPORT SPV3 FOLDER in Content Setup.");
		else if (ed_idx == FS_ED_STUBBS)
			show_toast(app, "Missing Stubbs maps - use IMPORT STUBBS PC in Content Setup.");
		else
			show_toast(app, "Missing maps\\ui.map - use IMPORT MAPS FOLDER or IMPORT XBOX .ISO in Content Setup.");
		app->screen = FS_SCREEN_SETUP;
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}

	if (fs_faberlive_guide_is_open())
		fs_faberlive_guide_close(&app->live);
	if (app->live.cosmetics.dirty_local)
		fs_faberlive_cosmetics_save(&app->live);
	fs_faberlive_cloud_wait_idle(&app->live, 4000);
	fs_faberlive_set_presence(&app->live, ed->slug, ed->title, ed->is_external);

#ifdef _WIN32
	host_pid = ed->is_external ? 0UL : app->overlay_host_pid;
#endif
	if (!fs_session_start(&app->session, ed_idx, app->suite_root, &app->cfg, host_pid, err, sizeof(err)))
	{
		fs_faberlive_set_presence(&app->live, "fabersuite", "In FaberSuite Hub", 0);
		if (err[0]) show_toast(app, err);
		return;
	}

	app->overlay_mode = 1;
	app->overlay_visible = 0;
	app->overlay_ed_idx = ed_idx;
	app->live.suppress_auto_heartbeat = (ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_SPV3) ? 1 : 0;
	app->live_ui.overlay_active = 1;
	app->live_ui.overlay_ed_idx = ed_idx;
	app->live_ui.overlay_is_external = ed->is_external;
	snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ed->title);
#ifdef _WIN32
	if (app->ev_overlay_toggle) ResetEvent(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) ResetEvent(app->ev_overlay_guide);
#endif
	SDL_StopTextInput(app->window);
	SDL_HideWindow(app->window);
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
	SDL_FRect setup_modal, credits_modal, live_modal;
	SDL_FRect guide_modal, guide_hdr, guide_content;
	SDL_FRect btn_guide_back, btn_guide_reload, btn_guide_ext, btn_guide_close;
};

static void compute_chrome_metrics(float w, float h, struct fs_chrome_metrics *M)
{
	float s = compute_ui_scale(w, h);
	float btn_y, btn_h, gap;
	float total_right_w, cur_x;

	M->s = s;
	M->top_h = floorf(68.0f * s);
	M->bot_h = floorf(36.0f * s);
	M->social_w = 0.0f;
	M->body_w = w;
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

		M->live_modal.x = floorf(24.0f * s);
		M->live_modal.y = M->top_h + floorf(10.0f * s);
		M->live_modal.w = w - floorf(48.0f * s);
		M->live_modal.h = M->body_h - floorf(20.0f * s);

		M->guide_modal.x = floorf(42.0f * s);
		M->guide_modal.y = M->top_h + floorf(12.0f * s);
		M->guide_modal.w = w - floorf(84.0f * s);
		M->guide_modal.h = M->body_h - floorf(24.0f * s);

		M->guide_hdr.x = M->guide_modal.x;
		M->guide_hdr.y = M->guide_modal.y;
		M->guide_hdr.w = M->guide_modal.w;
		M->guide_hdr.h = floorf(46.0f * s);

		M->guide_content.x = M->guide_modal.x + floorf(8.0f * s);
		M->guide_content.y = M->guide_modal.y + M->guide_hdr.h + floorf(4.0f * s);
		M->guide_content.w = M->guide_modal.w - floorf(16.0f * s);
		M->guide_content.h = M->guide_modal.h - M->guide_hdr.h - floorf(12.0f * s);

		{
			float bh = floorf(30.0f * s);
			float by = M->guide_hdr.y + floorf((M->guide_hdr.h - bh) * 0.5f);
			float pgap = floorf(8.0f * s);
			float rx = M->guide_hdr.x + M->guide_hdr.w - floorf(14.0f * s);
			M->btn_guide_close.w = floorf(138.0f * s);  M->btn_guide_close.h = bh;  M->btn_guide_close.y = by;
			M->btn_guide_ext.w = floorf(116.0f * s);    M->btn_guide_ext.h = bh;    M->btn_guide_ext.y = by;
			M->btn_guide_reload.w = floorf(84.0f * s);  M->btn_guide_reload.h = bh; M->btn_guide_reload.y = by;
			M->btn_guide_back.w = floorf(78.0f * s);    M->btn_guide_back.h = bh;   M->btn_guide_back.y = by;
			rx -= M->btn_guide_close.w;  M->btn_guide_close.x = rx;  rx -= pgap;
			rx -= M->btn_guide_ext.w;    M->btn_guide_ext.x = rx;    rx -= pgap;
			rx -= M->btn_guide_reload.w; M->btn_guide_reload.x = rx; rx -= pgap;
			rx -= M->btn_guide_back.w;   M->btn_guide_back.x = rx;
		}
	}
}

static void guide_render_to_logical(struct fs_app *app, const SDL_FRect *rc, int *ox, int *oy, int *ow, int *oh)
{
	int lw = 0, lh = 0;
	if (app->window) SDL_GetWindowSize(app->window, &lw, &lh);
	if (lw > 0 && lh > 0 && app->win_w > 0 && app->win_h > 0)
	{
		*ox = (int)(rc->x * (float)lw / (float)app->win_w + 0.5f);
		*oy = (int)(rc->y * (float)lh / (float)app->win_h + 0.5f);
		*ow = (int)(rc->w * (float)lw / (float)app->win_w + 0.5f);
		*oh = (int)(rc->h * (float)lh / (float)app->win_h + 0.5f);
	}
	else
	{
		*ox = (int)(rc->x + 0.5f);
		*oy = (int)(rc->y + 0.5f);
		*ow = (int)(rc->w + 0.5f);
		*oh = (int)(rc->h + 0.5f);
	}
	if (*ow < 64) *ow = 64;
	if (*oh < 64) *oh = 64;
}

static void guide_open_or_sync(struct fs_app *app, int do_open)
{
	struct fs_chrome_metrics M;
	int lx = 0, ly = 0, lw = 0, lh = 0;
	compute_chrome_metrics((float)app->win_w, (float)app->win_h, &M);
	guide_render_to_logical(app, &M.guide_content, &lx, &ly, &lw, &lh);
	if (do_open)
		fs_faberlive_guide_open(&app->live, app->window, lx, ly, lw, lh);
	else
		fs_faberlive_guide_resize(lx, ly, lw, lh, 1);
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

static const char *edition_mode_badge(int ed_idx)
{
	switch (ed_idx)
	{
	case FS_ED_XBOX:            return "XBOX 2001";
	case FS_ED_FABERCE:         return "FORGE 0x4631";
	case FS_ED_OPENFORGE:       return "MAP STUDIO";
	case FS_ED_SPV3:            return "SPV3 NET v14";
	case FS_ED_STUBBS:          return "STUBBS NET v12";
	case FS_ED_OPENCE:          return "EXTERNAL";
	case FS_ED_CONTENT_EVOLVED: return "EXTERNAL";
	case FS_ED_CHUPATHINGY:     return "EXTERNAL";
	default:                    return "SUITE";
	}
}

static void cycle_launcher_theme(struct fs_app *app)
{
	char msg[96];
	app->cfg.theme = (app->cfg.theme + 1) % FS_THEME_COUNT;
	fs_art_set_theme(&app->art, app->cfg.theme);
	fs_config_save(&app->cfg, app->toml_path);
	snprintf(msg, sizeof(msg), "Theme switched to %s", fs_theme_display_name(app->cfg.theme));
	show_toast(app, msg);
}

static void render_card_status_pill(struct fs_app *app, int ed_idx, float x, float y, float cs, unsigned char ar, unsigned char ag, unsigned char ab)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	int ready = (r->exe_present && r->data_ready);
	const char *pill = ready ? "READY" : (!r->exe_present ? (ed->is_external ? "UNINSTALLED" : "MISSING EXE") : "SETUP MAPS");
	unsigned char pr = ready ? 34 : 245;
	unsigned char pg = ready ? 197 : 166;
	unsigned char pb = ready ? 94 : 35;
	if (ed->is_external && !r->exe_present) { pr = T->mut_r; pg = T->mut_g; pb = T->mut_b; }
	if (r->update_available) { pill = "UPDATE READY"; pr = ar; pg = ag; pb = ab; }
	fs_art_draw_pill(&app->art, x, y, 108.0f * cs, 22.0f * cs, pill,
		T->chrome_r, T->chrome_g, T->chrome_b, 230, pr, pg, pb, 215, pr, pg, pb, 1, sc_px(10.0f, cs));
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
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	int ed_idx = app->vis_indices[vis_pos];
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	unsigned char ar, ag, ab;
	int hov = pt_in(app->mx, app->my, x, y, w, h);
	float cs = clampf_val(h / 260.0f, 0.88f, 1.65f);
	int has_cta = (h >= 190.0f);
	float title_y = has_cta ? (y + h - (compact ? 94.0f : 102.0f) * cs) : (y + h - 56.0f * cs);
	float sub_y = title_y + (compact ? 23.0f : 27.0f) * cs;
	float rad = 11.0f * cs;
	int ready = (r->exe_present && r->data_ready);
	const char *badge = edition_mode_badge(ed_idx);
	float badge_w = 108.0f * cs;
	float pulse = 0.82f + 0.18f * sinf((float)app->art.frame_tick * 0.05f);

	fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
	fs_art_draw_shadow(&app->art, x, y, w, h, ((selected || hov) ? 14.0f : 9.0f) * cs, rad, (selected || hov) ? 160 : 95);
	fs_art_draw_rounded_box(&app->art, x, y, w, h, rad, T->chrome_r, T->chrome_g, T->chrome_b, 245);

	if (app->art.card_art[ed_idx])
	{
		fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx],
			x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, rad - 1.0f,
			255, 255, 255, (selected || hov) ? 255 : 232);
	}

	/* Top vignette, subtle hologram scanlines, & deep bottom themed scrim */
	fs_art_draw_vgrad(&app->art, x + 2.0f, y + 2.0f, w - 4.0f, 52.0f * cs, T->bg_r, T->bg_g, T->bg_b, 165, 0);
	fs_art_draw_vgrad(&app->art, x + 2.0f, y + h * 0.34f, w - 4.0f, h * 0.65f, T->bg_r, T->bg_g, T->bg_b, 14, 246);
	fs_art_draw_scanlines(&app->art, x + 2.0f, y + 4.0f, w - 4.0f, h - 8.0f, 4.0f, (selected || hov) ? 185 : 115);

	if (selected || hov)
	{
		unsigned char br_r = selected ? T->pri_r : ar;
		unsigned char br_g = selected ? T->pri_g : ag;
		unsigned char br_b = selected ? T->pri_b : ab;
		unsigned char ba = (unsigned char)(235.0f * pulse);
		fs_art_draw_rounded_outline(&app->art, x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, rad + 2.0f, ar, ag, ab, 78);
		fs_art_draw_rounded_outline(&app->art, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, rad + 1.0f, br_r, br_g, br_b, 145);
		fs_art_draw_visor_bar(&app->art, x + 16.0f * cs, y + 4.0f * cs, w - 32.0f * cs, 3.0f * cs, T->pri_r, T->pri_g, T->pri_b, ba);
		fs_art_draw_ce_brackets(&app->art, x + 4.0f * cs, y + 4.0f * cs, w - 8.0f * cs, h - 8.0f * cs, 16.0f * cs, 2.5f * cs, T->sec_r, T->sec_g, T->sec_b, ba);
	}
	fs_art_draw_rounded_outline(&app->art, x, y, w, h, rad,
		(selected || hov) ? ar : T->border_r, (selected || hov) ? ag : T->border_g, (selected || hov) ? ab : T->border_b,
		(selected || hov) ? 240 : 185);

	render_card_status_pill(app, ed_idx, x + 12.0f * cs, y + 12.0f * cs, cs, ar, ag, ab);
	fs_art_draw_pill(&app->art, x + w - badge_w - 12.0f * cs, y + 12.0f * cs, badge_w, 22.0f * cs, badge,
		T->chrome_r, T->chrome_g, T->chrome_b, 224,
		ed->is_external ? T->mut_r : T->pri_r, ed->is_external ? T->mut_g : T->pri_g, ed->is_external ? T->mut_b : T->pri_b, 190,
		T->sec_r, T->sec_g, T->sec_b, 1, sc_px(9.5f, cs));

	fs_art_draw_text(&app->art, FS_FONT_HALO, ed->title,
		x + 16.0f * cs, title_y, sc_px(compact ? 18.5f : 22.0f, cs), T->txt_r, T->txt_g, T->txt_b, 255, w - 32.0f * cs);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle,
		x + 16.0f * cs, sub_y, sc_px(compact ? 11.0f : 13.0f, cs), T->mut_r, T->mut_g, T->mut_b, 255, w - 32.0f * cs);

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
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	int hidden = FS_EDITION_COUNT - app->vis_count;
	SDL_FRect rc;
	char msg[128];
	int hov;
	if (hidden <= 0) return;
	hidden_pill_rect(ax, ay, aw, ah, s, &rc);
	hov = pt_in(app->mx, app->my, rc.x, rc.y, rc.w, rc.h);
	snprintf(msg, sizeof(msg), "+ %d MORE EDITIONS (OPENFORGE & EXTERNAL)  -  OPEN CONTENT SETUP", hidden);
	fs_art_pill_button(&app->art, rc.x, rc.y, rc.w, rc.h, msg, hov, 0, T->pri_r, T->pri_g, T->pri_b, sc_px(11.0f, s));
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
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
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
	fs_art_draw_glass_panel(&app->art, list_x, ay + 18.0f * s, list_w - 16.0f * s, ah - 36.0f * s, 12.0f * s,
		T->chrome_r, T->chrome_g, T->chrome_b, 232, T->border_r, T->border_g, T->border_b, 195, 0);
	fs_art_draw_ce_brackets(&app->art, list_x + 4.0f * s, ay + 22.0f * s, list_w - 24.0f * s, ah - 44.0f * s, 14.0f * s, 2.0f * s, T->pri_r, T->pri_g, T->pri_b, 140);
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
			sel ? T->surf_r : T->panel_r, sel ? T->surf_g : T->panel_g, sel ? T->surf_b : T->panel_b, 240,
			(sel || hov) ? ar : T->border_r, (sel || hov) ? ag : T->border_g, (sel || hov) ? ab : T->border_b,
			(sel || hov) ? 240 : 170, sel);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx],
				list_x + 17.0f * s, ry + 8.0f * s, 92.0f * s, 52.0f * s, 6.0f * s, 255, 255, 255, 255);
		}
		fs_art_draw_text(&app->art, FS_FONT_HALO, ed->title,
			list_x + 120.0f * s, ry + 11.0f * s, sc_px(18.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, list_w - 168.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, r->status_label,
			list_x + 120.0f * s, ry + 35.0f * s, sc_px(12.0f, s), ar, ag, ab, 255, list_w - 168.0f * s);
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
		fs_art_draw_glass_panel(&app->art, det_x, det_y, det_w, det_h, 14.0f * s,
			T->chrome_r, T->chrome_g, T->chrome_b, 240, T->pri_r, T->pri_g, T->pri_b, 215, 1);
		fs_art_draw_ce_brackets(&app->art, det_x + 6.0f * s, det_y + 6.0f * s, det_w - 12.0f * s, det_h - 12.0f * s, 18.0f * s, 2.5f * s, T->sec_r, T->sec_g, T->sec_b, 190);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx], hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 10.0f * s, 255, 255, 255, 255);
			fs_art_draw_vgrad(&app->art, hero_rc.x, hero_rc.y + hero_rc.h * 0.55f, hero_rc.w, hero_rc.h * 0.45f, T->bg_r, T->bg_g, T->bg_b, 0, 225);
			fs_art_draw_scanlines(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 4.0f, 150);
			fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 10.0f * s, ar, ag, ab, 150);
		}
		render_card_status_pill(app, ed_idx, det_x + 30.0f * s, det_y + 30.0f * s, s, ar, ag, ab);
		fs_art_draw_text(&app->art, FS_FONT_HALO, ed->title,
			det_x + 20.0f * s, hero_rc.y + hero_rc.h + 14.0f * s, sc_px(24.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle,
			det_x + 20.0f * s, hero_rc.y + hero_rc.h + 46.0f * s, sc_px(15.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, det_w - 40.0f * s);
		snprintf(meta, sizeof(meta), "Directory: %s\\%s   |   Version: %s   |   %s",
			app->suite_root, ed->install_subdir,
			r->installed_version[0] ? r->installed_version : FABERSUITE_VERSION_STRING,
			ed->is_external ? "External Client (Zero Stat Scoring)"
				: (ed_idx == FS_ED_XBOX ? "Display-Only Presence (Zero Stats)" : "FaberLive Telemetry Enabled"));
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, meta,
			det_x + 20.0f * s, hero_rc.y + hero_rc.h + 74.0f * s, sc_px(13.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, det_w - 40.0f * s);
		fs_art_button(&app->art, det_x + 20.0f * s, det_y + det_h - 58.0f * s, 240.0f * s, 40.0f * s,
			ready ? "LAUNCH EDITION" : "OPEN CONTENT SETUP",
			pt_in(app->mx, app->my, det_x + 20.0f * s, det_y + det_h - 58.0f * s, 240.0f * s, 40.0f * s), 1, ar, ag, ab, sc_px(14.0f, s));
	}
}

static void render_main_horizontal(struct fs_app *app, float ax, float ay, float aw, float ah, float s)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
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
		pt_in(app->mx, app->my, C.chev_lx, C.chev_ly, C.chev_sz, C.chev_sz), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(18.0f, s));
	fs_art_pill_button(&app->art, C.chev_rx, C.chev_ly, C.chev_sz, C.chev_sz, ">",
		pt_in(app->mx, app->my, C.chev_rx, C.chev_ly, C.chev_sz, C.chev_sz), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(18.0f, s));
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

static void render_credits_modal(struct fs_app *app, float x, float y, float w, float h, float s)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	int tcount = fs_credits_tab_count();
	int ecount;
	int i;
	float pad = 20.0f * s;
	float tw;

	fs_art_draw_glass_panel(&app->art, x, y, w, h, 14.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 246, T->pri_r, T->pri_g, T->pri_b, 205, 1);
	fs_art_draw_ce_brackets(&app->art, x + 6.0f * s, y + 6.0f * s, w - 12.0f * s, h - 12.0f * s, 18.0f * s, 2.0f * s, T->sec_r, T->sec_g, T->sec_b, 180);
	fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERSUITE CREDITS & ATTRIBUTION",
		x + pad, y + 12.0f * s, sc_px(22.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, w - 220.0f * s);
	fs_art_pill_button(&app->art, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s, "CLOSE [ESC]",
		pt_in(app->mx, app->my, x + w - pad - 116.0f * s, y + 13.0f * s, 116.0f * s, 28.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(11.0f, s));

	tw = (w - pad * 2.0f - (float)(tcount - 1) * (8.0f * s)) / (float)(tcount > 0 ? tcount : 1);
	for (i = 0; i < tcount; i++)
	{
		float tx = x + pad + (float)i * (tw + 8.0f * s);
		fs_art_pill_button(&app->art, tx, y + 52.0f * s, tw, 32.0f * s, fs_credits_tab_title(i),
			pt_in(app->mx, app->my, tx, y + 52.0f * s, tw, 32.0f * s),
			i == app->credits.tab, T->pri_r, T->pri_g, T->pri_b, sc_px(12.0f, s));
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
			fs_art_draw_glass_panel(&app->art, x + pad, cy, cw, card_h, 10.0f * s,
				T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 190, 0);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, ce->component,
				x + pad + 12.0f * s, cy + 8.0f * s, sc_px(15.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 240.0f * s);
			fs_art_draw_pill(&app->art, x + pad + cw - 196.0f * s, cy + 8.0f * s, 184.0f * s, 22.0f * s, ce->license,
				T->chrome_r, T->chrome_g, T->chrome_b, 228, T->pri_r, T->pri_g, T->pri_b, 185, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(11.0f, s));
			snprintf(line2, sizeof(line2), "Chain: %s  |  Author: %s", ce->chain, ce->author);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, line2,
				x + pad + 12.0f * s, cy + 32.0f * s, sc_px(12.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, cw - 24.0f * s);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, ce->notes,
				x + pad + 12.0f * s, cy + 53.0f * s, sc_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, cw - 134.0f * s);
			if (ce->url && ce->url[0])
				fs_art_pill_button(&app->art, x + pad + cw - 110.0f * s, cy + 44.0f * s, 98.0f * s, 28.0f * s, "COPY URL",
					pt_in(app->mx, app->my, x + pad + cw - 110.0f * s, cy + 44.0f * s, 98.0f * s, 28.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(11.0f, s));
		}
	}
}

static void render_guide_modal_chrome(struct fs_app *app, const struct fs_theme_palette *T,
	const struct fs_chrome_metrics *M, float w)
{
	int loading = fs_faberlive_guide_is_loading();
	int bpx = sc_px(10.5f, M->s);
	fs_art_fill_rect(app->renderer, 0.0f, M->top_h, w, M->body_h, T->bg_r, T->bg_g, T->bg_b, 196);
	fs_art_draw_glass_panel(&app->art, M->guide_modal.x, M->guide_modal.y, M->guide_modal.w, M->guide_modal.h,
		14.0f * M->s, T->chrome_r, T->chrome_g, T->chrome_b, 248, T->pri_r, T->pri_g, T->pri_b, 215, 1);
	fs_art_draw_ce_brackets(&app->art, M->guide_modal.x + 6.0f * M->s, M->guide_modal.y + 6.0f * M->s,
		M->guide_modal.w - 12.0f * M->s, M->guide_modal.h - 12.0f * M->s, 18.0f * M->s, 2.0f * M->s,
		T->sec_r, T->sec_g, T->sec_b, 185);
	fs_art_fill_rect(app->renderer, M->guide_hdr.x + 12.0f * M->s, M->guide_hdr.y + M->guide_hdr.h - 1.0f,
		M->guide_hdr.w - 24.0f * M->s, 1.5f, T->pri_r, T->pri_g, T->pri_b, 145);
	fs_art_draw_text(&app->art, FS_FONT_HALO, "HALOSTATS.CC  //  EMBEDDED WEB GUIDE",
		M->guide_hdr.x + 18.0f * M->s, M->guide_hdr.y + 11.0f * M->s, sc_px(18.0f, M->s),
		T->pri_r, T->pri_g, T->pri_b, 255, M->btn_guide_back.x - M->guide_hdr.x - (loading ? 130.0f : 28.0f) * M->s);
	if (loading)
	{
		fs_art_draw_pill(&app->art, M->btn_guide_back.x - 112.0f * M->s, M->guide_hdr.y + 12.0f * M->s,
			100.0f * M->s, 22.0f * M->s, "LOADING...",
			T->panel_r, T->panel_g, T->panel_b, 235, T->sec_r, T->sec_g, T->sec_b, 210,
			T->sec_r, T->sec_g, T->sec_b, 1, sc_px(10.0f, M->s));
	}
	fs_art_pill_button(&app->art, M->btn_guide_back.x, M->btn_guide_back.y, M->btn_guide_back.w, M->btn_guide_back.h, "< BACK",
		pt_in(app->mx, app->my, M->btn_guide_back.x, M->btn_guide_back.y, M->btn_guide_back.w, M->btn_guide_back.h),
		0, T->pri_r, T->pri_g, T->pri_b, bpx);
	fs_art_pill_button(&app->art, M->btn_guide_reload.x, M->btn_guide_reload.y, M->btn_guide_reload.w, M->btn_guide_reload.h, "RELOAD",
		pt_in(app->mx, app->my, M->btn_guide_reload.x, M->btn_guide_reload.y, M->btn_guide_reload.w, M->btn_guide_reload.h),
		0, T->pri_r, T->pri_g, T->pri_b, bpx);
	fs_art_pill_button(&app->art, M->btn_guide_ext.x, M->btn_guide_ext.y, M->btn_guide_ext.w, M->btn_guide_ext.h, "OPEN BROWSER",
		pt_in(app->mx, app->my, M->btn_guide_ext.x, M->btn_guide_ext.y, M->btn_guide_ext.w, M->btn_guide_ext.h),
		0, T->sec_r, T->sec_g, T->sec_b, bpx);
	fs_art_pill_button(&app->art, M->btn_guide_close.x, M->btn_guide_close.y, M->btn_guide_close.w, M->btn_guide_close.h, "CLOSE [ESC / F1]",
		pt_in(app->mx, app->my, M->btn_guide_close.x, M->btn_guide_close.y, M->btn_guide_close.w, M->btn_guide_close.h),
		0, 220, 48, 60, bpx);
	fs_art_draw_glass_panel(&app->art, M->guide_content.x, M->guide_content.y, M->guide_content.w, M->guide_content.h,
		8.0f * M->s, T->panel_r, T->panel_g, T->panel_b, 240, T->border_r, T->border_g, T->border_b, 160, 0);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR,
		"Embedded HaloStats.cc WebView2 surface  |  Use CLOSE [ESC / F1], press ESC / F1, or click outside this panel to return.",
		M->guide_content.x + 24.0f * M->s, M->guide_content.y + M->guide_content.h * 0.48f, sc_px(13.0f, M->s),
		T->mut_r, T->mut_g, T->mut_b, 255, M->guide_content.w - 48.0f * M->s);
}

static void compute_overlay_buttons(float w, const struct fs_chrome_metrics *M, int is_external,
	SDL_FRect *btn_guide, SDL_FRect *btn_hub, SDL_FRect *btn_resume)
{
	float bh = floorf(34.0f * M->s);
	float by = floorf((M->top_h - bh) * 0.5f);
	float gap = floorf(8.0f * M->s);
	float rx = w - floorf(18.0f * M->s);

	btn_resume->w = floorf(148.0f * M->s); btn_resume->h = bh; btn_resume->y = by;
	rx -= btn_resume->w; btn_resume->x = rx;

	if (!is_external)
	{
		rx -= gap;
		btn_hub->w = floorf(140.0f * M->s); btn_hub->h = bh; btn_hub->y = by;
		rx -= btn_hub->w; btn_hub->x = rx;
	}
	else
	{
		memset(btn_hub, 0, sizeof(*btn_hub));
	}

	rx -= gap;
	btn_guide->w = floorf(122.0f * M->s); btn_guide->h = bh; btn_guide->y = by;
	rx -= btn_guide->w; btn_guide->x = rx;
}

static void render_overlay_frame(struct fs_app *app)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	SDL_FRect btn_guide, btn_hub, btn_resume;
	char sub_txt[160], iso_lbl[64], theme_lbl[48];
	float th_w, badge_x;
	int apx;
	int is_ext = app->live_ui.overlay_is_external;

	compute_chrome_metrics(w, h, &M);
	compute_overlay_buttons(w, &M, is_ext, &btn_guide, &btn_hub, &btn_resume);
	apx = sc_px(11.0f, M.s);
	fs_art_begin_frame(&app->art);
	fs_cosmetics_begin_frame(&app->cosmetics);

	SDL_SetRenderDrawBlendMode(app->renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(app->renderer, T->bg_r, T->bg_g, T->bg_b, 206);
	SDL_RenderClear(app->renderer);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, h, 4.0f, 115);

	/* Overlay Header Bar */
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, M.top_h, T->chrome_r, T->chrome_g, T->chrome_b, 240);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, M.top_h, 3.0f, 175);
	fs_art_fill_rect(app->renderer, 0.0f, M.top_h - 2.0f, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 180);

	fs_art_draw_ring_emblem(&app->art, 30.0f * M.s, M.top_h * 0.5f, 15.0f * M.s,
		T->pri_r, T->pri_g, T->pri_b, T->sec_r, T->sec_g, T->sec_b);
	{
		int brand_px = sc_px(21.0f, M.s);
		float brand_w = (float)fs_art_measure_text(&app->art, FS_FONT_HALO, brand_px, "FABERLIVE OVERLAY");
		fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERLIVE OVERLAY",
			54.0f * M.s, 11.0f * M.s, brand_px, T->txt_r, T->txt_g, T->txt_b, 255, brand_w + 18.0f * M.s);
		badge_x = 54.0f * M.s + brand_w + 14.0f * M.s;
		snprintf(iso_lbl, sizeof(iso_lbl), "%s",
			is_ext ? "OVERLAY ONLY  |  STATS & SAVES ISOLATED" : "HALOSTATS + CLOUD SYNC ACTIVE");
		fs_art_draw_pill(&app->art, badge_x, 14.0f * M.s,
			is_ext ? 260.0f * M.s : 220.0f * M.s, 22.0f * M.s, iso_lbl,
			T->panel_r, T->panel_g, T->panel_b, 235,
			is_ext ? 245 : 34, is_ext ? 166 : 197, is_ext ? 35 : 94, 210,
			is_ext ? 245 : 34, is_ext ? 166 : 197, is_ext ? 35 : 94, 1, sc_px(10.0f, M.s));
	}
	snprintf(sub_txt, sizeof(sub_txt), "ACTIVE GAME: %s   //   XBOX 360-STYLE GUIDE OVERLAY",
		app->live_ui.overlay_game_title[0] ? app->live_ui.overlay_game_title : "Halo");
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, sub_txt,
		54.0f * M.s, 40.0f * M.s, sc_px(11.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, btn_guide.x - 66.0f * M.s);

	fs_art_pill_button(&app->art, btn_guide.x, btn_guide.y, btn_guide.w, btn_guide.h, "[F1] WEB GUIDE",
		pt_in(app->mx, app->my, btn_guide.x, btn_guide.y, btn_guide.w, btn_guide.h),
		fs_faberlive_guide_is_open(), T->sec_r, T->sec_g, T->sec_b, apx);
	if (!is_ext)
	{
		fs_art_pill_button(&app->art, btn_hub.x, btn_hub.y, btn_hub.w, btn_hub.h, "RETURN TO HUB",
			pt_in(app->mx, app->my, btn_hub.x, btn_hub.y, btn_hub.w, btn_hub.h),
			0, 220, 90, 45, apx);
	}
	fs_art_pill_button(&app->art, btn_resume.x, btn_resume.y, btn_resume.w, btn_resume.h, "RESUME [F10]",
		pt_in(app->mx, app->my, btn_resume.x, btn_resume.y, btn_resume.w, btn_resume.h),
		1, 34, 197, 94, apx);

	/* Live Blades Panel */
	fs_live_ui_render(&app->art, &app->cosmetics, &app->live_ui, &app->live, &app->cfg, app->rt, &app->setup,
		M.live_modal.x, M.live_modal.y, M.live_modal.w, M.live_modal.h, app->mx, app->my);

	if (fs_faberlive_guide_is_open())
		render_guide_modal_chrome(app, T, &M, w);

	/* Bottom Bar */
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, M.bot_h, T->chrome_r, T->chrome_g, T->chrome_b, 242);
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 130);
	th_w = floorf(178.0f * M.s);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR,
		"[F10] / [Shift+Tab] / [Guide] / [Back+LS] Toggle Overlay   |   [F1] Web Guide   |   [ESC] Resume Game",
		18.0f * M.s, h - M.bot_h + 9.0f * M.s, sc_px(12.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, w - th_w - 40.0f * M.s);
	snprintf(theme_lbl, sizeof(theme_lbl), "[T] THEME: %s", T->short_name);
	fs_art_pill_button(&app->art, w - th_w - 14.0f * M.s, h - M.bot_h + 5.0f * M.s, th_w, 26.0f * M.s, theme_lbl,
		pt_in(app->mx, app->my, w - th_w - 14.0f * M.s, h - M.bot_h + 5.0f * M.s, th_w, 26.0f * M.s),
		0, T->pri_r, T->pri_g, T->pri_b, sc_px(10.5f, M.s));

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, w - th_w - 430.0f * M.s, h - M.bot_h + 5.0f * M.s, 404.0f * M.s, 26.0f * M.s, app->toast,
			T->panel_r, T->panel_g, T->panel_b, 242, T->sec_r, T->sec_g, T->sec_b, 210, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(11.0f, M.s));
	}

	SDL_RenderPresent(app->renderer);
}

static void render_frame(struct fs_app *app)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	char maps_hint[640], theme_lbl[48];
	float th_w;
	int ready_maps;

	if (app->overlay_mode)
	{
		if (app->overlay_visible)
			render_overlay_frame(app);
		return;
	}

	compute_chrome_metrics(w, h, &M);
	fs_art_begin_frame(&app->art);
	fs_cosmetics_begin_frame(&app->cosmetics);
	SDL_SetRenderDrawColor(app->renderer, T->bg_r, T->bg_g, T->bg_b, 255);
	SDL_RenderClear(app->renderer);

	if (app->art.bg_tex)
		fs_art_draw_cover_texture(&app->art, app->art.bg_tex, 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 240);

	/* Ambient subtle selected-edition backdrop wash + themed Halo CE atmospheric grading & scanlines */
	if (app->selected_vis >= 0 && app->selected_vis < app->vis_count)
	{
		int sel_ed = app->vis_indices[app->selected_vis];
		if (app->art.card_art[sel_ed])
			fs_art_draw_cover_texture(&app->art, app->art.card_art[sel_ed], 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 30);
	}
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, h, T->bg_r, T->bg_g, T->bg_b, 108);
	fs_art_draw_vgrad(&app->art, 0.0f, 0.0f, w, h * 0.48f, T->bg_r, T->bg_g, T->bg_b, T->wash_top_a, 35);
	fs_art_draw_vgrad(&app->art, 0.0f, h * 0.48f, w, h * 0.52f, T->bg_r, T->bg_g, T->bg_b, 35, T->wash_bot_a);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, h, 4.0f, 130);

	/* Halo CE Frosted Glass Top Bar */
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, M.top_h, T->chrome_r, T->chrome_g, T->chrome_b, 236);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, M.top_h, 3.0f, 180);
	fs_art_fill_rect(app->renderer, 0.0f, M.top_h - 2.0f, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 165);
	fs_art_fill_rect(app->renderer, 0.0f, M.top_h - 5.0f, w * 0.42f, 1.0f, T->sec_r, T->sec_g, T->sec_b, 110);
	fs_art_draw_vgrad(&app->art, 0.0f, M.top_h, w, 14.0f * M.s, 0, 0, 0, 120, 0);

	/* Geometric Halo Ring Emblem + OpenCE Display Title */
	fs_art_draw_ring_emblem(&app->art, 30.0f * M.s, M.top_h * 0.5f, 15.0f * M.s,
		T->pri_r, T->pri_g, T->pri_b, T->sec_r, T->sec_g, T->sec_b);
	{
		int brand_px = sc_px(23.0f, M.s);
		float brand_w = (float)fs_art_measure_text(&app->art, FS_FONT_HALO, brand_px, "FABERSUITE");
		float ver_x = 54.0f * M.s + brand_w + 12.0f * M.s;
		fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERSUITE",
			54.0f * M.s, 11.0f * M.s, brand_px, T->txt_r, T->txt_g, T->txt_b, 255, brand_w + 16.0f * M.s);
		fs_art_draw_pill(&app->art, ver_x, 14.0f * M.s, 64.0f * M.s, 20.0f * M.s, "v" FABERSUITE_VERSION_STRING,
			T->panel_r, T->panel_g, T->panel_b, 235, T->pri_r, T->pri_g, T->pri_b, 220, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(10.0f, M.s));
	}
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, "HALO CE SUITE  //  UNSC LAUNCHPAD",
		54.0f * M.s, 40.0f * M.s, sc_px(11.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, 320.0f * M.s);

	/* Center Segmented Glass Layout Switcher */
	{
		const char *lbl[3] = { "GRID", "VERTICAL", "CAROUSEL" };
		float pgap = floorf(4.0f * M.s);
		int i;
		fs_art_draw_glass_panel(&app->art, M.sw_x, M.sw_y, M.sw_w, M.sw_h, 11.0f * M.s,
			T->panel_r, T->panel_g, T->panel_b, 235, T->border_r, T->border_g, T->border_b, 195, 0);
		for (i = 0; i < 3; i++)
		{
			float bx = M.sw_x + floorf(6.0f * M.s) + (float)i * (M.sw_btn_w + pgap);
			float by = M.sw_y + floorf(5.0f * M.s);
			fs_art_button(&app->art, bx, by, M.sw_btn_w, M.sw_btn_h, lbl[i],
				pt_in(app->mx, app->my, bx, by, M.sw_btn_w, M.sw_btn_h),
				app->cfg.layout == i, T->pri_r, T->pri_g, T->pri_b, sc_px(12.0f, M.s));
		}
	}

	/* Right Top Bar Action Pills */
	{
		char live_lbl[32];
		int apx = sc_px(11.0f, M.s);
		snprintf(live_lbl, sizeof(live_lbl), "[F10] LIVE (%d)", app->live.online_count);
		fs_art_pill_button(&app->art, M.btn_live.x, M.btn_live.y, M.btn_live.w, M.btn_live.h, live_lbl,
			pt_in(app->mx, app->my, M.btn_live.x, M.btn_live.y, M.btn_live.w, M.btn_live.h), app->screen == FS_SCREEN_LIVE, T->pri_r, T->pri_g, T->pri_b, apx);
		fs_art_pill_button(&app->art, M.btn_guide.x, M.btn_guide.y, M.btn_guide.w, M.btn_guide.h, "[F1] GUIDE",
			pt_in(app->mx, app->my, M.btn_guide.x, M.btn_guide.y, M.btn_guide.w, M.btn_guide.h), fs_faberlive_guide_is_open(), T->sec_r, T->sec_g, T->sec_b, apx);
		fs_art_pill_button(&app->art, M.btn_setup.x, M.btn_setup.y, M.btn_setup.w, M.btn_setup.h, "CONTENT SETUP",
			pt_in(app->mx, app->my, M.btn_setup.x, M.btn_setup.y, M.btn_setup.w, M.btn_setup.h), app->screen == FS_SCREEN_SETUP, 34, 197, 94, apx);
		fs_art_pill_button(&app->art, M.btn_credits.x, M.btn_credits.y, M.btn_credits.w, M.btn_credits.h, "CREDITS",
			pt_in(app->mx, app->my, M.btn_credits.x, M.btn_credits.y, M.btn_credits.w, M.btn_credits.h), app->screen == FS_SCREEN_CREDITS, T->sec_r, T->sec_g, T->sec_b, apx);
	}

	/* Main body */
	if (app->cfg.layout == FS_LAYOUT_VERTICAL)
		render_main_vertical(app, 0.0f, M.top_h, M.body_w, M.body_h, M.s);
	else if (app->cfg.layout == FS_LAYOUT_HORIZONTAL)
		render_main_horizontal(app, 0.0f, M.top_h, M.body_w, M.body_h, M.s);
	else
		render_main_grid(app, 0.0f, M.top_h, M.body_w, M.body_h, M.s);

	/* Drawers & Modals */
	if (app->screen == FS_SCREEN_LIVE)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, T->bg_r, T->bg_g, T->bg_b, 178);
		fs_live_ui_render(&app->art, &app->cosmetics, &app->live_ui, &app->live, &app->cfg, app->rt, &app->setup,
			M.live_modal.x, M.live_modal.y, M.live_modal.w, M.live_modal.h, app->mx, app->my);
	}
	if (app->screen == FS_SCREEN_SETUP)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, T->bg_r, T->bg_g, T->bg_b, 168);
		fs_setup_render(&app->art, &app->setup, M.setup_modal.x, M.setup_modal.y, M.setup_modal.w, M.setup_modal.h,
			app->mx, app->my, app->suite_root, &app->cfg, app->rt);
	}
	if (app->screen == FS_SCREEN_CREDITS)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, T->bg_r, T->bg_g, T->bg_b, 168);
		render_credits_modal(app, M.credits_modal.x, M.credits_modal.y, M.credits_modal.w, M.credits_modal.h, M.s);
	}
	if (fs_faberlive_guide_is_open() || app->preview_guide)
		render_guide_modal_chrome(app, T, &M, w);

	/* Halo CE Bottom Tactical Strip */
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, M.bot_h, T->chrome_r, T->chrome_g, T->chrome_b, 242);
	fs_art_draw_scanlines(&app->art, 0.0f, h - M.bot_h, w, M.bot_h, 3.0f, 160);
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 130);
	ready_maps = app->rt[FS_ED_FABERCE].data_ready;
	fs_art_draw_rounded_box(&app->art, 16.0f * M.s, h - M.bot_h + 13.0f * M.s, 10.0f * M.s, 10.0f * M.s, 5.0f * M.s,
		ready_maps ? 34 : 245, ready_maps ? 197 : 166, ready_maps ? 94 : 35, 255);
	snprintf(maps_hint, sizeof(maps_hint), "GAME MAPS: %s\\%s   |   Visible: %d/%d   |   [TAB] Layout   [T] Theme   [F10] Live Overlay   [ENTER] Launch",
		app->suite_root, app->cfg.maps_dir, app->vis_count, FS_EDITION_COUNT);
	th_w = floorf(178.0f * M.s);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, maps_hint,
		34.0f * M.s, h - M.bot_h + 9.0f * M.s, sc_px(12.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, w - th_w - 60.0f * M.s);

	snprintf(theme_lbl, sizeof(theme_lbl), "[T] THEME: %s", T->short_name);
	fs_art_pill_button(&app->art, w - th_w - 14.0f * M.s, h - M.bot_h + 5.0f * M.s, th_w, 26.0f * M.s, theme_lbl,
		pt_in(app->mx, app->my, w - th_w - 14.0f * M.s, h - M.bot_h + 5.0f * M.s, th_w, 26.0f * M.s),
		0, T->pri_r, T->pri_g, T->pri_b, sc_px(10.5f, M.s));

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, w - th_w - 430.0f * M.s, h - M.bot_h + 5.0f * M.s, 404.0f * M.s, 26.0f * M.s, app->toast,
			T->panel_r, T->panel_g, T->panel_b, 242, T->sec_r, T->sec_g, T->sec_b, 210, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(11.0f, M.s));
	}

	SDL_RenderPresent(app->renderer);
}

static void handle_guide_click(struct fs_app *app, const struct fs_chrome_metrics *M, float mx, float my)
{
	if (pt_in(mx, my, M->btn_guide_close.x, M->btn_guide_close.y, M->btn_guide_close.w, M->btn_guide_close.h) ||
		!pt_in(mx, my, M->guide_modal.x, M->guide_modal.y, M->guide_modal.w, M->guide_modal.h))
	{
		fs_faberlive_guide_close(&app->live);
		return;
	}
	if (pt_in(mx, my, M->btn_guide_back.x, M->btn_guide_back.y, M->btn_guide_back.w, M->btn_guide_back.h))
	{
		fs_faberlive_guide_go_back();
		return;
	}
	if (pt_in(mx, my, M->btn_guide_reload.x, M->btn_guide_reload.y, M->btn_guide_reload.w, M->btn_guide_reload.h))
	{
		fs_faberlive_guide_reload();
		return;
	}
	if (pt_in(mx, my, M->btn_guide_ext.x, M->btn_guide_ext.y, M->btn_guide_ext.w, M->btn_guide_ext.h))
	{
		fs_faberlive_guide_open_external(&app->live);
		return;
	}
}

static void handle_mouse_click(struct fs_app *app, float mx, float my)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	int i;

	compute_chrome_metrics(w, h, &M);
	app->mx = mx;
	app->my = my;

	if (app->overlay_mode)
	{
		SDL_FRect btn_guide, btn_hub, btn_resume;
		float lx = M.live_modal.x, ly = M.live_modal.y, lw = M.live_modal.w, lh = M.live_modal.h;
		int ed_out = -1;
		char toast_msg[192] = "";
		int act;

		if (!app->overlay_visible)
			return;
		if (fs_faberlive_guide_is_open())
		{
			handle_guide_click(app, &M, mx, my);
			return;
		}
		compute_overlay_buttons(w, &M, app->live_ui.overlay_is_external, &btn_guide, &btn_hub, &btn_resume);
		if (pt_in(mx, my, btn_guide.x, btn_guide.y, btn_guide.w, btn_guide.h))
		{
			guide_open_or_sync(app, 1);
			return;
		}
		if (!app->live_ui.overlay_is_external && pt_in(mx, my, btn_hub.x, btn_hub.y, btn_hub.w, btn_hub.h))
		{
			fs_session_request_close(&app->session);
			show_toast(app, "Returning game to FaberSuite Hub...");
			return;
		}
		if (pt_in(mx, my, btn_resume.x, btn_resume.y, btn_resume.w, btn_resume.h))
		{
			overlay_hide(app);
			return;
		}
		if (pt_in(mx, my, w - floorf(178.0f * M.s) - 14.0f * M.s, h - M.bot_h + 5.0f * M.s, floorf(178.0f * M.s), 26.0f * M.s))
		{
			cycle_launcher_theme(app);
			return;
		}
		if (!pt_in(mx, my, lx, ly, lw, lh))
		{
			overlay_hide(app);
			return;
		}
		act = fs_live_ui_handle_click(&app->live_ui, &app->live, &app->cfg, app->rt,
			mx, my, lx, ly, lw, lh, &ed_out, toast_msg, sizeof(toast_msg));
		if (act == FS_LIVE_ACT_CLOSE)
			overlay_hide(app);
		else if (act == FS_LIVE_ACT_OPEN_GUIDE)
			guide_open_or_sync(app, 1);
		else if (act == FS_LIVE_ACT_TOAST && toast_msg[0])
			show_toast(app, toast_msg);
		return;
	}

	/* Top Bar buttons */
	{
		float pgap = floorf(4.0f * M.s);
		for (i = 0; i < 3; i++)
		{
			float bx = M.sw_x + floorf(6.0f * M.s) + (float)i * (M.sw_btn_w + pgap);
			float by = M.sw_y + floorf(5.0f * M.s);
			if (pt_in(mx, my, bx, by, M.sw_btn_w, M.sw_btn_h))
			{
				if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
				app->cfg.layout = i;
				fs_config_save(&app->cfg, app->toml_path);
				return;
			}
		}
		if (pt_in(mx, my, M.btn_live.x, M.btn_live.y, M.btn_live.w, M.btn_live.h))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			app->screen = (app->screen == FS_SCREEN_LIVE) ? FS_SCREEN_MAIN : FS_SCREEN_LIVE;
			if (app->screen == FS_SCREEN_LIVE)
			{
				SDL_StartTextInput(app->window);
				fs_faberlive_poll_async(&app->live);
				fs_faberlive_refresh_stats_async(&app->live);
			}
			else
			{
				SDL_StopTextInput(app->window);
			}
			return;
		}
		if (pt_in(mx, my, M.btn_guide.x, M.btn_guide.y, M.btn_guide.w, M.btn_guide.h))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			else guide_open_or_sync(app, 1);
			return;
		}
		if (pt_in(mx, my, M.btn_setup.x, M.btn_setup.y, M.btn_setup.w, M.btn_setup.h))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			app->screen = (app->screen == FS_SCREEN_SETUP) ? FS_SCREEN_MAIN : FS_SCREEN_SETUP;
			if (app->screen == FS_SCREEN_SETUP) fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
			return;
		}
		if (pt_in(mx, my, M.btn_credits.x, M.btn_credits.y, M.btn_credits.w, M.btn_credits.h))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			app->screen = (app->screen == FS_SCREEN_CREDITS) ? FS_SCREEN_MAIN : FS_SCREEN_CREDITS;
			return;
		}
	}

	if (fs_faberlive_guide_is_open())
	{
		handle_guide_click(app, &M, mx, my);
		return;
	}

	if (pt_in(mx, my, w - floorf(178.0f * M.s) - 14.0f * M.s, h - M.bot_h + 5.0f * M.s, floorf(178.0f * M.s), 26.0f * M.s))
	{
		cycle_launcher_theme(app);
		return;
	}

	if (app->screen == FS_SCREEN_SETUP)
	{
		float sx = M.setup_modal.x, sy = M.setup_modal.y, sw = M.setup_modal.w, sh = M.setup_modal.h;
		float mpad = 20.0f * clampf_val((sw / 1168.0f) < (sh / 590.0f) ? (sw / 1168.0f) : (sh / 590.0f), 0.85f, 1.85f);
		float ms = mpad / 20.0f;
		if (!fs_setup_is_busy(&app->setup) &&
			(!pt_in(mx, my, sx, sy, sw, sh) || pt_in(mx, my, sx + sw - mpad - 116.0f * ms, sy + 13.0f * ms, 116.0f * ms, 28.0f * ms)))
		{
			app->screen = FS_SCREEN_MAIN;
			return;
		}
		if (fs_setup_handle_click(&app->setup, mx, my, sx, sy, sw, sh,
			app->suite_root, app->toml_path, &app->cfg, app->rt))
		{
			fs_art_set_theme(&app->art, app->cfg.theme);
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

	if (app->screen == FS_SCREEN_LIVE)
	{
		float lx = M.live_modal.x, ly = M.live_modal.y, lw = M.live_modal.w, lh = M.live_modal.h;
		int ed_out = -1;
		char toast_msg[192] = "";
		int act;
		if (!pt_in(mx, my, lx, ly, lw, lh))
		{
			app->screen = FS_SCREEN_MAIN;
			SDL_StopTextInput(app->window);
			return;
		}
		act = fs_live_ui_handle_click(&app->live_ui, &app->live, &app->cfg, app->rt,
			mx, my, lx, ly, lw, lh, &ed_out, toast_msg, sizeof(toast_msg));
		if (act == FS_LIVE_ACT_CLOSE)
		{
			app->screen = FS_SCREEN_MAIN;
			SDL_StopTextInput(app->window);
		}
		else if (act == FS_LIVE_ACT_OPEN_GUIDE)
		{
			guide_open_or_sync(app, 1);
		}
		else if (act == FS_LIVE_ACT_OPEN_SETUP)
		{
			app->screen = FS_SCREEN_SETUP;
			SDL_StopTextInput(app->window);
			fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		}
		else if (act == FS_LIVE_ACT_LAUNCH_EDITION && ed_out >= 0)
		{
			int vis_p;
			app->screen = FS_SCREEN_MAIN;
			SDL_StopTextInput(app->window);
			for (vis_p = 0; vis_p < app->vis_count; vis_p++)
			{
				if (app->vis_indices[vis_p] == ed_out)
				{
					launch_edition_index(app, vis_p);
					return;
				}
			}
		}
		else if (act == FS_LIVE_ACT_TOAST && toast_msg[0])
		{
			show_toast(app, toast_msg);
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

static void overlay_poll_hotkeys_and_events(struct fs_app *app)
{
	int switched = 0, exited = 0;
	char err[256] = "";
	int ok_poll;
	int toggle_req = 0, guide_req = 0;
	int i, guide_dn = 0, back_ls_dn = 0;
	int fg_ok = 0;

	if (!app->overlay_mode)
		return;

	ok_poll = fs_session_poll(&app->session, app->suite_root, &app->cfg, &switched, &exited, err, sizeof(err));
	if (switched)
	{
		int cur_ed = app->session.edition_idx;
		const struct fs_edition_desc *ced = fs_editions_get(cur_ed);
		if (ced)
		{
			app->overlay_ed_idx = cur_ed;
			app->live.suppress_auto_heartbeat = (cur_ed == FS_ED_FABERCE || cur_ed == FS_ED_SPV3) ? 1 : 0;
			app->live_ui.overlay_ed_idx = cur_ed;
			app->live_ui.overlay_is_external = ced->is_external;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ced->title);
			fs_faberlive_set_presence(&app->live, ced->slug, ced->title, ced->is_external);
		}
	}
	if (exited || !ok_poll)
	{
		overlay_exit_to_hub(app, err[0] == '\0' ? 1 : 0, err);
		return;
	}

#ifdef _WIN32
	if (app->ev_overlay_toggle && WaitForSingleObject(app->ev_overlay_toggle, 0) == WAIT_OBJECT_0)
		toggle_req = 1;
	if (app->ev_overlay_guide && WaitForSingleObject(app->ev_overlay_guide, 0) == WAIT_OBJECT_0)
		guide_req = 1;
	{
		HWND fg = GetForegroundWindow();
		HWND ghwnd = (HWND)fs_session_get_game_hwnd(&app->session);
		DWORD fg_pid = 0;
		int f10, stab;
		if (fg) GetWindowThreadProcessId(fg, &fg_pid);
		fg_ok = (fg && ((app->session.pid && fg_pid == app->session.pid) ||
			(ghwnd && fg == ghwnd) || fg_pid == app->overlay_host_pid)) ? 1 : 0;

		f10 = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
		stab = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) && ((GetAsyncKeyState(VK_TAB) & 0x8000) != 0);
		if (fg_ok && f10 && !app->prev_global_f10)
			toggle_req = 1;
		if (fg_ok && stab && !app->prev_global_shift_tab)
			toggle_req = 1;
		app->prev_global_f10 = f10;
		app->prev_global_shift_tab = stab;
	}
#else
	fg_ok = app->overlay_visible;
#endif

	for (i = 0; i < app->gamepad_count; i++)
	{
		SDL_Gamepad *gp = app->gamepads[i];
		if (!gp) continue;
		if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_GUIDE))
			guide_dn = 1;
		if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_BACK) &&
			SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_STICK))
			back_ls_dn = 1;
	}
	if (fg_ok && ((guide_dn && !app->prev_gp_guide) || (back_ls_dn && !app->prev_gp_back_ls)))
		toggle_req = 1;
	app->prev_gp_guide = guide_dn;
	app->prev_gp_back_ls = back_ls_dn;

	if (guide_req)
	{
		if (app->overlay_visible && fs_faberlive_guide_is_open())
			overlay_hide(app);
		else
			overlay_show(app, 1);
	}
	else if (toggle_req)
	{
		if (app->overlay_visible)
			overlay_hide(app);
		else
			overlay_show(app, 0);
	}
}

int main(int argc, char **argv)
{
	struct fs_app *app;
	const char *dump_path = NULL;
	const char *preview_overlay_slug = NULL;
	int cli_layout = -1, cli_theme = -1, cli_screen = -1, cli_show_all = 0, cli_open_social = 0, cli_live_blade = 0, cli_live_subtab = 0, cli_np_pack = -1;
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
		else if (strcmp(argv[i], "--theme") == 0 && i + 1 < argc) cli_theme = fs_theme_from_string(argv[++i]);
		else if (strcmp(argv[i], "--screen") == 0 && i + 1 < argc)
		{
			const char *sc = argv[++i];
			if (strcmp(sc, "setup") == 0) cli_screen = FS_SCREEN_SETUP;
			else if (strcmp(sc, "credits") == 0) cli_screen = FS_SCREEN_CREDITS;
			else cli_screen = FS_SCREEN_MAIN;
		}
		else if (strcmp(argv[i], "--show-all") == 0) cli_show_all = 1;
		else if (strcmp(argv[i], "--open-social") == 0) cli_open_social = 1;
		else if (strcmp(argv[i], "--live-blade") == 0 && i + 1 < argc)
		{
			cli_open_social = 1;
			cli_live_blade = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--live-subtab") == 0 && i + 1 < argc)
		{
			cli_live_subtab = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--np-pack") == 0 && i + 1 < argc)
		{
			cli_np_pack = atoi(argv[++i]);
		}
	}
	/* Re-scan optional preview flags cleanly */
	{
		int preview_g = 0, preview_sp = 0;
		for (i = 1; i < argc; i++)
		{
			if (strcmp(argv[i], "--preview-guide") == 0) preview_g = 1;
			else if (strcmp(argv[i], "--preview-setup-progress") == 0) preview_sp = 1;
			else if (strcmp(argv[i], "--preview-overlay") == 0 && i + 1 < argc) preview_overlay_slug = argv[++i];
		}
		SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
		if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
			return 1;

		app = (struct fs_app *)calloc(1, sizeof(*app));
		if (!app) { SDL_Quit(); return 1; }
		fs_setup_init(&app->setup);
		app->preview_guide = preview_g;
		app->preview_setup_progress = preview_sp;
		app->preview_overlay_ed = -1;
		app->overlay_ed_idx = -1;
		app->live_ui.overlay_ed_idx = -1;
#ifdef _WIN32
		app->overlay_host_pid = (unsigned long)GetCurrentProcessId();
		{
			char ev_name[96];
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberSuite_OverlayToggle_%lu", app->overlay_host_pid);
			app->ev_overlay_toggle = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberSuite_OverlayGuide_%lu", app->overlay_host_pid);
			app->ev_overlay_guide = CreateEventA(NULL, FALSE, FALSE, ev_name);
		}
#endif
		refresh_open_gamepads(app);
		if (preview_sp)
		{
			cli_screen = FS_SCREEN_SETUP;
			app->setup.preview_progress = 1;
		}
	}
	app->win_w = init_w;
	app->win_h = init_h;

	resolve_suite_root(app->suite_root, sizeof(app->suite_root));
	snprintf(app->toml_path, sizeof(app->toml_path), "%s\\Suite\\fabersuite.toml", app->suite_root);
	fs_config_set_defaults(&app->cfg);
	if (!fs_config_load(&app->cfg, app->toml_path))
	{
		char leg_toml[600];
		snprintf(leg_toml, sizeof(leg_toml), "%s\\fabersuite.toml", app->suite_root);
		if (fs_config_load(&app->cfg, leg_toml))
			fs_config_save(&app->cfg, app->toml_path);
	}
	fs_credits_init(&app->credits);
	fs_live_ui_init(&app->live_ui);

	if (cli_layout >= 0) app->cfg.layout = cli_layout;
	if (cli_theme >= 0) app->cfg.theme = cli_theme;
	if (cli_screen >= 0) app->screen = cli_screen;
	if (cli_open_social)
	{
		app->screen = FS_SCREEN_LIVE;
		if (cli_live_blade >= 0 && cli_live_blade < FS_LIVE_BLADE_COUNT)
			app->live_ui.active_blade = cli_live_blade;
		if (cli_live_subtab >= 0 && cli_live_subtab < 4)
			app->live_ui.custom_subtab = cli_live_subtab;
		if (cli_np_pack >= 0)
			app->live_ui.np_pack_tab = cli_np_pack;
	}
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
	fs_cosmetics_init(&app->cosmetics, app->renderer, app->suite_root);
	fs_art_set_theme(&app->art, app->cfg.theme);
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	rebuild_visible_list(app);
	if (!dump_path)
		fs_faberlive_init(&app->live, app->suite_root, app->cfg.api_base_url);
	else
	{
		fs_faberlive_cosmetics_set_defaults(&app->live.cosmetics);
		snprintf(app->live.suite_root, sizeof(app->live.suite_root), "%s", app->suite_root);
		snprintf(app->live.player_id, sizeof(app->live.player_id), "0123456789ABCDEF");
		snprintf(app->live.friend_code, sizeof(app->live.friend_code), "FBR-CDEF");
		snprintf(app->live.gamertag, sizeof(app->live.gamertag), "Spartan-CDEF");
		snprintf(app->live.game_detail, sizeof(app->live.game_detail), "In FaberSuite Hub");
		snprintf(app->live.status_banner, sizeof(app->live.status_banner), "FaberLive preview (offline)");
		snprintf(app->live.ed25519_pubkey, sizeof(app->live.ed25519_pubkey), "ed25519:offline_preview");
		app->live.stats.mcc_tour = 1;
		app->live.stats.mcc_rank = 1;
		snprintf(app->live.stats.games[0].game_id, sizeof(app->live.stats.games[0].game_id), "faberce");
		snprintf(app->live.stats.games[1].game_id, sizeof(app->live.stats.games[1].game_id), "openforge");
		snprintf(app->live.stats.games[2].game_id, sizeof(app->live.stats.games[2].game_id), "spv3");
		snprintf(app->live.stats.games[3].game_id, sizeof(app->live.stats.games[3].game_id), "stubbs");
	}
	if (preview_overlay_slug && preview_overlay_slug[0])
	{
		int ped = fs_editions_find_by_slug(preview_overlay_slug);
		const struct fs_edition_desc *ed = ped >= 0 ? fs_editions_get(ped) : NULL;
		if (ed)
		{
			app->preview_overlay_ed = ped;
			app->overlay_mode = 1;
			app->overlay_visible = 1;
			app->overlay_ed_idx = ped;
			app->screen = FS_SCREEN_LIVE;
			app->live_ui.overlay_active = 1;
			app->live_ui.overlay_ed_idx = ped;
			app->live_ui.overlay_is_external = ed->is_external;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ed->title);
			snprintf(app->live.game_detail, sizeof(app->live.game_detail), "%s", ed->title);
			snprintf(app->live.active_game, sizeof(app->live.active_game), "%s", ed->slug);
			app->live.is_external = ed->is_external;
		}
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
		fs_cosmetics_shutdown(&app->cosmetics);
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
			else if (ev.type == SDL_EVENT_GAMEPAD_ADDED || ev.type == SDL_EVENT_GAMEPAD_REMOVED)
			{
				refresh_open_gamepads(app);
			}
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
				guide_open_or_sync(app, 0);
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
				else if (app->screen == FS_SCREEN_LIVE)
				{
					fs_live_ui_handle_wheel(&app->live_ui, (int)ev.wheel.y);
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
			else if (ev.type == SDL_EVENT_TEXT_INPUT && app->screen == FS_SCREEN_LIVE)
			{
				fs_live_ui_handle_text_input(&app->live_ui, ev.text.text);
			}
			else if (ev.type == SDL_EVENT_KEY_DOWN)
			{
				SDL_Keycode k = ev.key.key;
				if (k == SDLK_ESCAPE)
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					else if (app->overlay_mode && app->overlay_visible) overlay_hide(app);
					else if (app->screen == FS_SCREEN_SETUP && fs_setup_is_busy(&app->setup))
						show_toast(app, "Import in progress - wait for completion or click CANCEL IMPORT.");
					else if (!app->overlay_mode && app->screen != FS_SCREEN_MAIN) { app->screen = FS_SCREEN_MAIN; SDL_StopTextInput(app->window); }
				}
				else if (k == SDLK_F10 && !app->overlay_mode)
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					app->screen = (app->screen == FS_SCREEN_LIVE) ? FS_SCREEN_MAIN : FS_SCREEN_LIVE;
					if (app->screen == FS_SCREEN_LIVE)
					{
						SDL_StartTextInput(app->window);
						fs_faberlive_poll_async(&app->live);
						fs_faberlive_refresh_stats_async(&app->live);
					}
					else SDL_StopTextInput(app->window);
				}
				else if (k == SDLK_F1 && (!app->overlay_mode || app->overlay_visible))
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					else guide_open_or_sync(app, 1);
				}
				else if (k == SDLK_TAB && !(ev.key.mod & SDL_KMOD_SHIFT) && app->screen == FS_SCREEN_LIVE)
				{
					fs_live_ui_handle_tab(&app->live_ui);
				}
				else if (k == SDLK_V && (ev.key.mod & SDL_KMOD_CTRL) && app->screen == FS_SCREEN_LIVE &&
						 fs_live_ui_text_active(&app->live_ui))
				{
					char *clip = SDL_GetClipboardText();
					if (clip)
					{
						fs_live_ui_handle_paste(&app->live_ui, clip);
						SDL_free(clip);
					}
				}
				else if (k == SDLK_TAB && !app->overlay_mode && app->screen == FS_SCREEN_MAIN)
				{
					app->cfg.layout = (app->cfg.layout + 1) % 3;
					fs_config_save(&app->cfg, app->toml_path);
				}
				else if (k == SDLK_T && !(app->screen == FS_SCREEN_LIVE && fs_live_ui_text_active(&app->live_ui)))
				{
					cycle_launcher_theme(app);
				}
				else if (k == SDLK_BACKSPACE && app->screen == FS_SCREEN_LIVE)
				{
					fs_live_ui_handle_backspace(&app->live_ui);
				}
				else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
				{
					if (app->screen == FS_SCREEN_LIVE)
						fs_live_ui_handle_return(&app->live_ui, &app->live);
					else if (!app->overlay_mode && app->screen == FS_SCREEN_MAIN)
						launch_edition_index(app, app->selected_vis);
				}
				else if (app->screen == FS_SCREEN_LIVE)
				{
					if (!fs_live_ui_text_active(&app->live_ui) && (k == SDLK_LEFT || k == SDLK_Q))
					{
						if (app->live_ui.active_blade > 0) app->live_ui.active_blade--;
					}
					else if (!fs_live_ui_text_active(&app->live_ui) && (k == SDLK_RIGHT || k == SDLK_E))
					{
						if (app->live_ui.active_blade + 1 < FS_LIVE_BLADE_COUNT) app->live_ui.active_blade++;
					}
				}
				else if (!app->overlay_mode && (k == SDLK_LEFT || k == SDLK_UP) && app->screen == FS_SCREEN_MAIN)
				{
					if (app->selected_vis > 0) app->selected_vis--;
				}
				else if (!app->overlay_mode && (k == SDLK_RIGHT || k == SDLK_DOWN) && app->screen == FS_SCREEN_MAIN)
				{
					if (app->selected_vis + 1 < app->vis_count) app->selected_vis++;
				}
			}
		}

		overlay_poll_hotkeys_and_events(app);
		{
			char job_toast[192] = "";
			if (fs_setup_tick(&app->setup, app->suite_root, app->toml_path, &app->cfg, app->rt, job_toast, sizeof(job_toast)))
			{
				rebuild_visible_list(app);
				if (job_toast[0]) show_toast(app, job_toast);
			}
		}
		fs_faberlive_tick(&app->live);
		render_frame(app);
		SDL_Delay((app->overlay_mode && !app->overlay_visible) ? 25 : 16);
	}

	for (i = 0; i < app->gamepad_count; i++)
	{
		if (app->gamepads[i]) SDL_CloseGamepad(app->gamepads[i]);
	}
#ifdef _WIN32
	if (app->ev_overlay_toggle) CloseHandle(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) CloseHandle(app->ev_overlay_guide);
#endif
	fs_setup_shutdown(&app->setup);
	fs_faberlive_shutdown(&app->live);
	fs_cosmetics_shutdown(&app->cosmetics);
	fs_art_shutdown(&app->art);
	SDL_DestroyRenderer(app->renderer);
	SDL_DestroyWindow(app->window);
	free(app);
	SDL_Quit();
	return 0;
}
