#include "fs_faberlive.h"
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
void win32_webview_close(void);
void win32_webview_update(void);
int win32_webview_is_open(void);
int win32_webview_poll_close_requested(void);

static const struct fs_chat_room_desc k_chat_rooms[FS_ROOM_COUNT] = {
	{ "global",          "#Global",          "ALL" },
	{ "faberce",         "#FaberCE",         "FABERCE" },
	{ "openforge",       "#OpenForge",       "FORGE" },
	{ "spv3",            "#SPV3",            "SPV3" },
	{ "stubbs",          "#Stubbs",          "STUBBS" },
	{ "xbox",            "#Original-Xbox",   "XBOX" },
	{ "opence",          "#OpenCE",          "OPENCE" },
	{ "content_evolved", "#Content-Evolved", "CEVOLVED" },
	{ "chupathingy",     "#ChupathingyCE",   "CHUPA" }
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
	if (!fp)
	{
		fp = fopen(legacy_path, "r");
	}
	if (fp)
	{
		char saved_id[24] = "", saved_key[40] = "";
		if (fscanf(fp, "%16[^:\r\n]:%32[^\r\n]", saved_id, saved_key) == 2 &&
			strlen(saved_id) >= 8 && strlen(saved_key) >= 16)
		{
			fclose(fp);
			snprintf(st->player_id, sizeof(st->player_id), "%s", saved_id);
			snprintf(st->stats_key, sizeof(st->stats_key), "%s", saved_key);
			/* Ensure canonical copy exists inside Suite\FaberLive_data */
			fp = fopen(id_path, "r");
			if (!fp)
			{
				fp = fopen(id_path, "w");
				if (fp)
				{
					fprintf(fp, "%s:%s\n", st->player_id, st->stats_key);
					fclose(fp);
				}
			}
			else
			{
				fclose(fp);
			}
		}
		else
		{
			fclose(fp);
		}
	}

	if (!st->player_id[0])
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
		fp = fopen(id_path, "w");
		if (fp)
		{
			fprintf(fp, "%s:%s\n", st->player_id, st->stats_key);
			fclose(fp);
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
	if (slash) snprintf(base_path, bp_cap, "%s", slash);
	if (!host_a[0]) return 0;
	MultiByteToWideChar(CP_UTF8, 0, host_a, -1, host, (int)host_cap);
	return 1;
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

	ses = WinHttpOpen(L"FaberSuite/2.29.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 4000, 6000, 8000);
	con = WinHttpConnect(ses, whost, port, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	if (is_https) flags |= WINHTTP_FLAG_SECURE;
	req = WinHttpOpenRequest(con, wmethod, wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
	if (!req) { WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return 0; }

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

static void build_signed_social_headers(const struct fs_faberlive_state *st, const char *body, char *out_hdrs, size_t cap)
{
	unsigned char body_dig[32], sk[64], pk[32], ed_sig[64];
	char enroll_hex[65], body_hash_hex[65], sig_hex[65], pub_str[80], ed_sig_hex[129], canonical[512];
	long ts = (long)time(NULL);
	const char *b = body ? body : "";

	derive_wire_auth_secret(st->stats_key, enroll_hex);
	derive_ed25519_keypair(st->stats_key, sk, pk, pub_str);
	sha256_bytes(b, strlen(b), body_dig);
	bytes_to_hex(body_dig, 32, body_hash_hex, 0);
	snprintf(canonical, sizeof(canonical), "POST\n/api/social\n%ld\n%s\n%s", ts, st->player_id, body_hash_hex);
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
				f = jsmn_skip(t, val);
			}
			cnt++;
		}
	}
	*out_cnt = cnt;
}

static void apply_profile_json(struct fs_faberlive_state *st, const char *json)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, pairs;
	if (!json || !json[0]) return;
	toks = (jsmntok_t *)calloc(1024, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 1024);
	if (r < 1 || toks[0].type != JSMN_OBJECT) { free(toks); return; }

	i = 1;
	for (pairs = 0; pairs < toks[0].size && i < r; pairs++)
	{
		int val = i + 1;
		if (jsmn_eq(json, &toks[i], "profile") && toks[val].type == JSMN_OBJECT)
		{
			int f = val + 1, fp;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			for (fp = 0; fp < toks[val].size; fp++)
			{
				int v = f + 1;
				if (jsmn_eq(json, &toks[f], "career_xp")) st->stats.career_xp = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "mcc_tour")) st->stats.mcc_tour = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "mcc_rank")) st->stats.mcc_rank = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "total_matches")) st->stats.total_matches = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "total_assists")) st->stats.total_assists = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "best_spree")) st->stats.best_spree = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "ranked_wins")) st->stats.ranked_wins = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "ranked_losses")) st->stats.ranked_losses = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "ranked_points")) st->stats.ranked_points = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "total_medals")) st->stats.total_medals = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievements_unlocked")) st->stats.achievements_unlocked = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievement_score"))
				{
					int sc = (int)jsmn_tolong(json, &toks[v]);
					if (sc > st->stats.combined_gamerscore) st->stats.combined_gamerscore = sc;
					st->stats.games[0].gamerscore = sc;
				}
				else if (jsmn_eq(json, &toks[f], "total_seconds")) st->stats.total_seconds = jsmn_tolong(json, &toks[v]);
				f = jsmn_skip(toks, v);
			}
			st->stats.loaded = 1;
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
		}
		i = jsmn_skip(toks, val);
	}
	free(toks);
}

static void apply_stats_json(struct fs_faberlive_state *st, const char *json)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, pairs;
	if (!json || !json[0]) return;
	toks = (jsmntok_t *)calloc(2048, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, json, strlen(json), toks, 2048);
	if (r < 1 || toks[0].type != JSMN_OBJECT) { free(toks); return; }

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
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			for (fp = 0; fp < toks[obj_base].size; fp++)
			{
				int v = f + 1;
				if (jsmn_eq(json, &toks[f], "combined_gamerscore"))
					st->stats.combined_gamerscore = (int)jsmn_tolong(json, &toks[v]);
				else if (jsmn_eq(json, &toks[f], "achievement_score") && st->stats.combined_gamerscore == 0)
					st->stats.combined_gamerscore = (int)jsmn_tolong(json, &toks[v]);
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
			st->stats.loaded = 1;
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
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
	struct fs_friend_entry tmp_fr[FS_MAX_FRIENDS], tmp_on[FS_MAX_FRIENDS];
	struct fs_friend_request tmp_rq[FS_MAX_REQUESTS];
	int tmp_fr_n = 0, tmp_on_n = 0, tmp_rq_n = 0;
	struct fs_chat_entry tmp_msg[FS_MAX_CHAT_MSGS];
	int tmp_msg_n = 0;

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
		i = jsmn_skip(toks, val);
	}

	EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	st->online_count = online_cnt;
	st->friend_count = tmp_fr_n;
	memcpy(st->friends, tmp_fr, sizeof(tmp_fr));
	st->request_count = tmp_rq_n;
	memcpy(st->requests, tmp_rq, sizeof(tmp_rq));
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
	st->chat_dirty = 1;
	snprintf(st->status_banner, sizeof(st->status_banner), "FaberLive connected (%d online)", online_cnt);
	LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	free(toks);
}

static DWORD WINAPI worker_proc(LPVOID param)
{
	struct fs_faberlive_state *st = (struct fs_faberlive_state *)param;
	char *resp = (char *)malloc(131072);
	while (!InterlockedCompareExchange(&st->stop_flag, 0, 0))
	{
		WaitForSingleObject((HANDLE)st->worker_event, 2000);
		if (InterlockedCompareExchange(&st->stop_flag, 0, 0))
			break;

		if (InterlockedExchange(&st->req_heartbeat, 0))
		{
			char ag[32], gd[64], gt[64], act[128], body[512], hdrs[1024];
			int is_ext, pmode;
			const char *pstr;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			json_escape(st->active_game[0] ? st->active_game : "fabersuite", ag, sizeof(ag));
			json_escape(st->game_detail[0] ? st->game_detail : "In FaberSuite Hub", gd, sizeof(gd));
			json_escape(st->gamertag, gt, sizeof(gt));
			is_ext = st->is_external;
			pmode = st->presence_mode;
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			pstr = (pmode == FS_PRES_AWAY) ? "away" : (pmode == FS_PRES_OFFLINE ? "offline" : "online");
			if (is_ext)
				snprintf(act, sizeof(act), "Playing %s (External - No Stat Scoring)", gd);
			else
				snprintf(act, sizeof(act), "%s", gd);

			snprintf(body, sizeof(body),
				"{\"action\":\"heartbeat\",\"player_id\":\"%s\",\"gamertag\":\"%s\","
				"\"friend_code\":\"%s\",\"activity\":\"%s\",\"active_game\":\"%s\","
				"\"game_detail\":\"%s\",\"status\":\"%s\"}",
				st->player_id, gt, st->friend_code, act, ag, gd, pstr);
			build_signed_social_headers(st, body, hdrs, sizeof(hdrs));
			faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0);
		}

		if (InterlockedExchange(&st->req_send_chat, 0))
		{
			char rslug[32], gt[64], msg_raw[200], msg_esc[384], body[768], hdrs[1024];
			int ch;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(rslug, sizeof(rslug), "%s", st->pending_chat_room[0] ? st->pending_chat_room : "global");
			snprintf(msg_raw, sizeof(msg_raw), "%s", st->pending_chat_text);
			json_escape(st->gamertag, gt, sizeof(gt));
			st->pending_chat_text[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			if (msg_raw[0])
			{
				json_escape(msg_raw, msg_esc, sizeof(msg_esc));
				ch = (strcmp(rslug, "global") == 0) ? 0 : 5;
				snprintf(body, sizeof(body),
					"{\"action\":\"chat_send\",\"player_id\":\"%s\",\"gamertag\":\"%s\","
					"\"channel\":%d,\"room\":\"%s\",\"body\":\"%s\"}",
					st->player_id, gt, ch, rslug, msg_esc);
				build_signed_social_headers(st, body, hdrs, sizeof(hdrs));
				if (faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_friend_add, 0))
		{
			char tgt[64], tgt_esc[128], gt[64], body[384], hdrs[1024];
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(tgt, sizeof(tgt), "%s", st->pending_friend_target);
			json_escape(st->gamertag, gt, sizeof(gt));
			st->pending_friend_target[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			if (tgt[0])
			{
				json_escape(tgt, tgt_esc, sizeof(tgt_esc));
				snprintf(body, sizeof(body),
					"{\"action\":\"friend_request\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"target\":\"%s\"}",
					st->player_id, gt, tgt_esc);
				build_signed_social_headers(st, body, hdrs, sizeof(hdrs));
				if (faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_friend_resp, 0))
		{
			char fid[32], gt[64], body[320], hdrs[1024];
			int acc;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(fid, sizeof(fid), "%s", st->pending_resp_from);
			acc = st->pending_resp_accept;
			json_escape(st->gamertag, gt, sizeof(gt));
			st->pending_resp_from[0] = '\0';
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);

			if (fid[0])
			{
				snprintf(body, sizeof(body),
					"{\"action\":\"friend_respond\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"from_id\":\"%s\",\"accept\":%s}",
					st->player_id, gt, fid, acc ? "true" : "false");
				build_signed_social_headers(st, body, hdrs, sizeof(hdrs));
				if (faberlive_http_request(st->api_base_url, "POST", "/api/social", hdrs, body, resp, resp ? 4096 : 0))
					InterlockedExchange(&st->req_poll, 1);
			}
		}

		if (InterlockedExchange(&st->req_poll, 0))
		{
			char q[256], room_slug[32];
			int rm;
			EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			rm = st->selected_room;
			LeaveCriticalSection((CRITICAL_SECTION *)st->worker_lock);
			snprintf(room_slug, sizeof(room_slug), "%s", fs_faberlive_room_get(rm)->slug);
			snprintf(q, sizeof(q), "/api/social?action=poll&player_id=%s&room=%s&since=0", st->player_id, room_slug);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, NULL, NULL, resp, 131072))
				apply_poll_json(st, resp);
		}

		if (InterlockedExchange(&st->req_profile_stats, 0))
		{
			char q[256];
			snprintf(q, sizeof(q), "/api/social?action=profile&target_id=%s", st->player_id);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, NULL, NULL, resp, 131072))
				apply_profile_json(st, resp);
			snprintf(q, sizeof(q), "/api/stats?player=%s", st->player_id);
			if (resp && faberlive_http_request(st->api_base_url, "GET", q, NULL, NULL, resp, 131072))
				apply_stats_json(st, resp);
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
		(api_base_url && api_base_url[0]) ? api_base_url : "https://halostats.cc");
	snprintf(st->active_game, sizeof(st->active_game), "fabersuite");
	snprintf(st->game_detail, sizeof(st->game_detail), "In FaberSuite Hub");
	snprintf(st->status_banner, sizeof(st->status_banner), "FaberLive connecting...");
	init_default_stats(st);
	load_or_create_identity(st);
#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		InitializeCriticalSection(cs);
		st->worker_lock = cs;
		st->worker_event = (void *)CreateEventA(NULL, FALSE, TRUE, NULL);
		st->req_heartbeat = 1;
		st->req_poll = 1;
		st->req_profile_stats = 1;
		st->worker_thread = (void *)CreateThread(NULL, 0, worker_proc, st, 0, NULL);
	}
#endif
	return 1;
}

void fs_faberlive_shutdown(struct fs_faberlive_state *st)
{
	if (!st) return;
	fs_faberlive_guide_close(st);
#ifdef _WIN32
	InterlockedExchange(&st->stop_flag, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	if (st->worker_thread)
	{
		WaitForSingleObject((HANDLE)st->worker_thread, 2500);
		CloseHandle((HANDLE)st->worker_thread);
		st->worker_thread = NULL;
	}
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
	snprintf(st->active_game, sizeof(st->active_game), "%s", (active_game && active_game[0]) ? active_game : "fabersuite");
	snprintf(st->game_detail, sizeof(st->game_detail), "%s", (detail && detail[0]) ? detail : "In FaberSuite Hub");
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

void fs_faberlive_refresh_stats_async(struct fs_faberlive_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->req_profile_stats, 1);
	if (st->worker_event) SetEvent((HANDLE)st->worker_event);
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

void fs_faberlive_friend_add(struct fs_faberlive_state *st, const char *target)
{
	if (!st || !target || !target[0]) return;
#ifdef _WIN32
	if (st->worker_lock) EnterCriticalSection((CRITICAL_SECTION *)st->worker_lock);
	snprintf(st->pending_friend_target, sizeof(st->pending_friend_target), "%s", target);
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
		InterlockedExchange(&st->req_heartbeat, 1);
		if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	}
	if (now_ms - st->last_poll_ms >= 10000UL)
	{
		st->last_poll_ms = now_ms;
		InterlockedExchange(&st->req_poll, 1);
		if (st->worker_event) SetEvent((HANDLE)st->worker_event);
	}
#else
	(void)now_ms;
#endif
}

int fs_faberlive_guide_open(struct fs_faberlive_state *st, SDL_Window *win, int x, int y, int w, int h)
{
	char url[512], data_root[600];
	if (!st) return 0;
	snprintf(url, sizeof(url), "%s/?player=%s&suite=1", st->api_base_url, st->player_id);
	snprintf(data_root, sizeof(data_root), "%s\\Suite\\FaberLive_data", st->suite_root);
	if (win32_webview_available() &&
		win32_webview_open(win, data_root, url, x, y, w, h, 0xFFF5A623UL, 0xFF0A101CUL, 0xFF070B12UL))
	{
		st->guide_open = 1;
		return 1;
	}
#ifdef _WIN32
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
