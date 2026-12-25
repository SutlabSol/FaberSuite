#include "fs_app_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <shellapi.h>
#endif

void sync_lite_dll_to_localappdata(const char *suite_root)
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
	/* Always record this FaberOnline.exe path so standalone FaberCE/OpenForge can spawn our curved overlay */
	{
		char exe_path[640] = "", hub_txt[640];
		DWORD elen = GetModuleFileNameA(NULL, exe_path, (DWORD)sizeof(exe_path));
		if (elen > 0 && elen < sizeof(exe_path))
		{
			FILE *hf;
			snprintf(hub_txt, sizeof(hub_txt), "%s\\hub_exe_path.txt", dst_dir);
			hf = fopen(hub_txt, "w");
			if (hf) { fprintf(hf, "%s\n", exe_path); fclose(hf); }
		}
	}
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
		if (existing_ver[0] && strcmp(existing_ver, FABERONLINE_VERSION_STRING) == 0 &&
			GetFileAttributesExA(dst_path, GetFileExInfoStandard, &dst_attr) &&
			src_attr.nFileSizeHigh == dst_attr.nFileSizeHigh &&
			src_attr.nFileSizeLow == dst_attr.nFileSizeLow &&
			CompareFileTime(&src_attr.ftLastWriteTime, &dst_attr.ftLastWriteTime) <= 0)
		{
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

void fs_post_update_cleanup(const char *suite_root)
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

#ifdef _WIN32
HWND fs_get_app_hwnd(SDL_Window *win)
{
	if (!win)
		return NULL;
	return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

void fs_force_foreground_hwnd(HWND target)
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

void overlay_hide(struct fs_app *app);

#ifdef _WIN32
static LRESULT CALLBACK ov_dim_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	struct fs_app *app = (struct fs_app *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
	if (msg == WM_ERASEBKGND)
	{
		RECT cr;
		HBRUSH br = CreateSolidBrush(RGB(4, 14, 34));
		GetClientRect(hwnd, &cr);
		FillRect((HDC)wp, &cr, br);
		DeleteObject(br);
		return 1;
	}
	if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN)
	{
		if (app && app->overlay_mode && app->overlay_visible)
			overlay_hide(app);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wp, lp);
}

static void overlay_ensure_dim_hwnd(struct fs_app *app)
{
	WNDCLASSEXA wc;
	HINSTANCE hinst = GetModuleHandleA(NULL);
	if (!app || app->ov_dim_hwnd) return;
	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = ov_dim_wnd_proc;
	wc.hInstance = hinst;
	wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
	wc.lpszClassName = "FaberOnlineOvDim";
	RegisterClassExA(&wc);
	app->ov_dim_hwnd = CreateWindowExA(
		WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
		"FaberOnlineOvDim", "",
		WS_POPUP, 0, 0, 640, 480, NULL, NULL, hinst, NULL);
	if (app->ov_dim_hwnd)
	{
		SetWindowLongPtrA(app->ov_dim_hwnd, GWLP_USERDATA, (LONG_PTR)app);
		SetLayeredWindowAttributes(app->ov_dim_hwnd, 0, 126, LWA_ALPHA);
	}
}

void overlay_update_curved_rgn(struct fs_app *app)
{
	HWND hwnd = fs_get_app_hwnd(app->window);
	float mw = (float)(app->ov_mon_w > 0 ? app->ov_mon_w : app->win_w);
	float mh = (float)(app->ov_mon_h > 0 ? app->ov_mon_h : app->win_h);
	float s, gw, seam_x, right_x, bump_cy, bump_r, bow;
	int win_w, i;
	enum { SEGS = 40 };
	POINT pts[SEGS + 3];
	HRGN rgn;

	if (!hwnd || !app->overlay_mode || !app->overlay_visible || app->dump_headless) return;
	fs_live_ui_compute_guide_geom(mw, mh, app->live_ui.guide_sub_open,
		&s, &gw, &seam_x, &right_x, &bump_cy, &bump_r, &bow);
	app->ov_last_sub_open = app->live_ui.guide_sub_open;

	if (app->live_ui.guide_sub_open)
	{
		win_w = (int)ceilf(right_x + 26.0f * s);
		if (win_w > (int)mw) win_w = (int)mw;
		for (i = 0; i <= SEGS; i++)
		{
			float t = (float)i / (float)SEGS;
			float y = mh * t;
			float ex;
			if (y < 56.0f * s || y > mh - 56.0f * s)
				ex = fs_art_guide_spine_x(gw - 34.0f * s * 0.65f, y, mh, bow, bump_cy, bump_r);
			else
			{
				float st = (y - 56.0f * s) / (mh - 112.0f * s);
				float taper = 0.0f;
				if (st < 0.06f) taper = (1.0f - (st / 0.06f) * (st / 0.06f) * (3.0f - 2.0f * (st / 0.06f))) * 14.0f * s;
				else if (st > 0.94f) { float u = (1.0f - st) / 0.06f; taper = (1.0f - u * u * (3.0f - 2.0f * u)) * 14.0f * s; }
				ex = right_x + sinf(3.14159265f * st) * (20.0f * s) - taper;
			}
			pts[i].x = (LONG)floorf(ex + 2.0f);
			pts[i].y = (LONG)floorf(y);
		}
	}
	else
	{
		win_w = (int)ceilf(gw + bump_r + 12.0f * s);
		if (win_w > (int)mw) win_w = (int)mw;
		for (i = 0; i <= SEGS; i++)
		{
			float y = mh * ((float)i / (float)SEGS);
			float ex = fs_art_guide_spine_x(gw - 34.0f * s * 0.65f, y, mh, bow, bump_cy, bump_r);
			pts[i].x = (LONG)floorf(ex + 2.0f);
			pts[i].y = (LONG)floorf(y);
		}
	}
	pts[SEGS + 1].x = 0; pts[SEGS + 1].y = (LONG)mh;
	pts[SEGS + 2].x = 0; pts[SEGS + 2].y = 0;

	SDL_SetWindowPosition(app->window, app->ov_mon_x, app->ov_mon_y);
	SDL_SetWindowSize(app->window, win_w, (int)mh);
	rgn = CreatePolygonRgn(pts, SEGS + 3, WINDING);
	if (rgn)
		SetWindowRgn(hwnd, rgn, TRUE);
	SetWindowPos(hwnd, HWND_TOPMOST, app->ov_mon_x, app->ov_mon_y, win_w, (int)mh, SWP_NOACTIVATE | SWP_FRAMECHANGED);
	if (app->ov_dim_hwnd)
		SetWindowPos(app->ov_dim_hwnd, hwnd, app->ov_mon_x, app->ov_mon_y, (int)mw, (int)mh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
	{
		int pw = 0, ph = 0;
		if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
		{
			app->win_w = pw;
			app->win_h = ph;
		}
	}
}

void overlay_expand_for_webview(struct fs_app *app)
{
	HWND hwnd;
	int mw, mh, pw = 0, ph = 0;
	if (!app || !app->overlay_mode || !app->overlay_visible || app->dump_headless)
		return;
	hwnd = fs_get_app_hwnd(app->window);
	if (!hwnd)
		return;
	mw = app->ov_mon_w > 0 ? app->ov_mon_w : app->win_w;
	mh = app->ov_mon_h > 0 ? app->ov_mon_h : app->win_h;
	SetWindowRgn(hwnd, NULL, TRUE);
	SDL_SetWindowPosition(app->window, app->ov_mon_x, app->ov_mon_y);
	SDL_SetWindowSize(app->window, mw, mh);
	SetWindowPos(hwnd, HWND_TOPMOST, app->ov_mon_x, app->ov_mon_y, mw, mh, SWP_NOACTIVATE | SWP_FRAMECHANGED);
	if (app->ov_dim_hwnd)
		SetWindowPos(app->ov_dim_hwnd, hwnd, app->ov_mon_x, app->ov_mon_y, mw, mh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
	if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
	{
		app->win_w = pw;
		app->win_h = ph;
	}
}
#endif

void overlay_apply_window_style(struct fs_app *app, int enable_overlay)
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
		app->ov_mon_x = mx;
		app->ov_mon_y = my;
		app->ov_mon_w = mw;
		app->ov_mon_h = mh;
		overlay_ensure_dim_hwnd(app);
		SDL_SetWindowBordered(app->window, false);
		SDL_SetWindowAlwaysOnTop(app->window, true);
		if (hwnd)
		{
			LONG_PTR ex = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
			SetWindowLongPtrA(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED | WS_EX_TOPMOST);
			SetLayeredWindowAttributes(hwnd, 0, 244, LWA_ALPHA);
		}
		overlay_update_curved_rgn(app);
	}
	else
	{
		if (app->ov_dim_hwnd)
			ShowWindow(app->ov_dim_hwnd, SW_HIDE);
		if (hwnd)
		{
			LONG_PTR ex = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
			SetWindowRgn(hwnd, NULL, TRUE);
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

void overlay_show(struct fs_app *app, int open_guide)
{
#ifdef _WIN32
	DWORD now = GetTickCount();
	if (now - app->last_overlay_toggle_ms < 260UL)
		return;
	app->last_overlay_toggle_ms = now;
#endif
	app->overlay_visible = 1;
	app->screen = FS_SCREEN_LIVE;
	app->live_ui.quick_chat_focus = 0;
	if (app->cfg.overlay_theme[0])
		fs_overlay_theme_select_by_folder(&app->ov_themes, app->cfg.overlay_theme);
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
		fs_guide_open_or_sync(app, 1);
}

static void overlay_hide(struct fs_app *app)
{
#ifdef _WIN32
	DWORD now = GetTickCount();
	if (app->overlay_visible && (now - app->last_overlay_toggle_ms) < 260UL)
		return;
	app->last_overlay_toggle_ms = now;
#endif
	if (fs_faberlive_guide_is_open())
		fs_faberlive_guide_close(&app->live);
	SDL_StopTextInput(app->window);
	app->overlay_visible = 0;
#ifdef _WIN32
	if (app->ov_dim_hwnd)
		ShowWindow(app->ov_dim_hwnd, SW_HIDE);
#endif
	SDL_HideWindow(app->window);
#ifdef _WIN32
	fs_force_foreground_hwnd((HWND)fs_session_get_game_hwnd(&app->session));
#endif
}

static unsigned long fs_now_ms(void);

void overlay_exit_to_hub(struct fs_app *app, int exited_ok, const char *err)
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
	app->live_ui.guide_sub_open = 0;
	app->live_ui.quick_chat_focus = 0;
	app->screen = FS_SCREEN_MAIN;
	if (app->cfg.hub_theme[0])
		fs_overlay_theme_select_by_folder(&app->ov_themes, app->cfg.hub_theme);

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
	fs_rebuild_visible_list(app);

	if (!exited_ok && err && err[0])
		fs_show_toast(app, err);
	else if (app->live.account_signed_in && sync_scope >= 0 && has_bridge)
		fs_show_toast(app, "Returned cleanly to FaberOnline Hub - syncing saves to HaloStats.cc...");
	else
		fs_show_toast(app, "Returned cleanly to FaberOnline Hub.");
}

void overlay_poll_hotkeys_and_events(struct fs_app *app)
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
			app->live.suppress_auto_heartbeat = (cur_ed == FS_ED_FABERCE || cur_ed == FS_ED_OPENFORGE || cur_ed == FS_ED_SPV3) ? 1 : 0;
			app->live_ui.overlay_ed_idx = cur_ed;
			app->live_ui.overlay_is_external = untracked;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ced->title);
			fs_faberlive_set_presence(&app->live, ced->slug, ced->title, untracked);
		}
	}
	if (exited || !ok_poll)
	{
		if (app->attach_only_mode)
		{
			overlay_hide(app);
			app->attach_quit_requested = 1;
			return;
		}
		overlay_exit_to_hub(app, err[0] == '\0' ? 1 : 0, err);
		return;
	}

#ifdef _WIN32
	if (app->ev_overlay_toggle && WaitForSingleObject(app->ev_overlay_toggle, 0) == WAIT_OBJECT_0)
		toggle_req = 1;
	if (app->ev_legacy_toggle && WaitForSingleObject(app->ev_legacy_toggle, 0) == WAIT_OBJECT_0)
		toggle_req = 1;
	if (app->ev_attach_toggle && WaitForSingleObject(app->ev_attach_toggle, 0) == WAIT_OBJECT_0)
		toggle_req = 1;
	if (app->ev_overlay_guide && WaitForSingleObject(app->ev_overlay_guide, 0) == WAIT_OBJECT_0)
		guide_req = 1;
	if (app->ev_legacy_guide && WaitForSingleObject(app->ev_legacy_guide, 0) == WAIT_OBJECT_0)
		guide_req = 1;
	if (app->ev_attach_guide && WaitForSingleObject(app->ev_attach_guide, 0) == WAIT_OBJECT_0)
		guide_req = 1;
	{
		HWND fg = GetForegroundWindow();
		HWND ghwnd = (HWND)fs_session_get_game_hwnd(&app->session);
		DWORD fg_pid = 0;
		int alt_f1, stab;
		int child_owns_overlay = 0;
		if (fg) GetWindowThreadProcessId(fg, &fg_pid);
		fg_ok = (fg && (fs_session_matches_pid(&app->session, (unsigned long)fg_pid) ||
			(ghwnd && fg == ghwnd) || fg_pid == app->overlay_host_pid)) ? 1 : 0;
		{
			const struct fs_edition_desc *oed = fs_editions_get(app->overlay_ed_idx);
			if (oed && oed->bridge_mode == FS_BRIDGE_FABERONLINE)
				child_owns_overlay = 1;
		}

		alt_f1 = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) && ((GetAsyncKeyState(VK_F1) & 0x8000) != 0);
		stab = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) && ((GetAsyncKeyState(VK_TAB) & 0x8000) != 0);
		if (fg_ok && alt_f1 && !app->prev_global_alt_f1)
			toggle_req = 1;
		if (fg_ok && stab && !app->prev_global_shift_tab && (!child_owns_overlay || app->overlay_visible))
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

	if (guide_req || toggle_req)
	{
		if (app->overlay_visible)
			overlay_hide(app);
		else
			overlay_show(app, 0);
	}
}
