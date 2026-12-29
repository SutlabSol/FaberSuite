#include "fs_platform.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

int fs_plat_get_local_appdata(char *out, size_t cap)
{
	if (!out || cap == 0)
		return 0;
	out[0] = '\0';
#ifdef _WIN32
	{
		DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", out, (DWORD)cap);
		return (n > 0 && n < (DWORD)cap && out[0] != '\0') ? 1 : 0;
	}
#else
	return 0;
#endif
}

int fs_plat_ensure_dir_recursive(const char *path)
{
	char buf[768];
	size_t i, len;
	if (!path || !path[0])
		return 0;
	len = strlen(path);
	if (len >= sizeof(buf))
		return 0;
	memcpy(buf, path, len + 1);
#ifdef _WIN32
	for (i = 0; i < len; i++)
	{
		if (buf[i] == '/')
			buf[i] = '\\';
	}
	for (i = 3; i < len; i++)
	{
		if (buf[i] == '\\')
		{
			buf[i] = '\0';
			CreateDirectoryA(buf, NULL);
			buf[i] = '\\';
		}
	}
	CreateDirectoryA(buf, NULL);
	return fs_plat_dir_exists(buf);
#else
	(void)i;
	return 0;
#endif
}

int fs_plat_file_exists(const char *path)
{
	if (!path || !path[0])
		return 0;
#ifdef _WIN32
	{
		DWORD attr = GetFileAttributesA(path);
		return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
	}
#else
	return 0;
#endif
}

int fs_plat_dir_exists(const char *path)
{
	if (!path || !path[0])
		return 0;
#ifdef _WIN32
	{
		DWORD attr = GetFileAttributesA(path);
		return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
	}
#else
	return 0;
#endif
}

int fs_plat_get_primary_work_area(struct fs_screen_rect *out)
{
	if (!out)
		return 0;
#ifdef _WIN32
	{
		RECT rc;
		if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &rc, 0))
		{
			out->x = rc.left;
			out->y = rc.top;
			out->w = rc.right - rc.left;
			out->h = rc.bottom - rc.top;
			return (out->w > 0 && out->h > 0) ? 1 : 0;
		}
		out->x = 0;
		out->y = 0;
		out->w = GetSystemMetrics(SM_CXSCREEN);
		out->h = GetSystemMetrics(SM_CYSCREEN);
		return (out->w > 0 && out->h > 0) ? 1 : 0;
	}
#else
	out->x = 0;
	out->y = 0;
	out->w = 1280;
	out->h = 720;
	return 1;
#endif
}

int fs_plat_get_window_client_rect_screen(void *native_hwnd, struct fs_screen_rect *out)
{
	if (!out)
		return 0;
#ifdef _WIN32
	{
		HWND hwnd = (HWND)native_hwnd;
		RECT cr;
		POINT tl, br;
		if (!hwnd || !IsWindow(hwnd) || IsIconic(hwnd))
			return 0;
		if (!GetClientRect(hwnd, &cr))
			return 0;
		tl.x = cr.left;
		tl.y = cr.top;
		br.x = cr.right;
		br.y = cr.bottom;
		if (!ClientToScreen(hwnd, &tl) || !ClientToScreen(hwnd, &br))
			return 0;
		out->x = tl.x;
		out->y = tl.y;
		out->w = br.x - tl.x;
		out->h = br.y - tl.y;
		return (out->w >= 320 && out->h >= 240) ? 1 : 0;
	}
#else
	(void)native_hwnd;
	return 0;
#endif
}

int fs_plat_get_drawer_rect_for_game(void *game_hwnd, int *out_x, int *out_y, int *out_w, int *out_h)
{
	struct fs_screen_rect rc;
	int dw;
	if (!fs_plat_get_window_client_rect_screen(game_hwnd, &rc))
	{
		if (!fs_plat_get_primary_work_area(&rc))
			return 0;
	}
	dw = (int)((float)rc.w * 0.34f);
	if (dw < 380) dw = 380;
	if (dw > 560) dw = 560;
	if (dw > rc.w) dw = rc.w;
	if (out_x) *out_x = rc.x;
	if (out_y) *out_y = rc.y;
	if (out_w) *out_w = dw;
	if (out_h) *out_h = rc.h;
	return 1;
}

int fs_plat_position_overlay_drawer(void *overlay_hwnd, int x, int y, int w, int h, int focus)
{
#ifdef _WIN32
	HWND hwnd = (HWND)overlay_hwnd;
	UINT flags = SWP_SHOWWINDOW | SWP_NOOWNERZORDER;
	if (!hwnd || !IsWindow(hwnd))
		return 0;
	if (!focus)
		flags |= SWP_NOACTIVATE;
	SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, flags);
	if (focus)
	{
		ShowWindow(hwnd, SW_SHOW);
		SetForegroundWindow(hwnd);
		SetFocus(hwnd);
	}
	return 1;
#else
	(void)overlay_hwnd;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)focus;
	return 0;
#endif
}

void fs_plat_copy_to_clipboard(const char *utf8)
{
#ifdef _WIN32
	size_t len;
	HGLOBAL mem;
	char *dst;
	if (!utf8)
		return;
	if (!OpenClipboard(NULL))
		return;
	EmptyClipboard();
	len = strlen(utf8) + 1;
	mem = GlobalAlloc(GMEM_MOVEABLE, len);
	if (mem)
	{
		dst = (char *)GlobalLock(mem);
		if (dst)
		{
			memcpy(dst, utf8, len);
			GlobalUnlock(mem);
			SetClipboardData(CF_TEXT, mem);
		}
		else
		{
			GlobalFree(mem);
		}
	}
	CloseClipboard();
#else
	(void)utf8;
#endif
}

int fs_plat_open_url(const char *url)
{
#ifdef _WIN32
	if (!url || !url[0])
		return 0;
	return ((INT_PTR)ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL) > 32) ? 1 : 0;
#else
	(void)url;
	return 0;
#endif
}
