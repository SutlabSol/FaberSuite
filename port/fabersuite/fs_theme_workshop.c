#include "fs_theme_workshop.h"
#include "fs_social_v4.h"
#include "fs_updater.h"

#define JSMN_STATIC
#include "jsmn.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#endif

#define FS_MAX_THEME_ZIP_BYTES (15ULL * 1024ULL * 1024ULL)

static int tw_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int tw_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 8 ? 8 : v;
}

static void tw_parse_hex_rgb(const char *hex, unsigned char *r, unsigned char *g, unsigned char *b,
	unsigned char dr, unsigned char dg, unsigned char db)
{
	unsigned int rv = dr, gv = dg, bv = db;
	if (hex && hex[0] == '#' && strlen(hex) == 7u)
	{
		if (sscanf(hex + 1, "%02x%02x%02x", &rv, &gv, &bv) == 3)
		{
			*r = (unsigned char)rv;
			*g = (unsigned char)gv;
			*b = (unsigned char)bv;
			return;
		}
	}
	*r = dr; *g = dg; *b = db;
}

static void tw_format_bytes(uint64_t bytes, char *out, size_t cap)
{
	if (bytes >= 1048576ULL)
		snprintf(out, cap, "%.2f MB", (double)bytes / 1048576.0);
	else if (bytes >= 1024ULL)
		snprintf(out, cap, "%llu KB", (unsigned long long)(bytes / 1024ULL));
	else
		snprintf(out, cap, "%llu B", (unsigned long long)bytes);
}

static void tw_json_escape(const char *src, char *dst, size_t cap)
{
	size_t o = 0;
	if (!dst || cap == 0) return;
	if (!src) { dst[0] = '\0'; return; }
	while (*src && o + 2 < cap)
	{
		unsigned char c = (unsigned char)*src++;
		if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; }
		else if (c == '\n') { dst[o++] = '\\'; dst[o++] = 'n'; }
		else if (c == '\r') { }
		else if (c == '\t') { dst[o++] = ' '; }
		else if (c >= 0x20) { dst[o++] = (char)c; }
	}
	dst[o] = '\0';
}

static int tw_jsmn_eq(const char *json, const jsmntok_t *tok, const char *s)
{
	size_t len = strlen(s);
	return (tok->type == JSMN_STRING && (size_t)(tok->end - tok->start) == len &&
		strncmp(json + tok->start, s, len) == 0);
}

static int tw_jsmn_skip(const jsmntok_t *t, int idx)
{
	int i = idx + 1, k;
	if (t[idx].type == JSMN_OBJECT)
	{
		for (k = 0; k < t[idx].size; k++) { i = tw_jsmn_skip(t, i); i = tw_jsmn_skip(t, i); }
		return i;
	}
	if (t[idx].type == JSMN_ARRAY)
	{
		for (k = 0; k < t[idx].size; k++) i = tw_jsmn_skip(t, i);
		return i;
	}
	return idx + 1;
}

static void tw_jsmn_str(const char *json, const jsmntok_t *tok, char *out, size_t cap)
{
	int n;
	if (!out || cap == 0) return;
	n = tok->end - tok->start;
	if (n < 0) n = 0;
	if ((size_t)n >= cap) n = (int)cap - 1;
	memcpy(out, json + tok->start, (size_t)n);
	out[n] = '\0';
}

static void tw_sync_installed_flags(struct fs_theme_workshop_state *st, const struct fs_overlay_theme_mgr *ov_themes)
{
	int i, j;
	if (!st) return;
	for (i = 0; i < st->catalog_count; i++)
	{
		st->catalog[i].installed = 0;
		st->catalog[i].installed = 0;
		if (_stricmp(st->catalog[i].theme_kind, "faberce_ui") == 0)
		{
			if (fs_faberce_theme_is_installed(st->suite_root, st->catalog[i].theme_id))
				st->catalog[i].installed = 1;
		}
		else if (ov_themes)
		{
			for (j = 0; j < ov_themes->count; j++)
			{
				if (_stricmp(ov_themes->items[j].folder, st->catalog[i].theme_id) == 0)
				{
					st->catalog[i].installed = 1;
					break;
				}
			}
		}
	}
}

static int tw_parse_themes_json(const char *json, struct fs_remote_theme_entry *out_list, int max_items, int *out_count)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i;

	*out_count = 0;
	toks = (jsmntok_t *)calloc(2048, sizeof(jsmntok_t));
	if (!toks) return 0;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 2048);
	if (r < 1 || toks[0].type != JSMN_OBJECT)
	{
		free(toks);
		return 0;
	}

	i = 1;
	while (i < r)
	{
		if (tw_jsmn_eq(json, &toks[i], "themes") && i + 1 < r && toks[i + 1].type == JSMN_ARRAY)
		{
			int arr_n = toks[i + 1].size;
			int k = i + 2;
			int a;
			for (a = 0; a < arr_n && k < r && *out_count < max_items; a++)
			{
				if (toks[k].type == JSMN_OBJECT)
				{
					struct fs_remote_theme_entry item;
					int obj_keys = toks[k].size;
					int m = k + 1;
					int ok_idx;
					memset(&item, 0, sizeof(item));
					snprintf(item.primary_color, sizeof(item.primary_color), "#5EC8FA");
					snprintf(item.accent_color, sizeof(item.accent_color), "#F5A623");
					snprintf(item.theme_kind, sizeof(item.theme_kind), "overlay");
					for (ok_idx = 0; ok_idx < obj_keys && m + 1 < r; ok_idx++)
					{
						const jsmntok_t *kt = &toks[m];
						const jsmntok_t *vt = &toks[m + 1];
						char tmp[64];
						if (tw_jsmn_eq(json, kt, "theme_id")) tw_jsmn_str(json, vt, item.theme_id, sizeof(item.theme_id));
						else if (tw_jsmn_eq(json, kt, "title")) tw_jsmn_str(json, vt, item.title, sizeof(item.title));
						else if (tw_jsmn_eq(json, kt, "author_name")) tw_jsmn_str(json, vt, item.author_name, sizeof(item.author_name));
						else if (tw_jsmn_eq(json, kt, "version")) tw_jsmn_str(json, vt, item.version, sizeof(item.version));
						else if (tw_jsmn_eq(json, kt, "description")) tw_jsmn_str(json, vt, item.description, sizeof(item.description));
						else if (tw_jsmn_eq(json, kt, "download_url")) tw_jsmn_str(json, vt, item.download_url, sizeof(item.download_url));
						else if (tw_jsmn_eq(json, kt, "sha256")) tw_jsmn_str(json, vt, item.sha256, sizeof(item.sha256));
						else if (tw_jsmn_eq(json, kt, "primary_color")) tw_jsmn_str(json, vt, item.primary_color, sizeof(item.primary_color));
						else if (tw_jsmn_eq(json, kt, "accent_color")) tw_jsmn_str(json, vt, item.accent_color, sizeof(item.accent_color));
						else if (tw_jsmn_eq(json, kt, "theme_kind")) tw_jsmn_str(json, vt, item.theme_kind, sizeof(item.theme_kind));
						else if (tw_jsmn_eq(json, kt, "ui_map_name")) tw_jsmn_str(json, vt, item.ui_map_name, sizeof(item.ui_map_name));
						else if (tw_jsmn_eq(json, kt, "size_bytes")) { tw_jsmn_str(json, vt, tmp, sizeof(tmp)); item.size_bytes = _strtoui64(tmp, NULL, 10); }
						else if (tw_jsmn_eq(json, kt, "install_count")) { tw_jsmn_str(json, vt, tmp, sizeof(tmp)); item.install_count = atoi(tmp); }
						m = tw_jsmn_skip(toks, m + 1);
					}
					if (item.theme_id[0])
						out_list[(*out_count)++] = item;
				}
				k = tw_jsmn_skip(toks, k);
			}
			break;
		}
		i = tw_jsmn_skip(toks, i + 1);
	}
	free(toks);
	return 1;
}

#ifdef _WIN32
struct tw_job_args
{
	struct fs_theme_workshop_state *st;
	int kind; /* 1=refresh, 2=submit */
	struct fs_faberlive_state live_snap;
	char api_base[256];
	char body[1536];
};

static DWORD WINAPI tw_worker_proc(LPVOID param)
{
	struct tw_job_args *a = (struct tw_job_args *)param;
	struct fs_theme_workshop_state *st = a->st;
	char *resp = (char *)calloc(1, 65536);
	int ok = 0;
	char msg[256] = "";

	if (resp)
	{
		if (a->kind == 1)
		{
			if (fs_v4_http_req(a->api_base, &a->live_snap, "GET", "/api/themes", NULL, resp, 65536))
			{
				struct fs_remote_theme_entry *list = (struct fs_remote_theme_entry *)calloc(FS_THEME_WORKSHOP_MAX, sizeof(*list));
				int cnt = 0;
				if (list && tw_parse_themes_json(resp, list, FS_THEME_WORKSHOP_MAX, &cnt))
				{
					if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
					memcpy(st->catalog, list, (size_t)cnt * sizeof(list[0]));
					st->catalog_count = cnt;
					st->catalog_loaded = 1;
					if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
					ok = 1;
					snprintf(msg, sizeof(msg), "Loaded %d approved community overlay theme(s).", cnt);
				}
				else
				{
					snprintf(msg, sizeof(msg), "Unable to parse /api/themes catalog.");
				}
				free(list);
			}
			else
			{
				snprintf(msg, sizeof(msg), "Overlay theme catalog offline (showing local themes).");
			}
		}
		else if (a->kind == 2)
		{
			if (fs_v4_http_req(a->api_base, &a->live_snap, "POST", "/api/themes", a->body, resp, 65536))
			{
				char err[160] = "";
				if (strstr(resp, "\"ok\":true"))
				{
					ok = 1;
					snprintf(msg, sizeof(msg), "Overlay theme submitted for admin review!");
				}
				else
				{
					fs_v4_json_find_str(resp, resp + strlen(resp), "error", err, sizeof(err));
					snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Theme submission rejected.");
				}
			}
			else
			{
				snprintf(msg, sizeof(msg), "Network error submitting overlay theme.");
			}
		}
		free(resp);
	}

	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	st->job_ok = ok;
	snprintf(st->job_result_msg, sizeof(st->job_result_msg), "%s", msg);
	st->job_finished = 1;
	st->job_active = 0;
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
	free(a);
	return 0;
}

static void tw_pick_local_zip(struct fs_theme_workshop_state *st)
{
	OPENFILENAMEA ofn;
	char path_buf[512] = "";
	FILE *f;
	long long fsz = -1;
	char actual_sha[68] = "";
	const char *base, *dot;
	size_t i = 0;

	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.lpstrFilter = "Theme Archives (*.zip)\0*.zip\0All Files (*.*)\0*.*\0";
	ofn.lpstrFile = path_buf;
	ofn.nMaxFile = (DWORD)sizeof(path_buf);
	ofn.lpstrTitle = st->sub_is_faberce
		? "Select FaberCE UI Theme .zip (<= 128 MB, contains theme.toml)"
		: "Select Overlay Theme .zip (<= 15 MB, contains theme.toml)";
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	if (!GetOpenFileNameA(&ofn) || !path_buf[0])
		return;

	f = fopen(path_buf, "rb");
	if (!f)
	{
		snprintf(st->status_msg, sizeof(st->status_msg), "Cannot open selected .zip file.");
		st->status_ok = 0;
		return;
	}
	_fseeki64(f, 0, SEEK_END);
	fsz = _ftelli64(f);
	fclose(f);
	if (fsz <= 0 || (unsigned long long)fsz > (st->sub_is_faberce ? FS_MAX_FABERCE_THEME_ZIP_BYTES : FS_MAX_THEME_ZIP_BYTES))
	{
		snprintf(st->status_msg, sizeof(st->status_msg),
			st->sub_is_faberce ? "Selected .zip exceeds 128 MB FaberCE UI Theme cap." : "Selected .zip exceeds strict 15 MB Overlay Theme cap.");
		st->status_ok = 0;
		return;
	}
	if (!fs_updater_verify_file_sha256(path_buf, NULL, actual_sha, sizeof(actual_sha)))
	{
		snprintf(st->status_msg, sizeof(st->status_msg), "Failed computing SHA-256 of selected .zip.");
		st->status_ok = 0;
		return;
	}

	snprintf(st->sub_sha256, sizeof(st->sub_sha256), "%s", actual_sha);
	snprintf(st->sub_size_str, sizeof(st->sub_size_str), "%lld", fsz);
	base = strrchr(path_buf, '\\');
	if (!base) base = strrchr(path_buf, '/');
	base = base ? (base + 1) : path_buf;
	dot = strrchr(base, '.');
	while (base[i] && (!dot || base + i < dot) && i + 1 < 48)
	{
		char c = (char)tolower((unsigned char)base[i]);
		st->sub_theme_id[i] = ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') ? c : '_';
		i++;
	}
	st->sub_theme_id[i] = '\0';
	if (!st->sub_title[0])
		snprintf(st->sub_title, sizeof(st->sub_title), "%s", st->sub_theme_id);
	snprintf(st->status_msg, sizeof(st->status_msg), "Hashed local .zip (%lld bytes, SHA-256 filled). Upload to GitHub Releases and paste link.", fsz);
	st->status_ok = 1;
}

static void tw_package_active_theme_zip(struct fs_theme_workshop_state *st, const struct fs_overlay_theme_mgr *ov_themes)
{
	if (st && st->sub_is_faberce)
	{
		char active_id[64] = "", theme_dir[640], out_dir[600], out_zip[640];
		char ui_map_out[96] = "", sha[68] = "", err[192] = "";
		uint64_t zsz = 0ULL;
		size_t i = 0;
		if (!fs_faberce_read_active_theme(st->suite_root, active_id, sizeof(active_id)) ||
			!active_id[0] || _stricmp(active_id, "default") == 0)
		{
			snprintf(st->status_msg, sizeof(st->status_msg), "Activate a custom FaberCE UI theme first (Settings > UI).");
			st->status_ok = 0;
			return;
		}
		snprintf(theme_dir, sizeof(theme_dir), "%s\\External\\FaberCE\\Faber_data\\themes\\%s", st->suite_root, active_id);
		snprintf(out_dir, sizeof(out_dir), "%s\\Suite\\FaberCEThemePacks", st->suite_root);
		CreateDirectoryA(out_dir, NULL);
		snprintf(out_zip, sizeof(out_zip), "%s\\%s.zip", out_dir, active_id);
		if (!fs_faberce_theme_export_zip(st->suite_root, theme_dir, out_zip, ui_map_out, sizeof(ui_map_out), sha, sizeof(sha), &zsz, err, sizeof(err)))
		{
			snprintf(st->status_msg, sizeof(st->status_msg), "%s", err[0] ? err : "Failed packaging FaberCE UI theme .zip.");
			st->status_ok = 0;
			return;
		}
		while (active_id[i] && i + 1 < 48)
		{
			char c = (char)tolower((unsigned char)active_id[i]);
			st->sub_theme_id[i] = ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') ? c : '_';
			i++;
		}
		st->sub_theme_id[i] = '\0';
		snprintf(st->sub_title, sizeof(st->sub_title), "%s", active_id);
		snprintf(st->sub_sha256, sizeof(st->sub_sha256), "%s", sha);
		snprintf(st->sub_size_str, sizeof(st->sub_size_str), "%llu", (unsigned long long)zsz);
		snprintf(st->sub_ui_map, sizeof(st->sub_ui_map), "%s", ui_map_out);
		if (ui_map_out[0])
		{
			snprintf(st->status_msg, sizeof(st->status_msg),
				"Packaged %s.zip + %s (%llu B, SHA-256 filled) - upload to GitHub!",
				active_id, ui_map_out, (unsigned long long)zsz);
		}
		else
		{
			snprintf(st->status_msg, sizeof(st->status_msg),
				"Packaged %s.zip (%llu B, SHA-256 filled) - upload to GitHub!",
				active_id, (unsigned long long)zsz);
		}
		st->status_ok = 1;
		return;
	}
	{
	const struct fs_overlay_theme_entry *cur = fs_overlay_theme_active(ov_themes);
	char themes_dir[600], out_zip[640], sha[68] = "", err[192] = "";
	uint64_t zsz = 0ULL;
	size_t i = 0;

	if (!st || !cur || !cur->dir_path[0])
	{
		if (st)
		{
			snprintf(st->status_msg, sizeof(st->status_msg), "No active local overlay theme folder found to package.");
			st->status_ok = 0;
		}
		return;
	}

	snprintf(themes_dir, sizeof(themes_dir), "%s\\Suite\\OverlayThemes", st->suite_root);
	CreateDirectoryA(themes_dir, NULL);
	snprintf(out_zip, sizeof(out_zip), "%s\\%s.zip", themes_dir, cur->folder[0] ? cur->folder : "custom_theme");

	if (!fs_overlay_theme_export_zip(cur->dir_path, out_zip, sha, sizeof(sha), &zsz, err, sizeof(err)))
	{
		snprintf(st->status_msg, sizeof(st->status_msg), "%s", err[0] ? err : "Failed packaging active theme .zip.");
		st->status_ok = 0;
		return;
	}

	while (cur->folder[i] && i + 1 < 48)
	{
		char c = (char)tolower((unsigned char)cur->folder[i]);
		st->sub_theme_id[i] = ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') ? c : '_';
		i++;
	}
	st->sub_theme_id[i] = '\0';
	snprintf(st->sub_title, sizeof(st->sub_title), "%s", cur->name[0] ? cur->name : st->sub_theme_id);
	snprintf(st->sub_version, sizeof(st->sub_version), "%s", cur->version[0] ? cur->version : "1.0.0");
	snprintf(st->sub_sha256, sizeof(st->sub_sha256), "%s", sha);
	snprintf(st->sub_size_str, sizeof(st->sub_size_str), "%llu", (unsigned long long)zsz);
	if (cur->description[0])
		snprintf(st->sub_desc, sizeof(st->sub_desc), "%s", cur->description);
	snprintf(st->status_msg, sizeof(st->status_msg),
		"Packaged %s.zip (%llu B, SHA-256 filled) - upload to GitHub Release & paste URL!",
		cur->folder[0] ? cur->folder : "theme", (unsigned long long)zsz);
	st->status_ok = 1;
	}
}
#endif

void fs_theme_workshop_init(struct fs_theme_workshop_state *st, const char *suite_root, const char *api_base, int preview_mode)
{
	if (!st) return;
	memset(st, 0, sizeof(*st));
	snprintf(st->suite_root, sizeof(st->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(st->api_base, sizeof(st->api_base), "%s", (api_base && api_base[0]) ? api_base : "https://halostats.cc");
	snprintf(st->sub_version, sizeof(st->sub_version), "1.0.0");
	st->preview_mode = preview_mode ? 1 : 0;
	st->selected_idx = -1;
#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)calloc(1, sizeof(CRITICAL_SECTION));
		if (cs) { InitializeCriticalSection(cs); st->job_lock = cs; }
	}
#endif
	if (st->preview_mode)
		fs_theme_workshop_seed_preview(st);
}

void fs_theme_workshop_shutdown(struct fs_theme_workshop_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, 4000);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	if (st->job_lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)st->job_lock);
		free(st->job_lock);
		st->job_lock = NULL;
	}
#endif
}

void fs_theme_workshop_seed_preview(struct fs_theme_workshop_state *st)
{
	if (!st) return;
	st->catalog_count = 3;
	st->catalog_loaded = 1;

	snprintf(st->catalog[0].theme_id, 64, "reach_nobles");
	snprintf(st->catalog[0].title, 64, "Reach Noble Tactical");
	snprintf(st->catalog[0].author_name, 48, "Carter_A259");
	snprintf(st->catalog[0].version, 32, "1.2.0");
	snprintf(st->catalog[0].description, 256, "Tactical amber-and-slate overlay chrome inspired by Noble Team TACPAD HUDs.");
	snprintf(st->catalog[0].primary_color, 16, "#7DD3FC");
	snprintf(st->catalog[0].accent_color, 16, "#F59E0B");
	st->catalog[0].size_bytes = 2480120ULL;
	st->catalog[0].install_count = 142;

	snprintf(st->catalog[1].theme_id, 64, "odst_drop_pod");
	snprintf(st->catalog[1].title, 64, "New Mombasa VISR Night");
	snprintf(st->catalog[1].author_name, 48, "Rookie_04");
	snprintf(st->catalog[1].version, 32, "1.0.4");
	snprintf(st->catalog[1].description, 256, "High-contrast night-vision amber outlines with crisp translucent slate panels.");
	snprintf(st->catalog[1].primary_color, 16, "#FACC15");
	snprintf(st->catalog[1].accent_color, 16, "#38BDF8");
	st->catalog[1].size_bytes = 1840500ULL;
	st->catalog[1].install_count = 98;

	snprintf(st->catalog[2].theme_id, 64, "flood_quarantine");
	snprintf(st->catalog[2].title, 64, "Library Containment Protocol");
	snprintf(st->catalog[2].author_name, 48, "Spark_343");
	snprintf(st->catalog[2].version, 32, "1.1.0");
	snprintf(st->catalog[2].description, 256, "Emerald sentinel glyph framing with soft cyan telemetry dividers.");
	snprintf(st->catalog[2].primary_color, 16, "#34D399");
	snprintf(st->catalog[2].accent_color, 16, "#22D3EE");
	st->catalog[2].size_bytes = 3120900ULL;
	st->catalog[2].install_count = 76;

	snprintf(st->status_msg, sizeof(st->status_msg), "Showing approved Community Overlay Themes (<= 15 MB, SHA-256 verified).");
	st->status_ok = 1;
}

void fs_theme_workshop_refresh_async(struct fs_theme_workshop_state *st, const struct fs_faberlive_state *live)
{
#ifdef _WIN32
	struct tw_job_args *a;
	HANDLE h;
	if (!st || st->job_active || st->preview_mode) return;
	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, 0);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	a = (struct tw_job_args *)calloc(1, sizeof(*a));
	if (!a) return;
	a->st = st;
	a->kind = 1;
	if (live) a->live_snap = *live;
	snprintf(a->api_base, sizeof(a->api_base), "%s", st->api_base);
	st->job_active = 1;
	st->job_finished = 0;
	h = CreateThread(NULL, 0, tw_worker_proc, a, 0, NULL);
	if (!h) { st->job_active = 0; free(a); return; }
	st->job_thread = (void *)h;
#else
	(void)st; (void)live;
#endif
}

static void tw_submit_async(struct fs_theme_workshop_state *st, const struct fs_faberlive_state *live)
{
#ifdef _WIN32
	struct tw_job_args *a;
	HANDLE h;
	char eid[96], etit[96], ever[48], eurl[768], esha[96], edesc[384], euimap[144];
	unsigned long long szb = _strtoui64(st->sub_size_str, NULL, 10);
	unsigned long long max_sz = st->sub_is_faberce ? FS_MAX_FABERCE_THEME_ZIP_BYTES : FS_MAX_THEME_ZIP_BYTES;

	if (!st || st->job_active) return;
	if (!live || !live->account_signed_in || !live->session_token[0])
	{
		snprintf(st->status_msg, sizeof(st->status_msg), "Sign in with your FaberOnline account in 05 SPARTAN first.");
		st->status_ok = 0;
		return;
	}
	if (strlen(st->sub_theme_id) < 3u || strlen(st->sub_title) < 2u ||
		!st->sub_url[0] || strlen(st->sub_sha256) != 64u ||
		szb == 0ULL || szb > max_sz)
	{
		snprintf(st->status_msg, sizeof(st->status_msg),
			st->sub_is_faberce
				? "Fill valid theme_id, title, GitHub .zip URL, 64-hex SHA-256, and size <= 128 MB."
				: "Fill valid theme_id, title, GitHub .zip URL, 64-hex SHA-256, and size <= 15 MB.");
		st->status_ok = 0;
		return;
	}
	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, 0);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	a = (struct tw_job_args *)calloc(1, sizeof(*a));
	if (!a) return;
	a->st = st;
	a->kind = 2;
	a->live_snap = *live;
	snprintf(a->api_base, sizeof(a->api_base), "%s", st->api_base);
	tw_json_escape(st->sub_theme_id, eid, sizeof(eid));
	tw_json_escape(st->sub_title, etit, sizeof(etit));
	tw_json_escape(st->sub_version[0] ? st->sub_version : "1.0.0", ever, sizeof(ever));
	tw_json_escape(st->sub_url, eurl, sizeof(eurl));
	tw_json_escape(st->sub_sha256, esha, sizeof(esha));
	tw_json_escape(st->sub_desc, edesc, sizeof(edesc));
	tw_json_escape(st->sub_is_faberce ? st->sub_ui_map : "", euimap, sizeof(euimap));
	snprintf(a->body, sizeof(a->body),
		"{\"action\":\"submit\",\"theme_kind\":\"%s\",\"ui_map_name\":\"%s\","
		"\"theme_id\":\"%s\",\"title\":\"%s\",\"version\":\"%s\","
		"\"download_url\":\"%s\",\"sha256\":\"%s\",\"size_bytes\":%llu,\"description\":\"%s\"}",
		st->sub_is_faberce ? "faberce_ui" : "overlay", euimap,
		eid, etit, ever, eurl, esha, szb, edesc);
	st->job_active = 1;
	st->job_finished = 0;
	h = CreateThread(NULL, 0, tw_worker_proc, a, 0, NULL);
	if (!h) { st->job_active = 0; free(a); return; }
	st->job_thread = (void *)h;
#else
	(void)st; (void)live;
#endif
}

int fs_theme_workshop_tick(
	struct fs_theme_workshop_state *st,
	const struct fs_overlay_theme_mgr *ov_themes,
	char *out_toast,
	size_t toast_sz)
{
	int changed = 0;
	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!st) return 0;
#ifdef _WIN32
	if (st->job_finished)
	{
		if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
		st->job_finished = 0;
		st->status_ok = st->job_ok;
		snprintf(st->status_msg, sizeof(st->status_msg), "%s", st->job_result_msg);
		if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
		tw_sync_installed_flags(st, ov_themes);
		if (out_toast && toast_sz > 0 && st->status_msg[0])
			snprintf(out_toast, toast_sz, "%s", st->status_msg);
		changed = 1;
	}
#endif
	tw_sync_installed_flags(st, ov_themes);
	return changed;
}

void fs_theme_workshop_render(
	struct fs_art_ctx *art,
	const struct fs_overlay_theme_mgr *ov_themes,
	struct fs_theme_workshop_state *st,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 980.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	static const char *const k_tabs[3] = { "COMMUNITY THEMES", "INSTALLED THEMES", "SUBMIT THEME" };
	float tab_w = floorf(168.0f * sc), tab_h = floorf(28.0f * sc);
	float body_y = y + floorf(38.0f * sc);
	float body_h = h - floorf(74.0f * sc);
	float foot_y = y + h - floorf(30.0f * sc);
	int i;
	char line[192];

	(void)live;
	fs_art_draw_glass_panel(art, x, y, w, h, 10.0f * sc, T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 185, 0);

	for (i = 0; i < 3; i++)
	{
		float tx = x + 12.0f * sc + (float)i * (tab_w + 8.0f * sc);
		fs_art_pill_button(art, tx, y + 6.0f * sc, tab_w, tab_h, k_tabs[i],
			tw_pt_in(mx, my, tx, y + 6.0f * sc, tab_w, tab_h), st->tab == i,
			56, 189, 248, tw_px(10.0f, sc));
	}

	if (st->tab == FS_TW_TAB_COMMUNITY)
	{
		static const char *const k_kf[3] = { "ALL", "OVERLAY", "FABERCE UI" };
		float kf_x = x + w - 420.0f * sc;
		float kf_w = 90.0f * sc;
		int kf;
		for (kf = 0; kf < 3; kf++)
		{
			float fx = kf_x + (float)kf * (kf_w + 5.0f * sc);
			fs_art_pill_button(art, fx, y + 6.0f * sc, kf_w, tab_h, k_kf[kf],
				tw_pt_in(mx, my, fx, y + 6.0f * sc, kf_w, tab_h),
				st->kind_filter == kf, 245, 166, 35, tw_px(9.2f, sc));
		}
		fs_art_pill_button(art, x + w - 122.0f * sc, y + 6.0f * sc, 110.0f * sc, tab_h,
			st->job_active ? "SYNCING..." : "REFRESH",
			tw_pt_in(mx, my, x + w - 122.0f * sc, y + 6.0f * sc, 110.0f * sc, tab_h), 0, T->pri_r, T->pri_g, T->pri_b, tw_px(10.0f, sc));
		{
			float cw = floorf((w - 36.0f * sc) / 2.0f);
			float ch = floorf(94.0f * sc);
			float cgap = floorf(10.0f * sc);
			int rows_fit = (int)(body_h / (ch + cgap));
			int max_cards = (rows_fit < 1 ? 1 : rows_fit) * 2;
			int vis_idx = 0;
			int start = st->scroll_offset * 2;
			int drawn = 0;
			for (i = 0; i < st->catalog_count && drawn < max_cards; i++)
			{
				const struct fs_remote_theme_entry *te = &st->catalog[i];
				int is_fce = (_stricmp(te->theme_kind, "faberce_ui") == 0);
				int col, row;
				float cx, cy;
				unsigned char pr = 94, pg = 200, pb = 250, ar = 245, ag = 166, ab = 35;
				char sz_txt[32];

				if (st->kind_filter == 1 && is_fce) continue;
				if (st->kind_filter == 2 && !is_fce) continue;
				if (vis_idx++ < start) continue;

				col = drawn % 2;
				row = drawn / 2;
				cx = x + 12.0f * sc + (float)col * (cw + 12.0f * sc);
				cy = body_y + (float)row * (ch + cgap);

				tw_parse_hex_rgb(te->primary_color, &pr, &pg, &pb, 94, 200, 250);
				tw_parse_hex_rgb(te->accent_color, &ar, &ag, &ab, 245, 166, 35);
				tw_format_bytes(te->size_bytes, sz_txt, sizeof(sz_txt));

				fs_art_draw_glass_panel(art, cx, cy, cw, ch, 9.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 232, te->installed ? 52 : pr, te->installed ? 211 : pg, te->installed ? 153 : pb, 200, 0);
				fs_art_fill_rect(art->renderer, cx + 10.0f * sc, cy + 8.0f * sc, (cw - 20.0f * sc) * 0.55f, 4.0f * sc, pr, pg, pb, 255);
				fs_art_fill_rect(art->renderer, cx + 10.0f * sc + (cw - 20.0f * sc) * 0.55f, cy + 8.0f * sc, (cw - 20.0f * sc) * 0.45f, 4.0f * sc, ar, ag, ab, 255);

				fs_art_draw_text(art, FS_FONT_BOLD, te->title, cx + 12.0f * sc, cy + 16.0f * sc, tw_px(12.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, cw - 124.0f * sc);
				if (_stricmp(te->theme_kind, "faberce_ui") == 0)
					snprintf(line, sizeof(line), "[FABERCE UI%s%s]  %s  |  v%s  |  %s",
						te->ui_map_name[0] ? " + " : "", te->ui_map_name[0] ? te->ui_map_name : "",
						te->author_name, te->version, sz_txt);
				else
					snprintf(line, sizeof(line), "[OVERLAY]  %s  |  v%s  |  by %s  |  %s",
						te->theme_id, te->version, te->author_name, sz_txt);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, cx + 12.0f * sc, cy + 36.0f * sc, tw_px(9.8f, sc), T->sec_r, T->sec_g, T->sec_b, 255, cw - 124.0f * sc);
				fs_art_draw_text(art, FS_FONT_REGULAR, te->description[0] ? te->description : "Approved Overlay Theme (.zip)",
					cx + 12.0f * sc, cy + 56.0f * sc, tw_px(10.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, cw - 124.0f * sc);

				fs_art_button(art, cx + cw - 102.0f * sc, cy + 28.0f * sc, 90.0f * sc, 30.0f * sc,
					te->installed ? "APPLY" : "INSTALL",
					tw_pt_in(mx, my, cx + cw - 102.0f * sc, cy + 28.0f * sc, 90.0f * sc, 30.0f * sc),
					1, te->installed ? 56 : 34, te->installed ? 189 : 197, te->installed ? 248 : 94, tw_px(10.0f, sc));
				drawn++;
			}
			if (drawn == 0)
			{
				fs_art_draw_text(art, FS_FONT_REGULAR, "No approved themes match this filter yet. Check INSTALLED THEMES or SUBMIT THEME!",
					x + 16.0f * sc, body_y + 20.0f * sc, tw_px(11.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, w - 32.0f * sc);
			}
		}
	}
	else if (st->tab == FS_TW_TAB_INSTALLED)
	{
		fs_art_pill_button(art, x + w - 284.0f * sc, y + 6.0f * sc, 152.0f * sc, tab_h, "OPEN THEMES FOLDER",
			tw_pt_in(mx, my, x + w - 284.0f * sc, y + 6.0f * sc, 152.0f * sc, tab_h), 0, T->sec_r, T->sec_g, T->sec_b, tw_px(9.5f, sc));
		fs_art_pill_button(art, x + w - 122.0f * sc, y + 6.0f * sc, 110.0f * sc, tab_h, "RESCAN",
			tw_pt_in(mx, my, x + w - 122.0f * sc, y + 6.0f * sc, 110.0f * sc, tab_h), 0, T->pri_r, T->pri_g, T->pri_b, tw_px(10.0f, sc));

		if (ov_themes && ov_themes->count > 0)
		{
			float rh = floorf(46.0f * sc), rgap = floorf(6.0f * sc);
			int max_r = (int)(body_h / (rh + rgap));
			int start = st->scroll_offset;
			if (start >= ov_themes->count) start = 0;
			for (i = start; i < ov_themes->count && (i - start) < max_r; i++)
			{
				const struct fs_overlay_theme_entry *te = &ov_themes->items[i];
				float ry = body_y + (float)(i - start) * (rh + rgap);
				int is_act = (i == ov_themes->active_idx);
				fs_art_draw_glass_panel(art, x + 12.0f * sc, ry, w - 24.0f * sc, rh, 8.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 232, is_act ? 52 : T->border_r, is_act ? 211 : T->border_g, is_act ? 153 : T->border_b, 200, 0);
				fs_art_fill_rect(art->renderer, x + 18.0f * sc, ry + 8.0f * sc, 8.0f * sc, rh - 16.0f * sc, te->palette.pri_r, te->palette.pri_g, te->palette.pri_b, 255);
				snprintf(line, sizeof(line), "%s   (%s  |  by %s)", te->name[0] ? te->name : te->folder, te->folder, te->author[0] ? te->author : "FaberOnline");
				fs_art_draw_text(art, FS_FONT_BOLD, line, x + 36.0f * sc, ry + 6.0f * sc, tw_px(11.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 180.0f * sc);
				fs_art_draw_text(art, FS_FONT_REGULAR, te->description[0] ? te->description : "Suite/OverlayThemes/<folder>/theme.toml",
					x + 36.0f * sc, ry + 24.0f * sc, tw_px(9.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, w - 180.0f * sc);
				fs_art_pill_button(art, x + w - 122.0f * sc, ry + 9.0f * sc, 98.0f * sc, rh - 18.0f * sc,
					is_act ? "ACTIVE" : "APPLY",
					tw_pt_in(mx, my, x + w - 122.0f * sc, ry + 9.0f * sc, 98.0f * sc, rh - 18.0f * sc),
					is_act, is_act ? 52 : 56, is_act ? 211 : 189, is_act ? 153 : 248, tw_px(10.0f, sc));
			}
		}
	}
	else
	{
		static const char *const k_lbls[7] = { "THEME ID:", "TITLE:", "VERSION:", "GITHUB .ZIP URL:", "SHA-256 HEX:", "SIZE (BYTES):", "DESCRIPTION:" };
		const char *vals[7] = { st->sub_theme_id, st->sub_title, st->sub_version, st->sub_url, st->sub_sha256, st->sub_size_str, st->sub_desc };
		float row_h = floorf(28.0f * sc), gap = floorf(6.0f * sc);
		fs_art_pill_button(art, x + w - 538.0f * sc, y + 6.0f * sc, 170.0f * sc, tab_h,
			st->sub_is_faberce ? "TARGET: FABERCE UI" : "TARGET: OVERLAY",
			tw_pt_in(mx, my, x + w - 538.0f * sc, y + 6.0f * sc, 170.0f * sc, tab_h),
			st->sub_is_faberce, 245, 166, 35, tw_px(9.5f, sc));
		fs_art_pill_button(art, x + w - 360.0f * sc, y + 6.0f * sc, 174.0f * sc, tab_h, "PACKAGE ACTIVE .ZIP",
			tw_pt_in(mx, my, x + w - 360.0f * sc, y + 6.0f * sc, 174.0f * sc, tab_h), 0, 56, 189, 248, tw_px(9.5f, sc));
		fs_art_pill_button(art, x + w - 178.0f * sc, y + 6.0f * sc, 166.0f * sc, tab_h, "PICK LOCAL .ZIP",
			tw_pt_in(mx, my, x + w - 178.0f * sc, y + 6.0f * sc, 166.0f * sc, tab_h), 0, 245, 166, 35, tw_px(10.0f, sc));
		for (i = 0; i < 7; i++)
		{
			float ry = body_y + (float)i * (row_h + gap);
			int foc = (st->sub_focus == i + 1);
			fs_art_draw_text(art, FS_FONT_BOLD, k_lbls[i], x + 14.0f * sc, ry + 6.0f * sc, tw_px(10.0f, sc), T->sec_r, T->sec_g, T->sec_b, 255, 134.0f * sc);
			fs_art_draw_glass_panel(art, x + 152.0f * sc, ry, w - 170.0f * sc, row_h, 6.0f * sc,
				T->surf_r, T->surf_g, T->surf_b, 242, foc ? 52 : T->border_r, foc ? 211 : T->border_g, foc ? 153 : T->border_b, 210, foc);
			fs_art_draw_text(art, FS_FONT_REGULAR, vals[i][0] ? vals[i] : "(click to type or paste...)",
				x + 162.0f * sc, ry + 6.0f * sc, tw_px(10.5f, sc),
				vals[i][0] ? T->txt_r : T->mut_r, vals[i][0] ? T->txt_g : T->mut_g, vals[i][0] ? T->txt_b : T->mut_b, 255, w - 190.0f * sc);
		}
		fs_art_button(art, x + 152.0f * sc, body_y + 7.0f * (row_h + gap) + 4.0f * sc, 216.0f * sc, 30.0f * sc, "SUBMIT FOR REVIEW",
			tw_pt_in(mx, my, x + 152.0f * sc, body_y + 7.0f * (row_h + gap) + 4.0f * sc, 216.0f * sc, 30.0f * sc),
			1, 34, 197, 94, tw_px(10.5f, sc));
	}

	fs_art_draw_text(art, FS_FONT_REGULAR, st->status_msg[0] ? st->status_msg : "Overlay <= 15 MB (.toml/.png/.ttf/.otf/.txt/.md)  |  FaberCE UI <= 128 MB (+ bundled custom ui.map).",
		x + 14.0f * sc, foot_y, tw_px(10.0f, sc),
		st->status_ok ? 52 : T->mut_r, st->status_ok ? 211 : T->mut_g, st->status_ok ? 153 : T->mut_b, 255, w - 28.0f * sc);
}

int fs_theme_workshop_handle_click(
	struct fs_theme_workshop_state *st,
	const struct fs_overlay_theme_mgr *ov_themes,
	const struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	int *out_catalog_idx,
	char *out_theme_folder,
	size_t folder_cap,
	char *out_toast,
	size_t toast_sz)
{
	float s = w / 980.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	float tab_w = floorf(168.0f * sc), tab_h = floorf(28.0f * sc);
	float body_y = y + floorf(38.0f * sc);
	float body_h = h - floorf(74.0f * sc);
	int i;

	if (!st) return FS_TW_ACT_NONE;
	if (out_catalog_idx) *out_catalog_idx = -1;
	if (out_theme_folder && folder_cap) out_theme_folder[0] = '\0';
	if (out_toast && toast_sz) out_toast[0] = '\0';

	for (i = 0; i < 3; i++)
	{
		float tx = x + 12.0f * sc + (float)i * (tab_w + 8.0f * sc);
		if (tw_pt_in(mx, my, tx, y + 6.0f * sc, tab_w, tab_h))
		{
			st->tab = i;
			st->scroll_offset = 0;
			st->sub_focus = 0;
			return FS_TW_ACT_NONE;
		}
	}

	if (st->tab == FS_TW_TAB_COMMUNITY)
	{
		float cw = floorf((w - 36.0f * sc) / 2.0f);
		float ch = floorf(94.0f * sc);
		float cgap = floorf(10.0f * sc);
		int rows_fit = (int)(body_h / (ch + cgap));
		int max_cards = (rows_fit < 1 ? 1 : rows_fit) * 2;
		int start = st->scroll_offset * 2;
		int vis_idx = 0;
		int drawn = 0;
		float kf_x = x + w - 420.0f * sc;
		float kf_w = 90.0f * sc;
		int kf;

		for (kf = 0; kf < 3; kf++)
		{
			float fx = kf_x + (float)kf * (kf_w + 5.0f * sc);
			if (tw_pt_in(mx, my, fx, y + 6.0f * sc, kf_w, tab_h))
			{
				st->kind_filter = kf;
				st->scroll_offset = 0;
				return FS_TW_ACT_NONE;
			}
		}
		if (tw_pt_in(mx, my, x + w - 122.0f * sc, y + 6.0f * sc, 110.0f * sc, tab_h))
		{
			fs_theme_workshop_refresh_async(st, live);
			if (out_toast) snprintf(out_toast, toast_sz, "Refreshing Community Themes...");
			return FS_TW_ACT_TOAST;
		}
		for (i = 0; i < st->catalog_count && drawn < max_cards; i++)
		{
			int is_fce = (_stricmp(st->catalog[i].theme_kind, "faberce_ui") == 0);
			int col, row;
			float cx, cy;
			if (st->kind_filter == 1 && is_fce) continue;
			if (st->kind_filter == 2 && !is_fce) continue;
			if (vis_idx++ < start) continue;
			col = drawn % 2;
			row = drawn / 2;
			cx = x + 12.0f * sc + (float)col * (cw + 12.0f * sc);
			cy = body_y + (float)row * (ch + cgap);
			if (tw_pt_in(mx, my, cx + cw - 102.0f * sc, cy + 28.0f * sc, 90.0f * sc, 30.0f * sc))
			{
				if (st->catalog[i].installed)
				{
					if (out_theme_folder) snprintf(out_theme_folder, folder_cap, "%s", st->catalog[i].theme_id);
					return is_fce ? FS_TW_ACT_APPLY_FABERCE_THEME : FS_TW_ACT_APPLY_THEME;
				}
				if (out_catalog_idx) *out_catalog_idx = i;
				return is_fce ? FS_TW_ACT_QUEUE_FABERCE_INSTALL : FS_TW_ACT_QUEUE_INSTALL;
			}
			drawn++;
		}
	}
	else if (st->tab == FS_TW_TAB_INSTALLED)
	{
		if (tw_pt_in(mx, my, x + w - 284.0f * sc, y + 6.0f * sc, 152.0f * sc, tab_h))
		{
			fs_overlay_theme_open_folder(ov_themes);
			if (out_toast) snprintf(out_toast, toast_sz, "Opened Suite\\OverlayThemes folder.");
			return FS_TW_ACT_TOAST;
		}
		if (tw_pt_in(mx, my, x + w - 122.0f * sc, y + 6.0f * sc, 110.0f * sc, tab_h))
		{
			return FS_TW_ACT_RESCAN_THEMES;
		}
		if (ov_themes && ov_themes->count > 0)
		{
			float rh = floorf(46.0f * sc), rgap = floorf(6.0f * sc);
			int max_r = (int)(body_h / (rh + rgap));
			int start = st->scroll_offset;
			if (start >= ov_themes->count) start = 0;
			for (i = start; i < ov_themes->count && (i - start) < max_r; i++)
			{
				float ry = body_y + (float)(i - start) * (rh + rgap);
				if (tw_pt_in(mx, my, x + w - 122.0f * sc, ry + 9.0f * sc, 98.0f * sc, rh - 18.0f * sc))
				{
					if (out_theme_folder) snprintf(out_theme_folder, folder_cap, "%s", ov_themes->items[i].folder);
					return FS_TW_ACT_APPLY_THEME;
				}
			}
		}
	}
	else
	{
		float row_h = floorf(28.0f * sc), gap = floorf(6.0f * sc);
#ifdef _WIN32
		if (tw_pt_in(mx, my, x + w - 538.0f * sc, y + 6.0f * sc, 170.0f * sc, tab_h))
		{
			st->sub_is_faberce = st->sub_is_faberce ? 0 : 1;
			st->sub_ui_map[0] = '\0';
			snprintf(st->status_msg, sizeof(st->status_msg),
				st->sub_is_faberce
					? "Mode: FaberCE UI Theme Pack (<= 128 MB, auto-bundles linked custom ui.map)."
					: "Mode: FaberOnline Overlay Theme (<= 15 MB, .toml/.png/.ttf/.otf/.txt/.md).");
			st->status_ok = 1;
			return FS_TW_ACT_NONE;
		}
		if (tw_pt_in(mx, my, x + w - 360.0f * sc, y + 6.0f * sc, 174.0f * sc, tab_h))
		{
			tw_package_active_theme_zip(st, ov_themes);
			return FS_TW_ACT_NONE;
		}
		if (tw_pt_in(mx, my, x + w - 178.0f * sc, y + 6.0f * sc, 166.0f * sc, tab_h))
		{
			tw_pick_local_zip(st);
			return FS_TW_ACT_NONE;
		}
#endif
		for (i = 0; i < 7; i++)
		{
			float ry = body_y + (float)i * (row_h + gap);
			if (tw_pt_in(mx, my, x + 152.0f * sc, ry, w - 170.0f * sc, row_h))
			{
				st->sub_focus = i + 1;
				return FS_TW_ACT_NONE;
			}
		}
		if (tw_pt_in(mx, my, x + 152.0f * sc, body_y + 7.0f * (row_h + gap) + 4.0f * sc, 216.0f * sc, 30.0f * sc))
		{
			tw_submit_async(st, live);
			return FS_TW_ACT_NONE;
		}
		st->sub_focus = 0;
	}
	return FS_TW_ACT_NONE;
}

int fs_theme_workshop_text_active(const struct fs_theme_workshop_state *st)
{
	return (st && st->tab == FS_TW_TAB_SUBMIT && st->sub_focus >= 1 && st->sub_focus <= 7);
}

static void tw_focus_buf(struct fs_theme_workshop_state *st, char **out_buf, size_t *out_cap)
{
	*out_buf = NULL;
	*out_cap = 0;
	if (!st) return;
	if (st->sub_focus == 1) { *out_buf = st->sub_theme_id; *out_cap = sizeof(st->sub_theme_id); }
	else if (st->sub_focus == 2) { *out_buf = st->sub_title; *out_cap = sizeof(st->sub_title); }
	else if (st->sub_focus == 3) { *out_buf = st->sub_version; *out_cap = sizeof(st->sub_version); }
	else if (st->sub_focus == 4) { *out_buf = st->sub_url; *out_cap = sizeof(st->sub_url); }
	else if (st->sub_focus == 5) { *out_buf = st->sub_sha256; *out_cap = sizeof(st->sub_sha256); }
	else if (st->sub_focus == 6) { *out_buf = st->sub_size_str; *out_cap = sizeof(st->sub_size_str); }
	else if (st->sub_focus == 7) { *out_buf = st->sub_desc; *out_cap = sizeof(st->sub_desc); }
}

void fs_theme_workshop_handle_text(struct fs_theme_workshop_state *st, const char *text)
{
	char *buf;
	size_t cap, len;
	if (!fs_theme_workshop_text_active(st) || !text || !text[0]) return;
	tw_focus_buf(st, &buf, &cap);
	if (!buf || cap < 2) return;
	len = strlen(buf);
	while (*text && len + 1 < cap)
	{
		unsigned char c = (unsigned char)*text++;
		if (st->sub_focus == 6)
		{
			if (c >= '0' && c <= '9') buf[len++] = (char)c;
		}
		else if (c >= 32 && c < 127)
		{
			buf[len++] = (char)c;
		}
	}
	buf[len] = '\0';
}

void fs_theme_workshop_handle_backspace(struct fs_theme_workshop_state *st)
{
	char *buf;
	size_t cap, len;
	if (!fs_theme_workshop_text_active(st)) return;
	tw_focus_buf(st, &buf, &cap);
	if (!buf) return;
	len = strlen(buf);
	if (len > 0) buf[len - 1] = '\0';
}

void fs_theme_workshop_handle_tab(struct fs_theme_workshop_state *st)
{
	if (!st || st->tab != FS_TW_TAB_SUBMIT) return;
	st->sub_focus = (st->sub_focus % 7) + 1;
}

void fs_theme_workshop_handle_paste(struct fs_theme_workshop_state *st, const char *clip)
{
	if (clip && clip[0]) fs_theme_workshop_handle_text(st, clip);
}

void fs_theme_workshop_handle_wheel(struct fs_theme_workshop_state *st, int wheel_y)
{
	if (!st) return;
	st->scroll_offset -= wheel_y;
	if (st->scroll_offset < 0) st->scroll_offset = 0;
}
