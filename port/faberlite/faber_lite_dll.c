/*
 * FABER_LITE_DLL.C
 *
 * Centralized FaberOnlineLite.dll runtime owned by the FaberOnline repository.
 * Loaded dynamically by standalone branch-offs (FaberCE, OpenForge, future forks)
 * via port/faberlite_sdk/faber_lite_loader.{h,c}.
 *
 * Features:
 * - Shared per-user %LOCALAPPDATA%\FaberOnline\ store (device_identity.txt,
 *   account_session.txt, cosmetics_cache\, runtime\FaberOnlineLite.dll)
 * - Ed25519 + HMAC-SHA256 device auth & 6-digit hardware recovery code generation
 * - On-demand cosmetic caching (emblems_fg/bg_atlas.png + individual np_<id>.png only)
 * - Optional login: offline/unsigned runs cost 0 network bytes and never nag
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <bcrypt.h>

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "faber_lite_internal.h"
#include "../linux/src/sha256.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"

struct fl_state g_fl;

/* Auth and crypto helpers. */

static void fl_ensure_dirs(void)
{
	char base[MAX_PATH];
	if (GetEnvironmentVariableA("LOCALAPPDATA", base, sizeof(base)) > 0)
		snprintf(g_fl.user_root, sizeof(g_fl.user_root), "%s\\FaberOnline", base);
	else
		snprintf(g_fl.user_root, sizeof(g_fl.user_root), "FaberOnline_data");

	snprintf(g_fl.cache_dir, sizeof(g_fl.cache_dir), "%s\\cosmetics_cache", g_fl.user_root);
	snprintf(g_fl.runtime_dir, sizeof(g_fl.runtime_dir), "%s\\runtime", g_fl.user_root);
	CreateDirectoryA(g_fl.user_root, NULL);
	CreateDirectoryA(g_fl.cache_dir, NULL);
	CreateDirectoryA(g_fl.runtime_dir, NULL);
}

static void fl_purge_stale_cosmetics_cache(void)
{
	char ver_path[MAX_PATH], cur_ver[32] = "";
	FILE *fp;
	WIN32_FIND_DATAA fd;
	HANDLE hFind;
	char pat[MAX_PATH], delp[MAX_PATH];

	snprintf(ver_path, sizeof(ver_path), "%s\\cache_version.txt", g_fl.cache_dir);
	fp = fopen(ver_path, "r");
	if (fp)
	{
		if (fgets(cur_ver, sizeof(cur_ver), fp))
		{
			size_t ln = strlen(cur_ver);
			while (ln > 0 && (cur_ver[ln - 1] == '\r' || cur_ver[ln - 1] == '\n'))
				cur_ver[--ln] = '\0';
		}
		fclose(fp);
	}
	if (strcmp(cur_ver, FL_VERSION_STR) == 0)
		return;

	snprintf(pat, sizeof(pat), "%s\\*.png", g_fl.cache_dir);
	hFind = FindFirstFileA(pat, &fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				snprintf(delp, sizeof(delp), "%s\\%s", g_fl.cache_dir, fd.cFileName);
				DeleteFileA(delp);
			}
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}

	fp = fopen(ver_path, "w");
	if (fp)
	{
		fprintf(fp, "%s\n", FL_VERSION_STR);
		fclose(fp);
	}
}

static void fl_to_hex(const unsigned char *in, size_t n, char *out, int upper)
{
	const char *hx = upper ? "0123456789ABCDEF" : "0123456789abcdef";
	size_t i;
	for (i = 0; i < n; i++)
	{
		out[i * 2] = hx[(in[i] >> 4) & 0xF];
		out[i * 2 + 1] = hx[in[i] & 0xF];
	}
	out[n * 2] = '\0';
}

static void fl_sha256(const void *data, size_t len, unsigned char out[32])
{
	struct sha256 ctx;
	sha256_begin(&ctx);
	if (data && len > 0)
		sha256_add(&ctx, data, (int)len);
	sha256_end(&ctx, out);
}

static void fl_hmac_sha256_hex(const void *key, size_t klen, const void *data, size_t dlen, char out[65])
{
	unsigned char kp[64], ip[64], op[64], inner[32], dig[32];
	struct sha256 ctx;
	size_t i;

	memset(kp, 0, sizeof(kp));
	if (key && klen > 64)
		fl_sha256(key, klen, kp);
	else if (key && klen > 0)
		memcpy(kp, key, klen);
	for (i = 0; i < 64; i++)
	{
		ip[i] = (unsigned char)(kp[i] ^ 0x36u);
		op[i] = (unsigned char)(kp[i] ^ 0x5cu);
	}
	sha256_begin(&ctx);
	sha256_add(&ctx, ip, 64);
	if (data && dlen > 0) sha256_add(&ctx, data, (int)dlen);
	sha256_end(&ctx, inner);

	sha256_begin(&ctx);
	sha256_add(&ctx, op, 64);
	sha256_add(&ctx, inner, 32);
	sha256_end(&ctx, dig);
	fl_to_hex(dig, 32, out, 0);
}

static unsigned long fl_fnv1a(unsigned long h, const void *data, size_t len)
{
	const unsigned char *p = (const unsigned char *)data;
	size_t i;
	for (i = 0; i < len; i++)
	{
		h ^= (unsigned long)p[i];
		h *= 16777619UL;
	}
	return h;
}

static int fl_read_hw_source(char *out, size_t cap)
{
	DWORD tsz = GetSystemFirmwareTable('RSMB', 0, NULL, 0);
	HKEY key;
	if (!out || cap < 33) return 0;
	out[0] = '\0';
	if (tsz > 8 && tsz < 1024 * 1024)
	{
		BYTE *tbl = (BYTE *)malloc(tsz);
		if (tbl && GetSystemFirmwareTable('RSMB', 0, tbl, tsz) == tsz)
		{
			DWORD len = *(DWORD *)(tbl + 4);
			BYTE *st = tbl + 8;
			BYTE *end = tbl + 8 + (len < tsz - 8 ? len : tsz - 8);
			while (st + 4 <= end && st[1] >= 4 && st[1] <= end - st)
			{
				BYTE *strs = st + st[1];
				if (st[0] == 1 && st[1] >= 0x18)
				{
					BYTE *uuid = st + 8;
					int z = 1, o = 1, i;
					for (i = 0; i < 16; i++) { z &= (uuid[i] == 0); o &= (uuid[i] == 0xFF); }
					if (!z && !o)
					{
						for (i = 0; i < 16; i++) snprintf(out + i * 2, 3, "%02x", uuid[i]);
						free(tbl);
						return 1;
					}
					break;
				}
				if (st[0] == 127) break;
				while (strs + 1 < end && (strs[0] || strs[1])) strs++;
				st = strs + 2;
			}
		}
		free(tbl);
	}
	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
	{
		DWORD tp = 0, sz = (DWORD)(cap - 1);
		LONG rc = RegQueryValueExA(key, "MachineGuid", NULL, &tp, (BYTE *)out, &sz);
		RegCloseKey(key);
		if (rc == ERROR_SUCCESS && tp == REG_SZ && out[0])
		{
			out[cap - 1] = '\0';
			return 1;
		}
	}
	return 0;
}

static void fl_load_or_derive_identity(void)
{
	char path[MAX_PATH], src[256], dig[65], hw[33];
	const char *env_id = getenv("HALO_FABER_IDENTITY_FILE");
	FILE *fp;

	if (env_id && env_id[0]) snprintf(path, sizeof(path), "%s", env_id);
	else snprintf(path, sizeof(path), "%s\\device_identity.txt", g_fl.user_root);

	fp = fopen(path, "r");
	if (fp)
	{
		char pid[24] = "", key[40] = "";
		if (fscanf(fp, "%16[^:\r\n]:%32[^\r\n]", pid, key) == 2 && strlen(pid) >= 8 && strlen(key) >= 16)
		{
			snprintf(g_fl.player_id, sizeof(g_fl.player_id), "%s", pid);
			snprintf(g_fl.stats_key, sizeof(g_fl.stats_key), "%s", key);
			fclose(fp);
			return;
		}
		fclose(fp);
	}

	if (fl_read_hw_source(src, sizeof(src)))
	{
		unsigned long h1 = 2166136261UL ^ 0xA5A5A5A5UL;
		unsigned long h2 = 2166136261UL ^ 0x9E3779B9UL;
		unsigned long h3 = 2166136261UL ^ 0x85EBCA6BUL;
		unsigned long h4 = 2166136261UL ^ 0xC2B2AE35UL;
		fl_hmac_sha256_hex("halo-ce-universal hardware id v1", 32, src, strlen(src), dig);
		memcpy(hw, dig, 32);
		hw[32] = '\0';
		h1 = fl_fnv1a(h1, hw, 32);
		h2 = fl_fnv1a(h2, hw, 16);
		h3 = fl_fnv1a(h3, hw + 16, 16);
		h4 = fl_fnv1a(h4, &h1, sizeof(h1));
		h4 = fl_fnv1a(h4, &h2, sizeof(h2));
		snprintf(g_fl.stats_key, sizeof(g_fl.stats_key), "%08lX%08lX%08lX%08lX", h1, h2, h3, h4);
		snprintf(g_fl.player_id, sizeof(g_fl.player_id), "%08lX%08lX", h1 ^ h3, h2 ^ h4);
	}
	else
	{
		unsigned char rnd[24];
		memset(rnd, 0, sizeof(rnd));
		BCryptGenRandom(NULL, rnd, sizeof(rnd), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
		fl_to_hex(rnd, 8, g_fl.player_id, 1);
		fl_to_hex(rnd + 8, 16, g_fl.stats_key, 1);
	}
	fp = fopen(path, "w");
	if (fp)
	{
		fprintf(fp, "%s:%s\n", g_fl.player_id, g_fl.stats_key);
		fclose(fp);
	}
}

static int fl_pin_int(int v, int lo, int hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static void fl_set_cosmetics_defaults(void)
{
	g_fl.fg = 0;
	g_fl.bg = 1;
	g_fl.secondary_layer = 1;
	g_fl.primary_color = 11;
	g_fl.secondary_color = 0;
	g_fl.background_color = 3;
	g_fl.nameplate = 0;
	g_fl.country_idx = 0;
	g_fl.clan_tag[0] = '\0';
	snprintf(g_fl.armor_line, sizeof(g_fl.armor_line), "0:0:0:11:0:4:0:0:0:0:0:0:0:0");
	g_fl.visor_style = 0;
	g_fl.armor_fx = 0;
	g_fl.weapon_skin = 0;
	g_fl.armor_skin = 0;
	g_fl.visor_enabled = 1;
	g_fl.armor_fx_enabled = 1;
	g_fl.weapon_skins_enabled = 1;
	g_fl.armor_skins_enabled = 1;
	g_fl.np_display = 1;
	g_fl.np_corner = 0;
	g_fl.cosmetics_rev = 0;
}

static void fl_write_cosmetics_file_atomic(const char *path)
{
	char tmp[MAX_PATH];
	FILE *fp;
	if (!path || !path[0]) return;
	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	fp = fopen(tmp, "wb");
	if (!fp) return;
	fprintf(fp, "EMBLEM:%d:%d:%d:%d:%d:%d:%d\n",
		fl_pin_int(g_fl.fg, 0, 195), fl_pin_int(g_fl.bg, 0, 15), g_fl.secondary_layer ? 1 : 0,
		fl_pin_int(g_fl.primary_color, 0, 17), fl_pin_int(g_fl.secondary_color, 0, 17),
		fl_pin_int(g_fl.background_color, 0, 17), fl_pin_int(g_fl.nameplate, 0, 511));
	fprintf(fp, "ARMOR:%s\n", g_fl.armor_line[0] ? g_fl.armor_line : "0:0:0:11:0:4:0:0:0:0:0:0:0:0");
	fprintf(fp, "VISOR_STYLE:%d\n", fl_pin_int(g_fl.visor_style, 0, 15));
	fprintf(fp, "FX_ID:%d\n", fl_pin_int(g_fl.armor_fx, 0, 15));
	fprintf(fp, "WSKIN_ID:%d\n", fl_pin_int(g_fl.weapon_skin, 0, 15));
	fprintf(fp, "ASKIN_ID:%d\n", fl_pin_int(g_fl.armor_skin, 0, 15));
	fprintf(fp, "VISOR_ENABLED:%d\n", g_fl.visor_enabled ? 1 : 0);
	fprintf(fp, "FX_ENABLED:%d\n", g_fl.armor_fx_enabled ? 1 : 0);
	fprintf(fp, "WSKIN_ENABLED:%d\n", g_fl.weapon_skins_enabled ? 1 : 0);
	fprintf(fp, "ASKIN_ENABLED:%d\n", g_fl.armor_skins_enabled ? 1 : 0);
	fprintf(fp, "COUNTRY:%d\n", fl_pin_int(g_fl.country_idx, 0, 23));
	fprintf(fp, "CLAN:%s\n", g_fl.clan_tag);
	fprintf(fp, "NAMEPLATE_DISPLAY:%d\n", g_fl.np_display ? 1 : 0);
	fprintf(fp, "NAMEPLATE_CORNER:%d\n", fl_pin_int(g_fl.np_corner, 0, 3));
	fprintf(fp, "COSMETICS_REV:%lld\n", g_fl.cosmetics_rev);
	fflush(fp);
	fclose(fp);
	if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING))
		remove(tmp);
}

static void fl_save_cosmetics_local_cache(void)
{
	char path[MAX_PATH];
	const char *env_cos = getenv("HALO_FABER_COSMETICS_FILE");
	if (g_fl.user_root[0])
	{
		snprintf(path, sizeof(path), "%s\\cosmetics.txt", g_fl.user_root);
		fl_write_cosmetics_file_atomic(path);
	}
	if (env_cos && env_cos[0] && (!g_fl.user_root[0] || _stricmp(env_cos, path) != 0))
		fl_write_cosmetics_file_atomic(env_cos);
}

static int fl_load_cosmetics_local(int *out_changed)
{
	const char *env_cos = getenv("HALO_FABER_COSMETICS_FILE");
	char shared_path[MAX_PATH];
	const char *use_path = NULL;
	WIN32_FILE_ATTRIBUTE_DATA fa;
	ULONGLONG mtime = 0;
	FILE *fp;
	char line[256];
	int prev_fg, prev_bg, prev_sec, prev_c1, prev_c2, prev_c3, prev_np, prev_ctry, prev_vs, prev_fx, prev_ve, prev_fxe;
	int prev_ws, prev_as, prev_wse, prev_ase;
	char prev_clan[8], prev_armor[128];

	if (out_changed) *out_changed = 0;
	if (!g_fl.user_root[0]) return 0;

	if (env_cos && env_cos[0] && GetFileAttributesExA(env_cos, GetFileExInfoStandard, &fa))
		use_path = env_cos;
	else
	{
		snprintf(shared_path, sizeof(shared_path), "%s\\cosmetics.txt", g_fl.user_root);
		if (GetFileAttributesExA(shared_path, GetFileExInfoStandard, &fa))
			use_path = shared_path;
	}
	if (!use_path) return 0;

	mtime = ((ULONGLONG)fa.ftLastWriteTime.dwHighDateTime << 32) | (ULONGLONG)fa.ftLastWriteTime.dwLowDateTime;
	if (g_fl.has_cosmetics && mtime == g_fl.cosmetics_mtime)
		return 1;

	fp = fopen(use_path, "r");
	if (!fp) return 0;

	prev_fg = g_fl.fg;
	prev_bg = g_fl.bg;
	prev_sec = g_fl.secondary_layer;
	prev_c1 = g_fl.primary_color;
	prev_c2 = g_fl.secondary_color;
	prev_c3 = g_fl.background_color;
	prev_np = g_fl.nameplate;
	prev_ctry = g_fl.country_idx;
	prev_vs = g_fl.visor_style;
	prev_fx = g_fl.armor_fx;
	prev_ws = g_fl.weapon_skin;
	prev_as = g_fl.armor_skin;
	prev_ve = g_fl.visor_enabled;
	prev_fxe = g_fl.armor_fx_enabled;
	prev_wse = g_fl.weapon_skins_enabled;
	prev_ase = g_fl.armor_skins_enabled;
	snprintf(prev_clan, sizeof(prev_clan), "%s", g_fl.clan_tag);
	snprintf(prev_armor, sizeof(prev_armor), "%s", g_fl.armor_line);

	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "EMBLEM:", 7) == 0)
		{
			int fg = 0, bg = 1, sec = 1, c1 = 11, c2 = 0, c3 = 3, np = 0;
			if (sscanf(line + 7, "%d:%d:%d:%d:%d:%d:%d", &fg, &bg, &sec, &c1, &c2, &c3, &np) >= 6)
			{
				g_fl.fg = fl_pin_int(fg, 0, 195);
				g_fl.bg = fl_pin_int(bg, 0, 15);
				g_fl.secondary_layer = sec ? 1 : 0;
				g_fl.primary_color = fl_pin_int(c1, 0, 17);
				g_fl.secondary_color = fl_pin_int(c2, 0, 17);
				g_fl.background_color = fl_pin_int(c3, 0, 17);
				g_fl.nameplate = fl_pin_int(np, 0, 511);
			}
		}
		else if (strncmp(line, "ARMOR:", 6) == 0 && line[6])
		{
			snprintf(g_fl.armor_line, sizeof(g_fl.armor_line), "%s", line + 6);
		}
		else if (strncmp(line, "VISOR_STYLE:", 12) == 0)
		{
			int vs = 0;
			if (sscanf(line + 12, "%d", &vs) == 1)
				g_fl.visor_style = fl_pin_int(vs, 0, 15);
		}
		else if (strncmp(line, "FX_ID:", 6) == 0)
		{
			int fx = 0;
			if (sscanf(line + 6, "%d", &fx) == 1)
				g_fl.armor_fx = fl_pin_int(fx, 0, 15);
		}
		else if (strncmp(line, "VISOR_ENABLED:", 14) == 0)
		{
			g_fl.visor_enabled = atoi(line + 14) ? 1 : 0;
		}
		else if (strncmp(line, "FX_ENABLED:", 11) == 0)
		{
			g_fl.armor_fx_enabled = atoi(line + 11) ? 1 : 0;
		}
		else if (strncmp(line, "WSKIN_ID:", 9) == 0)
		{
			int ws = 0;
			if (sscanf(line + 9, "%d", &ws) == 1)
				g_fl.weapon_skin = fl_pin_int(ws, 0, 15);
		}
		else if (strncmp(line, "ASKIN_ID:", 9) == 0)
		{
			int as = 0;
			if (sscanf(line + 9, "%d", &as) == 1)
				g_fl.armor_skin = fl_pin_int(as, 0, 15);
		}
		else if (strncmp(line, "WSKIN_ENABLED:", 14) == 0)
		{
			g_fl.weapon_skins_enabled = atoi(line + 14) ? 1 : 0;
		}
		else if (strncmp(line, "ASKIN_ENABLED:", 14) == 0)
		{
			g_fl.armor_skins_enabled = atoi(line + 14) ? 1 : 0;
		}
		else if (strncmp(line, "COUNTRY:", 8) == 0)
		{
			int ci = 0;
			if (sscanf(line + 8, "%d", &ci) == 1) g_fl.country_idx = fl_pin_int(ci, 0, 23);
		}
		else if (strncmp(line, "CLAN:", 5) == 0)
		{
			snprintf(g_fl.clan_tag, sizeof(g_fl.clan_tag), "%s", line + 5);
		}
		else if (strncmp(line, "NAMEPLATE_DISPLAY:", 18) == 0)
		{
			g_fl.np_display = atoi(line + 18) ? 1 : 0;
		}
		else if (strncmp(line, "NAMEPLATE_CORNER:", 17) == 0)
		{
			g_fl.np_corner = fl_pin_int(atoi(line + 17), 0, 3);
		}
		else if (strncmp(line, "COSMETICS_REV:", 14) == 0)
		{
			long long rv = _strtoi64(line + 14, NULL, 10);
			if (rv > 0) g_fl.cosmetics_rev = rv;
		}
	}
	fclose(fp);

	g_fl.has_cosmetics = 1;
	g_fl.cosmetics_mtime = mtime;
	if (out_changed)
	{
		if (prev_fg != g_fl.fg || prev_bg != g_fl.bg || prev_sec != g_fl.secondary_layer ||
			prev_c1 != g_fl.primary_color || prev_c2 != g_fl.secondary_color ||
			prev_c3 != g_fl.background_color || prev_np != g_fl.nameplate ||
			prev_ctry != g_fl.country_idx || prev_vs != g_fl.visor_style ||
			prev_fx != g_fl.armor_fx || prev_ws != g_fl.weapon_skin || prev_as != g_fl.armor_skin ||
			prev_ve != g_fl.visor_enabled || prev_fxe != g_fl.armor_fx_enabled ||
			prev_wse != g_fl.weapon_skins_enabled || prev_ase != g_fl.armor_skins_enabled ||
			strcmp(prev_clan, g_fl.clan_tag) != 0 ||
			strcmp(prev_armor, g_fl.armor_line) != 0)
		{
			*out_changed = 1;
		}
	}
	return 1;
}

static void fl_load_session(void)
{
	char path[MAX_PATH], line[256];
	FILE *fp;
	g_fl.signed_in = 0;
	g_fl.session_token[0] = '\0';
	g_fl.primary_device_id[0] = '\0';
	snprintf(path, sizeof(path), "%s\\account_session.txt", g_fl.user_root);
	fp = fopen(path, "r");
	if (!fp) return;
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "token=", 6) == 0) snprintf(g_fl.session_token, sizeof(g_fl.session_token), "%s", line + 6);
		else if (strncmp(line, "user_id=", 8) == 0) snprintf(g_fl.user_id, sizeof(g_fl.user_id), "%s", line + 8);
		else if (strncmp(line, "username=", 9) == 0) snprintf(g_fl.username, sizeof(g_fl.username), "%s", line + 9);
		else if (strncmp(line, "profile_name=", 13) == 0) snprintf(g_fl.profile_name, sizeof(g_fl.profile_name), "%s", line + 13);
		else if (strncmp(line, "primary_device_id=", 18) == 0) snprintf(g_fl.primary_device_id, sizeof(g_fl.primary_device_id), "%s", line + 18);
	}
	fclose(fp);
	if (g_fl.session_token[0])
		g_fl.signed_in = 1;
	if (g_fl.profile_name[0])
		snprintf(g_fl.gamertag, sizeof(g_fl.gamertag), "%s", g_fl.profile_name);
}

void fl_core_reload_session(void)
{
	if (!g_fl.lock_ready) return;
	EnterCriticalSection(&g_fl.lock);
	fl_load_session();
	LeaveCriticalSection(&g_fl.lock);
}

int fl_core_http_req(
	const char *method,
	const char *path,
	const char *headers_a,
	const char *body,
	char *out_buf,
	size_t out_cap)
{
	wchar_t wmeth[16], wpath[512], whdr[1536], ua[96];
	HINTERNET ses = NULL, con = NULL, req = NULL;
	DWORD blen = body ? (DWORD)strlen(body) : 0;
	DWORD total = 0, avail = 0, got = 0;
	BOOL ok = FALSE;

	MultiByteToWideChar(CP_UTF8, 0, method, -1, wmeth, 16);
	MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 512);
	_snwprintf(ua, 96, L"FaberOnlineLite/%S", FL_VERSION_STR);
	if (headers_a && headers_a[0])
		MultiByteToWideChar(CP_UTF8, 0, headers_a, -1, whdr, 1536);

	ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 5000, 7000, 10000);
	con = WinHttpConnect(ses, FL_HOST_W, INTERNET_DEFAULT_HTTPS_PORT, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	req = WinHttpOpenRequest(con, wmeth, wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	if (req)
	{
		ok = WinHttpSendRequest(
			req,
			(headers_a && headers_a[0]) ? whdr : WINHTTP_NO_ADDITIONAL_HEADERS,
			(headers_a && headers_a[0]) ? (DWORD)-1L : 0,
			(LPVOID)body, blen, blen, 0);
		if (ok) ok = WinHttpReceiveResponse(req, NULL);
		if (ok && out_buf && out_cap > 1)
		{
			while (WinHttpQueryDataAvailable(req, &avail) && avail > 0 && total + 1 < (DWORD)out_cap)
			{
				DWORD want = avail;
				if (total + want >= (DWORD)out_cap) want = (DWORD)out_cap - 1 - total;
				if (!WinHttpReadData(req, out_buf + total, want, &got) || got == 0) break;
				total += got;
			}
			out_buf[total] = '\0';
		}
		WinHttpCloseHandle(req);
	}
	WinHttpCloseHandle(con);
	WinHttpCloseHandle(ses);
	return ok ? 1 : 0;
}

static int fl_is_valid_png_file(const char *path)
{
	static const unsigned char k_sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	unsigned char hdr[8];
	FILE *fp;
	size_t nr;
	if (!path || !path[0]) return 0;
	fp = fopen(path, "rb");
	if (!fp) return 0;
	nr = fread(hdr, 1, sizeof(hdr), fp);
	fclose(fp);
	return (nr == sizeof(hdr) && memcmp(hdr, k_sig, sizeof(hdr)) == 0) ? 1 : 0;
}

static int fl_ends_with_ci(const char *s, const char *suf)
{
	size_t ls, lu;
	if (!s || !suf) return 0;
	ls = strlen(s);
	lu = strlen(suf);
	if (ls < lu) return 0;
	return _stricmp(s + ls - lu, suf) == 0;
}

static int fl_download_file(const char *path_on_host, const char *dest_file)
{
	wchar_t wpath[512], ua[96];
	HINTERNET ses = NULL, con = NULL, req = NULL;
	DWORD status = 0, ssz = sizeof(status), avail = 0, got = 0;
	char tmp[MAX_PATH];
	FILE *fp;
	uint8_t buf[16384];
	int ok = 0;

	MultiByteToWideChar(CP_UTF8, 0, path_on_host, -1, wpath, 512);
	_snwprintf(ua, 96, L"FaberOnlineLite/%S", FL_VERSION_STR);
	ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 6000, 8000, 12000);
	con = WinHttpConnect(ses, FL_HOST_W, INTERNET_DEFAULT_HTTPS_PORT, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	req = WinHttpOpenRequest(con, L"GET", wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
		WinHttpReceiveResponse(req, NULL))
	{
		WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
			WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
		if (status >= 200 && status < 300)
		{
			snprintf(tmp, sizeof(tmp), "%s.part", dest_file);
			fp = fopen(tmp, "wb");
			if (fp)
			{
				ok = 1;
				while (WinHttpQueryDataAvailable(req, &avail) && avail > 0)
				{
					DWORD want = avail > sizeof(buf) ? (DWORD)sizeof(buf) : avail;
					if (!WinHttpReadData(req, buf, want, &got) || got == 0) { ok = 0; break; }
					if (fwrite(buf, 1, got, fp) != got) { ok = 0; break; }
				}
				fclose(fp);
				if (ok && fl_ends_with_ci(dest_file, ".png") && !fl_is_valid_png_file(tmp))
					ok = 0;
				if (ok)
				{
					MoveFileExA(tmp, dest_file, MOVEFILE_REPLACE_EXISTING);
				}
				else
				{
					remove(tmp);
				}
			}
		}
	}
	if (req) WinHttpCloseHandle(req);
	WinHttpCloseHandle(con);
	WinHttpCloseHandle(ses);
	return ok;
}

void fl_core_build_signed_headers_ex(
	const char *method,
	const char *api_path,
	const char *body,
	char *out_hdrs,
	size_t cap)
{
	char pre[96], enroll[65], bhex[65], sig[65], phex[65], ehex[129], canon[512], auth_line[160];
	unsigned char eraw[32], seed[32], sk[64], pk[32], edsig[64], bh[32];
	long ts = (long)time(NULL);
	const char *b = body ? body : "";
	const char *m = (method && method[0]) ? method : "POST";

	snprintf(pre, sizeof(pre), "faber_auth_v1:%s", g_fl.stats_key);
	fl_sha256(pre, strlen(pre), eraw);
	fl_to_hex(eraw, 32, enroll, 0);

	snprintf(pre, sizeof(pre), "faber_ed25519_v1:%s", g_fl.stats_key);
	fl_sha256(pre, strlen(pre), seed);
	crypto_ed25519_key_pair(sk, pk, seed);
	memset(seed, 0, sizeof(seed));
	fl_to_hex(pk, 32, phex, 0);

	fl_sha256(b, strlen(b), bh);
	fl_to_hex(bh, 32, bhex, 0);
	snprintf(canon, sizeof(canon), "%s\n%s\n%ld\n%s\n%s", m, api_path, ts, g_fl.player_id, bhex);
	fl_hmac_sha256_hex(enroll, strlen(enroll), canon, strlen(canon), sig);
	crypto_ed25519_sign(edsig, sk, (const unsigned char *)canon, strlen(canon));
	memset(sk, 0, sizeof(sk));
	fl_to_hex(edsig, 64, ehex, 0);

	if (g_fl.session_token[0])
		snprintf(auth_line, sizeof(auth_line), "Authorization: Bearer %s\r\n", g_fl.session_token);
	else
		auth_line[0] = '\0';

	snprintf(out_hdrs, cap,
		"Content-Type: application/json; charset=utf-8\r\n"
		"%s"
		"X-Faber-Client: %s-lite/%s\r\n"
		"X-Faber-Player: %s\r\n"
		"X-Faber-Ts: %ld\r\n"
		"X-Faber-Enroll: %s\r\n"
		"X-Faber-Sig: %s\r\n"
		"X-Faber-PubKey: ed25519:%s\r\n"
		"X-Faber-EdSig: %s\r\n",
		auth_line,
		g_fl.game_id[0] ? g_fl.game_id : "halo", g_fl.app_ver[0] ? g_fl.app_ver : "1.0",
		g_fl.player_id, ts, enroll, sig, phex, ehex);
}

void fl_core_build_signed_headers(const char *api_path, const char *body, char *out_hdrs, size_t cap)
{
	fl_core_build_signed_headers_ex("POST", api_path, body, out_hdrs, cap);
}

void fl_core_json_escape(const char *src, char *dst, size_t cap)
{
	size_t o = 0;
	if (!dst || cap == 0) return;
	if (!src) { dst[0] = '\0'; return; }
	while (*src && o + 2 < cap)
	{
		unsigned char c = (unsigned char)*src++;
		if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; }
		else if (c == '\n') { dst[o++] = '\\'; dst[o++] = 'n'; }
		else if (c == '\r') { /* skip */ }
		else if (c == '\t') { dst[o++] = ' '; }
		else if (c >= 0x20) { dst[o++] = (char)c; }
	}
	dst[o] = '\0';
}

int fl_core_extract_json_str(const char *hay, const char *key, char *out, size_t cap)
{
	char pat[64];
	const char *p;
	size_t o = 0;
	if (out && cap > 0) out[0] = '\0';
	if (!hay || !key || !out || cap == 0) return 0;
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = strstr(hay, pat);
	if (!p) return 0;
	p += strlen(pat);
	while (*p && (*p == ' ' || *p == ':')) p++;
	if (*p != '"') return 0;
	p++;
	while (*p && *p != '"' && o + 1 < cap)
	{
		if (*p == '\\' && p[1]) p++;
		out[o++] = *p++;
	}
	out[o] = '\0';
	return out[0] ? 1 : 0;
}

int fl_core_extract_json_int(const char *hay, const char *key, int *out_val)
{
	char pat[64];
	const char *p;
	if (out_val) *out_val = 0;
	if (!hay || !key) return 0;
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = strstr(hay, pat);
	if (!p) return 0;
	p += strlen(pat);
	while (*p && (*p == ' ' || *p == ':')) p++;
	if (!(*p == '-' || isdigit((unsigned char)*p))) return 0;
	if (out_val) *out_val = atoi(p);
	return 1;
}

static int fl_core_extract_json_ll(const char *hay, const char *key, long long *out_val)
{
	char pat[64];
	const char *p;
	if (out_val) *out_val = 0;
	if (!hay || !key) return 0;
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = strstr(hay, pat);
	if (!p) return 0;
	p += strlen(pat);
	while (*p && (*p == ' ' || *p == ':')) p++;
	if (!(*p == '-' || isdigit((unsigned char)*p))) return 0;
	if (out_val) *out_val = _strtoi64(p, NULL, 10);
	return 1;
}

int fl_core_save_session(const char *token, const char *user_id, const char *username, const char *profile_name)
{
	char path[MAX_PATH];
	FILE *fp;
	if (!token || !token[0]) return 0;
	EnterCriticalSection(&g_fl.lock);
	snprintf(g_fl.session_token, sizeof(g_fl.session_token), "%s", token);
	if (user_id) snprintf(g_fl.user_id, sizeof(g_fl.user_id), "%s", user_id);
	if (username) snprintf(g_fl.username, sizeof(g_fl.username), "%s", username);
	if (profile_name && profile_name[0])
	{
		snprintf(g_fl.profile_name, sizeof(g_fl.profile_name), "%s", profile_name);
		snprintf(g_fl.gamertag, sizeof(g_fl.gamertag), "%s", profile_name);
	}
	g_fl.signed_in = 1;
	snprintf(path, sizeof(path), "%s\\account_session.txt", g_fl.user_root);
	fp = fopen(path, "w");
	if (fp)
	{
		fprintf(fp, "token=%s\nuser_id=%s\nusername=%s\nprofile_name=%s\nprimary_device_id=%s\n",
			g_fl.session_token, g_fl.user_id, g_fl.username, g_fl.profile_name,
			g_fl.primary_device_id[0] ? g_fl.primary_device_id : g_fl.player_id);
		fclose(fp);
	}
	LeaveCriticalSection(&g_fl.lock);
	if (g_fl.cb.on_cosmetics_updated)
		g_fl.cb.on_cosmetics_updated();
	return 1;
}

static volatile long s_cloud_cos_busy = 0;
static volatile long s_shutting_down = 0;
static HANDLE s_cloud_thread = NULL;
static HANDLE s_rt_upd_thread = NULL;

static void fl_sync_cosmetics_from_cloud(void)
{
	char target[24], path[160], emb_buf[512], ctag[16] = "";
	char *resp;
	const char *emb_start, *emb_end, *ar_start, *ar_end;
	long long cloud_rev = 0;
	int fg = 0, bg = 1, tog = 1, c1 = 11, c2 = 0, c3 = 3, np = 0, ctry = 0;
	int ar_sp = 0, ar_ep = 0, ar_spp = 0, ar_p = 11, ar_s = 0, ar_v = 4, ar_vs = 0, ar_fx = 0, ar_ws = 0, ar_as = 0;
	int ar_reg[8] = { 0 };
	int got_emblem = 0, got_armor = 0, changed = 0;

	if (!g_fl.initialized || !g_fl.signed_in || InterlockedCompareExchange(&s_shutting_down, 0, 0)) return;
	EnterCriticalSection(&g_fl.lock);
	{
		DWORD now = GetTickCount();
		if (g_fl.last_cloud_cosmetics_ms != 0 && (now - g_fl.last_cloud_cosmetics_ms) < 30000UL)
		{
			LeaveCriticalSection(&g_fl.lock);
			return;
		}
		g_fl.last_cloud_cosmetics_ms = now;
		snprintf(target, sizeof(target), "%s",
			g_fl.primary_device_id[0] ? g_fl.primary_device_id : g_fl.player_id);
	}
	LeaveCriticalSection(&g_fl.lock);
	if (!target[0]) return;

	resp = (char *)calloc(1, 32768);
	if (!resp) return;
	snprintf(path, sizeof(path), "/api/social?action=profile&target_id=%s", target);
	if (fl_core_http_req("GET", path, "", NULL, resp, 32768) && strstr(resp, "\"ok\":true"))
	{
		fl_core_extract_json_ll(resp, "cosmetics_rev", &cloud_rev);
		emb_start = strstr(resp, "\"emblem\"");
		if (emb_start)
		{
			emb_start = strchr(emb_start, '{');
			emb_end = emb_start ? strchr(emb_start, '}') : NULL;
			if (emb_start && emb_end && emb_end > emb_start)
			{
				size_t ln = (size_t)(emb_end - emb_start + 1);
				if (ln >= sizeof(emb_buf)) ln = sizeof(emb_buf) - 1;
				memcpy(emb_buf, emb_start, ln);
				emb_buf[ln] = '\0';
				if (fl_core_extract_json_int(emb_buf, "fg", &fg)) got_emblem = 1;
				fl_core_extract_json_int(emb_buf, "bg", &bg);
				fl_core_extract_json_int(emb_buf, "toggle", &tog);
				fl_core_extract_json_int(emb_buf, "c1", &c1);
				fl_core_extract_json_int(emb_buf, "c2", &c2);
				fl_core_extract_json_int(emb_buf, "c3", &c3);
				fl_core_extract_json_int(emb_buf, "nameplate", &np);
			}
		}
		fl_core_extract_json_int(resp, "country_idx", &ctry);
		fl_core_extract_json_str(resp, "clan_tag", ctag, sizeof(ctag));
		ar_start = strstr(resp, "\"armor_loadout\"");
		if (ar_start)
		{
			ar_start = strchr(ar_start, '{');
			ar_end = ar_start ? strchr(ar_start, '}') : NULL;
			if (ar_start && ar_end && ar_end > ar_start)
			{
				char ar_buf[512];
				const char *reg_p;
				size_t aln = (size_t)(ar_end - ar_start + 1);
				if (aln >= sizeof(ar_buf)) aln = sizeof(ar_buf) - 1;
				memcpy(ar_buf, ar_start, aln);
				ar_buf[aln] = '\0';
				if (fl_core_extract_json_int(ar_buf, "species", &ar_sp)) got_armor = 1;
				fl_core_extract_json_int(ar_buf, "elite_preset", &ar_ep);
				fl_core_extract_json_int(ar_buf, "spartan_preset", &ar_spp);
				fl_core_extract_json_int(ar_buf, "primary_color", &ar_p);
				fl_core_extract_json_int(ar_buf, "secondary_color", &ar_s);
				fl_core_extract_json_int(ar_buf, "visor_color", &ar_v);
				fl_core_extract_json_int(ar_buf, "visor_style", &ar_vs);
				fl_core_extract_json_int(ar_buf, "armor_fx", &ar_fx);
				fl_core_extract_json_int(ar_buf, "weapon_skin", &ar_ws);
				fl_core_extract_json_int(ar_buf, "armor_skin", &ar_as);
				reg_p = strstr(ar_buf, "\"regions\"");
				if (reg_p) reg_p = strchr(reg_p, '[');
				if (reg_p)
				{
					int r[8] = { 0 };
					if (sscanf(reg_p, "[%d,%d,%d,%d,%d,%d,%d,%d]",
						&r[0], &r[1], &r[2], &r[3], &r[4], &r[5], &r[6], &r[7]) >= 4)
					{
						int k;
						for (k = 0; k < 8; k++) ar_reg[k] = fl_pin_int(r[k], 0, 15);
					}
				}
			}
		}

				if (got_emblem)
		{
			EnterCriticalSection(&g_fl.lock);
			if (!g_fl.has_cosmetics || cloud_rev > g_fl.cosmetics_rev)
			{
				g_fl.fg = fl_pin_int(fg, 0, 195);
				g_fl.bg = fl_pin_int(bg, 0, 15);
				g_fl.secondary_layer = tog ? 1 : 0;
				g_fl.primary_color = fl_pin_int(c1, 0, 17);
				g_fl.secondary_color = fl_pin_int(c2, 0, 17);
				g_fl.background_color = fl_pin_int(c3, 0, 17);
				g_fl.nameplate = fl_pin_int(np, 0, 511);
				g_fl.country_idx = fl_pin_int(ctry, 0, 23);
				snprintf(g_fl.clan_tag, sizeof(g_fl.clan_tag), "%s", ctag);
				if (got_armor)
				{
					snprintf(g_fl.armor_line, sizeof(g_fl.armor_line),
						"%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d",
						fl_pin_int(ar_sp, 0, 1), fl_pin_int(ar_ep, 0, 4), fl_pin_int(ar_spp, 0, 4),
						fl_pin_int(ar_p, 0, 17), fl_pin_int(ar_s, 0, 17), fl_pin_int(ar_v, 0, 17),
						ar_reg[0], ar_reg[1], ar_reg[2], ar_reg[3],
						ar_reg[4], ar_reg[5], ar_reg[6], ar_reg[7]);
					g_fl.visor_style = fl_pin_int(ar_vs, 0, 15);
					g_fl.armor_fx = fl_pin_int(ar_fx, 0, 15);
					g_fl.weapon_skin = fl_pin_int(ar_ws, 0, 15);
					g_fl.armor_skin = fl_pin_int(ar_as, 0, 15);
				}
				if (cloud_rev > g_fl.cosmetics_rev)
					g_fl.cosmetics_rev = cloud_rev;
				g_fl.has_cosmetics = 1;
				fl_save_cosmetics_local_cache();
				changed = 1;
			}
			LeaveCriticalSection(&g_fl.lock);
		}
	}
	free(resp);
	if (changed && g_fl.cb.on_cosmetics_updated)
		g_fl.cb.on_cosmetics_updated();
}

static DWORD WINAPI fl_cloud_cosmetics_thread(LPVOID param)
{
	(void)param;
	fl_sync_cosmetics_from_cloud();
	InterlockedExchange(&s_cloud_cos_busy, 0);
	return 0;
}

static void fl_spawn_cloud_cosmetics_sync(void)
{
	HANDLE ht;
	if (!g_fl.signed_in || InterlockedCompareExchange(&s_shutting_down, 0, 0)) return;
	if (InterlockedCompareExchange(&s_cloud_cos_busy, 1, 0) != 0) return;
	if (s_cloud_thread) { WaitForSingleObject(s_cloud_thread, 0); CloseHandle(s_cloud_thread); s_cloud_thread = NULL; }
	ht = CreateThread(NULL, 0, fl_cloud_cosmetics_thread, NULL, 0, NULL);
	if (ht) s_cloud_thread = ht;
	else InterlockedExchange(&s_cloud_cos_busy, 0);
}

void fl_core_sign_out(void)
{
	char path[MAX_PATH];
	EnterCriticalSection(&g_fl.lock);
	g_fl.signed_in = 0;
	g_fl.session_token[0] = '\0';
	g_fl.user_id[0] = '\0';
	g_fl.username[0] = '\0';
	g_fl.profile_name[0] = '\0';
	snprintf(g_fl.gamertag, sizeof(g_fl.gamertag), "Spartan");
	snprintf(path, sizeof(path), "%s\\account_session.txt", g_fl.user_root);
	remove(path);
	LeaveCriticalSection(&g_fl.lock);
	if (g_fl.cb.on_cosmetics_updated)
		g_fl.cb.on_cosmetics_updated();
}

static void fl_try_link_this_pc(const char *token)
{
	char code[16] = "", err[96] = "", body[256], hdrs[1024], resp[512];
	if (!token || !token[0] || !g_fl.player_id[0]) return;
	if (!fl_core_generate_device_code(code, sizeof(code), err, sizeof(err)) || !code[0])
		return;
	snprintf(body, sizeof(body),
		"{\"action\":\"link_device\",\"code\":\"%s\",\"device_label\":\"%s PC\"}",
		code, g_fl.game_id[0] ? g_fl.game_id : "Halo");
	fl_core_build_signed_headers("/api/stats", body, hdrs, sizeof(hdrs));
	fl_core_http_req("POST", "/api/stats", hdrs, body, resp, sizeof(resp));
}

static int fl_parse_auth_response(const char *resp, char *out_msg, size_t cap, int try_link)
{
	char tok[128] = "", uid[32] = "", uname[40] = "", pname[40] = "", err[160] = "";
	int ok = 0;
	if (!resp || !resp[0])
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Unable to reach halostats.cc.");
		return 0;
	}
	if (fl_core_extract_json_str(resp, "token", tok, sizeof(tok)) && tok[0])
	{
		fl_core_extract_json_str(resp, "user_id", uid, sizeof(uid));
		fl_core_extract_json_str(resp, "username", uname, sizeof(uname));
		fl_core_extract_json_str(resp, "profile_name", pname, sizeof(pname));
		fl_core_extract_json_str(resp, "device_id", g_fl.primary_device_id, sizeof(g_fl.primary_device_id));
		fl_core_save_session(tok, uid, uname, pname[0] ? pname : uname);
		if (try_link)
			fl_try_link_this_pc(tok);
		fl_spawn_cloud_cosmetics_sync();
		ok = 1;
		if (out_msg && cap > 0)
			snprintf(out_msg, cap, "Signed in as %s.", pname[0] ? pname : (uname[0] ? uname : "Spartan"));
		return 1;
	}
	if (!fl_core_extract_json_str(resp, "error", err, sizeof(err)))
		snprintf(err, sizeof(err), "Authentication rejected by halostats.cc.");
	if (out_msg && cap > 0) snprintf(out_msg, cap, "%s", err);
	return ok;
}

int fl_core_auth_login(const char *username, const char *password, char *out_msg, size_t cap)
{
	char eu[96], ep[160], body[384], hdrs[1024], resp[4096];
	if (!username || !username[0] || !password || !password[0])
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Enter username and password.");
		return 0;
	}
	fl_core_json_escape(username, eu, sizeof(eu));
	fl_core_json_escape(password, ep, sizeof(ep));
	snprintf(body, sizeof(body), "{\"action\":\"login\",\"username\":\"%s\",\"password\":\"%s\"}", eu, ep);
	fl_core_build_signed_headers("/api/stats", body, hdrs, sizeof(hdrs));
	if (!fl_core_http_req("POST", "/api/stats", hdrs, body, resp, sizeof(resp)))
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Network error reaching halostats.cc.");
		return 0;
	}
	return fl_parse_auth_response(resp, out_msg, cap, 1);
}

int fl_core_auth_register(const char *username, const char *profile_name, const char *password, char *out_msg, size_t cap)
{
	char eu[96], en[96], ep[160], body[512], hdrs[1024], resp[4096];
	if (!username || strlen(username) < 3 || !password || strlen(password) < 4)
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Username (3+ chars) & password (4+ chars) required.");
		return 0;
	}
	fl_core_json_escape(username, eu, sizeof(eu));
	fl_core_json_escape((profile_name && profile_name[0]) ? profile_name : username, en, sizeof(en));
	fl_core_json_escape(password, ep, sizeof(ep));
	snprintf(body, sizeof(body),
		"{\"action\":\"register\",\"username\":\"%s\",\"profile_name\":\"%s\",\"password\":\"%s\"}",
		eu, en, ep);
	fl_core_build_signed_headers("/api/stats", body, hdrs, sizeof(hdrs));
	if (!fl_core_http_req("POST", "/api/stats", hdrs, body, resp, sizeof(resp)))
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Network error reaching halostats.cc.");
		return 0;
	}
	return fl_parse_auth_response(resp, out_msg, cap, 1);
}

int fl_core_auth_login_by_code(const char *code, char *out_msg, size_t cap)
{
	char ec[32], eg[96], body[320], hdrs[1024], resp[4096];
	if (!code || strlen(code) < 6)
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Enter a valid 6-digit code.");
		return 0;
	}
	fl_core_json_escape(code, ec, sizeof(ec));
	fl_core_json_escape(g_fl.gamertag[0] ? g_fl.gamertag : "Spartan", eg, sizeof(eg));
	snprintf(body, sizeof(body),
		"{\"action\":\"login_by_code\",\"code\":\"%s\",\"device_label\":\"%s PC\",\"profile_name\":\"%s\"}",
		ec, g_fl.game_id[0] ? g_fl.game_id : "Halo", eg);
	fl_core_build_signed_headers("/api/stats", body, hdrs, sizeof(hdrs));
	if (!fl_core_http_req("POST", "/api/stats", hdrs, body, resp, sizeof(resp)))
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Network error reaching halostats.cc.");
		return 0;
	}
	return fl_parse_auth_response(resp, out_msg, cap, 0);
}

int fl_core_auth_reset_pw_by_code(const char *username, const char *code, const char *new_pw, char *out_msg, size_t cap)
{
	char eu[96], ec[32], ep[160], body[448], hdrs[1024], resp[4096];
	if (!username || !username[0] || !code || strlen(code) < 6 || !new_pw || strlen(new_pw) < 4)
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Enter username, 6-digit code, and new password (4+ chars).");
		return 0;
	}
	fl_core_json_escape(username, eu, sizeof(eu));
	fl_core_json_escape(code, ec, sizeof(ec));
	fl_core_json_escape(new_pw, ep, sizeof(ep));
	snprintf(body, sizeof(body),
		"{\"action\":\"reset_password_by_code\",\"username\":\"%s\",\"code\":\"%s\",\"new_password\":\"%s\"}",
		eu, ec, ep);
	fl_core_build_signed_headers("/api/stats", body, hdrs, sizeof(hdrs));
	if (!fl_core_http_req("POST", "/api/stats", hdrs, body, resp, sizeof(resp)))
	{
		if (out_msg && cap > 0) snprintf(out_msg, cap, "Network error reaching halostats.cc.");
		return 0;
	}
	return fl_parse_auth_response(resp, out_msg, cap, 0);
}

int fl_core_generate_device_code(char *out_code, size_t cap, char *out_err, size_t err_cap)
{
	char eg[96], body[256], hdrs[1024], resp[1024], code[16] = "";
	if (out_code && cap > 0) out_code[0] = '\0';
	if (out_err && err_cap > 0) out_err[0] = '\0';
	if (!g_fl.initialized || !g_fl.player_id[0])
	{
		if (out_err && err_cap > 0) snprintf(out_err, err_cap, "Device identity unavailable.");
		return 0;
	}
	fl_core_json_escape(g_fl.gamertag[0] ? g_fl.gamertag : "Spartan", eg, sizeof(eg));
	snprintf(body, sizeof(body),
		"{\"action\":\"generate_device_code\",\"device_id\":\"%s\",\"gamertag\":\"%s\"}",
		g_fl.player_id, eg);
	fl_core_build_signed_headers("/api/stats", body, hdrs, sizeof(hdrs));
	if (!fl_core_http_req("POST", "/api/stats", hdrs, body, resp, sizeof(resp)))
	{
		if (out_err && err_cap > 0) snprintf(out_err, err_cap, "Unable to reach halostats.cc.");
		return 0;
	}
	if (!fl_core_extract_json_str(resp, "code", code, sizeof(code)))
	{
		char err[128] = "";
		fl_core_extract_json_str(resp, "error", err, sizeof(err));
		if (out_err && err_cap > 0) snprintf(out_err, err_cap, "%s", err[0] ? err : "Server rejected device code request.");
		return 0;
	}
	snprintf(g_fl.active_code, sizeof(g_fl.active_code), "%s", code);
	if (out_code && cap > 0) snprintf(out_code, cap, "%s", code);
	return 1;
}

static const char *fl_find_array_start(const char *json, const char *key)
{
	char pat[64];
	const char *p;
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = strstr(json, pat);
	if (!p) return NULL;
	p = strchr(p, '[');
	return p ? p + 1 : NULL;
}

int fl_core_fetch_social(const char *room, char *out_roster, size_t rcap, char *out_chat, size_t ccap, char *out_err, size_t ecap)
{
	char path[256], hdrs[1280];
	char *resp = (char *)calloc(1, 32768);
	int online_cnt = 0;
	const char *arr, *cur;
	size_t ro = 0, co = 0;
	if (out_roster && rcap > 0) out_roster[0] = '\0';
	if (out_chat && ccap > 0) out_chat[0] = '\0';
	if (out_err && ecap > 0) out_err[0] = '\0';
	if (!resp) return 0;

	snprintf(path, sizeof(path), "/api/social?player_id=%s&room=%s",
		g_fl.player_id, (room && room[0]) ? room : "global");
	fl_core_build_signed_headers_ex("GET", "/api/social", "", hdrs, sizeof(hdrs));
	if (!fl_core_http_req("GET", path, hdrs, NULL, resp, 32768))
	{
		free(resp);
		if (out_err && ecap > 0) snprintf(out_err, ecap, "Unable to load social feed.");
		return 0;
	}

	fl_core_extract_json_int(resp, "online_count", &online_cnt);
	if (out_roster && rcap > 64)
		ro += (size_t)snprintf(out_roster + ro, rcap - ro, "ONLINE (%d)\r\n--------------------\r\n", online_cnt);
	arr = fl_find_array_start(resp, "online_players");
	cur = arr;
	while (cur && *cur && *cur != ']' && out_roster && ro + 96 < rcap)
	{
		const char *obj = strchr(cur, '{');
		const char *end = obj ? strchr(obj, '}') : NULL;
		char obj_buf[512], gt[48] = "", gm[32] = "", act[64] = "";
		if (!obj || !end || end < obj) break;
		{
			size_t n = (size_t)(end - obj + 1);
			if (n >= sizeof(obj_buf)) n = sizeof(obj_buf) - 1;
			memcpy(obj_buf, obj, n);
			obj_buf[n] = '\0';
		}
		fl_core_extract_json_str(obj_buf, "gamertag", gt, sizeof(gt));
		fl_core_extract_json_str(obj_buf, "active_game", gm, sizeof(gm));
		fl_core_extract_json_str(obj_buf, "activity", act, sizeof(act));
		if (gt[0])
			ro += (size_t)snprintf(out_roster + ro, rcap - ro, "* %s [%s] - %s\r\n",
				gt, gm[0] ? gm : "halo", act[0] ? act : "Online");
		cur = end + 1;
	}
	if (arr == NULL || ro < 32)
	{
		if (out_roster && ro + 48 < rcap)
			snprintf(out_roster + ro, rcap - ro, "(No other players online right now)\r\n");
	}

	if (out_chat && ccap > 64)
		co += (size_t)snprintf(out_chat + co, ccap - co, "ROOM: #%s\r\n-----------------------------\r\n",
			(room && room[0]) ? room : "global");
	arr = fl_find_array_start(resp, "messages");
	cur = arr;
	{
		int msg_n = 0;
		while (cur && *cur && *cur != ']' && out_chat && co + 160 < ccap)
		{
			const char *obj = strchr(cur, '{');
			const char *end = obj ? strchr(obj, '}') : NULL;
			char obj_buf[512], sn[48] = "", bd[200] = "";
			if (!obj || !end || end < obj) break;
			{
				size_t n = (size_t)(end - obj + 1);
				if (n >= sizeof(obj_buf)) n = sizeof(obj_buf) - 1;
				memcpy(obj_buf, obj, n);
				obj_buf[n] = '\0';
			}
			fl_core_extract_json_str(obj_buf, "sender_name", sn, sizeof(sn));
			fl_core_extract_json_str(obj_buf, "body", bd, sizeof(bd));
			if (bd[0])
			{
				co += (size_t)snprintf(out_chat + co, ccap - co, "[%s] %s\r\n", sn[0] ? sn : "Spartan", bd);
				msg_n++;
			}
			cur = end + 1;
		}
		if (msg_n == 0 && out_chat && co + 64 < ccap)
			snprintf(out_chat + co, ccap - co, "No messages in #%s yet. Say hello below!\r\n",
				(room && room[0]) ? room : "global");
	}
	free(resp);
	return 1;
}

int fl_core_send_chat(const char *room, const char *message, char *out_err, size_t ecap)
{
	char eb[256], eg[96], er[48], body[512], hdrs[1280], resp[1024];
	if (out_err && ecap > 0) out_err[0] = '\0';
	if (!g_fl.signed_in)
	{
		if (out_err && ecap > 0) snprintf(out_err, ecap, "Sign in to FaberOnline to send chat messages.");
		return 0;
	}
	if (!message || !message[0]) return 0;
	fl_core_json_escape(message, eb, sizeof(eb));
	fl_core_json_escape(g_fl.gamertag[0] ? g_fl.gamertag : "Spartan", eg, sizeof(eg));
	fl_core_json_escape((room && room[0]) ? room : "global", er, sizeof(er));
	snprintf(body, sizeof(body),
		"{\"action\":\"chat_send\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"channel\":5,\"room\":\"%s\",\"body\":\"%s\"}",
		g_fl.player_id, eg, er, eb);
	fl_core_build_signed_headers("/api/social", body, hdrs, sizeof(hdrs));
	if (!fl_core_http_req("POST", "/api/social", hdrs, body, resp, sizeof(resp)))
	{
		if (out_err && ecap > 0) snprintf(out_err, ecap, "Failed sending chat message.");
		return 0;
	}
	if (!strstr(resp, "\"ok\":true"))
	{
		char err[128] = "";
		fl_core_extract_json_str(resp, "error", err, sizeof(err));
		if (out_err && ecap > 0) snprintf(out_err, ecap, "%s", err[0] ? err : "Chat send rejected.");
		return 0;
	}
	return 1;
}

int fl_core_fetch_stats(char *out_summary, size_t cap, char *out_err, size_t ecap)
{
	char path[160], gt[48] = "";
	char *resp = (char *)calloc(1, 32768);
	int kills = 0, deaths = 0, assists = 0, hs = 0, matches = 0, ff_score = 0, camp = 0, csr = 1200, ach = 0, tour = 1, rank = 1, xp = 0;
	if (out_summary && cap > 0) out_summary[0] = '\0';
	if (out_err && ecap > 0) out_err[0] = '\0';
	if (!resp) return 0;

	snprintf(path, sizeof(path), "/api/stats?player_id=%s", g_fl.player_id);
	if (!fl_core_http_req("GET", path, "", NULL, resp, 32768))
	{
		free(resp);
		if (out_err && ecap > 0) snprintf(out_err, ecap, "Unable to fetch Service Record from halostats.cc.");
		return 0;
	}

	fl_core_extract_json_str(resp, "gamertag", gt, sizeof(gt));
	fl_core_extract_json_int(resp, "mcc_tour", &tour);
	fl_core_extract_json_int(resp, "mcc_rank_in_tour", &rank);
	fl_core_extract_json_int(resp, "career_xp", &xp);
	fl_core_extract_json_int(resp, "achievement_score", &ach);
	fl_core_extract_json_int(resp, "total_kills", &kills);
	fl_core_extract_json_int(resp, "total_deaths", &deaths);
	fl_core_extract_json_int(resp, "total_assists", &assists);
	fl_core_extract_json_int(resp, "total_headshots", &hs);
	fl_core_extract_json_int(resp, "total_matches", &matches);
	fl_core_extract_json_int(resp, "firefight_score", &ff_score);
	fl_core_extract_json_int(resp, "campaign_score", &camp);
	fl_core_extract_json_int(resp, "ranked_csr", &csr);

	snprintf(out_summary, cap,
		"SPARTAN: %s   (Hardware ID: %s)\r\n"
		"--------------------------------------------------\r\n"
		"MCC Rank      : Tour %d  Rank %d  (%d XP)\r\n"
		"Gamerscore    : %d G\r\n"
		"Ranked CSR    : %d\r\n"
		"\r\n"
		"CAREER TOTALS:\r\n"
		"  Matches     : %d\r\n"
		"  Kills       : %d   |   Deaths : %d   |   Assists : %d\r\n"
		"  Headshots   : %d\r\n"
		"  Firefight   : %d pts\r\n"
		"  Campaign    : %d pts\r\n"
		"\r\n"
		"Game Client   : %s (%s)\r\n"
		"Full Dossier  : https://halostats.cc/?player=%s",
		gt[0] ? gt : (g_fl.gamertag[0] ? g_fl.gamertag : "Spartan"),
		g_fl.player_id,
		tour, rank, xp,
		ach,
		csr,
		matches, kills, deaths, assists, hs, ff_score, camp,
		g_fl.game_id[0] ? g_fl.game_id : "halo",
		g_fl.app_ver[0] ? g_fl.app_ver : "1.0",
		g_fl.player_id);
	free(resp);
	return 1;
}

/* ABI v1 entrypoints. */

static int fl_semver_compare(const char *a, const char *b)
{
	int av[3] = { 0, 0, 0 }, bv[3] = { 0, 0, 0 };
	const char *pa = a ? a : "";
	const char *pb = b ? b : "";
	int i;
	if (*pa == 'v' || *pa == 'V') pa++;
	if (*pb == 'v' || *pb == 'V') pb++;
	sscanf(pa, "%d.%d.%d", &av[0], &av[1], &av[2]);
	sscanf(pb, "%d.%d.%d", &bv[0], &bv[1], &bv[2]);
	for (i = 0; i < 3; i++)
	{
		if (av[i] > bv[i]) return 1;
		if (av[i] < bv[i]) return -1;
	}
	return 0;
}

static void fl_runtime_cleanup_and_record_version(void)
{
	char old_dll[MAX_PATH], ver_path[MAX_PATH], cur_ver[32] = "";
	FILE *fp;

	if (!g_fl.runtime_dir[0]) return;
	snprintf(old_dll, sizeof(old_dll), "%s\\FaberOnlineLite.dll.old", g_fl.runtime_dir);
	DeleteFileA(old_dll);

	snprintf(ver_path, sizeof(ver_path), "%s\\runtime_version.txt", g_fl.runtime_dir);
	fp = fopen(ver_path, "r");
	if (fp)
	{
		if (fgets(cur_ver, sizeof(cur_ver), fp))
		{
			size_t ln = strlen(cur_ver);
			while (ln > 0 && (cur_ver[ln - 1] == '\r' || cur_ver[ln - 1] == '\n'))
				cur_ver[--ln] = '\0';
		}
		fclose(fp);
	}
	if (!cur_ver[0] || fl_semver_compare(cur_ver, FL_VERSION_STR) < 0)
	{
		fp = fopen(ver_path, "w");
		if (fp)
		{
			fprintf(fp, "%s\n", FL_VERSION_STR);
			fclose(fp);
		}
	}
}

static int fl_impl_init(const struct fl_host_callbacks *cb, const char *game_id, const char *app_ver)
{
	if (!g_fl.lock_ready)
	{
		InitializeCriticalSection(&g_fl.lock);
		g_fl.lock_ready = 1;
	}
	EnterCriticalSection(&g_fl.lock);
	if (cb) g_fl.cb = *cb;
	snprintf(g_fl.game_id, sizeof(g_fl.game_id), "%s", (game_id && game_id[0]) ? game_id : "faberce");
	snprintf(g_fl.app_ver, sizeof(g_fl.app_ver), "%s", (app_ver && app_ver[0]) ? app_ver : "1.0.0");
	snprintf(g_fl.gamertag, sizeof(g_fl.gamertag), "Spartan");
	fl_ensure_dirs();
	fl_runtime_cleanup_and_record_version();
	fl_purge_stale_cosmetics_cache();
	fl_set_cosmetics_defaults();
	fl_load_or_derive_identity();
	fl_load_session();
	fl_load_cosmetics_local(NULL);
	InterlockedExchange(&s_shutting_down, 0);
	g_fl.initialized = 1;
	LeaveCriticalSection(&g_fl.lock);
	if (g_fl.signed_in)
		fl_spawn_cloud_cosmetics_sync();
	fl_overlay_init();
	return 1;
}

static void fl_impl_shutdown(void)
{
	DWORD w1 = WAIT_OBJECT_0, w2 = WAIT_OBJECT_0;
	InterlockedExchange(&s_shutting_down, 1);
	fl_overlay_shutdown();
	if (s_cloud_thread)
	{
		w1 = WaitForSingleObject(s_cloud_thread, 3000);
		CloseHandle(s_cloud_thread);
		s_cloud_thread = NULL;
	}
	if (s_rt_upd_thread)
	{
		w2 = WaitForSingleObject(s_rt_upd_thread, 3000);
		CloseHandle(s_rt_upd_thread);
		s_rt_upd_thread = NULL;
	}
	if (g_fl.lock_ready)
	{
		EnterCriticalSection(&g_fl.lock);
		g_fl.initialized = 0;
		LeaveCriticalSection(&g_fl.lock);
		if (w1 == WAIT_OBJECT_0 && w2 == WAIT_OBJECT_0)
		{
			DeleteCriticalSection(&g_fl.lock);
			g_fl.lock_ready = 0;
		}
	}
}

static int fl_impl_is_signed_in(void)
{
	return g_fl.signed_in ? 1 : 0;
}

static int fl_impl_open_guide(int tab_index)
{
	return fl_overlay_open(tab_index, -1);
}

static int fl_impl_open_auth(int mode)
{
	return fl_overlay_open(0, mode);
}

static int fl_impl_get_profile(struct fl_profile_view *out)
{
	int cos_changed = 0;
	if (!out) return 0;
	memset(out, 0, sizeof(*out));
	if (!g_fl.initialized) return 0;
	EnterCriticalSection(&g_fl.lock);
	fl_load_session();
	fl_load_cosmetics_local(&cos_changed);
	out->signed_in = g_fl.signed_in;
	out->offline = g_fl.signed_in ? 0 : 1;
	snprintf(out->player_id, sizeof(out->player_id), "%s", g_fl.player_id);
	snprintf(out->username, sizeof(out->username), "%s", g_fl.username);
	snprintf(out->gamertag, sizeof(out->gamertag), "%s", g_fl.gamertag[0] ? g_fl.gamertag : "Spartan");
	snprintf(out->active_code, sizeof(out->active_code), "%s", g_fl.active_code);
	out->fg = g_fl.fg;
	out->bg = g_fl.bg;
	out->secondary_layer = g_fl.secondary_layer;
	out->primary_color = g_fl.primary_color;
	out->secondary_color = g_fl.secondary_color;
	out->background_color = g_fl.background_color;
	out->nameplate = g_fl.nameplate;
	out->country_idx = g_fl.country_idx;
	snprintf(out->clan_tag, sizeof(out->clan_tag), "%s", g_fl.clan_tag);
	{
		DWORD now = GetTickCount();
		if (g_fl.signed_in && (g_fl.last_cloud_cosmetics_ms == 0 || (now - g_fl.last_cloud_cosmetics_ms) >= 60000UL))
			fl_spawn_cloud_cosmetics_sync();
	}
	LeaveCriticalSection(&g_fl.lock);
	if (cos_changed && g_fl.cb.on_cosmetics_updated)
		g_fl.cb.on_cosmetics_updated();
	return 1;
}

/* On-demand nameplate fetcher: returns valid cached np_<id>.png or downloads on-demand when signed in. */
static int fl_impl_get_cosmetic_png(int np_id, char *out_path, size_t cap)
{
	char local[MAX_PATH], url_path[96];
	int have_valid;
	if (out_path && cap > 0) out_path[0] = '\0';
	if (!g_fl.initialized || np_id < 0 || np_id > 511) return 0;

	snprintf(local, sizeof(local), "%s\\np_%02d.png", g_fl.cache_dir, np_id);
	have_valid = fl_is_valid_png_file(local);
	if (!have_valid)
	{
		if (GetFileAttributesA(local) != INVALID_FILE_ATTRIBUTES)
			remove(local);
		if (!g_fl.signed_in)
			return 0;
		snprintf(url_path, sizeof(url_path), "/nameplates/np_%02d.png", np_id);
		if (!fl_download_file(url_path, local) || !fl_is_valid_png_file(local))
		{
			remove(local);
			return 0;
		}
	}
	if (out_path && cap > 0)
		snprintf(out_path, cap, "%s", local);
	return 1;
}

static int fl_impl_get_emblem_atlases(char *out_fg_path, size_t fg_cap, char *out_bg_path, size_t bg_cap)
{
	char fg[MAX_PATH], bg[MAX_PATH];
	if (out_fg_path && fg_cap > 0) out_fg_path[0] = '\0';
	if (out_bg_path && bg_cap > 0) out_bg_path[0] = '\0';
	if (!g_fl.initialized || !g_fl.signed_in) return 0;

	snprintf(fg, sizeof(fg), "%s\\emblems_fg_atlas.png", g_fl.cache_dir);
	snprintf(bg, sizeof(bg), "%s\\emblems_bg_atlas.png", g_fl.cache_dir);
	if (GetFileAttributesA(fg) == INVALID_FILE_ATTRIBUTES)
		fl_download_file("/emblems_fg_atlas.png", fg);
	if (GetFileAttributesA(bg) == INVALID_FILE_ATTRIBUTES)
		fl_download_file("/emblems_bg_atlas.png", bg);

	if (GetFileAttributesA(fg) != INVALID_FILE_ATTRIBUTES &&
		GetFileAttributesA(bg) != INVALID_FILE_ATTRIBUTES)
	{
		if (out_fg_path && fg_cap > 0) snprintf(out_fg_path, fg_cap, "%s", fg);
		if (out_bg_path && bg_cap > 0) snprintf(out_bg_path, bg_cap, "%s", bg);
		return 1;
	}
	return 0;
}

static int fl_impl_submit_stats(const char *json_body)
{
	char hdrs[1280], resp[2048];
	if (!g_fl.initialized || !g_fl.signed_in || !json_body || !json_body[0])
		return 0;
	fl_core_build_signed_headers("/api/stats", json_body, hdrs, sizeof(hdrs));
	return fl_core_http_req("POST", "/api/stats", hdrs, json_body, resp, sizeof(resp));
}

static int fl_impl_generate_device_code(char *out_code, size_t cap, char *out_err, size_t err_cap)
{
	return fl_core_generate_device_code(out_code, cap, out_err, err_cap);
}

static int fl_url_is_trusted(const char *url)
{
	if (!url || !url[0]) return 0;
	if (_strnicmp(url, "http://127.0.0.1/", 17) == 0 ||
		_strnicmp(url, "http://127.0.0.1:", 17) == 0 ||
		_strnicmp(url, "http://localhost/", 17) == 0 ||
		_strnicmp(url, "http://localhost:", 17) == 0)
		return 1;
	if (_strnicmp(url, "https://halostats.cc/", 21) == 0 ||
		_strnicmp(url, "https://www.halostats.cc/", 25) == 0 ||
		_strnicmp(url, "https://github.com/SutlabSol/", 29) == 0 ||
		_strnicmp(url, "https://objects.githubusercontent.com/", 38) == 0 ||
		_strnicmp(url, "https://release-assets.githubusercontent.com/", 45) == 0)
		return 1;
	return 0;
}

static int fl_is_valid_sha256_hex(const char *s)
{
	size_t i;
	if (!s || strlen(s) != 64u) return 0;
	for (i = 0; i < 64u; i++)
	{
		char c = s[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
			return 0;
	}
	return 1;
}

static int fl_crack_trusted_url(
	const char *url, wchar_t *host, size_t hcap, INTERNET_PORT *port, wchar_t *path, size_t pcap, int *out_is_https)
{
	URL_COMPONENTSW uc;
	wchar_t wurl[1024];
	size_t i;

	if (!fl_url_is_trusted(url)) return 0;
	for (i = 0; url[i] && i + 1 < 1024; i++) wurl[i] = (wchar_t)(unsigned char)url[i];
	wurl[i] = 0;
	memset(&uc, 0, sizeof(uc));
	uc.dwStructSize = sizeof(uc);
	uc.lpszHostName = host;
	uc.dwHostNameLength = (DWORD)hcap;
	uc.lpszUrlPath = path;
	uc.dwUrlPathLength = (DWORD)pcap;
	if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
		return 0;
	if (uc.nScheme == INTERNET_SCHEME_HTTP)
	{
		if (_wcsicmp(host, L"127.0.0.1") != 0 && _wcsicmp(host, L"localhost") != 0)
			return 0;
		if (out_is_https) *out_is_https = 0;
		*port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTP_PORT;
		return 1;
	}
	if (uc.nScheme != INTERNET_SCHEME_HTTPS) return 0;
	if (out_is_https) *out_is_https = 1;
	*port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
	return 1;
}

static int fl_http_get_url(const char *url, char *out_buf, size_t out_cap)
{
	wchar_t host[256], path[768], ua[96];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1, ok = 0;
	HINTERNET ses = NULL, con = NULL, req = NULL;
	DWORD status = 0, ssz = sizeof(status), avail = 0, got = 0;
	size_t used = 0;

	if (!out_buf || out_cap == 0) return 0;
	out_buf[0] = '\0';
	if (!fl_crack_trusted_url(url, host, 256, &port, path, 768, &is_https))
		return 0;

	_snwprintf(ua, 96, L"FaberOnlineLite/%S", FL_VERSION_STR);
	ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 6000, 8000, 12000);
	con = WinHttpConnect(ses, host, port, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	req = WinHttpOpenRequest(con, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
		is_https ? WINHTTP_FLAG_SECURE : 0);
	if (req)
	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
		WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
		if (WinHttpSendRequest(req, L"Accept: application/json\r\n", (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
			WinHttpReceiveResponse(req, NULL))
		{
			WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
				WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
			if (status >= 200 && status < 300)
			{
				ok = 1;
				while (WinHttpQueryDataAvailable(req, &avail) && avail > 0 && used + 1 < out_cap)
				{
					DWORD want = avail > (DWORD)(out_cap - 1 - used) ? (DWORD)(out_cap - 1 - used) : avail;
					if (!WinHttpReadData(req, out_buf + used, want, &got) || got == 0)
						break;
					used += got;
				}
				out_buf[used] = '\0';
			}
		}
		WinHttpCloseHandle(req);
	}
	WinHttpCloseHandle(con);
	WinHttpCloseHandle(ses);
	return ok;
}

static int fl_download_url_to_file(const char *url, const char *dest_file)
{
	wchar_t host[256], path[768], ua[96];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1, ok = 0;
	HINTERNET ses = NULL, con = NULL, req = NULL;
	DWORD status = 0, ssz = sizeof(status), avail = 0, got = 0;
	FILE *fp;
	uint8_t buf[16384];

	if (!fl_crack_trusted_url(url, host, 256, &port, path, 768, &is_https))
		return 0;

	_snwprintf(ua, 96, L"FaberOnlineLite/%S", FL_VERSION_STR);
	ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 8000, 12000, 30000);
	con = WinHttpConnect(ses, host, port, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	req = WinHttpOpenRequest(con, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
		is_https ? WINHTTP_FLAG_SECURE : 0);
	if (req)
	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
		WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
		if (WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
			WinHttpReceiveResponse(req, NULL))
		{
			WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
				WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
			if (status >= 200 && status < 300)
			{
				fp = fopen(dest_file, "wb");
				if (fp)
				{
					ok = 1;
					while (WinHttpQueryDataAvailable(req, &avail) && avail > 0)
					{
						DWORD want = avail > sizeof(buf) ? (DWORD)sizeof(buf) : avail;
						if (!WinHttpReadData(req, buf, want, &got) || got == 0) { ok = 0; break; }
						if (fwrite(buf, 1, got, fp) != got) { ok = 0; break; }
					}
					fclose(fp);
					if (!ok) remove(dest_file);
				}
			}
		}
		WinHttpCloseHandle(req);
	}
	WinHttpCloseHandle(con);
	WinHttpCloseHandle(ses);
	return ok;
}

static int fl_verify_pe_and_sha256(const char *path, const char *expected_hex)
{
	FILE *fp;
	long fsz;
	uint8_t dos[64], pe[4];
	uint32_t pe_off;
	struct sha256 ctx;
	unsigned char dig[32], buf[32768];
	size_t n;
	char actual_hex[65];

	if (!path || !path[0] || !fl_is_valid_sha256_hex(expected_hex))
		return 0;

	fp = fopen(path, "rb");
	if (!fp) return 0;
	fseek(fp, 0, SEEK_END);
	fsz = ftell(fp);
	if (fsz < 4096L || fsz > 16L * 1024L * 1024L)
	{
		fclose(fp);
		return 0;
	}
	fseek(fp, 0, SEEK_SET);
	if (fread(dos, 1, 64, fp) != 64 || dos[0] != 'M' || dos[1] != 'Z')
	{
		fclose(fp);
		return 0;
	}
	pe_off = (uint32_t)dos[0x3C] | ((uint32_t)dos[0x3D] << 8) | ((uint32_t)dos[0x3E] << 16) | ((uint32_t)dos[0x3F] << 24);
	if (pe_off < 64u || (long)(pe_off + 4u) >= fsz)
	{
		fclose(fp);
		return 0;
	}
	fseek(fp, (long)pe_off, SEEK_SET);
	if (fread(pe, 1, 4, fp) != 4 || pe[0] != 'P' || pe[1] != 'E' || pe[2] != 0 || pe[3] != 0)
	{
		fclose(fp);
		return 0;
	}

	fseek(fp, 0, SEEK_SET);
	sha256_begin(&ctx);
	while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
		sha256_add(&ctx, buf, (int)n);
	fclose(fp);
	sha256_end(&ctx, dig);
	fl_to_hex(dig, 32, actual_hex, 0);
	return _stricmp(actual_hex, expected_hex) == 0 ? 1 : 0;
}

static volatile long s_rt_upd_started = 0;

static DWORD WINAPI fl_runtime_update_thread(LPVOID param)
{
	const char *dis_env = getenv("HALO_DISABLE_SELF_UPDATE");
	const char *man_env = getenv("HALO_LITE_MANIFEST_URL");
	const char *url = (man_env && man_env[0]) ? man_env : "https://halostats.cc/api/lite-manifest";
	char json[8192];
	int abi_ver = 0;
	char dll_ver[32] = "", dll_url[512] = "", dll_sha[68] = "";
	char rt_dir[MAX_PATH], new_path[MAX_PATH], cur_path[MAX_PATH], old_path[MAX_PATH], ver_path[MAX_PATH];
	FILE *vf;

	(void)param;
	if (dis_env && dis_env[0] && strcmp(dis_env, "0") != 0)
		return 0;
	if (!fl_http_get_url(url, json, sizeof(json)))
		return 0;
	if (!fl_core_extract_json_int(json, "lite_abi_version", &abi_ver) || abi_ver != (int)FABER_LITE_ABI_VERSION)
		return 0;
	if (!fl_core_extract_json_str(json, "lite_dll_version", dll_ver, sizeof(dll_ver)))
		return 0;
	if (fl_semver_compare(dll_ver, FL_VERSION_STR) <= 0)
		return 0;
	if (!fl_core_extract_json_str(json, "lite_dll_url", dll_url, sizeof(dll_url)) || !fl_url_is_trusted(dll_url))
		return 0;
	if (!fl_core_extract_json_str(json, "lite_dll_sha256", dll_sha, sizeof(dll_sha)) || !fl_is_valid_sha256_hex(dll_sha))
		return 0;

	if (!g_fl.initialized || !g_fl.lock_ready || InterlockedCompareExchange(&s_shutting_down, 0, 0))
		return 0;
	EnterCriticalSection(&g_fl.lock);
	snprintf(rt_dir, sizeof(rt_dir), "%s", g_fl.runtime_dir);
	LeaveCriticalSection(&g_fl.lock);
	if (!rt_dir[0] || InterlockedCompareExchange(&s_shutting_down, 0, 0)) return 0;

	snprintf(new_path, sizeof(new_path), "%s\\FaberOnlineLite.dll.new", rt_dir);
	snprintf(cur_path, sizeof(cur_path), "%s\\FaberOnlineLite.dll", rt_dir);
	snprintf(old_path, sizeof(old_path), "%s\\FaberOnlineLite.dll.old", rt_dir);
	snprintf(ver_path, sizeof(ver_path), "%s\\runtime_version.txt", rt_dir);

	DeleteFileA(new_path);
	if (!fl_download_url_to_file(dll_url, new_path))
	{
		DeleteFileA(new_path);
		return 0;
	}
	if (!fl_verify_pe_and_sha256(new_path, dll_sha))
	{
		DeleteFileA(new_path);
		return 0;
	}

	DeleteFileA(old_path);
	if (GetFileAttributesA(cur_path) != INVALID_FILE_ATTRIBUTES)
		MoveFileExA(cur_path, old_path, MOVEFILE_REPLACE_EXISTING);
	if (!MoveFileExA(new_path, cur_path, MOVEFILE_REPLACE_EXISTING))
	{
		DeleteFileA(new_path);
		return 0;
	}

	vf = fopen(ver_path, "w");
	if (vf)
	{
		fprintf(vf, "%s\n", dll_ver);
		fclose(vf);
	}

	if (g_fl.lock_ready)
	{
		EnterCriticalSection(&g_fl.lock);
		g_fl.runtime_update_staged = 1;
		snprintf(g_fl.staged_version, sizeof(g_fl.staged_version), "%s", dll_ver);
		LeaveCriticalSection(&g_fl.lock);
	}
	return 0;
}

static void fl_impl_poll(void)
{
	int cos_changed = 0;

	if (!g_fl.initialized)
		return;
	fl_overlay_poll_hotkeys();
	if (g_fl.lock_ready)
	{
		DWORD now = GetTickCount();
		EnterCriticalSection(&g_fl.lock);
		if (g_fl.last_cosmetics_poll_ms == 0 || (now - g_fl.last_cosmetics_poll_ms) >= 500UL)
		{
			g_fl.last_cosmetics_poll_ms = now ? now : 1UL;
			fl_load_cosmetics_local(&cos_changed);
		}
		LeaveCriticalSection(&g_fl.lock);
		if (cos_changed && g_fl.cb.on_cosmetics_updated)
			g_fl.cb.on_cosmetics_updated();
	}
	if (!g_fl.manifest_checked)
	{
		const char *man_env = getenv("HALO_LITE_MANIFEST_URL");
		const char *dis_env = getenv("HALO_DISABLE_SELF_UPDATE");
		int has_test_url = (man_env && man_env[0]) ? 1 : 0;
		if (g_fl.signed_in || has_test_url)
		{
			g_fl.manifest_checked = 1;
			if (!(dis_env && dis_env[0] && strcmp(dis_env, "0") != 0) &&
				InterlockedCompareExchange(&s_rt_upd_started, 1, 0) == 0)
			{
				HANDLE h = CreateThread(NULL, 0, fl_runtime_update_thread, NULL, 0, NULL);
				if (h) s_rt_upd_thread = h;
			}
		}
	}
}

static const struct fl_api_v1 k_api_v1 = {
	FABER_LITE_ABI_VERSION,
	FL_VERSION_STR,
	fl_impl_init,
	fl_impl_shutdown,
	fl_impl_is_signed_in,
	fl_impl_open_guide,
	fl_impl_open_auth,
	fl_impl_get_profile,
	fl_impl_get_cosmetic_png,
	fl_impl_get_emblem_atlases,
	fl_impl_submit_stats,
	fl_impl_generate_device_code,
	fl_impl_poll
};

__declspec(dllexport) const struct fl_api_v1 * __cdecl faber_lite_query_api(unsigned int abi_version)
{
	if (abi_version != FABER_LITE_ABI_VERSION)
		return NULL;
	return &k_api_v1;
}

static void fl_parse_armor_line_fields(
	const char *line, int *sp, int *ep, int *spp, int *pc, int *sc, int *vc, int reg[8])
{
	int v[14] = { 0, 0, 0, 10, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0 };
	int i, n = 0;
	const char *p = line ? line : "";
	if (strncmp(p, "ARMOR:", 6) == 0)
		p += 6;
	if (p[0])
	{
		n = sscanf(p, "%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d",
			&v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
			&v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13]);
	}
	if (n < 6)
	{
		v[0] = 0; v[1] = 0; v[2] = 0; v[3] = 10; v[4] = 5; v[5] = 5;
		for (i = 6; i < 14; i++) v[i] = 0;
	}
	if (sp)  *sp  = fl_pin_int(v[0], 0, 1);
	if (ep)  *ep  = fl_pin_int(v[1], 0, 4);
	if (spp) *spp = fl_pin_int(v[2], 0, 4);
	if (pc)  *pc  = fl_pin_int(v[3], 0, 17);
	if (sc)  *sc  = fl_pin_int(v[4], 0, 17);
	if (vc)  *vc  = fl_pin_int(v[5], 0, 17);
	if (reg)
	{
		for (i = 0; i < 8; i++)
			reg[i] = fl_pin_int(v[6 + i], 0, 15);
	}
}

static const char *fl_find_matching_brace(const char *s, char open_ch, char close_ch)
{
	int depth = 0;
	int in_str = 0;
	int esc = 0;
	if (!s || *s != open_ch)
		return NULL;
	while (*s)
	{
		char ch = *s;
		if (in_str)
		{
			if (esc) esc = 0;
			else if (ch == '\\') esc = 1;
			else if (ch == '"') in_str = 0;
		}
		else
		{
			if (ch == '"') in_str = 1;
			else if (ch == open_ch) depth++;
			else if (ch == close_ch)
			{
				depth--;
				if (depth == 0)
					return s;
			}
		}
		s++;
	}
	return NULL;
}

static void fl_url_encode(const char *src, char *dst, size_t cap)
{
	static const char hx[] = "0123456789ABCDEF";
	size_t o = 0;
	if (!dst || cap == 0) return;
	dst[0] = '\0';
	if (!src) return;
	while (*src && o + 1 < cap)
	{
		unsigned char ch = (unsigned char)*src++;
		if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
			(ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~')
		{
			dst[o++] = (char)ch;
		}
		else if (o + 3 < cap)
		{
			dst[o++] = '%';
			dst[o++] = hx[(ch >> 4) & 0xF];
			dst[o++] = hx[ch & 0xF];
		}
		else
		{
			break;
		}
	}
	dst[o] = '\0';
}

__declspec(dllexport) int __cdecl faber_lite_get_extra_cosmetic(const char *key, char *out_val, size_t cap)
{
	static const int k_vs_fallback[16] = { 5, 0, 13, 10, 1, 2, 6, 9, 8, 14, 0, 13, 3, 5, 9, 7 };
	int vs = 0, fx = 0, ws = 0, as = 0, ve = 1, fxe = 1, wse = 1, ase = 1;
	int sp = 0, ep = 0, spp = 0, pc = 10, sc = 5, vc = 5;
	int reg[8] = { 0 };
	int ok = 0;
	if (out_val && cap > 0) out_val[0] = '\0';
	if (!key || !key[0] || !out_val || cap == 0) return 0;
	if (!g_fl.initialized) return 0;
	EnterCriticalSection(&g_fl.lock);
	fl_load_cosmetics_local(NULL);
	fl_parse_armor_line_fields(g_fl.armor_line, &sp, &ep, &spp, &pc, &sc, &vc, reg);
	vs = fl_pin_int(g_fl.visor_style, 0, 15);
	fx = fl_pin_int(g_fl.armor_fx, 0, 15);
	ws = fl_pin_int(g_fl.weapon_skin, 0, 15);
	as = fl_pin_int(g_fl.armor_skin, 0, 15);
	ve = g_fl.visor_enabled ? 1 : 0;
	fxe = g_fl.armor_fx_enabled ? 1 : 0;
	wse = g_fl.weapon_skins_enabled ? 1 : 0;
	ase = g_fl.armor_skins_enabled ? 1 : 0;
	if (strcmp(key, "visor_style") == 0)
	{
		snprintf(out_val, cap, "%d", vs);
		ok = 1;
	}
	else if (strcmp(key, "visor_fallback") == 0)
	{
		snprintf(out_val, cap, "%d", k_vs_fallback[vs]);
		ok = 1;
	}
	else if (strcmp(key, "armor_fx") == 0)
	{
		snprintf(out_val, cap, "%d", fx);
		ok = 1;
	}
	else if (strcmp(key, "weapon_skin") == 0)
	{
		snprintf(out_val, cap, "%d", ws);
		ok = 1;
	}
	else if (strcmp(key, "armor_skin") == 0)
	{
		snprintf(out_val, cap, "%d", as);
		ok = 1;
	}
	else if (strcmp(key, "visor_enabled") == 0)
	{
		snprintf(out_val, cap, "%d", ve);
		ok = 1;
	}
	else if (strcmp(key, "armor_fx_enabled") == 0)
	{
		snprintf(out_val, cap, "%d", fxe);
		ok = 1;
	}
	else if (strcmp(key, "weapon_skins_enabled") == 0)
	{
		snprintf(out_val, cap, "%d", wse);
		ok = 1;
	}
	else if (strcmp(key, "armor_skins_enabled") == 0)
	{
		snprintf(out_val, cap, "%d", ase);
		ok = 1;
	}
	else if (strcmp(key, "armor_line") == 0)
	{
		snprintf(out_val, cap, "ARMOR:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d",
			sp, ep, spp, pc, sc, vc,
			reg[0], reg[1], reg[2], reg[3], reg[4], reg[5], reg[6], reg[7]);
		ok = 1;
	}
	else if (strcmp(key, "armor_species") == 0)
	{
		snprintf(out_val, cap, "%d", sp);
		ok = 1;
	}
	else if (strcmp(key, "elite_preset") == 0)
	{
		snprintf(out_val, cap, "%d", ep);
		ok = 1;
	}
	else if (strcmp(key, "spartan_preset") == 0)
	{
		snprintf(out_val, cap, "%d", spp);
		ok = 1;
	}
	else if (strcmp(key, "armor_primary_color") == 0)
	{
		snprintf(out_val, cap, "%d", pc);
		ok = 1;
	}
	else if (strcmp(key, "armor_secondary_color") == 0)
	{
		snprintf(out_val, cap, "%d", sc);
		ok = 1;
	}
	else if (strcmp(key, "armor_visor_color") == 0)
	{
		snprintf(out_val, cap, "%d", vc);
		ok = 1;
	}
	else if (strcmp(key, "armor_regions") == 0)
	{
		snprintf(out_val, cap, "%d:%d:%d:%d:%d:%d:%d:%d",
			reg[0], reg[1], reg[2], reg[3], reg[4], reg[5], reg[6], reg[7]);
		ok = 1;
	}
	else if (strcmp(key, "cosmetics_file") == 0)
	{
		const char *env_cos = getenv("HALO_FABER_COSMETICS_FILE");
		if (env_cos && env_cos[0])
			snprintf(out_val, cap, "%s", env_cos);
		else if (g_fl.user_root[0])
			snprintf(out_val, cap, "%s\\cosmetics.txt", g_fl.user_root);
		ok = out_val[0] ? 1 : 0;
	}
	else if (strcmp(key, "cosmetics_version") == 0)
	{
		snprintf(out_val, cap, "%s", FL_VERSION_STR);
		ok = 1;
	}
	LeaveCriticalSection(&g_fl.lock);
	return ok;
}

__declspec(dllexport) int __cdecl faber_lite_fetch_lobby_armor(const char *gamertags_csv, char *out_buf, size_t cap)
{
	char enc_csv[640], path[768];
	char *resp;
	const char *arr, *arr_end, *cur;
	size_t used = 0;
	int count = 0;

	if (out_buf && cap > 0) out_buf[0] = '\0';
	if (!g_fl.initialized || !gamertags_csv || !gamertags_csv[0] || !out_buf || cap < 64)
		return -1;

	fl_url_encode(gamertags_csv, enc_csv, sizeof(enc_csv));
	if (!enc_csv[0]) return 0;

	resp = (char *)calloc(1, 32768);
	if (!resp) return -1;
	snprintf(path, sizeof(path), "/api/social?action=lobby_armor&lobby_names=%s", enc_csv);
	if (!fl_core_http_req("GET", path, "", NULL, resp, 32768) || !strstr(resp, "\"ok\":true"))
	{
		free(resp);
		return -1;
	}

	arr = strstr(resp, "\"lobby_cosmetics\"");
	arr = arr ? strchr(arr, '[') : NULL;
	arr_end = arr ? fl_find_matching_brace(arr, '[', ']') : NULL;
	cur = arr ? (arr + 1) : NULL;
	while (cur && arr_end && cur < arr_end)
	{
		const char *obj = strchr(cur, '{');
		const char *end = (obj && obj < arr_end) ? fl_find_matching_brace(obj, '{', '}') : NULL;
		char obj_buf[1024], gt[48] = "";
		size_t n;
		if (!obj || !end || end > arr_end) break;
		n = (size_t)(end - obj + 1);
		if (n >= sizeof(obj_buf)) n = sizeof(obj_buf) - 1;
		memcpy(obj_buf, obj, n);
		obj_buf[n] = '\0';
		fl_core_extract_json_str(obj_buf, "gamertag", gt, sizeof(gt));
		if (gt[0])
		{
			const char *sub = strstr(obj_buf, "\"armor_loadout\"");
			const char *sub_open = sub ? strchr(sub, '{') : NULL;
			const char *sub_close = sub_open ? fl_find_matching_brace(sub_open, '{', '}') : NULL;
			if (sub_open && sub_close && sub_close > sub_open)
			{
				char ar_buf[512];
				size_t aln = (size_t)(sub_close - sub_open + 1);
				int sp = 0, ep = 0, spp = 0, pc = 10, sc = 5, vc = 5;
				int vs = 0, fx = 0, ws = 0, as = 0;
				int reg[8] = { 0 };
				const char *reg_p;
				if (aln >= sizeof(ar_buf)) aln = sizeof(ar_buf) - 1;
				memcpy(ar_buf, sub_open, aln);
				ar_buf[aln] = '\0';
				fl_core_extract_json_int(ar_buf, "species", &sp);
				fl_core_extract_json_int(ar_buf, "elite_preset", &ep);
				fl_core_extract_json_int(ar_buf, "spartan_preset", &spp);
				fl_core_extract_json_int(ar_buf, "primary_color", &pc);
				fl_core_extract_json_int(ar_buf, "secondary_color", &sc);
				fl_core_extract_json_int(ar_buf, "visor_color", &vc);
				fl_core_extract_json_int(ar_buf, "visor_style", &vs);
				fl_core_extract_json_int(ar_buf, "armor_fx", &fx);
				fl_core_extract_json_int(ar_buf, "weapon_skin", &ws);
				fl_core_extract_json_int(ar_buf, "armor_skin", &as);
				reg_p = strstr(ar_buf, "\"regions\"");
				if (reg_p) reg_p = strchr(reg_p, '[');
				if (reg_p)
				{
					int r[8] = { 0 };
					if (sscanf(reg_p, "[%d,%d,%d,%d,%d,%d,%d,%d]",
						&r[0], &r[1], &r[2], &r[3], &r[4], &r[5], &r[6], &r[7]) >= 4)
					{
						int k;
						for (k = 0; k < 8; k++) reg[k] = fl_pin_int(r[k], 0, 15);
					}
				}
				{
					int w = snprintf(out_buf + used, cap - used,
						"%s|ARMOR:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d|%d:%d:%d:%d\n",
						gt,
						fl_pin_int(sp, 0, 1), fl_pin_int(ep, 0, 4), fl_pin_int(spp, 0, 4),
						fl_pin_int(pc, 0, 17), fl_pin_int(sc, 0, 17), fl_pin_int(vc, 0, 17),
						reg[0], reg[1], reg[2], reg[3], reg[4], reg[5], reg[6], reg[7],
						fl_pin_int(vs, 0, 15), fl_pin_int(fx, 0, 15),
						fl_pin_int(ws, 0, 15), fl_pin_int(as, 0, 15));
					if (w > 0 && used + (size_t)w < cap)
					{
						used += (size_t)w;
						count++;
					}
				}
			}
		}
		cur = end + 1;
	}
	free(resp);
	return count;
}

__declspec(dllexport) int __cdecl faber_lite_set_local_armor(const char *armor_line)
{
	int v[14] = { 0, 0, 0, 10, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0 };
	int i, n;
	const char *p;
	void (*cb_fn)(void) = NULL;
	long long now_rev;

	if (!g_fl.initialized || !armor_line || !armor_line[0])
		return 0;
	p = (strncmp(armor_line, "ARMOR:", 6) == 0) ? (armor_line + 6) : armor_line;
	n = sscanf(p, "%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d",
		&v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
		&v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13]);
	if (n < 6)
		return 0;
	for (i = n; i < 14; i++) v[i] = 0;

	EnterCriticalSection(&g_fl.lock);
	snprintf(g_fl.armor_line, sizeof(g_fl.armor_line),
		"%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d",
		fl_pin_int(v[0], 0, 1), fl_pin_int(v[1], 0, 4), fl_pin_int(v[2], 0, 4),
		fl_pin_int(v[3], 0, 17), fl_pin_int(v[4], 0, 17), fl_pin_int(v[5], 0, 17),
		fl_pin_int(v[6], 0, 15), fl_pin_int(v[7], 0, 15),
		fl_pin_int(v[8], 0, 15), fl_pin_int(v[9], 0, 15),
		fl_pin_int(v[10], 0, 15), fl_pin_int(v[11], 0, 15),
		fl_pin_int(v[12], 0, 15), fl_pin_int(v[13], 0, 15));
	now_rev = (long long)time(NULL);
	if (now_rev <= g_fl.cosmetics_rev) now_rev = g_fl.cosmetics_rev + 1;
	g_fl.cosmetics_rev = now_rev;
	g_fl.has_cosmetics = 1;
	fl_save_cosmetics_local_cache();
	cb_fn = g_fl.cb.on_cosmetics_updated;
	LeaveCriticalSection(&g_fl.lock);

	if (cb_fn)
		cb_fn();
	return 1;
}

#pragma pack(push, 4)
struct fl_voice_ipc_block
{
	unsigned int magic;
	unsigned int version;
	unsigned int seq;
	unsigned int updated_tick_ms;
	unsigned int party_active;
	unsigned int mic_muted;
	unsigned int talker_count;
	struct {
		char gamertag[40];
		float level;
	} talkers[8];
};
#pragma pack(pop)

/* Optional ABI-v1-preserving export: reads active Fireteam voice speakers from FaberOnline.exe shared memory. */
__declspec(dllexport) int __cdecl faber_lite_get_voice_talkers(char *out_buf, size_t cap)
{
	HANDLE hmap;
	const struct fl_voice_ipc_block *blk;
	DWORD now_ms;
	unsigned int i, n;
	size_t used = 0;
	int w;

	if (!out_buf || cap < 8)
		return 0;
	out_buf[0] = '\0';
	hmap = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\FaberOnline_VoiceTalkers_v1");
	if (!hmap)
		return 0;
	blk = (const struct fl_voice_ipc_block *)MapViewOfFile(hmap, FILE_MAP_READ, 0, 0, sizeof(*blk));
	if (!blk)
	{
		CloseHandle(hmap);
		return 0;
	}
	now_ms = GetTickCount();
	if (blk->magic != 0x46565431u || blk->version != 1u || (now_ms - blk->updated_tick_ms) > 2000u)
	{
		UnmapViewOfFile(blk);
		CloseHandle(hmap);
		return 0;
	}
	w = snprintf(out_buf, cap, "%u|%u|", blk->party_active ? 1u : 0u, blk->mic_muted ? 1u : 0u);
	if (w > 0) used = (size_t)w;
	n = blk->talker_count;
	if (n > 8u) n = 8u;
	for (i = 0; i < n && used + 8 < cap; i++)
	{
		char name[40];
		size_t j;
		snprintf(name, sizeof(name), "%s", blk->talkers[i].gamertag);
		for (j = 0; name[j]; j++)
			if (name[j] == '|' || name[j] == ',' || name[j] == ':') name[j] = '_';
		w = snprintf(out_buf + used, cap - used, "%s%s:%.2f",
			(i > 0) ? "," : "", name, (double)blk->talkers[i].level);
		if (w > 0 && used + (size_t)w < cap) used += (size_t)w;
	}
	UnmapViewOfFile(blk);
	CloseHandle(hmap);
	return (int)n;
}
