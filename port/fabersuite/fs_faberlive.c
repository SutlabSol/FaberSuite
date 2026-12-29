#include "fs_faberlive.h"
#include "fs_cloud_saves.h"
#include "fs_ogg_opus.h"
#include "sha256.h"
#include "monocypher-ed25519.h"

#define JSMN_STATIC
#include "jsmn.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <shellapi.h>
#endif

int win32_webview_available(void);
int win32_webview_open(
	SDL_Window *window,
	const char *data_root,
	const char *url,
	int x, int y, int w, int h,
	unsigned long accent_argb,
	unsigned long panel_argb,
	unsigned long panel_bot_argb);
void win32_webview_set_bounds(int x, int y, int w, int h, int visible);
void win32_webview_go_back(void);
void win32_webview_reload(void);
void win32_webview_close(void);
void win32_webview_update(void);
int win32_webview_is_open(void);
int win32_webview_is_loading(void);
int win32_webview_poll_close_requested(void);
void win32_webview_get_url(char *out, unsigned long cap);

static const struct fs_chat_room_desc k_chat_rooms[FS_ROOM_COUNT] = {
	{ "global",          "#Global",          "#Global",  "ALL" },
	{ "faberce",         "#FaberCE",         "#FaberCE", "FABERCE" },
	{ "openforge",       "#OpenForge",       "#Forge",   "FORGE" },
	{ "spv3",            "#SPV3",            "#SPV3",    "SPV3" },
	{ "stubbs",          "#Stubbs",          "#Stubbs",  "STUBBS" },
	{ "xbox",            "#Original-Xbox",   "#Xbox",    "XBOX" }
};

const struct fs_chat_room_desc *fs_faberlive_room_get(int index)
{
	if (index < 0 || index >= FS_ROOM_COUNT)
		return &k_chat_rooms[0];
	return &k_chat_rooms[index];
}

static void bytes_to_hex(const unsigned char *in, size_t n, char *out, int upper)
{
	static const char *lo = "0123456789abcdef";
	static const char *hi = "0123456789ABCDEF";
	const char *tbl = upper ? hi : lo;
	size_t i;
	for (i = 0; i < n; i++)
	{
		out[i * 2] = tbl[(in[i] >> 4) & 0xF];
		out[i * 2 + 1] = tbl[in[i] & 0xF];
	}
	out[n * 2] = '\0';
}

static void sha256_bytes(const void *data, size_t len, unsigned char out[32])
{
	struct sha256 ctx;
	sha256_begin(&ctx);
	sha256_add(&ctx, data, (int)len);
	sha256_end(&ctx, out);
}

static void hmac_sha256_hex(const char *key, size_t key_len, const unsigned char *msg, size_t msg_len, char out_hex[65])
{
	unsigned char k_pad[64], i_pad[64], o_pad[64], i_dig[32], f_dig[32];
	struct sha256 ctx;
	size_t i;
	memset(k_pad, 0, sizeof(k_pad));
	if (key_len > 64)
		sha256_bytes(key, key_len, k_pad);
	else
		memcpy(k_pad, key, key_len);
	for (i = 0; i < 64; i++)
	{
		i_pad[i] = (unsigned char)(k_pad[i] ^ 0x36U);
		o_pad[i] = (unsigned char)(k_pad[i] ^ 0x5CU);
	}
	sha256_begin(&ctx);
	sha256_add(&ctx, i_pad, 64);
	sha256_add(&ctx, msg, (int)msg_len);
	sha256_end(&ctx, i_dig);

	sha256_begin(&ctx);
	sha256_add(&ctx, o_pad, 64);
	sha256_add(&ctx, i_dig, 32);
	sha256_end(&ctx, f_dig);

	bytes_to_hex(f_dig, 32, out_hex, 0);
}

static void derive_wire_auth_secret(const char *stats_key, char out_hex[65])
{
	char preimage[96];
	unsigned char dig[32];
	snprintf(preimage, sizeof(preimage), "faber_auth_v1:%s", (stats_key && stats_key[0]) ? stats_key : "0");
	sha256_bytes(preimage, strlen(preimage), dig);
	bytes_to_hex(dig, 32, out_hex, 0);
}

static void derive_ed25519_keypair(
	const char *stats_key,
	unsigned char out_sk[64],
	unsigned char out_pk[32],
	char out_prefixed[80])
{
	char preimage[96];
	unsigned char seed[32], seed_copy[32];
	unsigned char sk[64], pk[32];
	char pub_hex[65];

	snprintf(preimage, sizeof(preimage), "faber_ed25519_v1:%s", (stats_key && stats_key[0]) ? stats_key : "0");
	sha256_bytes(preimage, strlen(preimage), seed);
	memcpy(seed_copy, seed, sizeof(seed_copy));
	crypto_ed25519_key_pair(sk, pk, seed_copy);
	memset(seed, 0, sizeof(seed));

	if (out_sk) memcpy(out_sk, sk, 64);
	if (out_pk) memcpy(out_pk, pk, 32);
	if (out_prefixed)
	{
		bytes_to_hex(pk, 32, pub_hex, 0);
		snprintf(out_prefixed, 80, "ed25519:%s", pub_hex);
	}
	memset(sk, 0, sizeof(sk));
}

static int pin_int(int v, int lo, int hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

void fs_faberlive_cosmetics_set_defaults(struct fs_faberce_cosmetics *c)
{
	int i;
	if (!c) return;
	memset(c, 0, sizeof(*c));
	c->fg = 0;
	c->bg = 1;
	c->secondary_layer = 1;
	c->primary_color = 11;
	c->secondary_color = 0;
	c->background_color = 3;
	c->nameplate = 0;
	c->nameplate_enabled = 1;
	c->nameplate_corner = 0;
	c->country_idx = 0;
	c->clan_tag[0] = '\0';
	c->armor_species = 0;
	c->elite_preset = 0;
	c->spartan_preset = 0;
	c->armor_primary = 11;
	c->armor_secondary = 0;
	c->armor_visor = 4;
	c->visor_style = 0;
	c->armor_fx = 0;
	c->weapon_skin = 0;
	c->armor_skin = 0;
	c->visor_enabled = 1;
	c->armor_fx_enabled = 1;
	c->weapon_skins_enabled = 1;
	c->armor_skins_enabled = 1;
	for (i = 0; i < 8; i++) c->armor_regions[i] = 0;
}

static int resolve_shared_user_dir(char *out, size_t cap)
{
	if (!out || cap == 0) return 0;
#ifdef _WIN32
	{
		char local_app[512];
		if (GetEnvironmentVariableA("LOCALAPPDATA", local_app, sizeof(local_app)) > 0)
		{
			snprintf(out, cap, "%s\\FaberOnline", local_app);
			CreateDirectoryA(out, NULL);
			return 1;
		}
	}
#endif
	return 0;
}

static int parse_cosmetics_file(const char *path, struct fs_faberce_cosmetics *c)
{
	char line[256];
	FILE *fp;
	if (!path || !path[0] || !c) return 0;
	fp = fopen(path, "r");
	if (!fp) return 0;
	c->has_file = 1;
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "EMBLEM:", 7) == 0)
		{
			int fg = 0, bg = 1, sec = 1, c1 = 11, c2 = 0, c3 = 3, np = 0;
			if (sscanf(line + 7, "%d:%d:%d:%d:%d:%d:%d", &fg, &bg, &sec, &c1, &c2, &c3, &np) >= 6)
			{
				c->fg = pin_int(fg, 0, 195);
				c->bg = pin_int(bg, 0, 15);
				c->secondary_layer = sec ? 1 : 0;
				c->primary_color = pin_int(c1, 0, 17);
				c->secondary_color = pin_int(c2, 0, 17);
				c->background_color = pin_int(c3, 0, 17);
				c->nameplate = pin_int(np, 0, 511);
			}
		}
		else if (strncmp(line, "ARMOR:", 6) == 0)
		{
			int sp = 0, ep = 0, spp = 0, ac1 = 11, ac2 = 0, av = 4, r[8] = { 0 };
			int got = sscanf(line + 6, "%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d",
				&sp, &ep, &spp, &ac1, &ac2, &av, &r[0], &r[1], &r[2], &r[3], &r[4], &r[5], &r[6], &r[7]);
			if (got >= 6)
			{
				int k;
				c->armor_species = pin_int(sp, 0, 1);
				c->elite_preset = pin_int(ep, 0, 4);
				c->spartan_preset = pin_int(spp, 0, 4);
				c->armor_primary = pin_int(ac1, 0, 17);
				c->armor_secondary = pin_int(ac2, 0, 17);
				c->armor_visor = pin_int(av, 0, 17);
				for (k = 0; k < 8; k++) c->armor_regions[k] = pin_int(r[k], 0, 15);
			}
		}
		else if (strncmp(line, "VISOR_STYLE:", 12) == 0)
		{
			int vs = 0;
			if (sscanf(line + 12, "%d", &vs) == 1) c->visor_style = pin_int(vs, 0, 15);
		}
		else if (strncmp(line, "FX_ID:", 6) == 0)
		{
			int fx = 0;
			if (sscanf(line + 6, "%d", &fx) == 1) c->armor_fx = pin_int(fx, 0, 15);
		}
		else if (strncmp(line, "VISOR_ENABLED:", 14) == 0)
		{
			c->visor_enabled = atoi(line + 14) ? 1 : 0;
		}
		else if (strncmp(line, "FX_ENABLED:", 11) == 0)
		{
			c->armor_fx_enabled = atoi(line + 11) ? 1 : 0;
		}
		else if (strncmp(line, "WSKIN_ID:", 9) == 0)
		{
			int ws = 0;
			if (sscanf(line + 9, "%d", &ws) == 1) c->weapon_skin = pin_int(ws, 0, 15);
		}
		else if (strncmp(line, "ASKIN_ID:", 9) == 0)
		{
			int as = 0;
			if (sscanf(line + 9, "%d", &as) == 1) c->armor_skin = pin_int(as, 0, 15);
		}
		else if (strncmp(line, "WSKIN_ENABLED:", 14) == 0)
		{
			c->weapon_skins_enabled = atoi(line + 14) ? 1 : 0;
		}
		else if (strncmp(line, "ASKIN_ENABLED:", 14) == 0)
		{
			c->armor_skins_enabled = atoi(line + 14) ? 1 : 0;
		}
		else if (strncmp(line, "COUNTRY:", 8) == 0)
		{
			int ci = 0;
			if (sscanf(line + 8, "%d", &ci) == 1) c->country_idx = pin_int(ci, 0, 23);
		}
		else if (strncmp(line, "CLAN:", 5) == 0)
		{
			snprintf(c->clan_tag, sizeof(c->clan_tag), "%s", line + 5);
		}
		else if (strncmp(line, "NAMEPLATE_DISPLAY:", 18) == 0)
		{
			c->nameplate_enabled = atoi(line + 18) ? 1 : 0;
		}
		else if (strncmp(line, "NAMEPLATE_CORNER:", 17) == 0)
		{
			c->nameplate_corner = pin_int(atoi(line + 17), 0, 3);
		}
		else if (strncmp(line, "COSMETICS_REV:", 14) == 0)
		{
			long long rv = _strtoi64(line + 14, NULL, 10);
			if (rv > 0) c->cosmetics_rev = rv;
		}
	}
	fclose(fp);
	return 1;
}

static int write_cosmetics_file(const char *path, const struct fs_faberce_cosmetics *c)
{
	char tmp_path[640];
	FILE *fp;
	if (!path || !path[0] || !c) return 0;
	snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
	fp = fopen(tmp_path, "wb");
	if (!fp) return 0;
	fprintf(fp, "EMBLEM:%d:%d:%d:%d:%d:%d:%d\n",
		pin_int(c->fg, 0, 195), pin_int(c->bg, 0, 15), c->secondary_layer ? 1 : 0,
		pin_int(c->primary_color, 0, 17), pin_int(c->secondary_color, 0, 17),
		pin_int(c->background_color, 0, 17), pin_int(c->nameplate, 0, 511));
	fprintf(fp, "ARMOR:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d\n",
		pin_int(c->armor_species, 0, 1), pin_int(c->elite_preset, 0, 4), pin_int(c->spartan_preset, 0, 4),
		pin_int(c->armor_primary, 0, 17), pin_int(c->armor_secondary, 0, 17), pin_int(c->armor_visor, 0, 17),
		c->armor_regions[0], c->armor_regions[1], c->armor_regions[2], c->armor_regions[3],
		c->armor_regions[4], c->armor_regions[5], c->armor_regions[6], c->armor_regions[7]);
	fprintf(fp, "VISOR_STYLE:%d\n", pin_int(c->visor_style, 0, 15));
	fprintf(fp, "FX_ID:%d\n", pin_int(c->armor_fx, 0, 15));
	fprintf(fp, "WSKIN_ID:%d\n", pin_int(c->weapon_skin, 0, 15));
	fprintf(fp, "ASKIN_ID:%d\n", pin_int(c->armor_skin, 0, 15));
	fprintf(fp, "VISOR_ENABLED:%d\n", c->visor_enabled ? 1 : 0);
	fprintf(fp, "FX_ENABLED:%d\n", c->armor_fx_enabled ? 1 : 0);
	fprintf(fp, "WSKIN_ENABLED:%d\n", c->weapon_skins_enabled ? 1 : 0);
	fprintf(fp, "ASKIN_ENABLED:%d\n", c->armor_skins_enabled ? 1 : 0);
	fprintf(fp, "COUNTRY:%d\n", pin_int(c->country_idx, 0, 23));
	fprintf(fp, "CLAN:%s\n", c->clan_tag);
	fprintf(fp, "NAMEPLATE_DISPLAY:%d\n", c->nameplate_enabled ? 1 : 0);
	fprintf(fp, "NAMEPLATE_CORNER:%d\n", pin_int(c->nameplate_corner, 0, 3));
	fprintf(fp, "COSMETICS_REV:%lld\n", c->cosmetics_rev);
	fflush(fp);
	fclose(fp);
#ifdef _WIN32
	if (!MoveFileExA(tmp_path, path, MOVEFILE_REPLACE_EXISTING))
	{
		remove(tmp_path);
		return 0;
	}
#else
	if (rename(tmp_path, path) != 0)
	{
		remove(tmp_path);
		return 0;
	}
#endif
	return 1;
}

int fs_faberlive_cosmetics_load(const char *suite_root, struct fs_faberce_cosmetics *c)
{
	char suite_path[600] = "", shared_dir[600], shared_path[600] = "";
	int has_suite = 0, has_shared = 0, use_shared = 0;
	if (!c) return 0;
	fs_faberlive_cosmetics_set_defaults(c);
	if (suite_root && suite_root[0])
		snprintf(suite_path, sizeof(suite_path), "%s\\Suite\\FaberLive_data\\faberce_cosmetics.txt", suite_root);
	if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
		snprintf(shared_path, sizeof(shared_path), "%s\\cosmetics.txt", shared_dir);

#ifdef _WIN32
	{
		WIN32_FILE_ATTRIBUTE_DATA fa_suite, fa_shared;
		has_suite = (suite_path[0] && GetFileAttributesExA(suite_path, GetFileExInfoStandard, &fa_suite)) ? 1 : 0;
		has_shared = (shared_path[0] && GetFileAttributesExA(shared_path, GetFileExInfoStandard, &fa_shared)) ? 1 : 0;
		if (has_shared && (!has_suite || CompareFileTime(&fa_shared.ftLastWriteTime, &fa_suite.ftLastWriteTime) > 0))
			use_shared = 1;
	}
#else
	has_suite = suite_path[0] ? 1 : 0;
#endif

	if (use_shared)
	{
		if (parse_cosmetics_file(shared_path, c))
		{
			if (suite_path[0])
			{
				char suite_dir[600], id_dir[600];
				snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", suite_root);
				snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", suite_root);
#ifdef _WIN32
				CreateDirectoryA(suite_dir, NULL);
				CreateDirectoryA(id_dir, NULL);
#endif
				write_cosmetics_file(suite_path, c);
			}
			return 1;
		}
	}
	if (has_suite && parse_cosmetics_file(suite_path, c))
	{
		if (shared_path[0] && !has_shared)
			write_cosmetics_file(shared_path, c);
		return 1;
	}
	if (has_shared && parse_cosmetics_file(shared_path, c))
		return 1;
	return 0;
}

int fs_faberlive_cosmetics_save(struct fs_faberlive_state *st)
{
	char suite_dir[600], id_dir[600], path[600], shared_dir[600], shared_path[600];
	struct fs_faberce_cosmetics *c;
	int ok = 0;
	if (!st || !st->suite_root[0]) return 0;
	c = &st->cosmetics;
	{
		long long now_rev = (long long)time(NULL);
		if (now_rev <= c->cosmetics_rev) now_rev = c->cosmetics_rev + 1;
		c->cosmetics_rev = now_rev;
	}
	snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", st->suite_root);
	snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", st->suite_root);
#ifdef _WIN32
	CreateDirectoryA(suite_dir, NULL);
	CreateDirectoryA(id_dir, NULL);
#endif
	snprintf(path, sizeof(path), "%s\\faberce_cosmetics.txt", id_dir);
	ok = write_cosmetics_file(path, c);
	if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
	{
		snprintf(shared_path, sizeof(shared_path), "%s\\cosmetics.txt", shared_dir);
		if (write_cosmetics_file(shared_path, c))
			ok = 1;
	}
	if (!ok) return 0;
	c->dirty_local = 0;
	c->has_file = 1;
#ifdef _WIN32
	InterlockedExchange(&st->req_heartbeat, 1);
	InterlockedExchange(&st->req_hubs_save_global, 1);
	if (st->account_signed_in && st->session_token[0])
		InterlockedOr(&st->req_cloud_push_mask, (1L << FS_CLOUD_SCOPE_SUITE));
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
	return 1;
}

static unsigned long fnv1a_step_u32(unsigned long hash, const void *data, size_t len)
{
	const unsigned char *bytes = (const unsigned char *)data;
	size_t i;
	for (i = 0; i < len; i++)
	{
		hash ^= (unsigned long)bytes[i];
		hash *= 16777619UL;
	}
	return hash;
}

static int read_win_hardware_id_source(char *text, size_t size)
{
#ifdef _WIN32
	DWORD table_size = GetSystemFirmwareTable('RSMB', 0, NULL, 0);
	HKEY key;
	if (!text || size < 33) return 0;
	text[0] = '\0';
	if (table_size > 8 && table_size < 1024 * 1024)
	{
		BYTE *table = (BYTE *)malloc(table_size);
		if (table && GetSystemFirmwareTable('RSMB', 0, table, table_size) == table_size)
		{
			DWORD length = *(DWORD *)(table + 4);
			BYTE *structure = table + 8;
			BYTE *end = table + 8 + (length < table_size - 8 ? length : table_size - 8);
			while (structure + 4 <= end && structure[1] >= 4 && structure[1] <= end - structure)
			{
				BYTE *strings = structure + structure[1];
				if (structure[0] == 1 && structure[1] >= 0x18)
				{
					BYTE *uuid = structure + 8;
					int zeros = 1, ones = 1, idx;
					for (idx = 0; idx < 16; idx++)
					{
						zeros &= (uuid[idx] == 0x00);
						ones &= (uuid[idx] == 0xFF);
					}
					if (!zeros && !ones)
					{
						for (idx = 0; idx < 16; idx++)
							snprintf(text + 2 * idx, 3, "%02x", uuid[idx]);
						free(table);
						return 1;
					}
					break;
				}
				if (structure[0] == 127) break;
				while (strings + 1 < end && (strings[0] || strings[1])) strings++;
				structure = strings + 2;
			}
		}
		free(table);
	}
	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
	{
		DWORD type = 0, value_size = (DWORD)(size - 1);
		LONG rc = RegQueryValueExA(key, "MachineGuid", NULL, &type, (BYTE *)text, &value_size);
		RegCloseKey(key);
		if (rc == ERROR_SUCCESS && type == REG_SZ && value_size > 0)
		{
			text[size - 1] = '\0';
			return text[0] ? 1 : 0;
		}
	}
#else
	(void)text; (void)size;
#endif
	return 0;
}

int fs_faberlive_derive_pc_hardware_identity(char *out_player_id, size_t id_sz, char *out_stats_key, size_t key_sz)
{
	char source[256], dig_hex[65], hw_hex[33];
	unsigned long h1 = 2166136261UL ^ 0xA5A5A5A5UL;
	unsigned long h2 = 2166136261UL ^ 0x9E3779B9UL;
	unsigned long h3 = 2166136261UL ^ 0x85EBCA6BUL;
	unsigned long h4 = 2166136261UL ^ 0xC2B2AE35UL;
	size_t len;

	if (!out_player_id || id_sz < 17 || !out_stats_key || key_sz < 33) return 0;
	if (!read_win_hardware_id_source(source, sizeof(source))) return 0;

	/* Exact match with p2p_hardware_id() ("halo-ce-universal hardware id v1", 16 bytes -> 32 lowercase hex) */
	hmac_sha256_hex("halo-ce-universal hardware id v1", 32, (const unsigned char *)source, strlen(source), dig_hex);
	memcpy(hw_hex, dig_hex, 32);
	hw_hex[32] = '\0';
	len = 32;

	/* Exact match with firefight_stats.c derive_device_linked_identity() */
	h1 = fnv1a_step_u32(h1, hw_hex, len);
	h2 = fnv1a_step_u32(h2, hw_hex, len / 2);
	h3 = fnv1a_step_u32(h3, hw_hex + (len / 2), len - (len / 2));
	h4 = fnv1a_step_u32(h4, &h1, sizeof(h1));
	h4 = fnv1a_step_u32(h4, &h2, sizeof(h2));

	snprintf(out_stats_key, key_sz, "%08lX%08lX%08lX%08lX", h1, h2, h3, h4);
	snprintf(out_player_id, id_sz, "%08lX%08lX", h1 ^ h3, h2 ^ h4);
	return 1;
}

const char *fs_faberlive_active_profile_id(const struct fs_faberlive_state *st)
{
	if (!st) return "";
	if (st->account_signed_in && st->account_primary_device_id[0])
		return st->account_primary_device_id;
	return st->player_id;
}

static void save_local_profile_prefs(const struct fs_faberlive_state *st)
{
	char suite_dir[600], id_dir[600], pref_path[600];
	FILE *fp;
	if (!st || !st->suite_root[0]) return;
	snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", st->suite_root);
	snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", st->suite_root);
#ifdef _WIN32
	CreateDirectoryA(suite_dir, NULL);
	CreateDirectoryA(id_dir, NULL);
#endif
	snprintf(pref_path, sizeof(pref_path), "%s\\profile_local.txt", id_dir);
	fp = fopen(pref_path, "w");
	if (fp)
	{
		fprintf(fp, "gamertag=%s\npresence=%d\n", st->gamertag, st->presence_mode);
		fclose(fp);
	}
}

static void save_account_session(const struct fs_faberlive_state *st)
{
	char suite_dir[600], id_dir[600], sess_path[600], shared_dir[600], shared_sess[600];
	FILE *fp;
	if (!st || !st->suite_root[0]) return;
	snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", st->suite_root);
	snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", st->suite_root);
#ifdef _WIN32
	CreateDirectoryA(suite_dir, NULL);
	CreateDirectoryA(id_dir, NULL);
#endif
	snprintf(sess_path, sizeof(sess_path), "%s\\account_session.txt", id_dir);
	if (!st->account_signed_in || !st->session_token[0])
	{
		remove(sess_path);
		if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
		{
			snprintf(shared_sess, sizeof(shared_sess), "%s\\account_session.txt", shared_dir);
			remove(shared_sess);
		}
		return;
	}
	fp = fopen(sess_path, "w");
	if (fp)
	{
		fprintf(fp, "token=%s\nuser_id=%s\nusername=%s\nprofile_name=%s\nprimary_device_id=%s\nlinked_count=%d\nthis_pc_linked=%d\n",
			st->session_token, st->account_user_id, st->account_username,
			st->account_profile_name, st->account_primary_device_id,
			st->linked_device_count, st->this_pc_linked);
		fclose(fp);
	}
	if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
	{
		snprintf(shared_sess, sizeof(shared_sess), "%s\\account_session.txt", shared_dir);
		fp = fopen(shared_sess, "w");
		if (fp)
		{
			fprintf(fp, "token=%s\nuser_id=%s\nusername=%s\nprofile_name=%s\nprimary_device_id=%s\nlinked_count=%d\nthis_pc_linked=%d\n",
				st->session_token, st->account_user_id, st->account_username,
				st->account_profile_name, st->account_primary_device_id,
				st->linked_device_count, st->this_pc_linked);
			fclose(fp);
		}
	}
}

static int url_is_safe_http(const char *url)
{
	if (!url || !url[0]) return 0;
	if (_strnicmp(url, "https://", 8) == 0) return 1;
	if (_strnicmp(url, "http://127.0.0.1/", 17) == 0 ||
		_strnicmp(url, "http://127.0.0.1:", 17) == 0 ||
		_strnicmp(url, "http://localhost/", 17) == 0 ||
		_strnicmp(url, "http://localhost:", 17) == 0)
		return 1;
	return 0;
}

static void load_account_session(struct fs_faberlive_state *st)
{
	char suite_path[600], shared_dir[600], shared_path[600] = "", line[256];
	const char *use_path = NULL;
	FILE *fp;
	if (!st || !st->suite_root[0]) return;
	snprintf(suite_path, sizeof(suite_path), "%s\\Suite\\FaberLive_data\\account_session.txt", st->suite_root);
	if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
		snprintf(shared_path, sizeof(shared_path), "%s\\account_session.txt", shared_dir);
#ifdef _WIN32
	{
		WIN32_FILE_ATTRIBUTE_DATA fa_suite, fa_shared;
		int has_suite = GetFileAttributesExA(suite_path, GetFileExInfoStandard, &fa_suite) ? 1 : 0;
		int has_shared = (shared_path[0] && GetFileAttributesExA(shared_path, GetFileExInfoStandard, &fa_shared)) ? 1 : 0;
		if (has_shared && (!has_suite || CompareFileTime(&fa_shared.ftLastWriteTime, &fa_suite.ftLastWriteTime) > 0))
			use_path = shared_path;
		else if (has_suite)
			use_path = suite_path;
	}
#else
	use_path = suite_path;
#endif
	if (!use_path) return;
	fp = fopen(use_path, "r");
	if (!fp) return;
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "token=", 6) == 0) snprintf(st->session_token, sizeof(st->session_token), "%s", line + 6);
		else if (strncmp(line, "user_id=", 8) == 0) snprintf(st->account_user_id, sizeof(st->account_user_id), "%s", line + 8);
		else if (strncmp(line, "username=", 9) == 0) snprintf(st->account_username, sizeof(st->account_username), "%s", line + 9);
		else if (strncmp(line, "profile_name=", 13) == 0) snprintf(st->account_profile_name, sizeof(st->account_profile_name), "%s", line + 13);
		else if (strncmp(line, "primary_device_id=", 18) == 0) snprintf(st->account_primary_device_id, sizeof(st->account_primary_device_id), "%s", line + 18);
		else if (strncmp(line, "linked_count=", 13) == 0) st->linked_device_count = atoi(line + 13);
		else if (strncmp(line, "this_pc_linked=", 15) == 0) st->this_pc_linked = atoi(line + 15) ? 1 : 0;
	}
	fclose(fp);
	if (st->session_token[0]) st->account_signed_in = 1;
}

static void init_default_stats(struct fs_faberlive_state *st)
{
	static const char *const k_game_ids[4] = { "faberce", "openforge", "spv3", "stubbs" };
	int i;
	memset(&st->stats, 0, sizeof(st->stats));
	st->stats.mcc_tour = 1;
	st->stats.mcc_rank = 1;
	for (i = 0; i < 4; i++)
		snprintf(st->stats.games[i].game_id, sizeof(st->stats.games[i].game_id), "%s", k_game_ids[i]);
}

static void load_or_create_identity(struct fs_faberlive_state *st)
{
	char suite_dir[600], id_dir[600], id_path[600], legacy_path[600], pref_path[600];
	FILE *fp;

	snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", st->suite_root);
	snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", st->suite_root);
#ifdef _WIN32
	CreateDirectoryA(suite_dir, NULL);
	CreateDirectoryA(id_dir, NULL);
#endif
	snprintf(id_path, sizeof(id_path), "%s\\device_identity.txt", id_dir);
	snprintf(legacy_path, sizeof(legacy_path), "%s\\FaberLive_data\\device_identity.txt", st->suite_root);
	fp = fopen(id_path, "r");
	if (!fp) fp = fopen(legacy_path, "r");
	if (fp)
	{
		char saved_id[24] = "", saved_key[40] = "";
		if (fscanf(fp, "%16[^:\r\n]:%32[^\r\n]", saved_id, saved_key) == 2 &&
			strlen(saved_id) >= 8 && strlen(saved_key) >= 16)
		{
			fclose(fp);
			snprintf(st->player_id, sizeof(st->player_id), "%s", saved_id);
			snprintf(st->stats_key, sizeof(st->stats_key), "%s", saved_key);
			fp = fopen(id_path, "r");
			if (!fp)
			{
				fp = fopen(id_path, "w");
				if (fp) { fprintf(fp, "%s:%s\n", st->player_id, st->stats_key); fclose(fp); }
			}
			else fclose(fp);
		}
		else fclose(fp);
	}

	if (!st->player_id[0])
	{
		if (!fs_faberlive_derive_pc_hardware_identity(st->player_id, sizeof(st->player_id), st->stats_key, sizeof(st->stats_key)))
		{
			unsigned char rnd[24];
			memset(rnd, 0, sizeof(rnd));
#ifdef _WIN32
			if (BCryptGenRandom(NULL, rnd, sizeof(rnd), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
#endif
			{
				size_t i;
				unsigned int seed = (unsigned int)time(NULL);
				for (i = 0; i < sizeof(rnd); i++)
				{
					seed = seed * 1664525U + 1013904223U;
					rnd[i] = (unsigned char)(seed >> 16);
				}
			}
			bytes_to_hex(rnd, 8, st->player_id, 1);
			bytes_to_hex(rnd + 8, 16, st->stats_key, 1);
		}
		fp = fopen(id_path, "w");
		if (fp)
		{
			fprintf(fp, "%s:%s\n", st->player_id, st->stats_key);
			fclose(fp);
		}
	}
	{
		char shared_dir[600], shared_id[600];
		if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
		{
			snprintf(shared_id, sizeof(shared_id), "%s\\device_identity.txt", shared_dir);
			fp = fopen(shared_id, "w");
			if (fp)
			{
				fprintf(fp, "%s:%s\n", st->player_id, st->stats_key);
				fclose(fp);
			}
		}
	}

	{
		size_t plen = strlen(st->player_id);
		const char *tail = plen >= 4 ? (st->player_id + plen - 4) : st->player_id;
		snprintf(st->friend_code, sizeof(st->friend_code), "FBR-%s", tail);
		snprintf(st->gamertag, sizeof(st->gamertag), "Spartan-%s", tail);
	}

	snprintf(pref_path, sizeof(pref_path), "%s\\profile_local.txt", id_dir);
	fp = fopen(pref_path, "r");
	if (fp)
	{
		char line[128];
		while (fgets(line, sizeof(line), fp))
		{
			size_t ln = strlen(line);
			while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
			if (strncmp(line, "gamertag=", 9) == 0 && line[9])
				snprintf(st->gamertag, sizeof(st->gamertag), "%s", line + 9);
			else if (strncmp(line, "presence=", 9) == 0)
			{
				int m = atoi(line + 9);
				if (m >= FS_PRES_ONLINE && m <= FS_PRES_OFFLINE) st->presence_mode = m;
			}
		}
		fclose(fp);
	}
	derive_ed25519_keypair(st->stats_key, NULL, NULL, st->ed25519_pubkey);
}

static void json_escape(const char *src, char *dst, size_t cap)
{
	size_t j = 0;
	const unsigned char *p = (const unsigned char *)(src ? src : "");
	while (*p && j + 7 < cap)
	{
		unsigned char c = *p++;
		if (c == '"' || c == '\\') { dst[j++] = '\\'; dst[j++] = (char)c; }
		else if (c == '\n') { dst[j++] = '\\'; dst[j++] = 'n'; }
		else if (c == '\r') { dst[j++] = '\\'; dst[j++] = 'r'; }
		else if (c == '\t') { dst[j++] = '\\'; dst[j++] = 't'; }
		else if (c >= 0x20) { dst[j++] = (char)c; }
	}
	dst[j] = '\0';
}

#ifdef _WIN32
static int parse_base_url(const char *url, wchar_t *host, size_t host_cap, INTERNET_PORT *port, int *is_https, char *base_path, size_t bp_cap)
{
	const char *p = url;
	const char *slash, *colon;
	char host_a[128] = "";
	size_t hlen;

	*is_https = 1;
	*port = INTERNET_DEFAULT_HTTPS_PORT;
	base_path[0] = '\0';
	if (strncmp(p, "https://", 8) == 0) { p += 8; }
	else if (strncmp(p, "http://", 7) == 0) { p += 7; *is_https = 0; *port = INTERNET_DEFAULT_HTTP_PORT; }
	else return 0;
	slash = strchr(p, '/');
	hlen = slash ? (size_t)(slash - p) : strlen(p);
	if (hlen >= sizeof(host_a)) hlen = sizeof(host_a) - 1;
	memcpy(host_a, p, hlen);
	host_a[hlen] = '\0';
	colon = strchr(host_a, ':');
	if (colon)
	{
		int pt = atoi(colon + 1);
		if (pt > 0 && pt < 65535) *port = (INTERNET_PORT)pt;
		*(char *)colon = '\0';
	}
	if (!*is_https && _stricmp(host_a, "127.0.0.1") != 0 && _stricmp(host_a, "localhost") != 0)
		return 0;
	if (slash) snprintf(base_path, bp_cap, "%s", slash);
	if (!host_a[0]) return 0;
	MultiByteToWideChar(CP_UTF8, 0, host_a, -1, host, (int)host_cap);
	return 1;
}

static int faberlive_http_request_timeout(
	const char *base_url,
	const char *method,
	const char *path_and_query,
	const char *extra_headers,
	const char *body,
	char *out_buf,
	size_t out_cap,
	int recv_timeout_ms)
{
	wchar_t whost[128], wmethod[16], wpath[512], whdrs[1024];
	char base_path[128], full_path[512];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1;
	HINTERNET ses = NULL, con = NULL, req = NULL;
	DWORD flags = 0;
	BOOL ok;
	DWORD blen = body ? (DWORD)strlen(body) : 0;
	DWORD total = 0;

	if (!parse_base_url(base_url, whost, 128, &port, &is_https, base_path, sizeof(base_path)))
		return 0;
	snprintf(full_path, sizeof(full_path), "%s%s", base_path, path_and_query);
	MultiByteToWideChar(CP_UTF8, 0, method, -1, wmethod, 16);
	MultiByteToWideChar(CP_UTF8, 0, full_path, -1, wpath, 512);
	if (extra_headers && extra_headers[0])
		MultiByteToWideChar(CP_UTF8, 0, extra_headers, -1, whdrs, 1024);

	ses = WinHttpOpen(L"FaberOnline/4.4.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 4000, recv_timeout_ms, recv_timeout_ms);
	con = WinHttpConnect(ses, whost, port, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	if (is_https) flags |= WINHTTP_FLAG_SECURE;
	req = WinHttpOpenRequest(con, wmethod, wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
	if (!req) { WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return 0; }
	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
		WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
	}

	ok = WinHttpSendRequest(
		req,
		(extra_headers && extra_headers[0]) ? whdrs : WINHTTP_NO_ADDITIONAL_HEADERS,
		(extra_headers && extra_headers[0]) ? (DWORD)-1L : 0,
		(LPVOID)body,
		blen,
		blen,
		0);
	if (ok) ok = WinHttpReceiveResponse(req, NULL);
	if (ok && out_buf && out_cap > 1)
	{
		DWORD avail = 0;
		while (WinHttpQueryDataAvailable(req, &avail) && avail > 0 && total + 1 < (DWORD)out_cap)
		{
			DWORD want = avail;
			DWORD got = 0;
			if (total + want >= (DWORD)out_cap) want = (DWORD)out_cap - 1 - total;
			if (!WinHttpReadData(req, out_buf + total, want, &got) || got == 0)
				break;
			total += got;
		}
		out_buf[total] = '\0';
	}
	WinHttpCloseHandle(req);
	WinHttpCloseHandle(con);
	WinHttpCloseHandle(ses);
	return ok ? 1 : 0;
}

static int faberlive_http_request(
	const char *base_url,
	const char *method,
	const char *path_and_query,
	const char *extra_headers,
	const char *body,
	char *out_buf,
	size_t out_cap)
{
	return faberlive_http_request_timeout(
		base_url, method, path_and_query, extra_headers, body, out_buf, out_cap, 8000);
}

static void build_signed_api_headers_ex(
	const struct fs_faberlive_state *st,
	const char *method,
	const char *api_path,
	const char *body,
	char *out_hdrs,
	size_t cap)
{
	unsigned char body_dig[32], sk[64], pk[32], ed_sig[64];
	char enroll_hex[65], body_hash_hex[65], sig_hex[65], pub_str[80], ed_sig_hex[129], canonical[512];
	long ts = (long)time(NULL);
	const char *b = body ? body : "";
	const char *m = (method && method[0]) ? method : "POST";

	derive_wire_auth_secret(st->stats_key, enroll_hex);
	derive_ed25519_keypair(st->stats_key, sk, pk, pub_str);
	sha256_bytes(b, strlen(b), body_dig);
	bytes_to_hex(body_dig, 32, body_hash_hex, 0);
	snprintf(canonical, sizeof(canonical), "%s\n%s\n%ld\n%s\n%s",
		m, api_path ? api_path : "/api/social", ts, st->player_id, body_hash_hex);
	hmac_sha256_hex(enroll_hex, strlen(enroll_hex), (const unsigned char *)canonical, strlen(canonical), sig_hex);
	crypto_ed25519_sign(ed_sig, sk, (const unsigned char *)canonical, strlen(canonical));
	memset(sk, 0, sizeof(sk));
	bytes_to_hex(ed_sig, 64, ed_sig_hex, 0);

	snprintf(out_hdrs, cap,
		"Content-Type: application/json; charset=utf-8\r\n"
		"X-Faber-Player: %s\r\n"
		"X-Faber-Ts: %ld\r\n"
		"X-Faber-Enroll: %s\r\n"
		"X-Faber-Sig: %s\r\n"
		"X-Faber-PubKey: %s\r\n"
		"X-Faber-EdSig: %s\r\n",
		st->player_id, ts, enroll_hex, sig_hex, pub_str, ed_sig_hex);
}

static void build_signed_api_headers(
	const struct fs_faberlive_state *st,
	const char *api_path,
	const char *body,
	char *out_hdrs,
	size_t cap)
{
	build_signed_api_headers_ex(st, "POST", api_path, body, out_hdrs, cap);
}

static void build_social_auth_headers(const struct fs_faberlive_state *st, const char *body, char *out_hdrs, size_t cap)
{
	if (st && st->account_signed_in && st->session_token[0] && st->this_pc_linked)
	{
		snprintf(out_hdrs, cap,
			"Content-Type: application/json; charset=utf-8\r\n"
			"Authorization: Bearer %s\r\n",
			st->session_token);
		return;
	}
	build_signed_api_headers(st, "/api/social", body, out_hdrs, cap);
}

static void build_messages_auth_headers(
	const struct fs_faberlive_state *st,
	const char *method,
	const char *body,
	char *out_hdrs,
	size_t cap)
{
	if (st && st->account_signed_in && st->session_token[0] && st->this_pc_linked)
	{
		snprintf(out_hdrs, cap,
			"Content-Type: application/json; charset=utf-8\r\n"
			"Authorization: Bearer %s\r\n",
			st->session_token);
		return;
	}
	build_signed_api_headers_ex(st, method, "/api/messages", body ? body : "", out_hdrs, cap);
}

static void build_bearer_headers(const struct fs_faberlive_state *st, char *out_hdrs, size_t cap)
{
	if (st && st->session_token[0])
	{
		snprintf(out_hdrs, cap,
			"Content-Type: application/json; charset=utf-8\r\n"
			"Authorization: Bearer %s\r\n",
			st->session_token);
	}
	else
	{
		snprintf(out_hdrs, cap, "Content-Type: application/json; charset=utf-8\r\n");
	}
}

static int jsmn_eq(const char *js, const jsmntok_t *tok, const char *s)
{
	size_t len = strlen(s);
	return tok->type == JSMN_STRING && (size_t)(tok->end - tok->start) == len &&
		strncmp(js + tok->start, s, len) == 0;
}

static int jsmn_skip(const jsmntok_t *t, int i)
{
	int j, k;
	if (t[i].type == JSMN_OBJECT)
	{
		j = i + 1;
		for (k = 0; k < t[i].size; k++)
		{
			j = jsmn_skip(t, j);
			j = jsmn_skip(t, j);
		}
		return j;
	}
	if (t[i].type == JSMN_ARRAY)
	{
		j = i + 1;
		for (k = 0; k < t[i].size; k++)
			j = jsmn_skip(t, j);
		return j;
	}
	return i + 1;
}

static void jsmn_copy_str(const char *js, const jsmntok_t *tok, char *out, size_t cap)
{
	size_t n = (size_t)(tok->end - tok->start);
	if (n >= cap) n = cap - 1;
	memcpy(out, js + tok->start, n);
	out[n] = '\0';
}

static long jsmn_tolong(const char *js, const jsmntok_t *tok)
{
	char tmp[32];
	jsmn_copy_str(js, tok, tmp, sizeof(tmp));
	return atol(tmp);
}

static unsigned long jsmn_toulong(const char *js, const jsmntok_t *tok)
{
	char tmp[32];
	jsmn_copy_str(js, tok, tmp, sizeof(tmp));
	return strtoul(tmp, NULL, 10);
}

static long long jsmn_toll(const char *js, const jsmntok_t *tok)
{
	char tmp[32];
	jsmn_copy_str(js, tok, tmp, sizeof(tmp));
	return _strtoi64(tmp, NULL, 10);
}

static void parse_int_array_fixed(const char *js, const jsmntok_t *toks, int arr_idx, int *dst, int count)
{
	int cur, i;
	if (!js || !toks || arr_idx < 0 || toks[arr_idx].type != JSMN_ARRAY || !dst || count <= 0) return;
	cur = arr_idx + 1;
	for (i = 0; i < toks[arr_idx].size; i++)
	{
		if (i < count)
			dst[i] = (int)jsmn_tolong(js, &toks[cur]);
		cur = jsmn_skip(toks, cur);
	}
}

static int jsmn_is_true(const char *js, const jsmntok_t *tok)
{
	return tok->type == JSMN_PRIMITIVE && (tok->end - tok->start) == 4 &&
		strncmp(js + tok->start, "true", 4) == 0;
}

static void parse_emblem_json_obj(const char *js, const jsmntok_t *toks, int obj_idx, struct fs_faberce_cosmetics *c)
{
	int f = obj_idx + 1, p;
	if (!c || obj_idx < 0 || toks[obj_idx].type != JSMN_OBJECT) return;
	for (p = 0; p < toks[obj_idx].size; p++)
	{
		int v = f + 1;
		if (jsmn_eq(js, &toks[f], "fg")) c->fg = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 195);
		else if (jsmn_eq(js, &toks[f], "bg")) c->bg = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 15);
		else if (jsmn_eq(js, &toks[f], "toggle")) c->secondary_layer = jsmn_tolong(js, &toks[v]) ? 1 : 0;
		else if (jsmn_eq(js, &toks[f], "c1")) c->primary_color = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 17);
		else if (jsmn_eq(js, &toks[f], "c2")) c->secondary_color = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 17);
		else if (jsmn_eq(js, &toks[f], "c3")) c->background_color = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 17);
		else if (jsmn_eq(js, &toks[f], "nameplate")) c->nameplate = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 511);
		f = jsmn_skip(toks, v);
	}
}

static void parse_armor_json_obj(const char *js, const jsmntok_t *toks, int obj_idx, struct fs_faberce_cosmetics *c)
{
	int f = obj_idx + 1, p;
	if (!c || obj_idx < 0 || toks[obj_idx].type != JSMN_OBJECT) return;
	for (p = 0; p < toks[obj_idx].size; p++)
	{
		int v = f + 1;
		if (jsmn_eq(js, &toks[f], "species")) c->armor_species = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 1);
		else if (jsmn_eq(js, &toks[f], "elite_preset")) c->elite_preset = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 4);
		else if (jsmn_eq(js, &toks[f], "spartan_preset")) c->spartan_preset = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 4);
		else if (jsmn_eq(js, &toks[f], "primary_color")) c->armor_primary = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 17);
		else if (jsmn_eq(js, &toks[f], "secondary_color")) c->armor_secondary = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 17);
		else if (jsmn_eq(js, &toks[f], "visor_color")) c->armor_visor = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 17);
		else if (jsmn_eq(js, &toks[f], "visor_style")) c->visor_style = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 15);
		else if (jsmn_eq(js, &toks[f], "armor_fx")) c->armor_fx = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 15);
		else if (jsmn_eq(js, &toks[f], "weapon_skin")) c->weapon_skin = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 15);
		else if (jsmn_eq(js, &toks[f], "armor_skin")) c->armor_skin = pin_int((int)jsmn_tolong(js, &toks[v]), 0, 15);
		else if (jsmn_eq(js, &toks[f], "regions") && toks[v].type == JSMN_ARRAY)
		{
			int k, cur = v + 1;
			for (k = 0; k < toks[v].size; k++)
			{
				if (k < 8) c->armor_regions[k] = pin_int((int)jsmn_tolong(js, &toks[cur]), 0, 15);
				cur = jsmn_skip(toks, cur);
			}
		}
		f = jsmn_skip(toks, v);
	}
}

static int apply_auth_account_obj(struct fs_faberlive_state *st, const char *js, const jsmntok_t *toks, int obj_idx)
{
	int f = obj_idx + 1, p;
	char uid[32] = "", uname[40] = "", pname[40] = "", first_dev[24] = "";
	int dev_cnt = 0, pc_linked = 0;

	if (!st || obj_idx < 0 || toks[obj_idx].type != JSMN_OBJECT) return 0;
	for (p = 0; p < toks[obj_idx].size; p++)
	{
		int v = f + 1;
		if (jsmn_eq(js, &toks[f], "user_id")) jsmn_copy_str(js, &toks[v], uid, sizeof(uid));
		else if (jsmn_eq(js, &toks[f], "username")) jsmn_copy_str(js, &toks[v], uname, sizeof(uname));
		else if (jsmn_eq(js, &toks[f], "profile_name")) jsmn_copy_str(js, &toks[v], pname, sizeof(pname));
		else if (jsmn_eq(js, &toks[f], "linked_devices") && toks[v].type == JSMN_ARRAY)
		{
			int cur = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int dobj = cur;
				cur = jsmn_skip(toks, dobj);
				if (toks[dobj].type == JSMN_OBJECT)
				{
					int df = dobj + 1, dp;
					char dev_id[24] = "";
					for (dp = 0; dp < toks[dobj].size; dp++)
					{
						int dv = df + 1;
						if (jsmn_eq(js, &toks[df], "device_id")) jsmn_copy_str(js, &toks[dv], dev_id, sizeof(dev_id));
						df = jsmn_skip(toks, dv);
					}
					if (dev_id[0])
					{
						if (!first_dev[0]) snprintf(first_dev, sizeof(first_dev), "%s", dev_id);
						if (_stricmp(dev_id, st->player_id) == 0) pc_linked = 1;
						dev_cnt++;
					}
				}
			}
		}
		f = jsmn_skip(toks, v);
	}

	snprintf(st->account_user_id, sizeof(st->account_user_id), "%s", uid);
	snprintf(st->account_username, sizeof(st->account_username), "%s", uname);
	snprintf(st->account_profile_name, sizeof(st->account_profile_name), "%s", pname[0] ? pname : uname);
	st->linked_device_count = dev_cnt;
	st->this_pc_linked = pc_linked;
	if (first_dev[0])
		snprintf(st->account_primary_device_id, sizeof(st->account_primary_device_id), "%s", first_dev);
	else
		snprintf(st->account_primary_device_id, sizeof(st->account_primary_device_id), "%s", st->player_id);
	if (st->account_profile_name[0])
	{
		snprintf(st->gamertag, sizeof(st->gamertag), "%s", st->account_profile_name);
		save_local_profile_prefs(st);
	}
	return pc_linked;
}

static void apply_auth_response_json(struct fs_faberlive_state *st, const char *json, int is_verify_me, int is_link_action)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, pairs;
	int ok_flag = 0, acc_idx = -1, dev_pc_linked = 0;
	char tok[96] = "", err[160] = "", dev_id[24] = "";

	if (!st || !json || !json[0])
	{
		if (st && !is_verify_me)
		{
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			st->auth_busy = 0;
			st->auth_feedback_ok = 0;
			snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Unable to reach halostats.cc right now.");
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		}
		return;
	}

	toks = (jsmntok_t *)calloc(1024, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 1024);
	if (r < 1 || toks[0].type != JSMN_OBJECT)
	{
		free(toks);
		if (!is_verify_me)
		{
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			st->auth_busy = 0;
			st->auth_feedback_ok = 0;
			snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Unexpected server response from halostats.cc.");
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		}
		return;
	}

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int v = i + 1;
		if (jsmn_eq(json, &toks[i], "ok")) ok_flag = jsmn_is_true(json, &toks[v]);
		else if (jsmn_eq(json, &toks[i], "token")) jsmn_copy_str(json, &toks[v], tok, sizeof(tok));
		else if (jsmn_eq(json, &toks[i], "error")) jsmn_copy_str(json, &toks[v], err, sizeof(err));
		else if (jsmn_eq(json, &toks[i], "device_id")) jsmn_copy_str(json, &toks[v], dev_id, sizeof(dev_id));
		else if (jsmn_eq(json, &toks[i], "account") && toks[v].type == JSMN_OBJECT) acc_idx = v;
		i = jsmn_skip(toks, v);
	}

	EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->auth_busy = 0;
	if (ok_flag && acc_idx >= 0)
	{
		st->account_signed_in = 1;
		if (tok[0]) snprintf(st->session_token, sizeof(st->session_token), "%s", tok);
		dev_pc_linked = apply_auth_account_obj(st, json, toks, acc_idx);
		save_account_session(st);
		st->auth_feedback_ok = 1;
		if (is_link_action)
			snprintf(st->auth_feedback, sizeof(st->auth_feedback), "PC linked (%s) -> %s", dev_id[0] ? dev_id : st->player_id, st->account_username);
		else if (!is_verify_me)
			snprintf(st->auth_feedback, sizeof(st->auth_feedback),
				dev_pc_linked ? "Signed in as %s (this PC is linked)." : "Signed in as %s. Linking this PC...",
				st->account_username);
		if (!is_link_action && !dev_pc_linked && !is_verify_me)
			InterlockedExchange(&st->req_auth_link_pc, 1);
		InterlockedExchange(&st->req_heartbeat, 1);
		InterlockedExchange(&st->req_poll, 1);
		InterlockedExchange(&st->req_profile_stats, 1);
		InterlockedExchange(&st->req_seasons_sync, 1);
		InterlockedExchange(&st->req_cloud_sync, 1);
	}
	else if (is_verify_me)
	{
		if (err[0])
		{
			/* Server explicitly rejected stale token */
			st->account_signed_in = 0;
			st->session_token[0] = '\0';
			st->account_user_id[0] = '\0';
			st->account_username[0] = '\0';
			st->account_profile_name[0] = '\0';
			st->account_primary_device_id[0] = '\0';
			st->this_pc_linked = 0;
			save_account_session(st);
		}
	}
	else
	{
		st->auth_feedback_ok = 0;
		snprintf(st->auth_feedback, sizeof(st->auth_feedback), "%s", err[0] ? err : "Authentication failed.");
	}
	LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	free(toks);
}

static void parse_friend_array(const char *js, const jsmntok_t *t, int arr_idx, struct fs_friend_entry *dst, int *out_cnt, int cap)
{
	int cur = arr_idx + 1, k;
	int cnt = 0;
	for (k = 0; k < t[arr_idx].size; k++)
	{
		int obj_i = cur;
		cur = jsmn_skip(t, obj_i);
		if (t[obj_i].type == JSMN_OBJECT && cnt < cap)
		{
			struct fs_friend_entry *fe = &dst[cnt];
			int f = obj_i + 1, p;
			memset(fe, 0, sizeof(*fe));
			for (p = 0; p < t[obj_i].size; p++)
			{
				int val = f + 1;
				if (jsmn_eq(js, &t[f], "player_id")) jsmn_copy_str(js, &t[val], fe->player_id, sizeof(fe->player_id));
				else if (jsmn_eq(js, &t[f], "gamertag")) jsmn_copy_str(js, &t[val], fe->gamertag, sizeof(fe->gamertag));
				else if (jsmn_eq(js, &t[f], "friend_code")) jsmn_copy_str(js, &t[val], fe->friend_code, sizeof(fe->friend_code));
				else if (jsmn_eq(js, &t[f], "activity")) jsmn_copy_str(js, &t[val], fe->activity, sizeof(fe->activity));
				else if (jsmn_eq(js, &t[f], "active_game")) jsmn_copy_str(js, &t[val], fe->active_game, sizeof(fe->active_game));
				else if (jsmn_eq(js, &t[f], "game_detail")) jsmn_copy_str(js, &t[val], fe->game_detail, sizeof(fe->game_detail));
				else if (jsmn_eq(js, &t[f], "status")) jsmn_copy_str(js, &t[val], fe->status, sizeof(fe->status));
				else if (jsmn_eq(js, &t[f], "motto")) jsmn_copy_str(js, &t[val], fe->motto, sizeof(fe->motto));
				else if (jsmn_eq(js, &t[f], "join_address")) jsmn_copy_str(js, &t[val], fe->join_address, sizeof(fe->join_address));
				else if (jsmn_eq(js, &t[f], "installed_games")) jsmn_copy_str(js, &t[val], fe->installed_games, sizeof(fe->installed_games));
				else if (jsmn_eq(js, &t[f], "emblem") && t[val].type == JSMN_OBJECT)
				{
					int ef = val + 1, ep;
					fe->has_emblem = 1;
					for (ep = 0; ep < t[val].size; ep++)
					{
						int ev = ef + 1;
						if (jsmn_eq(js, &t[ef], "fg")) fe->emblem_fg = (int)jsmn_tolong(js, &t[ev]);
						else if (jsmn_eq(js, &t[ef], "bg")) fe->emblem_bg = (int)jsmn_tolong(js, &t[ev]);
						else if (jsmn_eq(js, &t[ef], "toggle")) fe->emblem_toggle = (int)jsmn_tolong(js, &t[ev]);
						else if (jsmn_eq(js, &t[ef], "c1")) fe->emblem_c1 = (int)jsmn_tolong(js, &t[ev]);
						else if (jsmn_eq(js, &t[ef], "c2")) fe->emblem_c2 = (int)jsmn_tolong(js, &t[ev]);
						else if (jsmn_eq(js, &t[ef], "c3")) fe->emblem_c3 = (int)jsmn_tolong(js, &t[ev]);
						ef = jsmn_skip(t, ev);
					}
				}
				else if (jsmn_eq(js, &t[f], "joinable")) fe->joinable = (int)jsmn_tolong(js, &t[val]);
				else if (jsmn_eq(js, &t[f], "online")) fe->online = (int)jsmn_tolong(js, &t[val]);
				f = jsmn_skip(t, val);
			}
			cnt++;
		}
	}
	*out_cnt = cnt;
}

static void parse_request_array(const char *js, const jsmntok_t *t, int arr_idx, struct fs_friend_request *dst, int *out_cnt, int cap)
{
	int cur = arr_idx + 1, k;
	int cnt = 0;
	for (k = 0; k < t[arr_idx].size; k++)
	{
		int obj_i = cur;
		cur = jsmn_skip(t, obj_i);
		if (t[obj_i].type == JSMN_OBJECT && cnt < cap)
		{
			struct fs_friend_request *rq = &dst[cnt];
			int f = obj_i + 1, p;
			memset(rq, 0, sizeof(*rq));
			for (p = 0; p < t[obj_i].size; p++)
			{
				int val = f + 1;
				if (jsmn_eq(js, &t[f], "player_id")) jsmn_copy_str(js, &t[val], rq->player_id, sizeof(rq->player_id));
				else if (jsmn_eq(js, &t[f], "gamertag")) jsmn_copy_str(js, &t[val], rq->gamertag, sizeof(rq->gamertag));
				else if (jsmn_eq(js, &t[f], "friend_code")) jsmn_copy_str(js, &t[val], rq->friend_code, sizeof(rq->friend_code));
				else if (jsmn_eq(js, &t[f], "emblem") && t[val].type == JSMN_OBJECT)
				{
					struct fs_faberce_cosmetics tmp_c;
					fs_faberlive_cosmetics_set_defaults(&tmp_c);
					parse_emblem_json_obj(js, t, val, &tmp_c);
					rq->has_emblem = 1;
					rq->emblem_fg = tmp_c.fg;
					rq->emblem_bg = tmp_c.bg;
					rq->emblem_toggle = tmp_c.secondary_layer;
					rq->emblem_c1 = tmp_c.primary_color;
					rq->emblem_c2 = tmp_c.secondary_color;
					rq->emblem_c3 = tmp_c.background_color;
				}
				f = jsmn_skip(t, val);
			}
			cnt++;
		}
	}
	*out_cnt = cnt;
}

static void save_remote_cosmetics_files(const struct fs_faberlive_state *st, const struct fs_faberce_cosmetics *c)
{
	char suite_dir[600], id_dir[600], path[600], shared_dir[600], shared_path[600];
	if (!st || !c) return;
	if (st->suite_root[0])
	{
		snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", st->suite_root);
		snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", st->suite_root);
#ifdef _WIN32
		CreateDirectoryA(suite_dir, NULL);
		CreateDirectoryA(id_dir, NULL);
#endif
		snprintf(path, sizeof(path), "%s\\faberce_cosmetics.txt", id_dir);
		write_cosmetics_file(path, c);
	}
	if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
	{
		snprintf(shared_path, sizeof(shared_path), "%s\\cosmetics.txt", shared_dir);
		write_cosmetics_file(shared_path, c);
	}
}

/* Caller holds st->worker_lock. Applies cloud cosmetics if no local file yet OR cloud_rev > local_rev (and !dirty_local). */
static int apply_remote_cosmetics_locked(
	struct fs_faberlive_state *st,
	long long cloud_rev,
	int has_emb,
	const struct fs_faberce_cosmetics *rem_emb,
	int has_arm,
	const struct fs_faberce_cosmetics *rem_arm,
	int has_ctry,
	int rem_ctry,
	int has_clan,
	const char *rem_clan,
	struct fs_faberce_cosmetics *out_to_write)
{
	int allow_pull;
	int i;
	if (!st) return 0;
	if (st->cosmetics.dirty_local) return 0;
	allow_pull = (!st->cosmetics.has_file) || (cloud_rev > st->cosmetics.cosmetics_rev);
	if (!allow_pull) return 0;
	if (!has_emb && !has_arm && !has_ctry && !has_clan) return 0;

	if (has_emb && rem_emb)
	{
		st->cosmetics.fg = rem_emb->fg;
		st->cosmetics.bg = rem_emb->bg;
		st->cosmetics.secondary_layer = rem_emb->secondary_layer;
		st->cosmetics.primary_color = rem_emb->primary_color;
		st->cosmetics.secondary_color = rem_emb->secondary_color;
		st->cosmetics.background_color = rem_emb->background_color;
		st->cosmetics.nameplate = rem_emb->nameplate;
	}
	if (has_arm && rem_arm)
	{
		st->cosmetics.armor_species = rem_arm->armor_species;
		st->cosmetics.elite_preset = rem_arm->elite_preset;
		st->cosmetics.spartan_preset = rem_arm->spartan_preset;
		st->cosmetics.armor_primary = rem_arm->armor_primary;
		st->cosmetics.armor_secondary = rem_arm->armor_secondary;
		st->cosmetics.armor_visor = rem_arm->armor_visor;
		for (i = 0; i < 8; i++) st->cosmetics.armor_regions[i] = rem_arm->armor_regions[i];
		st->cosmetics.visor_style = rem_arm->visor_style;
		st->cosmetics.armor_fx = rem_arm->armor_fx;
		st->cosmetics.weapon_skin = rem_arm->weapon_skin;
		st->cosmetics.armor_skin = rem_arm->armor_skin;
	}
	if (has_ctry)
		st->cosmetics.country_idx = pin_int(rem_ctry, 0, 23);
	if (has_clan && rem_clan)
		snprintf(st->cosmetics.clan_tag, sizeof(st->cosmetics.clan_tag), "%s", rem_clan);
	if (cloud_rev > st->cosmetics.cosmetics_rev)
		st->cosmetics.cosmetics_rev = cloud_rev;
	st->cosmetics.has_file = 1;
	st->cosmetics.remote_updated = 1;
	if (out_to_write) *out_to_write = st->cosmetics;
	return 1;
}

static jsmntok_t *jsmn_parse_alloc(const char *json, int min_cap, int *out_count)
{
	jsmn_parser p;
	jsmntok_t *toks;
	size_t len;
	int need, cap, r;
	if (out_count) *out_count = 0;
	if (!json || !json[0]) return NULL;
	len = strlen(json);
	jsmn_init(&p);
	need = jsmn_parse(&p, json, len, NULL, 0);
	if (need < 1) return NULL;
	cap = need + 64;
	if (cap < min_cap) cap = min_cap;
	if (cap > 65536) return NULL;
	toks = (jsmntok_t *)calloc((size_t)cap, sizeof(jsmntok_t));
	if (!toks) return NULL;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, len, toks, cap);
	if (r < 1 || toks[0].type != JSMN_OBJECT)
	{
		free(toks);
		return NULL;
	}
	if (out_count) *out_count = r;
	return toks;
}

static void apply_profile_json(struct fs_faberlive_state *st, const char *json)
{
	jsmntok_t *toks;
	int r = 0, i, pairs;
	toks = jsmn_parse_alloc(json, 1024, &r);
	if (!toks) return;

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int val = i + 1;
		if (jsmn_eq(json, &toks[i], "profile") && toks[val].type == JSMN_OBJECT)
		{
			int f = val + 1, fp;
			long long cloud_rev = 0;
			int has_emb = 0, has_arm = 0, has_ctry = 0, has_clan = 0, rem_ctry = 0;
			int wrote_cos = 0;
			struct fs_faberce_cosmetics rem_emb, rem_arm, cos_write;
			char rem_clan[8] = "";
			fs_faberlive_cosmetics_set_defaults(&rem_emb);
			fs_faberlive_cosmetics_set_defaults(&rem_arm);
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			for (fp = 0; fp < toks[val].size; fp++)
			{
				int v = f + 1;
				if (jsmn_eq(json, &toks[f], "career_xp")) st->stats.career_xp = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "mcc_tour")) st->stats.mcc_tour = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "mcc_rank")) st->stats.mcc_rank = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "career_level")) st->stats.career_level = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "total_matches")) st->stats.total_matches = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "total_assists")) st->stats.total_assists = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "best_spree")) st->stats.best_spree = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "ranked_wins")) st->stats.ranked_wins = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "ranked_losses")) st->stats.ranked_losses = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "ranked_points")) st->stats.ranked_points = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "total_medals")) st->stats.total_medals = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievements_unlocked")) st->stats.achievements_unlocked = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievements_lo")) st->stats.achievements_lo = jsmn_toulong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievements_hi")) st->stats.achievements_hi = jsmn_toulong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "weapon_kills") && toks[v].type == JSMN_ARRAY)
					parse_int_array_fixed(json, toks, v, st->stats.weapon_kills, 10);
				else if (jsmn_eq(json, &toks[f], "achievement_score"))
				{
					int sc = (int)jsmn_tolong(json, &toks[v]);
					if (sc > st->stats.combined_gamerscore) st->stats.combined_gamerscore = sc;
					st->stats.games[0].gamerscore = sc;
				}
				else if (jsmn_eq(json, &toks[f], "combined_gamerscore"))
				{
					int cgs = (int)jsmn_tolong(json, &toks[v]);
					if (cgs > st->stats.combined_gamerscore) st->stats.combined_gamerscore = cgs;
				}
				else if (jsmn_eq(json, &toks[f], "cosmetics_rev"))
					cloud_rev = jsmn_toll(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "country_idx"))
				{
					rem_ctry = (int)jsmn_tolong(json, &toks[v]);
					has_ctry = 1;
				}
				else if (jsmn_eq(json, &toks[f], "clan_tag"))
				{
					jsmn_copy_str(json, &toks[v], rem_clan, sizeof(rem_clan));
					has_clan = 1;
				}
				else if (jsmn_eq(json, &toks[f], "motto"))
				{
					jsmn_copy_str(json, &toks[v], st->motto, sizeof(st->motto));
				}
				else if (jsmn_eq(json, &toks[f], "emblem") && toks[v].type == JSMN_OBJECT)
				{
					parse_emblem_json_obj(json, toks, v, &rem_emb);
					has_emb = 1;
				}
				else if (jsmn_eq(json, &toks[f], "armor_loadout") && toks[v].type == JSMN_OBJECT)
				{
					parse_armor_json_obj(json, toks, v, &rem_arm);
					has_arm = 1;
				}
				else if (jsmn_eq(json, &toks[f], "total_seconds")) st->stats.total_seconds = jsmn_tolong(json, &toks[v]);
				f = jsmn_skip(toks, v);
			}
			wrote_cos = apply_remote_cosmetics_locked(st, cloud_rev, has_emb, &rem_emb, has_arm, &rem_arm, has_ctry, rem_ctry, has_clan, rem_clan, &cos_write);
			if (st->stats.career_level < 1)
			{
				int t = st->stats.mcc_tour >= 1 ? st->stats.mcc_tour : 1;
				int rk = st->stats.mcc_rank >= 1 ? st->stats.mcc_rank : 1;
				st->stats.career_level = (t - 1) * 30 + rk;
			}
			st->stats.loaded = 1;
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (wrote_cos) save_remote_cosmetics_files(st, &cos_write);
		}
		i = jsmn_skip(toks, val);
	}
	free(toks);
}

static void apply_stats_json(struct fs_faberlive_state *st, const char *json)
{
	jsmntok_t *toks;
	int r = 0, i, pairs;
	toks = jsmn_parse_alloc(json, 2048, &r);
	if (!toks) return;

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int val = i + 1;
		const jsmntok_t *sp_obj = NULL;
		if (jsmn_eq(json, &toks[i], "player") && toks[val].type == JSMN_OBJECT)
			sp_obj = &toks[val];
		else if (jsmn_eq(json, &toks[i], "spartan") && toks[val].type == JSMN_OBJECT)
			sp_obj = &toks[val];
		if (sp_obj)
		{
			int obj_base = val;
			int f = obj_base + 1, fp;
			long long cloud_rev = 0;
			int has_emb = 0, has_arm = 0, has_ctry = 0, has_clan = 0, rem_ctry = 0;
			int wrote_cos = 0;
			struct fs_faberce_cosmetics rem_emb, rem_arm, cos_write;
			char rem_clan[8] = "";
			fs_faberlive_cosmetics_set_defaults(&rem_emb);
			fs_faberlive_cosmetics_set_defaults(&rem_arm);
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			for (fp = 0; fp < toks[obj_base].size; fp++)
			{
				int v = f + 1;
				if (jsmn_eq(json, &toks[f], "combined_gamerscore"))
				{
					int cgs = (int)jsmn_tolong(json, &toks[v]);
					if (cgs > st->stats.combined_gamerscore || !st->hubs.loaded)
						st->stats.combined_gamerscore = cgs;
				}
				else if (jsmn_eq(json, &toks[f], "achievement_score") && st->stats.combined_gamerscore == 0)
					st->stats.combined_gamerscore = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "career_xp") && st->stats.career_xp == 0)
					st->stats.career_xp = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievements_lo") && st->stats.achievements_lo == 0)
					st->stats.achievements_lo = jsmn_toulong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievements_hi") && st->stats.achievements_hi == 0)
					st->stats.achievements_hi = jsmn_toulong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "weapon_kills") && toks[v].type == JSMN_ARRAY)
					parse_int_array_fixed(json, toks, v, st->stats.weapon_kills, 10);
				else if (jsmn_eq(json, &toks[f], "cosmetics_rev"))
					cloud_rev = jsmn_toll(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "country_code_idx"))
				{
					rem_ctry = (int)jsmn_tolong(json, &toks[v]);
					has_ctry = 1;
				}
				else if (jsmn_eq(json, &toks[f], "clan_tag"))
				{
					jsmn_copy_str(json, &toks[v], rem_clan, sizeof(rem_clan));
					has_clan = 1;
				}
				else if (jsmn_eq(json, &toks[f], "motto"))
				{
					jsmn_copy_str(json, &toks[v], st->motto, sizeof(st->motto));
				}
				else if (jsmn_eq(json, &toks[f], "emblem") && toks[v].type == JSMN_OBJECT)
				{
					parse_emblem_json_obj(json, toks, v, &rem_emb);
					has_emb = 1;
				}
				else if (jsmn_eq(json, &toks[f], "armor_loadout") && toks[v].type == JSMN_OBJECT)
				{
					parse_armor_json_obj(json, toks, v, &rem_arm);
					has_arm = 1;
				}
				else if (jsmn_eq(json, &toks[f], "game_profiles") && toks[v].type == JSMN_OBJECT)
				{
					int g = v + 1, gp;
					for (gp = 0; gp < toks[v].size; gp++)
					{
						int gv = g + 1;
						int idx = -1;
						if (jsmn_eq(json, &toks[g], "faberce")) idx = 0;
						else if (jsmn_eq(json, &toks[g], "openforge")) idx = 1;
						else if (jsmn_eq(json, &toks[g], "spv3")) idx = 2;
						else if (jsmn_eq(json, &toks[g], "stubbs")) idx = 3;
						if (idx >= 0 && toks[gv].type == JSMN_OBJECT)
						{
							int gf = gv + 1, gfp;
							for (gfp = 0; gfp < toks[gv].size; gfp++)
							{
								int gfv = gf + 1;
								if (jsmn_eq(json, &toks[gf], "gamerscore"))
									st->stats.games[idx].gamerscore = (int)jsmn_tolong(json, &toks[gfv]);
								gf = jsmn_skip(toks, gfv);
							}
						}
						g = jsmn_skip(toks, gv);
					}
				}
				f = jsmn_skip(toks, v);
			}
			wrote_cos = apply_remote_cosmetics_locked(st, cloud_rev, has_emb, &rem_emb, has_arm, &rem_arm, has_ctry, rem_ctry, has_clan, rem_clan, &cos_write);
			if (st->hubs.loaded && st->hubs.combined_gamerscore > st->stats.combined_gamerscore)
				st->stats.combined_gamerscore = st->hubs.combined_gamerscore;
			st->stats.loaded = 1;
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (wrote_cos) save_remote_cosmetics_files(st, &cos_write);
		}
		i = jsmn_skip(toks, val);
	}
	free(toks);
}

static void apply_poll_json(struct fs_faberlive_state *st, const char *json)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, pairs;
	int online_cnt = 0;
	long long self_cos_rev = 0;
	struct fs_friend_entry tmp_fr[FS_MAX_FRIENDS], tmp_on[FS_MAX_FRIENDS];
	struct fs_friend_request tmp_rq[FS_MAX_REQUESTS];
	int tmp_fr_n = 0, tmp_on_n = 0, tmp_rq_n = 0;
	struct fs_chat_entry tmp_msg[FS_MAX_CHAT_MSGS];
	int tmp_msg_n = 0;
	struct fs_invite_entry tmp_inv[FS_MAX_INVITES];
	int tmp_inv_n = 0, has_inv_field = 0;

	if (!json || !json[0]) return;
	toks = (jsmntok_t *)calloc(2048, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 2048);
	if (r < 1 || toks[0].type != JSMN_OBJECT)
	{
		free(toks);
		return;
	}

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int val = i + 1;
		if (jsmn_eq(json, &toks[i], "online_count"))
			online_cnt = (int)jsmn_tolong(json, &toks[val]);
		else if (jsmn_eq(json, &toks[i], "self_cosmetics_rev"))
			self_cos_rev = jsmn_toll(json, &toks[val]);
		else if (jsmn_eq(json, &toks[i], "friends") && toks[val].type == JSMN_ARRAY)
			parse_friend_array(json, toks, val, tmp_fr, &tmp_fr_n, FS_MAX_FRIENDS);
		else if (jsmn_eq(json, &toks[i], "requests") && toks[val].type == JSMN_ARRAY)
			parse_request_array(json, toks, val, tmp_rq, &tmp_rq_n, FS_MAX_REQUESTS);
		else if (jsmn_eq(json, &toks[i], "online_players") && toks[val].type == JSMN_ARRAY)
			parse_friend_array(json, toks, val, tmp_on, &tmp_on_n, FS_MAX_FRIENDS);
		else if (jsmn_eq(json, &toks[i], "messages") && toks[val].type == JSMN_ARRAY)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				int obj_i = cur;
				cur = jsmn_skip(toks, obj_i);
				if (toks[obj_i].type == JSMN_OBJECT && tmp_msg_n < FS_MAX_CHAT_MSGS)
				{
					struct fs_chat_entry *ce = &tmp_msg[tmp_msg_n++];
					int f = obj_i + 1, fp;
					memset(ce, 0, sizeof(*ce));
					for (fp = 0; fp < toks[obj_i].size; fp++)
					{
						int v = f + 1;
						if (jsmn_eq(json, &toks[f], "id")) ce->id = jsmn_tolong(json, &toks[v]);
						else if (jsmn_eq(json, &toks[f], "channel")) ce->channel = (int)jsmn_tolong(json, &toks[v]);
						else if (jsmn_eq(json, &toks[f], "room")) jsmn_copy_str(json, &toks[v], ce->room, sizeof(ce->room));
						else if (jsmn_eq(json, &toks[f], "sender_name")) jsmn_copy_str(json, &toks[v], ce->sender_name, sizeof(ce->sender_name));
						else if (jsmn_eq(json, &toks[f], "body")) jsmn_copy_str(json, &toks[v], ce->body, sizeof(ce->body));
						else if (jsmn_eq(json, &toks[f], "ts")) ce->ts = jsmn_tolong(json, &toks[v]);
						f = jsmn_skip(toks, v);
					}
				}
			}
		}
		else if (jsmn_eq(json, &toks[i], "invites") && toks[val].type == JSMN_ARRAY)
		{
			int cur = val + 1, k;
			has_inv_field = 1;
			for (k = 0; k < toks[val].size; k++)
			{
				int obj_i = cur;
				cur = jsmn_skip(toks, obj_i);
				if (toks[obj_i].type == JSMN_OBJECT && tmp_inv_n < FS_MAX_INVITES)
				{
					struct fs_invite_entry *iv = &tmp_inv[tmp_inv_n++];
					int f = obj_i + 1, fp;
					memset(iv, 0, sizeof(*iv));
					for (fp = 0; fp < toks[obj_i].size; fp++)
					{
						int v = f + 1;
						if (jsmn_eq(json, &toks[f], "id")) iv->id = jsmn_tolong(json, &toks[v]);
						else if (jsmn_eq(json, &toks[f], "from_id")) jsmn_copy_str(json, &toks[v], iv->from_id, sizeof(iv->from_id));
						else if (jsmn_eq(json, &toks[f], "from_name")) jsmn_copy_str(json, &toks[v], iv->from_name, sizeof(iv->from_name));
						else if (jsmn_eq(json, &toks[f], "game_id")) jsmn_copy_str(json, &toks[v], iv->game_id, sizeof(iv->game_id));
						else if (jsmn_eq(json, &toks[f], "map_mode")) jsmn_copy_str(json, &toks[v], iv->map_mode, sizeof(iv->map_mode));
						else if (jsmn_eq(json, &toks[f], "join_address")) jsmn_copy_str(json, &toks[v], iv->join_address, sizeof(iv->join_address));
						f = jsmn_skip(toks, v);
					}
				}
			}
		}
		i = jsmn_skip(toks, val);
	}

	EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->online_count = online_cnt;
	st->friend_count = tmp_fr_n;
	memcpy(st->friends, tmp_fr, sizeof(tmp_fr));
	st->request_count = tmp_rq_n;
	memcpy(st->requests, tmp_rq, sizeof(tmp_rq));
	st->poll_seq++;
	st->online_player_count = tmp_on_n;
	memcpy(st->online_players, tmp_on, sizeof(tmp_on));
	if (tmp_msg_n > 0)
	{
		int m;
		st->message_count = tmp_msg_n;
		memcpy(st->messages, tmp_msg, sizeof(tmp_msg));
		for (m = 0; m < tmp_msg_n; m++)
		{
			if (tmp_msg[m].id > st->last_msg_id)
				st->last_msg_id = tmp_msg[m].id;
		}
	}
	if (has_inv_field)
	{
		int ni, oi;
		for (ni = 0; ni < tmp_inv_n; ni++)
		{
			for (oi = 0; oi < st->invite_count; oi++)
			{
				if (st->invites[oi].id == tmp_inv[ni].id && st->invites[oi].dismissed)
				{
					tmp_inv[ni].dismissed = 1;
					break;
				}
			}
		}
		st->invite_count = tmp_inv_n;
		memcpy(st->invites, tmp_inv, sizeof(tmp_inv));
	}
	st->chat_dirty = 1;
	snprintf(st->status_banner, sizeof(st->status_banner), "FaberLive connected (%d online)", online_cnt);
	if (self_cos_rev > st->cosmetics.cosmetics_rev && !st->cosmetics.dirty_local)
		InterlockedExchange(&st->req_profile_stats, 1);
	LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	free(toks);
}

static void parse_dm_array(const char *js, const jsmntok_t *t, int arr_idx, struct fs_dm_entry *dst, int *out_cnt, int cap)
{
	int cur = arr_idx + 1, k;
	int cnt = 0;
	for (k = 0; k < t[arr_idx].size; k++)
	{
		int obj_i = cur;
		cur = jsmn_skip(t, obj_i);
		if (t[obj_i].type == JSMN_OBJECT && cnt < cap)
		{
			struct fs_dm_entry *dm = &dst[cnt];
			int f = obj_i + 1, p;
			char kind_buf[16] = "";
			memset(dm, 0, sizeof(*dm));
			for (p = 0; p < t[obj_i].size; p++)
			{
				int val = f + 1;
				if (jsmn_eq(js, &t[f], "id")) dm->id = jsmn_tolong(js, &t[val]);
				else if (jsmn_eq(js, &t[f], "from_id")) jsmn_copy_str(js, &t[val], dm->from_id, sizeof(dm->from_id));
				else if (jsmn_eq(js, &t[f], "from_name")) jsmn_copy_str(js, &t[val], dm->from_name, sizeof(dm->from_name));
				else if (jsmn_eq(js, &t[f], "to_id")) jsmn_copy_str(js, &t[val], dm->to_id, sizeof(dm->to_id));
				else if (jsmn_eq(js, &t[f], "kind")) jsmn_copy_str(js, &t[val], kind_buf, sizeof(kind_buf));
				else if (jsmn_eq(js, &t[f], "body")) jsmn_copy_str(js, &t[val], dm->body, sizeof(dm->body));
				else if (jsmn_eq(js, &t[f], "duration_ms")) dm->duration_ms = (int)jsmn_tolong(js, &t[val]);
				else if (jsmn_eq(js, &t[f], "read_at")) dm->read_at = jsmn_tolong(js, &t[val]);
				else if (jsmn_eq(js, &t[f], "created_at")) dm->created_at = jsmn_tolong(js, &t[val]);
				f = jsmn_skip(t, val);
			}
			dm->is_voice = (_stricmp(kind_buf, "voice") == 0) ? 1 : 0;
			cnt++;
		}
	}
	*out_cnt = cnt;
}

static void apply_messages_json(struct fs_faberlive_state *st, const char *json)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, pairs;
	int unread_cnt = 0, has_ok = 0;
	struct fs_dm_entry tmp_in[FS_MAX_DMS], tmp_sent[24];
	struct fs_block_entry tmp_blk[FS_MAX_BLOCKS];
	struct fs_recent_player tmp_rec[FS_MAX_RECENT];
	int in_n = 0, sent_n = 0, blk_n = 0, rec_n = 0;

	if (!json || !json[0]) return;
	toks = (jsmntok_t *)calloc(3072, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 3072);
	if (r < 1 || toks[0].type != JSMN_OBJECT)
	{
		free(toks);
		return;
	}
	memset(tmp_in, 0, sizeof(tmp_in));
	memset(tmp_sent, 0, sizeof(tmp_sent));
	memset(tmp_blk, 0, sizeof(tmp_blk));
	memset(tmp_rec, 0, sizeof(tmp_rec));

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int val = i + 1;
		if (jsmn_eq(json, &toks[i], "ok"))
		{
			has_ok = (toks[val].type == JSMN_PRIMITIVE && json[toks[val].start] == 't') ? 1 : 0;
		}
		else if (jsmn_eq(json, &toks[i], "unread_count"))
			unread_cnt = (int)jsmn_tolong(json, &toks[val]);
		else if (jsmn_eq(json, &toks[i], "inbox") && toks[val].type == JSMN_ARRAY)
			parse_dm_array(json, toks, val, tmp_in, &in_n, FS_MAX_DMS);
		else if (jsmn_eq(json, &toks[i], "sent") && toks[val].type == JSMN_ARRAY)
			parse_dm_array(json, toks, val, tmp_sent, &sent_n, 24);
		else if (jsmn_eq(json, &toks[i], "blocks") && toks[val].type == JSMN_ARRAY)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				int obj_i = cur;
				cur = jsmn_skip(toks, obj_i);
				if (toks[obj_i].type == JSMN_OBJECT && blk_n < FS_MAX_BLOCKS)
				{
					struct fs_block_entry *be = &tmp_blk[blk_n++];
					int f = obj_i + 1, fp;
					int got_gran = 0;
					for (fp = 0; fp < toks[obj_i].size; fp++)
					{
						int v = f + 1;
						if (jsmn_eq(json, &toks[f], "target_id")) jsmn_copy_str(json, &toks[v], be->target_id, sizeof(be->target_id));
						else if (jsmn_eq(json, &toks[f], "target_name")) jsmn_copy_str(json, &toks[v], be->target_name, sizeof(be->target_name));
						else if (jsmn_eq(json, &toks[f], "muted_only")) be->muted_only = (int)jsmn_tolong(json, &toks[v]);
						else if (jsmn_eq(json, &toks[f], "mute_voice")) { be->mute_voice = (int)jsmn_tolong(json, &toks[v]); got_gran = 1; }
						else if (jsmn_eq(json, &toks[f], "mute_chat")) { be->mute_chat = (int)jsmn_tolong(json, &toks[v]); got_gran = 1; }
						else if (jsmn_eq(json, &toks[f], "blocked")) { be->blocked = (int)jsmn_tolong(json, &toks[v]); got_gran = 1; }
						else if (jsmn_eq(json, &toks[f], "created_at")) be->created_at = jsmn_tolong(json, &toks[v]);
						f = jsmn_skip(toks, v);
					}
					if (!got_gran)
					{
						be->blocked = be->muted_only ? 0 : 1;
						be->mute_voice = 1;
						be->mute_chat = be->blocked ? 1 : 0;
					}
				}
			}
		}
		else if (jsmn_eq(json, &toks[i], "recent_players") && toks[val].type == JSMN_ARRAY)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				int obj_i = cur;
				cur = jsmn_skip(toks, obj_i);
				if (toks[obj_i].type == JSMN_OBJECT && rec_n < FS_MAX_RECENT)
				{
					struct fs_recent_player *rp = &tmp_rec[rec_n++];
					int f = obj_i + 1, fp;
					for (fp = 0; fp < toks[obj_i].size; fp++)
					{
						int v = f + 1;
						if (jsmn_eq(json, &toks[f], "peer_id")) jsmn_copy_str(json, &toks[v], rp->peer_id, sizeof(rp->peer_id));
						else if (jsmn_eq(json, &toks[f], "peer_name")) jsmn_copy_str(json, &toks[v], rp->peer_name, sizeof(rp->peer_name));
						else if (jsmn_eq(json, &toks[f], "game_id")) jsmn_copy_str(json, &toks[v], rp->game_id, sizeof(rp->game_id));
						else if (jsmn_eq(json, &toks[f], "map_mode")) jsmn_copy_str(json, &toks[v], rp->map_mode, sizeof(rp->map_mode));
						else if (jsmn_eq(json, &toks[f], "last_met_ts")) rp->last_met_ts = jsmn_tolong(json, &toks[v]);
						f = jsmn_skip(toks, v);
					}
				}
			}
		}
		i = jsmn_skip(toks, val);
	}

	if (has_ok)
	{
		EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		st->dm_unread_count = unread_cnt;
		st->dm_inbox_count = in_n;
		memcpy(st->dm_inbox, tmp_in, sizeof(tmp_in));
		st->dm_sent_count = sent_n;
		memcpy(st->dm_sent, tmp_sent, sizeof(tmp_sent));
		st->block_count = blk_n;
		memcpy(st->blocks, tmp_blk, sizeof(tmp_blk));
		st->recent_count = rec_n;
		memcpy(st->recent_players, tmp_rec, sizeof(tmp_rec));
		st->dm_loaded = 1;
		st->dm_poll_seq++;
		LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	}
	free(toks);
}

static int parse_audio_b64_json(const char *json, unsigned char **out_ogg, size_t *out_len, int *out_dur_ms)
{
	const char *p, *q, *dp;
	size_t b64_len;
	unsigned char *raw;
	size_t raw_len = 0;
	int dur = 0;
	if (!json || !out_ogg || !out_len) return 0;
	*out_ogg = NULL;
	*out_len = 0;
	if (out_dur_ms) *out_dur_ms = 0;

	dp = strstr(json, "\"duration_ms\"");
	if (dp)
	{
		dp = strchr(dp, ':');
		if (dp) dur = (int)strtol(dp + 1, NULL, 10);
	}
	p = strstr(json, "\"audio_b64\"");
	if (!p) return 0;
	p = strchr(p, ':');
	if (!p) return 0;
	p = strchr(p, '"');
	if (!p) return 0;
	p++;
	q = strchr(p, '"');
	if (!q || q <= p) return 0;
	b64_len = (size_t)(q - p);
	raw = fs_b64_decode(p, b64_len, &raw_len);
	if (!raw || raw_len < 4 || memcmp(raw, "OggS", 4) != 0)
	{
		free(raw);
		return 0;
	}
	*out_ogg = raw;
	*out_len = raw_len;
	if (out_dur_ms) *out_dur_ms = dur;
	return 1;
}

void fs_faberlive_seasons_set_unlocked(struct fs_seasons_state *se, int np_id, int unlocked)
{
	int byte_i, bit_i;
	if (!se || np_id < 0 || np_id > 511) return;
	byte_i = np_id >> 3;
	bit_i = np_id & 7;
	if (unlocked)
		se->unlocked_mask[byte_i] |= (unsigned char)(1u << bit_i);
	else
		se->unlocked_mask[byte_i] &= (unsigned char)(~(1u << bit_i));
}

void fs_faberlive_seasons_set_emblem_unlocked(struct fs_seasons_state *se, int fg_id, int unlocked)
{
	int byte_i, bit_i;
	if (!se || fg_id < 0 || fg_id > 255) return;
	byte_i = fg_id >> 3;
	bit_i = fg_id & 7;
	if (unlocked)
		se->unlocked_emblem_mask[byte_i] |= (unsigned char)(1u << bit_i);
	else
		se->unlocked_emblem_mask[byte_i] &= (unsigned char)(~(1u << bit_i));
}

void fs_faberlive_seasons_set_visor_unlocked(struct fs_seasons_state *se, int visor_id, int unlocked)
{
	if (!se || visor_id < 0 || visor_id > 31) return;
	if (unlocked)
		se->unlocked_visor_mask |= (1u << visor_id);
	else
		se->unlocked_visor_mask &= ~(1u << visor_id);
}

void fs_faberlive_seasons_set_fx_unlocked(struct fs_seasons_state *se, int fx_id, int unlocked)
{
	if (!se || fx_id < 0 || fx_id > 31) return;
	if (unlocked)
		se->unlocked_fx_mask |= (1u << fx_id);
	else
		se->unlocked_fx_mask &= ~(1u << fx_id);
}

void fs_faberlive_seasons_set_wskin_unlocked(struct fs_seasons_state *se, int skin_id, int unlocked)
{
	if (!se || skin_id < 0 || skin_id > 31) return;
	if (unlocked)
		se->unlocked_wskin_mask |= (1u << skin_id);
	else
		se->unlocked_wskin_mask &= ~(1u << skin_id);
}

void fs_faberlive_seasons_set_askin_unlocked(struct fs_seasons_state *se, int skin_id, int unlocked)
{
	if (!se || skin_id < 0 || skin_id > 31) return;
	if (unlocked)
		se->unlocked_askin_mask |= (1u << skin_id);
	else
		se->unlocked_askin_mask &= ~(1u << skin_id);
}

static int stat_ach_bit_set(const struct fs_profile_stats *s, int bit_idx)
{
	if (!s || bit_idx < 0 || bit_idx >= 40) return 0;
	if (bit_idx < 32)
		return (s->achievements_lo & (1UL << bit_idx)) != 0;
	return (s->achievements_hi & (1UL << (bit_idx - 32))) != 0;
}

static int stat_career_level(const struct fs_profile_stats *s)
{
	int t, r;
	if (!s) return 1;
	if (s->career_level >= 1) return s->career_level;
	t = s->mcc_tour >= 1 ? s->mcc_tour : 1;
	r = s->mcc_rank >= 1 ? s->mcc_rank : 1;
	return (t - 1) * 30 + r;
}

int fs_faberlive_base_np_unlocked(
	const struct fs_faberlive_state *st,
	int np_id,
	char *out_req,
	size_t req_sz,
	int *out_cur,
	int *out_target)
{
	static const int s_lvl_map[6] = { 10, 20, 35, 50, 75, 150 };
	static const int s_mastery_targets[4] = { 50, 100, 200, 500 };
	static const char *const s_weapon_names[10] = {
		"MAGNUM", "ASSAULT RIFLE", "SHOTGUN", "SNIPER", "ROCKET",
		"PLASMA PISTOL", "PLASMA RIFLE", "NEEDLER", "FLAMETHROWER", "FUEL ROD"
	};
	const struct fs_profile_stats *s = st ? &st->stats : NULL;
	int lvl = stat_career_level(s);
	int ok = 0, cur = 0, tgt = 1;
	char req[64] = "LOCKED";

	if (np_id == 0 || np_id == 1)
	{
		ok = 1; cur = 1; tgt = 1;
		snprintf(req, sizeof(req), "STARTER");
	}
	else if (np_id == 2 || np_id == 3 || np_id == 4 || np_id == 5 || np_id == 6 || np_id == 13)
	{
		int li = (np_id == 13) ? 5 : (np_id - 2);
		tgt = s_lvl_map[li];
		cur = lvl < tgt ? lvl : tgt;
		ok = (lvl >= tgt);
		snprintf(req, sizeof(req), "CAREER LVL %d", tgt);
	}
	else if (np_id == 7)
	{
		ok = stat_ach_bit_set(s, 17);
		cur = ok ? 1 : 0; tgt = 1;
		snprintf(req, sizeof(req), "ACH: FF 1ST SET");
	}
	else if (np_id == 8)
	{
		ok = stat_ach_bit_set(s, 12);
		cur = ok ? 1 : 0; tgt = 1;
		snprintf(req, sizeof(req), "ACH: ANY LVL LEGENDARY");
	}
	else if (np_id == 9)
	{
		ok = stat_ach_bit_set(s, 13);
		cur = ok ? 1 : 0; tgt = 1;
		snprintf(req, sizeof(req), "ACH: FINISH CAMPAIGN");
	}
	else if (np_id == 10)
	{
		ok = stat_ach_bit_set(s, 16);
		cur = ok ? 1 : 0; tgt = 1;
		snprintf(req, sizeof(req), "ACH: CAMPAIGN LEGENDARY");
	}
	else if (np_id == 11)
	{
		int i, cnt = 0;
		for (i = 0; i < 10; i++)
		{
			if (stat_ach_bit_set(s, 18 + i)) cnt++;
		}
		ok = (cnt >= 10);
		cur = cnt; tgt = 10;
		snprintf(req, sizeof(req), "ACH: ALL 10 FF SETS");
	}
	else if (np_id == 12)
	{
		int i, cnt = 0;
		for (i = 0; i < 10; i++)
		{
			if (stat_ach_bit_set(s, 28 + i)) cnt++;
		}
		if (stat_ach_bit_set(s, 38)) cnt++;
		ok = (cnt >= 11);
		cur = cnt; tgt = 11;
		snprintf(req, sizeof(req), "ACH: ALL SKULLS + ELITE");
	}
	else if (np_id == 14)
	{
		int i, cnt = 0;
		for (i = 0; i < 40; i++)
		{
			if (stat_ach_bit_set(s, i)) cnt++;
		}
		if (s && s->achievements_unlocked > cnt) cnt = s->achievements_unlocked;
		ok = (cnt >= 40);
		cur = cnt < 40 ? cnt : 40; tgt = 40;
		snprintf(req, sizeof(req), "ACH: ALL 40 ACHIEVEMENTS");
	}
	else if (np_id == 15)
	{
		int w, plat_cnt = 0;
		for (w = 0; w < 10; w++)
		{
			if (s && s->weapon_kills[w] >= 500) plat_cnt++;
		}
		ok = (lvl >= 301 || plat_cnt >= 10);
		cur = ok ? 10 : plat_cnt;
		tgt = 10;
		snprintf(req, sizeof(req), "TOUR 11 OR 10 PLATINUM");
	}
	else if (np_id >= 16 && np_id < 56)
	{
		int w = (np_id - 16) / 4;
		int t = (np_id - 16) % 4;
		int kills = s ? s->weapon_kills[w] : 0;
		tgt = s_mastery_targets[t];
		cur = kills < tgt ? kills : tgt;
		ok = (kills >= tgt);
		snprintf(req, sizeof(req), "%s (%d/%d)", s_weapon_names[w], cur, tgt);
	}
	else if (np_id >= 56 && np_id < 60)
	{
		int byte_i = np_id >> 3;
		int bit_i = np_id & 7;
		ok = (st && (st->seasons.unlocked_mask[byte_i] & (unsigned char)(1u << bit_i)) != 0) ? 1 : 0;
		cur = ok ? 1 : 0; tgt = 1;
		snprintf(req, sizeof(req), "SEASONAL EVENT");
	}
	else if (np_id >= 60 && np_id < 84)
	{
		ok = 1; cur = 1; tgt = 1;
		snprintf(req, sizeof(req), "FREE FLAG");
	}

	if (out_req && req_sz > 0) snprintf(out_req, req_sz, "%s", req);
	if (out_cur) *out_cur = cur;
	if (out_target) *out_target = tgt;
	return ok;
}

int fs_faberlive_emblem_bg_unlocked(
	const struct fs_faberlive_state *st,
	int bg_id,
	char *out_req,
	size_t req_sz)
{
	static const int s_bg_lvls[6] = { 10, 20, 35, 50, 65, 85 };
	const struct fs_profile_stats *s = st ? &st->stats : NULL;
	int lvl = stat_career_level(s);
	int ok = 0;
	char req[64] = "STARTER";

	if (bg_id >= 0 && bg_id < 8)
	{
		ok = 1;
	}
	else if (bg_id >= 8 && bg_id <= 13)
	{
		int tgt = s_bg_lvls[bg_id - 8];
		ok = (lvl >= tgt);
		snprintf(req, sizeof(req), "CAREER LVL %d", tgt);
	}
	else if (bg_id == 14)
	{
		ok = stat_ach_bit_set(s, 13);
		snprintf(req, sizeof(req), "ACH: FINISH CAMPAIGN");
	}
	else if (bg_id == 15)
	{
		ok = (stat_ach_bit_set(s, 16) || stat_ach_bit_set(s, 17));
		snprintf(req, sizeof(req), "ACH: LEGENDARY OR FF SET");
	}

	if (out_req && req_sz > 0) snprintf(out_req, req_sz, "%s", req);
	return ok;
}

int fs_faberlive_count_base_np_unlocked(const struct fs_faberlive_state *st)
{
	int id, cnt = 0;
	for (id = 0; id < 84; id++)
	{
		if (fs_faberlive_base_np_unlocked(st, id, NULL, 0, NULL, NULL))
			cnt++;
	}
	return cnt;
}

int fs_faberlive_np_is_unlocked(const struct fs_faberlive_state *st, int np_id)
{
	int byte_i, bit_i;
	if (np_id >= 0 && np_id < 84)
		return fs_faberlive_base_np_unlocked(st, np_id, NULL, 0, NULL, NULL);
	if (!st || np_id < 84 || np_id > 511) return 0;
	byte_i = np_id >> 3;
	bit_i = np_id & 7;
	return (st->seasons.unlocked_mask[byte_i] & (unsigned char)(1u << bit_i)) != 0;
}

int fs_faberlive_emblem_fg_is_unlocked(const struct fs_faberlive_state *st, int fg_id)
{
	int byte_i, bit_i;
	if (fg_id >= 0 && fg_id < 164) return 1;
	if (!st || fg_id < 164 || fg_id >= 196) return 0;
	byte_i = fg_id >> 3;
	bit_i = fg_id & 7;
	return (st->seasons.unlocked_emblem_mask[byte_i] & (unsigned char)(1u << bit_i)) != 0;
}

int fs_faberlive_visor_is_unlocked(const struct fs_faberlive_state *st, int visor_id)
{
	if (visor_id >= 0 && visor_id <= 3) return 1;
	if (!st || visor_id < 4 || visor_id > 15) return 0;
	return (st->seasons.unlocked_visor_mask & (1u << visor_id)) != 0;
}

int fs_faberlive_armor_fx_is_unlocked(const struct fs_faberlive_state *st, int fx_id)
{
	if (fx_id >= 0 && fx_id <= 3) return 1;
	if (!st || fx_id < 4 || fx_id > 15) return 0;
	return (st->seasons.unlocked_fx_mask & (1u << fx_id)) != 0;
}

int fs_faberlive_weapon_skin_is_unlocked(const struct fs_faberlive_state *st, int skin_id)
{
	if (skin_id >= 0 && skin_id <= 3) return 1;
	if (!st || skin_id < 4 || skin_id > 15) return 0;
	return (st->seasons.unlocked_wskin_mask & (1u << skin_id)) != 0;
}

int fs_faberlive_armor_skin_is_unlocked(const struct fs_faberlive_state *st, int skin_id)
{
	if (skin_id >= 0 && skin_id <= 3) return 1;
	if (!st || skin_id < 4 || skin_id > 15) return 0;
	return (st->seasons.unlocked_askin_mask & (1u << skin_id)) != 0;
}

int fs_faberlive_seasons_save_cache(const char *suite_root, const struct fs_seasons_state *se)
{
	char suite_dir[600], id_dir[600], path[600];
	FILE *fp;
	int i, first = 1;
	if (!suite_root || !suite_root[0] || !se) return 0;
	snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", suite_root);
	snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", suite_root);
#ifdef _WIN32
	CreateDirectoryA(suite_dir, NULL);
	CreateDirectoryA(id_dir, NULL);
#endif
	snprintf(path, sizeof(path), "%s\\seasons_entitlements.txt", id_dir);
	fp = fopen(path, "w");
	if (!fp) return 0;
	fprintf(fp, "OWNER:%s\n", se->owner_id);
	fprintf(fp, "CREDITS:%d:%d:%d\n", se->credits_balance, se->lifetime_earned, se->lifetime_spent);
	fprintf(fp, "UNLOCKED:");
	for (i = 84; i <= 511; i++)
	{
		if ((se->unlocked_mask[i >> 3] & (unsigned char)(1u << (i & 7))) != 0)
		{
			fprintf(fp, "%s%d", first ? "" : ",", i);
			first = 0;
		}
	}
	fprintf(fp, "\nUNLOCKED_EMBLEMS:");
	first = 1;
	for (i = 164; i < 196; i++)
	{
		if ((se->unlocked_emblem_mask[i >> 3] & (unsigned char)(1u << (i & 7))) != 0)
		{
			fprintf(fp, "%s%d", first ? "" : ",", i);
			first = 0;
		}
	}
	fprintf(fp, "\nUNLOCKED_VISORS:");
	first = 1;
	for (i = 4; i < 16; i++)
	{
		if ((se->unlocked_visor_mask & (1u << i)) != 0)
		{
			fprintf(fp, "%s%d", first ? "" : ",", i);
			first = 0;
		}
	}
	fprintf(fp, "\nUNLOCKED_FX:");
	first = 1;
	for (i = 4; i < 16; i++)
	{
		if ((se->unlocked_fx_mask & (1u << i)) != 0)
		{
			fprintf(fp, "%s%d", first ? "" : ",", i);
			first = 0;
		}
	}
	fprintf(fp, "\nUNLOCKED_WSKINS:");
	first = 1;
	for (i = 4; i < 16; i++)
	{
		if ((se->unlocked_wskin_mask & (1u << i)) != 0)
		{
			fprintf(fp, "%s%d", first ? "" : ",", i);
			first = 0;
		}
	}
	fprintf(fp, "\nUNLOCKED_ASKINS:");
	first = 1;
	for (i = 4; i < 16; i++)
	{
		if ((se->unlocked_askin_mask & (1u << i)) != 0)
		{
			fprintf(fp, "%s%d", first ? "" : ",", i);
			first = 0;
		}
	}
	fprintf(fp, "\nRECEIPT:%s\n", se->receipt_sig);
	fclose(fp);
	return 1;
}

int fs_faberlive_seasons_load_cache(const char *suite_root, struct fs_seasons_state *se)
{
	char path[600], line[2048];
	FILE *fp;
	if (!se) return 0;
	memset(se, 0, sizeof(*se));
	se->unlocked_visor_mask = 0x0Fu;
	se->unlocked_fx_mask = 0x0Fu;
	se->unlocked_wskin_mask = 0x0Fu;
	se->unlocked_askin_mask = 0x0Fu;
	snprintf(se->status_msg, sizeof(se->status_msg), "Earn Credits from Challenges, Ranks & Suite Games.");
	se->status_ok = 1;
	if (!suite_root || !suite_root[0]) return 0;
	snprintf(path, sizeof(path), "%s\\Suite\\FaberLive_data\\seasons_entitlements.txt", suite_root);
	fp = fopen(path, "r");
	if (!fp) return 0;
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "OWNER:", 6) == 0)
			snprintf(se->owner_id, sizeof(se->owner_id), "%s", line + 6);
		else if (strncmp(line, "CREDITS:", 8) == 0)
			sscanf(line + 8, "%d:%d:%d", &se->credits_balance, &se->lifetime_earned, &se->lifetime_spent);
		else if (strncmp(line, "UNLOCKED:", 9) == 0)
		{
			const char *p = line + 9;
			while (*p)
			{
				while (*p == ',' || *p == ' ') p++;
				if (!*p) break;
				{
					int id = atoi(p);
					if (id >= 84 && id <= 511)
					{
						fs_faberlive_seasons_set_unlocked(se, id, 1);
						se->unlocked_count++;
					}
					while (*p && *p != ',') p++;
				}
			}
		}
		else if (strncmp(line, "UNLOCKED_EMBLEMS:", 17) == 0)
		{
			const char *p = line + 17;
			while (*p)
			{
				while (*p == ',' || *p == ' ') p++;
				if (!*p) break;
				{
					int id = atoi(p);
					if (id >= 164 && id < 196)
					{
						fs_faberlive_seasons_set_emblem_unlocked(se, id, 1);
						se->unlocked_emblems_count++;
					}
					while (*p && *p != ',') p++;
				}
			}
		}
		else if (strncmp(line, "UNLOCKED_VISORS:", 16) == 0)
		{
			const char *p = line + 16;
			while (*p)
			{
				while (*p == ',' || *p == ' ') p++;
				if (!*p) break;
				{
					int id = atoi(p);
					if (id >= 0 && id < 16)
					{
						fs_faberlive_seasons_set_visor_unlocked(se, id, 1);
						if (id >= 4) se->unlocked_visors_count++;
					}
					while (*p && *p != ',') p++;
				}
			}
		}
		else if (strncmp(line, "UNLOCKED_FX:", 12) == 0)
		{
			const char *p = line + 12;
			while (*p)
			{
				while (*p == ',' || *p == ' ') p++;
				if (!*p) break;
				{
					int id = atoi(p);
					if (id >= 0 && id < 16)
					{
						fs_faberlive_seasons_set_fx_unlocked(se, id, 1);
						if (id >= 4) se->unlocked_fx_count++;
					}
					while (*p && *p != ',') p++;
				}
			}
		}
		else if (strncmp(line, "UNLOCKED_WSKINS:", 16) == 0)
		{
			const char *p = line + 16;
			while (*p)
			{
				while (*p == ',' || *p == ' ') p++;
				if (!*p) break;
				{
					int id = atoi(p);
					if (id >= 0 && id < 16)
					{
						fs_faberlive_seasons_set_wskin_unlocked(se, id, 1);
						if (id >= 4) se->unlocked_wskin_count++;
					}
					while (*p && *p != ',') p++;
				}
			}
		}
		else if (strncmp(line, "UNLOCKED_ASKINS:", 16) == 0)
		{
			const char *p = line + 16;
			while (*p)
			{
				while (*p == ',' || *p == ' ') p++;
				if (!*p) break;
				{
					int id = atoi(p);
					if (id >= 0 && id < 16)
					{
						fs_faberlive_seasons_set_askin_unlocked(se, id, 1);
						if (id >= 4) se->unlocked_askin_count++;
					}
					while (*p && *p != ',') p++;
				}
			}
		}
		else if (strncmp(line, "RECEIPT:", 8) == 0)
			snprintf(se->receipt_sig, sizeof(se->receipt_sig), "%s", line + 8);
	}
	fclose(fp);
	se->loaded = 1;
	return 1;
}

static void apply_seasons_json(struct fs_faberlive_state *st, const char *json, int is_unlock_resp)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, pairs;
	int ok_flag = 0, bal = -1, earned = -1, spent = -1, newly_granted = 0;
	int unl_cnt = 0, unl_em_cnt = 0, unl_vs_cnt = 0, unl_fx_cnt = 0, unl_ws_cnt = 0, unl_as_cnt = 0;
	unsigned char new_mask[64];
	unsigned char new_em_mask[32];
	unsigned int new_vs_mask = 0x0Fu;
	unsigned int new_fx_mask = 0x0Fu;
	unsigned int new_ws_mask = 0x0Fu;
	unsigned int new_as_mask = 0x0Fu;
	char err[128] = "", owner[48] = "", rsig[96] = "", unl_name[64] = "";
	int unlocked_np = -1, unlocked_em = -1, unlocked_vs = -1, unlocked_fx = -1, unlocked_ws = -1, unlocked_as = -1;
	if (!json || !json[0])
	{
#ifdef _WIN32
		if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		st->seasons.busy = 0;
		if (is_unlock_resp)
		{
			st->seasons.status_ok = 0;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg), "Offline: unable to reach halostats.cc/api/seasons.");
		}
		if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
		return;
	}
	toks = (jsmntok_t *)calloc(8192, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 8192);
	if (r < 1 || toks[0].type != JSMN_OBJECT) { free(toks); return; }
	memset(new_mask, 0, sizeof(new_mask));
	memset(new_em_mask, 0, sizeof(new_em_mask));

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int v = i + 1;
		if (jsmn_eq(json, &toks[i], "ok")) ok_flag = jsmn_is_true(json, &toks[v]);
		else if (jsmn_eq(json, &toks[i], "error")) jsmn_copy_str(json, &toks[v], err, sizeof(err));
		else if (jsmn_eq(json, &toks[i], "owner_id")) jsmn_copy_str(json, &toks[v], owner, sizeof(owner));
		else if (jsmn_eq(json, &toks[i], "newly_granted")) newly_granted = (int)jsmn_tolong(json, &toks[v]);
		else if (jsmn_eq(json, &toks[i], "wallet") && toks[v].type == JSMN_OBJECT)
		{
			int f = v + 1, fp;
			for (fp = 0; fp < toks[v].size; fp++)
			{
				int wv = f + 1;
				if (jsmn_eq(json, &toks[f], "credits_balance")) bal = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "lifetime_earned")) earned = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "lifetime_spent")) spent = (int)jsmn_tolong(json, &toks[wv]);
				f = jsmn_skip(toks, wv);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_np_ids") && toks[v].type == JSMN_ARRAY)
		{
			int a = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int id = (int)jsmn_tolong(json, &toks[a]);
				if (id >= 84 && id <= 511)
				{
					new_mask[id >> 3] |= (unsigned char)(1u << (id & 7));
					unl_cnt++;
				}
				a = jsmn_skip(toks, a);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_emblem_ids") && toks[v].type == JSMN_ARRAY)
		{
			int a = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int id = (int)jsmn_tolong(json, &toks[a]);
				if (id >= 164 && id < 196)
				{
					new_em_mask[id >> 3] |= (unsigned char)(1u << (id & 7));
					unl_em_cnt++;
				}
				a = jsmn_skip(toks, a);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_visor_ids") && toks[v].type == JSMN_ARRAY)
		{
			int a = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int id = (int)jsmn_tolong(json, &toks[a]);
				if (id >= 0 && id < 16)
				{
					if ((new_vs_mask & (1u << id)) == 0 && id >= 4)
						unl_vs_cnt++;
					new_vs_mask |= (1u << id);
				}
				a = jsmn_skip(toks, a);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_fx_ids") && toks[v].type == JSMN_ARRAY)
		{
			int a = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int id = (int)jsmn_tolong(json, &toks[a]);
				if (id >= 0 && id < 16)
				{
					if ((new_fx_mask & (1u << id)) == 0 && id >= 4)
						unl_fx_cnt++;
					new_fx_mask |= (1u << id);
				}
				a = jsmn_skip(toks, a);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_wskin_ids") && toks[v].type == JSMN_ARRAY)
		{
			int a = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int id = (int)jsmn_tolong(json, &toks[a]);
				if (id >= 0 && id < 16)
				{
					if ((new_ws_mask & (1u << id)) == 0 && id >= 4)
						unl_ws_cnt++;
					new_ws_mask |= (1u << id);
				}
				a = jsmn_skip(toks, a);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_askin_ids") && toks[v].type == JSMN_ARRAY)
		{
			int a = v + 1, k;
			for (k = 0; k < toks[v].size; k++)
			{
				int id = (int)jsmn_tolong(json, &toks[a]);
				if (id >= 0 && id < 16)
				{
					if ((new_as_mask & (1u << id)) == 0 && id >= 4)
						unl_as_cnt++;
					new_as_mask |= (1u << id);
				}
				a = jsmn_skip(toks, a);
			}
		}
		else if (jsmn_eq(json, &toks[i], "unlocked_item") && toks[v].type == JSMN_OBJECT)
		{
			int f = v + 1, fp;
			for (fp = 0; fp < toks[v].size; fp++)
			{
				int wv = f + 1;
				if (jsmn_eq(json, &toks[f], "np_id")) unlocked_np = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "emblem_id")) unlocked_em = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "visor_id")) unlocked_vs = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "fx_id")) unlocked_fx = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "wskin_id")) unlocked_ws = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "askin_id")) unlocked_as = (int)jsmn_tolong(json, &toks[wv]);
				else if (jsmn_eq(json, &toks[f], "name")) jsmn_copy_str(json, &toks[wv], unl_name, sizeof(unl_name));
				f = jsmn_skip(toks, wv);
			}
		}
		else if (jsmn_eq(json, &toks[i], "receipt") && toks[v].type == JSMN_OBJECT)
		{
			int f = v + 1, fp;
			for (fp = 0; fp < toks[v].size; fp++)
			{
				int wv = f + 1;
				if (jsmn_eq(json, &toks[f], "sig")) jsmn_copy_str(json, &toks[wv], rsig, sizeof(rsig));
				f = jsmn_skip(toks, wv);
			}
		}
		i = jsmn_skip(toks, v);
	}

#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	st->seasons.busy = 0;
	if (ok_flag)
	{
		int equipped_any = 0;
		int tot_unl = unl_cnt + unl_em_cnt + unl_vs_cnt + unl_fx_cnt + unl_ws_cnt + unl_as_cnt;
		st->seasons.loaded = 1;
		if (owner[0]) snprintf(st->seasons.owner_id, sizeof(st->seasons.owner_id), "%s", owner);
		if (bal >= 0) st->seasons.credits_balance = bal;
		if (earned >= 0) st->seasons.lifetime_earned = earned;
		if (spent >= 0) st->seasons.lifetime_spent = spent;
		memcpy(st->seasons.unlocked_mask, new_mask, sizeof(new_mask));
		memcpy(st->seasons.unlocked_emblem_mask, new_em_mask, sizeof(new_em_mask));
		st->seasons.unlocked_visor_mask = new_vs_mask;
		st->seasons.unlocked_fx_mask = new_fx_mask;
		st->seasons.unlocked_wskin_mask = new_ws_mask;
		st->seasons.unlocked_askin_mask = new_as_mask;
		st->seasons.unlocked_count = unl_cnt;
		st->seasons.unlocked_emblems_count = unl_em_cnt;
		st->seasons.unlocked_visors_count = unl_vs_cnt;
		st->seasons.unlocked_fx_count = unl_fx_cnt;
		st->seasons.unlocked_wskin_count = unl_ws_cnt;
		st->seasons.unlocked_askin_count = unl_as_cnt;
		if (rsig[0]) snprintf(st->seasons.receipt_sig, sizeof(st->seasons.receipt_sig), "%s", rsig);
		st->seasons.status_ok = 1;
		if (is_unlock_resp && unlocked_np >= 84)
		{
			st->cosmetics.nameplate = unlocked_np;
			st->cosmetics.dirty_local = 1;
			equipped_any = 1;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Unlocked & Equipped: %s! (%d cR left)",
				unl_name[0] ? unl_name : "Nameplate", st->seasons.credits_balance);
		}
		else if (is_unlock_resp && unlocked_em >= 164 && unlocked_em <= 195)
		{
			st->cosmetics.fg = unlocked_em;
			st->cosmetics.dirty_local = 1;
			equipped_any = 1;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Unlocked & Equipped: %s! (%d cR left)",
				unl_name[0] ? unl_name : "Emblem", st->seasons.credits_balance);
		}
		else if (is_unlock_resp && unlocked_vs >= 0 && unlocked_vs <= 15)
		{
			st->cosmetics.visor_style = unlocked_vs;
			st->cosmetics.dirty_local = 1;
			equipped_any = 1;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Unlocked & Equipped: %s! (%d cR left)",
				unl_name[0] ? unl_name : "Visor Style", st->seasons.credits_balance);
		}
		else if (is_unlock_resp && unlocked_fx >= 0 && unlocked_fx <= 15)
		{
			st->cosmetics.armor_fx = unlocked_fx;
			st->cosmetics.dirty_local = 1;
			equipped_any = 1;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Unlocked & Equipped: %s! (%d cR left)",
				unl_name[0] ? unl_name : "Armor FX", st->seasons.credits_balance);
		}
		else if (is_unlock_resp && unlocked_ws >= 0 && unlocked_ws <= 15)
		{
			st->cosmetics.weapon_skin = unlocked_ws;
			st->cosmetics.dirty_local = 1;
			equipped_any = 1;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Unlocked & Equipped: %s! (%d cR left)",
				unl_name[0] ? unl_name : "Weapon Skin", st->seasons.credits_balance);
		}
		else if (is_unlock_resp && unlocked_as >= 0 && unlocked_as <= 15)
		{
			st->cosmetics.armor_skin = unlocked_as;
			st->cosmetics.dirty_local = 1;
			equipped_any = 1;
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Unlocked & Equipped: %s! (%d cR left)",
				unl_name[0] ? unl_name : "Armor Skin", st->seasons.credits_balance);
		}
		else if (newly_granted > 0)
		{
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Credited +%d cR from stats/challenges! Balance: %d cR", newly_granted, st->seasons.credits_balance);
		}
		else
		{
			snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg),
				"Balance: %d cR  |  %d Seasonal Items Unlocked", st->seasons.credits_balance, tot_unl);
		}
		fs_faberlive_seasons_save_cache(st->suite_root, &st->seasons);
		if (equipped_any)
			fs_faberlive_cosmetics_save(st);
	}
	else if (err[0])
	{
		st->seasons.status_ok = 0;
		snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg), "%s", err);
	}
#ifdef _WIN32
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	free(toks);
}

#ifdef _WIN32
struct cloud_remote_meta
{
	int has_cloud;
	int revision;
	long updated_at;
	int file_count;
	int chunk_count;
	size_t comp_size;
	char sha256[65];
};

static int push_scope_archive_to_cloud(
	const char *api_base_url,
	const char *bearer_hdrs,
	const char *profile_name,
	const char *device_id,
	int scope_idx,
	const struct fs_cloud_archive *arch,
	struct fs_cloud_scope_state *out_state)
{
	const char *sname = fs_cloud_scope_name(scope_idx);
	int chunk_count, ci;
	size_t b64_cap = fs_cloud_base64_encoded_size(FS_CLOUD_CHUNK_RAW_MAX);
	size_t post_cap = b64_cap + 1024U;
	char *b64 = (char *)malloc(b64_cap);
	char *post_body = (char *)malloc(post_cap);
	char *resp = (char *)malloc(8192U);
	char pname_esc[96];
	int final_rev = 0;
	long final_ts = 0;
	int ok = 1;

	if (!arch || arch->comp_size == 0 || arch->file_count <= 0)
	{
		free(b64); free(post_body); free(resp);
		return 1;
	}
	if (!b64 || !post_body || !resp)
	{
		free(b64); free(post_body); free(resp);
		return 0;
	}

	json_escape(profile_name, pname_esc, sizeof(pname_esc));
	chunk_count = (int)((arch->comp_size + FS_CLOUD_CHUNK_RAW_MAX - 1U) / FS_CLOUD_CHUNK_RAW_MAX);
	if (chunk_count < 1) chunk_count = 1;

	for (ci = 0; ci < chunk_count; ci++)
	{
		size_t off = (size_t)ci * FS_CLOUD_CHUNK_RAW_MAX;
		size_t clen = arch->comp_size - off;
		if (clen > FS_CLOUD_CHUNK_RAW_MAX) clen = FS_CLOUD_CHUNK_RAW_MAX;
		if (!fs_cloud_base64_encode(arch->comp_data + off, clen, b64, b64_cap))
		{
			ok = 0;
			break;
		}
		snprintf(post_body, post_cap,
			"{\"action\":\"push_chunk\",\"scope\":\"%s\",\"chunk_index\":%d,\"chunk_count\":%d,"
			"\"sha256\":\"%s\",\"raw_size\":%lu,\"comp_size\":%lu,\"file_count\":%d,"
			"\"profile_name\":\"%s\",\"device_id\":\"%s\",\"data_b64\":\"%s\"}",
			sname, ci, chunk_count, arch->sha256_hex,
			(unsigned long)arch->raw_size, (unsigned long)arch->comp_size, arch->file_count,
			pname_esc, device_id ? device_id : "", b64);
		if (!faberlive_http_request_timeout(api_base_url, "POST", "/api/saves", bearer_hdrs, post_body, resp, 8192U, 18000))
		{
			ok = 0;
			break;
		}
		{
			jsmn_parser p;
			jsmntok_t toks[128];
			int r, j, pairs, tok_ok = 0;
			jsmn_init(&p);
			r = jsmn_parse(&p, resp, strlen(resp), toks, 128);
			if (r < 1 || toks[0].type != JSMN_OBJECT)
			{
				ok = 0;
				break;
			}
			j = 1;
			for (pairs = 0; pairs < toks[0].size && j < r; pairs++)
			{
				int v = j + 1;
				if (jsmn_eq(resp, &toks[j], "ok")) tok_ok = jsmn_is_true(resp, &toks[v]);
				else if (jsmn_eq(resp, &toks[j], "revision")) final_rev = (int)jsmn_tolong(resp, &toks[v]);
				else if (jsmn_eq(resp, &toks[j], "updated_at")) final_ts = jsmn_tolong(resp, &toks[v]);
				j = jsmn_skip(toks, v);
			}
			if (!tok_ok)
			{
				ok = 0;
				break;
			}
		}
	}

	if (ok && out_state)
	{
		out_state->revision = final_rev > 0 ? final_rev : (out_state->revision + 1);
		out_state->updated_at = final_ts;
		out_state->file_count = arch->file_count;
		snprintf(out_state->sha256_hex, sizeof(out_state->sha256_hex), "%s", arch->sha256_hex);
	}

	free(b64);
	free(post_body);
	free(resp);
	return ok;
}

static int pull_scope_from_cloud(
	const char *api_base_url,
	const char *bearer_hdrs,
	const char *suite_root,
	int scope_idx,
	const struct cloud_remote_meta *rmeta,
	struct fs_cloud_scope_state *out_state)
{
	const char *sname = fs_cloud_scope_name(scope_idx);
	size_t resp_cap = 524288U;
	size_t buf_cap;
	char *resp = NULL;
	unsigned char *comp_buf = NULL;
	size_t comp_total = 0;
	int ci, ok = 1;

	if (!rmeta || !rmeta->has_cloud || rmeta->chunk_count <= 0 || rmeta->chunk_count > (int)FS_CLOUD_MAX_CHUNKS)
		return 0;
	buf_cap = rmeta->comp_size > 0 ? (rmeta->comp_size + 4096U) : FS_CLOUD_MAX_COMP_BYTES;
	if (buf_cap > FS_CLOUD_MAX_COMP_BYTES + 4096U)
		return 0;

	resp = (char *)malloc(resp_cap);
	comp_buf = (unsigned char *)malloc(buf_cap);
	if (!resp || !comp_buf)
	{
		free(resp); free(comp_buf);
		return 0;
	}

	for (ci = 0; ci < rmeta->chunk_count; ci++)
	{
		char q[192];
		jsmn_parser p;
		jsmntok_t *toks;
		int r, j, pairs, tok_ok = 0, b64_tok = -1;
		snprintf(q, sizeof(q), "/api/saves?action=pull&scope=%s&chunk=%d", sname, ci);
		if (!faberlive_http_request_timeout(api_base_url, "GET", q, bearer_hdrs, NULL, resp, resp_cap, 18000))
		{
			ok = 0;
			break;
		}
		toks = (jsmntok_t *)calloc(256, sizeof(jsmntok_t));
		if (!toks) { ok = 0; break; }
		jsmn_init(&p);
		r = jsmn_parse(&p, resp, strlen(resp), toks, 256);
		if (r < 1 || toks[0].type != JSMN_OBJECT)
		{
			free(toks);
			ok = 0;
			break;
		}
		j = 1;
		for (pairs = 0; pairs < toks[0].size && j < r; pairs++)
		{
			int v = j + 1;
			if (jsmn_eq(resp, &toks[j], "ok")) tok_ok = jsmn_is_true(resp, &toks[v]);
			else if (jsmn_eq(resp, &toks[j], "data_b64") && toks[v].type == JSMN_STRING) b64_tok = v;
			j = jsmn_skip(toks, v);
		}
		if (!tok_ok || b64_tok < 0)
		{
			free(toks);
			ok = 0;
			break;
		}
		{
			const char *b64_ptr = resp + toks[b64_tok].start;
			size_t b64_len = (size_t)(toks[b64_tok].end - toks[b64_tok].start);
			size_t decoded_len = 0;
			if (!fs_cloud_base64_decode(b64_ptr, b64_len, comp_buf + comp_total, buf_cap - comp_total, &decoded_len))
			{
				free(toks);
				ok = 0;
				break;
			}
			comp_total += decoded_len;
		}
		free(toks);
	}

	if (ok)
		ok = fs_cloud_unpack_scope(suite_root, scope_idx, comp_buf, comp_total, rmeta->sha256, 1);

	if (ok && out_state)
	{
		out_state->revision = rmeta->revision;
		out_state->updated_at = rmeta->updated_at;
		out_state->file_count = rmeta->file_count;
		snprintf(out_state->sha256_hex, sizeof(out_state->sha256_hex), "%s", rmeta->sha256);
	}

	free(comp_buf);
	free(resp);
	return ok;
}

static void reload_suite_files_into_state(struct fs_faberlive_state *st)
{
	char pref_path[600], line[160], file_tag[40] = "";
	FILE *fp;
	struct fs_faberce_cosmetics cos_reloaded;

	fs_faberlive_cosmetics_load(st->suite_root, &cos_reloaded);
	snprintf(pref_path, sizeof(pref_path), "%s\\Suite\\FaberLive_data\\profile_local.txt", st->suite_root);
	fp = fopen(pref_path, "r");
	if (fp)
	{
		while (fgets(line, sizeof(line), fp))
		{
			size_t ln = strlen(line);
			while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
			if (strncmp(line, "gamertag=", 9) == 0 && line[9])
				snprintf(file_tag, sizeof(file_tag), "%s", line + 9);
		}
		fclose(fp);
	}

	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	if (cos_reloaded.has_file && !st->cosmetics.dirty_local)
		st->cosmetics = cos_reloaded;
	if (st->account_signed_in && st->account_profile_name[0])
		snprintf(st->gamertag, sizeof(st->gamertag), "%s", st->account_profile_name);
	else if (file_tag[0])
		snprintf(st->gamertag, sizeof(st->gamertag), "%s", file_tag);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	if (st->account_signed_in && st->account_profile_name[0])
		save_local_profile_prefs(st);
}

static void run_cloud_sync_work(struct fs_faberlive_state *st, int full_sync, unsigned long push_mask)
{
	char api_url[256], suite_root[600], hdrs[256], uid[32], pid[24], pname[40], owner_id[48];
	int signed_in = 0;
	struct fs_cloud_sync_manifest manifest;
	struct cloud_remote_meta remote[FS_CLOUD_SCOPE_COUNT];
	int si, pulled = 0, pushed = 0, up_to_date = 0, errs = 0;

	EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	signed_in = (st->account_signed_in && st->session_token[0] && st->account_user_id[0]);
	snprintf(api_url, sizeof(api_url), "%s", st->api_base_url);
	snprintf(suite_root, sizeof(suite_root), "%s", st->suite_root);
	snprintf(uid, sizeof(uid), "%s", st->account_user_id);
	snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
	snprintf(pname, sizeof(pname), "%s", st->gamertag[0] ? st->gamertag : st->account_profile_name);
	if (signed_in)
	{
		st->cloud_sync_busy = 1;
		build_bearer_headers(st, hdrs, sizeof(hdrs));
	}
	LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

	if (!signed_in)
	{
		EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		st->cloud_sync_busy = 0;
		st->cloud_sync_ok = 1;
		snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
			"Sign in to HaloStats.cc to sync saves across PCs.");
		LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		return;
	}

	snprintf(owner_id, sizeof(owner_id), "acc:%s", uid);
	fs_cloud_manifest_load(suite_root, &manifest);
	if (manifest.owner_id[0] && strcmp(manifest.owner_id, owner_id) != 0)
	{
		fs_cloud_stash_owner_saves(suite_root, manifest.owner_id);
		memset(&manifest, 0, sizeof(manifest));
		fs_cloud_restore_owner_stash(suite_root, owner_id);
		full_sync = 1;
	}
	snprintf(manifest.owner_id, sizeof(manifest.owner_id), "%s", owner_id);
	memset(remote, 0, sizeof(remote));

	if (full_sync)
	{
		char *mresp = (char *)malloc(65536U);
		int manifest_ok = 0;
		if (mresp && faberlive_http_request_timeout(api_url, "GET", "/api/saves?action=manifest", hdrs, NULL, mresp, 65536U, 15000))
		{
			jsmn_parser p;
			jsmntok_t *toks = (jsmntok_t *)calloc(1024, sizeof(jsmntok_t));
			if (toks)
			{
				int r, i, pairs;
				jsmn_init(&p);
				r = jsmn_parse(&p, mresp, strlen(mresp), toks, 1024);
				if (r > 0 && toks[0].type == JSMN_OBJECT)
				{
					i = 1;
					for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
					{
						int v = i + 1;
						if (jsmn_eq(mresp, &toks[i], "ok"))
							manifest_ok = jsmn_is_true(mresp, &toks[v]);
						else if (jsmn_eq(mresp, &toks[i], "scopes") && toks[v].type == JSMN_ARRAY)
						{
							int cur = v + 1, k;
							for (k = 0; k < toks[v].size; k++)
							{
								int obj = cur;
								cur = jsmn_skip(toks, obj);
								if (toks[obj].type == JSMN_OBJECT)
								{
									int f = obj + 1, fp, sidx = -1;
									struct cloud_remote_meta tmp;
									memset(&tmp, 0, sizeof(tmp));
									for (fp = 0; fp < toks[obj].size; fp++)
									{
										int fv = f + 1;
										if (jsmn_eq(mresp, &toks[f], "scope"))
										{
											char sn[32];
											jsmn_copy_str(mresp, &toks[fv], sn, sizeof(sn));
											sidx = fs_cloud_scope_from_name(sn);
										}
										else if (jsmn_eq(mresp, &toks[f], "revision")) tmp.revision = (int)jsmn_tolong(mresp, &toks[fv]);
										else if (jsmn_eq(mresp, &toks[f], "updated_at")) tmp.updated_at = jsmn_tolong(mresp, &toks[fv]);
										else if (jsmn_eq(mresp, &toks[f], "file_count")) tmp.file_count = (int)jsmn_tolong(mresp, &toks[fv]);
										else if (jsmn_eq(mresp, &toks[f], "chunk_count")) tmp.chunk_count = (int)jsmn_tolong(mresp, &toks[fv]);
										else if (jsmn_eq(mresp, &toks[f], "comp_size")) tmp.comp_size = (size_t)jsmn_tolong(mresp, &toks[fv]);
										else if (jsmn_eq(mresp, &toks[f], "sha256")) jsmn_copy_str(mresp, &toks[fv], tmp.sha256, sizeof(tmp.sha256));
										f = jsmn_skip(toks, fv);
									}
									if (sidx >= 0 && sidx < FS_CLOUD_SCOPE_COUNT)
									{
										tmp.has_cloud = 1;
										remote[sidx] = tmp;
									}
								}
							}
						}
						i = jsmn_skip(toks, v);
					}
				}
				free(toks);
			}
		}
		free(mresp);

		if (!manifest_ok)
		{
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			st->cloud_sync_busy = 0;
			st->cloud_sync_ok = 0;
			snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
				"Cloud sync offline — local saves kept safe.");
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			return;
		}
	}

	for (si = 0; si < FS_CLOUD_SCOPE_COUNT; si++)
	{
		struct fs_cloud_archive arch;
		int want_push_only = (!full_sync && (push_mask & (1UL << si)));
		if (!full_sync && !want_push_only)
			continue;

		if (!fs_cloud_pack_scope(suite_root, si, &arch))
		{
			errs++;
			continue;
		}

		if (want_push_only)
		{
			if (arch.file_count > 0 && strcmp(arch.sha256_hex, manifest.scopes[si].sha256_hex) != 0)
			{
				if (push_scope_archive_to_cloud(api_url, hdrs, pname, pid, si, &arch, &manifest.scopes[si]))
					pushed++;
				else
					errs++;
			}
		}
		else
		{
			const struct cloud_remote_meta *rm = &remote[si];
			if (rm->has_cloud && arch.file_count > 0 && strcmp(arch.sha256_hex, rm->sha256) == 0)
			{
				manifest.scopes[si].revision = rm->revision;
				manifest.scopes[si].updated_at = rm->updated_at;
				manifest.scopes[si].file_count = rm->file_count;
				snprintf(manifest.scopes[si].sha256_hex, sizeof(manifest.scopes[si].sha256_hex), "%s", rm->sha256);
				up_to_date++;
			}
			else if (rm->has_cloud && (arch.file_count == 0 ||
				(rm->revision > manifest.scopes[si].revision &&
				 (!manifest.scopes[si].sha256_hex[0] || strcmp(arch.sha256_hex, manifest.scopes[si].sha256_hex) == 0))))
			{
				if (pull_scope_from_cloud(api_url, hdrs, suite_root, si, rm, &manifest.scopes[si]))
				{
					pulled++;
					if (si == FS_CLOUD_SCOPE_SUITE)
						reload_suite_files_into_state(st);
				}
				else
					errs++;
			}
			else if (arch.file_count > 0)
			{
				if (push_scope_archive_to_cloud(api_url, hdrs, pname, pid, si, &arch, &manifest.scopes[si]))
					pushed++;
				else
					errs++;
			}
		}
		fs_cloud_archive_free(&arch);
	}

	fs_cloud_manifest_save(suite_root, &manifest);

	{
		int total_active = 0;
		for (si = 0; si < FS_CLOUD_SCOPE_COUNT; si++)
		{
			if (manifest.scopes[si].revision > 0 || manifest.scopes[si].file_count > 0)
				total_active++;
		}
		EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		st->cloud_sync_busy = 0;
		st->cloud_sync_ok = (errs == 0);
		st->cloud_synced_scopes = total_active;
		st->cloud_last_sync_ts = (long)time(NULL);
		if (errs > 0)
			snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
				"Cloud sync partial (%d ok, %d error%s).", pulled + pushed + up_to_date, errs, errs == 1 ? "" : "s");
		else
			snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
				"Cloud Saves Synced (%d scope%s) | Pulled %d, Pushed %d",
				total_active, total_active == 1 ? "" : "s", pulled, pushed);
		LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	}
}
#endif

static void format_game_armor_post_body(
	const char *pid,
	const char *gid,
	int gidx,
	const struct fs_hub_game_armor *a,
	char *out,
	size_t cap);
static void apply_game_hubs_json(struct fs_faberlive_state *st, const char *json);

static DWORD WINAPI worker_proc(LPVOID param)
{
	struct fs_faberlive_state *st = (struct fs_faberlive_state *)param;
	char *resp = (char *)malloc(131072);
	while (!InterlockedCompareExchange(&st->stop_flag, 0, 0))
	{
		WaitForSingleObject((HANDLE)st->worker_event, 2000);
		if (InterlockedCompareExchange(&st->stop_flag, 0, 0))
			break;

		if (InterlockedExchange(&st->req_auth_verify, 0))
		{
			char hdrs[256];
			int has_tok = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			has_tok = (st->account_signed_in && st->session_token[0]);
			if (has_tok) build_bearer_headers(st, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (has_tok && resp)
			{
				if (faberlive_http_request(st->api_base_url, "GET", "/api/stats?action=me", hdrs, NULL, resp, 65536))
					apply_auth_response_json(st, resp, 1, 0);
			}
		}

		if (InterlockedExchange(&st->req_auth_login, 0))
		{
			char u[40], pw[64], ue[96], pe[128], body[320];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(u, sizeof(u), "%s", st->pending_auth_user);
			snprintf(pw, sizeof(pw), "%s", st->pending_auth_pass);
			memset(st->pending_auth_pass, 0, sizeof(st->pending_auth_pass));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (u[0] && pw[0] && resp)
			{
				json_escape(u, ue, sizeof(ue));
				json_escape(pw, pe, sizeof(pe));
				memset(pw, 0, sizeof(pw));
				snprintf(body, sizeof(body), "{\"action\":\"login\",\"username\":\"%s\",\"password\":\"%s\"}", ue, pe);
				memset(pe, 0, sizeof(pe));
				if (faberlive_http_request(st->api_base_url, "POST", "/api/stats",
					"Content-Type: application/json; charset=utf-8\r\n", body, resp, 65536))
					apply_auth_response_json(st, resp, 0, 0);
				else
					apply_auth_response_json(st, "", 0, 0);
				memset(body, 0, sizeof(body));
			}
		}

		if (InterlockedExchange(&st->req_auth_register, 0))
		{
			char u[40], pw[64], pr[40], ue[96], pe[128], pre[96], body[420];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(u, sizeof(u), "%s", st->pending_auth_user);
			snprintf(pw, sizeof(pw), "%s", st->pending_auth_pass);
			snprintf(pr, sizeof(pr), "%s", st->pending_auth_prof[0] ? st->pending_auth_prof : u);
			memset(st->pending_auth_pass, 0, sizeof(st->pending_auth_pass));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (u[0] && pw[0] && resp)
			{
				json_escape(u, ue, sizeof(ue));
				json_escape(pw, pe, sizeof(pe));
				json_escape(pr, pre, sizeof(pre));
				memset(pw, 0, sizeof(pw));
				snprintf(body, sizeof(body),
					"{\"action\":\"register\",\"username\":\"%s\",\"profile_name\":\"%s\",\"password\":\"%s\"}",
					ue, pre, pe);
				memset(pe, 0, sizeof(pe));
				if (faberlive_http_request(st->api_base_url, "POST", "/api/stats",
					"Content-Type: application/json; charset=utf-8\r\n", body, resp, 65536))
					apply_auth_response_json(st, resp, 0, 0);
				else
					apply_auth_response_json(st, "", 0, 0);
				memset(body, 0, sizeof(body));
			}
		}

		if (InterlockedExchange(&st->req_auth_link_pc, 0))
		{
			char code_str[8], pid[24], pub[80], gt[64], body[768], hdrs[1024];
			int signed_in = 0, code_num = 100000;
			unsigned char rnd_b[4];
#ifdef _WIN32
			if (BCryptGenRandom(NULL, rnd_b, sizeof(rnd_b), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0)
			{
				unsigned int v = ((unsigned int)rnd_b[0] << 24) | ((unsigned int)rnd_b[1] << 16) |
					((unsigned int)rnd_b[2] << 8) | (unsigned int)rnd_b[3];
				code_num = (int)(100000U + (v % 900000U));
			}
			else
#endif
				code_num = 100000 + (rand() % 900000);
			snprintf(code_str, sizeof(code_str), "%06d", code_num);

			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(st->active_link_code, sizeof(st->active_link_code), "%s", code_str);
			snprintf(pid, sizeof(pid), "%s", st->player_id);
			snprintf(pub, sizeof(pub), "%s", st->ed25519_pubkey);
			json_escape(st->gamertag, gt, sizeof(gt));
			signed_in = (st->account_signed_in && st->session_token[0]);
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			snprintf(body, sizeof(body),
				"{\"game_id\":\"faberce\",\"player_id\":\"%s\",\"device_id\":\"%s\","
				"\"gamertag\":\"%s\",\"ed25519_pubkey\":\"%s\",\"link_code\":\"%s\"}",
				pid, pid, gt, pub, code_str);
			build_signed_api_headers(st, "/api/stats", body, hdrs, sizeof(hdrs));
			faberlive_http_request(st->api_base_url, "POST", "/api/stats", hdrs, body, resp, resp ? 4096 : 0);

			if (signed_in && resp)
			{
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_bearer_headers(st, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				snprintf(body, sizeof(body),
					"{\"action\":\"link_device\",\"code\":\"%s\",\"device_label\":\"FaberOnline PC\"}", code_str);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/stats", hdrs, body, resp, 65536))
					apply_auth_response_json(st, resp, 0, 1);
			}
		}

		if (InterlockedExchange(&st->req_auth_gen_code, 0))
		{
			char pid[24], gt[64], body[320], hdrs[1024], code_out[16] = "", err_out[128] = "";
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(pid, sizeof(pid), "%s", st->player_id);
			json_escape(st->gamertag, gt, sizeof(gt));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(body, sizeof(body),
				"{\"action\":\"generate_device_code\",\"device_id\":\"%s\",\"gamertag\":\"%s\"}",
				pid, gt[0] ? gt : "Spartan");
			build_signed_api_headers(st, "/api/stats", body, hdrs, sizeof(hdrs));
			if (resp && faberlive_http_request(st->api_base_url, "POST", "/api/stats", hdrs, body, resp, 8192))
			{
				jsmn_parser jp; jsmntok_t jtok[128];
				int jr, ji, jpairs, jok = 0;
				jsmn_init(&jp);
				jr = jsmn_parse(&jp, resp, strlen(resp), jtok, 128);
				if (jr >= 1 && jtok[0].type == JSMN_OBJECT)
				{
					ji = 1;
					for (jpairs = 0; jpairs < jtok[0].size && ji < jr; jpairs++)
					{
						int jv = ji + 1;
						if (jsmn_eq(resp, &jtok[ji], "ok")) jok = jsmn_is_true(resp, &jtok[jv]);
						else if (jsmn_eq(resp, &jtok[ji], "code")) jsmn_copy_str(resp, &jtok[jv], code_out, sizeof(code_out));
						else if (jsmn_eq(resp, &jtok[ji], "error")) jsmn_copy_str(resp, &jtok[jv], err_out, sizeof(err_out));
						ji = jsmn_skip(jtok, jv);
					}
				}
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				st->auth_busy = 0;
				if (jok && code_out[0])
				{
					snprintf(st->generated_device_code, sizeof(st->generated_device_code), "%s", code_out);
					snprintf(st->active_link_code, sizeof(st->active_link_code), "%s", code_out);
					st->auth_feedback_ok = 1;
					snprintf(st->auth_feedback, sizeof(st->auth_feedback),
						"Device Code Ready: %s (valid 10 min for login, reset, or linking).", code_out);
				}
				else
				{
					st->auth_feedback_ok = 0;
					snprintf(st->auth_feedback, sizeof(st->auth_feedback), "%s",
						err_out[0] ? err_out : "Could not generate 6-digit device code.");
				}
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			}
			else
			{
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				st->auth_busy = 0;
				st->auth_feedback_ok = 0;
				snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Unable to reach halostats.cc.");
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			}
		}

		if (InterlockedExchange(&st->req_auth_reset_pw, 0))
		{
			char u[40], c[12], pw[64], ue[96], ce[24], pe[128], body[384];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(u, sizeof(u), "%s", st->pending_auth_user);
			snprintf(c, sizeof(c), "%s", st->pending_reset_code);
			snprintf(pw, sizeof(pw), "%s", st->pending_auth_pass);
			memset(st->pending_auth_pass, 0, sizeof(st->pending_auth_pass));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (u[0] && c[0] && pw[0] && resp)
			{
				json_escape(u, ue, sizeof(ue));
				json_escape(c, ce, sizeof(ce));
				json_escape(pw, pe, sizeof(pe));
				memset(pw, 0, sizeof(pw));
				snprintf(body, sizeof(body),
					"{\"action\":\"reset_password_by_code\",\"username\":\"%s\",\"code\":\"%s\",\"new_password\":\"%s\"}",
					ue, ce, pe);
				memset(pe, 0, sizeof(pe));
				if (faberlive_http_request(st->api_base_url, "POST", "/api/stats",
					"Content-Type: application/json; charset=utf-8\r\n", body, resp, 65536))
					apply_auth_response_json(st, resp, 0, 0);
				else
					apply_auth_response_json(st, "", 0, 0);
				memset(body, 0, sizeof(body));
			}
		}

		if (InterlockedExchange(&st->req_auth_code_login, 0))
		{
			char c[12], ce[24], body[256];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(c, sizeof(c), "%s", st->pending_reset_code);
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (c[0] && resp)
			{
				json_escape(c, ce, sizeof(ce));
				snprintf(body, sizeof(body),
					"{\"action\":\"login_by_code\",\"code\":\"%s\",\"device_label\":\"FaberOnline PC\"}", ce);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/stats",
					"Content-Type: application/json; charset=utf-8\r\n", body, resp, 65536))
					apply_auth_response_json(st, resp, 0, 0);
				else
					apply_auth_response_json(st, "", 0, 0);
			}
		}

		if (InterlockedExchange(&st->req_heartbeat, 0))
		{
			char ag[32], gd[64], gt[64], ct[16], ig[144], pid[24], act[128], body[1536], hdrs[1024];
			int is_ext, pmode;
			const char *pstr;
			struct fs_faberce_cosmetics cos_snap;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			json_escape(st->active_game[0] ? st->active_game : "faberonline", ag, sizeof(ag));
			json_escape(st->game_detail[0] ? st->game_detail : "In FaberOnline Hub", gd, sizeof(gd));
			json_escape(st->installed_games_csv, ig, sizeof(ig));
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s",
				(st->account_signed_in && st->this_pc_linked && st->account_primary_device_id[0])
					? st->account_primary_device_id : st->player_id);
			is_ext = st->is_external;
			pmode = st->presence_mode;
			cos_snap = st->cosmetics;
			json_escape(cos_snap.clan_tag, ct, sizeof(ct));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			pstr = (pmode == FS_PRES_AWAY) ? "away" : (pmode == FS_PRES_OFFLINE ? "offline" : "online");
			if (is_ext)
				snprintf(act, sizeof(act), "Playing %s (External - No Stat Scoring)", gd);
			else
				snprintf(act, sizeof(act), "%s", gd);

			snprintf(body, sizeof(body),
				"{\"action\":\"heartbeat\",\"player_id\":\"%s\",\"gamertag\":\"%s\","
				"\"friend_code\":\"%s\",\"activity\":\"%s\",\"active_game\":\"%s\","
				"\"game_detail\":\"%s\",\"installed_games\":\"%s\",\"status\":\"%s\",\"country_idx\":%d,\"clan_tag\":\"%s\",\"cosmetics_rev\":%lld,"
				"\"emblem\":{\"fg\":%d,\"bg\":%d,\"toggle\":%d,\"c1\":%d,\"c2\":%d,\"c3\":%d,\"nameplate\":%d},"
				"\"armor_loadout\":{\"species\":%d,\"elite_preset\":%d,\"spartan_preset\":%d,"
				"\"primary_color\":%d,\"secondary_color\":%d,\"visor_color\":%d,\"visor_style\":%d,"
				"\"armor_fx\":%d,\"weapon_skin\":%d,\"armor_skin\":%d,"
				"\"regions\":[%d,%d,%d,%d,%d,%d,%d,%d]}}",
				pid, gt, st->friend_code, act, ag, gd, ig, pstr, cos_snap.country_idx, ct, cos_snap.cosmetics_rev,
				cos_snap.fg, cos_snap.bg, cos_snap.secondary_layer,
				cos_snap.primary_color, cos_snap.secondary_color, cos_snap.background_color, cos_snap.nameplate,
				cos_snap.armor_species, cos_snap.elite_preset, cos_snap.spartan_preset,
				cos_snap.armor_primary, cos_snap.armor_secondary, cos_snap.armor_visor,
				pin_int(cos_snap.visor_style, 0, 15), pin_int(cos_snap.armor_fx, 0, 15),
				pin_int(cos_snap.weapon_skin, 0, 15), pin_int(cos_snap.armor_skin, 0, 15),
				cos_snap.armor_regions[0], cos_snap.armor_regions[1], cos_snap.armor_regions[2], cos_snap.armor_regions[3],
				cos_snap.armor_regions[4], cos_snap.armor_regions[5], cos_snap.armor_regions[6], cos_snap.armor_regions[7]);
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			build_social_auth_headers(st, body, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (resp && faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, 16384))
			{
				jsmn_parser hp;
				jsmntok_t *htoks = (jsmntok_t *)calloc(512, sizeof(jsmntok_t));
				if (htoks)
				{
					int hr, hi, hpairs, is_newer = 0;
					long long srv_rev = 0;
					int has_emb = 0, has_arm = 0, has_ctry = 0, has_clan = 0, rem_ctry = 0, wrote_cos = 0;
					struct fs_faberce_cosmetics rem_emb, rem_arm, cos_write;
					char rem_clan[8] = "";
					fs_faberlive_cosmetics_set_defaults(&rem_emb);
					fs_faberlive_cosmetics_set_defaults(&rem_arm);
					jsmn_init(&hp);
					hr = jsmn_parse(&hp, resp, strlen(resp), htoks, 512);
					if (hr > 0 && htoks[0].type == JSMN_OBJECT)
					{
						hi = 1;
						for (hpairs = 0; hpairs < htoks[0].size && hi < hr; hpairs++)
						{
							int hv = hi + 1;
							if (jsmn_eq(resp, &htoks[hi], "cosmetics_newer")) is_newer = (int)jsmn_tolong(resp, &htoks[hv]);
							else if (jsmn_eq(resp, &htoks[hi], "cosmetics_rev")) srv_rev = jsmn_toll(resp, &htoks[hv]);
							else if (jsmn_eq(resp, &htoks[hi], "self_cosmetics") && htoks[hv].type == JSMN_OBJECT)
							{
								int sf = hv + 1, sfp;
								for (sfp = 0; sfp < htoks[hv].size; sfp++)
								{
									int sv = sf + 1;
									if (jsmn_eq(resp, &htoks[sf], "emblem") && htoks[sv].type == JSMN_OBJECT)
									{
										parse_emblem_json_obj(resp, htoks, sv, &rem_emb);
										has_emb = 1;
									}
									else if (jsmn_eq(resp, &htoks[sf], "armor_loadout") && htoks[sv].type == JSMN_OBJECT)
									{
										parse_armor_json_obj(resp, htoks, sv, &rem_arm);
										has_arm = 1;
									}
									else if (jsmn_eq(resp, &htoks[sf], "country_idx"))
									{
										rem_ctry = (int)jsmn_tolong(resp, &htoks[sv]);
										has_ctry = 1;
									}
									else if (jsmn_eq(resp, &htoks[sf], "clan_tag"))
									{
										jsmn_copy_str(resp, &htoks[sv], rem_clan, sizeof(rem_clan));
										has_clan = 1;
									}
									sf = jsmn_skip(htoks, sv);
								}
							}
							hi = jsmn_skip(htoks, hv);
						}
					}
					if (is_newer && srv_rev > 0)
					{
						EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
						wrote_cos = apply_remote_cosmetics_locked(st, srv_rev, has_emb, &rem_emb, has_arm, &rem_arm, has_ctry, rem_ctry, has_clan, rem_clan, &cos_write);
						LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
						if (wrote_cos) save_remote_cosmetics_files(st, &cos_write);
					}
					free(htoks);
				}
			}
		}

		if (InterlockedExchange(&st->req_send_chat, 0))
		{
			char rslug[32], gt[64], pid[24], msg_raw[200], msg_esc[384], body[768], hdrs[1024];
			int ch;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(rslug, sizeof(rslug), "%s", st->pending_chat_room[0] ? st->pending_chat_room : "global");
			snprintf(msg_raw, sizeof(msg_raw), "%s", st->pending_chat_text);
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s",
				(st->account_signed_in && st->this_pc_linked && st->account_primary_device_id[0])
					? st->account_primary_device_id : st->player_id);
			st->pending_chat_text[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			if (msg_raw[0])
			{
				json_escape(msg_raw, msg_esc, sizeof(msg_esc));
				ch = (strcmp(rslug, "global") == 0) ? 0 : 5;
				snprintf(body, sizeof(body),
					"{\"action\":\"chat_send\",\"player_id\":\"%s\",\"gamertag\":\"%s\","
					"\"channel\":%d,\"room\":\"%s\",\"body\":\"%s\"}",
					pid, gt, ch, rslug, msg_esc);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_social_auth_headers(st, body, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_friend_add, 0))
		{
			char tgt[64], tgt_esc[128], gt[64], pid[24], body[384], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(tgt, sizeof(tgt), "%s", st->pending_friend_target);
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s",
				(st->account_signed_in && st->this_pc_linked && st->account_primary_device_id[0])
					? st->account_primary_device_id : st->player_id);
			st->pending_friend_target[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			if (tgt[0])
			{
				json_escape(tgt, tgt_esc, sizeof(tgt_esc));
				snprintf(body, sizeof(body),
					"{\"action\":\"friend_request\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"target\":\"%s\"}",
					pid, gt, tgt_esc);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_social_auth_headers(st, body, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_friend_resp, 0))
		{
			char fid[32], gt[64], pid[24], body[320], hdrs[1024];
			int acc;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(fid, sizeof(fid), "%s", st->pending_resp_from);
			acc = st->pending_resp_accept;
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s",
				(st->account_signed_in && st->this_pc_linked && st->account_primary_device_id[0])
					? st->account_primary_device_id : st->player_id);
			st->pending_resp_from[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			if (fid[0])
			{
				snprintf(body, sizeof(body),
					"{\"action\":\"friend_respond\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"from_id\":\"%s\",\"accept\":%s}",
					pid, gt, fid, acc ? "true" : "false");
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_social_auth_headers(st, body, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_poll, 0))
		{
			char q[256], room_slug[32], pid[24], hdrs[1024];
			int rm;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			rm = st->selected_room;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			if (st->account_signed_in && st->session_token[0])
				build_bearer_headers(st, hdrs, sizeof(hdrs));
			else
				build_signed_api_headers_ex(st, "GET", "/api/social", "", hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(room_slug, sizeof(room_slug), "%s", fs_faberlive_room_get(rm)->slug);
			snprintf(q, sizeof(q), "/api/social?action=poll&player_id=%s&room=%s&since=0", pid, room_slug);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, hdrs, NULL, resp, 131072))
				apply_poll_json(st, resp);
		}

		if (InterlockedExchange(&st->req_invite_ack, 0))
		{
			long inv_id = 0;
			char pid[24], body[192], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			inv_id = st->pending_ack_invite_id;
			st->pending_ack_invite_id = 0;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (inv_id > 0)
			{
				snprintf(body, sizeof(body),
					"{\"action\":\"invite_ack\",\"player_id\":\"%s\",\"invite_id\":%ld}",
					pid, inv_id);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_social_auth_headers(st, body, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0);
			}
		}

		if (InterlockedExchange(&st->req_messages_poll, 0))
		{
			char q[160], pid[24], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			build_messages_auth_headers(st, "GET", "", hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(q, sizeof(q), "/api/messages?action=inbox&player_id=%s", pid);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, hdrs, NULL, resp, 131072))
				apply_messages_json(st, resp);
		}

		if (InterlockedExchange(&st->req_dm_send_text, 0))
		{
			char to_id[24], body_raw[280], body_esc[576], gt[64], pid[24], jbody[1024], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(to_id, sizeof(to_id), "%s", st->pending_dm_to_id);
			snprintf(body_raw, sizeof(body_raw), "%s", st->pending_dm_body);
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			st->pending_dm_body[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (to_id[0] && body_raw[0])
			{
				int ok = 0;
				json_escape(body_raw, body_esc, sizeof(body_esc));
				snprintf(jbody, sizeof(jbody),
					"{\"action\":\"send_text\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"to_id\":\"%s\",\"body\":\"%s\"}",
					pid, gt, to_id, body_esc);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (resp && faberlive_http_request(st->api_base_url, "POST", "/api/messages", hdrs, jbody, resp, 4096))
					ok = (strstr(resp, "\"ok\":true") != NULL);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				st->dm_status_ok = ok;
				snprintf(st->dm_status_msg, sizeof(st->dm_status_msg), ok ? "Message sent." : "Failed to send message.");
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (ok) InterlockedExchange(&st->req_messages_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_dm_send_voice, 0))
		{
			char to_id[24], cap_raw[128], cap_esc[260], gt[64], pid[24], hdrs[1024];
			unsigned char *ogg = NULL;
			size_t ogg_len = 0, b64_len = 0;
			int dur_ms = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(to_id, sizeof(to_id), "%s", st->pending_dm_to_id);
			snprintf(cap_raw, sizeof(cap_raw), "%s", st->pending_dm_body);
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			ogg = st->pending_dm_voice_ogg;
			ogg_len = st->pending_dm_voice_len;
			dur_ms = st->pending_dm_voice_ms;
			st->pending_dm_voice_ogg = NULL;
			st->pending_dm_voice_len = 0;
			st->pending_dm_body[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (to_id[0] && ogg && ogg_len > 4)
			{
				char *b64 = fs_b64_encode(ogg, ogg_len, &b64_len);
				int ok = 0;
				free(ogg);
				if (b64 && b64_len > 0 && b64_len <= 90000)
				{
					size_t jcap = b64_len + 1024;
					char *jbody = (char *)malloc(jcap);
					if (jbody)
					{
						json_escape(cap_raw, cap_esc, sizeof(cap_esc));
						snprintf(jbody, jcap,
							"{\"action\":\"send_voice\",\"player_id\":\"%s\",\"gamertag\":\"%s\","
							"\"to_id\":\"%s\",\"body\":\"%s\",\"duration_ms\":%d,\"audio_b64\":\"%s\"}",
							pid, gt, to_id, cap_esc, dur_ms, b64);
						EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
						build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
						LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
						if (resp && faberlive_http_request(st->api_base_url, "POST", "/api/messages", hdrs, jbody, resp, 4096))
							ok = (strstr(resp, "\"ok\":true") != NULL);
						free(jbody);
					}
				}
				free(b64);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				st->dm_status_ok = ok;
				snprintf(st->dm_status_msg, sizeof(st->dm_status_msg),
					ok ? "Voice message sent!" : "Failed to send voice message.");
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (ok) InterlockedExchange(&st->req_messages_poll, 1);
			}
			else
			{
				free(ogg);
			}
		}

		if (InterlockedExchange(&st->req_dm_fetch_audio, 0))
		{
			long mid = 0;
			char q[192], pid[24], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			mid = st->pending_fetch_msg_id;
			st->pending_fetch_msg_id = 0;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			build_messages_auth_headers(st, "GET", "", hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (mid > 0 && resp)
			{
				snprintf(q, sizeof(q), "/api/messages?action=audio&msg_id=%ld&format=json&player_id=%s", mid, pid);
				if (faberlive_http_request(st->api_base_url, "GET", q, hdrs, NULL, resp, 131072))
				{
					unsigned char *ogg = NULL;
					size_t ogg_len = 0;
					int dur_ms = 0;
					if (parse_audio_b64_json(resp, &ogg, &ogg_len, &dur_ms))
					{
						EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
						free(st->pending_audio_ogg);
						st->pending_audio_ogg = ogg;
						st->pending_audio_len = ogg_len;
						st->pending_audio_msg_id = mid;
						st->pending_audio_duration_ms = dur_ms;
						st->pending_audio_ready = 1;
						LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
					}
				}
			}
		}

		if (InterlockedExchange(&st->req_dm_mark_read, 0))
		{
			long mid = 0;
			int all_flag = 0;
			char pid[24], jbody[192], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			mid = st->pending_mark_read_id;
			all_flag = st->pending_mark_read_all;
			st->pending_mark_read_id = 0;
			st->pending_mark_read_all = 0;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (all_flag || mid > 0)
			{
				snprintf(jbody, sizeof(jbody),
					"{\"action\":\"mark_read\",\"player_id\":\"%s\",\"msg_id\":%ld,\"all\":%s}",
					pid, mid, all_flag ? "true" : "false");
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/messages", hdrs, jbody, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_messages_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_dm_delete, 0))
		{
			long mid = 0;
			char pid[24], jbody[192], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			mid = st->pending_delete_msg_id;
			st->pending_delete_msg_id = 0;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (mid > 0)
			{
				snprintf(jbody, sizeof(jbody),
					"{\"action\":\"delete\",\"player_id\":\"%s\",\"msg_id\":%ld}", pid, mid);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/messages", hdrs, jbody, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_messages_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_set_block, 0))
		{
			char tid[24], tname[40], tname_esc[96], pid[24], jbody[384], hdrs[1024];
			int mode = 0, mv = 0, mc = 0, blk = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(tid, sizeof(tid), "%s", st->pending_block_id);
			snprintf(tname, sizeof(tname), "%s", st->pending_block_name);
			mode = st->pending_block_mode;
			mv = st->pending_mute_voice;
			mc = st->pending_mute_chat;
			blk = st->pending_blocked;
			st->pending_block_id[0] = '\0';
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (tid[0])
			{
				json_escape(tname, tname_esc, sizeof(tname_esc));
				if (mode == 3)
					snprintf(jbody, sizeof(jbody),
						"{\"action\":\"safety_set\",\"player_id\":\"%s\",\"target_id\":\"%s\",\"target_name\":\"%s\",\"mute_voice\":%d,\"mute_chat\":%d,\"blocked\":%d}",
						pid, tid, tname_esc, mv ? 1 : 0, mc ? 1 : 0, blk ? 1 : 0);
				else if (mode == 2)
					snprintf(jbody, sizeof(jbody), "{\"action\":\"unblock\",\"player_id\":\"%s\",\"target_id\":\"%s\"}", pid, tid);
				else
					snprintf(jbody, sizeof(jbody),
						"{\"action\":\"%s\",\"player_id\":\"%s\",\"target_id\":\"%s\",\"target_name\":\"%s\",\"muted_only\":%d}",
						mode == 1 ? "mute_set" : "block", pid, tid, tname_esc, mode == 1 ? 1 : 0);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/messages", hdrs, jbody, resp, resp ? 4096 : 0))
				{
					InterlockedExchange(&st->req_messages_poll, 1);
					InterlockedExchange(&st->req_poll, 1);
				}
			}
		}

		if (InterlockedExchange(&st->req_report_submit, 0))
		{
			char tid[24], tname[40], cat[28], surf[20], ctx[64], notes[204], pid[24], gt[40];
			char tname_esc[96], ctx_esc[140], notes_esc[420], gt_esc[96], jbody[1024], hdrs[1024];
			int also_blk = 1;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(tid, sizeof(tid), "%s", st->pending_rep_target_id);
			snprintf(tname, sizeof(tname), "%s", st->pending_rep_target_name);
			snprintf(cat, sizeof(cat), "%s", st->pending_rep_category);
			snprintf(surf, sizeof(surf), "%s", st->pending_rep_surface);
			snprintf(ctx, sizeof(ctx), "%s", st->pending_rep_context);
			snprintf(notes, sizeof(notes), "%s", st->pending_rep_notes);
			also_blk = st->pending_rep_also_block;
			st->pending_rep_target_id[0] = '\0';
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			snprintf(gt, sizeof(gt), "%s", st->gamertag);
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (tid[0])
			{
				json_escape(tname, tname_esc, sizeof(tname_esc));
				json_escape(ctx, ctx_esc, sizeof(ctx_esc));
				json_escape(notes, notes_esc, sizeof(notes_esc));
				json_escape(gt, gt_esc, sizeof(gt_esc));
				snprintf(jbody, sizeof(jbody),
					"{\"action\":\"submit\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"target_id\":\"%s\",\"target_name\":\"%s\",\"category\":\"%s\",\"surface\":\"%s\",\"context_ref\":\"%s\",\"notes\":\"%s\",\"also_block\":%s}",
					pid, gt_esc, tid, tname_esc, cat, surf, ctx_esc, notes_esc, also_blk ? "true" : "false");
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (faberlive_http_request(st->api_base_url, "POST", "/api/reports", hdrs, jbody, resp, resp ? 4096 : 0))
				{
					EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
					snprintf(st->dm_status_msg, sizeof(st->dm_status_msg),
						also_blk ? "Report submitted & player blocked." : "Report submitted for admin review.");
					st->dm_status_ok = 1;
					LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
					if (also_blk)
					{
						InterlockedExchange(&st->req_messages_poll, 1);
						InterlockedExchange(&st->req_poll, 1);
					}
				}
			}
		}

		if (InterlockedExchange(&st->req_set_motto, 0))
		{
			char mt[68], mt_esc[160], gt[64], pid[24], jbody[384], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(mt, sizeof(mt), "%s", st->pending_motto);
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			json_escape(mt, mt_esc, sizeof(mt_esc));
			snprintf(jbody, sizeof(jbody),
				"{\"action\":\"set_motto\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"motto\":\"%s\"}",
				pid, gt, mt_esc);
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			build_social_auth_headers(st, jbody, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, jbody, resp, resp ? 4096 : 0);
		}

		if (InterlockedExchange(&st->req_invite_send, 0))
		{
			char to_id[24], gid[24], mm[64], mm_esc[140], ja[240], ja_esc[500], gt[64], pid[24], jbody[1024], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(to_id, sizeof(to_id), "%s", st->pending_inv_to_id);
			snprintf(gid, sizeof(gid), "%s", st->pending_inv_game_id);
			snprintf(mm, sizeof(mm), "%s", st->pending_inv_map_mode);
			snprintf(ja, sizeof(ja), "%s", st->pending_inv_join_addr);
			json_escape(st->gamertag, gt, sizeof(gt));
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			st->pending_inv_to_id[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (to_id[0])
			{
				json_escape(mm, mm_esc, sizeof(mm_esc));
				json_escape(ja, ja_esc, sizeof(ja_esc));
				snprintf(jbody, sizeof(jbody),
					"{\"action\":\"invite_send\",\"player_id\":\"%s\",\"gamertag\":\"%s\","
					"\"to_id\":\"%s\",\"game_id\":\"%s\",\"map_mode\":\"%s\",\"join_address\":\"%s\"}",
					pid, gt, to_id, gid[0] ? gid : "faberce", mm_esc, ja_esc);
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_social_auth_headers(st, jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, jbody, resp, resp ? 4096 : 0);
			}
		}

		if (InterlockedExchange(&st->req_record_recent, 0))
		{
			struct fs_recent_player batch[8];
			int bcnt = 0, bi;
			char pid[24], jbody[2048], hdrs[1024];
			size_t off;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			bcnt = st->pending_recent_count;
			if (bcnt > 8) bcnt = 8;
			if (bcnt > 0) memcpy(batch, st->pending_recent, (size_t)bcnt * sizeof(batch[0]));
			st->pending_recent_count = 0;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (bcnt > 0)
			{
				off = (size_t)snprintf(jbody, sizeof(jbody), "{\"action\":\"record_recent\",\"player_id\":\"%s\",\"peers\":[", pid);
				for (bi = 0; bi < bcnt && off + 200 < sizeof(jbody); bi++)
				{
					char pne[96], mme[140];
					json_escape(batch[bi].peer_name, pne, sizeof(pne));
					json_escape(batch[bi].map_mode, mme, sizeof(mme));
					off += (size_t)snprintf(jbody + off, sizeof(jbody) - off,
						"%s{\"player_id\":\"%s\",\"gamertag\":\"%s\",\"game_id\":\"%s\",\"map_mode\":\"%s\"}",
						bi > 0 ? "," : "", batch[bi].peer_id, pne, batch[bi].game_id[0] ? batch[bi].game_id : "faberce", mme);
				}
				snprintf(jbody + off, sizeof(jbody) - off, "]}");
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				build_messages_auth_headers(st, "POST", jbody, hdrs, sizeof(hdrs));
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				faberlive_http_request(st->api_base_url, "POST", "/api/messages", hdrs, jbody, resp, resp ? 4096 : 0);
			}
		}

		if (InterlockedExchange(&st->req_profile_stats, 0))
		{
			char q[256], pid[24], hdrs[256];
			int signed_in = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			signed_in = (st->account_signed_in && st->session_token[0]);
			if (signed_in) build_bearer_headers(st, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			snprintf(q, sizeof(q), "/api/social?action=profile&target_id=%s", pid);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, NULL, NULL, resp, 131072))
				apply_profile_json(st, resp);
			snprintf(q, sizeof(q), "/api/stats?player=%s", pid);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, signed_in ? hdrs : NULL, NULL, resp, 131072))
				apply_stats_json(st, resp);
		}

		if (InterlockedExchange(&st->req_seasons_sync, 0))
		{
			char q[256], pid[24], hdrs[256];
			int signed_in = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			signed_in = (st->account_signed_in && st->session_token[0]);
			if (signed_in) build_bearer_headers(st, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(q, sizeof(q), "/api/seasons?player_id=%s&compact=1", pid);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, signed_in ? hdrs : NULL, NULL, resp, 131072))
				apply_seasons_json(st, resp, 0);
		}

		if (InterlockedExchange(&st->req_hubs_sync, 0))
		{
			char q[256], pid[24], hdrs[256];
			int signed_in = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			signed_in = (st->account_signed_in && st->session_token[0]);
			if (signed_in) build_bearer_headers(st, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(q, sizeof(q), "/api/game_hubs?game=all&player_id=%s", pid);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, signed_in ? hdrs : NULL, NULL, resp, 131072))
			{
				apply_game_hubs_json(st, resp);
				fs_faberlive_hubs_save_local(st->suite_root, &st->hubs);
			}
			else
			{
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				st->hubs.busy = 0;
				st->hubs.status_ok = 0;
				snprintf(st->hubs.status_msg, sizeof(st->hubs.status_msg), "Offline: using local suite_hubs.ini cache.");
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			}
		}

		if (InterlockedExchange(&st->req_hubs_save_global, 0))
		{
			char pid[24], body[512], hdrs[1024], esc_tag[24];
			int signed_in = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			signed_in = (st->account_signed_in && st->session_token[0]);
			json_escape(st->cosmetics.clan_tag[0] ? st->cosmetics.clan_tag :
				(st->hubs.global_service_tag[0] ? st->hubs.global_service_tag : "FABR"),
				esc_tag, sizeof(esc_tag));
			snprintf(body, sizeof(body),
				"{\"action\":\"save_global_identity\",\"player_id\":\"%s\",\"identity\":{"
				"\"nameplate\":%d,\"emblem_fg\":%d,\"emblem_bg\":%d,\"emblem_toggle\":%d,"
				"\"emblem_c1\":%d,\"emblem_c2\":%d,\"emblem_c3\":%d,\"service_tag\":\"%s\"}}",
				pid, st->cosmetics.nameplate, st->cosmetics.fg, st->cosmetics.bg,
				st->cosmetics.secondary_layer ? 1 : 0, st->cosmetics.primary_color,
				st->cosmetics.secondary_color, st->cosmetics.background_color, esc_tag);
			if (signed_in)
				build_bearer_headers(st, hdrs, sizeof(hdrs));
			else
				build_signed_api_headers(st, "/api/game_hubs", body, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (resp && faberlive_http_request(st->api_base_url, "POST", "/api/game_hubs", hdrs, body, resp, 8192))
			{
				if (strstr(resp, "\"ok\":true"))
				{
					EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
					st->hubs.status_ok = 1;
					snprintf(st->hubs.status_msg, sizeof(st->hubs.status_msg), "Global Nameplate & Emblem synced.");
					LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				}
			}
		}

		if (InterlockedExchange(&st->req_hubs_save_armor, 0))
		{
			char pid[24], body[1024], hdrs[1024];
			int gidx, signed_in = 0;
			struct fs_hub_game_armor a;
			const char *gid;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			gidx = st->pending_armor_game_idx;
			if (gidx < 0 || gidx >= FS_HUB_GAME_COUNT) gidx = 0;
			gid = fs_faberlive_hub_game_id(gidx);
			a = st->hubs.games[gidx].armor;
			snprintf(pid, sizeof(pid), "%s", fs_faberlive_active_profile_id(st));
			signed_in = (st->account_signed_in && st->session_token[0]);
			format_game_armor_post_body(pid, gid, gidx, &a, body, sizeof(body));
			if (signed_in)
				build_bearer_headers(st, hdrs, sizeof(hdrs));
			else
				build_signed_api_headers(st, "/api/game_hubs", body, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			fs_faberlive_hubs_save_local(st->suite_root, &st->hubs);
			if (resp && faberlive_http_request(st->api_base_url, "POST", "/api/game_hubs", hdrs, body, resp, 8192))
			{
				EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
				if (strstr(resp, "\"ok\":true"))
				{
					st->hubs.status_ok = 1;
					snprintf(st->hubs.status_msg, sizeof(st->hubs.status_msg), "%s loadout synced to HaloStats.cc.",
						fs_faberlive_hub_game_label(gidx));
				}
				else
				{
					st->hubs.status_ok = 0;
					snprintf(st->hubs.status_msg, sizeof(st->hubs.status_msg), "Saved locally (sign in to sync online).");
				}
				LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			}
		}

		if (InterlockedExchange(&st->req_season_unlock, 0))
		{
			char pid[24], body[256], hdrs[1024];
			int item_id, kind;
			int signed_in = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			item_id = st->pending_unlock_np_id;
			kind = st->pending_unlock_kind;
			snprintf(pid, sizeof(pid), "%s",
				(st->account_signed_in && st->this_pc_linked && st->account_primary_device_id[0])
					? st->account_primary_device_id : st->player_id);
			signed_in = (st->account_signed_in && st->session_token[0]);
			if (kind == 1)
				snprintf(body, sizeof(body), "{\"action\":\"unlock\",\"emblem_id\":%d,\"player_id\":\"%s\"}", item_id, pid);
			else if (kind == 2)
				snprintf(body, sizeof(body), "{\"action\":\"unlock\",\"visor_id\":%d,\"player_id\":\"%s\"}", item_id, pid);
			else if (kind == 3)
				snprintf(body, sizeof(body), "{\"action\":\"unlock\",\"fx_id\":%d,\"player_id\":\"%s\"}", item_id, pid);
			else if (kind == 4)
				snprintf(body, sizeof(body), "{\"action\":\"unlock\",\"wskin_id\":%d,\"player_id\":\"%s\"}", item_id, pid);
			else if (kind == 5)
				snprintf(body, sizeof(body), "{\"action\":\"unlock\",\"askin_id\":%d,\"player_id\":\"%s\"}", item_id, pid);
			else
				snprintf(body, sizeof(body), "{\"action\":\"unlock\",\"np_id\":%d,\"player_id\":\"%s\"}", item_id, pid);
			if (signed_in)
				build_bearer_headers(st, hdrs, sizeof(hdrs));
			else
				build_signed_api_headers(st, "/api/seasons", body, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (resp)
			{
				if (faberlive_http_request(st->api_base_url, "POST", "/api/seasons", hdrs, body, resp, 131072))
					apply_seasons_json(st, resp, 1);
				else
					apply_seasons_json(st, "", 1);
			}
		}

		if (InterlockedExchange(&st->req_profile_rename, 0))
		{
			char new_name[40], esc_name[96], body[192], hdrs[256];
			int signed_in = 0;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(new_name, sizeof(new_name), "%s", st->pending_rename_tag);
			signed_in = (st->account_signed_in && st->session_token[0]);
			if (signed_in) build_bearer_headers(st, hdrs, sizeof(hdrs));
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			if (signed_in && new_name[0] && resp)
			{
				json_escape(new_name, esc_name, sizeof(esc_name));
				snprintf(body, sizeof(body), "{\"action\":\"update_profile\",\"profile_name\":\"%s\"}", esc_name);
				faberlive_http_request(st->api_base_url, "POST", "/api/stats", hdrs, body, resp, 16384);
			}
		}

		{
			long do_full = InterlockedExchange(&st->req_cloud_sync, 0);
			long push_mask = InterlockedExchange(&st->req_cloud_push_mask, 0);
			if (do_full || push_mask)
				run_cloud_sync_work(st, do_full ? 1 : 0, (unsigned long)push_mask);
		}
	}
	free(resp);
	return 0;
}
#endif

int fs_faberlive_init(struct fs_faberlive_state *st, const char *suite_root, const char *api_base_url)
{
	if (!st) return 0;
	memset(st, 0, sizeof(*st));
	snprintf(st->suite_root, sizeof(st->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(st->api_base_url, sizeof(st->api_base_url), "%s",
		(api_base_url && api_base_url[0] && url_is_safe_http(api_base_url)) ? api_base_url : "https://halostats.cc");
	snprintf(st->active_game, sizeof(st->active_game), "faberonline");
	snprintf(st->game_detail, sizeof(st->game_detail), "In FaberOnline Hub");
	snprintf(st->status_banner, sizeof(st->status_banner), "Offline Local Profile");
	snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
		"Sign in to HaloStats.cc to sync saves across PCs.");
	init_default_stats(st);
	fs_faberlive_cosmetics_load(st->suite_root, &st->cosmetics);
	fs_faberlive_seasons_load_cache(st->suite_root, &st->seasons);
	fs_faberlive_hubs_load_local(st->suite_root, &st->hubs);
	if (st->hubs.loaded && st->hubs.combined_gamerscore > st->stats.combined_gamerscore)
		st->stats.combined_gamerscore = st->hubs.combined_gamerscore;
	load_or_create_identity(st);
	load_account_session(st);
	if (st->account_signed_in && st->account_profile_name[0])
	{
		snprintf(st->gamertag, sizeof(st->gamertag), "%s", st->account_profile_name);
		save_local_profile_prefs(st);
		snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
			"Account connected — checking HaloStats.cc cloud saves...");
	}
#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		InitializeCriticalSection(cs);
		st->worker_lock = cs;
		st->worker_event = (void *)CreateEventA(NULL, FALSE, TRUE, NULL);
		st->req_heartbeat = 1;
		st->req_poll = 1;
		st->req_messages_poll = 1;
		st->req_profile_stats = 1;
		st->req_seasons_sync = 1;
		st->req_hubs_sync = 1;
		if (st->account_signed_in && st->session_token[0])
			st->req_auth_verify = 1;
		st->worker_thread = (void *)CreateThread(NULL, 0, worker_proc, st, 0, NULL);
	}
#endif
	return 1;
}

int fs_faberlive_restore_pc_hardware_identity(struct fs_faberlive_state *st)
{
	char new_id[24], new_key[40], id_dir[600], id_path[600];
	FILE *fp;
	if (!st) return 0;
	if (!fs_faberlive_derive_pc_hardware_identity(new_id, sizeof(new_id), new_key, sizeof(new_key)))
		return 0;

	snprintf(id_dir, sizeof(id_dir), "%s\\Suite\\FaberLive_data", st->suite_root);
	snprintf(id_path, sizeof(id_path), "%s\\device_identity.txt", id_dir);
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	CreateDirectoryA(id_dir, NULL);
#endif
	snprintf(st->player_id, sizeof(st->player_id), "%s", new_id);
	snprintf(st->stats_key, sizeof(st->stats_key), "%s", new_key);
	{
		size_t plen = strlen(st->player_id);
		const char *tail = plen >= 4 ? (st->player_id + plen - 4) : st->player_id;
		snprintf(st->friend_code, sizeof(st->friend_code), "FBR-%s", tail);
	}
	derive_ed25519_keypair(st->stats_key, NULL, NULL, st->ed25519_pubkey);
	fp = fopen(id_path, "w");
	if (fp)
	{
		fprintf(fp, "%s:%s\n", st->player_id, st->stats_key);
		fclose(fp);
	}
	{
		char shared_dir[600], shared_id[600];
		if (resolve_shared_user_dir(shared_dir, sizeof(shared_dir)))
		{
			snprintf(shared_id, sizeof(shared_id), "%s\\device_identity.txt", shared_dir);
			fp = fopen(shared_id, "w");
			if (fp)
			{
				fprintf(fp, "%s:%s\n", st->player_id, st->stats_key);
				fclose(fp);
			}
		}
	}
#ifdef _WIN32
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_heartbeat, 1);
	InterlockedExchange(&st->req_poll, 1);
	InterlockedExchange(&st->req_profile_stats, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
	return 1;
}

void fs_faberlive_auth_login(struct fs_faberlive_state *st, const char *username, const char *password)
{
	if (!st || !username || !username[0] || !password || !password[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_auth_user, sizeof(st->pending_auth_user), "%s", username);
	snprintf(st->pending_auth_pass, sizeof(st->pending_auth_pass), "%s", password);
	st->auth_busy = 1;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Signing in to halostats.cc...");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_auth_login, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)username; (void)password;
#endif
}

void fs_faberlive_auth_register(struct fs_faberlive_state *st, const char *username, const char *profile_name, const char *password)
{
	if (!st || !username || !username[0] || !password || !password[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_auth_user, sizeof(st->pending_auth_user), "%s", username);
	snprintf(st->pending_auth_prof, sizeof(st->pending_auth_prof), "%s", (profile_name && profile_name[0]) ? profile_name : username);
	snprintf(st->pending_auth_pass, sizeof(st->pending_auth_pass), "%s", password);
	st->auth_busy = 1;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Creating HaloStats.cc account...");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_auth_register, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)username; (void)profile_name; (void)password;
#endif
}

void fs_faberlive_auth_generate_device_code(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->auth_busy = 1;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Requesting 6-digit hardware code from halostats.cc...");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_auth_gen_code, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_auth_reset_password_by_code(struct fs_faberlive_state *st, const char *username, const char *code, const char *new_password)
{
	if (!st || !username || !username[0] || !code || !code[0] || !new_password || !new_password[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_auth_user, sizeof(st->pending_auth_user), "%s", username);
	snprintf(st->pending_reset_code, sizeof(st->pending_reset_code), "%s", code);
	snprintf(st->pending_auth_pass, sizeof(st->pending_auth_pass), "%s", new_password);
	st->auth_busy = 1;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Verifying hardware code & resetting password...");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_auth_reset_pw, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)username; (void)code; (void)new_password;
#endif
}

void fs_faberlive_auth_login_by_code(struct fs_faberlive_state *st, const char *code)
{
	if (!st || !code || !code[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_reset_code, sizeof(st->pending_reset_code), "%s", code);
	st->auth_busy = 1;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Signing in with 6-digit device code...");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_auth_code_login, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)code;
#endif
}

void fs_faberlive_auth_link_this_pc(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->auth_busy = 1;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Linking this PC (%s) to account...", st->player_id);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_auth_link_pc, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_auth_sign_out(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	if (st->account_signed_in && st->account_user_id[0])
	{
		char owner_id[48];
		snprintf(owner_id, sizeof(owner_id), "acc:%s", st->account_user_id);
		fs_cloud_stash_owner_saves(st->suite_root, owner_id);
	}
	st->account_signed_in = 0;
	st->session_token[0] = '\0';
	st->account_user_id[0] = '\0';
	st->account_username[0] = '\0';
	st->account_profile_name[0] = '\0';
	st->account_primary_device_id[0] = '\0';
	st->linked_device_count = 0;
	st->this_pc_linked = 0;
	st->active_link_code[0] = '\0';
	st->auth_busy = 0;
	st->auth_feedback_ok = 1;
	st->cloud_sync_busy = 0;
	snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg), "Signed out — local saves preserved.");
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Signed out (using local PC device ID).");
	save_account_session(st);
#ifdef _WIN32
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_poll, 1);
	InterlockedExchange(&st->req_profile_stats, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_activate_saved_session(
	struct fs_faberlive_state *st,
	const char *token,
	const char *user_id,
	const char *username,
	const char *profile_name,
	const char *primary_device_id,
	int linked_count,
	int this_pc_linked)
{
	if (!st || !token || !token[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	snprintf(st->session_token, sizeof(st->session_token), "%s", token);
	snprintf(st->account_user_id, sizeof(st->account_user_id), "%s", user_id ? user_id : "");
	snprintf(st->account_username, sizeof(st->account_username), "%s", username ? username : "");
	snprintf(st->account_profile_name, sizeof(st->account_profile_name), "%s", profile_name ? profile_name : "");
	snprintf(st->account_primary_device_id, sizeof(st->account_primary_device_id), "%s", primary_device_id ? primary_device_id : "");
	st->linked_device_count = linked_count > 0 ? linked_count : 1;
	st->this_pc_linked = this_pc_linked ? 1 : 0;
	st->account_signed_in = 1;
	if (profile_name && profile_name[0])
		snprintf(st->gamertag, sizeof(st->gamertag), "%s", profile_name);
	if (primary_device_id && primary_device_id[0])
		snprintf(st->player_id, sizeof(st->player_id), "%s", primary_device_id);
	st->auth_busy = 0;
	st->auth_feedback_ok = 1;
	snprintf(st->auth_feedback, sizeof(st->auth_feedback), "Signed in as %s",
		(profile_name && profile_name[0]) ? profile_name : ((username && username[0]) ? username : "Spartan"));
	save_account_session(st);
#ifdef _WIN32
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_poll, 1);
	InterlockedExchange(&st->req_profile_stats, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_shutdown(struct fs_faberlive_state *st)
{
	if (!st) return;
	fs_faberlive_guide_close(st);
#ifdef _WIN32
	DWORD wait_rc = WAIT_OBJECT_0;
	InterlockedExchange(&st->stop_flag, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	if (st->worker_thread)
	{
		wait_rc = WaitForSingleObject((HANDLE)st->worker_thread, 4000);
		CloseHandle((HANDLE)st->worker_thread);
		st->worker_thread = NULL;
	}
	if (wait_rc == WAIT_OBJECT_0)
	{
		free(st->pending_audio_ogg);
		st->pending_audio_ogg = NULL;
		st->pending_audio_len = 0;
		free(st->pending_dm_voice_ogg);
		st->pending_dm_voice_ogg = NULL;
		st->pending_dm_voice_len = 0;
		if (st->worker_event)
		{
			CloseHandle((HANDLE)st->worker_event);
			st->worker_event = NULL;
		}
		if (st->worker_lock)
		{
			DeleteCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			free(st->worker_lock);
			st->worker_lock = NULL;
		}
	}
#endif
}

void fs_faberlive_set_presence(
	struct fs_faberlive_state *st,
	const char *active_game,
	const char *detail,
	int is_external)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	snprintf(st->active_game, sizeof(st->active_game), "%s", (active_game && active_game[0]) ? active_game : "faberonline");
	snprintf(st->game_detail, sizeof(st->game_detail), "%s", (detail && detail[0]) ? detail : "In FaberOnline Hub");
	st->is_external = is_external ? 1 : 0;
#ifdef _WIN32
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_heartbeat, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_poll_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->req_poll, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_ack_invite_async(struct fs_faberlive_state *st, long invite_id)
{
	if (!st || invite_id <= 0) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->pending_ack_invite_id = invite_id;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_invite_ack, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_refresh_stats_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->req_profile_stats, 1);
	InterlockedExchange(&st->req_seasons_sync, 1);
	InterlockedExchange(&st->req_hubs_sync, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

static const char *const k_hub_game_ids[FS_HUB_GAME_COUNT] = {
	"faberce", "faberh2", "faberh3", "faberodst", "faberhr"
};

static const char *const k_hub_game_labels[FS_HUB_GAME_COUNT] = {
	"HALO CE", "HALO 2", "HALO 3", "ODST", "REACH"
};

static const int k_hub_ach_totals[FS_HUB_GAME_COUNT] = {
	39, 32, 53, 47, 25
};

const char *fs_faberlive_hub_game_id(int idx)
{
	if (idx < 0 || idx >= FS_HUB_GAME_COUNT) return "faberce";
	return k_hub_game_ids[idx];
}

const char *fs_faberlive_hub_game_label(int idx)
{
	if (idx < 0 || idx >= FS_HUB_GAME_COUNT) return "HALO CE";
	return k_hub_game_labels[idx];
}

void fs_faberlive_hubs_set_defaults(struct fs_suite_hubs_state *h)
{
	int i;
	if (!h) return;
	memset(h, 0, sizeof(*h));
	snprintf(h->global_service_tag, sizeof(h->global_service_tag), "FABR");
	snprintf(h->status_msg, sizeof(h->status_msg), "Offline local defaults");
	h->status_ok = 1;
	for (i = 0; i < FS_HUB_GAME_COUNT; i++)
	{
		snprintf(h->games[i].game_id, sizeof(h->games[i].game_id), "%s", k_hub_game_ids[i]);
		h->games[i].ach_total = k_hub_ach_totals[i];
	}
	/* Halo CE defaults (match DEFAULT_ARMOR_LOADOUTS.faberce) */
	snprintf(h->games[0].armor.variant, sizeof(h->games[0].armor.variant), "Mark V Classic");
	snprintf(h->games[0].armor.primary_hex, sizeof(h->games[0].armor.primary_hex), "#4d7c0f");
	snprintf(h->games[0].armor.trim_hex, sizeof(h->games[0].armor.trim_hex), "#f5b041");
	snprintf(h->games[0].armor.visor, sizeof(h->games[0].armor.visor), "#f5b041");
	/* Halo 2 defaults */
	snprintf(h->games[1].armor.species, sizeof(h->games[1].armor.species), "Spartan");
	snprintf(h->games[1].armor.primary_hex, sizeof(h->games[1].armor.primary_hex), "#2563eb");
	snprintf(h->games[1].armor.secondary_hex, sizeof(h->games[1].armor.secondary_hex), "#e2e8f0");
	snprintf(h->games[1].armor.visor, sizeof(h->games[1].armor.visor), "#f5b041");
	/* Halo 3 defaults */
	snprintf(h->games[2].armor.species, sizeof(h->games[2].armor.species), "Spartan");
	snprintf(h->games[2].armor.helmet, sizeof(h->games[2].armor.helmet), "Mark VI");
	snprintf(h->games[2].armor.chest, sizeof(h->games[2].armor.chest), "Mark VI");
	snprintf(h->games[2].armor.left_shoulder, sizeof(h->games[2].armor.left_shoulder), "Mark VI");
	snprintf(h->games[2].armor.right_shoulder, sizeof(h->games[2].armor.right_shoulder), "Mark VI");
	snprintf(h->games[2].armor.primary_hex, sizeof(h->games[2].armor.primary_hex), "#475569");
	snprintf(h->games[2].armor.secondary_hex, sizeof(h->games[2].armor.secondary_hex), "#38bdf8");
	snprintf(h->games[2].armor.visor, sizeof(h->games[2].armor.visor), "#f5b041");
	/* Halo 3: ODST defaults */
	snprintf(h->games[3].armor.character, sizeof(h->games[3].armor.character), "The Rookie");
	snprintf(h->games[3].armor.primary_hex, sizeof(h->games[3].armor.primary_hex), "#475569");
	snprintf(h->games[3].armor.trim_hex, sizeof(h->games[3].armor.trim_hex), "#f5c430");
	snprintf(h->games[3].armor.visor, sizeof(h->games[3].armor.visor), "#38bdf8");
	/* Halo: Reach defaults */
	snprintf(h->games[4].armor.species, sizeof(h->games[4].armor.species), "Spartan");
	snprintf(h->games[4].armor.helmet, sizeof(h->games[4].armor.helmet), "Mark V [B]");
	snprintf(h->games[4].armor.attachment, sizeof(h->games[4].armor.attachment), "None");
	snprintf(h->games[4].armor.chest, sizeof(h->games[4].armor.chest), "Default");
	snprintf(h->games[4].armor.left_shoulder, sizeof(h->games[4].armor.left_shoulder), "Default");
	snprintf(h->games[4].armor.right_shoulder, sizeof(h->games[4].armor.right_shoulder), "Default");
	snprintf(h->games[4].armor.visor, sizeof(h->games[4].armor.visor), "Gold");
	snprintf(h->games[4].armor.effect, sizeof(h->games[4].armor.effect), "None");
	snprintf(h->games[4].armor.voice, sizeof(h->games[4].armor.voice), "Noble Six");
	snprintf(h->games[4].armor.primary_hex, sizeof(h->games[4].armor.primary_hex), "#0f172a");
	snprintf(h->games[4].armor.secondary_hex, sizeof(h->games[4].armor.secondary_hex), "#78c6e0");
}

static int hub_game_idx_by_id(const char *gid)
{
	int i;
	if (!gid) return -1;
	for (i = 0; i < FS_HUB_GAME_COUNT; i++)
	{
		if (strcmp(gid, k_hub_game_ids[i]) == 0) return i;
	}
	return -1;
}

static void trim_crlf_line(char *s)
{
	size_t n = strlen(s);
	while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t'))
		s[--n] = '\0';
}

int fs_faberlive_hubs_load_local(const char *suite_root, struct fs_suite_hubs_state *h)
{
	char path[640], line[256];
	int cur_game = -1;
	FILE *fp;
	if (!h) return 0;
	fs_faberlive_hubs_set_defaults(h);
	if (!suite_root || !suite_root[0]) return 0;
	snprintf(path, sizeof(path), "%s\\Suite\\FaberLive_data\\suite_hubs.ini", suite_root);
	fp = fopen(path, "r");
	if (!fp) return 0;
	while (fgets(line, sizeof(line), fp))
	{
		char *eq;
		trim_crlf_line(line);
		if (!line[0] || line[0] == '#' || line[0] == ';') continue;
		if (line[0] == '[')
		{
			char *rb = strchr(line, ']');
			if (rb) *rb = '\0';
			if (strcmp(line + 1, "global") == 0) cur_game = -2;
			else cur_game = hub_game_idx_by_id(line + 1);
			continue;
		}
		eq = strchr(line, '=');
		if (!eq) continue;
		*eq++ = '\0';
		if (cur_game == -2)
		{
			if (strcmp(line, "service_tag") == 0)
				snprintf(h->global_service_tag, sizeof(h->global_service_tag), "%s", eq);
			else if (strcmp(line, "combined_gamerscore") == 0)
				h->combined_gamerscore = atoi(eq);
			else if (strcmp(line, "vidmasters_done") == 0)
				h->vidmasters_done = atoi(eq);
			else if (strcmp(line, "recon_unlocked") == 0)
				h->recon_unlocked = atoi(eq) ? 1 : 0;
		}
		else if (cur_game >= 0 && cur_game < FS_HUB_GAME_COUNT)
		{
			struct fs_hub_game_record *gr = &h->games[cur_game];
			struct fs_hub_game_armor *a = &gr->armor;
			if (strcmp(line, "gamerscore") == 0) gr->gamerscore = atoi(eq);
			else if (strcmp(line, "ach_unlocked") == 0) gr->ach_unlocked = atoi(eq);
			else if (strcmp(line, "ach_total") == 0) gr->ach_total = atoi(eq);
			else if (strcmp(line, "online") == 0) gr->online_count = atoi(eq);
			else if (strcmp(line, "lobbies") == 0) gr->lobby_count = atoi(eq);
			else if (strcmp(line, "species") == 0) snprintf(a->species, sizeof(a->species), "%s", eq);
			else if (strcmp(line, "variant") == 0) snprintf(a->variant, sizeof(a->variant), "%s", eq);
			else if (strcmp(line, "helmet") == 0)
			{
				snprintf(a->helmet, sizeof(a->helmet), "%s", eq);
				if (cur_game == 3) snprintf(a->helmet_toggle, sizeof(a->helmet_toggle), "%s", eq);
			}
			else if (strcmp(line, "visr_color") == 0) snprintf(a->visr_color, sizeof(a->visr_color), "%s", eq);
			else if (strcmp(line, "attachment") == 0) snprintf(a->attachment, sizeof(a->attachment), "%s", eq);
			else if (strcmp(line, "chest") == 0) snprintf(a->chest, sizeof(a->chest), "%s", eq);
			else if (strcmp(line, "left_shoulder") == 0) snprintf(a->left_shoulder, sizeof(a->left_shoulder), "%s", eq);
			else if (strcmp(line, "right_shoulder") == 0) snprintf(a->right_shoulder, sizeof(a->right_shoulder), "%s", eq);
			else if (strcmp(line, "character") == 0) snprintf(a->character, sizeof(a->character), "%s", eq);
			else if (strcmp(line, "visor") == 0) snprintf(a->visor, sizeof(a->visor), "%s", eq);
			else if (strcmp(line, "effect") == 0) snprintf(a->effect, sizeof(a->effect), "%s", eq);
			else if (strcmp(line, "voice") == 0) snprintf(a->voice, sizeof(a->voice), "%s", eq);
			else if (strcmp(line, "primary") == 0) snprintf(a->primary_hex, sizeof(a->primary_hex), "%s", eq);
			else if (strcmp(line, "secondary") == 0) snprintf(a->secondary_hex, sizeof(a->secondary_hex), "%s", eq);
			else if (strcmp(line, "trim") == 0) snprintf(a->trim_hex, sizeof(a->trim_hex), "%s", eq);
		}
	}
	fclose(fp);
	h->loaded = 1;
	return 1;
}

int fs_faberlive_hubs_save_local(const char *suite_root, const struct fs_suite_hubs_state *h)
{
	char suite_dir[600], data_dir[600], path[640];
	FILE *fp;
	int i;
	if (!suite_root || !suite_root[0] || !h) return 0;
	snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", suite_root);
	snprintf(data_dir, sizeof(data_dir), "%s\\Suite\\FaberLive_data", suite_root);
#ifdef _WIN32
	CreateDirectoryA(suite_dir, NULL);
	CreateDirectoryA(data_dir, NULL);
#endif
	snprintf(path, sizeof(path), "%s\\suite_hubs.ini", data_dir);
	fp = fopen(path, "w");
	if (!fp) return 0;
	fprintf(fp, "[global]\nservice_tag=%s\ncombined_gamerscore=%d\nvidmasters_done=%d\nrecon_unlocked=%d\n",
		h->global_service_tag[0] ? h->global_service_tag : "FABR", h->combined_gamerscore,
		h->vidmasters_done, h->recon_unlocked ? 1 : 0);
	for (i = 0; i < FS_HUB_GAME_COUNT; i++)
	{
		const struct fs_hub_game_record *gr = &h->games[i];
		const struct fs_hub_game_armor *a = &gr->armor;
		fprintf(fp, "\n[%s]\n", k_hub_game_ids[i]);
		fprintf(fp, "gamerscore=%d\nach_unlocked=%d\nach_total=%d\nonline=%d\nlobbies=%d\n",
			gr->gamerscore, gr->ach_unlocked, gr->ach_total, gr->online_count, gr->lobby_count);
		if (a->species[0]) fprintf(fp, "species=%s\n", a->species);
		if (a->variant[0]) fprintf(fp, "variant=%s\n", a->variant);
		if (i == 3 && a->helmet_toggle[0]) fprintf(fp, "helmet=%s\n", a->helmet_toggle);
		else if (a->helmet[0]) fprintf(fp, "helmet=%s\n", a->helmet);
		if (a->visr_color[0]) fprintf(fp, "visr_color=%s\n", a->visr_color);
		if (a->attachment[0]) fprintf(fp, "attachment=%s\n", a->attachment);
		if (a->chest[0]) fprintf(fp, "chest=%s\n", a->chest);
		if (a->left_shoulder[0]) fprintf(fp, "left_shoulder=%s\n", a->left_shoulder);
		if (a->right_shoulder[0]) fprintf(fp, "right_shoulder=%s\n", a->right_shoulder);
		if (a->character[0]) fprintf(fp, "character=%s\n", a->character);
		if (a->visor[0]) fprintf(fp, "visor=%s\n", a->visor);
		if (a->effect[0]) fprintf(fp, "effect=%s\n", a->effect);
		if (a->voice[0]) fprintf(fp, "voice=%s\n", a->voice);
		if (a->primary_hex[0]) fprintf(fp, "primary=%s\n", a->primary_hex);
		if (a->secondary_hex[0]) fprintf(fp, "secondary=%s\n", a->secondary_hex);
		if (a->trim_hex[0]) fprintf(fp, "trim=%s\n", a->trim_hex);
	}
	fclose(fp);
	return 1;
}

static void format_game_armor_post_body(
	const char *pid,
	const char *gid,
	int gidx,
	const struct fs_hub_game_armor *a,
	char *out,
	size_t cap)
{
	if (gidx == 0)
	{
		snprintf(out, cap,
			"{\"action\":\"save_game_armor\",\"player_id\":\"%s\",\"game_id\":\"%s\","
			"\"armor\":{\"variant\":\"%s\",\"color\":\"%s\",\"trim\":\"%s\",\"visor\":\"%s\"}}",
			pid, gid, a->variant, a->primary_hex, a->trim_hex, a->visor);
	}
	else if (gidx == 1)
	{
		snprintf(out, cap,
			"{\"action\":\"save_game_armor\",\"player_id\":\"%s\",\"game_id\":\"%s\","
			"\"armor\":{\"species\":\"%s\",\"primary\":\"%s\",\"secondary\":\"%s\",\"visor\":\"%s\"}}",
			pid, gid, a->species, a->primary_hex, a->secondary_hex, a->visor);
	}
	else if (gidx == 2)
	{
		snprintf(out, cap,
			"{\"action\":\"save_game_armor\",\"player_id\":\"%s\",\"game_id\":\"%s\","
			"\"armor\":{\"species\":\"%s\",\"helmet\":\"%s\",\"chest\":\"%s\","
			"\"leftShoulder\":\"%s\",\"rightShoulder\":\"%s\","
			"\"primary\":\"%s\",\"secondary\":\"%s\",\"visor\":\"%s\"}}",
			pid, gid, a->species, a->helmet, a->chest,
			a->left_shoulder, a->right_shoulder,
			a->primary_hex, a->secondary_hex, a->visor);
	}
	else if (gidx == 3)
	{
		snprintf(out, cap,
			"{\"action\":\"save_game_armor\",\"player_id\":\"%s\",\"game_id\":\"%s\","
			"\"armor\":{\"character\":\"%s\",\"helmet\":\"%s\",\"primary\":\"%s\",\"trim\":\"%s\",\"visor\":\"%s\",\"visrColor\":\"%s\"}}",
			pid, gid, a->character,
			a->helmet_toggle[0] ? a->helmet_toggle : "On",
			a->primary_hex, a->trim_hex, a->visor,
			a->visr_color[0] ? a->visr_color : "Amber (Classic)");
	}
	else
	{
		snprintf(out, cap,
			"{\"action\":\"save_game_armor\",\"player_id\":\"%s\",\"game_id\":\"%s\","
			"\"armor\":{\"species\":\"%s\",\"helmet\":\"%s\",\"attachment\":\"%s\",\"chest\":\"%s\","
			"\"leftShoulder\":\"%s\",\"rightShoulder\":\"%s\",\"visor\":\"%s\","
			"\"effect\":\"%s\",\"voice\":\"%s\",\"primary\":\"%s\",\"secondary\":\"%s\"}}",
			pid, gid, a->species, a->helmet, a->attachment, a->chest,
			a->left_shoulder, a->right_shoulder, a->visor,
			a->effect, a->voice, a->primary_hex, a->secondary_hex);
	}
}

static void parse_hub_armor_obj(const char *js, const jsmntok_t *toks, int obj_idx, struct fs_hub_game_armor *a)
{
	int cur, k;
	if (!js || !toks || obj_idx < 0 || toks[obj_idx].type != JSMN_OBJECT || !a) return;
	cur = obj_idx + 1;
	for (k = 0; k < toks[obj_idx].size; k++)
	{
		int val = cur + 1;
		if (jsmn_eq(js, &toks[cur], "species")) jsmn_copy_str(js, &toks[val], a->species, sizeof(a->species));
		else if (jsmn_eq(js, &toks[cur], "variant")) jsmn_copy_str(js, &toks[val], a->variant, sizeof(a->variant));
		else if (jsmn_eq(js, &toks[cur], "helmet"))
		{
			jsmn_copy_str(js, &toks[val], a->helmet, sizeof(a->helmet));
			if (strcmp(a->helmet, "On") == 0 || strcmp(a->helmet, "Off") == 0)
				snprintf(a->helmet_toggle, sizeof(a->helmet_toggle), "%s", a->helmet);
		}
		else if (jsmn_eq(js, &toks[cur], "visrColor")) jsmn_copy_str(js, &toks[val], a->visr_color, sizeof(a->visr_color));
		else if (jsmn_eq(js, &toks[cur], "attachment")) jsmn_copy_str(js, &toks[val], a->attachment, sizeof(a->attachment));
		else if (jsmn_eq(js, &toks[cur], "chest")) jsmn_copy_str(js, &toks[val], a->chest, sizeof(a->chest));
		else if (jsmn_eq(js, &toks[cur], "leftShoulder")) jsmn_copy_str(js, &toks[val], a->left_shoulder, sizeof(a->left_shoulder));
		else if (jsmn_eq(js, &toks[cur], "rightShoulder")) jsmn_copy_str(js, &toks[val], a->right_shoulder, sizeof(a->right_shoulder));
		else if (jsmn_eq(js, &toks[cur], "character")) jsmn_copy_str(js, &toks[val], a->character, sizeof(a->character));
		else if (jsmn_eq(js, &toks[cur], "visor")) jsmn_copy_str(js, &toks[val], a->visor, sizeof(a->visor));
		else if (jsmn_eq(js, &toks[cur], "effect")) jsmn_copy_str(js, &toks[val], a->effect, sizeof(a->effect));
		else if (jsmn_eq(js, &toks[cur], "voice")) jsmn_copy_str(js, &toks[val], a->voice, sizeof(a->voice));
		else if (jsmn_eq(js, &toks[cur], "primary") || jsmn_eq(js, &toks[cur], "color"))
			jsmn_copy_str(js, &toks[val], a->primary_hex, sizeof(a->primary_hex));
		else if (jsmn_eq(js, &toks[cur], "secondary")) jsmn_copy_str(js, &toks[val], a->secondary_hex, sizeof(a->secondary_hex));
		else if (jsmn_eq(js, &toks[cur], "trim")) jsmn_copy_str(js, &toks[val], a->trim_hex, sizeof(a->trim_hex));
		cur = jsmn_skip(toks, val);
	}
}

static void apply_game_hubs_json(struct fs_faberlive_state *st, const char *json)
{
	jsmntok_t *toks;
	int r = 0, i, pairs, ok_flag = 0;
	if (!st) return;
	toks = jsmn_parse_alloc(json, 8192, &r);
	if (!toks) return;

#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int val = i + 1;
		if (jsmn_eq(json, &toks[i], "ok"))
		{
			ok_flag = jsmn_is_true(json, &toks[val]);
		}
		else if (jsmn_eq(json, &toks[i], "combined_gamerscore"))
		{
			st->hubs.combined_gamerscore = (int)jsmn_tolong(json, &toks[val]);
		}
		else if (jsmn_eq(json, &toks[i], "vidmaster_recon") && toks[val].type == JSMN_OBJECT)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				int v = cur + 1;
				if (jsmn_eq(json, &toks[cur], "done")) st->hubs.vidmasters_done = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[cur], "recon_unlocked")) st->hubs.recon_unlocked = jsmn_is_true(json, &toks[v]) ? 1 : 0;
				cur = jsmn_skip(toks, v);
			}
		}
		else if (jsmn_eq(json, &toks[i], "online_by_game") && toks[val].type == JSMN_OBJECT)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				char key[32];
				int gidx;
				jsmn_copy_str(json, &toks[cur], key, sizeof(key));
				gidx = hub_game_idx_by_id(key);
				if (gidx >= 0) st->hubs.games[gidx].online_count = (int)jsmn_tolong(json, &toks[cur + 1]);
				cur = jsmn_skip(toks, cur + 1);
			}
		}
		else if (jsmn_eq(json, &toks[i], "lobbies_by_game") && toks[val].type == JSMN_OBJECT)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				char key[32];
				int gidx;
				jsmn_copy_str(json, &toks[cur], key, sizeof(key));
				gidx = hub_game_idx_by_id(key);
				if (gidx >= 0) st->hubs.games[gidx].lobby_count = (int)jsmn_tolong(json, &toks[cur + 1]);
				cur = jsmn_skip(toks, cur + 1);
			}
		}
		else if (jsmn_eq(json, &toks[i], "global_identity") && toks[val].type == JSMN_OBJECT)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				int v = cur + 1;
				if (jsmn_eq(json, &toks[cur], "service_tag"))
					jsmn_copy_str(json, &toks[v], st->hubs.global_service_tag, sizeof(st->hubs.global_service_tag));
				else if (!st->cosmetics.dirty_local)
				{
					if (jsmn_eq(json, &toks[cur], "nameplate")) st->cosmetics.nameplate = (int)jsmn_tolong(json, &toks[v]);
					else if (jsmn_eq(json, &toks[cur], "emblem_fg")) st->cosmetics.fg = (int)jsmn_tolong(json, &toks[v]);
					else if (jsmn_eq(json, &toks[cur], "emblem_bg")) st->cosmetics.bg = (int)jsmn_tolong(json, &toks[v]);
					else if (jsmn_eq(json, &toks[cur], "emblem_toggle")) st->cosmetics.secondary_layer = ((int)jsmn_tolong(json, &toks[v])) ? 1 : 0;
					else if (jsmn_eq(json, &toks[cur], "emblem_c1")) st->cosmetics.primary_color = (int)jsmn_tolong(json, &toks[v]);
					else if (jsmn_eq(json, &toks[cur], "emblem_c2")) st->cosmetics.secondary_color = (int)jsmn_tolong(json, &toks[v]);
					else if (jsmn_eq(json, &toks[cur], "emblem_c3")) st->cosmetics.background_color = (int)jsmn_tolong(json, &toks[v]);
				}
				cur = jsmn_skip(toks, v);
			}
		}
		else if (jsmn_eq(json, &toks[i], "armor_loadouts") && toks[val].type == JSMN_OBJECT)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				char key[32];
				int gidx;
				jsmn_copy_str(json, &toks[cur], key, sizeof(key));
				gidx = hub_game_idx_by_id(key);
				if (gidx >= 0 && toks[cur + 1].type == JSMN_OBJECT)
					parse_hub_armor_obj(json, toks, cur + 1, &st->hubs.games[gidx].armor);
				cur = jsmn_skip(toks, cur + 1);
			}
		}
		else if (jsmn_eq(json, &toks[i], "player_profiles") && toks[val].type == JSMN_OBJECT)
		{
			int cur = val + 1, k;
			for (k = 0; k < toks[val].size; k++)
			{
				char key[32];
				int gidx;
				int pval = cur + 1;
				jsmn_copy_str(json, &toks[cur], key, sizeof(key));
				gidx = hub_game_idx_by_id(key);
				if (gidx >= 0 && toks[pval].type == JSMN_OBJECT)
				{
					int pc = pval + 1, pk;
					for (pk = 0; pk < toks[pval].size; pk++)
					{
						int pv = pc + 1;
						if (jsmn_eq(json, &toks[pc], "gamerscore"))
							st->hubs.games[gidx].gamerscore = (int)jsmn_tolong(json, &toks[pv]);
						else if (jsmn_eq(json, &toks[pc], "achievements") && toks[pv].type == JSMN_OBJECT)
						{
							int ac = pv + 1, ak, cnt = 0;
							for (ak = 0; ak < toks[pv].size; ak++)
							{
								if ((int)jsmn_tolong(json, &toks[ac + 1]) > 0) cnt++;
								ac = jsmn_skip(toks, ac + 1);
							}
							st->hubs.games[gidx].ach_unlocked = cnt;
							if (toks[pv].size > 0) st->hubs.games[gidx].ach_total = toks[pv].size;
						}
						pc = jsmn_skip(toks, pv);
					}
				}
				cur = jsmn_skip(toks, pval);
			}
		}
		i = jsmn_skip(toks, val);
	}
	if (ok_flag)
	{
		int gi, sum_gs = 0, sum_ach = 0, best_gs;
		for (gi = 0; gi < FS_HUB_GAME_COUNT; gi++)
		{
			sum_gs += st->hubs.games[gi].gamerscore;
			sum_ach += st->hubs.games[gi].ach_unlocked;
		}
		sum_gs += st->stats.games[2].gamerscore + st->stats.games[3].gamerscore;
		best_gs = st->hubs.combined_gamerscore;
		if (sum_gs > best_gs) best_gs = sum_gs;
		if (best_gs > st->hubs.combined_gamerscore)
			st->hubs.combined_gamerscore = best_gs;
		if (best_gs > st->stats.combined_gamerscore)
			st->stats.combined_gamerscore = best_gs;
		if (st->hubs.games[0].gamerscore > st->stats.games[0].gamerscore)
			st->stats.games[0].gamerscore = st->hubs.games[0].gamerscore;
		if (sum_ach > st->stats.achievements_unlocked)
			st->stats.achievements_unlocked = sum_ach;
		st->hubs.loaded = 1;
		st->hubs.status_ok = 1;
		snprintf(st->hubs.status_msg, sizeof(st->hubs.status_msg), "Synced 5-game hubs from HaloStats.cc.");
	}
	st->hubs.busy = 0;
#ifdef _WIN32
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	free(toks);
}

void fs_faberlive_hubs_sync_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->hubs.busy = 1;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_hubs_sync, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_hubs_save_global_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->req_hubs_save_global, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_hubs_save_armor_async(struct fs_faberlive_state *st, int game_idx)
{
	if (!st || game_idx < 0 || game_idx >= FS_HUB_GAME_COUNT) return;
	fs_faberlive_hubs_save_local(st->suite_root, &st->hubs);
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->pending_armor_game_idx = game_idx;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_hubs_save_armor, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_seasons_sync_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->seasons.busy = 1;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_seasons_sync, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_season_unlock_item_async(struct fs_faberlive_state *st, int kind, int item_id)
{
	const char *what = "nameplate";
	if (!st) return;
	if (kind == 1)
	{
		if (item_id < 164 || item_id > 195) return;
		what = "emblem";
	}
	else if (kind == 2)
	{
		if (item_id < 4 || item_id > 15) return;
		what = "visor style";
	}
	else if (kind == 3)
	{
		if (item_id < 4 || item_id > 15) return;
		what = "armor effect";
	}
	else if (kind == 4)
	{
		if (item_id < 4 || item_id > 15) return;
		what = "weapon skin";
	}
	else if (kind == 5)
	{
		if (item_id < 4 || item_id > 15) return;
		what = "armor skin";
	}
	else
	{
		kind = 0;
		if (item_id < 84 || item_id > 511) return;
	}
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->pending_unlock_kind = kind;
	st->pending_unlock_np_id = item_id;
	st->seasons.busy = 1;
	st->seasons.status_ok = 1;
	snprintf(st->seasons.status_msg, sizeof(st->seasons.status_msg), "Unlocking %s...", what);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_season_unlock, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_season_unlock_async(struct fs_faberlive_state *st, int np_id)
{
	fs_faberlive_season_unlock_item_async(st, 0, np_id);
}

void fs_faberlive_cloud_sync_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	if (!st->account_signed_in || !st->session_token[0])
	{
		st->cloud_sync_busy = 0;
		st->cloud_sync_ok = 1;
		snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg),
			"Sign in to HaloStats.cc to sync saves across PCs.");
		if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		return;
	}
	st->cloud_sync_busy = 1;
	st->cloud_sync_ok = 1;
	snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg), "Syncing account saves with halostats.cc...");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_cloud_sync, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_cloud_push_scope_async(struct fs_faberlive_state *st, int scope_idx)
{
	if (!st || scope_idx < 0 || scope_idx >= FS_CLOUD_SCOPE_COUNT) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	if (!st->account_signed_in || !st->session_token[0])
	{
		if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		return;
	}
	st->cloud_sync_busy = 1;
	snprintf(st->cloud_status_msg, sizeof(st->cloud_status_msg), "Uploading %s save data to cloud...", fs_cloud_scope_name(scope_idx));
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedOr(&st->req_cloud_push_mask, (1L << scope_idx));
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)scope_idx;
#endif
}

void fs_faberlive_cloud_wait_idle(struct fs_faberlive_state *st, unsigned long timeout_ms)
{
#ifdef _WIN32
	unsigned long start_ms;
	if (!st) return;
	start_ms = GetTickCount();
	for (;;)
	{
		int busy = 0;
		if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		busy = st->cloud_sync_busy ||
			InterlockedCompareExchange(&st->req_cloud_sync, 0, 0) != 0 ||
			InterlockedCompareExchange(&st->req_cloud_push_mask, 0, 0) != 0;
		if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		if (!busy || (GetTickCount() - start_ms) >= timeout_ms)
			break;
		Sleep(50);
	}
#else
	(void)st; (void)timeout_ms;
#endif
}

void fs_faberlive_send_chat(struct fs_faberlive_state *st, int room_idx, const char *text)
{
	if (!st || !text || !text[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_chat_room, sizeof(st->pending_chat_room), "%s", fs_faberlive_room_get(room_idx)->slug);
	snprintf(st->pending_chat_text, sizeof(st->pending_chat_text), "%s", text);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_send_chat, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)room_idx;
#endif
}

void fs_faberlive_set_gamertag(struct fs_faberlive_state *st, const char *gamertag)
{
	if (!st || !gamertag || !gamertag[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->gamertag, sizeof(st->gamertag), "%s", gamertag);
	save_local_profile_prefs(st);
	if (st->account_signed_in && st->session_token[0])
	{
		snprintf(st->account_profile_name, sizeof(st->account_profile_name), "%s", st->gamertag);
		save_account_session(st);
		snprintf(st->pending_rename_tag, sizeof(st->pending_rename_tag), "%s", st->gamertag);
		InterlockedExchange(&st->req_profile_rename, 1);
		InterlockedOr(&st->req_cloud_push_mask, (1L << FS_CLOUD_SCOPE_SUITE));
	}
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_heartbeat, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_set_status_mode(struct fs_faberlive_state *st, int mode)
{
	if (!st) return;
	if (mode < FS_PRES_ONLINE || mode > FS_PRES_OFFLINE) mode = FS_PRES_ONLINE;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->presence_mode = mode;
	save_local_profile_prefs(st);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_heartbeat, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	st->presence_mode = mode;
#endif
}

int fs_faberlive_is_self_id(
	const struct fs_faberlive_state *st,
	const char *player_id,
	const char *friend_code,
	const char *gamertag)
{
	const char *active_pid;
	if (!st) return 0;
	active_pid = fs_faberlive_active_profile_id(st);
	if (player_id && player_id[0])
	{
		if (st->player_id[0] && _stricmp(player_id, st->player_id) == 0) return 1;
		if (active_pid && active_pid[0] && _stricmp(player_id, active_pid) == 0) return 1;
		if (st->account_primary_device_id[0] && _stricmp(player_id, st->account_primary_device_id) == 0) return 1;
		if (st->friend_code[0] && _stricmp(player_id, st->friend_code) == 0) return 1;
	}
	if (friend_code && friend_code[0])
	{
		if (st->friend_code[0] && _stricmp(friend_code, st->friend_code) == 0) return 1;
		if (st->player_id[0] && _stricmp(friend_code, st->player_id) == 0) return 1;
		if (active_pid && active_pid[0] && _stricmp(friend_code, active_pid) == 0) return 1;
	}
	if (gamertag && gamertag[0])
	{
		if (st->gamertag[0] && _stricmp(st->gamertag, "Spartan") != 0 && _stricmp(gamertag, st->gamertag) == 0)
			return 1;
		if (st->account_profile_name[0] && _stricmp(st->account_profile_name, "Spartan") != 0 && _stricmp(gamertag, st->account_profile_name) == 0)
			return 1;
	}
	return 0;
}

int fs_faberlive_other_online_count(const struct fs_faberlive_state *st)
{
	int i, cnt = 0;
	if (!st) return 0;
	if (st->online_player_count > 0)
	{
		for (i = 0; i < st->online_player_count; i++)
		{
			const struct fs_friend_entry *fe = &st->online_players[i];
			if (!fs_faberlive_is_self_id(st, fe->player_id, fe->friend_code, fe->gamertag))
				cnt++;
		}
		return cnt;
	}
	if (st->presence_mode != FS_PRES_OFFLINE && st->online_count > 0)
		return st->online_count - 1;
	return st->online_count > 0 ? st->online_count : 0;
}

void fs_faberlive_friend_add(struct fs_faberlive_state *st, const char *target)
{
	char trimmed[96];
	size_t ln;
	const char *p;
	if (!st || !target || !target[0]) return;
	p = target;
	while (*p == ' ' || *p == '\t') p++;
	snprintf(trimmed, sizeof(trimmed), "%s", p);
	ln = strlen(trimmed);
	while (ln > 0 && (trimmed[ln - 1] == ' ' || trimmed[ln - 1] == '\t' || trimmed[ln - 1] == '\r' || trimmed[ln - 1] == '\n'))
		trimmed[--ln] = '\0';
	if (!trimmed[0]) return;
	if (fs_faberlive_is_self_id(st, trimmed, trimmed, trimmed))
		return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_friend_target, sizeof(st->pending_friend_target), "%s", trimmed);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_friend_add, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_friend_respond(struct fs_faberlive_state *st, const char *from_id, int accept)
{
	if (!st || !from_id || !from_id[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_resp_from, sizeof(st->pending_resp_from), "%s", from_id);
	st->pending_resp_accept = accept ? 1 : 0;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_friend_resp, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_messages_poll_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->req_messages_poll, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_send_dm_text(struct fs_faberlive_state *st, const char *to_id, const char *body)
{
	if (!st || !to_id || !to_id[0] || !body || !body[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_dm_to_id, sizeof(st->pending_dm_to_id), "%s", to_id);
	snprintf(st->pending_dm_body, sizeof(st->pending_dm_body), "%s", body);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_dm_send_text, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)to_id; (void)body;
#endif
}

int fs_faberlive_send_dm_voice(struct fs_faberlive_state *st, const char *to_id, const unsigned char *ogg_data, size_t ogg_len, int duration_ms, const char *caption)
{
	unsigned char *copy;
	if (!st || !to_id || !to_id[0] || !ogg_data || ogg_len < 4 || ogg_len > 67000) return 0;
	copy = (unsigned char *)malloc(ogg_len);
	if (!copy) return 0;
	memcpy(copy, ogg_data, ogg_len);
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	free(st->pending_dm_voice_ogg);
	st->pending_dm_voice_ogg = copy;
	st->pending_dm_voice_len = ogg_len;
	st->pending_dm_voice_ms = duration_ms;
	snprintf(st->pending_dm_to_id, sizeof(st->pending_dm_to_id), "%s", to_id);
	snprintf(st->pending_dm_body, sizeof(st->pending_dm_body), "%s", caption ? caption : "");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_dm_send_voice, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	return 1;
#else
	free(copy);
	(void)duration_ms; (void)caption;
	return 0;
#endif
}

void fs_faberlive_fetch_dm_audio(struct fs_faberlive_state *st, long msg_id)
{
	if (!st || msg_id <= 0) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->pending_fetch_msg_id = msg_id;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_dm_fetch_audio, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

int fs_faberlive_consume_pending_audio(struct fs_faberlive_state *st, long *out_msg_id, unsigned char **out_ogg, size_t *out_len, int *out_duration_ms)
{
	int ready = 0;
	if (!st || !out_ogg || !out_len) return 0;
	*out_ogg = NULL;
	*out_len = 0;
	if (out_msg_id) *out_msg_id = 0;
	if (out_duration_ms) *out_duration_ms = 0;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	if (st->pending_audio_ready && st->pending_audio_ogg && st->pending_audio_len > 0)
	{
		*out_ogg = st->pending_audio_ogg;
		*out_len = st->pending_audio_len;
		if (out_msg_id) *out_msg_id = st->pending_audio_msg_id;
		if (out_duration_ms) *out_duration_ms = st->pending_audio_duration_ms;
		st->pending_audio_ogg = NULL;
		st->pending_audio_len = 0;
		st->pending_audio_ready = 0;
		ready = 1;
	}
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
#endif
	return ready;
}

void fs_faberlive_dm_mark_read(struct fs_faberlive_state *st, long msg_id, int mark_all)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->pending_mark_read_id = msg_id;
	st->pending_mark_read_all = mark_all ? 1 : 0;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_dm_mark_read, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)msg_id; (void)mark_all;
#endif
}

void fs_faberlive_dm_delete(struct fs_faberlive_state *st, long msg_id)
{
	if (!st || msg_id <= 0) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->pending_delete_msg_id = msg_id;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_dm_delete, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_set_safety(struct fs_faberlive_state *st, const char *target_id, const char *target_name, int mute_voice, int mute_chat, int blocked)
{
	int i, found = 0;
	int mv = blocked ? 1 : (mute_voice ? 1 : 0);
	int mc = blocked ? 1 : (mute_chat ? 1 : 0);
	int blk = blocked ? 1 : 0;
	if (!st || !target_id || !target_id[0]) return;
	if (fs_faberlive_is_self_id(st, target_id, target_id, target_name)) return;

	/* Optimistically update local list for instant UI feedback */
	for (i = 0; i < st->block_count && i < FS_MAX_BLOCKS; i++)
	{
		if (_stricmp(st->blocks[i].target_id, target_id) == 0)
		{
			found = 1;
			if (!blk && !mv && !mc)
			{
				if (i + 1 < st->block_count)
					memmove(&st->blocks[i], &st->blocks[i + 1], (size_t)(st->block_count - i - 1) * sizeof(st->blocks[0]));
				st->block_count--;
			}
			else
			{
				st->blocks[i].mute_voice = mv;
				st->blocks[i].mute_chat = mc;
				st->blocks[i].blocked = blk;
				st->blocks[i].muted_only = blk ? 0 : 1;
				if (target_name && target_name[0])
					snprintf(st->blocks[i].target_name, sizeof(st->blocks[i].target_name), "%s", target_name);
			}
			break;
		}
	}
	if (!found && (blk || mv || mc) && st->block_count < FS_MAX_BLOCKS)
	{
		struct fs_block_entry *be = &st->blocks[st->block_count++];
		memset(be, 0, sizeof(*be));
		snprintf(be->target_id, sizeof(be->target_id), "%s", target_id);
		snprintf(be->target_name, sizeof(be->target_name), "%s", (target_name && target_name[0]) ? target_name : target_id);
		be->mute_voice = mv;
		be->mute_chat = mc;
		be->blocked = blk;
		be->muted_only = blk ? 0 : 1;
	}

#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_block_id, sizeof(st->pending_block_id), "%s", target_id);
	snprintf(st->pending_block_name, sizeof(st->pending_block_name), "%s", target_name ? target_name : target_id);
	st->pending_block_mode = 3;
	st->pending_mute_voice = mv;
	st->pending_mute_chat = mc;
	st->pending_blocked = blk;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_set_block, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#endif
}

void fs_faberlive_set_block(struct fs_faberlive_state *st, const char *target_id, const char *target_name, int mode)
{
	if (!st || !target_id || !target_id[0]) return;
	if (mode == 2)
		fs_faberlive_set_safety(st, target_id, target_name, 0, 0, 0);
	else if (mode == 1)
		fs_faberlive_set_safety(st, target_id, target_name, 1, 0, 0);
	else
		fs_faberlive_set_safety(st, target_id, target_name, 1, 1, 1);
}

void fs_faberlive_submit_report(struct fs_faberlive_state *st, const char *target_id, const char *target_name, const char *category, const char *surface, const char *context_ref, const char *notes, int also_block)
{
	if (!st || !target_id || !target_id[0]) return;
	if (fs_faberlive_is_self_id(st, target_id, target_id, target_name)) return;
	if (also_block)
		fs_faberlive_set_safety(st, target_id, target_name, 1, 1, 1);
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_rep_target_id, sizeof(st->pending_rep_target_id), "%s", target_id);
	snprintf(st->pending_rep_target_name, sizeof(st->pending_rep_target_name), "%s", (target_name && target_name[0]) ? target_name : target_id);
	snprintf(st->pending_rep_category, sizeof(st->pending_rep_category), "%s", (category && category[0]) ? category : "harassment");
	snprintf(st->pending_rep_surface, sizeof(st->pending_rep_surface), "%s", (surface && surface[0]) ? surface : "chat");
	snprintf(st->pending_rep_context, sizeof(st->pending_rep_context), "%s", context_ref ? context_ref : "");
	snprintf(st->pending_rep_notes, sizeof(st->pending_rep_notes), "%s", notes ? notes : "");
	st->pending_rep_also_block = also_block ? 1 : 0;
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_report_submit, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)category; (void)surface; (void)context_ref; (void)notes;
#endif
}

int fs_faberlive_submit_bug_report(
	struct fs_faberlive_state *st,
	const char *product,
	const char *category,
	const char *severity,
	const char *title,
	const char *description,
	const char *repro_steps,
	const char *client_version,
	const char *platform_json,
	const char *log_excerpt,
	char *out_msg,
	size_t out_msg_cap)
{
#ifdef _WIN32
	char *body = NULL, *resp = NULL;
	char *esc_title = NULL, *esc_desc = NULL, *esc_repro = NULL, *esc_ver = NULL, *esc_log = NULL;
	char hdrs[1024];
	int ok = 0, signed_in = 0, linked = 0;
	const size_t body_cap = 16384;
	const size_t resp_cap = 4096;

	if (out_msg && out_msg_cap > 0) out_msg[0] = '\0';
	if (!st || !product || !title || !description)
	{
		if (out_msg && out_msg_cap > 0) snprintf(out_msg, out_msg_cap, "Missing required bug report fields.");
		return 0;
	}

	body = (char *)malloc(body_cap);
	resp = (char *)malloc(resp_cap);
	esc_title = (char *)malloc(320);
	esc_desc = (char *)malloc(2400);
	esc_repro = (char *)malloc(1200);
	esc_ver = (char *)malloc(160);
	esc_log = (char *)malloc(8800);
	if (!body || !resp || !esc_title || !esc_desc || !esc_repro || !esc_ver || !esc_log)
	{
		free(body); free(resp); free(esc_title); free(esc_desc); free(esc_repro); free(esc_ver); free(esc_log);
		if (out_msg && out_msg_cap > 0) snprintf(out_msg, out_msg_cap, "Out of memory preparing report.");
		return 0;
	}

	json_escape(title, esc_title, 320);
	json_escape(description, esc_desc, 2400);
	json_escape(repro_steps ? repro_steps : "", esc_repro, 1200);
	json_escape(client_version ? client_version : "", esc_ver, 160);
	json_escape(log_excerpt ? log_excerpt : "", esc_log, 8800);

	snprintf(body, body_cap,
		"{\"action\":\"submit\",\"product\":\"%s\",\"category\":\"%s\",\"severity\":\"%s\","
		"\"title\":\"%s\",\"description\":\"%s\",\"repro_steps\":\"%s\","
		"\"client_version\":\"%s\",\"platform\":%s,\"log_excerpt\":\"%s\"}",
		product,
		(category && category[0]) ? category : "other",
		(severity && severity[0]) ? severity : "normal",
		esc_title, esc_desc, esc_repro, esc_ver,
		(platform_json && platform_json[0] == '{') ? platform_json : "{}",
		esc_log);

	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	signed_in = st->account_signed_in && st->session_token[0];
	linked = st->this_pc_linked;
	if (signed_in && linked)
		build_bearer_headers(st, hdrs, sizeof(hdrs));
	else
		build_signed_api_headers(st, "/api/bugs", body, hdrs, sizeof(hdrs));
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

	resp[0] = '\0';
	if (faberlive_http_request_timeout(st->api_base_url, "POST", "/api/bugs", hdrs, body, resp, resp_cap, 12000))
	{
		if (strstr(resp, "\"ok\":true"))
		{
			const char *id_k = strstr(resp, "\"report_id\"");
			long rid = 0;
			if (id_k)
			{
				const char *col = strchr(id_k, ':');
				if (col) rid = strtol(col + 1, NULL, 10);
			}
			ok = 1;
			if (out_msg && out_msg_cap > 0)
			{
				if (rid > 0) snprintf(out_msg, out_msg_cap, "Bug report #%ld submitted! Thanks.", rid);
				else snprintf(out_msg, out_msg_cap, "Bug report submitted! Thanks.");
			}
		}
		else
		{
			const char *ek = strstr(resp, "\"error\":\"");
			if (out_msg && out_msg_cap > 0)
			{
				if (ek)
				{
					size_t i = 0;
					ek += 9;
					while (ek[i] && ek[i] != '"' && i + 1 < out_msg_cap)
					{
						out_msg[i] = ek[i];
						i++;
					}
					out_msg[i] = '\0';
				}
				else
					snprintf(out_msg, out_msg_cap, "Report rejected by server.");
			}
		}
	}
	else if (out_msg && out_msg_cap > 0)
	{
		snprintf(out_msg, out_msg_cap, "Could not reach halostats.cc (offline?).");
	}

	free(body); free(resp); free(esc_title); free(esc_desc); free(esc_repro); free(esc_ver); free(esc_log);
	return ok;
#else
	(void)st; (void)product; (void)category; (void)severity;
	(void)title; (void)description; (void)repro_steps;
	(void)client_version; (void)platform_json; (void)log_excerpt;
	if (out_msg && out_msg_cap > 0) snprintf(out_msg, out_msg_cap, "Bug submission requires Windows.");
	return 0;
#endif
}

void fs_faberlive_set_motto(struct fs_faberlive_state *st, const char *motto)
{
	if (!st) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->motto, sizeof(st->motto), "%s", motto ? motto : "");
	snprintf(st->pending_motto, sizeof(st->pending_motto), "%s", st->motto);
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_set_motto, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	snprintf(st->motto, sizeof(st->motto), "%s", motto ? motto : "");
#endif
}

void fs_faberlive_send_invite(struct fs_faberlive_state *st, const char *to_id, const char *game_id, const char *map_mode, const char *join_address)
{
	if (!st || !to_id || !to_id[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_inv_to_id, sizeof(st->pending_inv_to_id), "%s", to_id);
	snprintf(st->pending_inv_game_id, sizeof(st->pending_inv_game_id), "%s", (game_id && game_id[0]) ? game_id : "faberce");
	snprintf(st->pending_inv_map_mode, sizeof(st->pending_inv_map_mode), "%s", map_mode ? map_mode : "");
	snprintf(st->pending_inv_join_addr, sizeof(st->pending_inv_join_addr), "%s", join_address ? join_address : "");
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_invite_send, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)game_id; (void)map_mode; (void)join_address;
#endif
}

void fs_faberlive_record_recent(struct fs_faberlive_state *st, const char *peer_id, const char *peer_name, const char *game_id, const char *map_mode)
{
	int i;
	if (!st || !peer_id || !peer_id[0]) return;
	if (fs_faberlive_is_self_id(st, peer_id, peer_id, peer_name)) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	for (i = 0; i < st->pending_recent_count; i++)
	{
		if (_stricmp(st->pending_recent[i].peer_id, peer_id) == 0)
		{
			if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			return;
		}
	}
	if (st->pending_recent_count < 8)
	{
		struct fs_recent_player *rp = &st->pending_recent[st->pending_recent_count++];
		memset(rp, 0, sizeof(*rp));
		snprintf(rp->peer_id, sizeof(rp->peer_id), "%s", peer_id);
		snprintf(rp->peer_name, sizeof(rp->peer_name), "%s", (peer_name && peer_name[0]) ? peer_name : peer_id);
		snprintf(rp->game_id, sizeof(rp->game_id), "%s", (game_id && game_id[0]) ? game_id : "faberce");
		snprintf(rp->map_mode, sizeof(rp->map_mode), "%s", map_mode ? map_mode : "");
	}
	if (st->worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	InterlockedExchange(&st->req_record_recent, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
#else
	(void)game_id; (void)map_mode;
#endif
}

int fs_faberlive_is_blocked(const struct fs_faberlive_state *st, const char *target_id)
{
	int i;
	if (!st || !target_id || !target_id[0]) return 0;
	for (i = 0; i < st->block_count && i < FS_MAX_BLOCKS; i++)
	{
		if (_stricmp(st->blocks[i].target_id, target_id) == 0 && (st->blocks[i].blocked || !st->blocks[i].muted_only))
			return 1;
	}
	return 0;
}

int fs_faberlive_is_muted(const struct fs_faberlive_state *st, const char *target_id)
{
	return fs_faberlive_is_voice_muted(st, target_id);
}

int fs_faberlive_is_voice_muted(const struct fs_faberlive_state *st, const char *target_id)
{
	int i;
	if (!st || !target_id || !target_id[0]) return 0;
	for (i = 0; i < st->block_count && i < FS_MAX_BLOCKS; i++)
	{
		if (_stricmp(st->blocks[i].target_id, target_id) == 0 &&
			(st->blocks[i].blocked || st->blocks[i].mute_voice))
			return 1;
	}
	return 0;
}

int fs_faberlive_is_chat_muted(const struct fs_faberlive_state *st, const char *target_id)
{
	int i;
	if (!st || !target_id || !target_id[0]) return 0;
	for (i = 0; i < st->block_count && i < FS_MAX_BLOCKS; i++)
	{
		if (_stricmp(st->blocks[i].target_id, target_id) == 0 &&
			(st->blocks[i].blocked || st->blocks[i].mute_chat))
			return 1;
	}
	return 0;
}

int fs_faberlive_mint_blam_live_ticket(
	struct fs_faberlive_state *st,
	char *out_ticket,
	size_t out_cap)
{
	long now_s;
	char body[256];
	char hdrs[1024];
	char resp[2048];
	char tok[512];
	char exp_buf[32];
	const char *pid;
	long exp_val = 0;
	jsmntok_t *toks = NULL;
	int r = 0;
	int i;

	if (!st || !out_ticket || out_cap < 32) return 0;
	out_ticket[0] = '\0';
	now_s = (long)time(NULL);
	if (st->blam_live_ticket[0] && st->blam_live_ticket_exp > now_s + 300)
	{
		snprintf(out_ticket, out_cap, "%s", st->blam_live_ticket);
		return 1;
	}
	pid = fs_faberlive_active_profile_id(st);
	if (!pid || !pid[0]) pid = st->player_id;
	if (!st->api_base_url[0] || (!st->account_signed_in && !pid[0]))
		return 0;

	snprintf(body, sizeof(body), "{\"player_id\":\"%s\",\"gamertag\":\"%s\"}",
		pid ? pid : "", st->gamertag[0] ? st->gamertag : "Spartan");
	if (st->account_signed_in && st->session_token[0])
	{
		snprintf(hdrs, sizeof(hdrs),
			"Content-Type: application/json; charset=utf-8\r\n"
			"Authorization: Bearer %s\r\n",
			st->session_token);
	}
	else
	{
		build_signed_api_headers_ex(st, "POST", "/api/blam-live/ticket", body, hdrs, sizeof(hdrs));
	}
	resp[0] = '\0';
	if (!faberlive_http_request_timeout(st->api_base_url, "POST", "/api/blam-live/ticket", hdrs, body, resp, sizeof(resp), 2500))
		return 0;

	tok[0] = '\0';
	exp_buf[0] = '\0';
	toks = jsmn_parse_alloc(resp, 128, &r);
	if (!toks || r < 3)
	{
		free(toks);
		return 0;
	}
	for (i = 1; i + 1 < r; i++)
	{
		if (toks[i].type == JSMN_STRING)
		{
			size_t klen = (size_t)(toks[i].end - toks[i].start);
			const char *kp = resp + toks[i].start;
			size_t vlen = (size_t)(toks[i + 1].end - toks[i + 1].start);
			const char *vp = resp + toks[i + 1].start;
			if (klen == 6 && strncmp(kp, "ticket", 6) == 0 && toks[i + 1].type == JSMN_STRING)
			{
				if (vlen >= sizeof(tok)) vlen = sizeof(tok) - 1;
				memcpy(tok, vp, vlen);
				tok[vlen] = '\0';
				i++;
			}
			else if (klen == 10 && strncmp(kp, "expires_at", 10) == 0)
			{
				if (vlen >= sizeof(exp_buf)) vlen = sizeof(exp_buf) - 1;
				memcpy(exp_buf, vp, vlen);
				exp_buf[vlen] = '\0';
				exp_val = strtol(exp_buf, NULL, 10);
				i++;
			}
		}
	}
	free(toks);
	if (!tok[0] || strncmp(tok, "v1.", 3) != 0)
		return 0;
	if (exp_val <= now_s) exp_val = now_s + 36000;
	snprintf(st->blam_live_ticket, sizeof(st->blam_live_ticket), "%s", tok);
	st->blam_live_ticket_exp = exp_val;
	snprintf(out_ticket, out_cap, "%s", tok);
	return 1;
}

void fs_faberlive_tick(struct fs_faberlive_state *st)
{
	unsigned long now_ms;
	if (!st) return;
	win32_webview_update();
	if (st->guide_open && (!win32_webview_is_open() || win32_webview_poll_close_requested()))
	{
		fs_faberlive_guide_close(st);
	}
#ifdef _WIN32
	now_ms = GetTickCount();
	if (now_ms - st->last_heartbeat_ms >= 25000UL)
	{
		st->last_heartbeat_ms = now_ms;
		if (!st->suppress_auto_heartbeat)
		{
			InterlockedExchange(&st->req_heartbeat, 1);
			if (st->worker_event) SetEvent((HANDLE)st->worker_event);
		}
	}
	if (now_ms - st->last_poll_ms >= 10000UL)
	{
		st->last_poll_ms = now_ms;
		InterlockedExchange(&st->req_poll, 1);
		if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	}
	if (now_ms - st->last_messages_poll_ms >= 18000UL)
	{
		st->last_messages_poll_ms = now_ms;
		InterlockedExchange(&st->req_messages_poll, 1);
		if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	}
	if (st->online_player_count > 0 && (st->last_recent_push_ms == 0 || (now_ms - st->last_recent_push_ms) >= 90000UL))
	{
		int ri;
		st->last_recent_push_ms = now_ms;
		for (ri = 0; ri < st->online_player_count && ri < 8; ri++)
		{
			const struct fs_friend_entry *op = &st->online_players[ri];
			if (!fs_faberlive_is_self_id(st, op->player_id, op->friend_code, op->gamertag))
				fs_faberlive_record_recent(st, op->player_id, op->gamertag, op->active_game, op->game_detail);
		}
	}
#else
	(void)now_ms;
#endif
}

int fs_faberlive_guide_open(struct fs_faberlive_state *st, SDL_Window *win, int x, int y, int w, int h)
{
	char url[512], data_root[600];
	const char *pid;
	if (!st) return 0;
	pid = fs_faberlive_active_profile_id(st);
	snprintf(url, sizeof(url), "%s/?player=%s&suite=1", st->api_base_url, pid);
	snprintf(data_root, sizeof(data_root), "%s\\Suite\\FaberLive_data", st->suite_root);
	if (win32_webview_available() &&
		win32_webview_open(win, data_root, url, x, y, w, h, 0xFFF5A623UL, 0xFF0A101CUL, 0xFF070B12UL))
	{
		st->guide_open = 1;
		return 1;
	}
#ifdef _WIN32
	if (url_is_safe_http(url))
		ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#endif
	st->guide_open = 0;
	return 0;
}

void fs_faberlive_guide_resize(int x, int y, int w, int h, int visible)
{
	if (win32_webview_is_open())
		win32_webview_set_bounds(x, y, w, h, visible);
}

void fs_faberlive_guide_close(struct fs_faberlive_state *st)
{
	win32_webview_close();
	if (st) st->guide_open = 0;
}

int fs_faberlive_guide_is_open(void)
{
	return win32_webview_is_open();
}

void fs_faberlive_guide_go_back(void)
{
	win32_webview_go_back();
}

void fs_faberlive_guide_reload(void)
{
	win32_webview_reload();
}

int fs_faberlive_guide_is_loading(void)
{
	return win32_webview_is_loading();
}

void fs_faberlive_guide_open_external(const struct fs_faberlive_state *st)
{
	char url[1024] = "";
	win32_webview_get_url(url, (unsigned long)sizeof(url));
	if (!url[0] && st)
	{
		const char *pid = fs_faberlive_active_profile_id(st);
		snprintf(url, sizeof(url), "%s/?player=%s&suite=1",
			st->api_base_url[0] ? st->api_base_url : "https://halostats.cc", pid);
	}
#ifdef _WIN32
	if (url[0] && url_is_safe_http(url))
		ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#else
	(void)st;
#endif
}
