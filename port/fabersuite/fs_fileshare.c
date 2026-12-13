#include "fs_fileshare.h"
#include "fs_social_v4.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

static int fs_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int fs_px(float pt, float s)
{
	int v = (int)floorf(pt * s + 0.5f);
	return v < 8 ? 8 : v;
}

static size_t fs_b64_encode(const unsigned char *in, size_t len, char *out, size_t cap)
{
	static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t i = 0, o = 0;
	while (i < len && o + 5 < cap)
	{
		size_t left = len - i;
		unsigned int v = ((unsigned int)in[i] << 16) |
			((left > 1 ? (unsigned int)in[i + 1] : 0) << 8) |
			(left > 2 ? (unsigned int)in[i + 2] : 0);
		out[o++] = tbl[(v >> 18) & 0x3F];
		out[o++] = tbl[(v >> 12) & 0x3F];
		out[o++] = (left > 1) ? tbl[(v >> 6) & 0x3F] : '=';
		out[o++] = (left > 2) ? tbl[v & 0x3F] : '=';
		i += 3;
	}
	out[o] = '\0';
	return o;
}

static void fs_json_esc(const char *src, char *dst, size_t cap)
{
	size_t o = 0;
	if (!dst || cap == 0) return;
	if (!src) { dst[0] = '\0'; return; }
	while (*src && o + 2 < cap)
	{
		unsigned char c = (unsigned char)*src++;
		if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; }
		else if (c == '\n' || c == '\r' || c == '\t') dst[o++] = ' ';
		else if (c >= 32) dst[o++] = (char)c;
	}
	dst[o] = '\0';
}

static int fs_capture_cmp_desc(const void *a, const void *b)
{
	const struct fs_local_capture *ca = (const struct fs_local_capture *)a;
	const struct fs_local_capture *cb = (const struct fs_local_capture *)b;
	if (cb->mtime > ca->mtime) return 1;
	if (cb->mtime < ca->mtime) return -1;
	return strcmp(cb->filename, ca->filename);
}

static int fs_is_png_or_jpeg(const unsigned char *buf, size_t n)
{
	static const unsigned char k_png[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	if (!buf || n < 8) return 0;
	if (memcmp(buf, k_png, 8) == 0) return 1;
	if (buf[0] == 0xFF && buf[1] == 0xD8 && buf[2] == 0xFF) return 1;
	return 0;
}

void fs_fileshare_init(struct fs_fileshare_state *fs, const char *suite_root, const char *api_base_url)
{
	if (!fs) return;
	memset(fs, 0, sizeof(*fs));
	snprintf(fs->suite_root, sizeof(fs->suite_root), "%s", suite_root ? suite_root : "");
	snprintf(fs->api_base_url, sizeof(fs->api_base_url), "%s",
		(api_base_url && api_base_url[0]) ? api_base_url : "https://halostats.cc");
	snprintf(fs->upload_title, sizeof(fs->upload_title), "F10 Highlight");
#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)calloc(1, sizeof(CRITICAL_SECTION));
		if (cs) { InitializeCriticalSection(cs); fs->lock = cs; }
	}
#endif
}

void fs_fileshare_shutdown(struct fs_fileshare_state *fs)
{
	int i;
	if (!fs) return;
#ifdef _WIN32
	InterlockedExchange(&fs->stop_flag, 1);
	if (fs->upload_thread)
	{
		WaitForSingleObject((HANDLE)fs->upload_thread, 4000);
		CloseHandle((HANDLE)fs->upload_thread);
		fs->upload_thread = NULL;
	}
#endif
	for (i = 0; i < fs->local_count; i++)
	{
		if (fs->locals[i].tex) { SDL_DestroyTexture(fs->locals[i].tex); fs->locals[i].tex = NULL; }
	}
	for (i = 0; i < fs->remote_count; i++)
	{
		if (fs->remotes[i].tex) { SDL_DestroyTexture(fs->remotes[i].tex); fs->remotes[i].tex = NULL; }
	}
#ifdef _WIN32
	if (fs->lock) { DeleteCriticalSection((CRITICAL_SECTION *)fs->lock); free(fs->lock); fs->lock = NULL; }
#endif
}

static void fs_scan_dir_shots(struct fs_fileshare_state *fs, const char *dir_path)
{
#ifdef _WIN32
	char pat[640];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	struct fs_local_capture *tmp;
	int count = 0, cap = 256, nkeep;

	if (!dir_path || !dir_path[0]) return;
	snprintf(pat, sizeof(pat), "%s\\*.*", dir_path);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	tmp = (struct fs_local_capture *)calloc((size_t)cap, sizeof(*tmp));
	if (!tmp) { FindClose(h); return; }

	do
	{
		const char *ext;
		struct fs_local_capture *lc;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		if (count >= cap) break;
		ext = strrchr(fd.cFileName, '.');
		if (!ext) continue;
		if (_stricmp(ext, ".png") != 0 && _stricmp(ext, ".jpg") != 0 &&
			_stricmp(ext, ".jpeg") != 0 && _stricmp(ext, ".bmp") != 0)
			continue;
		lc = &tmp[count++];
		snprintf(lc->path, sizeof(lc->path), "%s\\%s", dir_path, fd.cFileName);
		snprintf(lc->filename, sizeof(lc->filename), "%s", fd.cFileName);
		lc->mtime = ((unsigned long long)fd.ftLastWriteTime.dwHighDateTime << 32) |
			(unsigned long long)fd.ftLastWriteTime.dwLowDateTime;
	} while (FindNextFileA(h, &fd));
	FindClose(h);

	if (count > 1)
		qsort(tmp, (size_t)count, sizeof(tmp[0]), fs_capture_cmp_desc);

	nkeep = count;
	if (nkeep > FS_FILESHARE_LOCAL_MAX - fs->local_count)
		nkeep = FS_FILESHARE_LOCAL_MAX - fs->local_count;
	if (nkeep > 0)
	{
		memcpy(&fs->locals[fs->local_count], tmp, (size_t)nkeep * sizeof(tmp[0]));
		fs->local_count += nkeep;
	}
	free(tmp);
#else
	(void)fs; (void)dir_path;
#endif
}

void fs_fileshare_scan_local(struct fs_fileshare_state *fs, const struct fs_config *cfg)
{
	int i;
	char shot_dir[600];
	const char *maps_dir;
	if (!fs) return;
	for (i = 0; i < fs->local_count; i++)
	{
		if (fs->locals[i].tex) { SDL_DestroyTexture(fs->locals[i].tex); fs->locals[i].tex = NULL; }
	}
	fs->local_count = 0;

	if (cfg && cfg->maps_dir[0])
		snprintf(fs->last_maps_dir, sizeof(fs->last_maps_dir), "%s", cfg->maps_dir);

	maps_dir = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : fs->last_maps_dir;
	if (maps_dir && maps_dir[0])
	{
		snprintf(shot_dir, sizeof(shot_dir), "%s\\screenshots", maps_dir);
		fs_scan_dir_shots(fs, shot_dir);
	}
	if (fs->local_count == 0 && fs->suite_root[0])
	{
		snprintf(shot_dir, sizeof(shot_dir), "%s\\GAME MAPS\\screenshots", fs->suite_root);
		fs_scan_dir_shots(fs, shot_dir);
	}
	if (fs->selected_local >= fs->local_count) fs->selected_local = 0;
}

void fs_fileshare_tick(struct fs_fileshare_state *fs, char *out_toast, size_t toast_sz)
{
	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!fs) return;
#ifdef _WIN32
	if (fs->upload_thread && !InterlockedCompareExchange(&fs->busy, 0, 0))
	{
		if (WaitForSingleObject((HANDLE)fs->upload_thread, 0) == WAIT_OBJECT_0)
		{
			CloseHandle((HANDLE)fs->upload_thread);
			fs->upload_thread = NULL;
		}
	}
	if (fs->lock) EnterCriticalSection((CRITICAL_SECTION *)fs->lock);
	if (fs->pending_toast[0])
	{
		if (out_toast && toast_sz > 0)
			snprintf(out_toast, toast_sz, "%s", fs->pending_toast);
		fs->pending_toast[0] = '\0';
	}
	if (fs->lock) LeaveCriticalSection((CRITICAL_SECTION *)fs->lock);
#endif
}

SDL_Texture *fs_fileshare_get_local_tex(struct fs_fileshare_state *fs, struct fs_art_ctx *art, int idx)
{
	struct fs_local_capture *lc;
	int w = 0, h = 0;
	unsigned char *rgba;
	SDL_Texture *tex;
	if (!fs || !art || !art->renderer || idx < 0 || idx >= fs->local_count) return NULL;
	lc = &fs->locals[idx];
	if (lc->loaded) return lc->tex;
	lc->loaded = 1;
	rgba = fs_art_load_image_rgba(lc->path, &w, &h);
	if (!rgba || w <= 0 || h <= 0) { free(rgba); return NULL; }
	tex = SDL_CreateTexture(art->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, rgba, w * 4);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
		lc->tex = tex;
	}
	free(rgba);
	return lc->tex;
}

void fs_fileshare_render_strip(
	struct fs_art_ctx *art,
	struct fs_fileshare_state *fs,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 860.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	float tw = floorf((w - 180.0f * sc - 30.0f * sc) / 4.0f);
	float th = h - 38.0f * sc;
	int i;
	char hdr[96];

	fs_art_draw_glass_panel(art, x, y, w, h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	snprintf(hdr, sizeof(hdr), "RECENT F10 CAPTURES (%d LOCAL)  |  FILE SHARE", fs ? fs->local_count : 0);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, x + 12.0f * sc, y + 8.0f * sc, fs_px(11.0f, sc), T->pri_r, T->pri_g, T->pri_b, 255, w - 180.0f * sc);
	fs_art_pill_button(art, x + w - 156.0f * sc, y + 6.0f * sc, 144.0f * sc, 23.0f * sc, "OPEN FILE SHARE ->",
		fs_pt_in(mx, my, x + w - 156.0f * sc, y + 6.0f * sc, 144.0f * sc, 23.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, fs_px(9.5f, sc));

	for (i = 0; i < 4; i++)
	{
		float tx = x + 12.0f * sc + (float)i * (tw + 8.0f * sc);
		float ty = y + 31.0f * sc;
		SDL_Texture *tex = (fs && i < fs->local_count) ? fs_fileshare_get_local_tex(fs, art, i) : NULL;
		if (tex)
			fs_art_draw_cover_texture(art, tex, tx, ty, tw, th, 6.0f * sc, 255, 255, 255, 255);
		else
		{
			fs_art_draw_rounded_box(art, tx, ty, tw, th, 6.0f * sc, T->surf_r, T->surf_g, T->surf_b, 180);
			if (i == 0 && (!fs || fs->local_count == 0))
				fs_art_draw_text(art, FS_FONT_REGULAR, "Press F10 in game", tx + 8.0f * sc, ty + th * 0.38f, fs_px(9.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, tw - 16.0f * sc);
		}
	}
}

void fs_fileshare_render_gallery(
	struct fs_art_ctx *art,
	struct fs_fileshare_state *fs,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 860.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	float lw = floorf(w * 0.54f), rw = w - lw - 12.0f * sc, rx = x + lw + 12.0f * sc;
	int i;
	char line[160];

	fs_art_draw_glass_panel(art, x, y, lw, h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	snprintf(line, sizeof(line), "LOCAL F10 CAPTURES (%d)", fs ? fs->local_count : 0);
	fs_art_draw_text(art, FS_FONT_BOLD, line, x + 12.0f * sc, y + 10.0f * sc, fs_px(12.0f, sc), T->pri_r, T->pri_g, T->pri_b, 255, lw - 120.0f * sc);
	fs_art_pill_button(art, x + lw - 102.0f * sc, y + 7.0f * sc, 90.0f * sc, 24.0f * sc, "REFRESH",
		fs_pt_in(mx, my, x + lw - 102.0f * sc, y + 7.0f * sc, 90.0f * sc, 24.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, fs_px(9.5f, sc));

	if (fs && fs->local_count > 0)
	{
		float cw = floorf((lw - 32.0f * sc) / 2.0f), ch = floorf((h - 54.0f * sc) / 3.0f);
		for (i = 0; i < fs->local_count && i < 6; i++)
		{
			int col = i % 2, row = i / 2;
			float cx = x + 12.0f * sc + (float)col * (cw + 8.0f * sc);
			float cy = y + 38.0f * sc + (float)row * (ch + 6.0f * sc);
			int sel = (i == fs->selected_local);
			SDL_Texture *tex = fs_fileshare_get_local_tex(fs, art, i);
			if (tex) fs_art_draw_cover_texture(art, tex, cx, cy, cw, ch - 4.0f * sc, 6.0f * sc, 255, 255, 255, 255);
			else fs_art_draw_rounded_box(art, cx, cy, cw, ch - 4.0f * sc, 6.0f * sc, T->surf_r, T->surf_g, T->surf_b, 220);
			fs_art_draw_rounded_outline(art, cx, cy, cw, ch - 4.0f * sc, 6.0f * sc,
				sel ? 52 : T->border_r, sel ? 211 : T->border_g, sel ? 153 : T->border_b, sel ? 255 : 150);
			fs_art_draw_text(art, FS_FONT_BOLD, fs->locals[i].filename, cx + 6.0f * sc, cy + ch - 22.0f * sc, fs_px(9.0f, sc), 255, 255, 255, 255, cw - 12.0f * sc);
		}
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "No screenshots yet. Press F10 in game to save captures into screenshots/.",
			x + 14.0f * sc, y + 48.0f * sc, fs_px(11.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw - 28.0f * sc);
	}

	/* Right Panel: Selected Preview & Upload to HaloStats.cc */
	fs_art_draw_glass_panel(art, rx, y, rw, h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SHARE TO HALOSTATS.CC FILE SHARE", rx + 12.0f * sc, y + 10.0f * sc, fs_px(12.0f, sc), T->sec_r, T->sec_g, T->sec_b, 255, rw - 24.0f * sc);
	if (fs && fs->selected_local < fs->local_count)
	{
		SDL_Texture *tex = fs_fileshare_get_local_tex(fs, art, fs->selected_local);
		if (tex) fs_art_draw_cover_texture(art, tex, rx + 12.0f * sc, y + 38.0f * sc, rw - 24.0f * sc, h * 0.48f, 8.0f * sc, 255, 255, 255, 255);
		fs_art_draw_text(art, FS_FONT_BOLD, fs->locals[fs->selected_local].filename,
			rx + 12.0f * sc, y + 46.0f * sc + h * 0.48f, fs_px(11.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - 24.0f * sc);
	}
	if (fs && fs->status_msg[0])
		fs_art_draw_text(art, FS_FONT_REGULAR, fs->status_msg, rx + 12.0f * sc, y + h - 80.0f * sc, fs_px(10.0f, sc), 52, 211, 153, 255, rw - 24.0f * sc);
	{
		int is_busy = fs ? (int)fs->busy : 0;
		fs_art_button(art, rx + 12.0f * sc, y + h - 46.0f * sc, rw - 24.0f * sc, 34.0f * sc,
			is_busy ? "UPLOADING..." : "SHARE SELECTED TO HALOSTATS.CC",
			fs_pt_in(mx, my, rx + 12.0f * sc, y + h - 46.0f * sc, rw - 24.0f * sc, 34.0f * sc), 1, 34, 197, 94, fs_px(11.0f, sc));
	}
}

#ifdef _WIN32
struct fs_upload_job
{
	struct fs_fileshare_state *fs;
	struct fs_faberlive_state *live_snap;
	char api_base_url[256];
	char player_id[24];
	char gamertag[40];
	char file_path[600];
	char filename[96];
	int local_idx;
};

static DWORD WINAPI fs_upload_worker_proc(LPVOID param)
{
	struct fs_upload_job *job = (struct fs_upload_job *)param;
	struct fs_fileshare_state *fs = job->fs;
	FILE *fp = NULL;
	long fsz = 0;
	unsigned char *raw = NULL;
	char *b64 = NULL, *body = NULL, resp[1024] = "", status_txt[160] = "";
	int ok = 0;

	fp = fopen(job->file_path, "rb");
	if (!fp)
	{
		snprintf(status_txt, sizeof(status_txt), "Could not open capture file.");
		goto done;
	}
	fseek(fp, 0, SEEK_END);
	fsz = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (fsz <= 0 || fsz > 380000L)
	{
		snprintf(status_txt, sizeof(status_txt), "Direct File Share requires PNG/JPG <= 380 KB.");
		goto done;
	}
	raw = (unsigned char *)malloc((size_t)fsz);
	b64 = (char *)malloc((size_t)fsz * 2 + 16);
	body = (char *)malloc((size_t)fsz * 2 + 640);
	if (!raw || !b64 || !body || fread(raw, 1, (size_t)fsz, fp) != (size_t)fsz)
	{
		snprintf(status_txt, sizeof(status_txt), "Failed reading capture file.");
		goto done;
	}
	if (!fs_is_png_or_jpeg(raw, (size_t)fsz))
	{
		snprintf(status_txt, sizeof(status_txt), "Only PNG and JPEG captures can be uploaded.");
		goto done;
	}
	{
		char epid[40], egt[72], etitle[160];
		fs_json_esc(job->player_id, epid, sizeof(epid));
		fs_json_esc(job->gamertag, egt, sizeof(egt));
		fs_json_esc(job->filename, etitle, sizeof(etitle));
		fs_b64_encode(raw, (size_t)fsz, b64, (size_t)fsz * 2 + 16);
		snprintf(body, (size_t)fsz * 2 + 640,
			"{\"action\":\"upload\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"title\":\"%s\",\"edition\":\"faberce\",\"image_b64\":\"%s\"}",
			epid, egt, etitle, b64);
		if (!fs->stop_flag &&
			fs_v4_http_req(job->api_base_url, job->live_snap, "POST", "/api/fileshare", body, resp, sizeof(resp)) &&
			strstr(resp, "\"ok\":true"))
		{
			ok = 1;
			snprintf(status_txt, sizeof(status_txt), "Uploaded to HaloStats.cc File Share!");
		}
		else
		{
			snprintf(status_txt, sizeof(status_txt), "Share upload failed - check connection & sign-in.");
		}
	}

done:
	if (fp) fclose(fp);
	free(raw);
	free(b64);
	free(body);
	if (fs->lock) EnterCriticalSection((CRITICAL_SECTION *)fs->lock);
	if (ok && job->local_idx >= 0 && job->local_idx < fs->local_count)
		fs->locals[job->local_idx].uploaded = 1;
	snprintf(fs->status_msg, sizeof(fs->status_msg), "%s", status_txt);
	snprintf(fs->pending_toast, sizeof(fs->pending_toast), "%s", status_txt);
	if (fs->lock) LeaveCriticalSection((CRITICAL_SECTION *)fs->lock);
	InterlockedExchange(&fs->busy, 0);
	free(job->live_snap);
	free(job);
	return 0;
}
#endif

int fs_fileshare_click_gallery(
	struct fs_fileshare_state *fs,
	const struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz)
{
	float s = w / 860.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	float lw = floorf(w * 0.54f), rw = w - lw - 12.0f * sc, rx = x + lw + 12.0f * sc;
	int i;

	if (!fs) return 0;
	if (fs_pt_in(mx, my, x + lw - 102.0f * sc, y + 7.0f * sc, 90.0f * sc, 24.0f * sc))
	{
		fs_fileshare_scan_local(fs, NULL);
		if (out_toast) snprintf(out_toast, toast_sz, "Rescanned F10 captures (%d found).", fs->local_count);
		return 1;
	}
	if (fs->local_count > 0)
	{
		float cw = floorf((lw - 32.0f * sc) / 2.0f), ch = floorf((h - 54.0f * sc) / 3.0f);
		for (i = 0; i < fs->local_count && i < 6; i++)
		{
			int col = i % 2, row = i / 2;
			float cx = x + 12.0f * sc + (float)col * (cw + 8.0f * sc);
			float cy = y + 38.0f * sc + (float)row * (ch + 6.0f * sc);
			if (fs_pt_in(mx, my, cx, cy, cw, ch - 4.0f * sc))
			{
				fs->selected_local = i;
				return 1;
			}
		}
	}
	if (fs_pt_in(mx, my, rx + 12.0f * sc, y + h - 46.0f * sc, rw - 24.0f * sc, 34.0f * sc))
	{
#ifdef _WIN32
		const char *ext;
		const char *act_pid;
		struct fs_upload_job *job;
		HANDLE th;
		if (fs->selected_local < 0 || fs->selected_local >= fs->local_count)
		{
			if (out_toast) snprintf(out_toast, toast_sz, "Select a local F10 capture first.");
			return 1;
		}
		if (InterlockedCompareExchange(&fs->busy, 1, 0) != 0)
		{
			if (out_toast) snprintf(out_toast, toast_sz, "Upload already in progress...");
			return 1;
		}
		ext = strrchr(fs->locals[fs->selected_local].filename, '.');
		if (!ext || (_stricmp(ext, ".png") != 0 && _stricmp(ext, ".jpg") != 0 && _stricmp(ext, ".jpeg") != 0))
		{
			InterlockedExchange(&fs->busy, 0);
			snprintf(fs->status_msg, sizeof(fs->status_msg), "Only PNG and JPEG captures can be uploaded.");
			if (out_toast) snprintf(out_toast, toast_sz, "%s", fs->status_msg);
			return 1;
		}
		if (fs->upload_thread)
		{
			WaitForSingleObject((HANDLE)fs->upload_thread, 200);
			CloseHandle((HANDLE)fs->upload_thread);
			fs->upload_thread = NULL;
		}
		job = (struct fs_upload_job *)calloc(1, sizeof(*job));
		if (!job || !(job->live_snap = (struct fs_faberlive_state *)calloc(1, sizeof(*job->live_snap))))
		{
			free(job);
			InterlockedExchange(&fs->busy, 0);
			return 1;
		}
		act_pid = live ? fs_faberlive_active_profile_id(live) : "";
		snprintf(job->api_base_url, sizeof(job->api_base_url), "%s", fs->api_base_url);
		snprintf(job->player_id, sizeof(job->player_id), "%s", (act_pid && act_pid[0]) ? act_pid : (live ? live->player_id : ""));
		snprintf(job->gamertag, sizeof(job->gamertag), "%s", (live && live->gamertag[0]) ? live->gamertag : "Spartan");
		snprintf(job->file_path, sizeof(job->file_path), "%s", fs->locals[fs->selected_local].path);
		snprintf(job->filename, sizeof(job->filename), "%s", fs->locals[fs->selected_local].filename);
		job->local_idx = fs->selected_local;
		job->fs = fs;
		if (live)
		{
			job->live_snap->account_signed_in = live->account_signed_in;
			snprintf(job->live_snap->session_token, sizeof(job->live_snap->session_token), "%s", live->session_token);
			snprintf(job->live_snap->player_id, sizeof(job->live_snap->player_id), "%s", live->player_id);
			snprintf(job->live_snap->stats_key, sizeof(job->live_snap->stats_key), "%s", live->stats_key);
		}
		snprintf(fs->status_msg, sizeof(fs->status_msg), "Uploading %s...", job->filename);
		th = CreateThread(NULL, 0, fs_upload_worker_proc, job, 0, NULL);
		if (!th)
		{
			InterlockedExchange(&fs->busy, 0);
			free(job->live_snap);
			free(job);
			snprintf(fs->status_msg, sizeof(fs->status_msg), "Unable to start upload thread.");
			if (out_toast) snprintf(out_toast, toast_sz, "%s", fs->status_msg);
			return 1;
		}
		fs->upload_thread = (void *)th;
		if (out_toast) snprintf(out_toast, toast_sz, "Uploading %s to HaloStats.cc...", job->filename);
		return 1;
#else
		(void)live;
		if (out_toast) snprintf(out_toast, toast_sz, "File Share upload unavailable on this platform.");
		return 1;
#endif
	}
	return 0;
}
