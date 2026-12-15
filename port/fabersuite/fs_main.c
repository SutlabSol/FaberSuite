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
#include "fs_custom_games.h"
#include "fs_importers.h"
#include "fs_migrator.h"
#include "fs_overlay_theme.h"
#include "fs_pack_workshop.h"
#include "fs_theme_workshop.h"
#include "fs_downloads.h"
#include "fs_setup.h"
#include "fs_updater.h"
#include "fs_audio.h"
#include "fs_discord.h"
#include "fs_social_v4.h"
#include "fs_fileshare.h"
#include "fs_onboarding.h"
#include "fs_loadouts.h"
#include "fs_palette.h"
#include "fs_map_vault.h"
#include "fs_theme_studio.h"
#include "shared_forge_packs.h"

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
#include <shellapi.h>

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
		static const char *const k_dll_dirs[] = { "Suite\\HubAssets", "Suite\\FaberCore", "Suite\\FaberCE" };
		int di;
		for (di = 0; di < 3; di++)
		{
			snprintf(dll_dir, sizeof(dll_dir), "%s\\%s", exe, k_dll_dirs[di]);
			snprintf(probe, sizeof(probe), "%s\\SDL3.dll", dll_dir);
			if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
			{
				SetDllDirectoryA(dll_dir);
				break;
			}
		}
	}
}
#endif

static void sync_lite_dll_to_localappdata(const char *suite_root)
{
#ifdef _WIN32
	char local_app[512] = "";
	char src_candidates[3][640];
	char dst_dir[640], dst_path[640], tmp_path[640], old_path[640], ver_path[640];
	char existing_ver[32] = "";
	int i;
	if (!suite_root || !suite_root[0])
		return;
	if (GetEnvironmentVariableA("LOCALAPPDATA", local_app, (DWORD)sizeof(local_app)) == 0 || !local_app[0])
		return;
	snprintf(src_candidates[0], sizeof(src_candidates[0]), "%s\\Suite\\HubAssets\\FaberOnlineLite.dll", suite_root);
	snprintf(src_candidates[1], sizeof(src_candidates[1]), "%s\\Suite\\FaberCore\\FaberOnlineLite.dll", suite_root);
	snprintf(src_candidates[2], sizeof(src_candidates[2]), "%s\\FaberOnlineLite.dll", suite_root);
	snprintf(dst_dir, sizeof(dst_dir), "%s\\FaberOnline\\runtime", local_app);
	snprintf(dst_path, sizeof(dst_path), "%s\\FaberOnlineLite.dll", dst_dir);
	snprintf(tmp_path, sizeof(tmp_path), "%s\\FaberOnlineLite.dll.tmp", dst_dir);
	snprintf(old_path, sizeof(old_path), "%s\\FaberOnlineLite.dll.old", dst_dir);
	snprintf(ver_path, sizeof(ver_path), "%s\\runtime_version.txt", dst_dir);
	CreateDirectoryA(local_app, NULL);
	{
		char base_dir[640];
		snprintf(base_dir, sizeof(base_dir), "%s\\FaberOnline", local_app);
		CreateDirectoryA(base_dir, NULL);
	}
	CreateDirectoryA(dst_dir, NULL);
	DeleteFileA(old_path);
	{
		FILE *vf = fopen(ver_path, "r");
		if (vf)
		{
			if (fgets(existing_ver, sizeof(existing_ver), vf))
			{
				size_t ln = strlen(existing_ver);
				while (ln > 0 && (existing_ver[ln - 1] == '\r' || existing_ver[ln - 1] == '\n'))
					existing_ver[--ln] = '\0';
			}
			fclose(vf);
		}
		if (existing_ver[0] &&
			GetFileAttributesA(dst_path) != INVALID_FILE_ATTRIBUTES &&
			fs_version_compare(existing_ver, FABERONLINE_VERSION_STRING, FS_VER_SEMVER) > 0)
		{
			return;
		}
	}
	for (i = 0; i < 3; i++)
	{
		WIN32_FILE_ATTRIBUTE_DATA src_attr, dst_attr;
		int copied = 0;
		if (!GetFileAttributesExA(src_candidates[i], GetFileExInfoStandard, &src_attr))
			continue;
		if (src_attr.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		if (GetFileAttributesExA(dst_path, GetFileExInfoStandard, &dst_attr) &&
			src_attr.nFileSizeHigh == dst_attr.nFileSizeHigh &&
			src_attr.nFileSizeLow == dst_attr.nFileSizeLow &&
			CompareFileTime(&src_attr.ftLastWriteTime, &dst_attr.ftLastWriteTime) <= 0)
		{
			if (!existing_ver[0] || fs_version_compare(existing_ver, FABERONLINE_VERSION_STRING, FS_VER_SEMVER) < 0)
			{
				FILE *vf = fopen(ver_path, "w");
				if (vf) { fprintf(vf, "%s\n", FABERONLINE_VERSION_STRING); fclose(vf); }
			}
			return;
		}
		if (CopyFileA(src_candidates[i], tmp_path, FALSE))
		{
			if (MoveFileExA(tmp_path, dst_path, MOVEFILE_REPLACE_EXISTING))
				copied = 1;
			else
			{
				MoveFileExA(dst_path, old_path, MOVEFILE_REPLACE_EXISTING);
				if (MoveFileExA(tmp_path, dst_path, MOVEFILE_REPLACE_EXISTING))
					copied = 1;
				else
					DeleteFileA(tmp_path);
			}
		}
		if (copied)
		{
			FILE *vf = fopen(ver_path, "w");
			if (vf) { fprintf(vf, "%s\n", FABERONLINE_VERSION_STRING); fclose(vf); }
		}
		return;
	}
#else
	(void)suite_root;
#endif
}

#ifdef _WIN32
static void fs_rm_dir_recursive(const char *dir_path)
{
	WIN32_FIND_DATAA fd;
	HANDLE hFind;
	char pat[640], sub[640];
	snprintf(pat, sizeof(pat), "%s\\*", dir_path);
	hFind = FindFirstFileA(pat, &fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
				continue;
			snprintf(sub, sizeof(sub), "%s\\%s", dir_path, fd.cFileName);
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				fs_rm_dir_recursive(sub);
			else
				DeleteFileA(sub);
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}
	RemoveDirectoryA(dir_path);
}
#endif

static void fs_post_update_cleanup(const char *suite_root)
{
#ifdef _WIN32
	static const char *const k_old_files[] = {
		"FaberOnline.exe.old",
		"FaberOnlineLite.dll.old",
		"SDL3.dll.old",
		"WebView2Loader.dll.old",
		"brokers.txt.old",
		"masters.txt.old"
	};
	char path[640];
	size_t i;
	if (!suite_root || !suite_root[0]) return;
	snprintf(path, sizeof(path), "%s\\Suite\\_update_stage", suite_root);
	fs_rm_dir_recursive(path);
	for (i = 0; i < sizeof(k_old_files) / sizeof(k_old_files[0]); i++)
	{
		snprintf(path, sizeof(path), "%s\\%s", suite_root, k_old_files[i]);
		DeleteFileA(path);
	}
#else
	(void)suite_root;
#endif
}

enum fs_active_screen
{
	FS_SCREEN_MAIN = 0,
	FS_SCREEN_CREDITS = 2,
	FS_SCREEN_LIVE = 3
};

enum fs_hub_panel_id
{
	FS_PANEL_COMMUNITY = 0,
	FS_PANEL_PLAY = 1,
	FS_PANEL_LOBBIES = 2,
	FS_PANEL_WORKSHOP = 3,
	FS_PANEL_SPARTAN = 4,
	FS_HUB_PANEL_COUNT = 5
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
	int hub_panel;         /* enum fs_hub_panel_id */
	int selected_list_idx; /* Index into built-in/custom/extra rows */
	int list_scroll;
	int play_show_more;    /* Expand uninstalled editions on 02 PLAY */

	int screen;

	struct fs_faberlive_state live;
	struct fs_cosmetics_ctx cosmetics;
	struct fs_live_ui_state live_ui;
	struct fs_art_ctx art;
	struct fs_setup_state setup;
	struct fs_downloads_state downloads;
	struct fs_credits_state credits;
	struct fs_overlay_theme_mgr ov_themes;
	struct fs_custom_games_mgr custom_games;
	struct fs_pack_workshop_state packs;
	struct fs_theme_workshop_state theme_ws;
	struct fs_audio_ctx audio;
	struct fs_discord_ctx discord;
	struct fs_social_v4_state social_v4;
	struct fs_fileshare_state fileshare;
	struct fs_onboarding_state onboarding;
	struct fs_loadout_mgr loadouts;
	struct fs_palette_state palette;
	struct fs_map_vault_state map_vault;
	struct fs_theme_studio_state theme_studio;
	int active_drawer;     /* 0=none, 1=downloads, 2=settings */
	int workshop_subtab;   /* 0=packs, 1=fileshare, 2=community themes, 3=submit theme, 4=live studio */
	int play_subtab;       /* 0=overview, 1=map vault, 2=mod loadouts */
	int no_fireteam_flag;
	int dump_headless;
	int preview_palette;
	int preview_invite;
	int preview_gamepad;
	int gamepad_active;
	unsigned long last_gp_axis_ms;
	int pre_session_xp;
	int pre_session_cr;
	int pre_session_matches;
	int pre_session_medals;
	unsigned long pre_session_start_ms;
	char last_launched_map[64];
	unsigned long blade_anim_ms;
	unsigned long drawer_anim_ms;
	unsigned long rail_anim_ms;
	float blade_anim_t;
	float drawer_anim_t;
	float rail_anim_t;
	int last_cos_signed_in;
	int last_cos_np;

	/* Add / Edit Custom .EXE Modal */
	int cg_modal_open;
	int cg_edit_idx; /* -1 = add new, >= 0 = editing existing */
	int cg_focus;    /* 0=none, 1=name, 2=desc, 3=exe, 4=args, 5=solid_hex */
	struct fs_custom_game cg_draft;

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
	int prev_global_alt_f1;
	int prev_global_shift_tab;
	unsigned long last_overlay_toggle_ms;
#ifdef _WIN32
	HANDLE ev_overlay_toggle;
	HANDLE ev_overlay_guide;
	HANDLE ev_legacy_toggle;
	HANDLE ev_legacy_guide;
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
	int i, tot;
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
	tot = app->vis_count + app->custom_games.count;
	if (app->selected_list_idx >= tot)
		app->selected_list_idx = tot - 1;
	if (app->selected_list_idx < 0)
		app->selected_list_idx = 0;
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
	DWORD now = GetTickCount();
	if (app->overlay_visible && (now - app->last_overlay_toggle_ms) < 180UL)
		return;
	app->last_overlay_toggle_ms = now;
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

static unsigned long fs_now_ms(void);

static void overlay_exit_to_hub(struct fs_app *app, int exited_ok, const char *err)
{
	int ended_ed = app->overlay_ed_idx;
	int was_custom = (ended_ed < 0);
	const struct fs_edition_desc *ed = (!was_custom) ? fs_editions_get(ended_ed) : NULL;
	int has_bridge = (ed && ed->bridge_mode != FS_BRIDGE_NONE) ? 1 : 0;
	int sync_scope = (!was_custom) ? fs_cloud_scope_for_edition(ended_ed) : -1;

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

	fs_faberlive_set_presence(&app->live, "faberonline", "In FaberOnline Hub", 0);
	fs_discord_set_activity(&app->discord, "In FaberOnline Hub", "Browsing Lobbies & Workshop", 1, 16);
	{
		struct fs_faberce_cosmetics reloaded;
		if (fs_faberlive_cosmetics_load(app->suite_root, &reloaded))
		{
			if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
			app->live.cosmetics = reloaded;
			app->live.cosmetics.has_file = 1;
			if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
			InterlockedExchange(&app->live.req_heartbeat, 1);
			if (app->live.worker_event) SetEvent((HANDLE)app->live.worker_event);
		}
	}
	if (exited_ok && sync_scope >= 0 && has_bridge && app->live.account_signed_in)
	{
		fs_faberlive_cloud_push_scope_async(&app->live, sync_scope);
		fs_faberlive_cloud_push_scope_async(&app->live, FS_CLOUD_SCOPE_SUITE);
	}
	{
		unsigned long elapsed_ms = (app->pre_session_start_ms > 0) ? (fs_now_ms() - app->pre_session_start_ms) : 0UL;
		int dxp = app->live.stats.career_xp - app->pre_session_xp;
		int dcr = app->live.seasons.credits_balance - app->pre_session_cr;
		int dmat = app->live.stats.total_matches - app->pre_session_matches;
		int dmed = app->live.stats.total_medals - app->pre_session_medals;
		if (dxp < 0) dxp = 0;
		if (dcr < 0) dcr = 0;
		if (dmat < 0) dmat = 0;
		if (dmed < 0) dmed = 0;
		if (ended_ed >= 0 && !was_custom && (elapsed_ms >= 10000UL || dxp > 0 || dcr > 0 || dmat > 0 || dmed > 0))
		{
			int dmin = (int)(elapsed_ms / 60000UL);
			if (dmin < 1) dmin = 1;
			app->social_v4.recap.valid = 1;
			app->social_v4.recap.dismissed = 0;
			app->social_v4.recap.edition_idx = ended_ed;
			snprintf(app->social_v4.recap.edition_title, sizeof(app->social_v4.recap.edition_title), "%s", ed ? ed->title : "Halo CE");
			snprintf(app->social_v4.recap.map_name, sizeof(app->social_v4.recap.map_name), "%s",
				app->last_launched_map[0] ? app->last_launched_map : "Session Complete");
			app->social_v4.recap.duration_min = dmin;
			app->social_v4.recap.xp_delta = dxp;
			app->social_v4.recap.cr_delta = dcr;
			app->social_v4.recap.matches_delta = dmat;
			app->social_v4.recap.medals_delta = dmed;
		}
		app->pre_session_start_ms = 0;
		app->last_launched_map[0] = '\0';
		fs_faberlive_poll_async(&app->live);
	}
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	rebuild_visible_list(app);

	if (!exited_ok && err && err[0])
		show_toast(app, err);
	else if (app->live.account_signed_in && sync_scope >= 0 && has_bridge)
		show_toast(app, "Returned cleanly to FaberOnline Hub - syncing saves to HaloStats.cc...");
	else
		show_toast(app, "Returned cleanly to FaberOnline Hub.");
}

static unsigned long fs_now_ms(void)
{
#ifdef _WIN32
	return (unsigned long)GetTickCount();
#else
	return (unsigned long)SDL_GetTicks();
#endif
}

static void switch_hub_panel(struct fs_app *app, int new_panel)
{
	if (new_panel < 0) new_panel = 0;
	if (new_panel >= FS_HUB_PANEL_COUNT) new_panel = FS_HUB_PANEL_COUNT - 1;
	if (app->hub_panel != new_panel)
	{
		app->hub_panel = new_panel;
		app->blade_anim_ms = fs_now_ms();
		app->blade_anim_t = (app->cfg.smooth_motion && !app->dump_headless) ? 0.0f : 1.0f;
		fs_audio_play(&app->audio, FS_SFX_BLADE);
	}
	if (app->onboarding.open || new_panel == FS_PANEL_SPARTAN || new_panel == FS_PANEL_WORKSHOP || new_panel == FS_PANEL_LOBBIES)
		SDL_StartTextInput(app->window);
	else if (!app->cg_modal_open)
		SDL_StopTextInput(app->window);

	if (new_panel == FS_PANEL_SPARTAN)
	{
		fs_faberlive_poll_async(&app->live);
		fs_faberlive_refresh_stats_async(&app->live);
	}
	else if (new_panel == FS_PANEL_WORKSHOP)
	{
		if (!app->packs.catalog_loaded)
			fs_pack_workshop_refresh_async(&app->packs, &app->live);
		if (!app->theme_ws.catalog_loaded)
			fs_theme_workshop_refresh_async(&app->theme_ws, &app->live);
		fs_fileshare_scan_local(&app->fileshare, &app->cfg);
	}
	else if (new_panel == FS_PANEL_COMMUNITY || new_panel == FS_PANEL_LOBBIES)
	{
		fs_faberlive_poll_async(&app->live);
	}
}

static void toggle_drawer(struct fs_app *app, int drawer_id)
{
	int next = (app->active_drawer == drawer_id) ? 0 : drawer_id;
	app->active_drawer = next;
	app->drawer_anim_ms = fs_now_ms();
	app->drawer_anim_t = (app->cfg.smooth_motion && !app->dump_headless) ? 0.0f : 1.0f;
	fs_audio_play(&app->audio, next ? FS_SFX_CLICK : FS_SFX_BACK);
	if (next == 2)
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
}

static void update_hub_animations(struct fs_app *app)
{
	unsigned long now = fs_now_ms();
	int anim_on = (app->cfg.smooth_motion && !app->dump_headless) ? 1 : 0;
	if (!anim_on)
	{
		app->blade_anim_t = 1.0f;
		app->drawer_anim_t = app->active_drawer ? 1.0f : 0.0f;
		app->rail_anim_t = (app->cfg.fireteam_rail_open && !app->no_fireteam_flag) ? 1.0f : 0.0f;
		return;
	}
	{
		float bt = (float)(now - app->blade_anim_ms) / 150.0f;
		float dt = (float)(now - app->drawer_anim_ms) / 150.0f;
		float rt = (float)(now - app->rail_anim_ms) / 150.0f;
		if (bt > 1.0f) bt = 1.0f;
		if (bt < 0.0f) bt = 0.0f;
		app->blade_anim_t = 1.0f - (1.0f - bt) * (1.0f - bt) * (1.0f - bt);
		if (dt > 1.0f) dt = 1.0f;
		if (dt < 0.0f) dt = 0.0f;
		dt = 1.0f - (1.0f - dt) * (1.0f - dt) * (1.0f - dt);
		app->drawer_anim_t = app->active_drawer ? dt : (1.0f - dt);
		if (rt > 1.0f) rt = 1.0f;
		if (rt < 0.0f) rt = 0.0f;
		rt = 1.0f - (1.0f - rt) * (1.0f - rt) * (1.0f - rt);
		app->rail_anim_t = (app->cfg.fireteam_rail_open && !app->no_fireteam_flag) ? rt : (1.0f - rt);
	}
}

static void launch_edition_full(struct fs_app *app, int ed_idx, const char *args_opt, const char *join_token)
{
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	char err[256] = "";
	unsigned long host_pid = 0;
	int has_bridge, is_untracked;

	if (!ed) return;
	has_bridge = (ed->bridge_mode != FS_BRIDGE_NONE) ? 1 : 0;
	is_untracked = (!has_bridge) ? 1 : 0;
	if (!app->rt[ed_idx].installed && !app->rt[ed_idx].exe_present)
	{
		if (ed_idx == FS_ED_MANTLECS || (ed->github_repo && ed->github_repo[0]))
		{
			int is_beta = (ed_idx == FS_ED_MANTLECS && _stricmp(app->cfg.mantlecs_channel, "beta") == 0);
			fs_downloads_queue_edition(&app->downloads, ed_idx, is_beta);
			app->active_drawer = 1;
			app->drawer_anim_ms = fs_now_ms();
			show_toast(app, "Queued download in Downloads Drawer.");
			return;
		}
		show_toast(app, "Edition not installed yet - configure in Settings Drawer.");
		app->active_drawer = 2;
		app->drawer_anim_ms = fs_now_ms();
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}
	if (!app->rt[ed_idx].data_ready)
	{
		if (ed_idx == FS_ED_SPV3)
		{
			show_toast(app, "Missing SPV3.4 maps - acquire or import in Downloads Drawer.");
			app->active_drawer = 1;
		}
		else if (ed_idx == FS_ED_STUBBS)
		{
			show_toast(app, "Missing Stubbs maps - use IMPORT STUBBS .ISO in Settings Drawer.");
			app->active_drawer = 2;
		}
		else
		{
			show_toast(app, "Missing maps\\ui.map - import in Settings Drawer.");
			app->active_drawer = 2;
		}
		app->drawer_anim_ms = fs_now_ms();
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}

	if (fs_faberlive_guide_is_open())
		fs_faberlive_guide_close(&app->live);
	if (app->live.cosmetics.dirty_local)
		fs_faberlive_cosmetics_save(&app->live);
	fs_faberlive_cloud_wait_idle(&app->live, 4000);
	fs_faberlive_set_presence(&app->live, ed->slug, ed->title, is_untracked);
	fs_discord_set_activity(&app->discord, ed->title,
		(join_token && join_token[0]) ? "In Multiplayer Lobby" : "In-Game Session", 1, 16);
	fs_audio_play(&app->audio, FS_SFX_LAUNCH);

#ifdef _WIN32
	host_pid = has_bridge ? app->overlay_host_pid : 0UL;
#endif
	{
		const char *j_addr = NULL, *j_inv = NULL;
		const char *mp = args_opt ? strstr(args_opt, "+map ") : NULL;
		if (join_token && join_token[0])
		{
			if (strchr(join_token, ':') || strchr(join_token, '.'))
				j_addr = join_token;
			else
				j_inv = join_token;
		}
		app->pre_session_xp = app->live.stats.career_xp;
		app->pre_session_cr = app->live.seasons.credits_balance;
		app->pre_session_matches = app->live.stats.total_matches;
		app->pre_session_medals = app->live.stats.total_medals;
		app->pre_session_start_ms = fs_now_ms();
		app->last_launched_map[0] = '\0';
		if (mp)
		{
			size_t mi = 0;
			mp += 5;
			while (*mp == ' ') mp++;
			while (mp[mi] && mp[mi] != ' ' && mp[mi] != '\t' && mi + 1 < sizeof(app->last_launched_map))
			{
				app->last_launched_map[mi] = mp[mi];
				mi++;
			}
			app->last_launched_map[mi] = '\0';
		}
		if (!fs_session_start_with_join(&app->session, ed_idx, args_opt, j_addr, j_inv, app->suite_root, &app->cfg, host_pid, err, sizeof(err)))
		{
			app->pre_session_start_ms = 0;
			app->last_launched_map[0] = '\0';
			fs_faberlive_set_presence(&app->live, "faberonline", "In FaberOnline Hub", 0);
			fs_discord_set_activity(&app->discord, "In FaberOnline Hub", "Browsing Lobbies & Workshop", 1, 16);
			if (err[0]) show_toast(app, err);
			return;
		}
	}

	app->overlay_mode = 1;
	app->overlay_visible = 0;
	app->overlay_ed_idx = ed_idx;
	app->active_drawer = 0;
	app->live.suppress_auto_heartbeat = (ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_SPV3) ? 1 : 0;
	app->live_ui.overlay_active = 1;
	app->live_ui.overlay_ed_idx = ed_idx;
	app->live_ui.overlay_is_external = is_untracked;
	snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ed->title);
#ifdef _WIN32
	if (app->ev_overlay_toggle) ResetEvent(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) ResetEvent(app->ev_overlay_guide);
	if (app->ev_legacy_toggle) ResetEvent(app->ev_legacy_toggle);
	if (app->ev_legacy_guide) ResetEvent(app->ev_legacy_guide);
#endif
	SDL_StopTextInput(app->window);
	SDL_HideWindow(app->window);
}

static void launch_edition_by_id_with_join(struct fs_app *app, int ed_idx, const char *join_token)
{
	launch_edition_full(app, ed_idx, "", join_token);
}

static void launch_edition_by_id(struct fs_app *app, int ed_idx)
{
	launch_edition_full(app, ed_idx, "", NULL);
}

static int first_active_invite(const struct fs_app *app, struct fs_invite_entry *out_inv)
{
	int found = 0, i;
	if (!app || !out_inv) return 0;
#ifdef _WIN32
	if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
	for (i = 0; i < app->live.invite_count; i++)
	{
		if (!app->live.invites[i].dismissed && app->live.invites[i].from_name[0])
		{
			*out_inv = app->live.invites[i];
			found = 1;
			break;
		}
	}
#ifdef _WIN32
	if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
	return found;
}

static int v4_pack_is_installed_and_enabled(const char *pack_id, int *out_auto_enabled)
{
	int cnt = shared_forge_packs_count();
	int i;
	if (out_auto_enabled) *out_auto_enabled = 0;
	if (!pack_id || !pack_id[0]) return 1;
	for (i = 0; i < cnt; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		if (pi && pi->active && _stricmp(pi->id, pack_id) == 0)
		{
			if (!pi->enabled)
			{
				shared_forge_packs_toggle_enabled(i);
				if (out_auto_enabled) *out_auto_enabled = 1;
			}
			return 1;
		}
	}
	return 0;
}

static void v4_join_lobby_entry(struct fs_app *app, const struct fs_lobby_entry *lb)
{
	int ed_idx, k, c, queued_missing = 0, auto_enabled_any = 0;
	if (!app || !lb) return;
	ed_idx = fs_editions_find_by_slug(lb->edition);
	if (ed_idx < 0) ed_idx = FS_ED_FABERCE;

	shared_forge_packs_scan(1);
	for (k = 0; k < lb->required_pack_count && k < 8; k++)
	{
		const char *req_id = lb->required_packs[k];
		int was_disabled = 0;
		int found_cat = 0;
		if (!req_id[0] || v4_pack_is_installed_and_enabled(req_id, &was_disabled))
		{
			if (was_disabled) auto_enabled_any++;
			continue;
		}
		if (!app->packs.catalog_loaded)
		{
			app->social_v4.deferred_join_lobby = *lb;
			app->social_v4.deferred_join_pending = 1;
			fs_pack_workshop_refresh_async(&app->packs, &app->live);
			show_toast(app, "Syncing Workshop catalog to resolve required .ofpack mods...");
			return;
		}
		for (c = 0; c < app->packs.catalog_count; c++)
		{
			if (_stricmp(app->packs.catalog[c].pack_id, req_id) == 0 && app->packs.catalog[c].download_url[0])
			{
				fs_downloads_queue_pack_verified(&app->downloads,
					app->packs.catalog[c].pack_id,
					app->packs.catalog[c].title,
					app->packs.catalog[c].download_url,
					app->packs.catalog[c].sha256);
				queued_missing++;
				found_cat = 1;
				break;
			}
		}
		if (!found_cat)
		{
			char msg[160];
			snprintf(msg, sizeof(msg), "Missing uncataloged pack: %s - ask host or install manually.", req_id);
			show_toast(app, msg);
			return;
		}
	}
	if (auto_enabled_any > 0)
		show_toast(app, "Auto-enabled required local SharedForge .ofpack mod(s).");

	if (queued_missing > 0)
	{
		app->downloads.last_pack_failed = 0;
		app->social_v4.pending_launch_ready = 0;
		app->social_v4.pending_join_pack_count = lb->required_pack_count;
		if (app->social_v4.pending_join_pack_count > 8) app->social_v4.pending_join_pack_count = 8;
		app->social_v4.pending_join_total = app->social_v4.pending_join_pack_count;
		if (app->social_v4.pending_join_pack_count > 0)
			memcpy(app->social_v4.pending_join_packs, lb->required_packs, sizeof(app->social_v4.pending_join_packs));
		snprintf(app->social_v4.pending_join_slug, sizeof(app->social_v4.pending_join_slug), "%s", lb->edition);
		snprintf(app->social_v4.pending_join_token, sizeof(app->social_v4.pending_join_token), "%s", lb->connect_token);
		app->active_drawer = 1;
		app->drawer_anim_ms = fs_now_ms();
		show_toast(app, "Downloading & verifying required .ofpack mods before auto-joining...");
		return;
	}

#ifdef _WIN32
	/* If caller leads a Fireteam, broadcast required_packs & connect_token to squadmates */
	if (app->social_v4.party_id[0] && !app->social_v4.preview_mode)
	{
		const char *apid = fs_faberlive_active_profile_id(&app->live);
		const char *spid = (apid && apid[0]) ? apid : app->live.player_id;
		int is_ldr = (!app->social_v4.party_leader_id[0] || strcmp(app->social_v4.party_leader_id, spid) == 0);
		if (is_ldr)
		{
			char packs_csv[64] = "";
			size_t off = 0;
			int pi;
			for (pi = 0; pi < lb->required_pack_count && pi < 8; pi++)
			{
				if (!lb->required_packs[pi][0]) continue;
				if (off + strlen(lb->required_packs[pi]) + 2 < sizeof(packs_csv))
					off += (size_t)snprintf(packs_csv + off, sizeof(packs_csv) - off, "%s%s", off > 0 ? "," : "", lb->required_packs[pi]);
			}
			if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
			snprintf(app->social_v4.post_p1, sizeof(app->social_v4.post_p1), "%s", lb->edition[0] ? lb->edition : "faberce");
			snprintf(app->social_v4.post_p3, sizeof(app->social_v4.post_p3), "%s", packs_csv);
			snprintf(app->social_v4.post_p4, sizeof(app->social_v4.post_p4), "%s", lb->connect_token);
			if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
			InterlockedExchange(&app->social_v4.req_post_kind, 6);
			if (app->social_v4.ev) SetEvent((HANDLE)app->social_v4.ev);
		}
	}
#endif

	launch_edition_by_id_with_join(app, ed_idx, lb->connect_token);
}

static void handle_v4_action(struct fs_app *app, const struct fs_v4_action *act)
{
	if (!app || !act || act->kind == FS_V4_ACT_NONE) return;
	if (act->kind == FS_V4_ACT_OPEN_BLADE)
		switch_hub_panel(app, act->int_arg);
	else if (act->kind == FS_V4_ACT_PLAY_EDITION)
		launch_edition_by_id(app, act->int_arg);
	else if (act->kind == FS_V4_ACT_JOIN_LOBBY && act->int_arg >= 0)
	{
		struct fs_lobby_entry lb_copy;
		int valid = 0;
#ifdef _WIN32
		if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
		if (act->int_arg < app->social_v4.lobby_count)
		{
			lb_copy = app->social_v4.lobbies[act->int_arg];
			valid = 1;
		}
#ifdef _WIN32
		if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
		if (valid)
			v4_join_lobby_entry(app, &lb_copy);
	}
	else if (act->kind == FS_V4_ACT_HOST_LOBBY)
	{
		int ed_idx = fs_editions_find_by_slug(act->slug);
		if (ed_idx < 0) ed_idx = FS_ED_FABERCE;
		launch_edition_by_id(app, ed_idx);
	}
	else if (act->kind == FS_V4_ACT_OPEN_FILESHARE)
	{
		app->workshop_subtab = 1;
		switch_hub_panel(app, FS_PANEL_WORKSHOP);
	}
	else if (act->kind == FS_V4_ACT_LAUNCH_FIRETEAM)
	{
		int ed_idx = fs_editions_find_by_slug(act->slug);
		if (ed_idx < 0) ed_idx = FS_ED_FABERCE;
		fs_audio_play(&app->audio, FS_SFX_INVITE);
		launch_edition_by_id(app, ed_idx);
	}
	else if (act->kind == FS_V4_ACT_OPEN_SEASONS)
	{
		switch_hub_panel(app, FS_PANEL_SPARTAN);
		app->live_ui.active_tab = FS_LIVE_TAB_CUSTOMIZE;
		app->live_ui.custom_subtab = 2;
		app->live_ui.season_cat_tab = 5;
		app->live_ui.season_page = 0;
		fs_audio_play(&app->audio, FS_SFX_BLADE);
	}
	else if (act->kind == FS_V4_ACT_TOGGLE_FIRETEAM)
	{
		app->cfg.fireteam_rail_open ^= 1;
		app->rail_anim_ms = fs_now_ms();
		fs_config_save(&app->cfg, app->toml_path);
		fs_audio_play(&app->audio, FS_SFX_BLADE);
	}
	else if (act->kind == FS_V4_ACT_CANCEL_AUTO_JOIN)
	{
		app->social_v4.pending_join_slug[0] = '\0';
		app->social_v4.pending_join_token[0] = '\0';
		app->social_v4.pending_join_pack_count = 0;
		app->social_v4.pending_join_total = 0;
		app->social_v4.deferred_join_pending = 0;
		app->social_v4.pending_launch_ready = 0;
		show_toast(app, "Cancelled pending modded lobby auto-join.");
	}
	else if (act->kind == FS_V4_ACT_TOAST && act->str_arg[0])
		show_toast(app, act->str_arg);
}

static void launch_custom_game(struct fs_app *app, int cg_idx)
{
	const struct fs_custom_game *cg;
	char err[256] = "";
	unsigned long host_pid = 0;

	if (cg_idx < 0 || cg_idx >= app->custom_games.count) return;
	cg = &app->custom_games.items[cg_idx];
	if (fs_faberlive_guide_is_open())
		fs_faberlive_guide_close(&app->live);
	/* Presence strictly reports "Custom" (no tracking/achievements) */
	fs_faberlive_set_presence(&app->live, "custom", "Custom", 1);
#ifdef _WIN32
	host_pid = app->overlay_host_pid;
#endif
	if (!fs_session_start_custom(&app->session, cg, host_pid, err, sizeof(err)))
	{
		fs_faberlive_set_presence(&app->live, "faberonline", "In FaberOnline Hub", 0);
		if (err[0]) show_toast(app, err);
		return;
	}

	app->overlay_mode = 1;
	app->overlay_visible = 0;
	app->overlay_ed_idx = -1;
	app->live.suppress_auto_heartbeat = 0;
	app->live_ui.overlay_active = 1;
	app->live_ui.overlay_ed_idx = -1;
	app->live_ui.overlay_is_external = 1;
	snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", "Custom");
#ifdef _WIN32
	if (app->ev_overlay_toggle) ResetEvent(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) ResetEvent(app->ev_overlay_guide);
	if (app->ev_legacy_toggle) ResetEvent(app->ev_legacy_toggle);
	if (app->ev_legacy_guide) ResetEvent(app->ev_legacy_guide);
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
	float body_w;
	float body_h;
	SDL_FRect id_card;
	SDL_FRect btn_search, btn_dl, btn_audio, btn_settings, btn_fireteam;
	SDL_FRect btn_guide, btn_credits;
	SDL_FRect fireteam_rail, drawer_rect;
	SDL_FRect credits_modal, live_modal;
	SDL_FRect guide_modal, guide_hdr, guide_content;
	SDL_FRect btn_guide_back, btn_guide_reload, btn_guide_ext, btn_guide_close;
	SDL_FRect hub_spine[FS_HUB_PANEL_COUNT];
	SDL_FRect hub_active;
	SDL_FRect hub_content;
};

struct fs_hub_panel_desc
{
	const char *num;
	const char *title;
	const char *tag3;
	const char *sub;
	unsigned char r, g, b;
};

static const struct fs_hub_panel_desc k_hub_panels[FS_HUB_PANEL_COUNT] = {
	{ "01", "COMMUNITY", "COM", "Events, Quick Play, Lobbies & Weekly Challenges", 74, 192, 255 },
	{ "02", "PLAY",      "PLY", "Installed Halo Editions & Custom Shortcuts",      56, 189, 248 },
	{ "03", "LOBBIES",   "LBY", "Custom Games Browser, LFG & Global Comms",        52, 211, 153 },
	{ "04", "WORKSHOP",  "WRK", "SharedForge .ofpack Kits & F10 File Share",       79, 209, 197 },
	{ "05", "SPARTAN",   "SPT", "Dossier, Emblems, Nameplates, Friends & Stats",  245, 184,  61 }
};

static void compute_chrome_metrics_ex(const struct fs_app *app, float w, float h, int hub_panel, struct fs_chrome_metrics *M)
{
	float s = compute_ui_scale(w, h);
	float btn_y, btn_h, gap, total_right_w, cur_x;
	float px, py, pw, ph, spine_w, sgap, left_w, right_w, hdr_h, rail_w;
	int i, left_n, right_n;
	int active_drawer = app ? app->active_drawer : 0;
	float rail_t = app ? app->rail_anim_t : 0.0f;
	float drawer_t = app ? app->drawer_anim_t : 0.0f;
	int no_ft = app ? app->no_fireteam_flag : 1;

	if (hub_panel < 0) hub_panel = 0;
	if (hub_panel >= FS_HUB_PANEL_COUNT) hub_panel = FS_HUB_PANEL_COUNT - 1;

	memset(M, 0, sizeof(*M));
	M->s = s;
	M->top_h = floorf(66.0f * s);
	M->bot_h = floorf(34.0f * s);
	M->body_w = w;
	M->body_h = h - M->top_h - M->bot_h;

	btn_h = floorf(30.0f * s);
	btn_y = floorf((M->top_h - btn_h) * 0.5f);
	gap = floorf(6.0f * s);

	M->btn_search.w = (w >= 1140.0f) ? floorf(148.0f * s) : floorf(96.0f * s);
	M->btn_search.h = btn_h;
	M->btn_dl.w = floorf(74.0f * s);        M->btn_dl.h = btn_h;
	M->btn_audio.w = floorf(84.0f * s);     M->btn_audio.h = btn_h;
	M->btn_settings.w = floorf(86.0f * s);  M->btn_settings.h = btn_h;
	M->btn_fireteam.w = floorf(92.0f * s);  M->btn_fireteam.h = btn_h;
	M->id_card.w = floorf(236.0f * s);      M->id_card.h = floorf(46.0f * s);

	total_right_w = M->btn_search.w + M->id_card.w + M->btn_dl.w + M->btn_audio.w + M->btn_settings.w + M->btn_fireteam.w + gap * 5.0f;
	cur_x = w - floorf(16.0f * s) - total_right_w;
	if (cur_x < floorf(290.0f * s))
	{
		M->id_card.w = floorf(184.0f * s);
		M->btn_search.w = floorf(86.0f * s);
		total_right_w = M->btn_search.w + M->id_card.w + M->btn_dl.w + M->btn_audio.w + M->btn_settings.w + M->btn_fireteam.w + gap * 5.0f;
		cur_x = w - floorf(16.0f * s) - total_right_w;
	}

	M->btn_search.x = cur_x; M->btn_search.y = btn_y;
	cur_x += M->btn_search.w + gap;
	M->id_card.x = cur_x; M->id_card.y = floorf((M->top_h - M->id_card.h) * 0.5f);
	cur_x += M->id_card.w + gap;
	M->btn_dl.x = cur_x; M->btn_dl.y = btn_y;
	cur_x += M->btn_dl.w + gap;
	M->btn_audio.x = cur_x; M->btn_audio.y = btn_y;
	cur_x += M->btn_audio.w + gap;
	M->btn_settings.x = cur_x; M->btn_settings.y = btn_y;
	cur_x += M->btn_settings.w + gap;
	M->btn_fireteam.x = cur_x; M->btn_fireteam.y = btn_y;

	M->btn_guide = M->btn_settings;
	M->btn_credits = M->btn_fireteam;

	/* Stepped 5-Blade Geometry + Collapsible 48px->234px Fireteam Dock */
	px = floorf(14.0f * s);
	py = M->top_h + floorf(10.0f * s);
	ph = M->body_h - floorf(20.0f * s);
	{
		float dock_w = floorf(48.0f * s);
		float full_w = floorf(234.0f * s);
		rail_w = (w >= 960.0f && !no_ft) ? floorf(dock_w + (full_w - dock_w) * rail_t) : 0.0f;
	}
	pw = w - px * 2.0f - (rail_w > 0.0f ? (rail_w + floorf(10.0f * s)) : 0.0f);
	if (rail_w > 0.0f)
	{
		M->fireteam_rail.x = px + pw + floorf(10.0f * s);
		M->fireteam_rail.y = py;
		M->fireteam_rail.w = rail_w;
		M->fireteam_rail.h = ph;
	}

	{
		float dw = (active_drawer == 2) ? floorf(880.0f * s) : floorf(640.0f * s);
		if (dw > w - floorf(36.0f * s)) dw = w - floorf(36.0f * s);
		M->drawer_rect.w = dw;
		M->drawer_rect.h = ph;
		M->drawer_rect.y = py;
		M->drawer_rect.x = w - dw * (drawer_t > 0.001f ? drawer_t : 1.0f) - floorf(14.0f * s);
	}

	spine_w = floorf(44.0f * s);
	sgap = floorf(5.0f * s);
	left_n = hub_panel;
	right_n = (FS_HUB_PANEL_COUNT - 1) - hub_panel;
	left_w = (float)left_n * (spine_w + sgap);
	right_w = (float)right_n * (spine_w + sgap);

	for (i = 0; i < hub_panel; i++)
	{
		float step = (float)(hub_panel - i) * floorf(7.0f * s);
		M->hub_spine[i].x = px + (float)i * (spine_w + sgap);
		M->hub_spine[i].y = py + step;
		M->hub_spine[i].w = spine_w;
		M->hub_spine[i].h = ph - step * 2.0f;
	}
	for (i = hub_panel + 1; i < FS_HUB_PANEL_COUNT; i++)
	{
		int ord = i - (hub_panel + 1);
		float step = (float)(i - hub_panel) * floorf(7.0f * s);
		float rx0 = px + pw - right_w + sgap;
		M->hub_spine[i].x = rx0 + (float)ord * (spine_w + sgap);
		M->hub_spine[i].y = py + step;
		M->hub_spine[i].w = spine_w;
		M->hub_spine[i].h = ph - step * 2.0f;
	}

	M->hub_active.x = px + left_w;
	M->hub_active.y = py;
	M->hub_active.w = pw - left_w - right_w;
	M->hub_active.h = ph;
	M->hub_spine[hub_panel] = M->hub_active;

	hdr_h = floorf(42.0f * s);
	M->hub_content.x = M->hub_active.x + floorf(14.0f * s);
	M->hub_content.y = M->hub_active.y + hdr_h + floorf(6.0f * s);
	M->hub_content.w = M->hub_active.w - floorf(28.0f * s);
	M->hub_content.h = M->hub_active.h - hdr_h - floorf(16.0f * s);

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

static void compute_chrome_metrics(float w, float h, int hub_panel, struct fs_chrome_metrics *M)
{
	compute_chrome_metrics_ex(NULL, w, h, hub_panel, M);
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
	compute_chrome_metrics((float)app->win_w, (float)app->win_h, app->hub_panel, &M);
	guide_render_to_logical(app, &M.guide_content, &lx, &ly, &lw, &lh);
	if (do_open)
		fs_faberlive_guide_open(&app->live, app->window, lx, ly, lw, lh);
	else
		fs_faberlive_guide_resize(lx, ly, lw, lh, 1);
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
	case FS_ED_MANTLECS:        return "MODDING TOOL";
	case FS_ED_OPENCE:          return "EXTERNAL";
	case FS_ED_CONTENT_EVOLVED: return "EXTERNAL";
	case FS_ED_CHUPATHINGY:     return "EXTERNAL";
	default:                    return "SUITE";
	}
}

static void cycle_overlay_theme(struct fs_app *app)
{
	char msg[128];
	const struct fs_overlay_theme_entry *th;
	if (!app->overlay_mode && app->screen != FS_SCREEN_LIVE)
	{
		show_toast(app, "Themes apply to [Alt+F1] In-Game Overlay only.");
		return;
	}
	fs_overlay_theme_cycle_next(&app->ov_themes);
	th = fs_overlay_theme_active(&app->ov_themes);
	if (th)
	{
		snprintf(app->cfg.overlay_theme, sizeof(app->cfg.overlay_theme), "%s", th->folder);
		fs_config_save(&app->cfg, app->toml_path);
		fs_art_clear_text_cache(&app->art);
		snprintf(msg, sizeof(msg), "Overlay theme set to %s (Overlay only)", th->name);
		show_toast(app, msg);
	}
}

static void open_custom_game_modal(struct fs_app *app, int edit_idx)
{
	app->cg_modal_open = 1;
	app->cg_edit_idx = edit_idx;
	app->cg_focus = 1;
	if (edit_idx >= 0 && edit_idx < app->custom_games.count)
	{
		app->cg_draft = app->custom_games.items[edit_idx];
	}
	else
	{
		memset(&app->cg_draft, 0, sizeof(app->cg_draft));
		snprintf(app->cg_draft.description, sizeof(app->cg_draft.description), "Custom PC Shortcut (Overlay Only)");
		snprintf(app->cg_draft.solid_color, sizeof(app->cg_draft.solid_color), "#1C3B5E");
		app->cg_draft.artwork_mode = FS_CUSTOM_ART_PRESET;
		app->cg_draft.preset_id = 0;
	}
	SDL_StartTextInput(app->window);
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
	fs_art_draw_pill(&app->art, x, y, 114.0f * cs, 22.0f * cs, pill,
		T->chrome_r, T->chrome_g, T->chrome_b, 230, pr, pg, pb, 215, pr, pg, pb, 1, sc_px(10.0f, cs));
}

struct fs_play_row
{
	int kind; /* 0=builtin edition, 1=custom game, 2=more editions toggle */
	int idx;  /* ed_idx, cg_idx, or hidden_count */
};

static int play_is_edition_installed(const struct fs_app *app, int ed_idx)
{
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	return (r->installed || r->exe_present) ? 1 : 0;
}

static int build_play_rows(const struct fs_app *app, struct fs_play_row *out_rows, int max_rows)
{
	int i, installed_cnt = 0, hidden_cnt = 0, n = 0;

	for (i = 0; i < app->vis_count; i++)
	{
		if (play_is_edition_installed(app, app->vis_indices[i]))
			installed_cnt++;
	}
	for (i = 0; i < app->vis_count && n < max_rows; i++)
	{
		int ed_idx = app->vis_indices[i];
		int primary = play_is_edition_installed(app, ed_idx) ||
			(installed_cnt == 0 && (ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_OPENFORGE));
		if (primary)
		{
			out_rows[n].kind = 0;
			out_rows[n].idx = ed_idx;
			n++;
		}
		else
		{
			hidden_cnt++;
		}
	}
	for (i = 0; i < app->custom_games.count && n < max_rows; i++)
	{
		out_rows[n].kind = 1;
		out_rows[n].idx = i;
		n++;
	}
	if (hidden_cnt > 0 && n < max_rows)
	{
		out_rows[n].kind = 2;
		out_rows[n].idx = hidden_cnt;
		n++;
		if (app->play_show_more)
		{
			for (i = 0; i < app->vis_count && n < max_rows; i++)
			{
				int ed_idx = app->vis_indices[i];
				int primary = play_is_edition_installed(app, ed_idx) ||
					(installed_cnt == 0 && (ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_OPENFORGE));
				if (!primary)
				{
					out_rows[n].kind = 0;
					out_rows[n].idx = ed_idx;
					n++;
				}
			}
		}
	}
	return n;
}

static void draw_wireframe_top_btn(
	struct fs_app *app,
	const struct fs_theme_palette *T,
	const SDL_FRect *rc,
	const char *label,
	int active,
	unsigned char ar, unsigned char ag, unsigned char ab,
	float s)
{
	int hov = pt_in(app->mx, app->my, rc->x, rc->y, rc->w, rc->h);
	int px = sc_px(10.0f, s);
	int tw = fs_art_measure_text(&app->art, FS_FONT_BOLD, px, label);
	float tx = rc->x + (rc->w - (float)tw) * 0.5f;
	float ty = rc->y + (rc->h - (float)px) * 0.5f - 1.0f * s;
	if (tx < rc->x + 6.0f * s) tx = rc->x + 6.0f * s;
	fs_art_draw_rounded_box(&app->art, rc->x, rc->y, rc->w, rc->h, 6.0f * s,
		active ? ar : T->chrome_r, active ? ag : T->chrome_g, active ? ab : T->chrome_b,
		active ? 42 : (hov ? 190 : 120));
	fs_art_draw_rounded_outline(&app->art, rc->x, rc->y, rc->w, rc->h, 6.0f * s,
		(active || hov) ? ar : T->border_r, (active || hov) ? ag : T->border_g, (active || hov) ? ab : T->border_b,
		active ? 245 : (hov ? 225 : 150));
	if (active)
		fs_art_fill_rect(app->renderer, rc->x + 6.0f * s, rc->y + rc->h - 2.0f, rc->w - 12.0f * s, 2.0f, ar, ag, ab, 240);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, label, tx, ty, px,
		(active || hov) ? 255 : T->txt_r, (active || hov) ? 255 : T->txt_g, (active || hov) ? 255 : T->txt_b,
		255, rc->w - 10.0f * s);
}

static int resolve_map_launch_edition(const struct fs_app *app)
{
	struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
	int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
	static const int k_pref[4] = { FS_ED_FABERCE, FS_ED_OPENFORGE, FS_ED_OPENCE, FS_ED_XBOX };
	int i;
	if (app->selected_list_idx >= 0 && app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 0)
	{
		int ed_idx = rows[app->selected_list_idx].idx;
		if (ed_idx != FS_ED_MANTLECS && app->rt[ed_idx].exe_present && app->rt[ed_idx].data_ready)
			return ed_idx;
	}
	for (i = 0; i < 4; i++)
	{
		int ed_idx = k_pref[i];
		if (app->rt[ed_idx].exe_present && app->rt[ed_idx].data_ready)
			return ed_idx;
	}
	return FS_ED_FABERCE;
}

static void launch_map_in_edition(struct fs_app *app, const char *map_name, int open_forge)
{
	char args[128];
	int ed_idx;
	if (!map_name || !map_name[0]) return;
	if (open_forge)
	{
		if (app->rt[FS_ED_OPENFORGE].exe_present && app->rt[FS_ED_OPENFORGE].data_ready)
		{
			ed_idx = FS_ED_OPENFORGE;
			snprintf(args, sizeof(args), "+map %s", map_name);
		}
		else
		{
			ed_idx = FS_ED_FABERCE;
			snprintf(args, sizeof(args), "--forge-menu +map %s", map_name);
		}
	}
	else
	{
		ed_idx = resolve_map_launch_edition(app);
		snprintf(args, sizeof(args), "+map %s", map_name);
	}
	fs_audio_play(&app->audio, FS_SFX_LAUNCH);
	launch_edition_full(app, ed_idx, args, NULL);
}

static void execute_palette_item(struct fs_app *app, const struct fs_palette_item *it);

static void handle_gamepad_nav(struct fs_app *app, int btn)
{
	if (!app) return;
	app->gamepad_active = 1;

	if (btn == SDL_GAMEPAD_BUTTON_NORTH)
	{
		if (app->palette.open)
		{
			fs_palette_close(&app->palette);
			SDL_StopTextInput(app->window);
		}
		else if (!app->overlay_mode)
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			fs_palette_open(&app->palette);
			fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
			SDL_StartTextInput(app->window);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_EAST)
	{
		if (app->palette.open) { fs_palette_close(&app->palette); SDL_StopTextInput(app->window); }
		else if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		else if (app->onboarding.open)
		{
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
		}
		else if (app->cg_modal_open) { app->cg_modal_open = 0; app->cg_focus = 0; SDL_StopTextInput(app->window); }
		else if (app->overlay_mode && app->overlay_visible) overlay_hide(app);
		else if (app->active_drawer != 0) toggle_drawer(app, 0);
		else if (app->screen != FS_SCREEN_MAIN) app->screen = FS_SCREEN_MAIN;
		return;
	}
	if (app->overlay_mode)
	{
		if (btn == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER || btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT)
		{
			if (app->live_ui.active_tab > 0) { app->live_ui.active_tab--; fs_audio_play(&app->audio, FS_SFX_BLADE); }
		}
		else if (btn == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER || btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
		{
			if (app->live_ui.active_tab + 1 < FS_LIVE_TAB_COUNT) { app->live_ui.active_tab++; fs_audio_play(&app->audio, FS_SFX_BLADE); }
		}
		return;
	}
	if (app->palette.open)
	{
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP) fs_palette_move_sel(&app->palette, -1);
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN) fs_palette_move_sel(&app->palette, 1);
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH && app->palette.selected_idx >= 0 && app->palette.selected_idx < app->palette.count)
			execute_palette_item(app, &app->palette.items[app->palette.selected_idx]);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_WEST)
	{
		app->cfg.fireteam_rail_open ^= 1;
		app->rail_anim_ms = fs_now_ms();
		fs_config_save(&app->cfg, app->toml_path);
		fs_audio_play(&app->audio, FS_SFX_BLADE);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_START)
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		toggle_drawer(app, 2);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_BACK)
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		toggle_drawer(app, 1);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
	{
		if (app->hub_panel > 0) switch_hub_panel(app, app->hub_panel - 1);
		else switch_hub_panel(app, FS_HUB_PANEL_COUNT - 1);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
	{
		switch_hub_panel(app, (app->hub_panel + 1) % FS_HUB_PANEL_COUNT);
		return;
	}
	if (app->active_drawer == 2 && app->setup.view_mode == 0)
	{
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT && (app->setup.health_focus % 3) > 0) app->setup.health_focus--;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT && (app->setup.health_focus % 3) < 2) app->setup.health_focus++;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP && app->setup.health_focus >= 3) app->setup.health_focus -= 3;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN && app->setup.health_focus < 3) app->setup.health_focus += 3;
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH)
		{
			int res = fs_setup_activate_health_card(&app->setup, app->setup.health_focus, 0,
				app->suite_root, app->toml_path, &app->cfg, app->rt);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			if (res == 2) { app->active_drawer = 0; open_custom_game_modal(app, -1); }
			else if (res) rebuild_visible_list(app);
		}
		return;
	}
	if (app->hub_panel == FS_PANEL_PLAY)
	{
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP && app->selected_list_idx > 0)
		{
			app->selected_list_idx--;
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN && app->selected_list_idx + 1 < tot)
		{
			app->selected_list_idx++;
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT && app->play_subtab > 0)
		{
			app->play_subtab--;
			fs_audio_play(&app->audio, FS_SFX_BLADE);
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT && app->play_subtab < 2)
		{
			app->play_subtab++;
			fs_audio_play(&app->audio, FS_SFX_BLADE);
		}
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH && app->selected_list_idx >= 0 && app->selected_list_idx < tot)
		{
			if (rows[app->selected_list_idx].kind == 0)
				launch_edition_by_id(app, rows[app->selected_list_idx].idx);
			else if (rows[app->selected_list_idx].kind == 1)
				launch_custom_game(app, rows[app->selected_list_idx].idx);
		}
		return;
	}
	if (app->hub_panel == FS_PANEL_WORKSHOP)
	{
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP && app->workshop_subtab > 0)
		{
			app->workshop_subtab--;
			fs_audio_play(&app->audio, FS_SFX_BLADE);
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN && app->workshop_subtab < 4)
		{
			app->workshop_subtab++;
			if (app->workshop_subtab == 2 && app->theme_ws.tab == FS_TW_TAB_SUBMIT)
				app->theme_ws.tab = FS_TW_TAB_COMMUNITY;
			else if (app->workshop_subtab == 3)
				app->theme_ws.tab = FS_TW_TAB_SUBMIT;
			fs_audio_play(&app->audio, FS_SFX_BLADE);
		}
	}
}

static void execute_palette_item(struct fs_app *app, const struct fs_palette_item *it)
{
	char toast_msg[192] = "";
	fs_palette_close(&app->palette);
	SDL_StopTextInput(app->window);
	if (!it) return;
	fs_audio_play(&app->audio, FS_SFX_CLICK);
	if (it->kind == FS_PAL_EDITION)
	{
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int tot, ri;
		app->play_show_more = 1;
		app->play_subtab = 0;
		switch_hub_panel(app, FS_PANEL_PLAY);
		tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		for (ri = 0; ri < tot; ri++)
		{
			if (rows[ri].kind == 0 && rows[ri].idx == it->idx)
			{
				app->selected_list_idx = ri;
				break;
			}
		}
		if (it->idx >= 0 && it->idx < FS_EDITION_COUNT &&
			app->rt[it->idx].exe_present && app->rt[it->idx].data_ready)
		{
			fs_audio_play(&app->audio, FS_SFX_LAUNCH);
			launch_edition_by_id(app, it->idx);
		}
		else
		{
			show_toast(app, "Selected edition in PLAY.");
		}
	}
	else if (it->kind == FS_PAL_MAP)
	{
		if (it->idx >= 0 && it->idx < app->map_vault.count)
			launch_map_in_edition(app, app->map_vault.items[it->idx].scenario_name, 0);
	}
	else if (it->kind == FS_PAL_LOADOUT)
	{
		if (fs_loadouts_apply(&app->loadouts, it->idx, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			show_toast(app, toast_msg);
		switch_hub_panel(app, FS_PANEL_PLAY);
	}
	else if (it->kind == FS_PAL_LOBBY)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		act.kind = FS_V4_ACT_JOIN_LOBBY;
		act.int_arg = it->idx;
		handle_v4_action(app, &act);
	}
	else if (it->kind == FS_PAL_FRIEND)
	{
		switch_hub_panel(app, FS_PANEL_SPARTAN);
		app->live_ui.active_tab = FS_LIVE_TAB_FRIENDS;
	}
	else if (it->kind == FS_PAL_CMD)
	{
		if (it->idx == FS_PAL_CMD_DOWNLOADS) toggle_drawer(app, 1);
		else if (it->idx == FS_PAL_CMD_HEALTH) toggle_drawer(app, 2);
		else if (it->idx == FS_PAL_CMD_THEME)
		{
			app->workshop_subtab = 4;
			switch_hub_panel(app, FS_PANEL_WORKSHOP);
		}
		else if (it->idx == FS_PAL_CMD_HOST)
			switch_hub_panel(app, FS_PANEL_LOBBIES);
		else if (it->idx == FS_PAL_CMD_FIRETEAM)
		{
			app->cfg.fireteam_rail_open ^= 1;
			app->rail_anim_ms = fs_now_ms();
			fs_config_save(&app->cfg, app->toml_path);
			fs_audio_play(&app->audio, FS_SFX_BLADE);
		}
	}
}

static void render_hub_play_panel(struct fs_app *app, const struct fs_chrome_metrics *M, const struct fs_theme_palette *T)
{
	float s = M->s;
	float cx = M->hub_content.x, cy = M->hub_content.y, cw = M->hub_content.w, ch = M->hub_content.h;
	float list_w = (cw >= 780.0f * s) ? floorf(224.0f * s) : floorf(cw * 0.28f);
	float det_x = cx + list_w + floorf(12.0f * s);
	float det_w = cw - list_w - floorf(12.0f * s);
	float add_btn_h = floorf(32.0f * s);
	float list_h = ch - add_btn_h - floorf(8.0f * s);
	float row_h = floorf(44.0f * s), row_gap = floorf(5.0f * s);
	float sub_h = floorf(30.0f * s);
	float stage_y = cy + sub_h + floorf(8.0f * s);
	float stage_h = ch - sub_h - floorf(8.0f * s);
	struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
	int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
	int max_rows = (int)((list_h - 12.0f * s) / (row_h + row_gap));
	int i, active_packs = 0, total_packs;
	char mod_pill[48];
	static const char *const k_play_tabs[3] = { "OVERVIEW", "MAP VAULT", "MOD LOADOUTS" };
	static const float k_tab_x[3] = { 0.0f, 128.0f, 260.0f };
	static const float k_tab_w[3] = { 122.0f, 126.0f, 142.0f };

	if (max_rows < 1) max_rows = 1;
	if (tot <= 0) return;
	if (app->selected_list_idx >= tot) app->selected_list_idx = tot - 1;
	if (app->selected_list_idx < 0) app->selected_list_idx = 0;
	if (app->selected_list_idx < app->list_scroll) app->list_scroll = app->selected_list_idx;
	if (app->selected_list_idx >= app->list_scroll + max_rows) app->list_scroll = app->selected_list_idx - max_rows + 1;
	if (app->list_scroll < 0) app->list_scroll = 0;

	/* Left Compact Edition Selector Rail */
	fs_art_draw_glass_panel(&app->art, cx, cy, list_w, list_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);

	for (i = 0; i < max_rows && (app->list_scroll + i) < tot; i++)
	{
		int item_i = app->list_scroll + i;
		const struct fs_play_row *row = &rows[item_i];
		float ry = cy + 7.0f * s + (float)i * (row_h + row_gap);
		float rw = list_w - 14.0f * s;
		int sel = (item_i == app->selected_list_idx);
		int hov = pt_in(app->mx, app->my, cx + 7.0f * s, ry, rw, row_h);
		unsigned char ar = T->pri_r, ag = T->pri_g, ab = T->pri_b;
		const char *title = "";
		const char *sub = "";
		char tog_buf[48];
		SDL_Texture *thumb = NULL;
		unsigned char sr = 30, sg = 58, sb = 95;
		int use_solid = 0;

		if (row->kind == 0)
		{
			int ed_idx = row->idx;
			const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
			const struct fs_edition_runtime *r = &app->rt[ed_idx];
			fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
			title = ed->title;
			sub = (ed_idx == FS_ED_MANTLECS) ? (r->installed ? "PORTABLE READY" : "MOD TOOL") : r->status_label;
			thumb = app->art.card_art[ed_idx];
		}
		else if (row->kind == 1)
		{
			int cg_i = row->idx;
			const struct fs_custom_game *cg = &app->custom_games.items[cg_i];
			ar = 245; ag = 166; ab = 35;
			title = cg->name;
			sub = "CUSTOM .EXE";
			if (cg->artwork_mode == FS_CUSTOM_ART_IMAGE)
				thumb = fs_custom_games_get_image_tex(&app->custom_games, cg_i);
			else if (cg->artwork_mode == FS_CUSTOM_ART_PRESET)
				thumb = app->art.preset_tex[cg->preset_id % FS_CUSTOM_PRESET_COUNT];
			else
			{
				use_solid = 1;
				fs_custom_parse_solid_rgb(cg->solid_color, &sr, &sg, &sb);
			}
		}
		else
		{
			snprintf(tog_buf, sizeof(tog_buf), app->play_show_more ? "- HIDE (%d)" : "+ MORE (%d)", row->idx);
			ar = T->sec_r; ag = T->sec_g; ab = T->sec_b;
			fs_art_pill_button(&app->art, cx + 7.0f * s, ry + 4.0f * s, rw, row_h - 8.0f * s, tog_buf,
				hov, app->play_show_more, ar, ag, ab, sc_px(10.5f, s));
			continue;
		}

		fs_art_draw_glass_panel(&app->art, cx + 7.0f * s, ry, rw, row_h, 8.0f * s,
			sel ? T->surf_r : T->chrome_r, sel ? T->surf_g : T->chrome_g, sel ? T->surf_b : T->chrome_b, 236,
			(sel || hov) ? ar : T->border_r, (sel || hov) ? ag : T->border_g, (sel || hov) ? ab : T->border_b,
			sel ? 255 : (hov ? 215 : 165), sel);
		if (thumb)
			fs_art_draw_cover_texture(&app->art, thumb, cx + 11.0f * s, ry + 5.0f * s, 44.0f * s, row_h - 10.0f * s, 5.0f * s, 255, 255, 255, 255);
		else if (use_solid)
			fs_art_draw_rounded_box(&app->art, cx + 11.0f * s, ry + 5.0f * s, 44.0f * s, row_h - 10.0f * s, 5.0f * s, sr, sg, sb, 255);
		else
			fs_art_draw_rounded_box(&app->art, cx + 11.0f * s, ry + 5.0f * s, 44.0f * s, row_h - 10.0f * s, 5.0f * s, T->surf_r, T->surf_g, T->surf_b, 255);

		fs_art_draw_text(&app->art, FS_FONT_BOLD, title,
			cx + 62.0f * s, ry + 6.0f * s, sc_px(11.5f, s), sel ? 255 : T->txt_r, sel ? 255 : T->txt_g, sel ? 255 : T->txt_b, 255, rw - 68.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, sub,
			cx + 62.0f * s, ry + 23.0f * s, sc_px(9.5f, s), ar, ag, ab, 255, rw - 68.0f * s);
	}

	fs_art_button(&app->art, cx, cy + list_h + 8.0f * s, list_w, add_btn_h, "+ ADD CUSTOM .EXE",
		pt_in(app->mx, app->my, cx, cy + list_h + 8.0f * s, list_w, add_btn_h), 0, 245, 166, 35, sc_px(10.5f, s));

	/* Right Stage Top Sub-Navigation Pills */
	for (i = 0; i < 3; i++)
	{
		float tx = det_x + floorf(k_tab_x[i] * s);
		float tw = floorf(k_tab_w[i] * s);
		int active = (app->play_subtab == i);
		fs_art_pill_button(&app->art, tx, cy, tw, sub_h, k_play_tabs[i],
			pt_in(app->mx, app->my, tx, cy, tw, sub_h),
			active, i == 2 ? 79 : T->pri_r, i == 2 ? 209 : T->pri_g, i == 2 ? 197 : T->pri_b, sc_px(10.5f, s));
	}

	shared_forge_packs_scan(0);
	total_packs = shared_forge_packs_count();
	for (i = 0; i < total_packs; i++)
	{
		const struct shared_forge_pack_info *pk = shared_forge_packs_get(i);
		if (pk && pk->active && pk->enabled) active_packs++;
	}
	if (active_packs > 0)
		snprintf(mod_pill, sizeof(mod_pill), "MODS: %d ACTIVE", active_packs);
	else
		snprintf(mod_pill, sizeof(mod_pill), "MODS: VANILLA");
	if (det_w > 560.0f * s)
	{
		fs_art_draw_pill(&app->art, det_x + det_w - floorf(142.0f * s), cy + 3.0f * s, floorf(142.0f * s), sub_h - 6.0f * s,
			mod_pill, T->chrome_r, T->chrome_g, T->chrome_b, 224,
			active_packs > 0 ? 79 : T->border_r, active_packs > 0 ? 209 : T->border_g, active_packs > 0 ? 197 : T->border_b, 200,
			active_packs > 0 ? 79 : T->mut_r, active_packs > 0 ? 209 : T->mut_g, active_packs > 0 ? 197 : T->mut_b, 1, sc_px(9.5f, s));
	}

	if (app->play_subtab == 2)
	{
		fs_loadouts_render_panel(&app->art, &app->loadouts, det_x, stage_y, det_w, stage_h, app->mx, app->my);
		return;
	}
	if (app->play_subtab == 1)
	{
		fs_map_vault_render(&app->art, &app->map_vault, det_x, stage_y, det_w, stage_h, app->mx, app->my);
		return;
	}

	/* Full-Bleed Right Hero Stage (OVERVIEW) */
	if (rows[app->selected_list_idx].kind == 0)
	{
		int ed_idx = rows[app->selected_list_idx].idx;
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &app->rt[ed_idx];
		unsigned char ar, ag, ab;
		SDL_FRect hero_rc = { det_x, stage_y, det_w, stage_h };
		char meta[256];
		int ready = (r->exe_present && r->data_ready);
		float btn_y = stage_y + stage_h - floorf(52.0f * s);
		float bar_y = btn_y - floorf(40.0f * s);

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_ce_panel(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 240, 1, 1);
		if (app->art.card_art[ed_idx])
		{
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx], hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 255, 255, 255, 245);
			fs_art_draw_vgrad(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h * 0.25f, T->bg_r, T->bg_g, T->bg_b, 155, 10);
			fs_art_draw_vgrad(&app->art, hero_rc.x, hero_rc.y + hero_rc.h * 0.28f, hero_rc.w, hero_rc.h * 0.72f, T->bg_r, T->bg_g, T->bg_b, 20, 246);
			fs_art_draw_scanlines(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 4.0f, 120);
		}
		fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, ar, ag, ab, 185);
		fs_art_draw_ce_brackets(&app->art, hero_rc.x + 6.0f * s, hero_rc.y + 6.0f * s, hero_rc.w - 12.0f * s, hero_rc.h - 12.0f * s, 16.0f * s, 2.0f * s, ar, ag, ab, 190);

		if (ed_idx == FS_ED_MANTLECS && app->art.mantlecs_icon)
		{
			float isz = floorf(56.0f * s);
			float ix = hero_rc.x + hero_rc.w - isz - 16.0f * s;
			float iy = hero_rc.y + 46.0f * s;
			fs_art_draw_rounded_box(&app->art, ix - 4.0f * s, iy - 4.0f * s, isz + 8.0f * s, isz + 8.0f * s, (isz + 8.0f * s) * 0.5f, 8, 16, 30, 196);
			fs_art_draw_rounded_outline(&app->art, ix - 4.0f * s, iy - 4.0f * s, isz + 8.0f * s, isz + 8.0f * s, (isz + 8.0f * s) * 0.5f, ar, ag, ab, 210);
			fs_art_draw_cover_texture(&app->art, app->art.mantlecs_icon, ix, iy, isz, isz, isz * 0.5f, 255, 255, 255, 224);
		}

		render_card_status_pill(app, ed_idx, hero_rc.x + 16.0f * s, hero_rc.y + 14.0f * s, s, ar, ag, ab);
		fs_art_draw_pill(&app->art, hero_rc.x + hero_rc.w - 142.0f * s, hero_rc.y + 14.0f * s, 126.0f * s, 22.0f * s, edition_mode_badge(ed_idx),
			T->chrome_r, T->chrome_g, T->chrome_b, 228, ar, ag, ab, 195, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(9.5f, s));

		int has_qmaps = (ed_idx != FS_ED_MANTLECS && app->map_vault.count > 0) ? 1 : 0;
		float title_base_y = has_qmaps ? (bar_y - 34.0f * s) : bar_y;

		fs_art_draw_text(&app->art, FS_FONT_HALO, ed->title,
			det_x + 20.0f * s, title_base_y - 86.0f * s, sc_px(28.0f, s), 255, 255, 255, 255, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle,
			det_x + 20.0f * s, title_base_y - 50.0f * s, sc_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 240, det_w - 40.0f * s);
		snprintf(meta, sizeof(meta), "Version: %s   |   %s",
			r->installed_version[0] ? r->installed_version : FABERSUITE_VERSION_STRING,
			(ed_idx == FS_ED_MANTLECS) ? "Portable .exe Tool (Zero Stat Scoring)"
				: (ed->bridge_mode == FS_BRIDGE_FABERONLINE ? "FaberOnline Bridge + Cloud Sync"
				: (ed->bridge_mode == FS_BRIDGE_EXCLUSIVE ? (ed_idx == FS_ED_XBOX ? "Exclusive Engine (Display Presence)" : "FaberOnline Exclusive Engine")
				: "External Client (Zero Stat Scoring)")));
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, meta,
			det_x + 20.0f * s, title_base_y - 26.0f * s, sc_px(11.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, det_w - 40.0f * s);

		if (has_qmaps)
		{
			float qy = bar_y - 34.0f * s;
			int qmax = app->map_vault.count;
			int q;
			if (qmax > 3) qmax = 3;
			fs_art_draw_text(&app->art, FS_FONT_BOLD, "MAPS:",
				det_x + 20.0f * s, qy + 7.0f * s, sc_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, 64.0f * s);
			for (q = 0; q < qmax; q++)
			{
				float qx = det_x + 92.0f * s + (float)q * floorf(118.0f * s);
				fs_art_pill_button(&app->art, qx, qy, floorf(112.0f * s), 26.0f * s, app->map_vault.items[q].scenario_name,
					pt_in(app->mx, app->my, qx, qy, floorf(112.0f * s), 26.0f * s), 0, 56, 189, 248, sc_px(9.5f, s));
			}
			{
				float mvx = det_x + 92.0f * s + (float)qmax * floorf(118.0f * s);
				fs_art_pill_button(&app->art, mvx, qy, floorf(98.0f * s), 26.0f * s, "VAULT...",
					pt_in(app->mx, app->my, mvx, qy, floorf(98.0f * s), 26.0f * s), 0, T->sec_r, T->sec_g, T->sec_b, sc_px(9.5f, s));
			}
		}

		if (ed_idx == FS_ED_MANTLECS)
		{
			int is_beta = (_stricmp(app->cfg.mantlecs_channel, "beta") == 0);
			fs_art_pill_button(&app->art, det_x + 20.0f * s, bar_y, 132.0f * s, 28.0f * s, "STABLE PORTABLE",
				pt_in(app->mx, app->my, det_x + 20.0f * s, bar_y, 132.0f * s, 28.0f * s), !is_beta, 52, 211, 153, sc_px(10.0f, s));
			fs_art_pill_button(&app->art, det_x + 158.0f * s, bar_y, 126.0f * s, 28.0f * s, "BETA PORTABLE",
				pt_in(app->mx, app->my, det_x + 158.0f * s, bar_y, 126.0f * s, 28.0f * s), is_beta, 245, 166, 35, sc_px(10.0f, s));

			fs_art_button(&app->art, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s,
				r->installed ? "LAUNCH MANTLE CS" : "DOWNLOAD PORTABLE",
				pt_in(app->mx, app->my, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s), 1, ar, ag, ab, sc_px(12.0f, s));
			fs_art_pill_button(&app->art, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s,
				r->update_available ? "UPDATE IN DL" : (r->is_linked ? "UNLINK .EXE" : "LINK .EXE..."),
				pt_in(app->mx, app->my, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(11.0f, s));
		}
		else
		{
			const char *pri_lbl = ready ? "PLAY"
				: (!r->exe_present && ed->github_repo ? "INSTALL EDITION"
				: (ed_idx == FS_ED_SPV3 ? "SETUP SPV3.4"
				: (ed_idx == FS_ED_STUBBS ? "IMPORT STUBBS .ISO" : "SETUP IN SETTINGS")));
			const char *sec_lbl = (!r->exe_present && ed->github_repo) ? "LINK .EXE..."
				: (r->update_available ? "UPDATE IN DL"
				: (r->is_linked ? "UNLINK .EXE" : "SETTINGS & MAPS"));
			int max_chips = (int)((det_w - 208.0f * s) / floorf(120.0f * s));
			int show_cnt = app->loadouts.count;
			if (max_chips < 1) max_chips = 1;
			if (show_cnt > max_chips) show_cnt = max_chips;
			if (show_cnt > 4) show_cnt = 4;

			fs_art_draw_text(&app->art, FS_FONT_BOLD, "LOADOUT:",
				det_x + 20.0f * s, bar_y + 7.0f * s, sc_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, 72.0f * s);
			for (i = 0; i < show_cnt; i++)
			{
				float px = det_x + 92.0f * s + (float)i * floorf(118.0f * s);
				fs_art_pill_button(&app->art, px, bar_y, floorf(112.0f * s), 28.0f * s, app->loadouts.items[i].name,
					pt_in(app->mx, app->my, px, bar_y, floorf(112.0f * s), 28.0f * s),
					app->loadouts.active_idx == i, 79, 209, 197, sc_px(9.5f, s));
			}
			{
				float mx_x = det_x + 92.0f * s + (float)show_cnt * floorf(118.0f * s);
				fs_art_pill_button(&app->art, mx_x, bar_y, floorf(98.0f * s), 28.0f * s, "MANAGE...",
					pt_in(app->mx, app->my, mx_x, bar_y, floorf(98.0f * s), 28.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(9.5f, s));
			}

			fs_art_button(&app->art, det_x + 20.0f * s, btn_y, 206.0f * s, 38.0f * s,
				pri_lbl, pt_in(app->mx, app->my, det_x + 20.0f * s, btn_y, 206.0f * s, 38.0f * s), 1,
				ready ? 34 : ar, ready ? 197 : ag, ready ? 94 : ab, sc_px(13.0f, s));
			fs_art_pill_button(&app->art, det_x + 236.0f * s, btn_y, 174.0f * s, 38.0f * s,
				sec_lbl, pt_in(app->mx, app->my, det_x + 236.0f * s, btn_y, 174.0f * s, 38.0f * s), r->update_available, T->sec_r, T->sec_g, T->sec_b, sc_px(10.5f, s));
		}
	}
	else if (rows[app->selected_list_idx].kind == 1)
	{
		int cg_i = rows[app->selected_list_idx].idx;
		const struct fs_custom_game *cg = &app->custom_games.items[cg_i];
		SDL_FRect hero_rc = { det_x, stage_y, det_w, stage_h };
		float btn_y = stage_y + stage_h - floorf(52.0f * s);
		SDL_Texture *tex = NULL;

		if (cg->artwork_mode == FS_CUSTOM_ART_IMAGE)
			tex = fs_custom_games_get_image_tex(&app->custom_games, cg_i);
		else if (cg->artwork_mode == FS_CUSTOM_ART_PRESET)
			tex = app->art.preset_tex[cg->preset_id % FS_CUSTOM_PRESET_COUNT];

		fs_art_draw_ce_panel(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 240, 1, 1);
		if (tex)
			fs_art_draw_cover_texture(&app->art, tex, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 255, 255, 255, 245);
		else
		{
			unsigned char sr, sg, sb;
			fs_custom_parse_solid_rgb(cg->solid_color, &sr, &sg, &sb);
			fs_art_draw_rounded_box(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, sr, sg, sb, 255);
		}
		fs_art_draw_vgrad(&app->art, hero_rc.x, hero_rc.y + hero_rc.h * 0.28f, hero_rc.w, hero_rc.h * 0.72f, T->bg_r, T->bg_g, T->bg_b, 20, 246);
		fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 245, 166, 35, 185);
		fs_art_draw_pill(&app->art, hero_rc.x + 16.0f * s, hero_rc.y + 14.0f * s, 210.0f * s, 22.0f * s,
			"CUSTOM SHORTCUT (OVERLAY ONLY)", T->chrome_r, T->chrome_g, T->chrome_b, 230, 245, 166, 35, 210, 245, 166, 35, 1, sc_px(9.5f, s));

		fs_art_draw_text(&app->art, FS_FONT_HALO, cg->name,
			det_x + 20.0f * s, btn_y - 86.0f * s, sc_px(28.0f, s), 255, 255, 255, 255, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, cg->description[0] ? cg->description : "Custom external game launched with [Alt+F1] FaberLive Overlay.",
			det_x + 20.0f * s, btn_y - 50.0f * s, sc_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 240, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, "Custom External Executable   |   [Alt+F1] Overlay Only",
			det_x + 20.0f * s, btn_y - 26.0f * s, sc_px(11.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, det_w - 40.0f * s);

		fs_art_button(&app->art, det_x + 20.0f * s, btn_y, 220.0f * s, 38.0f * s, "LAUNCH (OVERLAY ONLY)",
			pt_in(app->mx, app->my, det_x + 20.0f * s, btn_y, 220.0f * s, 38.0f * s), 1, 34, 197, 94, sc_px(12.0f, s));
		fs_art_pill_button(&app->art, det_x + 250.0f * s, btn_y, 110.0f * s, 38.0f * s, "EDIT",
			pt_in(app->mx, app->my, det_x + 250.0f * s, btn_y, 110.0f * s, 38.0f * s), 0, 245, 166, 35, sc_px(11.5f, s));
		fs_art_pill_button(&app->art, det_x + 370.0f * s, btn_y, 110.0f * s, 38.0f * s, "REMOVE",
			pt_in(app->mx, app->my, det_x + 370.0f * s, btn_y, 110.0f * s, 38.0f * s), 0, 239, 68, 68, sc_px(11.5f, s));
	}
}

static void render_drawers_and_onboarding(struct fs_app *app, const struct fs_chrome_metrics *M, const struct fs_theme_palette *T)
{
	float s = M->s;
	float w = (float)app->win_w;

	if (app->active_drawer == 1 || app->active_drawer == 2)
	{
		float dx = M->drawer_rect.x, dy = M->drawer_rect.y, dw = M->drawer_rect.w, dh = M->drawer_rect.h;
		fs_art_fill_rect(app->renderer, 0.0f, M->top_h, w, M->body_h, 0, 0, 0, 132);
		fs_art_draw_glass_panel(&app->art, dx, dy, dw, dh, 14.0f * s,
			T->chrome_r, T->chrome_g, T->chrome_b, 248, T->pri_r, T->pri_g, T->pri_b, 215, 1);
		fs_art_draw_ce_brackets(&app->art, dx + 6.0f * s, dy + 6.0f * s, dw - 12.0f * s, dh - 12.0f * s,
			16.0f * s, 2.0f * s, T->sec_r, T->sec_g, T->sec_b, 195);
		fs_art_draw_text(&app->art, FS_FONT_HALO,
			app->active_drawer == 1 ? "DOWNLOADS & UPDATES" : "SETTINGS & IMPORTERS",
			dx + 18.0f * s, dy + 13.0f * s, sc_px(17.0f, s), T->pri_r, T->pri_g, T->pri_b, 255,
			app->active_drawer == 2 ? (dw - 400.0f * s) : (dw - 240.0f * s));
		if (app->active_drawer == 2)
		{
			int is_testing = (_stricmp(app->cfg.update_channel, "testing") == 0);
			fs_art_pill_button(&app->art, dx + dw - 376.0f * s, dy + 11.0f * s, 152.0f * s, 26.0f * s,
				is_testing ? "UPDATES: TESTING" : "UPDATES: STABLE",
				pt_in(app->mx, app->my, dx + dw - 376.0f * s, dy + 11.0f * s, 152.0f * s, 26.0f * s),
				is_testing, is_testing ? 245 : 56, is_testing ? 166 : 189, is_testing ? 35 : 248, sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dx + dw - 216.0f * s, dy + 11.0f * s, 94.0f * s, 26.0f * s, "CREDITS",
				pt_in(app->mx, app->my, dx + dw - 216.0f * s, dy + 11.0f * s, 94.0f * s, 26.0f * s),
				0, T->sec_r, T->sec_g, T->sec_b, sc_px(10.0f, s));
		}
		fs_art_pill_button(&app->art, dx + dw - 114.0f * s, dy + 11.0f * s, 96.0f * s, 26.0f * s, "CLOSE [ESC]",
			pt_in(app->mx, app->my, dx + dw - 114.0f * s, dy + 11.0f * s, 96.0f * s, 26.0f * s),
			0, 239, 68, 68, sc_px(10.0f, s));
		fs_art_fill_rect(app->renderer, dx + 14.0f * s, dy + 44.0f * s, dw - 28.0f * s, 1.5f, T->pri_r, T->pri_g, T->pri_b, 145);

		if (app->active_drawer == 1)
		{
			fs_downloads_render(&app->art, &app->downloads, app->rt, &app->cfg,
				dx + 10.0f * s, dy + 50.0f * s, dw - 20.0f * s, dh - 58.0f * s, app->mx, app->my);
		}
		else
		{
			float py = dy + 52.0f * s;
			float py2 = py + 34.0f * s;
			float pw = floorf((dw - 44.0f * s) / 4.0f);
			char sfx_lbl[32], mot_lbl[32], rpc_lbl[32], vis_lbl[32], fx_lbl[32], ws_lbl[32], as_lbl[32];
			snprintf(sfx_lbl, sizeof(sfx_lbl), "UI AUDIO: %s", (!app->cfg.ui_sound_enabled || app->cfg.ui_sound_muted) ? "OFF" : "ON");
			snprintf(mot_lbl, sizeof(mot_lbl), "MOTION: %s", app->cfg.smooth_motion ? "SMOOTH" : "INSTANT");
			snprintf(rpc_lbl, sizeof(rpc_lbl), "DISCORD: %s", app->cfg.discord_rpc ? "ON" : "OFF");
			snprintf(vis_lbl, sizeof(vis_lbl), "VISORS: %s", app->cfg.show_custom_visors ? "ON" : "OFF");
			snprintf(fx_lbl, sizeof(fx_lbl), "ARMOR FX: %s", app->cfg.show_armor_fx ? "ON" : "OFF");
			snprintf(ws_lbl, sizeof(ws_lbl), "WPN SKINS: %s", app->cfg.show_weapon_skins ? "ON" : "OFF");
			snprintf(as_lbl, sizeof(as_lbl), "ARMOR SKINS: %s", app->cfg.show_armor_skins ? "ON" : "OFF");

			fs_art_pill_button(&app->art, dx + 12.0f * s, py, pw, 28.0f * s, sfx_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s, py, pw, 28.0f * s),
				(app->cfg.ui_sound_enabled && !app->cfg.ui_sound_muted), 52, 211, 153, sc_px(10.0f, s));
			fs_art_pill_button(&app->art, dx + 12.0f * s + (pw + 6.0f * s), py, pw, 28.0f * s, mot_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s + (pw + 6.0f * s), py, pw, 28.0f * s),
				app->cfg.smooth_motion, T->pri_r, T->pri_g, T->pri_b, sc_px(10.0f, s));
			fs_art_pill_button(&app->art, dx + 12.0f * s + 2.0f * (pw + 6.0f * s), py, pw, 28.0f * s, rpc_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s + 2.0f * (pw + 6.0f * s), py, pw, 28.0f * s),
				app->cfg.discord_rpc, 88, 101, 242, sc_px(10.0f, s));
			fs_art_pill_button(&app->art, dx + 12.0f * s + 3.0f * (pw + 6.0f * s), py, pw, 28.0f * s, "SETUP WIZARD",
				pt_in(app->mx, app->my, dx + 12.0f * s + 3.0f * (pw + 6.0f * s), py, pw, 28.0f * s),
				0, 245, 166, 35, sc_px(10.0f, s));

			fs_art_pill_button(&app->art, dx + 12.0f * s, py2, pw, 26.0f * s, vis_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s, py2, pw, 26.0f * s),
				app->cfg.show_custom_visors, 56, 189, 248, sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dx + 12.0f * s + (pw + 6.0f * s), py2, pw, 26.0f * s, fx_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s + (pw + 6.0f * s), py2, pw, 26.0f * s),
				app->cfg.show_armor_fx, 52, 211, 153, sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dx + 12.0f * s + 2.0f * (pw + 6.0f * s), py2, pw, 26.0f * s, ws_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s + 2.0f * (pw + 6.0f * s), py2, pw, 26.0f * s),
				app->cfg.show_weapon_skins, 244, 114, 182, sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dx + 12.0f * s + 3.0f * (pw + 6.0f * s), py2, pw, 26.0f * s, as_lbl,
				pt_in(app->mx, app->my, dx + 12.0f * s + 3.0f * (pw + 6.0f * s), py2, pw, 26.0f * s),
				app->cfg.show_armor_skins, 245, 166, 35, sc_px(9.5f, s));

			fs_setup_render(&app->art, &app->setup,
				dx + 10.0f * s, py2 + 34.0f * s, dw - 20.0f * s, dh - (py2 + 34.0f * s - dy) - 8.0f * s,
				app->mx, app->my, app->suite_root, &app->cfg, app->rt);
		}
	}

	if (app->onboarding.open)
	{
		float mw = floorf(840.0f * M->s);
		float mh = floorf(460.0f * M->s);
		float ox, oy;
		if (mw > w - 40.0f * M->s) mw = w - 40.0f * M->s;
		if (mh > M->body_h - 32.0f * M->s) mh = M->body_h - 32.0f * M->s;
		ox = floorf((w - mw) * 0.5f);
		oy = M->top_h + floorf((M->body_h - mh) * 0.5f);
		fs_art_fill_rect(app->renderer, 0.0f, M->top_h, w, M->body_h, 0, 0, 0, 178);
		fs_onboarding_render(&app->art, &app->onboarding, &app->setup, app->rt, &app->downloads, &app->live,
			ox, oy, mw, mh, app->mx, app->my);
	}
}

static void render_cg_modal(struct fs_app *app, float w, float h, float s)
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
		fx, my0 + 14.0f * s, sc_px(19.0f, s), 245, 166, 35, 255, fw - 140.0f * s);
	fs_art_pill_button(&app->art, mx0 + mw - pad - 108.0f * s, my0 + 14.0f * s, 108.0f * s, 28.0f * s, "CANCEL [ESC]",
		pt_in(app->mx, app->my, mx0 + mw - pad - 108.0f * s, my0 + 14.0f * s, 108.0f * s, 28.0f * s), 0, 239, 68, 68, sc_px(10.5f, s));

	for (i = 0; i < 4; i++)
	{
		float ry = my0 + 56.0f * s + (float)i * floorf(36.0f * s);
		float bw_b = (i == 2) ? floorf(108.0f * s) : 0.0f;
		float box_w = fw - floorf(164.0f * s) - (bw_b > 0.0f ? (bw_b + 8.0f * s) : 0.0f);
		int foc = (app->cg_focus == i + 1);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, lbls[i], fx, ry + 6.0f * s, sc_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, floorf(156.0f * s));
		fs_art_draw_glass_panel(&app->art, fx + floorf(164.0f * s), ry, box_w, floorf(28.0f * s), 6.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 240, foc ? 52 : T->border_r, foc ? 211 : T->border_g, foc ? 153 : T->border_b, foc ? 245 : 180, foc);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, vals[i][0] ? vals[i] : "(click to type...)",
			fx + floorf(172.0f * s), ry + 6.0f * s, sc_px(11.5f, s),
			vals[i][0] ? T->txt_r : T->mut_r, vals[i][0] ? T->txt_g : T->mut_g, vals[i][0] ? T->txt_b : T->mut_b, 255, box_w - 14.0f * s);
		if (i == 2)
		{
			fs_art_button(&app->art, fx + floorf(164.0f * s) + box_w + 8.0f * s, ry, bw_b, floorf(28.0f * s), "BROWSE...",
				pt_in(app->mx, app->my, fx + floorf(164.0f * s) + box_w + 8.0f * s, ry, bw_b, floorf(28.0f * s)), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(10.5f, s));
		}
	}

	/* Artwork mode selector */
	{
		float ay = my0 + 206.0f * s;
		const char *modes[3] = { "PRESET ARTWORK", "CUSTOM IMAGE", "SOLID COLOR" };
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "CARD ARTWORK:", fx, ay + 6.0f * s, sc_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 156.0f * s);
		for (i = 0; i < 3; i++)
		{
			float mx = fx + floorf(164.0f * s) + (float)i * floorf(142.0f * s);
			fs_art_pill_button(&app->art, mx, ay, floorf(134.0f * s), floorf(28.0f * s), modes[i],
				pt_in(app->mx, app->my, mx, ay, floorf(134.0f * s), floorf(28.0f * s)),
				app->cg_draft.artwork_mode == i, 245, 166, 35, sc_px(10.0f, s));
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
				fs_art_draw_text(&app->art, FS_FONT_BOLD, fs_custom_preset_name(i), tx + 2.0f * s, ty + th + 4.0f * s, sc_px(9.5f, s),
					sel ? 52 : T->mut_r, sel ? 211 : T->mut_g, sel ? 153 : T->mut_b, 255, tw);
			}
			fs_art_pill_button(&app->art, fx + 6.0f * (tw + tgap), ty + 10.0f * s, floorf(100.0f * s), floorf(30.0f * s), "RANDOM",
				pt_in(app->mx, app->my, fx + 6.0f * (tw + tgap), ty + 10.0f * s, floorf(100.0f * s), floorf(30.0f * s)), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(10.5f, s));
		}
		else if (app->cg_draft.artwork_mode == FS_CUSTOM_ART_IMAGE)
		{
			float iy = ay + 44.0f * s;
			fs_art_draw_glass_panel(&app->art, fx, iy, fw - 140.0f * s, 32.0f * s, 6.0f * s, T->panel_r, T->panel_g, T->panel_b, 240, T->border_r, T->border_g, T->border_b, 185, 0);
			fs_art_draw_text(&app->art, FS_FONT_REGULAR, app->cg_draft.artwork_path[0] ? app->cg_draft.artwork_path : "Pick any PNG / JPG image...",
				fx + 10.0f * s, iy + 8.0f * s, sc_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, fw - 160.0f * s);
			fs_art_button(&app->art, fx + fw - 130.0f * s, iy, 130.0f * s, 32.0f * s, "BROWSE IMAGE",
				pt_in(app->mx, app->my, fx + fw - 130.0f * s, iy, 130.0f * s, 32.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, sc_px(10.5f, s));
		}
		else
		{
			float sy = ay + 44.0f * s;
			unsigned char sr, sg, sb;
			fs_custom_parse_solid_rgb(app->cg_draft.solid_color, &sr, &sg, &sb);
			fs_art_draw_rounded_box(&app->art, fx, sy, 48.0f * s, 32.0f * s, 6.0f * s, sr, sg, sb, 255);
			fs_art_draw_glass_panel(&app->art, fx + 58.0f * s, sy, 130.0f * s, 32.0f * s, 6.0f * s, T->panel_r, T->panel_g, T->panel_b, 240,
				app->cg_focus == 5 ? 52 : T->border_r, app->cg_focus == 5 ? 211 : T->border_g, app->cg_focus == 5 ? 153 : T->border_b, 200, app->cg_focus == 5);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, app->cg_draft.solid_color, fx + 68.0f * s, sy + 8.0f * s, sc_px(12.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, 110.0f * s);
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
		pt_in(app->mx, app->my, fx, my0 + mh - 52.0f * s, 200.0f * s, 36.0f * s), 1, 34, 197, 94, sc_px(12.5f, s));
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
	const struct fs_overlay_theme_entry *ov = fs_overlay_theme_active(&app->ov_themes);
	const struct fs_theme_palette *T;
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	SDL_FRect btn_guide, btn_hub, btn_resume;
	char sub_txt[160], iso_lbl[64], theme_lbl[64];
	float th_w, badge_x;
	int apx;
	int is_ext = app->live_ui.overlay_is_external;

	if (ov)
	{
		fs_art_apply_custom_palette(&app->art, &ov->palette);
		fs_art_override_fonts(&app->art, app->ov_themes.active_font_info, app->ov_themes.active_font_ready);
	}
	T = fs_art_get_theme(&app->art);
	compute_chrome_metrics(w, h, 0, &M);
	compute_overlay_buttons(w, &M, is_ext, &btn_guide, &btn_hub, &btn_resume);
	apx = sc_px(11.0f, M.s);
	fs_art_begin_frame(&app->art);
	fs_cosmetics_begin_frame(&app->cosmetics);

	SDL_SetRenderDrawBlendMode(app->renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(app->renderer, T->bg_r, T->bg_g, T->bg_b, ov ? ov->overlay_alpha : 206);
	SDL_RenderClear(app->renderer);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, h, 4.0f, ov ? ov->scanline_alpha : 115);

	/* Overlay Header Bar */
	fs_overlay_theme_draw_9slice(&app->ov_themes, &app->art, FS_OV_BMP_PANEL_HEADER,
		0.0f, 0.0f, w, M.top_h, 0.0f, T->chrome_r, T->chrome_g, T->chrome_b, 240, T->pri_r, T->pri_g, T->pri_b, 180, 0);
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
			is_ext ? "OVERLAY ONLY  |  ZERO STAT TRACKING" : "HALOSTATS + CLOUD SYNC ACTIVE");
		fs_art_draw_pill(&app->art, badge_x, 14.0f * M.s,
			is_ext ? 260.0f * M.s : 220.0f * M.s, 22.0f * M.s, iso_lbl,
			T->panel_r, T->panel_g, T->panel_b, 235,
			is_ext ? 245 : 34, is_ext ? 166 : 197, is_ext ? 35 : 94, 210,
			is_ext ? 245 : 34, is_ext ? 166 : 197, is_ext ? 35 : 94, 1, sc_px(10.0f, M.s));
	}
	snprintf(sub_txt, sizeof(sub_txt), "ACTIVE SESSION: %s   //   FABERLIVE IN-GAME OVERLAY",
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
	fs_art_pill_button(&app->art, btn_resume.x, btn_resume.y, btn_resume.w, btn_resume.h, "RESUME [Alt+F1]",
		pt_in(app->mx, app->my, btn_resume.x, btn_resume.y, btn_resume.w, btn_resume.h),
		1, 34, 197, 94, apx);

	/* Live Overlay Panel (themes & 9-slice enabled strictly here) */
	app->live_ui.hub_embed_mode = 0;
	fs_live_ui_render(&app->art, &app->cosmetics, &app->ov_themes, &app->packs, &app->live_ui, &app->live, &app->cfg, app->rt, &app->setup,
		M.live_modal.x, M.live_modal.y, M.live_modal.w, M.live_modal.h, app->mx, app->my);

	if (fs_faberlive_guide_is_open())
		render_guide_modal_chrome(app, T, &M, w);

	/* Bottom Bar */
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, M.bot_h, T->chrome_r, T->chrome_g, T->chrome_b, 242);
	fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 130);
	th_w = floorf(212.0f * M.s);
	fs_art_draw_text(&app->art, FS_FONT_REGULAR,
		"[Alt+F1] / [Shift+Tab] / [Guide] / [Back+LS] Toggle Overlay   |   [F1] Web Guide   |   [ESC] Resume Game",
		18.0f * M.s, h - M.bot_h + 8.0f * M.s, sc_px(11.5f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, w - th_w - 40.0f * M.s);
	snprintf(theme_lbl, sizeof(theme_lbl), "[T] THEME: %s", ov ? ov->short_name : "HALO CE");
	fs_art_pill_button(&app->art, w - th_w - 14.0f * M.s, h - M.bot_h + 4.0f * M.s, th_w, 26.0f * M.s, theme_lbl,
		pt_in(app->mx, app->my, w - th_w - 14.0f * M.s, h - M.bot_h + 4.0f * M.s, th_w, 26.0f * M.s),
		0, T->pri_r, T->pri_g, T->pri_b, sc_px(10.5f, M.s));

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, w - th_w - 430.0f * M.s, h - M.bot_h + 4.0f * M.s, 404.0f * M.s, 26.0f * M.s, app->toast,
			T->panel_r, T->panel_g, T->panel_b, 242, T->sec_r, T->sec_g, T->sec_b, 210, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(11.0f, M.s));
	}

	SDL_RenderPresent(app->renderer);

	/* Strictly keep Desktop Hub Halo CE Classic */
	fs_art_set_theme(&app->art, FS_THEME_HALO_CE);
	fs_art_restore_fonts(&app->art);
}

static void render_frame(struct fs_app *app)
{
	const struct fs_theme_palette *T;
	const struct fs_hub_panel_desc *act;
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	char maps_hint[640], theme_lbl[96];
	float th_w;
	int i, ready_maps;

	if (app->overlay_mode)
	{
		if (app->overlay_visible)
			render_overlay_frame(app);
		return;
	}

	/* Enforce Halo CE Classic theme for Desktop Hub */
	fs_art_set_theme(&app->art, FS_THEME_HALO_CE);
	fs_art_restore_fonts(&app->art);
	T = fs_art_get_theme(&app->art);

	update_hub_animations(app);
	compute_chrome_metrics_ex(app, w, h, app->hub_panel, &M);
	fs_art_begin_frame(&app->art);
	fs_cosmetics_begin_frame(&app->cosmetics);
	SDL_SetRenderDrawColor(app->renderer, T->bg_r, T->bg_g, T->bg_b, 255);
	SDL_RenderClear(app->renderer);

	if (app->art.bg_tex)
		fs_art_draw_cover_texture(&app->art, app->art.bg_tex, 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 240);

	if (app->hub_panel == FS_PANEL_PLAY && app->selected_list_idx >= 0)
	{
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		if (app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 0)
		{
			int sel_ed = rows[app->selected_list_idx].idx;
			if (sel_ed >= 0 && sel_ed < FS_EDITION_COUNT && app->art.card_art[sel_ed])
				fs_art_draw_cover_texture(&app->art, app->art.card_art[sel_ed], 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 26);
		}
	}
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, h, T->bg_r, T->bg_g, T->bg_b, 118);
	fs_art_draw_vgrad(&app->art, 0.0f, 0.0f, w, h * 0.48f, T->bg_r, T->bg_g, T->bg_b, T->wash_top_a, 35);
	fs_art_draw_vgrad(&app->art, 0.0f, h * 0.48f, w, h * 0.52f, T->bg_r, T->bg_g, T->bg_b, 35, T->wash_bot_a);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, h, 4.0f, 125);

	/* Halo CE Frosted Top Bar */
	fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, M.top_h, T->chrome_r, T->chrome_g, T->chrome_b, 236);
	fs_art_draw_scanlines(&app->art, 0.0f, 0.0f, w, M.top_h, 3.0f, 180);
	fs_art_fill_rect(app->renderer, 0.0f, M.top_h - 2.0f, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 165);
	fs_art_draw_vgrad(&app->art, 0.0f, M.top_h, w, 12.0f * M.s, 0, 0, 0, 115, 0);

	fs_art_draw_ring_emblem(&app->art, 30.0f * M.s, M.top_h * 0.5f, 15.0f * M.s,
		T->pri_r, T->pri_g, T->pri_b, T->sec_r, T->sec_g, T->sec_b);
	{
		int brand_px = sc_px(21.0f, M.s);
		float brand_w = (float)fs_art_measure_text(&app->art, FS_FONT_HALO, brand_px, "FABERONLINE");
		float ver_x = 54.0f * M.s + brand_w + 10.0f * M.s;
		fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERONLINE",
			54.0f * M.s, 11.0f * M.s, brand_px, T->txt_r, T->txt_g, T->txt_b, 255, brand_w + 16.0f * M.s);
		fs_art_draw_pill(&app->art, ver_x, 14.0f * M.s, 64.0f * M.s, 20.0f * M.s, "v" FABERSUITE_VERSION_STRING,
			T->panel_r, T->panel_g, T->panel_b, 235, T->pri_r, T->pri_g, T->pri_b, 220, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(10.0f, M.s));
		if (app->downloads.hub_update_available && app->downloads.hub_latest_ver[0])
		{
			char upd_pill[48];
			float ux = ver_x + 70.0f * M.s;
			snprintf(upd_pill, sizeof(upd_pill), "HUB UPD v%s", app->downloads.hub_latest_ver);
			fs_art_pill_button(&app->art, ux, 14.0f * M.s, 118.0f * M.s, 20.0f * M.s, upd_pill,
				pt_in(app->mx, app->my, ux, 14.0f * M.s, 118.0f * M.s, 20.0f * M.s),
				1, 245, 166, 35, sc_px(9.2f, M.s));
		}
	}
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, "HALO CE SOCIAL PLATFORM  //  OVERLAY [Alt+F1]",
		54.0f * M.s, 39.0f * M.s, sc_px(10.5f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, M.btn_search.x - 66.0f * M.s);

	draw_wireframe_top_btn(app, T, &M.btn_search,
		(M.btn_search.w >= 130.0f * M.s) ? "[Ctrl+K] SEARCH..." : "SEARCH [K]",
		app->palette.open, T->pri_r, T->pri_g, T->pri_b, M.s);

	/* Compact FaberLive Identity Pill */
	{
		int id_hov = pt_in(app->mx, app->my, M.id_card.x, M.id_card.y, M.id_card.w, M.id_card.h);
		float nh = M.id_card.h - 8.0f * M.s, nw = floorf(nh * 4.2f);
		char gt_meta[64];
		if (nw > M.id_card.w * 0.54f) nw = M.id_card.w * 0.54f;
		fs_art_draw_glass_panel(&app->art, M.id_card.x, M.id_card.y, M.id_card.w, M.id_card.h, 9.0f * M.s,
			T->panel_r, T->panel_g, T->panel_b, 236, id_hov ? 34 : T->border_r, id_hov ? 197 : T->border_g, id_hov ? 94 : T->border_b, id_hov ? 240 : 185, id_hov);
		fs_cosmetics_draw_nameplate(&app->cosmetics, app->live.cosmetics.nameplate,
			M.id_card.x + 4.0f * M.s, M.id_card.y + 4.0f * M.s, nw, nh, 250);
		fs_art_fill_rect(app->renderer, M.id_card.x + 4.0f * M.s, M.id_card.y + 4.0f * M.s, nw, nh, 4, 12, 26, 48);
		fs_art_draw_rounded_outline(&app->art, M.id_card.x + 4.0f * M.s, M.id_card.y + 4.0f * M.s, nw, nh, 5.0f * M.s,
			T->pri_r, T->pri_g, T->pri_b, 145);
		fs_cosmetics_draw_emblem(&app->cosmetics,
			app->live.cosmetics.fg, app->live.cosmetics.bg, app->live.cosmetics.secondary_layer,
			app->live.cosmetics.primary_color, app->live.cosmetics.secondary_color, app->live.cosmetics.background_color,
			M.id_card.x + 7.0f * M.s, M.id_card.y + 7.0f * M.s, nh - 6.0f * M.s, 255);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, app->live.gamertag[0] ? app->live.gamertag : "Spartan",
			M.id_card.x + nw + 10.0f * M.s, M.id_card.y + 6.0f * M.s, sc_px(11.5f, M.s), T->txt_r, T->txt_g, T->txt_b, 255, M.id_card.w - nw - 16.0f * M.s);
		snprintf(gt_meta, sizeof(gt_meta), "%d ONLINE | %d cR", app->live.online_count, app->live.seasons.credits_balance);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, gt_meta,
			M.id_card.x + nw + 10.0f * M.s, M.id_card.y + 24.0f * M.s, sc_px(9.5f, M.s), 52, 211, 153, 255, M.id_card.w - nw - 16.0f * M.s);
	}

	{
		int dl_badge = 0;
		char dl_lbl[24] = "DL";
		fs_downloads_active_summary(&app->downloads, app->rt, NULL, 0, &dl_badge);
		if (dl_badge > 0) snprintf(dl_lbl, sizeof(dl_lbl), "DL (%d)", dl_badge);
		draw_wireframe_top_btn(app, T, &M.btn_dl, dl_lbl,
			app->active_drawer == 1 || dl_badge > 0, dl_badge > 0 ? 245 : T->pri_r, dl_badge > 0 ? 166 : T->pri_g, dl_badge > 0 ? 35 : T->pri_b, M.s);
	}
	draw_wireframe_top_btn(app, T, &M.btn_audio,
		app->cfg.ui_sound_muted ? "MUTE [M]" : "AUDIO ON",
		!app->cfg.ui_sound_muted, app->cfg.ui_sound_muted ? 239 : 52, app->cfg.ui_sound_muted ? 68 : 211, app->cfg.ui_sound_muted ? 68 : 153, M.s);
	draw_wireframe_top_btn(app, T, &M.btn_settings, "SETTINGS",
		app->active_drawer == 2, T->sec_r, T->sec_g, T->sec_b, M.s);
	draw_wireframe_top_btn(app, T, &M.btn_fireteam, "FIRETEAM",
		app->cfg.fireteam_rail_open && !app->no_fireteam_flag, 52, 211, 153, M.s);

	/* Stepped Rounded 5-Blade Hub */
	act = &k_hub_panels[app->hub_panel];
	for (i = 0; i < FS_HUB_PANEL_COUNT; i++)
	{
		const SDL_FRect *rc = &M.hub_spine[i];
		const struct fs_hub_panel_desc *pd = &k_hub_panels[i];
		int hov, num_px, num_w;
		if (i == app->hub_panel) continue;
		hov = pt_in(app->mx, app->my, rc->x, rc->y, rc->w, rc->h);
		fs_art_draw_glass_panel(&app->art, rc->x, rc->y, rc->w, rc->h, 12.0f * M.s,
			hov ? T->surf_r : T->chrome_r, hov ? T->surf_g : T->chrome_g, hov ? T->surf_b : T->chrome_b, hov ? 245 : 228,
			hov ? pd->r : T->border_r, hov ? pd->g : T->border_g, hov ? pd->b : T->border_b, hov ? 235 : 175, hov);
		fs_art_draw_rounded_box(&app->art, rc->x + floorf(4.0f * M.s), rc->y + floorf(14.0f * M.s),
			floorf(3.0f * M.s), rc->h - floorf(28.0f * M.s), 1.5f * M.s, pd->r, pd->g, pd->b, hov ? 245 : 205);
		num_px = sc_px(15.0f, M.s);
		num_w = fs_art_measure_text(&app->art, FS_FONT_HALO, num_px, pd->num);
		fs_art_draw_text(&app->art, FS_FONT_HALO, pd->num,
			rc->x + (rc->w - (float)num_w) * 0.5f + 1.0f * M.s, rc->y + floorf(16.0f * M.s),
			num_px, pd->r, pd->g, pd->b, 255, rc->w - 8.0f * M.s);
		fs_art_draw_text_vertical(&app->art, FS_FONT_HALO, pd->title,
			rc->x + rc->w * 0.5f + 1.0f * M.s, rc->y + rc->h * 0.54f, sc_px(12.5f, M.s),
			hov ? 255 : T->txt_r, hov ? 255 : T->txt_g, hov ? 255 : T->txt_b, hov ? 255 : 225, rc->h - floorf(92.0f * M.s));
	}

	fs_art_draw_ce_panel(&app->art, M.hub_active.x, M.hub_active.y, M.hub_active.w, M.hub_active.h, 14.0f * M.s, 244, 1, 1);
	fs_art_draw_ce_brackets(&app->art, M.hub_active.x + 6.0f * M.s, M.hub_active.y + 6.0f * M.s,
		M.hub_active.w - 12.0f * M.s, M.hub_active.h - 12.0f * M.s, 18.0f * M.s, 2.0f * M.s, act->r, act->g, act->b, 180);
	{
		char htitle[96];
		snprintf(htitle, sizeof(htitle), "%s   %s", act->num, act->title);
		fs_art_draw_text(&app->art, FS_FONT_HALO, htitle,
			M.hub_active.x + 18.0f * M.s, M.hub_active.y + 11.0f * M.s, sc_px(18.5f, M.s), act->r, act->g, act->b, 255, 290.0f * M.s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, act->sub,
			M.hub_active.x + 280.0f * M.s, M.hub_active.y + 15.0f * M.s, sc_px(11.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, M.hub_active.w - 300.0f * M.s);
		fs_art_draw_visor_bar(&app->art, M.hub_active.x + 14.0f * M.s, M.hub_active.y + 40.0f * M.s,
			M.hub_active.w - 28.0f * M.s, 2.0f * M.s, act->r, act->g, act->b, 170);
	}

	if (app->hub_panel == FS_PANEL_COMMUNITY)
	{
		SDL_Texture *f10_tex = fs_fileshare_get_local_tex(&app->fileshare, &app->art, 0);
		fs_social_v4_render_community(&app->art, &app->social_v4, &app->live, &app->packs, app->rt,
			app->fileshare.local_count, f10_tex, M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, app->mx, app->my);
	}
	else if (app->hub_panel == FS_PANEL_PLAY)
	{
		render_hub_play_panel(app, &M, T);
	}
	else if (app->hub_panel == FS_PANEL_LOBBIES)
	{
		fs_social_v4_render_lobbies(&app->art, &app->social_v4, &app->live, &app->packs,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, app->mx, app->my);
	}
	else if (app->hub_panel == FS_PANEL_WORKSHOP)
	{
		float rail_w = floorf(182.0f * M.s), gap_w = floorf(10.0f * M.s);
		float body_x = M.hub_content.x + rail_w + gap_w;
		float body_w = M.hub_content.w - rail_w - gap_w;
		float body_y = M.hub_content.y;
		float body_h = M.hub_content.h;
		static const char *const k_ws_labels[5] = {
			"ASSET PACKS", "FILE SHARE", "COMMUNITY THEMES", "SUBMIT THEME", "LIVE THEME STUDIO"
		};
		static const unsigned char k_ws_rgb[5][3] = {
			{ 79, 209, 197 },
			{ 74, 192, 255 },
			{ 56, 189, 248 },
			{ 245, 184, 61 },
			{ 52, 211, 153 }
		};
		float btn_h = floorf(38.0f * M.s), btn_gap = floorf(7.0f * M.s);
		int wi;

		fs_art_draw_glass_panel(&app->art, M.hub_content.x, M.hub_content.y, rail_w, M.hub_content.h, 12.0f * M.s,
			T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "WORKSHOP TOOLS",
			M.hub_content.x + 12.0f * M.s, M.hub_content.y + 10.0f * M.s, sc_px(9.5f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, rail_w - 24.0f * M.s);
		for (wi = 0; wi < 5; wi++)
		{
			float by = M.hub_content.y + 32.0f * M.s + (float)wi * (btn_h + btn_gap);
			int sel = (app->workshop_subtab == wi);
			int hov = pt_in(app->mx, app->my, M.hub_content.x + 8.0f * M.s, by, rail_w - 16.0f * M.s, btn_h);
			fs_art_pill_button(&app->art, M.hub_content.x + 8.0f * M.s, by, rail_w - 16.0f * M.s, btn_h,
				k_ws_labels[wi], hov, sel, k_ws_rgb[wi][0], k_ws_rgb[wi][1], k_ws_rgb[wi][2], sc_px(10.0f, M.s));
		}

		if (app->workshop_subtab == 0)
		{
			float strip_h = floorf(108.0f * M.s);
			float pk_h = body_h - strip_h - gap_w;
			fs_pack_workshop_render(&app->art, NULL, &app->packs, &app->live,
				body_x, body_y, body_w, pk_h, app->mx, app->my);
			fs_fileshare_render_strip(&app->art, &app->fileshare,
				body_x, body_y + pk_h + gap_w, body_w, strip_h, app->mx, app->my);
		}
		else if (app->workshop_subtab == 1)
		{
			fs_fileshare_render_gallery(&app->art, &app->fileshare,
				body_x, body_y, body_w, body_h, app->mx, app->my);
		}
		else if (app->workshop_subtab == 2 || app->workshop_subtab == 3)
		{
			if (app->workshop_subtab == 3)
				app->theme_ws.tab = FS_TW_TAB_SUBMIT;
			else if (app->theme_ws.tab == FS_TW_TAB_SUBMIT)
				app->theme_ws.tab = FS_TW_TAB_COMMUNITY;
			fs_theme_workshop_render(&app->art, &app->ov_themes, &app->theme_ws, &app->live,
				body_x, body_y, body_w, body_h, app->mx, app->my);
		}
		else
		{
			fs_theme_studio_render(&app->art, &app->theme_studio,
				body_x, body_y, body_w, body_h, app->mx, app->my);
		}
	}
	else /* FS_PANEL_SPARTAN */
	{
		app->live_ui.overlay_active = 0;
		app->live_ui.hub_embed_mode = 1;
		if (app->live_ui.active_tab != FS_LIVE_TAB_PROFILE && app->live_ui.active_tab != FS_LIVE_TAB_CUSTOMIZE &&
			app->live_ui.active_tab != FS_LIVE_TAB_FRIENDS && app->live_ui.active_tab != FS_LIVE_TAB_STATS &&
			app->live_ui.active_tab != FS_LIVE_TAB_CHAT)
			app->live_ui.active_tab = FS_LIVE_TAB_PROFILE;
		fs_live_ui_render(&app->art, &app->cosmetics, NULL, &app->packs, &app->live_ui, &app->live, &app->cfg, app->rt, &app->setup,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, app->mx, app->my);
	}

	if (M.fireteam_rail.w > 24.0f * M.s)
	{
		if (M.fireteam_rail.w < 120.0f * M.s)
		{
			fs_social_v4_render_fireteam_dock(&app->art, &app->cosmetics, &app->social_v4, &app->live,
				M.fireteam_rail.x, M.fireteam_rail.y, M.fireteam_rail.w, M.fireteam_rail.h, app->mx, app->my);
		}
		else
		{
			fs_social_v4_render_fireteam_rail(&app->art, &app->cosmetics, &app->social_v4, &app->live,
				M.fireteam_rail.x, M.fireteam_rail.y, M.fireteam_rail.w, M.fireteam_rail.h, app->mx, app->my);
		}
	}

	render_drawers_and_onboarding(app, &M, T);

	if (app->cg_modal_open)
		render_cg_modal(app, w, h, M.s);
	if (app->screen == FS_SCREEN_CREDITS)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, T->bg_r, T->bg_g, T->bg_b, 168);
		render_credits_modal(app, M.credits_modal.x, M.credits_modal.y, M.credits_modal.w, M.credits_modal.h, M.s);
	}
	if (fs_faberlive_guide_is_open() || app->preview_guide)
		render_guide_modal_chrome(app, T, &M, w);
	if (app->palette.open)
		fs_palette_render(&app->art, &app->palette, w, h, M.s, app->mx, app->my);

	/* Floating Live Incoming Invite Toast */
	{
		struct fs_invite_entry inv;
		if (!app->palette.open && first_active_invite(app, &inv))
		{
			float inv_w = floorf(344.0f * M.s);
			float inv_h = floorf(88.0f * M.s);
			float ix = w - inv_w - (M.fireteam_rail.w > 0.0f ? (M.fireteam_rail.w + 24.0f * M.s) : 16.0f * M.s);
			float iy = h - M.bot_h - inv_h - 12.0f * M.s;
			char sub[96];
			fs_art_draw_glass_panel(&app->art, ix, iy, inv_w, inv_h, 11.0f * M.s,
				T->chrome_r, T->chrome_g, T->chrome_b, 248, 56, 189, 248, 235, 1);
			fs_art_draw_ce_brackets(&app->art, ix + 5.0f * M.s, iy + 5.0f * M.s, inv_w - 10.0f * M.s, inv_h - 10.0f * M.s,
				12.0f * M.s, 1.5f * M.s, 245, 184, 61, 210);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, "INCOMING FIRETEAM INVITE",
				ix + 14.0f * M.s, iy + 8.0f * M.s, sc_px(10.0f, M.s), 245, 184, 61, 255, inv_w - 28.0f * M.s);
			snprintf(sub, sizeof(sub), "%s  ->  %s (%s)", inv.from_name,
				inv.map_mode[0] ? inv.map_mode : "Multiplayer Lobby",
				inv.game_id[0] ? inv.game_id : "faberce");
			fs_art_draw_text(&app->art, FS_FONT_BOLD, sub,
				ix + 14.0f * M.s, iy + 26.0f * M.s, sc_px(11.5f, M.s), T->txt_r, T->txt_g, T->txt_b, 255, inv_w - 28.0f * M.s);
			fs_art_button(&app->art, ix + 14.0f * M.s, iy + inv_h - 34.0f * M.s, 148.0f * M.s, 26.0f * M.s, "ACCEPT & JOIN",
				pt_in(app->mx, app->my, ix + 14.0f * M.s, iy + inv_h - 34.0f * M.s, 148.0f * M.s, 26.0f * M.s),
				1, 34, 197, 94, sc_px(9.8f, M.s));
			fs_art_pill_button(&app->art, ix + 170.0f * M.s, iy + inv_h - 34.0f * M.s, 108.0f * M.s, 26.0f * M.s, "DECLINE",
				pt_in(app->mx, app->my, ix + 170.0f * M.s, iy + inv_h - 34.0f * M.s, 108.0f * M.s, 26.0f * M.s),
				0, 239, 68, 68, sc_px(9.8f, M.s));
		}
	}

	/* Halo CE Bottom Tactical Strip (Clean Status, No Raw C:\ Path Clutter) */
	{
		char dl_bar_txt[96] = "";
		int dl_badge = 0;
		float dl_pw = 0.0f, dl_px = 0.0f, max_hint_w;
		fs_downloads_active_summary(&app->downloads, app->rt, dl_bar_txt, sizeof(dl_bar_txt), &dl_badge);

		fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, M.bot_h, T->chrome_r, T->chrome_g, T->chrome_b, 242);
		fs_art_draw_scanlines(&app->art, 0.0f, h - M.bot_h, w, M.bot_h, 3.0f, 160);
		fs_art_fill_rect(app->renderer, 0.0f, h - M.bot_h, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 130);
		ready_maps = app->rt[FS_ED_FABERCE].data_ready;
		fs_art_draw_rounded_box(&app->art, 16.0f * M.s, h - M.bot_h + 12.0f * M.s, 10.0f * M.s, 10.0f * M.s, 5.0f * M.s,
			ready_maps ? 34 : 245, ready_maps ? 197 : 166, ready_maps ? 94 : 35, 255);
		if (app->gamepad_active || app->preview_gamepad || app->gamepad_count > 0)
		{
			snprintf(maps_hint, sizeof(maps_hint), "%s   |   [LB/RB] Panel   |   [D-Pad] Move   |   [A] Select   |   [B] Back   |   [Y] Search   |   [X] Fireteam   |   [Start] Health",
				ready_maps ? "MAPS READY" : "SETUP MAPS IN SETTINGS");
		}
		else
		{
			snprintf(maps_hint, sizeof(maps_hint), "%s   |   [Ctrl+K] Search   |   [1-5] / [Q/E] Panel   |   [M] Mute   |   [F2] Fireteam   |   [Alt+F1] Overlay",
				ready_maps ? "MAPS READY" : "SETUP MAPS IN SETTINGS");
		}
		th_w = floorf(236.0f * M.s);
		if (dl_bar_txt[0])
		{
			dl_pw = floorf(214.0f * M.s);
			dl_px = w - th_w - 14.0f * M.s - dl_pw - 8.0f * M.s;
			max_hint_w = dl_px - 44.0f * M.s;
		}
		else
		{
			max_hint_w = w - th_w - 60.0f * M.s;
		}
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, maps_hint,
			34.0f * M.s, h - M.bot_h + 8.0f * M.s, sc_px(11.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, max_hint_w);

		if (dl_bar_txt[0])
		{
			fs_art_pill_button(&app->art, dl_px, h - M.bot_h + 4.0f * M.s, dl_pw, 25.0f * M.s, dl_bar_txt,
				pt_in(app->mx, app->my, dl_px, h - M.bot_h + 4.0f * M.s, dl_pw, 25.0f * M.s), 0,
				245, 166, 35, sc_px(10.0f, M.s));
		}

		snprintf(theme_lbl, sizeof(theme_lbl), "OVERLAY THEME: %s", app->cfg.overlay_theme[0] ? app->cfg.overlay_theme : "Halo_CE_Classic");
		fs_art_draw_pill(&app->art, w - th_w - 14.0f * M.s, h - M.bot_h + 4.0f * M.s, th_w, 25.0f * M.s, theme_lbl,
			T->panel_r, T->panel_g, T->panel_b, 228, T->border_r, T->border_g, T->border_b, 175, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(10.0f, M.s));
	}

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, w - th_w - 430.0f * M.s, h - M.bot_h + 4.0f * M.s, 404.0f * M.s, 25.0f * M.s, app->toast,
			T->panel_r, T->panel_g, T->panel_b, 242, T->sec_r, T->sec_g, T->sec_b, 210, T->sec_r, T->sec_g, T->sec_b, 1, sc_px(10.5f, M.s));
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

static void cg_handle_text_input(struct fs_app *app, const char *text)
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

static void cg_handle_backspace(struct fs_app *app)
{
	size_t cap = 0, len;
	char *dst;
	if (!app || !app->cg_modal_open) return;
	dst = cg_active_buf(app, &cap);
	if (!dst) return;
	len = strlen(dst);
	if (len > 0) dst[len - 1] = '\0';
}

static int handle_cg_modal_click(struct fs_app *app, float w, float h, float s, float mx, float my)
{
	float mw = floorf(740.0f * s), mh = floorf(510.0f * s);
	float mx0 = floorf((w - mw) * 0.5f), my0 = floorf((h - mh) * 0.5f);
	float pad = floorf(20.0f * s), fx = mx0 + pad, fw = mw - pad * 2.0f;
	static const char *const k_solid_swatches[8] = { "#1C3B5E", "#14532D", "#4C1D95", "#7C2D12", "#831843", "#1E293B", "#0F766E", "#713F12" };
	int i;

	if (!pt_in(mx, my, mx0, my0, mw, mh) ||
		pt_in(mx, my, mx0 + mw - pad - 108.0f * s, my0 + 14.0f * s, 108.0f * s, 28.0f * s))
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
		if (pt_in(mx, my, fx + floorf(164.0f * s), ry, box_w, floorf(28.0f * s)))
		{
			app->cg_focus = i + 1;
			return 1;
		}
		if (i == 2 && pt_in(mx, my, fx + floorf(164.0f * s) + box_w + 8.0f * s, ry, bw_b, floorf(28.0f * s)))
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
			if (pt_in(mx, my, px, ay, floorf(134.0f * s), floorf(28.0f * s)))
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
				if (pt_in(mx, my, fx + (float)i * (tw + tgap), ty, tw, th + 18.0f * s))
				{
					app->cg_draft.preset_id = i;
					return 1;
				}
			}
			if (pt_in(mx, my, fx + 6.0f * (tw + tgap), ty + 10.0f * s, floorf(100.0f * s), floorf(30.0f * s)))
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
			if (pt_in(mx, my, fx + fw - 130.0f * s, iy, 130.0f * s, 32.0f * s))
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
			if (pt_in(mx, my, fx + 58.0f * s, sy, 130.0f * s, 32.0f * s))
			{
				app->cg_focus = 5;
				return 1;
			}
			for (i = 0; i < 8; i++)
			{
				if (pt_in(mx, my, fx + 204.0f * s + (float)i * 42.0f * s, sy, 34.0f * s, 32.0f * s))
				{
					snprintf(app->cg_draft.solid_color, sizeof(app->cg_draft.solid_color), "%s", k_solid_swatches[i]);
					return 1;
				}
			}
		}
	}

	if (pt_in(mx, my, fx, my0 + mh - 52.0f * s, 200.0f * s, 36.0f * s))
	{
		if (!app->cg_draft.name[0] || !app->cg_draft.exe_path[0])
		{
			show_toast(app, "Enter a Name and select an .EXE path first.");
			return 1;
		}
		{
			int saved_idx = fs_custom_games_add_or_update(&app->custom_games, app->cg_edit_idx, &app->cg_draft);
			if (saved_idx >= 0)
			{
				fs_custom_games_save(&app->custom_games);
				app->selected_list_idx = app->vis_count + saved_idx;
				show_toast(app, app->cg_edit_idx >= 0 ? "Updated custom shortcut." : "Added custom .EXE shortcut.");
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

static void run_onboarding_autodetect(struct fs_app *app)
{
	int total_maps;
	const char *extra_hint = "";
#ifdef _WIN32
	static const char *const k_common[] = {
		"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Halo The Master Chief Collection\\halo1\\maps\\bloodgulch.map",
		"C:\\Program Files\\Steam\\steamapps\\common\\Halo The Master Chief Collection\\halo1\\maps\\bloodgulch.map",
		"C:\\Program Files (x86)\\Microsoft Games\\Halo Custom Edition\\maps\\bloodgulch.map",
		"C:\\Program Files (x86)\\Microsoft Games\\Halo\\MAPS\\bloodgulch.map"
	};
	size_t ci;
#endif
	if (!app) return;
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	rebuild_visible_list(app);
	total_maps = app->setup.xbox_maps_count + app->setup.custom_maps_count +
		app->setup.spv3_maps_count + app->setup.stubbs_maps_count;
#ifdef _WIN32
	if (total_maps == 0)
	{
		for (ci = 0; ci < sizeof(k_common) / sizeof(k_common[0]); ci++)
		{
			if (GetFileAttributesA(k_common[ci]) != INVALID_FILE_ATTRIBUTES)
			{
				extra_hint = " (MCC/CE install spotted on C:, click IMPORT MAPS FOLDER)";
				break;
			}
		}
	}
#endif
	if (total_maps > 0)
	{
		snprintf(app->onboarding.scan_status, sizeof(app->onboarding.scan_status),
			"Ready! Found %d shared maps in GAME MAPS%s.", total_maps, extra_hint);
	}
	else
	{
		snprintf(app->onboarding.scan_status, sizeof(app->onboarding.scan_status),
			"No maps in GAME MAPS yet%s.", extra_hint);
	}
}

static void handle_mouse_click(struct fs_app *app, float mx, float my)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	int i;

	compute_chrome_metrics_ex(app, w, h, app->hub_panel, &M);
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
			show_toast(app, "Returning game to FaberOnline Hub...");
			return;
		}
		if (pt_in(mx, my, btn_resume.x, btn_resume.y, btn_resume.w, btn_resume.h))
		{
			overlay_hide(app);
			return;
		}
		if (pt_in(mx, my, w - floorf(212.0f * M.s) - 14.0f * M.s, h - M.bot_h + 4.0f * M.s, floorf(212.0f * M.s), 26.0f * M.s))
		{
			cycle_overlay_theme(app);
			return;
		}
		if (!pt_in(mx, my, lx, ly, lw, lh))
		{
			overlay_hide(app);
			return;
		}
		app->live_ui.hub_embed_mode = 0;
		act = fs_live_ui_handle_click(&app->live_ui, &app->live, &app->ov_themes, &app->packs, &app->cfg, app->toml_path, app->rt,
			mx, my, lx, ly, lw, lh, &ed_out, toast_msg, sizeof(toast_msg));
		if (act == FS_LIVE_ACT_CLOSE)
			overlay_hide(app);
		else if (act == FS_LIVE_ACT_OPEN_GUIDE)
			guide_open_or_sync(app, 1);
		else if (act == FS_LIVE_ACT_THEME_CHANGED)
		{
			fs_art_clear_text_cache(&app->art);
			if (toast_msg[0]) show_toast(app, toast_msg);
		}
		else if (act == FS_LIVE_ACT_TOAST && toast_msg[0])
			show_toast(app, toast_msg);
		return;
	}

	if (app->onboarding.open)
	{
		int ed_out = -1;
		char toast_msg[192] = "";
		float mw = floorf(840.0f * M.s);
		float mh = floorf(460.0f * M.s);
		float ox, oy;
		int act;
		if (mw > w - 40.0f * M.s) mw = w - 40.0f * M.s;
		if (mh > M.body_h - 32.0f * M.s) mh = M.body_h - 32.0f * M.s;
		ox = floorf((w - mw) * 0.5f);
		oy = M.top_h + floorf((M.body_h - mh) * 0.5f);
		act = fs_onboarding_handle_click(&app->onboarding, mx, my, ox, oy, mw, mh, &ed_out, toast_msg, sizeof(toast_msg));
		if (act == FS_ONB_ACT_AUTODETECT)
		{
			run_onboarding_autodetect(app);
			show_toast(app, app->onboarding.scan_status[0] ? app->onboarding.scan_status : "Map scan complete.");
		}
		else if (act == FS_ONB_ACT_IMPORT_XBOX || act == FS_ONB_ACT_IMPORT_STUBBS_ISO)
		{
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
			toggle_drawer(app, 2);
		}
		else if (act == FS_ONB_ACT_QUEUE_ED && ed_out >= 0 && ed_out < FS_EDITION_COUNT)
		{
			if (app->rt[ed_out].exe_present)
			{
				show_toast(app, "Edition already installed.");
			}
			else if (fs_downloads_queue_edition(&app->downloads, ed_out, (ed_out == FS_ED_MANTLECS && _stricmp(app->cfg.mantlecs_channel, "beta") == 0)))
			{
				const struct fs_edition_desc *ed = fs_editions_get(ed_out);
				show_toast(app, ed ? ed->title : "Queued edition in background.");
			}
			else
			{
				show_toast(app, "Unable to queue selected edition.");
			}
		}
		else if (act == FS_ONB_ACT_QUEUE_RECOMMENDED)
		{
			int qcnt = 0;
			if (!app->rt[FS_ED_FABERCE].exe_present && fs_downloads_queue_edition(&app->downloads, FS_ED_FABERCE, 0))
				qcnt++;
			if (!app->rt[FS_ED_OPENFORGE].exe_present && fs_downloads_queue_edition(&app->downloads, FS_ED_OPENFORGE, 0))
				qcnt++;
			show_toast(app, qcnt > 0 ? "Queued recommended Halo CE editions in background." : "Recommended editions are already ready.");
		}
		else if (act == FS_ONB_ACT_INLINE_LOGIN)
		{
			if (!app->onboarding.user_draft[0] || !app->onboarding.pass_draft[0])
			{
				show_toast(app, "Enter both username and password.");
			}
			else
			{
				fs_faberlive_auth_login(&app->live, app->onboarding.user_draft, app->onboarding.pass_draft);
				show_toast(app, "Signing in to halostats.cc...");
			}
		}
		else if (act == FS_ONB_ACT_INLINE_CODE_LOGIN)
		{
			if (strlen(app->onboarding.code_draft) < 6)
			{
				show_toast(app, "Enter your 6-digit device link code.");
			}
			else
			{
				fs_faberlive_auth_login_by_code(&app->live, app->onboarding.code_draft);
				show_toast(app, "Verifying 6-digit device code...");
			}
		}
		else if (act == FS_ONB_ACT_OPEN_SPARTAN)
		{
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
			switch_hub_panel(app, FS_PANEL_SPARTAN);
		}
		else if (act == FS_ONB_ACT_FINISH)
		{
			if (app->onboarding.gamertag_draft[0] && strcmp(app->onboarding.gamertag_draft, app->live.gamertag) != 0)
			{
				snprintf(app->live.gamertag, sizeof(app->live.gamertag), "%s", app->onboarding.gamertag_draft);
				fs_faberlive_set_gamertag(&app->live, app->onboarding.gamertag_draft);
			}
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
			fs_audio_play(&app->audio, FS_SFX_INVITE);
			show_toast(app, "Welcome to FaberOnline!");
		}
		else if (toast_msg[0])
		{
			show_toast(app, toast_msg);
		}
		if (app->onboarding.input_focused || app->onboarding.auth_focus > 0) SDL_StartTextInput(app->window);
		else SDL_StopTextInput(app->window);
		return;
	}

	if (app->cg_modal_open)
	{
		handle_cg_modal_click(app, w, h, M.s, mx, my);
		return;
	}

	/* Top Bar Actions */
	if (app->downloads.hub_update_available && app->downloads.hub_latest_ver[0])
	{
		float brand_w = (float)fs_art_measure_text(&app->art, FS_FONT_HALO, sc_px(21.0f, M.s), "FABERONLINE");
		float ux = 54.0f * M.s + brand_w + 10.0f * M.s + 70.0f * M.s;
		if (pt_in(mx, my, ux, 14.0f * M.s, 118.0f * M.s, 20.0f * M.s))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			app->screen = FS_SCREEN_MAIN;
			toggle_drawer(app, 1);
			return;
		}
	}
	if (app->palette.open)
	{
		struct fs_palette_item picked;
		int pact = fs_palette_handle_click(&app->palette, mx, my, w, h, M.s, &picked);
		if (pact == 1)
			execute_palette_item(app, &picked);
		else if (pact == -1)
			SDL_StopTextInput(app->window);
		return;
	}
	if (pt_in(mx, my, M.btn_search.x, M.btn_search.y, M.btn_search.w, M.btn_search.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		fs_palette_open(&app->palette);
		fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
		SDL_StartTextInput(app->window);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		return;
	}
	{
		struct fs_invite_entry inv;
		if (first_active_invite(app, &inv))
		{
			float inv_w = floorf(344.0f * M.s);
			float inv_h = floorf(88.0f * M.s);
			float ix = w - inv_w - (M.fireteam_rail.w > 0.0f ? (M.fireteam_rail.w + 24.0f * M.s) : 16.0f * M.s);
			float iy = h - M.bot_h - inv_h - 12.0f * M.s;
			if (pt_in(mx, my, ix + 14.0f * M.s, iy + inv_h - 34.0f * M.s, 148.0f * M.s, 26.0f * M.s))
			{
				int ed_i, k;
#ifdef _WIN32
				if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				for (k = 0; k < app->live.invite_count; k++)
				{
					if (app->live.invites[k].id == inv.id)
						app->live.invites[k].dismissed = 1;
				}
#ifdef _WIN32
				if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				fs_faberlive_ack_invite_async(&app->live, inv.id);
				ed_i = fs_editions_find_by_slug(inv.game_id[0] ? inv.game_id : "faberce");
				if (ed_i < 0) ed_i = FS_ED_FABERCE;
				fs_audio_play(&app->audio, FS_SFX_INVITE);
				launch_edition_by_id_with_join(app, ed_i, inv.join_address);
				return;
			}
			if (pt_in(mx, my, ix + 170.0f * M.s, iy + inv_h - 34.0f * M.s, 108.0f * M.s, 26.0f * M.s))
			{
				int k;
#ifdef _WIN32
				if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				for (k = 0; k < app->live.invite_count; k++)
				{
					if (app->live.invites[k].id == inv.id)
						app->live.invites[k].dismissed = 1;
				}
#ifdef _WIN32
				if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				fs_faberlive_ack_invite_async(&app->live, inv.id);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, "Dismissed invite.");
				return;
			}
		}
	}
	if (pt_in(mx, my, M.id_card.x, M.id_card.y, M.id_card.w, M.id_card.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		app->active_drawer = 0;
		switch_hub_panel(app, FS_PANEL_SPARTAN);
		app->live_ui.active_tab = FS_LIVE_TAB_PROFILE;
		return;
	}
	if (pt_in(mx, my, M.btn_dl.x, M.btn_dl.y, M.btn_dl.w, M.btn_dl.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		toggle_drawer(app, 1);
		return;
	}
	if (pt_in(mx, my, M.btn_audio.x, M.btn_audio.y, M.btn_audio.w, M.btn_audio.h))
	{
		app->cfg.ui_sound_muted ^= 1;
		fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
		fs_config_save(&app->cfg, app->toml_path);
		if (!app->cfg.ui_sound_muted) fs_audio_play(&app->audio, FS_SFX_CLICK);
		show_toast(app, app->cfg.ui_sound_muted ? "UI Audio muted ([M] to unmute)." : "UI Audio enabled.");
		return;
	}
	if (pt_in(mx, my, M.btn_settings.x, M.btn_settings.y, M.btn_settings.w, M.btn_settings.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		toggle_drawer(app, 2);
		return;
	}
	if (pt_in(mx, my, M.btn_fireteam.x, M.btn_fireteam.y, M.btn_fireteam.w, M.btn_fireteam.h))
	{
		app->cfg.fireteam_rail_open ^= 1;
		app->rail_anim_ms = fs_now_ms();
		fs_config_save(&app->cfg, app->toml_path);
		fs_audio_play(&app->audio, FS_SFX_BLADE);
		return;
	}

	if (fs_faberlive_guide_is_open())
	{
		handle_guide_click(app, &M, mx, my);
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

	/* Slide-Over Drawers */
	if (app->active_drawer == 1 || app->active_drawer == 2)
	{
		float s = M.s;
		float dx = M.drawer_rect.x, dy = M.drawer_rect.y, dw = M.drawer_rect.w, dh = M.drawer_rect.h;
		if (!pt_in(mx, my, dx, dy, dw, dh) ||
			pt_in(mx, my, dx + dw - 114.0f * s, dy + 11.0f * s, 96.0f * s, 26.0f * s))
		{
			toggle_drawer(app, 0);
			return;
		}
		if (app->active_drawer == 1)
		{
			char toast_msg[192] = "";
			if (fs_downloads_handle_click(&app->downloads, app->rt, &app->cfg, mx, my,
				dx + 10.0f * s, dy + 50.0f * s, dw - 20.0f * s, dh - 58.0f * s, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			{
				show_toast(app, toast_msg);
			}
		}
		else
		{
			float py = dy + 52.0f * s;
			float py2 = py + 34.0f * s;
			float pw = floorf((dw - 44.0f * s) / 4.0f);
			int res;
			if (pt_in(mx, my, dx + dw - 376.0f * s, dy + 11.0f * s, 152.0f * s, 26.0f * s))
			{
				int was_testing = (_stricmp(app->cfg.update_channel, "testing") == 0);
				snprintf(app->cfg.update_channel, sizeof(app->cfg.update_channel), "%s", was_testing ? "stable" : "testing");
				fs_config_save(&app->cfg, app->toml_path);
				app->downloads.cfg_copy = app->cfg;
				fs_downloads_check_installed_async(&app->downloads, app->rt, (_stricmp(app->cfg.mantlecs_channel, "beta") == 0));
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, was_testing ? "Update channel switched to STABLE." : "Update channel switched to TESTING (pre-release).");
				return;
			}
			if (pt_in(mx, my, dx + dw - 216.0f * s, dy + 11.0f * s, 94.0f * s, 26.0f * s))
			{
				app->active_drawer = 0;
				app->screen = FS_SCREEN_CREDITS;
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s, py, pw, 28.0f * s))
			{
				app->cfg.ui_sound_muted ^= 1;
				fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
				fs_config_save(&app->cfg, app->toml_path);
				if (!app->cfg.ui_sound_muted) fs_audio_play(&app->audio, FS_SFX_CLICK);
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s + (pw + 6.0f * s), py, pw, 28.0f * s))
			{
				app->cfg.smooth_motion ^= 1;
				fs_config_save(&app->cfg, app->toml_path);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, app->cfg.smooth_motion ? "Smooth 150ms motion enabled." : "Instant blade motion enabled.");
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s + 2.0f * (pw + 6.0f * s), py, pw, 28.0f * s))
			{
				app->cfg.discord_rpc ^= 1;
				fs_discord_set_enabled(&app->discord, app->cfg.discord_rpc);
				fs_config_save(&app->cfg, app->toml_path);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, app->cfg.discord_rpc ? "Discord Rich Presence enabled." : "Discord Rich Presence disabled.");
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s + 3.0f * (pw + 6.0f * s), py, pw, 28.0f * s))
			{
				app->active_drawer = 0;
				app->onboarding.open = 1;
				app->onboarding.step = 0;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s, py2, pw, 26.0f * s))
			{
				app->cfg.show_custom_visors ^= 1;
				app->live.cosmetics.visor_enabled = app->cfg.show_custom_visors;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, app->cfg.show_custom_visors ? "Custom Visor styles enabled." : "Custom Visor styles hidden.");
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s + (pw + 6.0f * s), py2, pw, 26.0f * s))
			{
				app->cfg.show_armor_fx ^= 1;
				app->live.cosmetics.armor_fx_enabled = app->cfg.show_armor_fx;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, app->cfg.show_armor_fx ? "Mythic Armor Effects enabled." : "Mythic Armor Effects hidden.");
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s + 2.0f * (pw + 6.0f * s), py2, pw, 26.0f * s))
			{
				app->cfg.show_weapon_skins ^= 1;
				app->live.cosmetics.weapon_skins_enabled = app->cfg.show_weapon_skins;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, app->cfg.show_weapon_skins ? "Weapon Skins enabled." : "Weapon Skins hidden.");
				return;
			}
			if (pt_in(mx, my, dx + 12.0f * s + 3.0f * (pw + 6.0f * s), py2, pw, 26.0f * s))
			{
				app->cfg.show_armor_skins ^= 1;
				app->live.cosmetics.armor_skins_enabled = app->cfg.show_armor_skins;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, app->cfg.show_armor_skins ? "Armor Skins enabled." : "Armor Skins hidden.");
				return;
			}
			res = fs_setup_handle_click(&app->setup, mx, my,
				dx + 10.0f * s, py2 + 34.0f * s, dw - 20.0f * s, dh - (py2 + 34.0f * s - dy) - 8.0f * s,
				app->suite_root, app->toml_path, &app->cfg, app->rt);
			if (res == 2)
			{
				app->active_drawer = 0;
				open_custom_game_modal(app, -1);
			}
			else if (res)
			{
				rebuild_visible_list(app);
			}
		}
		return;
	}

	/* Bottom-Strip Downloads Pill */
	{
		char dl_bar_txt[96] = "";
		int dl_badge = 0;
		fs_downloads_active_summary(&app->downloads, app->rt, dl_bar_txt, sizeof(dl_bar_txt), &dl_badge);
		if (dl_bar_txt[0])
		{
			float th_w = floorf(236.0f * M.s);
			float dl_pw = floorf(214.0f * M.s);
			float dl_px = w - th_w - 14.0f * M.s - dl_pw - 8.0f * M.s;
			if (pt_in(mx, my, dl_px, h - M.bot_h + 4.0f * M.s, dl_pw, 25.0f * M.s))
			{
				app->screen = FS_SCREEN_MAIN;
				toggle_drawer(app, 1);
				return;
			}
		}
	}

	/* Right Persistent Fireteam Dock / Rail */
	if (M.fireteam_rail.w > 24.0f * M.s && pt_in(mx, my, M.fireteam_rail.x, M.fireteam_rail.y, M.fireteam_rail.w, M.fireteam_rail.h))
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		if (M.fireteam_rail.w < 120.0f * M.s)
		{
			if (fs_social_v4_click_fireteam_dock(&app->social_v4, &app->live, mx, my,
				M.fireteam_rail.x, M.fireteam_rail.y, M.fireteam_rail.w, M.fireteam_rail.h, &act))
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				handle_v4_action(app, &act);
			}
			return;
		}
		if (fs_social_v4_click_fireteam_rail(&app->social_v4, &app->live, mx, my,
			M.fireteam_rail.x, M.fireteam_rail.y, M.fireteam_rail.w, M.fireteam_rail.h, &act))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			handle_v4_action(app, &act);
		}
		if (app->social_v4.rail_chat_focused) SDL_StartTextInput(app->window);
		return;
	}

	app->social_v4.rail_chat_focused = 0;

	/* Switch 5 Hub Panel Spines */
	for (i = 0; i < FS_HUB_PANEL_COUNT; i++)
	{
		if (i != app->hub_panel && pt_in(mx, my, M.hub_spine[i].x, M.hub_spine[i].y, M.hub_spine[i].w, M.hub_spine[i].h))
		{
			switch_hub_panel(app, i);
			return;
		}
	}

	/* Active Panel Content Clicks */
	if (app->hub_panel == FS_PANEL_COMMUNITY)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		if (fs_social_v4_click_community(&app->social_v4, &app->live, &app->packs, mx, my,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &act))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			handle_v4_action(app, &act);
		}
	}
	else if (app->hub_panel == FS_PANEL_PLAY)
	{
		float s = M.s;
		float cx = M.hub_content.x, cy = M.hub_content.y, cw = M.hub_content.w, ch = M.hub_content.h;
		float list_w = (cw >= 780.0f * s) ? floorf(224.0f * s) : floorf(cw * 0.28f);
		float det_x = cx + list_w + floorf(12.0f * s);
		float det_w = cw - list_w - floorf(12.0f * s);
		float add_btn_h = floorf(32.0f * s), list_h = ch - add_btn_h - floorf(8.0f * s);
		float row_h = floorf(44.0f * s), row_gap = floorf(5.0f * s);
		float sub_h = floorf(30.0f * s);
		float stage_y = cy + sub_h + floorf(8.0f * s);
		float stage_h = ch - sub_h - floorf(8.0f * s);
		static const float k_tab_x[3] = { 0.0f, 128.0f, 260.0f };
		static const float k_tab_w[3] = { 122.0f, 126.0f, 142.0f };
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		int max_rows = (int)((list_h - 12.0f * s) / (row_h + row_gap));
		if (max_rows < 1) max_rows = 1;

		if (pt_in(mx, my, cx, cy + list_h + 8.0f * s, list_w, add_btn_h))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			open_custom_game_modal(app, -1);
			return;
		}
		for (i = 0; i < max_rows && (app->list_scroll + i) < tot; i++)
		{
			float ry = cy + 7.0f * s + (float)i * (row_h + row_gap);
			if (pt_in(mx, my, cx + 7.0f * s, ry, list_w - 14.0f * s, row_h))
			{
				int item_i = app->list_scroll + i;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				if (rows[item_i].kind == 2)
				{
					app->play_show_more ^= 1;
					if (!app->play_show_more && app->selected_list_idx > item_i)
						app->selected_list_idx = 0;
				}
				else
				{
					app->selected_list_idx = item_i;
				}
				return;
			}
		}
		for (i = 0; i < 3; i++)
		{
			float tx = det_x + floorf(k_tab_x[i] * s);
			float tw = floorf(k_tab_w[i] * s);
			if (pt_in(mx, my, tx, cy, tw, sub_h))
			{
				app->play_subtab = i;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				return;
			}
		}
		if (app->play_subtab == 2)
		{
			char toast_msg[192] = "";
			if (fs_loadouts_handle_click(&app->loadouts, mx, my, det_x, stage_y, det_w, stage_h, toast_msg, sizeof(toast_msg)))
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				if (toast_msg[0]) show_toast(app, toast_msg);
			}
			return;
		}
		if (app->play_subtab == 1)
		{
			char mname[64] = "", toast_msg[192] = "";
			int act = fs_map_vault_handle_click(&app->map_vault, mx, my, det_x, stage_y, det_w, stage_h,
				mname, sizeof(mname), toast_msg, sizeof(toast_msg));
			if (act == FS_MV_ACT_LAUNCH_MAP && mname[0])
				launch_map_in_edition(app, mname, 0);
			else if (act == FS_MV_ACT_OPEN_FORGE && mname[0])
				launch_map_in_edition(app, mname, 1);
			else if (act == FS_MV_ACT_TOAST && toast_msg[0])
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, toast_msg);
			}
			else
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
			return;
		}

		if (app->selected_list_idx >= 0 && app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 0)
		{
			int ed_idx = rows[app->selected_list_idx].idx;
			const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
			const struct fs_edition_runtime *r = &app->rt[ed_idx];
			float btn_y = stage_y + stage_h - floorf(52.0f * s);
			float bar_y = btn_y - floorf(40.0f * s);

			if (ed_idx == FS_ED_MANTLECS)
			{
				if (pt_in(mx, my, det_x + 20.0f * s, bar_y, 132.0f * s, 28.0f * s))
				{
					snprintf(app->cfg.mantlecs_channel, sizeof(app->cfg.mantlecs_channel), "stable");
					fs_config_save(&app->cfg, app->toml_path);
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					show_toast(app, "Mantle CS channel: Stable Portable.");
					return;
				}
				if (pt_in(mx, my, det_x + 158.0f * s, bar_y, 126.0f * s, 28.0f * s))
				{
					snprintf(app->cfg.mantlecs_channel, sizeof(app->cfg.mantlecs_channel), "beta");
					fs_config_save(&app->cfg, app->toml_path);
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					show_toast(app, "Mantle CS channel: Beta Portable.");
					return;
				}
				if (pt_in(mx, my, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_LAUNCH);
					launch_edition_by_id(app, FS_ED_MANTLECS);
					return;
				}
				if (pt_in(mx, my, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					if (r->update_available)
					{
						int is_beta = (_stricmp(app->cfg.mantlecs_channel, "beta") == 0);
						fs_downloads_queue_edition(&app->downloads, FS_ED_MANTLECS, is_beta);
						toggle_drawer(app, 1);
						show_toast(app, "Queued Mantle CS update in Downloads.");
					}
					else if (r->is_linked)
					{
						fs_edition_unlink(FS_ED_MANTLECS, &app->cfg);
						fs_config_save(&app->cfg, app->toml_path);
						fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
						show_toast(app, "Unlinked custom Mantle CS path.");
					}
					else
					{
						char picked[600];
						if (fs_pick_file_dialog("Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0",
							"Link Existing Mantle.CS.exe", picked, sizeof(picked)))
						{
							if (fs_edition_link_existing(FS_ED_MANTLECS, picked, &app->cfg))
							{
								fs_config_save(&app->cfg, app->toml_path);
								fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
								rebuild_visible_list(app);
								show_toast(app, "Linked existing Mantle CS executable.");
							}
						}
					}
					return;
				}
			}
			else
			{
				int max_chips = (int)((det_w - 208.0f * s) / floorf(120.0f * s));
				int show_cnt = app->loadouts.count;
				int has_qmaps = (app->map_vault.count > 0) ? 1 : 0;
				if (max_chips < 1) max_chips = 1;
				if (show_cnt > max_chips) show_cnt = max_chips;
				if (show_cnt > 4) show_cnt = 4;

				if (has_qmaps)
				{
					float qy = bar_y - 34.0f * s;
					int qmax = app->map_vault.count;
					int q;
					if (qmax > 3) qmax = 3;
					for (q = 0; q < qmax; q++)
					{
						float qx = det_x + 92.0f * s + (float)q * floorf(118.0f * s);
						if (pt_in(mx, my, qx, qy, floorf(112.0f * s), 26.0f * s))
						{
							launch_map_in_edition(app, app->map_vault.items[q].scenario_name, 0);
							return;
						}
					}
					if (pt_in(mx, my, det_x + 92.0f * s + (float)qmax * floorf(118.0f * s), qy, floorf(98.0f * s), 26.0f * s))
					{
						app->play_subtab = 1;
						fs_audio_play(&app->audio, FS_SFX_BLADE);
						return;
					}
				}

				for (i = 0; i < show_cnt; i++)
				{
					float px = det_x + 92.0f * s + (float)i * floorf(118.0f * s);
					if (pt_in(mx, my, px, bar_y, floorf(112.0f * s), 28.0f * s))
					{
						char toast_msg[192] = "";
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						if (fs_loadouts_apply(&app->loadouts, i, toast_msg, sizeof(toast_msg)) && toast_msg[0])
							show_toast(app, toast_msg);
						return;
					}
				}
				if (pt_in(mx, my, det_x + 92.0f * s + (float)show_cnt * floorf(118.0f * s), bar_y, floorf(98.0f * s), 28.0f * s))
				{
					app->play_subtab = 2;
					fs_audio_play(&app->audio, FS_SFX_BLADE);
					return;
				}
				if (pt_in(mx, my, det_x + 20.0f * s, btn_y, 206.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_LAUNCH);
					launch_edition_by_id(app, ed_idx);
					return;
				}
				if (pt_in(mx, my, det_x + 236.0f * s, btn_y, 174.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					if (!r->exe_present && ed->github_repo)
					{
						char picked[600], dlg_title[128];
						snprintf(dlg_title, sizeof(dlg_title), "Link Existing %s Executable", ed->title);
						if (fs_pick_file_dialog("Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0",
							dlg_title, picked, sizeof(picked)))
						{
							if (fs_edition_link_existing(ed_idx, picked, &app->cfg))
							{
								fs_config_save(&app->cfg, app->toml_path);
								fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
								rebuild_visible_list(app);
								show_toast(app, "Linked existing standalone install.");
							}
						}
					}
					else if (r->update_available && ed->github_repo)
					{
						fs_downloads_queue_edition(&app->downloads, ed_idx, 0);
						toggle_drawer(app, 1);
						show_toast(app, "Queued update in Downloads.");
					}
					else if (r->is_linked)
					{
						fs_edition_unlink(ed_idx, &app->cfg);
						fs_config_save(&app->cfg, app->toml_path);
						fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
						show_toast(app, "Unlinked standalone executable.");
					}
					else
					{
						toggle_drawer(app, 2);
						fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
					}
					return;
				}
			}
		}
		else if (app->selected_list_idx >= 0 && app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 1)
		{
			int cg_i = rows[app->selected_list_idx].idx;
			float btn_y = stage_y + stage_h - floorf(52.0f * s);
			if (pt_in(mx, my, det_x + 20.0f * s, btn_y, 220.0f * s, 38.0f * s))
			{
				fs_audio_play(&app->audio, FS_SFX_LAUNCH);
				launch_custom_game(app, cg_i);
				return;
			}
			if (pt_in(mx, my, det_x + 250.0f * s, btn_y, 110.0f * s, 38.0f * s))
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				open_custom_game_modal(app, cg_i);
				return;
			}
			if (pt_in(mx, my, det_x + 370.0f * s, btn_y, 110.0f * s, 38.0f * s))
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_custom_games_remove(&app->custom_games, cg_i);
				fs_custom_games_save(&app->custom_games);
				rebuild_visible_list(app);
				show_toast(app, "Removed custom shortcut.");
				return;
			}
		}
	}
	else if (app->hub_panel == FS_PANEL_LOBBIES)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		if (fs_social_v4_click_lobbies(&app->social_v4, &app->live, &app->packs, mx, my,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &act))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			handle_v4_action(app, &act);
		}
		if (app->social_v4.chat_focused || app->social_v4.lfg_modal_open || app->social_v4.host_modal_open)
			SDL_StartTextInput(app->window);
	}
	else if (app->hub_panel == FS_PANEL_WORKSHOP)
	{
		float s = M.s;
		float rail_w = floorf(182.0f * s), gap_w = floorf(10.0f * s);
		float body_x = M.hub_content.x + rail_w + gap_w;
		float body_w = M.hub_content.w - rail_w - gap_w;
		float body_y = M.hub_content.y;
		float body_h = M.hub_content.h;
		float btn_h = floorf(38.0f * s), btn_gap = floorf(7.0f * s);
		char toast_msg[192] = "";
		int wi;

		for (wi = 0; wi < 5; wi++)
		{
			float by = M.hub_content.y + 32.0f * s + (float)wi * (btn_h + btn_gap);
			if (pt_in(mx, my, M.hub_content.x + 8.0f * s, by, rail_w - 16.0f * s, btn_h))
			{
				app->workshop_subtab = wi;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				if (wi == 1)
				{
					fs_fileshare_scan_local(&app->fileshare, &app->cfg);
					SDL_StopTextInput(app->window);
				}
				else if (wi == 2 || wi == 3)
				{
					if (!app->theme_ws.catalog_loaded)
						fs_theme_workshop_refresh_async(&app->theme_ws, &app->live);
					app->theme_ws.tab = (wi == 3) ? FS_TW_TAB_SUBMIT : FS_TW_TAB_COMMUNITY;
					SDL_StartTextInput(app->window);
				}
				else if (wi == 4)
				{
					SDL_StopTextInput(app->window);
				}
				else
				{
					SDL_StartTextInput(app->window);
				}
				return;
			}
		}

		if (app->workshop_subtab == 0)
		{
			float strip_h = floorf(108.0f * s);
			float pk_h = body_h - strip_h - gap_w;
			if (pt_in(mx, my, body_x, body_y + pk_h + gap_w, body_w, strip_h))
			{
				app->workshop_subtab = 1;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				fs_fileshare_scan_local(&app->fileshare, &app->cfg);
				return;
			}
			if (fs_pack_workshop_handle_click(&app->packs, &app->live, mx, my,
				body_x, body_y, body_w, pk_h, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, toast_msg);
			}
		}
		else if (app->workshop_subtab == 1)
		{
			if (fs_fileshare_click_gallery(&app->fileshare, &app->live, mx, my,
				body_x, body_y, body_w, body_h, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, toast_msg);
			}
		}
		else if (app->workshop_subtab == 2 || app->workshop_subtab == 3)
		{
			int cat_idx = -1;
			char folder_out[64] = "";
			int act = fs_theme_workshop_handle_click(&app->theme_ws, &app->ov_themes, &app->live, mx, my,
				body_x, body_y, body_w, body_h, &cat_idx, folder_out, sizeof(folder_out),
				toast_msg, sizeof(toast_msg));
			if (app->theme_ws.tab == FS_TW_TAB_SUBMIT)
				app->workshop_subtab = 3;
			else if (app->workshop_subtab == 3)
				app->workshop_subtab = 2;
			if (act == FS_TW_ACT_APPLY_THEME && folder_out[0])
			{
				if (fs_overlay_theme_select_by_folder(&app->ov_themes, folder_out))
				{
					snprintf(app->cfg.overlay_theme, sizeof(app->cfg.overlay_theme), "%s", folder_out);
					fs_config_save(&app->cfg, app->toml_path);
					fs_art_clear_text_cache(&app->art);
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					show_toast(app, "Applied Community Overlay Theme!");
				}
			}
			else if (act == FS_TW_ACT_RESCAN_THEMES)
			{
				fs_overlay_theme_rescan(&app->ov_themes, app->cfg.overlay_theme);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, "Rescanned Suite\\OverlayThemes.");
			}
			else if (act == FS_TW_ACT_QUEUE_INSTALL && cat_idx >= 0 && cat_idx < app->theme_ws.catalog_count)
			{
				const struct fs_remote_theme_entry *te = &app->theme_ws.catalog[cat_idx];
				if (fs_downloads_queue_theme(&app->downloads, te->theme_id, te->title, te->download_url, te->sha256))
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					show_toast(app, "Queued SHA-256 verified Overlay Theme install...");
				}
				else
				{
					show_toast(app, "Cannot install theme: invalid ID, URL, or SHA-256.");
				}
			}
			else if (toast_msg[0])
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				show_toast(app, toast_msg);
			}
		}
		else
		{
			int act = fs_theme_studio_handle_click(&app->theme_studio, &app->ov_themes, &app->cfg, app->toml_path,
				mx, my, body_x, body_y, body_w, body_h, toast_msg, sizeof(toast_msg));
			if (act != FS_TS_ACT_NONE)
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			if (act == FS_TS_ACT_SAVED_APPLIED)
				fs_art_clear_text_cache(&app->art);
			if (act == FS_TS_ACT_EXPORTED_ZIP)
			{
				snprintf(app->theme_ws.sub_theme_id, sizeof(app->theme_ws.sub_theme_id), "%s", app->theme_studio.export_folder);
				snprintf(app->theme_ws.sub_title, sizeof(app->theme_ws.sub_title), "%s", app->theme_studio.draft.name);
				snprintf(app->theme_ws.sub_version, sizeof(app->theme_ws.sub_version), "%s", app->theme_studio.draft.version);
				snprintf(app->theme_ws.sub_sha256, sizeof(app->theme_ws.sub_sha256), "%s", app->theme_studio.last_sha256);
				snprintf(app->theme_ws.sub_size_str, sizeof(app->theme_ws.sub_size_str), "%llu", (unsigned long long)app->theme_studio.last_zip_size);
			}
			if (toast_msg[0])
				show_toast(app, toast_msg);
		}
	}
	else /* FS_PANEL_SPARTAN */
	{
		int ed_out = -1;
		char toast_msg[192] = "";
		int act;
		app->live_ui.overlay_active = 0;
		app->live_ui.hub_embed_mode = 1;
		act = fs_live_ui_handle_click(&app->live_ui, &app->live, &app->ov_themes, &app->packs, &app->cfg, app->toml_path, app->rt,
			mx, my, M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &ed_out, toast_msg, sizeof(toast_msg));
		if (act != FS_LIVE_ACT_NONE) fs_audio_play(&app->audio, FS_SFX_CLICK);
		if (act == FS_LIVE_ACT_OPEN_GUIDE) guide_open_or_sync(app, 1);
		else if (act == FS_LIVE_ACT_OPEN_SETUP) toggle_drawer(app, 2);
		else if (act == FS_LIVE_ACT_THEME_CHANGED)
		{
			fs_art_clear_text_cache(&app->art);
			if (toast_msg[0]) show_toast(app, toast_msg);
		}
		else if (act == FS_LIVE_ACT_TOAST && toast_msg[0]) show_toast(app, toast_msg);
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
			int untracked = (ced->bridge_mode == FS_BRIDGE_NONE) ? 1 : 0;
			app->overlay_ed_idx = cur_ed;
			app->live.suppress_auto_heartbeat = (cur_ed == FS_ED_FABERCE || cur_ed == FS_ED_SPV3) ? 1 : 0;
			app->live_ui.overlay_ed_idx = cur_ed;
			app->live_ui.overlay_is_external = untracked;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ced->title);
			fs_faberlive_set_presence(&app->live, ced->slug, ced->title, untracked);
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
	if (app->ev_legacy_toggle && WaitForSingleObject(app->ev_legacy_toggle, 0) == WAIT_OBJECT_0)
		toggle_req = 1;
	if (app->ev_overlay_guide && WaitForSingleObject(app->ev_overlay_guide, 0) == WAIT_OBJECT_0)
		guide_req = 1;
	if (app->ev_legacy_guide && WaitForSingleObject(app->ev_legacy_guide, 0) == WAIT_OBJECT_0)
		guide_req = 1;
	{
		HWND fg = GetForegroundWindow();
		HWND ghwnd = (HWND)fs_session_get_game_hwnd(&app->session);
		DWORD fg_pid = 0;
		int alt_f1, stab;
		if (fg) GetWindowThreadProcessId(fg, &fg_pid);
		fg_ok = (fg && (fs_session_matches_pid(&app->session, (unsigned long)fg_pid) ||
			(ghwnd && fg == ghwnd) || fg_pid == app->overlay_host_pid)) ? 1 : 0;

		alt_f1 = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) && ((GetAsyncKeyState(VK_F1) & 0x8000) != 0);
		stab = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) && ((GetAsyncKeyState(VK_TAB) & 0x8000) != 0);
		if (fg_ok && alt_f1 && !app->prev_global_alt_f1)
			toggle_req = 1;
		if (fg_ok && stab && !app->prev_global_shift_tab)
			toggle_req = 1;
		app->prev_global_alt_f1 = alt_f1;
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
	const char *cli_ov_theme = NULL;
	const char *cli_select_slug = NULL;
	int cli_panel = 0, cli_show_all = 0, cli_open_social = 0, cli_live_tab = 0, cli_live_subtab = 0, cli_np_pack = -1, cli_np_page = -1;
	int cli_em_filter = -1, cli_season_cat = -1, cli_chal_filter = -1;
	int cli_workshop_subtab = 0, cli_play_subtab = 0, cli_drawer = 0, cli_onboarding = 0, cli_no_fireteam = 0, cli_post_update = 0, cli_preview_palette = 0, cli_preview_invite = 0, cli_preview_gamepad = 0;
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
		if (strcmp(argv[i], "--apply-update") == 0 && i + 3 < argc)
		{
			unsigned long wait_pid = (unsigned long)strtoul(argv[++i], NULL, 10);
			const char *payload_dir = argv[++i];
			const char *suite_root = argv[++i];
			int relaunch = 1, k;
			char uerr[256] = "";
			for (k = 1; k < argc; k++)
			{
				if (strcmp(argv[k], "--no-relaunch") == 0)
					relaunch = 0;
			}
			return fs_updater_apply_staged_update(wait_pid, payload_dir, suite_root, relaunch, uerr, sizeof(uerr)) ? 0 : 1;
		}
		else if (strcmp(argv[i], "--test-theme-zip") == 0 && i + 2 < argc)
		{
			static const char *const k_theme_exts[] = { ".toml", ".png", ".ttf", ".otf", ".txt", ".md", NULL };
			const char *zpath = argv[++i];
			const char *zdest = argv[++i];
			char zerr[192] = "";
			int ok = fs_zip_extract_checked(
				zpath, zdest, "theme.toml", k_theme_exts,
				15ULL * 1024ULL * 1024ULL, NULL, NULL, NULL, zerr, sizeof(zerr));
			printf("%s%s%s\n", ok ? "THEME_ZIP_OK" : "THEME_ZIP_REJECTED: ", ok ? "" : zerr, "");
			return ok ? 0 : 1;
		}
		else if (strcmp(argv[i], "--test-theme-export") == 0 && i + 2 < argc)
		{
			const char *tdir = argv[++i];
			const char *outz = argv[++i];
			char sha[68] = "", eerr[192] = "";
			uint64_t zsz = 0ULL;
			int ok = fs_overlay_theme_export_zip(tdir, outz, sha, sizeof(sha), &zsz, eerr, sizeof(eerr));
			if (ok)
				printf("THEME_EXPORT_OK %llu %s\n", (unsigned long long)zsz, sha);
			else
				printf("THEME_EXPORT_ERR: %s\n", eerr);
			return ok ? 0 : 1;
		}
		else if (strcmp(argv[i], "--test-map-vault") == 0 && i + 1 < argc)
		{
			struct fs_map_vault_state *mv = (struct fs_map_vault_state *)calloc(1, sizeof(*mv));
			const char *mdir = argv[++i];
			int mi;
			if (!mv) return 1;
			fs_map_vault_init(mv, ".");
			fs_map_vault_scan_dir(mv, mdir, "test_maps");
			printf("MAP_VAULT_OK %d\n", mv->count);
			for (mi = 0; mi < mv->count; mi++)
			{
				printf("%s|%s|%u|%d\n", mv->items[mi].file_name, mv->items[mi].scenario_name,
					mv->items[mi].version, mv->items[mi].scenario_type);
			}
			free(mv);
			return 0;
		}
	}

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
		else if (strcmp(argv[i], "--panel") == 0 && i + 1 < argc)
		{
			cli_panel = atoi(argv[++i]);
			if (cli_panel < 0) cli_panel = 0;
			if (cli_panel >= FS_HUB_PANEL_COUNT) cli_panel = FS_HUB_PANEL_COUNT - 1;
		}
		else if (strcmp(argv[i], "--overlay-theme") == 0 && i + 1 < argc) cli_ov_theme = argv[++i];
		else if (strcmp(argv[i], "--show-all") == 0) cli_show_all = 1;
		else if (strcmp(argv[i], "--open-social") == 0) cli_open_social = 1;
		else if (strcmp(argv[i], "--live-tab") == 0 && i + 1 < argc)
		{
			cli_open_social = 1;
			cli_live_tab = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--live-subtab") == 0 && i + 1 < argc)
		{
			cli_live_subtab = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--np-pack") == 0 && i + 1 < argc)
		{
			cli_np_pack = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--np-page") == 0 && i + 1 < argc)
		{
			cli_np_page = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--emblem-filter") == 0 && i + 1 < argc)
		{
			cli_em_filter = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--season-cat") == 0 && i + 1 < argc)
		{
			cli_season_cat = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--chal-filter") == 0 && i + 1 < argc)
		{
			cli_chal_filter = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--select-slug") == 0 && i + 1 < argc)
		{
			cli_select_slug = argv[++i];
		}
		else if (strcmp(argv[i], "--workshop-subtab") == 0 && i + 1 < argc)
		{
			cli_workshop_subtab = atoi(argv[++i]);
			if (cli_workshop_subtab < 0) cli_workshop_subtab = 0;
			if (cli_workshop_subtab > 4) cli_workshop_subtab = 4;
		}
		else if (strcmp(argv[i], "--play-subtab") == 0 && i + 1 < argc)
		{
			cli_play_subtab = atoi(argv[++i]);
			if (cli_play_subtab < 0) cli_play_subtab = 0;
			if (cli_play_subtab > 2) cli_play_subtab = 2;
		}
		else if (strcmp(argv[i], "--preview-palette") == 0) cli_preview_palette = 1;
		else if (strcmp(argv[i], "--preview-invite") == 0) cli_preview_invite = 1;
		else if (strcmp(argv[i], "--preview-gamepad") == 0) cli_preview_gamepad = 1;
		else if (strcmp(argv[i], "--preview-drawer") == 0 && i + 1 < argc)
		{
			const char *dn = argv[++i];
			if (_stricmp(dn, "downloads") == 0) cli_drawer = 1;
			else if (_stricmp(dn, "settings") == 0) cli_drawer = 2;
		}
		else if (strcmp(argv[i], "--preview-onboarding") == 0) cli_onboarding = 1;
		else if (strcmp(argv[i], "--no-fireteam") == 0) cli_no_fireteam = 1;
		else if (strcmp(argv[i], "--post-update") == 0) cli_post_update = 1;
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
		if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO))
		{
			if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
				return 1;
		}

		app = (struct fs_app *)calloc(1, sizeof(*app));
		if (!app) { SDL_Quit(); return 1; }
		fs_setup_init(&app->setup);
		app->preview_guide = preview_g;
		app->preview_setup_progress = preview_sp;
		app->preview_overlay_ed = -1;
		app->overlay_ed_idx = -1;
		app->live_ui.overlay_ed_idx = -1;
		app->hub_panel = cli_panel;
		app->workshop_subtab = cli_workshop_subtab;
		app->play_subtab = cli_play_subtab;
		app->preview_palette = cli_preview_palette;
		app->preview_invite = cli_preview_invite;
		app->preview_gamepad = cli_preview_gamepad;
		app->gamepad_active = cli_preview_gamepad;
		app->active_drawer = cli_drawer;
		app->no_fireteam_flag = cli_no_fireteam;
		app->dump_headless = dump_path ? 1 : 0;
		app->blade_anim_t = 1.0f;
		app->drawer_anim_t = cli_drawer ? 1.0f : 0.0f;
		app->rail_anim_t = cli_no_fireteam ? 0.0f : 1.0f;
		app->last_cos_np = -1;
#ifdef _WIN32
		app->overlay_host_pid = (unsigned long)GetCurrentProcessId();
		{
			char ev_name[96];
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_OverlayToggle_%lu", app->overlay_host_pid);
			app->ev_overlay_toggle = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_OverlayGuide_%lu", app->overlay_host_pid);
			app->ev_overlay_guide = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberSuite_OverlayToggle_%lu", app->overlay_host_pid);
			app->ev_legacy_toggle = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberSuite_OverlayGuide_%lu", app->overlay_host_pid);
			app->ev_legacy_guide = CreateEventA(NULL, FALSE, FALSE, ev_name);
		}
#endif
		refresh_open_gamepads(app);
		if (preview_sp)
		{
			app->active_drawer = 2;
			app->drawer_anim_t = 1.0f;
			app->setup.preview_progress = 1;
		}
	}
	app->win_w = init_w;
	app->win_h = init_h;

	resolve_suite_root(app->suite_root, sizeof(app->suite_root));
	if (!dump_path)
	{
		char mig_msg[192] = "";
		if (cli_post_update)
			fs_post_update_cleanup(app->suite_root);
		fs_migrator_run_hub_root(app->suite_root, mig_msg, sizeof(mig_msg));
		sync_lite_dll_to_localappdata(app->suite_root);
	}
	snprintf(app->toml_path, sizeof(app->toml_path), "%s\\Suite\\FaberOnline.toml", app->suite_root);
	fs_config_set_defaults(&app->cfg);
	if (!fs_config_load(&app->cfg, app->toml_path))
	{
		char leg_toml[600];
		snprintf(leg_toml, sizeof(leg_toml), "%s\\Suite\\fabersuite.toml", app->suite_root);
		if (!fs_config_load(&app->cfg, leg_toml))
		{
			snprintf(leg_toml, sizeof(leg_toml), "%s\\fabersuite.toml", app->suite_root);
			fs_config_load(&app->cfg, leg_toml);
		}
		if (!dump_path)
			fs_config_save(&app->cfg, app->toml_path);
	}
	if (cli_no_fireteam) app->cfg.fireteam_rail_open = 0;
	if (!app->cfg.fireteam_rail_open) app->rail_anim_t = 0.0f;
#ifdef _WIN32
	{
		char sf_path[600];
		const char *sf_cfg = (app->cfg.shared_forge_dir[0]) ? app->cfg.shared_forge_dir : "Suite\\SharedForge";
		if ((sf_cfg[0] && sf_cfg[1] == ':') || sf_cfg[0] == '\\' || sf_cfg[0] == '/')
			snprintf(sf_path, sizeof(sf_path), "%s", sf_cfg);
		else
			snprintf(sf_path, sizeof(sf_path), "%s\\%s", app->suite_root, sf_cfg);
		_putenv_s("HALO_FORGE_SHARED_ROOT", sf_path);
	}
#endif
	fs_credits_init(&app->credits);
	fs_live_ui_init(&app->live_ui);

	if (cli_ov_theme && cli_ov_theme[0])
		snprintf(app->cfg.overlay_theme, sizeof(app->cfg.overlay_theme), "%s", cli_ov_theme);
	if (cli_open_social)
	{
		app->hub_panel = FS_PANEL_SPARTAN;
		if (cli_live_tab >= 0 && cli_live_tab < FS_LIVE_TAB_COUNT)
			app->live_ui.active_tab = cli_live_tab;
		if (cli_live_subtab >= 0 && cli_live_subtab < 3)
			app->live_ui.custom_subtab = cli_live_subtab;
		if (cli_np_pack >= 0)
			app->live_ui.np_pack_tab = cli_np_pack;
		if (cli_np_page >= 0)
			app->live_ui.np_page = cli_np_page;
		if (cli_em_filter >= 0 && cli_em_filter < 4)
			app->live_ui.emblem_filter = cli_em_filter;
		if (cli_season_cat >= 0 && cli_season_cat < 7)
			app->live_ui.season_cat_tab = cli_season_cat;
	}
	if (cli_show_all)
	{
		app->cfg.show_openforge = 1;
		app->cfg.show_spv3 = 1;
		app->cfg.show_stubbs = 1;
		app->cfg.show_mantlecs = 1;
		app->cfg.show_opence = 1;
		app->cfg.show_content_evolved = 1;
		app->cfg.show_chupathingy = 1;
		app->play_show_more = 1;
	}

	app->window = SDL_CreateWindow(
		"FaberOnline " FABERSUITE_VERSION_STRING,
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
	fs_cosmetics_set_api_url(&app->cosmetics, app->cfg.api_base_url, dump_path ? 0 : 1);
	fs_overlay_theme_init(&app->ov_themes, app->renderer, app->suite_root);
	fs_overlay_theme_rescan(&app->ov_themes, app->cfg.overlay_theme);
	fs_theme_studio_init(&app->theme_studio, &app->ov_themes);
	fs_custom_games_init(&app->custom_games, app->renderer, app->suite_root);
	fs_custom_games_load(&app->custom_games);
	fs_pack_workshop_init(&app->packs, app->suite_root, app->cfg.api_base_url);
	fs_theme_workshop_init(&app->theme_ws, app->suite_root, app->cfg.api_base_url, dump_path ? 1 : 0);
	fs_art_set_theme(&app->art, FS_THEME_HALO_CE);
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	fs_downloads_init(&app->downloads, app->suite_root, &app->cfg, app->rt);
	fs_fileshare_init(&app->fileshare, app->suite_root, app->cfg.api_base_url);
	fs_fileshare_scan_local(&app->fileshare, &app->cfg);
	fs_audio_init(&app->audio, dump_path ? 1 : 0);
	fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
	fs_discord_init(&app->discord, dump_path ? 0 : app->cfg.discord_rpc);
	fs_social_v4_init(&app->social_v4, app->cfg.api_base_url, dump_path ? 1 : 0);
	fs_loadouts_init(&app->loadouts, app->suite_root);
	fs_map_vault_init(&app->map_vault, app->suite_root);
	fs_map_vault_scan(&app->map_vault, app->suite_root, &app->cfg);
	if (dump_path && app->map_vault.count == 0)
		fs_map_vault_seed_preview(&app->map_vault);
	rebuild_visible_list(app);
	if (cli_select_slug && cli_select_slug[0])
	{
		int want_ed = fs_editions_find_by_slug(cli_select_slug);
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int n, ri;
		app->play_show_more = 1;
		n = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		for (ri = 0; ri < n; ri++)
		{
			if (rows[ri].kind == 0 && rows[ri].idx == want_ed)
			{
				app->selected_list_idx = ri;
				break;
			}
		}
	}
	if (!dump_path)
	{
		fs_faberlive_init(&app->live, app->suite_root, app->cfg.api_base_url);
		fs_pack_workshop_refresh_async(&app->packs, &app->live);
		app->live.cosmetics.visor_enabled = app->cfg.show_custom_visors;
		app->live.cosmetics.armor_fx_enabled = app->cfg.show_armor_fx;
		app->live.cosmetics.weapon_skins_enabled = app->cfg.show_weapon_skins;
		app->live.cosmetics.armor_skins_enabled = app->cfg.show_armor_skins;
		fs_downloads_check_installed_async(&app->downloads, app->rt, (_stricmp(app->cfg.mantlecs_channel, "beta") == 0));
		fs_onboarding_init(&app->onboarding, app->live.gamertag);
		if (fs_onboarding_should_auto_open(&app->cfg, app->rt))
		{
			app->onboarding.open = 1;
			run_onboarding_autodetect(app);
		}
		if (cli_post_update)
			show_toast(app, "Updated to FaberOnline v" FABERONLINE_VERSION_STRING "!");
		fs_discord_set_activity(&app->discord, "In FaberOnline Hub", k_hub_panels[app->hub_panel].title, 1, 4);
	}
	else
	{
		fs_faberlive_cosmetics_set_defaults(&app->live.cosmetics);
		snprintf(app->live.suite_root, sizeof(app->live.suite_root), "%s", app->suite_root);
		snprintf(app->live.player_id, sizeof(app->live.player_id), "0123456789ABCDEF");
		snprintf(app->live.friend_code, sizeof(app->live.friend_code), "FBR-CDEF");
		snprintf(app->live.gamertag, sizeof(app->live.gamertag), "Spartan-CDEF");
		snprintf(app->live.game_detail, sizeof(app->live.game_detail), "In FaberOnline Hub");
		snprintf(app->live.status_banner, sizeof(app->live.status_banner), "FaberLive preview (offline)");
		snprintf(app->live.ed25519_pubkey, sizeof(app->live.ed25519_pubkey), "ed25519:offline_preview");
		app->live.stats.mcc_tour = 1;
		app->live.stats.mcc_rank = 1;
		snprintf(app->live.stats.games[0].game_id, sizeof(app->live.stats.games[0].game_id), "faberce");
		snprintf(app->live.stats.games[1].game_id, sizeof(app->live.stats.games[1].game_id), "openforge");
		snprintf(app->live.stats.games[2].game_id, sizeof(app->live.stats.games[2].game_id), "spv3");
		snprintf(app->live.stats.games[3].game_id, sizeof(app->live.stats.games[3].game_id), "stubbs");
		fs_social_v4_seed_preview(&app->social_v4);
		fs_onboarding_init(&app->onboarding, app->live.gamertag);
		if (cli_onboarding)
		{
			app->onboarding.open = 1;
			run_onboarding_autodetect(app);
		}
	}
	if (cli_chal_filter >= 0 && cli_chal_filter <= 1)
		app->social_v4.chal_filter_mode = cli_chal_filter;
	if (app->preview_invite)
	{
		app->live.invite_count = 1;
		app->live.invites[0].id = 9001L;
		snprintf(app->live.invites[0].from_id, sizeof(app->live.invites[0].from_id), "CHIEF117");
		snprintf(app->live.invites[0].from_name, sizeof(app->live.invites[0].from_name), "MasterChief117");
		snprintf(app->live.invites[0].game_id, sizeof(app->live.invites[0].game_id), "faberce");
		snprintf(app->live.invites[0].map_mode, sizeof(app->live.invites[0].map_mode), "Blood Gulch - CTF (8/16)");
		snprintf(app->live.invites[0].join_address, sizeof(app->live.invites[0].join_address), "127.0.0.1:2302");
		app->live.invites[0].dismissed = 0;
	}
	if (app->preview_palette)
	{
		fs_palette_open(&app->palette);
		fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
	}
	if (preview_overlay_slug && preview_overlay_slug[0])
	{
		int ped = fs_editions_find_by_slug(preview_overlay_slug);
		const struct fs_edition_desc *ed = ped >= 0 ? fs_editions_get(ped) : NULL;
		if (ed)
		{
			int untracked = (ed->bridge_mode == FS_BRIDGE_NONE) ? 1 : 0;
			app->preview_overlay_ed = ped;
			app->overlay_mode = 1;
			app->overlay_visible = 1;
			app->overlay_ed_idx = ped;
			app->screen = FS_SCREEN_LIVE;
			app->live_ui.overlay_active = 1;
			app->live_ui.overlay_ed_idx = ped;
			app->live_ui.overlay_is_external = untracked;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ed->title);
			snprintf(app->live.game_detail, sizeof(app->live.game_detail), "%s", ed->title);
			snprintf(app->live.active_game, sizeof(app->live.active_game), "%s", ed->slug);
			app->live.is_external = untracked;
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
		fs_social_v4_shutdown(&app->social_v4);
		fs_fileshare_shutdown(&app->fileshare);
		fs_discord_shutdown(&app->discord);
		fs_audio_shutdown(&app->audio);
		fs_downloads_shutdown(&app->downloads);
		fs_theme_workshop_shutdown(&app->theme_ws);
		fs_pack_workshop_shutdown(&app->packs);
		fs_custom_games_shutdown(&app->custom_games);
		fs_overlay_theme_shutdown(&app->ov_themes);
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
			else if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
			{
				handle_gamepad_nav(app, (int)ev.gbutton.button);
			}
			else if (ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)
			{
				unsigned long gnow = fs_now_ms();
				if ((ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) &&
					(ev.gaxis.value > 18000 || ev.gaxis.value < -18000) &&
					(gnow - app->last_gp_axis_ms >= 180UL))
				{
					app->last_gp_axis_ms = gnow;
					if (ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX)
						handle_gamepad_nav(app, ev.gaxis.value < 0 ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
					else
						handle_gamepad_nav(app, ev.gaxis.value < 0 ? SDL_GAMEPAD_BUTTON_DPAD_UP : SDL_GAMEPAD_BUTTON_DPAD_DOWN);
				}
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
				if (!app->preview_gamepad) app->gamepad_active = 0;
			}
			else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				if (!app->preview_gamepad) app->gamepad_active = 0;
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
				else if (app->overlay_mode)
				{
					fs_live_ui_handle_wheel(&app->live_ui, &app->packs, (int)ev.wheel.y);
				}
				else if (app->active_drawer == 1)
				{
					fs_downloads_handle_wheel(&app->downloads, (int)ev.wheel.y);
				}
				else if (app->hub_panel == FS_PANEL_PLAY && !app->cg_modal_open && !app->onboarding.open)
				{
					struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
					int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
					app->selected_list_idx -= (int)ev.wheel.y;
					if (app->selected_list_idx < 0) app->selected_list_idx = 0;
					if (app->selected_list_idx >= tot) app->selected_list_idx = tot - 1;
				}
				else if (app->hub_panel == FS_PANEL_SPARTAN)
				{
					fs_live_ui_handle_wheel(&app->live_ui, &app->packs, (int)ev.wheel.y);
				}
				else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0)
				{
					fs_pack_workshop_handle_wheel(&app->packs, (int)ev.wheel.y);
				}
				else if (app->hub_panel == FS_PANEL_WORKSHOP && (app->workshop_subtab == 2 || app->workshop_subtab == 3))
				{
					fs_theme_workshop_handle_wheel(&app->theme_ws, (int)ev.wheel.y);
				}
			}
			else if (ev.type == SDL_EVENT_TEXT_INPUT)
			{
				if (app->palette.open)
				{
					fs_palette_handle_text(&app->palette, ev.text.text);
					fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
				}
				else if (app->onboarding.open)
					fs_onboarding_handle_text(&app->onboarding, ev.text.text);
				else if (app->cg_modal_open)
					cg_handle_text_input(app, ev.text.text);
				else if (!app->overlay_mode && (app->social_v4.chat_focused || app->social_v4.rail_chat_focused || app->social_v4.lfg_modal_open || app->social_v4.host_modal_open))
					fs_social_v4_handle_text_input(&app->social_v4, ev.text.text);
				else if (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN)
					fs_live_ui_handle_text_input(&app->live_ui, &app->packs, ev.text.text);
				else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0)
					fs_pack_workshop_handle_text(&app->packs, ev.text.text);
				else if (app->hub_panel == FS_PANEL_WORKSHOP && (app->workshop_subtab == 2 || app->workshop_subtab == 3))
					fs_theme_workshop_handle_text(&app->theme_ws, ev.text.text);
			}
			else if (ev.type == SDL_EVENT_KEY_DOWN)
			{
				SDL_Keycode k = ev.key.key;
				int live_txt = (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN) &&
					fs_live_ui_text_active(&app->live_ui, &app->packs);
				int pack_txt = (!app->overlay_mode && app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0) &&
					fs_pack_workshop_text_active(&app->packs);
				int tw_txt = (!app->overlay_mode && app->hub_panel == FS_PANEL_WORKSHOP && (app->workshop_subtab == 2 || app->workshop_subtab == 3)) &&
					fs_theme_workshop_text_active(&app->theme_ws);
				int onb_txt = (app->onboarding.open && (app->onboarding.input_focused || app->onboarding.auth_focus > 0));
				int v4_txt = (!app->overlay_mode && (app->social_v4.chat_focused || app->social_v4.rail_chat_focused ||
					app->social_v4.lfg_modal_open || app->social_v4.host_modal_open));
				int any_txt = (app->palette.open || app->cg_modal_open || live_txt || pack_txt || tw_txt || onb_txt || v4_txt);

				if (k == SDLK_K && (ev.key.mod & SDL_KMOD_CTRL) && !app->overlay_mode)
				{
					if (app->palette.open)
					{
						fs_palette_close(&app->palette);
						SDL_StopTextInput(app->window);
					}
					else
					{
						if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
						fs_palette_open(&app->palette);
						fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
						SDL_StartTextInput(app->window);
					}
				}
				else if (k == SDLK_ESCAPE)
				{
					if (app->palette.open) { fs_palette_close(&app->palette); SDL_StopTextInput(app->window); }
					else if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					else if (app->onboarding.open)
					{
						app->onboarding.open = 0;
						app->cfg.first_run_done = 1;
						fs_config_save(&app->cfg, app->toml_path);
					}
					else if (app->cg_modal_open) { app->cg_modal_open = 0; app->cg_focus = 0; SDL_StopTextInput(app->window); }
					else if (app->overlay_mode && app->overlay_visible) overlay_hide(app);
					else if (app->active_drawer != 0) toggle_drawer(app, 0);
					else if (app->screen != FS_SCREEN_MAIN) { app->screen = FS_SCREEN_MAIN; }
				}
				else if (k == SDLK_F1 && (ev.key.mod & SDL_KMOD_ALT) && !app->overlay_mode)
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					switch_hub_panel(app, (app->hub_panel == FS_PANEL_SPARTAN) ? FS_PANEL_PLAY : FS_PANEL_SPARTAN);
				}
				else if (k == SDLK_F1 && !(ev.key.mod & SDL_KMOD_ALT) && (!app->overlay_mode || app->overlay_visible))
				{
					if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
					else guide_open_or_sync(app, 1);
				}
				else if (k == SDLK_F2 && !app->overlay_mode && !any_txt)
				{
					app->cfg.fireteam_rail_open ^= 1;
					app->rail_anim_ms = fs_now_ms();
					fs_config_save(&app->cfg, app->toml_path);
					fs_audio_play(&app->audio, FS_SFX_BLADE);
				}
				else if (k == SDLK_M && !app->overlay_mode && !any_txt)
				{
					app->cfg.ui_sound_muted ^= 1;
					fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
					fs_config_save(&app->cfg, app->toml_path);
					if (!app->cfg.ui_sound_muted) fs_audio_play(&app->audio, FS_SFX_CLICK);
					show_toast(app, app->cfg.ui_sound_muted ? "UI Audio muted ([M] to unmute)." : "UI Audio enabled.");
				}
				else if (k == SDLK_TAB && !(ev.key.mod & SDL_KMOD_SHIFT))
				{
					if (app->onboarding.open)
						fs_onboarding_handle_tab(&app->onboarding);
					else if (app->cg_modal_open)
						app->cg_focus = (app->cg_focus % 4) + 1;
					else if (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN)
						fs_live_ui_handle_tab(&app->live_ui, &app->packs);
					else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0)
						fs_pack_workshop_handle_tab(&app->packs);
					else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 2)
						fs_theme_workshop_handle_tab(&app->theme_ws);
				}
				else if (k == SDLK_V && (ev.key.mod & SDL_KMOD_CTRL) && any_txt)
				{
					char *clip = SDL_GetClipboardText();
					if (clip)
					{
						if (app->palette.open)
						{
							fs_palette_handle_text(&app->palette, clip);
							fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
						}
						else if (onb_txt) fs_onboarding_handle_text(&app->onboarding, clip);
						else if (v4_txt) fs_social_v4_handle_text_input(&app->social_v4, clip);
						else if (app->cg_modal_open) cg_handle_text_input(app, clip);
						else if (pack_txt) fs_pack_workshop_handle_paste(&app->packs, clip);
						else if (tw_txt) fs_theme_workshop_handle_paste(&app->theme_ws, clip);
						else fs_live_ui_handle_paste(&app->live_ui, &app->packs, clip);
						SDL_free(clip);
					}
				}
				else if (k == SDLK_T && !any_txt && (app->overlay_mode || app->screen == FS_SCREEN_LIVE))
				{
					cycle_overlay_theme(app);
				}
				else if (k == SDLK_BACKSPACE && any_txt)
				{
					if (app->palette.open)
					{
						fs_palette_handle_backspace(&app->palette);
						fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
					}
					else if (onb_txt) fs_onboarding_handle_backspace(&app->onboarding);
					else if (v4_txt) fs_social_v4_handle_backspace(&app->social_v4);
					else if (app->cg_modal_open) cg_handle_backspace(app);
					else if (pack_txt) fs_pack_workshop_handle_backspace(&app->packs);
					else if (tw_txt) fs_theme_workshop_handle_backspace(&app->theme_ws);
					else fs_live_ui_handle_backspace(&app->live_ui, &app->packs);
				}
				else if (app->palette.open && (k == SDLK_UP || k == SDLK_DOWN))
				{
					fs_palette_move_sel(&app->palette, (k == SDLK_UP) ? -1 : 1);
				}
				else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
				{
					if (app->palette.open)
					{
						if (app->palette.selected_idx >= 0 && app->palette.selected_idx < app->palette.count)
							execute_palette_item(app, &app->palette.items[app->palette.selected_idx]);
						else
						{
							fs_palette_close(&app->palette);
							SDL_StopTextInput(app->window);
						}
					}
					else if (v4_txt)
						fs_social_v4_handle_return(&app->social_v4, &app->live);
					else if (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN)
						fs_live_ui_handle_return(&app->live_ui, &app->live);
					else if (!app->cg_modal_open && !app->onboarding.open && app->hub_panel == FS_PANEL_PLAY)
					{
						struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
						int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
						if (app->selected_list_idx >= 0 && app->selected_list_idx < tot)
						{
							if (rows[app->selected_list_idx].kind == 0)
								launch_edition_by_id(app, rows[app->selected_list_idx].idx);
							else if (rows[app->selected_list_idx].kind == 1)
								launch_custom_game(app, rows[app->selected_list_idx].idx);
						}
					}
				}
				else if (app->overlay_mode && !any_txt)
				{
					if (k == SDLK_LEFT || k == SDLK_Q)
					{
						if (app->live_ui.active_tab > 0) app->live_ui.active_tab--;
					}
					else if (k == SDLK_RIGHT || k == SDLK_E)
					{
						if (app->live_ui.active_tab + 1 < FS_LIVE_TAB_COUNT) app->live_ui.active_tab++;
					}
				}
				else if (!app->overlay_mode && !any_txt)
				{
					if (k >= SDLK_1 && k <= SDLK_5)
					{
						switch_hub_panel(app, (int)(k - SDLK_1));
					}
					else if (k == SDLK_Q)
					{
						if (app->hub_panel > 0) switch_hub_panel(app, app->hub_panel - 1);
					}
					else if (k == SDLK_E)
					{
						if (app->hub_panel + 1 < FS_HUB_PANEL_COUNT) switch_hub_panel(app, app->hub_panel + 1);
					}
					else if (app->hub_panel == FS_PANEL_PLAY && (k == SDLK_LEFT || k == SDLK_UP))
					{
						if (app->selected_list_idx > 0) app->selected_list_idx--;
					}
					else if (app->hub_panel == FS_PANEL_PLAY && (k == SDLK_RIGHT || k == SDLK_DOWN))
					{
						struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
						int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
						if (app->selected_list_idx + 1 < tot) app->selected_list_idx++;
					}
				}
			}
		}

		overlay_poll_hotkeys_and_events(app);
		{
			char job_toast[192] = "";
			int dl_need_refresh = 0;
			char dl_bar_txt[96] = "";
			int dl_badge = 0;
			if (fs_downloads_tick(&app->downloads, &app->cfg, app->rt, &dl_need_refresh, job_toast, sizeof(job_toast)))
			{
				if (dl_need_refresh)
				{
					fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
					rebuild_visible_list(app);
				}
				if (job_toast[0]) show_toast(app, job_toast);
			}
#ifdef _WIN32
			if (app->downloads.hub_restart_pending && app->downloads.hub_helper_exe[0] && app->downloads.hub_payload_dir[0])
			{
				STARTUPINFOA si;
				PROCESS_INFORMATION pi;
				char cmd[1800];
				memset(&si, 0, sizeof(si));
				si.cb = sizeof(si);
				memset(&pi, 0, sizeof(pi));
				snprintf(cmd, sizeof(cmd), "\"%s\" --apply-update %lu \"%s\" \"%s\"",
					app->downloads.hub_helper_exe,
					(unsigned long)GetCurrentProcessId(),
					app->downloads.hub_payload_dir,
					app->suite_root);
				app->downloads.hub_restart_pending = 0;
				if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, app->suite_root, &si, &pi))
				{
					CloseHandle(pi.hThread);
					CloseHandle(pi.hProcess);
					running = 0;
				}
				else
				{
					show_toast(app, "Failed launching staged Hub updater helper.");
				}
			}
#endif
			if (fs_setup_tick(&app->setup, app->suite_root, app->toml_path, &app->cfg, app->rt, job_toast, sizeof(job_toast)))
			{
				rebuild_visible_list(app);
				if (job_toast[0]) show_toast(app, job_toast);
			}
			if (fs_pack_workshop_tick(&app->packs, &app->live, job_toast, sizeof(job_toast)))
			{
				if (job_toast[0]) show_toast(app, job_toast);
			}
			if (fs_theme_workshop_tick(&app->theme_ws, &app->ov_themes, job_toast, sizeof(job_toast)))
			{
				if (job_toast[0]) show_toast(app, job_toast);
			}
			if (app->downloads.theme_installed_flag)
			{
				app->downloads.theme_installed_flag = 0;
				fs_overlay_theme_rescan(&app->ov_themes, app->cfg.overlay_theme);
				show_toast(app, "Overlay Theme installed & scanned!");
			}
			fs_fileshare_tick(&app->fileshare, job_toast, sizeof(job_toast));
			if (job_toast[0]) show_toast(app, job_toast);
			fs_downloads_active_summary(&app->downloads, app->rt, dl_bar_txt, sizeof(dl_bar_txt), &dl_badge);
			if (app->social_v4.deferred_join_pending && (app->packs.catalog_loaded || !app->packs.job_active))
			{
				struct fs_lobby_entry def_lb = app->social_v4.deferred_join_lobby;
				app->social_v4.deferred_join_pending = 0;
				v4_join_lobby_entry(app, &def_lb);
			}
			if (app->social_v4.pending_join_slug[0] && !app->social_v4.pending_launch_ready && !fs_downloads_has_pending_work(&app->downloads))
			{
				int pk, all_present = 1;
				shared_forge_packs_scan(1);
				for (pk = 0; pk < app->social_v4.pending_join_pack_count && pk < 8; pk++)
				{
					if (!v4_pack_is_installed_and_enabled(app->social_v4.pending_join_packs[pk], NULL))
					{
						all_present = 0;
						break;
					}
				}
				if (app->downloads.last_pack_failed || !all_present)
				{
					app->downloads.last_pack_failed = 0;
					app->social_v4.pending_join_slug[0] = '\0';
					app->social_v4.pending_join_token[0] = '\0';
					app->social_v4.pending_join_pack_count = 0;
					app->social_v4.pending_join_total = 0;
					show_toast(app, "Auto-join cancelled: required .ofpack download was cancelled or failed verification.");
				}
				else
				{
					int ed_i = fs_editions_find_by_slug(app->social_v4.pending_join_slug);
					char join_tok[240];
					snprintf(join_tok, sizeof(join_tok), "%s", app->social_v4.pending_join_token);
					app->social_v4.pending_join_slug[0] = '\0';
					app->social_v4.pending_join_token[0] = '\0';
					app->social_v4.pending_join_pack_count = 0;
					app->social_v4.pending_join_total = 0;
					app->social_v4.pending_launch_ready = 0;
					if (ed_i >= 0)
					{
						fs_audio_play(&app->audio, FS_SFX_LAUNCH);
						launch_edition_by_id_with_join(app, ed_i, join_tok);
					}
				}
			}
			{
				int launch_nonce = 0, preq_cnt = 0;
				char ped_slug[24] = "", pjoin_tok[240] = "";
				char preq_packs[8][48];
				memset(preq_packs, 0, sizeof(preq_packs));
#ifdef _WIN32
				if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
				launch_nonce = app->social_v4.party_launch_nonce;
				if (launch_nonce > 0 && launch_nonce != app->social_v4.last_seen_launch_nonce)
				{
					snprintf(ped_slug, sizeof(ped_slug), "%s", app->social_v4.party_target_edition);
					snprintf(pjoin_tok, sizeof(pjoin_tok), "%s", app->social_v4.party_join_token);
					preq_cnt = app->social_v4.party_required_pack_count;
					if (preq_cnt > 0)
						memcpy(preq_packs, app->social_v4.party_required_packs, sizeof(preq_packs));
				}
#ifdef _WIN32
				if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
				if (launch_nonce > 0 && launch_nonce != app->social_v4.last_seen_launch_nonce)
				{
					app->social_v4.last_seen_launch_nonce = launch_nonce;
					if (!app->overlay_mode && !app->session.active)
					{
						if (preq_cnt > 0)
						{
							struct fs_lobby_entry syn;
							memset(&syn, 0, sizeof(syn));
							snprintf(syn.edition, sizeof(syn.edition), "%s", ped_slug[0] ? ped_slug : "faberce");
							snprintf(syn.connect_token, sizeof(syn.connect_token), "%s", pjoin_tok);
							syn.required_pack_count = preq_cnt;
							memcpy(syn.required_packs, preq_packs, sizeof(syn.required_packs));
							fs_audio_play(&app->audio, FS_SFX_LAUNCH);
							v4_join_lobby_entry(app, &syn);
						}
						else
						{
							int ped_i = fs_editions_find_by_slug(ped_slug);
							if (ped_i >= 0)
							{
								fs_audio_play(&app->audio, FS_SFX_LAUNCH);
								launch_edition_by_id_with_join(app, ped_i, pjoin_tok);
							}
						}
					}
				}
			}
		}
		fs_faberlive_tick(&app->live);
		fs_social_v4_tick(&app->social_v4, &app->live);
		if (!dump_path)
		{
			int remote_cos = 0;
#ifdef _WIN32
			if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
			if (app->live.cosmetics.remote_updated)
			{
				app->live.cosmetics.remote_updated = 0;
				remote_cos = 1;
			}
#ifdef _WIN32
			if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
			if (!app->last_cos_signed_in || app->last_cos_np != app->live.cosmetics.nameplate || remote_cos)
			{
				app->last_cos_signed_in = 1;
				app->last_cos_np = app->live.cosmetics.nameplate;
				fs_cosmetics_ensure_emblem_atlases(&app->cosmetics, app->cfg.api_base_url, 1);
				fs_cosmetics_request_remote_np(&app->cosmetics, app->cfg.api_base_url, app->live.cosmetics.nameplate, 1);
				if (remote_cos)
					show_toast(app, "Cosmetics synced from halostats.cc");
			}
		}
		else
		{
			app->last_cos_signed_in = 0;
		}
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
	if (app->ev_legacy_toggle) CloseHandle(app->ev_legacy_toggle);
	if (app->ev_legacy_guide) CloseHandle(app->ev_legacy_guide);
#endif
	fs_social_v4_shutdown(&app->social_v4);
	fs_fileshare_shutdown(&app->fileshare);
	fs_discord_shutdown(&app->discord);
	fs_audio_shutdown(&app->audio);
	fs_downloads_shutdown(&app->downloads);
	fs_theme_workshop_shutdown(&app->theme_ws);
	fs_pack_workshop_shutdown(&app->packs);
	fs_custom_games_shutdown(&app->custom_games);
	fs_overlay_theme_shutdown(&app->ov_themes);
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
