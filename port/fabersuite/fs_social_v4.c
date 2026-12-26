#include "fs_social_v4.h"
#include "fs_hub_chrome.h"
#include "fs_voice.h"
#include "shared_forge_packs.h"
#include "sha256.h"
#include "monocypher-ed25519.h"

#define JSMN_STATIC
#include "jsmn.h"

#include <ctype.h>
#include <math.h>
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
#endif

static int v4_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static float v4_scale(float w, float h)
{
	float sx = w / 920.0f;
	float sy = h / 560.0f;
	float s = (sx < sy) ? sx : sy;
	float sc = s < 0.85f ? 0.85f : (s > 1.75f ? 1.75f : s);
	if (fs_hub_is_big_picture_scale())
	{
		sc *= 1.10f;
		if (sc > 1.95f) sc = 1.95f;
	}
	return sc;
}

static int v4_px(float pt, float s)
{
	int v = (int)floorf(pt * 1.14f * s + 0.5f);
	int fl = fs_hub_is_big_picture_scale() ? 15 : 13;
	return v < fl ? fl : v;
}

static void v4_json_esc(const char *src, char *dst, size_t cap)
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

/* Crypto and WinHTTP helpers. */

static void v4_bytes_to_hex(const unsigned char *in, size_t n, char *out)
{
	static const char *tbl = "0123456789abcdef";
	size_t i;
	for (i = 0; i < n; i++)
	{
		out[i * 2] = tbl[(in[i] >> 4) & 0xF];
		out[i * 2 + 1] = tbl[in[i] & 0xF];
	}
	out[n * 2] = '\0';
}

static void v4_sha256(const void *data, size_t len, unsigned char out[32])
{
	struct sha256 ctx;
	sha256_begin(&ctx);
	sha256_add(&ctx, data, (int)len);
	sha256_end(&ctx, out);
}

static void v4_hmac_sha256_hex(const char *key, size_t key_len, const unsigned char *msg, size_t msg_len, char out_hex[65])
{
	unsigned char k_pad[64], i_pad[64], o_pad[64], i_dig[32], f_dig[32];
	struct sha256 ctx;
	size_t i;
	memset(k_pad, 0, sizeof(k_pad));
	if (key_len > 64) v4_sha256(key, key_len, k_pad);
	else memcpy(k_pad, key, key_len);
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
	v4_bytes_to_hex(f_dig, 32, out_hex);
}

static int v4_ascii_ci_prefix(const char *s, const char *prefix)
{
	size_t i;
	if (!s || !prefix) return 0;
	for (i = 0; prefix[i]; i++)
	{
		char a = s[i];
		char b = prefix[i];
		if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
		if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
		if (a != b) return 0;
	}
	return 1;
}

static int v4_url_is_safe_http(const char *url)
{
	if (!url || !url[0]) return 0;
	if (v4_ascii_ci_prefix(url, "https://"))
	{
		char c = url[8];
		return (c != '\0' && c != '/' && c != '?' && c != '#' && c != ' ' && c != '\t') ? 1 : 0;
	}
	if (v4_ascii_ci_prefix(url, "http://127.0.0.1") &&
		(url[16] == '\0' || url[16] == '/' || url[16] == ':'))
		return 1;
	if (v4_ascii_ci_prefix(url, "http://localhost") &&
		(url[16] == '\0' || url[16] == '/' || url[16] == ':'))
		return 1;
	return 0;
}

#ifdef _WIN32
static int v4_parse_base_url(const char *url, wchar_t *host, size_t host_cap, INTERNET_PORT *port, int *is_https, char *base_path, size_t bp_cap)
{
	const char *p = (url && url[0]) ? url : "https://halostats.cc";
	const char *slash, *colon;
	char host_a[128] = "";
	size_t hlen;

	*is_https = 1;
	*port = INTERNET_DEFAULT_HTTPS_PORT;
	base_path[0] = '\0';
	if (strncmp(p, "https://", 8) == 0) p += 8;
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

static void v4_build_signed_headers(const struct fs_faberlive_state *live, const char *method, const char *path_and_query, const char *body, char *out_hdrs, size_t cap)
{
	if (live && live->account_signed_in && live->session_token[0])
	{
		snprintf(out_hdrs, cap,
			"Content-Type: application/json; charset=utf-8\r\n"
			"Authorization: Bearer %s\r\n",
			live->session_token);
		return;
	}
	if (!live || !live->player_id[0])
	{
		snprintf(out_hdrs, cap, "Content-Type: application/json; charset=utf-8\r\n");
		return;
	}
	{
		char api_path[128], pre[96], enroll_hex[65], body_hash_hex[65], sig_hex[65], pub_str[80], ed_sig_hex[129], canonical[512];
		unsigned char dig[32], seed[32], seed_cp[32], sk[64], pk[32], ed_sig[64];
		const char *q;
		const char *b = body ? body : "";
		const char *m = (method && method[0]) ? method : "POST";
		long ts = (long)time(NULL);
		const char *skey = live->stats_key[0] ? live->stats_key : "0";

		snprintf(api_path, sizeof(api_path), "%s", path_and_query ? path_and_query : "/api/lobbies");
		q = strchr(api_path, '?');
		if (q) api_path[q - api_path] = '\0';

		snprintf(pre, sizeof(pre), "faber_auth_v1:%s", skey);
		v4_sha256(pre, strlen(pre), dig);
		v4_bytes_to_hex(dig, 32, enroll_hex);

		snprintf(pre, sizeof(pre), "faber_ed25519_v1:%s", skey);
		v4_sha256(pre, strlen(pre), seed);
		memcpy(seed_cp, seed, 32);
		crypto_ed25519_key_pair(sk, pk, seed_cp);
		memset(seed, 0, 32);
		v4_bytes_to_hex(pk, 32, canonical);
		snprintf(pub_str, sizeof(pub_str), "ed25519:%s", canonical);

		v4_sha256(b, strlen(b), dig);
		v4_bytes_to_hex(dig, 32, body_hash_hex);
		snprintf(canonical, sizeof(canonical), "%s\n%s\n%ld\n%s\n%s", m, api_path, ts, live->player_id, body_hash_hex);
		v4_hmac_sha256_hex(enroll_hex, strlen(enroll_hex), (const unsigned char *)canonical, strlen(canonical), sig_hex);
		crypto_ed25519_sign(ed_sig, sk, (const unsigned char *)canonical, strlen(canonical));
		memset(sk, 0, sizeof(sk));
		v4_bytes_to_hex(ed_sig, 64, ed_sig_hex);

		snprintf(out_hdrs, cap,
			"Content-Type: application/json; charset=utf-8\r\n"
			"X-Faber-Player: %s\r\n"
			"X-Faber-Ts: %ld\r\n"
			"X-Faber-Enroll: %s\r\n"
			"X-Faber-Sig: %s\r\n"
			"X-Faber-PubKey: %s\r\n"
			"X-Faber-EdSig: %s\r\n",
			live->player_id, ts, enroll_hex, sig_hex, pub_str, ed_sig_hex);
	}
}
#endif

int fs_v4_http_req(
	const char *api_base_url,
	const struct fs_faberlive_state *live,
	const char *method,
	const char *path,
	const char *body,
	char *out_buf,
	size_t out_cap)
{
#ifdef _WIN32
	wchar_t whost[128], wmethod[16], wpath[512], whdrs[1024];
	char base_path[128], full_path[512], hdrs[1024];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1;
	HINTERNET ses = NULL, con = NULL, req = NULL;
	DWORD flags = 0, blen = body ? (DWORD)strlen(body) : 0, total = 0;
	BOOL ok;

	if (!v4_parse_base_url(api_base_url, whost, 128, &port, &is_https, base_path, sizeof(base_path)))
		return 0;
	snprintf(full_path, sizeof(full_path), "%s%s", base_path, path ? path : "/");
	MultiByteToWideChar(CP_UTF8, 0, method ? method : "GET", -1, wmethod, 16);
	MultiByteToWideChar(CP_UTF8, 0, full_path, -1, wpath, 512);

	if (live && live->session_token[0] && live->account_signed_in)
		snprintf(hdrs, sizeof(hdrs), "Authorization: Bearer %s\r\n", live->session_token);
	else if (method && strcmp(method, "POST") == 0)
		v4_build_signed_headers(live, "POST", path, body, hdrs, sizeof(hdrs));
	else if (live && live->player_id[0] && path && strncmp(path, "/api/party", 10) == 0)
		v4_build_signed_headers(live, "GET", "/api/party", "", hdrs, sizeof(hdrs));
	else if (live && live->session_token[0])
		snprintf(hdrs, sizeof(hdrs), "Authorization: Bearer %s\r\n", live->session_token);
	else
		hdrs[0] = '\0';
	if (hdrs[0]) MultiByteToWideChar(CP_UTF8, 0, hdrs, -1, whdrs, 1024);

	ses = WinHttpOpen(L"FaberOnline/4.4.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) return 0;
	WinHttpSetTimeouts(ses, 4000, 4000, 8000, 8000);
	con = WinHttpConnect(ses, whost, port, 0);
	if (!con) { WinHttpCloseHandle(ses); return 0; }
	if (is_https) flags |= WINHTTP_FLAG_SECURE;
	req = WinHttpOpenRequest(con, wmethod, wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
	if (!req) { WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return 0; }
	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
		WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
	}

	ok = WinHttpSendRequest(req,
		hdrs[0] ? whdrs : WINHTTP_NO_ADDITIONAL_HEADERS,
		hdrs[0] ? (DWORD)-1L : 0,
		(LPVOID)body, blen, blen, 0);
	if (ok) ok = WinHttpReceiveResponse(req, NULL);
	if (ok && out_buf && out_cap > 1)
	{
		DWORD avail = 0;
		while (WinHttpQueryDataAvailable(req, &avail) && avail > 0 && total + 1 < (DWORD)out_cap)
		{
			DWORD want = avail, got = 0;
			if (total + want >= (DWORD)out_cap) want = (DWORD)out_cap - 1 - total;
			if (!WinHttpReadData(req, out_buf + total, want, &got) || got == 0) break;
			total += got;
		}
		out_buf[total] = '\0';
	}
	WinHttpCloseHandle(req);
	WinHttpCloseHandle(con);
	WinHttpCloseHandle(ses);
	return ok ? 1 : 0;
#else
	(void)api_base_url; (void)live; (void)method; (void)path; (void)body; (void)out_buf; (void)out_cap;
	return 0;
#endif
}

int fs_v4_json_find_str(const char *src, const char *end, const char *key, char *out, size_t cap)
{
	char pat[64];
	const char *p, *q;
	size_t i = 0;
	if (!src || !key || !out || cap == 0) return 0;
	out[0] = '\0';
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = src;
	while ((p = strstr(p, pat)) != NULL && (!end || p < end))
	{
		p += strlen(pat);
		while ((!end || p < end) && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
		if ((!end || p < end) && *p == ':')
		{
			p++;
			while ((!end || p < end) && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
			if ((!end || p < end) && *p == '"')
			{
				q = p + 1;
				while (*q && (!end || q < end) && *q != '"')
				{
					char c = *q++;
					if (c == '\\' && *q && (!end || q < end)) c = *q++;
					if (i + 1 < cap) out[i++] = c;
				}
				out[i] = '\0';
				return 1;
			}
		}
	}
	return 0;
}

int fs_v4_json_find_int(const char *src, const char *end, const char *key, int *out_val)
{
	char pat[64];
	const char *p;
	if (!src || !key || !out_val) return 0;
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = src;
	while ((p = strstr(p, pat)) != NULL && (!end || p < end))
	{
		p += strlen(pat);
		while ((!end || p < end) && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
		if ((!end || p < end) && *p == ':')
		{
			p++;
			while ((!end || p < end) && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
			if ((!end || p < end) && (*p == '-' || isdigit((unsigned char)*p)))
			{
				*out_val = atoi(p);
				return 1;
			}
			if ((!end || p < end) && strncmp(p, "true", 4) == 0) { *out_val = 1; return 1; }
			if ((!end || p < end) && strncmp(p, "false", 5) == 0) { *out_val = 0; return 1; }
		}
	}
	return 0;
}

/* JSON response parsing helpers. */

static int v4_jsmn_eq(const char *js, const jsmntok_t *tok, const char *s)
{
	size_t len = strlen(s);
	return tok->type == JSMN_STRING && (size_t)(tok->end - tok->start) == len &&
		strncmp(js + tok->start, s, len) == 0;
}

static int v4_jsmn_skip(const jsmntok_t *t, int i)
{
	int j, k;
	if (t[i].type == JSMN_OBJECT)
	{
		j = i + 1;
		for (k = 0; k < t[i].size; k++) { j = v4_jsmn_skip(t, j); j = v4_jsmn_skip(t, j); }
		return j;
	}
	if (t[i].type == JSMN_ARRAY)
	{
		j = i + 1;
		for (k = 0; k < t[i].size; k++) j = v4_jsmn_skip(t, j);
		return j;
	}
	return i + 1;
}

static void v4_tok_str(const char *js, const jsmntok_t *t, char *out, size_t cap)
{
	int n;
	if (!out || cap == 0) return;
	n = t->end - t->start;
	if (n < 0) n = 0;
	if ((size_t)n >= cap) n = (int)cap - 1;
	memcpy(out, js + t->start, (size_t)n);
	out[n] = '\0';
}

static int v4_tok_int(const char *js, const jsmntok_t *t)
{
	char buf[32];
	v4_tok_str(js, t, buf, sizeof(buf));
	if (strcmp(buf, "true") == 0) return 1;
	if (strcmp(buf, "false") == 0) return 0;
	return atoi(buf);
}

static void v4_parse_lobbies_json(struct fs_social_v4_state *v4, const char *js)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i;
	struct fs_lobby_entry tmp_lby[FS_MAX_LOBBIES];
	struct fs_lfg_entry tmp_lfg[FS_MAX_LFG];
	int lby_n = 0, lfg_n = 0;

	toks = (jsmntok_t *)calloc(1024, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, js, strlen(js), toks, 1024);
	if (r < 1 || toks[0].type != JSMN_OBJECT) { free(toks); return; }

	memset(tmp_lby, 0, sizeof(tmp_lby));
	memset(tmp_lfg, 0, sizeof(tmp_lfg));

	for (i = 1; i < r;)
	{
		if (v4_jsmn_eq(js, &toks[i], "lobbies") && toks[i + 1].type == JSMN_ARRAY)
		{
			int arr = i + 1, k, cur = arr + 1;
			for (k = 0; k < toks[arr].size && lby_n < FS_MAX_LOBBIES; k++)
			{
				if (toks[cur].type == JSMN_OBJECT)
				{
					struct fs_lobby_entry *e = &tmp_lby[lby_n++];
					int m, f = cur + 1;
					e->max_players = 16;
					e->players = 1;
					e->ping_ms = 34;
					for (m = 0; m < toks[cur].size; m++)
					{
						if (v4_jsmn_eq(js, &toks[f], "lobby_id")) v4_tok_str(js, &toks[f + 1], e->lobby_id, sizeof(e->lobby_id));
						else if (v4_jsmn_eq(js, &toks[f], "host_player_id")) v4_tok_str(js, &toks[f + 1], e->host_player_id, sizeof(e->host_player_id));
						else if (v4_jsmn_eq(js, &toks[f], "host_gamertag")) v4_tok_str(js, &toks[f + 1], e->host_gamertag, sizeof(e->host_gamertag));
						else if (v4_jsmn_eq(js, &toks[f], "edition")) v4_tok_str(js, &toks[f + 1], e->edition, sizeof(e->edition));
						else if (v4_jsmn_eq(js, &toks[f], "title")) v4_tok_str(js, &toks[f + 1], e->title, sizeof(e->title));
						else if (v4_jsmn_eq(js, &toks[f], "map_name")) v4_tok_str(js, &toks[f + 1], e->map_name, sizeof(e->map_name));
						else if (v4_jsmn_eq(js, &toks[f], "gametype")) v4_tok_str(js, &toks[f + 1], e->gametype, sizeof(e->gametype));
						else if (v4_jsmn_eq(js, &toks[f], "region")) v4_tok_str(js, &toks[f + 1], e->region, sizeof(e->region));
						else if (v4_jsmn_eq(js, &toks[f], "connect_token")) v4_tok_str(js, &toks[f + 1], e->connect_token, sizeof(e->connect_token));
						else if (v4_jsmn_eq(js, &toks[f], "nat_mode")) v4_tok_str(js, &toks[f + 1], e->nat_mode, sizeof(e->nat_mode));
						else if (v4_jsmn_eq(js, &toks[f], "lobby_code")) v4_tok_str(js, &toks[f + 1], e->lobby_code, sizeof(e->lobby_code));
						else if (v4_jsmn_eq(js, &toks[f], "mythic_dlc")) e->mythic_dlc = v4_tok_int(js, &toks[f + 1]);
						else if (v4_jsmn_eq(js, &toks[f], "players")) e->players = v4_tok_int(js, &toks[f + 1]);
						else if (v4_jsmn_eq(js, &toks[f], "max_players")) e->max_players = v4_tok_int(js, &toks[f + 1]);
						else if (v4_jsmn_eq(js, &toks[f], "required_packs") && toks[f + 1].type == JSMN_ARRAY)
						{
							int pk, pc = f + 2;
							for (pk = 0; pk < toks[f + 1].size && e->required_pack_count < 8; pk++)
							{
								v4_tok_str(js, &toks[pc], e->required_packs[e->required_pack_count++], 48);
								pc = v4_jsmn_skip(toks, pc);
							}
						}
						f = v4_jsmn_skip(toks, f + 1);
					}
				}
				cur = v4_jsmn_skip(toks, cur);
			}
			i = v4_jsmn_skip(toks, i + 1);
		}
		else if (v4_jsmn_eq(js, &toks[i], "lfg") && toks[i + 1].type == JSMN_ARRAY)
		{
			int arr = i + 1, k, cur = arr + 1;
			for (k = 0; k < toks[arr].size && lfg_n < FS_MAX_LFG; k++)
			{
				if (toks[cur].type == JSMN_OBJECT)
				{
					struct fs_lfg_entry *b = &tmp_lfg[lfg_n++];
					int m, f = cur + 1;
					for (m = 0; m < toks[cur].size; m++)
					{
						if (v4_jsmn_eq(js, &toks[f], "beacon_id")) v4_tok_str(js, &toks[f + 1], b->beacon_id, sizeof(b->beacon_id));
						else if (v4_jsmn_eq(js, &toks[f], "player_id")) v4_tok_str(js, &toks[f + 1], b->player_id, sizeof(b->player_id));
						else if (v4_jsmn_eq(js, &toks[f], "gamertag")) v4_tok_str(js, &toks[f + 1], b->gamertag, sizeof(b->gamertag));
						else if (v4_jsmn_eq(js, &toks[f], "edition")) v4_tok_str(js, &toks[f + 1], b->edition, sizeof(b->edition));
						else if (v4_jsmn_eq(js, &toks[f], "message")) v4_tok_str(js, &toks[f + 1], b->message, sizeof(b->message));
						else if (v4_jsmn_eq(js, &toks[f], "slots_needed")) b->slots_needed = v4_tok_int(js, &toks[f + 1]);
						f = v4_jsmn_skip(toks, f + 1);
					}
				}
				cur = v4_jsmn_skip(toks, cur);
			}
			i = v4_jsmn_skip(toks, i + 1);
		}
		else
		{
			i = v4_jsmn_skip(toks, i + 1);
		}
	}

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	v4->lobby_count = lby_n;
	if (lby_n > 0) memcpy(v4->lobbies, tmp_lby, (size_t)lby_n * sizeof(tmp_lby[0]));
	v4->lfg_count = lfg_n;
	if (lfg_n > 0) memcpy(v4->lfg, tmp_lfg, (size_t)lfg_n * sizeof(tmp_lfg[0]));
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	free(toks);
}

static void v4_parse_party_json(struct fs_social_v4_state *v4, const char *js, const char *self_pid)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i;
	char pid_out[48] = "", lead_out[24] = "", ed_out[24] = "", tok_out[240] = "", vkey_out[68] = "";
	int nonce_out = 0;
	char req_packs_out[8][48];
	int req_pack_n = 0;
	struct fs_party_member mems[FS_MAX_PARTY];
	int mem_n = 0;

	toks = (jsmntok_t *)calloc(384, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, js, strlen(js), toks, 384);
	if (r < 1 || toks[0].type != JSMN_OBJECT) { free(toks); return; }

	memset(mems, 0, sizeof(mems));
	memset(req_packs_out, 0, sizeof(req_packs_out));
	for (i = 1; i < r;)
	{
		if (v4_jsmn_eq(js, &toks[i], "party") && toks[i + 1].type == JSMN_OBJECT)
		{
			int po = i + 1, m, f = po + 1;
			for (m = 0; m < toks[po].size; m++)
			{
				if (v4_jsmn_eq(js, &toks[f], "party_id")) v4_tok_str(js, &toks[f + 1], pid_out, sizeof(pid_out));
				else if (v4_jsmn_eq(js, &toks[f], "leader_player_id")) v4_tok_str(js, &toks[f + 1], lead_out, sizeof(lead_out));
				else if (v4_jsmn_eq(js, &toks[f], "target_edition")) v4_tok_str(js, &toks[f + 1], ed_out, sizeof(ed_out));
				else if (v4_jsmn_eq(js, &toks[f], "join_token")) v4_tok_str(js, &toks[f + 1], tok_out, sizeof(tok_out));
				else if (v4_jsmn_eq(js, &toks[f], "voice_key_hex")) v4_tok_str(js, &toks[f + 1], vkey_out, sizeof(vkey_out));
				else if (v4_jsmn_eq(js, &toks[f], "launch_nonce")) nonce_out = v4_tok_int(js, &toks[f + 1]);
				else if (v4_jsmn_eq(js, &toks[f], "required_packs") && toks[f + 1].type == JSMN_ARRAY)
				{
					int pk, pc = f + 2;
					for (pk = 0; pk < toks[f + 1].size && req_pack_n < 8; pk++)
					{
						v4_tok_str(js, &toks[pc], req_packs_out[req_pack_n++], 48);
						pc = v4_jsmn_skip(toks, pc);
					}
				}
				else if (v4_jsmn_eq(js, &toks[f], "members") && toks[f + 1].type == JSMN_ARRAY)
				{
					int arr = f + 1, k, cur = arr + 1;
					for (k = 0; k < toks[arr].size && mem_n < FS_MAX_PARTY; k++)
					{
						if (toks[cur].type == JSMN_OBJECT)
						{
							struct fs_party_member *pm = &mems[mem_n++];
							int mm, ff = cur + 1;
							for (mm = 0; mm < toks[cur].size; mm++)
							{
								if (v4_jsmn_eq(js, &toks[ff], "player_id")) v4_tok_str(js, &toks[ff + 1], pm->player_id, sizeof(pm->player_id));
								else if (v4_jsmn_eq(js, &toks[ff], "gamertag")) v4_tok_str(js, &toks[ff + 1], pm->gamertag, sizeof(pm->gamertag));
								else if (v4_jsmn_eq(js, &toks[ff], "nameplate")) pm->nameplate = v4_tok_int(js, &toks[ff + 1]);
								else if (v4_jsmn_eq(js, &toks[ff], "emblem_fg")) pm->emblem_fg = v4_tok_int(js, &toks[ff + 1]);
								else if (v4_jsmn_eq(js, &toks[ff], "emblem_bg")) pm->emblem_bg = v4_tok_int(js, &toks[ff + 1]);
								else if (v4_jsmn_eq(js, &toks[ff], "ready")) pm->ready = v4_tok_int(js, &toks[ff + 1]);
								else if (v4_jsmn_eq(js, &toks[ff], "voice_ep")) v4_tok_str(js, &toks[ff + 1], pm->voice_ep, sizeof(pm->voice_ep));
								else if (v4_jsmn_eq(js, &toks[ff], "voice_lan_ep")) v4_tok_str(js, &toks[ff + 1], pm->voice_lan_ep, sizeof(pm->voice_lan_ep));
								else if (v4_jsmn_eq(js, &toks[ff], "voice_muted")) pm->voice_muted = v4_tok_int(js, &toks[ff + 1]);
								ff = v4_jsmn_skip(toks, ff + 1);
							}
						}
						cur = v4_jsmn_skip(toks, cur);
					}
				}
				f = v4_jsmn_skip(toks, f + 1);
			}
			i = v4_jsmn_skip(toks, i + 1);
		}
		else i = v4_jsmn_skip(toks, i + 1);
	}

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	snprintf(v4->party_id, sizeof(v4->party_id), "%s", pid_out);
	snprintf(v4->party_leader_id, sizeof(v4->party_leader_id), "%s", lead_out);
	snprintf(v4->party_target_edition, sizeof(v4->party_target_edition), "%s", ed_out);
	snprintf(v4->party_join_token, sizeof(v4->party_join_token), "%s", tok_out);
	snprintf(v4->party_voice_key_hex, sizeof(v4->party_voice_key_hex), "%s", vkey_out);
	v4->party_required_pack_count = req_pack_n;
	if (req_pack_n > 0) memcpy(v4->party_required_packs, req_packs_out, (size_t)req_pack_n * sizeof(req_packs_out[0]));
	v4->party_member_count = mem_n;
	if (mem_n > 0) memcpy(v4->party_members, mems, (size_t)mem_n * sizeof(mems[0]));
	if (!v4->launch_nonce_initialized)
	{
		v4->launch_nonce_initialized = 1;
		v4->last_seen_launch_nonce = nonce_out;
	}
	else if (nonce_out > v4->last_seen_launch_nonce && self_pid && strcmp(lead_out, self_pid) != 0 && tok_out[0])
	{
		v4->last_seen_launch_nonce = nonce_out;
		snprintf(v4->pending_join_slug, sizeof(v4->pending_join_slug), "%s", ed_out[0] ? ed_out : "faberce");
		snprintf(v4->pending_join_token, sizeof(v4->pending_join_token), "%s", tok_out);
		v4->pending_launch_ready = 1;
	}
	v4->party_launch_nonce = nonce_out;
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	free(toks);
}

static void v4_parse_challenges_json(struct fs_social_v4_state *v4, const char *js)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i;
	struct fs_challenge_entry tmp[FS_MAX_CHALLENGES];
	int cnt = 0;

	toks = (jsmntok_t *)calloc(512, sizeof(jsmntok_t));
	if (!toks) return;
	jsmn_init(&p);
	r = jsmn_parse(&p, js, strlen(js), toks, 512);
	if (r < 1 || toks[0].type != JSMN_OBJECT) { free(toks); return; }

	memset(tmp, 0, sizeof(tmp));
	for (i = 1; i < r;)
	{
		if (v4_jsmn_eq(js, &toks[i], "challenges") && toks[i + 1].type == JSMN_ARRAY)
		{
			int arr = i + 1, k, cur = arr + 1;
			for (k = 0; k < toks[arr].size && cnt < FS_MAX_CHALLENGES; k++)
			{
				if (toks[cur].type == JSMN_OBJECT)
				{
					struct fs_challenge_entry *c = &tmp[cnt++];
					int m, f = cur + 1;
					char grp[16] = "";
					for (m = 0; m < toks[cur].size; m++)
					{
						if (v4_jsmn_eq(js, &toks[f], "id")) v4_tok_str(js, &toks[f + 1], c->id, sizeof(c->id));
						else if (v4_jsmn_eq(js, &toks[f], "title")) v4_tok_str(js, &toks[f + 1], c->title, sizeof(c->title));
						else if (v4_jsmn_eq(js, &toks[f], "edition")) v4_tok_str(js, &toks[f + 1], c->edition, sizeof(c->edition));
						else if (v4_jsmn_eq(js, &toks[f], "group")) v4_tok_str(js, &toks[f + 1], grp, sizeof(grp));
						else if (v4_jsmn_eq(js, &toks[f], "current")) c->current = v4_tok_int(js, &toks[f + 1]);
						else if (v4_jsmn_eq(js, &toks[f], "target")) c->target = v4_tok_int(js, &toks[f + 1]);
						else if (v4_jsmn_eq(js, &toks[f], "reward_cr")) c->reward_cr = v4_tok_int(js, &toks[f + 1]);
						else if (v4_jsmn_eq(js, &toks[f], "claimed")) c->claimed = v4_tok_int(js, &toks[f + 1]);
						f = v4_jsmn_skip(toks, f + 1);
					}
					if (_stricmp(grp, "season") == 0 ||
						strncmp(c->id, "s2_", 3) == 0 ||
						strncmp(c->id, "s3_", 3) == 0)
					{
						c->is_seasonal = 1;
					}
				}
				cur = v4_jsmn_skip(toks, cur);
			}
			i = v4_jsmn_skip(toks, i + 1);
		}
		else i = v4_jsmn_skip(toks, i + 1);
	}

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	v4->challenge_count = cnt;
	if (cnt > 0) memcpy(v4->challenges, tmp, (size_t)cnt * sizeof(tmp[0]));
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	free(toks);
}

static void v4_parse_events_json(struct fs_social_v4_state *v4, const char *js)
{
	char t[64] = "", d[140] = "";
	int act = 0;
	if (fs_v4_json_find_str(js, NULL, "title", t, sizeof(t)))
	{
		fs_v4_json_find_str(js, NULL, "description", d, sizeof(d));
		fs_v4_json_find_int(js, NULL, "active", &act);
#ifdef _WIN32
		if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		snprintf(v4->event_title, sizeof(v4->event_title), "%s", t);
		snprintf(v4->event_desc, sizeof(v4->event_desc), "%s", d[0] ? d : "Live weekend multiplayer & community playlist active.");
		v4->event_active = act ? 1 : 0;
#ifdef _WIN32
		if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	}
}

/* Background worker thread. */

struct v4_worker_ctx
{
	struct fs_social_v4_state *v4;
	struct fs_faberlive_state *live;
};

#ifdef _WIN32
static DWORD WINAPI v4_worker_proc(LPVOID param)
{
	struct v4_worker_ctx *ctx = (struct v4_worker_ctx *)param;
	struct fs_social_v4_state *v4 = ctx->v4;
	struct fs_faberlive_state *live = ctx->live;
	char *resp = (char *)malloc(65536);

	while (!v4->stop_flag && resp)
	{
		long post_kind = InterlockedExchange(&v4->req_post_kind, 0);
		long claim_idx = InterlockedExchange(&v4->req_claim_idx, -1);
		long want_refresh = InterlockedExchange(&v4->req_refresh, 0);
		char self_pid[24] = "", self_tag[40] = "";
		int np = 0, fg = 0, bg = 1;

		if (live)
		{
			const char *apid = fs_faberlive_active_profile_id(live);
			snprintf(self_pid, sizeof(self_pid), "%s", (apid && apid[0]) ? apid : live->player_id);
			snprintf(self_tag, sizeof(self_tag), "%s", live->gamertag[0] ? live->gamertag : "Spartan");
			np = live->cosmetics.nameplate;
			fg = live->cosmetics.fg;
			bg = live->cosmetics.bg;
		}

		if (post_kind > 0 && live)
		{
			char p1[64], p2[128], p3[64], p4[240];
			char ep1[96], ep2[200], ep3[96], ep4[300], etag[64];
			char body[1024] = "";
			const char *ep_path = "/api/lobbies";

			EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(p1, sizeof(p1), "%s", v4->post_p1);
			snprintf(p2, sizeof(p2), "%s", v4->post_p2);
			snprintf(p3, sizeof(p3), "%s", v4->post_p3);
			snprintf(p4, sizeof(p4), "%s", v4->post_p4);
			LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);

			v4_json_esc(self_tag, etag, sizeof(etag));
			v4_json_esc(p1, ep1, sizeof(ep1));
			v4_json_esc(p2, ep2, sizeof(ep2));
			v4_json_esc(p3, ep3, sizeof(ep3));
			v4_json_esc(p4, ep4, sizeof(ep4));

			if (post_kind == 1)
			{
				snprintf(body, sizeof(body),
					"{\"action\":\"lfg_post\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"edition\":\"%s\",\"message\":\"%s\",\"slots_needed\":2}",
					self_pid, etag, ep1[0] ? ep1 : "faberce", ep2[0] ? ep2 : "Need Spartans for Custom Games");
			}
			else if (post_kind == 2)
			{
				char packs_arr[512] = "[]";
				if (v4->host_include_packs)
				{
					int pcnt = shared_forge_packs_count(), pi_idx, added = 0;
					size_t off = 1;
					packs_arr[0] = '[';
					for (pi_idx = 0; pi_idx < pcnt && added < 8 && off + 64 < sizeof(packs_arr); pi_idx++)
					{
						const struct shared_forge_pack_info *pi = shared_forge_packs_get(pi_idx);
						char epid[64];
						if (!pi || !pi->active || !pi->enabled || !pi->id[0]) continue;
						v4_json_esc(pi->id, epid, sizeof(epid));
						off += (size_t)snprintf(packs_arr + off, sizeof(packs_arr) - off, "%s\"%s\"", added > 0 ? "," : "", epid);
						added++;
					}
					snprintf(packs_arr + off, sizeof(packs_arr) - off, "]");
				}
				snprintf(body, sizeof(body),
					"{\"action\":\"host_heartbeat\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"edition\":\"%s\",\"title\":\"%s\",\"map_name\":\"%s\",\"gametype\":\"%s\",\"required_packs\":%s,\"players\":1,\"max_players\":16}",
					self_pid, etag, ep1[0] ? ep1 : "faberce", ep2[0] ? ep2 : "FaberOnline Custom Lobby",
					ep3[0] ? ep3 : "Blood Gulch", ep4[0] ? ep4 : "CTF", packs_arr);
			}
			else if (post_kind == 8)
			{
				snprintf(body, sizeof(body), "{\"action\":\"host_close\",\"player_id\":\"%s\"}", self_pid);
			}
			else if (post_kind >= 3 && post_kind <= 11)
			{
				ep_path = "/api/party";
				if (post_kind == 3)
					snprintf(body, sizeof(body), "{\"action\":\"create\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"nameplate\":%d,\"emblem_fg\":%d,\"emblem_bg\":%d,\"target_edition\":\"%s\"}",
						self_pid, etag, np, fg, bg, ep1[0] ? ep1 : "faberce");
				else if (post_kind == 4)
					snprintf(body, sizeof(body), "{\"action\":\"ready\",\"player_id\":\"%s\",\"ready\":%d}", self_pid, atoi(p1));
				else if (post_kind == 5)
					snprintf(body, sizeof(body), "{\"action\":\"leave\",\"player_id\":\"%s\"}", self_pid);
				else if (post_kind == 6)
				{
					char packs_arr[512] = "[]";
					if (p3[0])
					{
						char tmp_csv[64], *tok_ctx = NULL;
						char *tok;
						size_t off = 1;
						int added = 0;
						snprintf(tmp_csv, sizeof(tmp_csv), "%s", p3);
						packs_arr[0] = '[';
						tok = strtok_s(tmp_csv, ",", &tok_ctx);
						while (tok && added < 8 && off + 64 < sizeof(packs_arr))
						{
							char epid[64];
							v4_json_esc(tok, epid, sizeof(epid));
							off += (size_t)snprintf(packs_arr + off, sizeof(packs_arr) - off, "%s\"%s\"", added > 0 ? "," : "", epid);
							added++;
							tok = strtok_s(NULL, ",", &tok_ctx);
						}
						snprintf(packs_arr + off, sizeof(packs_arr) - off, "]");
					}
					snprintf(body, sizeof(body), "{\"action\":\"launch\",\"player_id\":\"%s\",\"target_edition\":\"%s\",\"join_token\":\"%s\",\"required_packs\":%s}",
						self_pid, ep1[0] ? ep1 : "faberce", ep4, packs_arr);
				}
				else if (post_kind == 7)
					snprintf(body, sizeof(body), "{\"action\":\"join\",\"player_id\":\"%s\",\"gamertag\":\"%s\",\"nameplate\":%d,\"emblem_fg\":%d,\"emblem_bg\":%d,\"leader_player_id\":\"%s\"}",
						self_pid, etag, np, fg, bg, ep1);
				else if (post_kind == 9)
					snprintf(body, sizeof(body), "{\"action\":\"set_edition\",\"player_id\":\"%s\",\"target_edition\":\"%s\"}",
						self_pid, ep1[0] ? ep1 : "faberce");
				else if (post_kind == 10)
					snprintf(body, sizeof(body), "{\"action\":\"kick\",\"player_id\":\"%s\",\"target_player_id\":\"%s\"}",
						self_pid, ep1);
				else if (post_kind == 11)
					snprintf(body, sizeof(body),
						"{\"action\":\"voice_signal\",\"player_id\":\"%s\",\"voice_ep\":\"%s\",\"voice_lan_ep\":\"%s\",\"voice_muted\":%d}",
						self_pid, ep1, ep2, atoi(p3) ? 1 : 0);
			}
			if (body[0] && fs_v4_http_req(v4->api_base_url, live, "POST", ep_path, body, resp, 65536))
			{
				if (strcmp(ep_path, "/api/party") == 0) v4_parse_party_json(v4, resp, self_pid);
				if (post_kind == 2) v4->host_active = 1;
				else if (post_kind == 8) v4->host_active = 0;
				want_refresh = 1;
			}
		}

		if (claim_idx >= 0 && claim_idx < FS_MAX_CHALLENGES && live)
		{
			char cid[40] = "", body[256];
			EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			if (claim_idx < v4->challenge_count) snprintf(cid, sizeof(cid), "%s", v4->challenges[claim_idx].id);
			LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			if (cid[0])
			{
				snprintf(body, sizeof(body), "{\"action\":\"claim\",\"player_id\":\"%s\",\"challenge_id\":\"%s\"}", self_pid, cid);
				if (fs_v4_http_req(v4->api_base_url, live, "POST", "/api/challenges", body, resp, 65536))
				{
					v4_parse_challenges_json(v4, resp);
					fs_faberlive_refresh_stats_async(live);
				}
			}
		}

		if (want_refresh)
		{
			char q[128];
			static DWORD s_last_party_hb = 0;
			DWORD now_hb = GetTickCount();
			if (v4->party_id[0] && (s_last_party_hb == 0 || (now_hb - s_last_party_hb) >= 55000UL))
			{
				char hb_body[160];
				s_last_party_hb = now_hb;
				snprintf(hb_body, sizeof(hb_body), "{\"action\":\"heartbeat\",\"player_id\":\"%s\"}", self_pid);
				fs_v4_http_req(v4->api_base_url, live, "POST", "/api/party", hb_body, resp, 65536);
			}
			if (self_pid[0])
				snprintf(q, sizeof(q), "/api/lobbies?player_id=%s", self_pid);
			else
				snprintf(q, sizeof(q), "/api/lobbies");
			if (fs_v4_http_req(v4->api_base_url, live, "GET", q, NULL, resp, 65536))
				v4_parse_lobbies_json(v4, resp);
			if (self_pid[0])
			{
				snprintf(q, sizeof(q), "/api/party?player_id=%s", self_pid);
				if (fs_v4_http_req(v4->api_base_url, live, "GET", q, NULL, resp, 65536))
					v4_parse_party_json(v4, resp, self_pid);
				snprintf(q, sizeof(q), "/api/challenges?player_id=%s", self_pid);
				if (fs_v4_http_req(v4->api_base_url, live, "GET", q, NULL, resp, 65536))
					v4_parse_challenges_json(v4, resp);
			}
			if (fs_v4_http_req(v4->api_base_url, live, "GET", "/api/events", NULL, resp, 65536))
				v4_parse_events_json(v4, resp);
		}

		WaitForSingleObject((HANDLE)v4->ev, 12000);
	}
	free(resp);
	free(ctx);
	return 0;
}
#endif

void fs_social_v4_seed_preview(struct fs_social_v4_state *v4)
{
	if (!v4) return;
#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	v4->event_active = 1;
	snprintf(v4->event_title, sizeof(v4->event_title), "WEEKEND EVENT: 2X cR BLOOD GULCH CARNAGE");
	snprintf(v4->event_desc, sizeof(v4->event_desc), "Earn double cR credits & bonus Spartan XP in featured FaberCE + OpenForge lobbies.");

	v4->lobby_count = 4;
	snprintf(v4->lobbies[0].lobby_id, 64, "lby_bg_ctf");
	snprintf(v4->lobbies[0].host_gamertag, 40, "Chief_117");
	snprintf(v4->lobbies[0].edition, 24, "faberce");
	snprintf(v4->lobbies[0].title, 76, "24/7 BTB Classics - Custom Weapons");
	snprintf(v4->lobbies[0].map_name, 44, "Blood Gulch");
	snprintf(v4->lobbies[0].gametype, 32, "CTF");
	v4->lobbies[0].players = 12; v4->lobbies[0].max_players = 16; v4->lobbies[0].ping_ms = 28;
	snprintf(v4->lobbies[0].region, 24, "NA-East");
	snprintf(v4->lobbies[0].required_packs[0], 48, "halo_weapons_hd");
	v4->lobbies[0].required_pack_count = 1;
	snprintf(v4->lobbies[0].connect_token, 240, "127.0.0.1:2302");

	snprintf(v4->lobbies[1].lobby_id, 64, "lby_forge_heh");
	snprintf(v4->lobbies[1].host_gamertag, 40, "ForgeMaster99");
	snprintf(v4->lobbies[1].edition, 24, "openforge");
	snprintf(v4->lobbies[1].title, 76, "Nightly Warthog Arena Build Session");
	snprintf(v4->lobbies[1].map_name, 44, "Hang Em High");
	snprintf(v4->lobbies[1].gametype, 32, "Forge");
	v4->lobbies[1].players = 4; v4->lobbies[1].max_players = 8; v4->lobbies[1].ping_ms = 41;
	snprintf(v4->lobbies[1].region, 24, "OCE");
	snprintf(v4->lobbies[1].connect_token, 240, "127.0.0.1:2304");

	snprintf(v4->lobbies[2].lobby_id, 64, "lby_spv3_coop");
	snprintf(v4->lobbies[2].host_gamertag, 40, "Cortana_AI");
	snprintf(v4->lobbies[2].edition, 24, "spv3");
	snprintf(v4->lobbies[2].title, 76, "SPV3.4 Legendary Heroic Campaign Run");
	snprintf(v4->lobbies[2].map_name, 44, "Truth & Rec");
	snprintf(v4->lobbies[2].gametype, 32, "Co-op");
	v4->lobbies[2].players = 2; v4->lobbies[2].max_players = 4; v4->lobbies[2].ping_ms = 52;
	snprintf(v4->lobbies[2].region, 24, "EU");

	snprintf(v4->lobbies[3].lobby_id, 64, "lby_opence_sw");
	snprintf(v4->lobbies[3].host_gamertag, 40, "Tex_04");
	snprintf(v4->lobbies[3].edition, 24, "opence");
	snprintf(v4->lobbies[3].title, 76, "Competitive 4v4 Team Snipers");
	snprintf(v4->lobbies[3].map_name, 44, "Sidewinder");
	snprintf(v4->lobbies[3].gametype, 32, "Slayer");
	v4->lobbies[3].players = 7; v4->lobbies[3].max_players = 8; v4->lobbies[3].ping_ms = 36;
	snprintf(v4->lobbies[3].region, 24, "NA-West");

	v4->lfg_count = 3;
	snprintf(v4->lfg[0].beacon_id, 48, "lfg_1");
	snprintf(v4->lfg[0].gamertag, 40, "NobleSix");
	snprintf(v4->lfg[0].edition, 24, "FaberCE");
	snprintf(v4->lfg[0].message, 112, "Need 2 for Legendary Firefight Wave 5+");
	v4->lfg[0].slots_needed = 2;

	snprintf(v4->lfg[1].beacon_id, 48, "lfg_2");
	snprintf(v4->lfg[1].gamertag, 40, "Sarge_343");
	snprintf(v4->lfg[1].edition, 24, "OpenForge");
	snprintf(v4->lfg[1].message, 112, "Testing custom Warthog race track now");
	v4->lfg[1].slots_needed = 3;

	snprintf(v4->lfg[2].beacon_id, 48, "lfg_3");
	snprintf(v4->lfg[2].gamertag, 40, "Arbiter_05");
	snprintf(v4->lfg[2].edition, 24, "Stubbs");
	snprintf(v4->lfg[2].message, 112, "Co-op Punchbowl campaign playthrough");
	v4->lfg[2].slots_needed = 1;

	v4->challenge_count = 6;
	snprintf(v4->challenges[0].id, 40, "community_map_tester");
	snprintf(v4->challenges[0].title, 64, "Community Map Tester (Play 2 Custom Games)");
	snprintf(v4->challenges[0].edition, 32, "FaberCE / OpenForge");
	v4->challenges[0].current = 2; v4->challenges[0].target = 2; v4->challenges[0].reward_cr = 300; v4->challenges[0].claimed = 0; v4->challenges[0].is_seasonal = 0;

	snprintf(v4->challenges[1].id, 40, "precision_marksman");
	snprintf(v4->challenges[1].title, 64, "Precision Marksman (20 Pistol Headshots)");
	snprintf(v4->challenges[1].edition, 32, "FaberCE");
	v4->challenges[1].current = 14; v4->challenges[1].target = 20; v4->challenges[1].reward_cr = 250; v4->challenges[1].claimed = 0; v4->challenges[1].is_seasonal = 0;

	snprintf(v4->challenges[2].id, 40, "coop_squad_up");
	snprintf(v4->challenges[2].title, 64, "Co-op Squad Up (Finish 1 Fireteam Game)");
	snprintf(v4->challenges[2].edition, 32, "Any Co-op");
	v4->challenges[2].current = 0; v4->challenges[2].target = 1; v4->challenges[2].reward_cr = 400; v4->challenges[2].claimed = 0; v4->challenges[2].is_seasonal = 0;

	snprintf(v4->challenges[3].id, 40, "s2_reclaimer_veteran");
	snprintf(v4->challenges[3].title, 64, "Reclaimer Veteran (Complete 10 Matches)");
	snprintf(v4->challenges[3].edition, 32, "Season 2");
	v4->challenges[3].current = 10; v4->challenges[3].target = 10; v4->challenges[3].reward_cr = 350; v4->challenges[3].claimed = 0; v4->challenges[3].is_seasonal = 1;

	snprintf(v4->challenges[4].id, 40, "s3_foundry_arsenal");
	snprintf(v4->challenges[4].title, 64, "Foundry Arsenal (250 Career Kills)");
	snprintf(v4->challenges[4].edition, 32, "Season 3");
	v4->challenges[4].current = 185; v4->challenges[4].target = 250; v4->challenges[4].reward_cr = 500; v4->challenges[4].claimed = 0; v4->challenges[4].is_seasonal = 1;

	snprintf(v4->challenges[5].id, 40, "s3_silent_sentinel");
	snprintf(v4->challenges[5].title, 64, "Silent Sentinel (500G Suite Score)");
	snprintf(v4->challenges[5].edition, 32, "Season 3");
	v4->challenges[5].current = 340; v4->challenges[5].target = 500; v4->challenges[5].reward_cr = 450; v4->challenges[5].claimed = 0; v4->challenges[5].is_seasonal = 1;

	snprintf(v4->party_id, 48, "ft_demo");
	snprintf(v4->party_leader_id, 24, "SELF");
	snprintf(v4->party_target_edition, 24, "faberce");
	v4->party_member_count = 3;
	snprintf(v4->party_members[0].player_id, 24, "SELF");
	snprintf(v4->party_members[0].gamertag, 40, "Mota-Lev (Leader)");
	v4->party_members[0].nameplate = 0; v4->party_members[0].ready = 1;
	snprintf(v4->party_members[1].player_id, 24, "P2");
	snprintf(v4->party_members[1].gamertag, 40, "Chief_117");
	v4->party_members[1].nameplate = 4; v4->party_members[1].emblem_fg = 12; v4->party_members[1].ready = 1;
	snprintf(v4->party_members[2].player_id, 24, "P3");
	snprintf(v4->party_members[2].gamertag, 40, "NobleSix");
	v4->party_members[2].nameplate = 9; v4->party_members[2].emblem_fg = 22; v4->party_members[2].ready = 0;

	v4->recap.valid = 1;
	v4->recap.dismissed = 0;
	v4->recap.edition_idx = FS_ED_FABERCE;
	snprintf(v4->recap.edition_title, sizeof(v4->recap.edition_title), "FABERCE");
	snprintf(v4->recap.map_name, sizeof(v4->recap.map_name), "Blood Gulch");
	v4->recap.duration_min = 14;
	v4->recap.xp_delta = 1450;
	v4->recap.cr_delta = 325;
	v4->recap.matches_delta = 2;
	v4->recap.medals_delta = 18;
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
}

void fs_social_v4_init(struct fs_social_v4_state *v4, const char *api_base_url, int preview_mode)
{
	if (!v4) return;
	memset(v4, 0, sizeof(*v4));
	snprintf(v4->api_base_url, sizeof(v4->api_base_url), "%s",
		v4_url_is_safe_http(api_base_url) ? api_base_url : "https://halostats.cc");
	v4->preview_mode = preview_mode ? 1 : 0;
	v4->req_claim_idx = -1;
	v4->host_include_packs = 1;
	snprintf(v4->host_title, sizeof(v4->host_title), "FaberOnline Custom Lobby");
	snprintf(v4->host_map, sizeof(v4->host_map), "Blood Gulch");
	snprintf(v4->host_mode, sizeof(v4->host_mode), "CTF");
	v4->challenge_count = 6;
	snprintf(v4->challenges[0].id, 40, "community_map_tester");
	snprintf(v4->challenges[0].title, 64, "Community Map Tester (Play 2 Custom Games)");
	v4->challenges[0].target = 2; v4->challenges[0].reward_cr = 300; v4->challenges[0].is_seasonal = 0;
	snprintf(v4->challenges[1].id, 40, "precision_marksman");
	snprintf(v4->challenges[1].title, 64, "Precision Marksman (20 Pistol Headshots)");
	v4->challenges[1].target = 20; v4->challenges[1].reward_cr = 250; v4->challenges[1].is_seasonal = 0;
	snprintf(v4->challenges[2].id, 40, "coop_squad_up");
	snprintf(v4->challenges[2].title, 64, "Co-op Squad Up (Finish 1 Fireteam Game)");
	v4->challenges[2].target = 1; v4->challenges[2].reward_cr = 400; v4->challenges[2].is_seasonal = 0;
	snprintf(v4->challenges[3].id, 40, "s2_reclaimer_veteran");
	snprintf(v4->challenges[3].title, 64, "Reclaimer Veteran (Complete 10 Matches)");
	v4->challenges[3].target = 10; v4->challenges[3].reward_cr = 350; v4->challenges[3].is_seasonal = 1;
	snprintf(v4->challenges[4].id, 40, "s3_foundry_arsenal");
	snprintf(v4->challenges[4].title, 64, "Foundry Arsenal (250 Career Kills)");
	v4->challenges[4].target = 250; v4->challenges[4].reward_cr = 500; v4->challenges[4].is_seasonal = 1;
	snprintf(v4->challenges[5].id, 40, "s3_silent_sentinel");
	snprintf(v4->challenges[5].title, 64, "Silent Sentinel (500G Suite Score)");
	v4->challenges[5].target = 500; v4->challenges[5].reward_cr = 450; v4->challenges[5].is_seasonal = 1;

#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)calloc(1, sizeof(CRITICAL_SECTION));
		if (cs) { InitializeCriticalSection(cs); v4->lock = cs; }
		v4->ev = (void *)CreateEventA(NULL, FALSE, FALSE, NULL);
	}
#endif
	if (preview_mode)
		fs_social_v4_seed_preview(v4);
}

void fs_social_v4_shutdown(struct fs_social_v4_state *v4)
{
	if (!v4) return;
#ifdef _WIN32
	DWORD wait_rc = WAIT_OBJECT_0;
	InterlockedExchange(&v4->stop_flag, 1);
	if (v4->ev) SetEvent((HANDLE)v4->ev);
	if (v4->thread)
	{
		wait_rc = WaitForSingleObject((HANDLE)v4->thread, 4000);
		CloseHandle((HANDLE)v4->thread);
		v4->thread = NULL;
	}
	if (wait_rc == WAIT_OBJECT_0)
	{
		if (v4->ev) { CloseHandle((HANDLE)v4->ev); v4->ev = NULL; }
		if (v4->lock) { DeleteCriticalSection((CRITICAL_SECTION *)v4->lock); free(v4->lock); v4->lock = NULL; }
	}
#endif
}

void fs_social_v4_tick(struct fs_social_v4_state *v4, struct fs_faberlive_state *live)
{
	unsigned long now;
	if (!v4 || v4->preview_mode) return;
#ifdef _WIN32
	if (!v4->thread && v4->ev)
	{
		struct v4_worker_ctx *ctx = (struct v4_worker_ctx *)calloc(1, sizeof(*ctx));
		if (ctx)
		{
			ctx->v4 = v4;
			ctx->live = live;
			v4->req_refresh = 1;
			v4->thread = (void *)CreateThread(NULL, 0, v4_worker_proc, ctx, 0, NULL);
			if (!v4->thread) free(ctx);
		}
	}
	now = (unsigned long)GetTickCount();
	if (now - v4->last_poll_ms >= 15000UL)
	{
		v4->last_poll_ms = now;
		InterlockedExchange(&v4->req_refresh, 1);
		if (v4->ev) SetEvent((HANDLE)v4->ev);
	}
#else
	(void)live; (void)now;
#endif
}

/* 01 Community render and click handling. */

static const char *v4_pretty_edition(const char *slug)
{
	if (!slug || !slug[0]) return "Hub";
	if (_stricmp(slug, "faberonline") == 0 || _stricmp(slug, "fabersuite") == 0) return "Hub";
	if (_stricmp(slug, "faberce") == 0) return "FaberCE";
	if (_stricmp(slug, "openforge") == 0) return "OpenForge";
	if (_stricmp(slug, "spv3") == 0) return "SPV3";
	if (_stricmp(slug, "stubbs") == 0) return "Stubbs";
	if (_stricmp(slug, "opence") == 0) return "OpenCE";
	if (_stricmp(slug, "faberh2") == 0) return "Halo 2";
	if (_stricmp(slug, "faberh3") == 0) return "Halo 3";
	if (_stricmp(slug, "faberodst") == 0) return "ODST";
	if (_stricmp(slug, "faberhr") == 0) return "Reach";
	if (_stricmp(slug, "xbox") == 0 || _stricmp(slug, "original_xbox") == 0) return "Xbox";
	return slug;
}

static const int k_quick_eds[4] = { FS_ED_FABERCE, FS_ED_OPENFORGE, FS_ED_SPV3, FS_ED_XBOX };

void fs_social_v4_render_community(
	struct fs_art_ctx *art,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	int f10_local_count,
	SDL_Texture *f10_thumb,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 860.0f;
	float gap = floorf(10.0f * (s < 0.75f ? 0.75f : s));
	float ban_h = floorf(58.0f * (s < 0.8f ? 0.8f : s));
	float qp_h = floorf(116.0f * (s < 0.8f ? 0.8f : s));
	float qp_y = y + ban_h + gap;
	float bot_y = qp_y + qp_h + gap;
	float bot_h = (y + h) - bot_y;
	float lw = floorf((w - gap) * 0.56f);
	float rw = w - lw - gap;
	float rx = x + lw + gap;
	float lby_h = floorf(bot_h * 0.58f);
	float chal_y = bot_y + lby_h + gap;
	float chal_h = (y + h) - chal_y;
	float feat_h = floorf(bot_h * 0.48f);
	float f10_y = bot_y + feat_h + gap;
	float f10_h = (y + h) - f10_y;
	float sc = s < 0.78f ? 0.78f : (s > 1.65f ? 1.65f : s);
	char line[180];
	int i;
	(void)live;

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	/* 1. Weekend / Live Community Event Banner */
	fs_art_draw_glass_panel(art, x, y, w, ban_h, 10.0f * sc,
		22, 42, 68, 240, 245, 166, 35, 220, 1);
	fs_art_draw_visor_bar(art, x + 10.0f * sc, y + 4.0f * sc, w - 20.0f * sc, 2.5f * sc, 245, 166, 35, 210);
	fs_art_draw_text(art, FS_FONT_HALO,
		v4->event_title[0] ? v4->event_title : "WEEKEND EVENT: 2X cR BLOOD GULCH CARNAGE",
		x + 14.0f * sc, y + 10.0f * sc, v4_px(14.5f, sc), 245, 184, 61, 255, w - 180.0f * sc);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		v4->event_desc[0] ? v4->event_desc : "Play featured custom lobbies or Fireteam Co-op to earn bonus cR credits.",
		x + 14.0f * sc, y + 32.0f * sc, v4_px(11.0f, sc), T->txt_r, T->txt_g, T->txt_b, 245, w - 180.0f * sc);
	fs_art_button(art, x + w - 148.0f * sc, y + 13.0f * sc, 134.0f * sc, 32.0f * sc, "PLAY FEATURED",
		v4_pt_in(mx, my, x + w - 148.0f * sc, y + 13.0f * sc, 134.0f * sc, 32.0f * sc), 1, 245, 166, 35, v4_px(11.0f, sc));

	/* 2. Jump Back In (4 Quick Play Cards) */
	fs_art_draw_text(art, FS_FONT_BOLD, "JUMP BACK IN  |  QUICK LAUNCH",
		x + 2.0f * sc, qp_y, v4_px(10.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, w);
	{
		float cy0 = qp_y + floorf(18.0f * sc);
		float ch0 = qp_h - floorf(18.0f * sc);
		float cw0 = floorf((w - gap * 3.0f) / 4.0f);
		for (i = 0; i < 4; i++)
		{
			int ed_idx = k_quick_eds[i];
			const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
			float qx = x + (float)i * (cw0 + gap);
			int ready = (rt && rt[ed_idx].exe_present && rt[ed_idx].data_ready);
			int hov = v4_pt_in(mx, my, qx, cy0, cw0, ch0);
			unsigned char ar = T->pri_r, ag = T->pri_g, ab = T->pri_b;
			fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
			fs_art_draw_glass_panel(art, qx, cy0, cw0, ch0, 9.0f * sc,
				T->panel_r, T->panel_g, T->panel_b, 236,
				hov ? ar : T->border_r, hov ? ag : T->border_g, hov ? ab : T->border_b, hov ? 250 : 180, hov);
			if (art->card_art[ed_idx])
				fs_art_draw_cover_texture(art, art->card_art[ed_idx], qx + 2.0f, cy0 + 2.0f, cw0 - 4.0f, ch0 - 4.0f, 8.0f * sc, 255, 255, 255, 165);
			fs_art_draw_rounded_bottom_vignette(art, qx + 1.0f, cy0 + 1.0f, cw0 - 2.0f, ch0 - 2.0f, 8.0f * sc, 0.58f, 6, 12, 22, 20, 235);
			fs_art_draw_text(art, FS_FONT_BOLD, ed ? ed->title : "Edition",
				qx + 10.0f * sc, cy0 + ch0 - 40.0f * sc, v4_px(12.5f, sc), 255, 255, 255, 255, cw0 - 20.0f * sc);
			fs_art_draw_text(art, FS_FONT_BOLD, ready ? "PLAY NOW" : "SETUP / GET",
				qx + 10.0f * sc, cy0 + ch0 - 21.0f * sc, v4_px(10.0f, sc),
				ready ? 52 : 245, ready ? 211 : 166, ready ? 153 : 35, 255, cw0 - 20.0f * sc);
		}
	}

	/* 3. Bottom-Left Top: Open Lobbies Right Now */
	fs_art_draw_glass_panel(art, x, bot_y, lw, lby_h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "OPEN LOBBIES RIGHT NOW",
		x + 12.0f * sc, bot_y + 10.0f * sc, v4_px(12.0f, sc), T->pri_r, T->pri_g, T->pri_b, 255, lw - 140.0f * sc);
	fs_art_pill_button(art, x + lw - 120.0f * sc, bot_y + 7.0f * sc, 108.0f * sc, 24.0f * sc, "ALL LOBBIES ->",
		v4_pt_in(mx, my, x + lw - 120.0f * sc, bot_y + 7.0f * sc, 108.0f * sc, 24.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, v4_px(9.5f, sc));
	{
		float row_y = bot_y + 36.0f * sc;
		float row_h = floorf((lby_h - 44.0f * sc) / 3.0f);
		for (i = 0; i < 3; i++)
		{
			float ry = row_y + (float)i * row_h;
			if (i < v4->lobby_count)
			{
				const struct fs_lobby_entry *lb = &v4->lobbies[i];
				fs_art_draw_rounded_box(art, x + 10.0f * sc, ry, lw - 20.0f * sc, row_h - 5.0f * sc, 7.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 218);
				snprintf(line, sizeof(line), "[%s] %s  (%d/%d)", v4_pretty_edition(lb->edition), lb->title, lb->players, lb->max_players);
				fs_art_draw_text(art, FS_FONT_BOLD, line, x + 18.0f * sc, ry + 5.0f * sc, v4_px(11.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, lw - 122.0f * sc);
				snprintf(line, sizeof(line), "%s  |  %s  |  Host: %s", lb->map_name, lb->gametype, lb->host_gamertag);
				fs_art_draw_text(art, FS_FONT_REGULAR, line, x + 18.0f * sc, ry + 22.0f * sc, v4_px(9.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw - 122.0f * sc);
				{
					float jh = row_h - 19.0f * sc;
					if (jh < 20.0f * sc) jh = 20.0f * sc;
					fs_art_button(art, x + lw - 92.0f * sc, ry + 7.0f * sc, 74.0f * sc, jh, "JOIN",
						v4_pt_in(mx, my, x + lw - 92.0f * sc, ry + 7.0f * sc, 74.0f * sc, jh), 1, 34, 197, 94, v4_px(10.0f, sc));
				}
			}
			else if (i == 0 && v4->lobby_count == 0)
			{
				fs_art_draw_text(art, FS_FONT_REGULAR, "No public lobbies live right now. Click HOST LOBBY on 03 LOBBIES!",
					x + 14.0f * sc, ry + 10.0f * sc, v4_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw - 28.0f * sc);
			}
		}
	}

	/* 4. Bottom-Left Bottom: Weekly & Season 2/3 Spartan Challenges */
	fs_art_draw_glass_panel(art, x, chal_y, lw, chal_h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, 245, 166, 35, 185, 0);
	{
		float btn_seas_w = floorf(74.0f * sc);
		float btn_s23_w  = floorf(56.0f * sc);
		float btn_wk_w   = floorf(60.0f * sc);
		float bx_seas = x + lw - 10.0f * sc - btn_seas_w;
		float bx_s23  = bx_seas - 4.0f * sc - btn_s23_w;
		float bx_wk   = bx_s23 - 4.0f * sc - btn_wk_w;
		float by_hdr  = chal_y + 5.0f * sc;
		float cy0 = chal_y + 32.0f * sc;
		float ch_row = floorf((chal_h - 38.0f * sc) / 3.0f);
		int vis_idx[3], vis_cnt = 0;
		fs_art_draw_text(art, FS_FONT_BOLD, "SPARTAN CHALLENGES  |  cR",
			x + 12.0f * sc, chal_y + 9.0f * sc, v4_px(11.0f, sc), 245, 184, 61, 255, bx_wk - x - 18.0f * sc);
		fs_art_pill_button(art, bx_wk, by_hdr, btn_wk_w, 21.0f * sc, "WEEKLY",
			v4_pt_in(mx, my, bx_wk, by_hdr, btn_wk_w, 21.0f * sc), v4->chal_filter_mode == 0,
			245, 166, 35, v4_px(8.5f, sc));
		fs_art_pill_button(art, bx_s23, by_hdr, btn_s23_w, 21.0f * sc, "S2/S3",
			v4_pt_in(mx, my, bx_s23, by_hdr, btn_s23_w, 21.0f * sc), v4->chal_filter_mode == 1,
			244, 114, 182, v4_px(8.5f, sc));
		fs_art_pill_button(art, bx_seas, by_hdr, btn_seas_w, 21.0f * sc, "SEASONS ->",
			v4_pt_in(mx, my, bx_seas, by_hdr, btn_seas_w, 21.0f * sc), 0,
			56, 189, 248, v4_px(8.5f, sc));

		for (i = 0; i < v4->challenge_count && vis_cnt < 3; i++)
		{
			if ((v4->challenges[i].is_seasonal ? 1 : 0) == (v4->chal_filter_mode ? 1 : 0))
				vis_idx[vis_cnt++] = i;
		}
		for (i = 0; i < vis_cnt; i++)
		{
			const struct fs_challenge_entry *ch = &v4->challenges[vis_idx[i]];
			float ry = cy0 + (float)i * ch_row;
			float pct = (ch->target > 0) ? (float)ch->current / (float)ch->target : 0.0f;
			int ready_claim = (ch->current >= ch->target && !ch->claimed);
			if (pct > 1.0f) pct = 1.0f;
			fs_art_draw_text(art, FS_FONT_BOLD, ch->title, x + 12.0f * sc, ry + 2.0f * sc, v4_px(10.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, lw - 128.0f * sc);
			fs_art_draw_rounded_box(art, x + 12.0f * sc, ry + 18.0f * sc, lw - 134.0f * sc, 7.0f * sc, 3.5f * sc, T->chrome_r, T->chrome_g, T->chrome_b, 235);
			if (pct > 0.01f)
				fs_art_draw_visor_bar(art, x + 13.0f * sc, ry + 19.0f * sc, (lw - 136.0f * sc) * pct, 5.0f * sc,
					ready_claim ? 34 : (ch->is_seasonal ? 244 : 56),
					ready_claim ? 197 : (ch->is_seasonal ? 114 : 189),
					ready_claim ? 94 : (ch->is_seasonal ? 182 : 248), 255);
			snprintf(line, sizeof(line), ch->claimed ? "CLAIMED" : (ready_claim ? "CLAIM +%d" : "%d/%d (+%d)"),
				ready_claim ? ch->reward_cr : ch->current, ch->target, ch->reward_cr);
			fs_art_pill_button(art, x + lw - 112.0f * sc, ry + 3.0f * sc, 98.0f * sc, 23.0f * sc, line,
				ready_claim && v4_pt_in(mx, my, x + lw - 112.0f * sc, ry + 3.0f * sc, 98.0f * sc, 23.0f * sc),
				ready_claim, ready_claim ? 34 : 100, ready_claim ? 197 : 116, ready_claim ? 94 : 139, v4_px(9.0f, sc));
		}
	}

	/* 5. Bottom-Right Top: Last Session Carnage Recap OR Featured .ofpack */
	if (v4->recap.valid && !v4->recap.dismissed)
	{
		float stat_w = floorf((rw - 36.0f * sc) / 4.0f);
		float stat_y = bot_y + 56.0f * sc;
		float stat_h = feat_h - 102.0f * sc;
		const char *k_slbl[4] = { "XP GAINED", "cR EARNED", "MATCHES", "MEDALS" };
		int k_sval[4];
		unsigned char k_sr[4] = { 74, 245, 56, 79 };
		unsigned char k_sg[4] = { 192, 184, 189, 209 };
		unsigned char k_sb[4] = { 255, 61, 248, 197 };
		if (stat_h < 34.0f * sc) stat_h = 34.0f * sc;
		k_sval[0] = v4->recap.xp_delta;
		k_sval[1] = v4->recap.cr_delta;
		k_sval[2] = v4->recap.matches_delta;
		k_sval[3] = v4->recap.medals_delta;

		fs_art_draw_glass_panel(art, rx, bot_y, rw, feat_h, 10.0f * sc,
			T->panel_r, T->panel_g, T->panel_b, 240, 245, 184, 61, 205, 1);
		fs_art_draw_visor_bar(art, rx + 10.0f * sc, bot_y + 4.0f * sc, rw - 20.0f * sc, 2.0f * sc, 245, 184, 61, 220);
		fs_art_draw_text(art, FS_FONT_BOLD, "LAST SESSION CARNAGE RECAP",
			rx + 12.0f * sc, bot_y + 10.0f * sc, v4_px(11.0f, sc), 245, 184, 61, 255, rw - 92.0f * sc);
		fs_art_pill_button(art, rx + rw - 80.0f * sc, bot_y + 7.0f * sc, 68.0f * sc, 21.0f * sc, "DISMISS",
			v4_pt_in(mx, my, rx + rw - 80.0f * sc, bot_y + 7.0f * sc, 68.0f * sc, 21.0f * sc), 0, T->border_r, T->border_g, T->border_b, v4_px(8.5f, sc));
		snprintf(line, sizeof(line), "%s  |  %s  |  %d min",
			v4->recap.edition_title[0] ? v4->recap.edition_title : "Halo CE",
			v4->recap.map_name[0] ? v4->recap.map_name : "Session Complete",
			v4->recap.duration_min > 0 ? v4->recap.duration_min : 1);
		fs_art_draw_text(art, FS_FONT_REGULAR, line,
			rx + 12.0f * sc, bot_y + 31.0f * sc, v4_px(10.5f, sc), T->txt_r, T->txt_g, T->txt_b, 245, rw - 24.0f * sc);

		for (i = 0; i < 4; i++)
		{
			float sx = rx + 12.0f * sc + (float)i * (stat_w + 4.0f * sc);
			char vb[24];
			fs_art_draw_rounded_box(art, sx, stat_y, stat_w, stat_h, 6.0f * sc, T->chrome_r, T->chrome_g, T->chrome_b, 225);
			fs_art_draw_rounded_outline(art, sx, stat_y, stat_w, stat_h, 6.0f * sc, k_sr[i], k_sg[i], k_sb[i], 145);
			snprintf(vb, sizeof(vb), "+%d", k_sval[i]);
			fs_art_draw_text(art, FS_FONT_BOLD, vb, sx + 6.0f * sc, stat_y + 5.0f * sc, v4_px(12.5f, sc), k_sr[i], k_sg[i], k_sb[i], 255, stat_w - 12.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR, k_slbl[i], sx + 6.0f * sc, stat_y + stat_h - 14.0f * sc, v4_px(7.8f, sc), T->mut_r, T->mut_g, T->mut_b, 255, stat_w - 10.0f * sc);
		}
		fs_art_button(art, rx + 12.0f * sc, bot_y + feat_h - 36.0f * sc, rw - 24.0f * sc, 27.0f * sc, "PLAY AGAIN",
			v4_pt_in(mx, my, rx + 12.0f * sc, bot_y + feat_h - 36.0f * sc, rw - 24.0f * sc, 27.0f * sc), 1, 34, 197, 94, v4_px(10.5f, sc));
	}
	else
	{
		fs_art_draw_glass_panel(art, rx, bot_y, rw, feat_h, 10.0f * sc,
			T->panel_r, T->panel_g, T->panel_b, 234, 79, 209, 197, 185, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "FEATURED WORKSHOP .OFPACK",
			rx + 12.0f * sc, bot_y + 10.0f * sc, v4_px(11.5f, sc), 79, 209, 197, 255, rw - 24.0f * sc);
		if (packs && packs->catalog_count > 0)
		{
			const struct fs_remote_pack_entry *pe = &packs->catalog[0];
			fs_art_draw_text(art, FS_FONT_HALO, pe->title, rx + 12.0f * sc, bot_y + 34.0f * sc, v4_px(15.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - 24.0f * sc);
			snprintf(line, sizeof(line), "by %s  |  v%s  |  %d tags", pe->author_name, pe->version, pe->tag_count);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, rx + 12.0f * sc, bot_y + 60.0f * sc, v4_px(10.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, rw - 24.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR, pe->description[0] ? pe->description : "SharedForge asset pack compatible with FaberCE & OpenForge.",
				rx + 12.0f * sc, bot_y + 80.0f * sc, v4_px(10.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - 24.0f * sc);
		}
		else
		{
			fs_art_draw_text(art, FS_FONT_HALO, "HALO CE HD WEAPONS PACK", rx + 12.0f * sc, bot_y + 34.0f * sc, v4_px(14.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - 24.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR, "Browse & subscribe to SharedForge .ofpack asset kits up to 2 GB.",
				rx + 12.0f * sc, bot_y + 60.0f * sc, v4_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - 24.0f * sc);
		}
		fs_art_button(art, rx + 12.0f * sc, bot_y + feat_h - 38.0f * sc, rw - 24.0f * sc, 28.0f * sc, "OPEN WORKSHOP ->",
			v4_pt_in(mx, my, rx + 12.0f * sc, bot_y + feat_h - 38.0f * sc, rw - 24.0f * sc, 28.0f * sc), 1, 79, 209, 197, v4_px(10.5f, sc));
	}

	/* 6. Bottom-Right Bottom: Recent F10 File Share Capture */
	fs_art_draw_glass_panel(art, rx, f10_y, rw, f10_h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "RECENT F10 FILE SHARE",
		rx + 12.0f * sc, f10_y + 10.0f * sc, v4_px(11.5f, sc), T->pri_r, T->pri_g, T->pri_b, 255, rw - 24.0f * sc);
	if (f10_thumb)
		fs_art_draw_cover_texture(art, f10_thumb, rx + 12.0f * sc, f10_y + 32.0f * sc, rw - 24.0f * sc, f10_h - 74.0f * sc, 7.0f * sc, 255, 255, 255, 255);
	else
	{
		fs_art_draw_rounded_box(art, rx + 12.0f * sc, f10_y + 32.0f * sc, rw - 24.0f * sc, f10_h - 74.0f * sc, 7.0f * sc,
			T->surf_r, T->surf_g, T->surf_b, 200);
		snprintf(line, sizeof(line), "%d F10 captures ready to browse & share to HaloStats.cc", f10_local_count);
		fs_art_draw_text(art, FS_FONT_REGULAR, line, rx + 22.0f * sc, f10_y + 54.0f * sc, v4_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - 44.0f * sc);
	}
	fs_art_pill_button(art, rx + 12.0f * sc, f10_y + f10_h - 34.0f * sc, rw - 24.0f * sc, 25.0f * sc, "OPEN FILE SHARE GALLERY ->",
		v4_pt_in(mx, my, rx + 12.0f * sc, f10_y + f10_h - 34.0f * sc, rw - 24.0f * sc, 25.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, v4_px(10.0f, sc));
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
}

int fs_social_v4_click_community(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act)
{
	float s = w / 860.0f;
	float gap = floorf(10.0f * (s < 0.75f ? 0.75f : s));
	float ban_h = floorf(58.0f * (s < 0.8f ? 0.8f : s));
	float qp_h = floorf(116.0f * (s < 0.8f ? 0.8f : s));
	float qp_y = y + ban_h + gap;
	float bot_y = qp_y + qp_h + gap;
	float bot_h = (y + h) - bot_y;
	float lw = floorf((w - gap) * 0.56f);
	float rw = w - lw - gap;
	float rx = x + lw + gap;
	float lby_h = floorf(bot_h * 0.58f);
	float chal_y = bot_y + lby_h + gap;
	float chal_h = (y + h) - chal_y;
	float feat_h = floorf(bot_h * 0.48f);
	float f10_y = bot_y + feat_h + gap;
	float f10_h = (y + h) - f10_y;
	float sc = s < 0.78f ? 0.78f : (s > 1.65f ? 1.65f : s);
	int i;
	(void)live; (void)packs;

	if (!out_act) return 0;
	memset(out_act, 0, sizeof(*out_act));

	if (v4_pt_in(mx, my, x + w - 148.0f * sc, y + 13.0f * sc, 134.0f * sc, 32.0f * sc))
	{
		out_act->kind = FS_V4_ACT_OPEN_BLADE;
		out_act->int_arg = 2; /* 03 LOBBIES */
		return 1;
	}
	{
		float cy0 = qp_y + floorf(18.0f * sc), ch0 = qp_h - floorf(18.0f * sc);
		float cw0 = floorf((w - gap * 3.0f) / 4.0f);
		for (i = 0; i < 4; i++)
		{
			if (v4_pt_in(mx, my, x + (float)i * (cw0 + gap), cy0, cw0, ch0))
			{
				out_act->kind = FS_V4_ACT_PLAY_EDITION;
				out_act->int_arg = k_quick_eds[i];
				return 1;
			}
		}
	}
	if (v4_pt_in(mx, my, x + lw - 120.0f * sc, bot_y + 7.0f * sc, 108.0f * sc, 24.0f * sc))
	{
		out_act->kind = FS_V4_ACT_OPEN_BLADE;
		out_act->int_arg = 2;
		return 1;
	}
	{
		float row_y = bot_y + 36.0f * sc;
		float row_h = floorf((lby_h - 44.0f * sc) / 3.0f);
		float jh = row_h - 19.0f * sc;
		int lcnt;
		if (jh < 20.0f * sc) jh = 20.0f * sc;
#ifdef _WIN32
		if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		lcnt = v4->lobby_count;
#ifdef _WIN32
		if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		for (i = 0; i < 3 && i < lcnt; i++)
		{
			float ry = row_y + (float)i * row_h;
			if (v4_pt_in(mx, my, x + lw - 92.0f * sc, ry + 7.0f * sc, 74.0f * sc, jh))
			{
				out_act->kind = FS_V4_ACT_JOIN_LOBBY;
				out_act->int_arg = i;
				return 1;
			}
		}
	}
	{
		float btn_seas_w = floorf(74.0f * sc);
		float btn_s23_w  = floorf(56.0f * sc);
		float btn_wk_w   = floorf(60.0f * sc);
		float bx_seas = x + lw - 10.0f * sc - btn_seas_w;
		float bx_s23  = bx_seas - 4.0f * sc - btn_s23_w;
		float bx_wk   = bx_s23 - 4.0f * sc - btn_wk_w;
		float by_hdr  = chal_y + 5.0f * sc;
		float cy0 = chal_y + 32.0f * sc;
		float ch_row = floorf((chal_h - 38.0f * sc) / 3.0f);
		int vis_idx[3] = { -1, -1, -1 }, vis_cnt = 0;
		int cidx_ready[3] = { 0, 0, 0 }, crew[3] = { 0, 0, 0 };

		if (v4_pt_in(mx, my, bx_wk, by_hdr, btn_wk_w, 21.0f * sc))
		{
			v4->chal_filter_mode = 0;
			return 0;
		}
		if (v4_pt_in(mx, my, bx_s23, by_hdr, btn_s23_w, 21.0f * sc))
		{
			v4->chal_filter_mode = 1;
			return 0;
		}
		if (v4_pt_in(mx, my, bx_seas, by_hdr, btn_seas_w, 21.0f * sc))
		{
			out_act->kind = FS_V4_ACT_OPEN_SEASONS;
			return 1;
		}

#ifdef _WIN32
		if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		for (i = 0; i < v4->challenge_count && vis_cnt < 3; i++)
		{
			const struct fs_challenge_entry *ch = &v4->challenges[i];
			if ((ch->is_seasonal ? 1 : 0) == (v4->chal_filter_mode ? 1 : 0))
			{
				vis_idx[vis_cnt] = i;
				cidx_ready[vis_cnt] = (ch->current >= ch->target && !ch->claimed);
				crew[vis_cnt] = ch->reward_cr;
				vis_cnt++;
			}
		}
#ifdef _WIN32
		if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		for (i = 0; i < vis_cnt; i++)
		{
			float ry = cy0 + (float)i * ch_row;
			int real_i = vis_idx[i];
			if (real_i >= 0 && cidx_ready[i] &&
				v4_pt_in(mx, my, x + lw - 112.0f * sc, ry + 3.0f * sc, 98.0f * sc, 23.0f * sc))
			{
				if (v4->preview_mode) v4->challenges[real_i].claimed = 1;
#ifdef _WIN32
				else { InterlockedExchange(&v4->req_claim_idx, real_i); if (v4->ev) SetEvent((HANDLE)v4->ev); }
#endif
				out_act->kind = FS_V4_ACT_TOAST;
				snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Claiming +%d cR challenge reward...", crew[i]);
				return 1;
			}
		}
	}
	if (v4->recap.valid && !v4->recap.dismissed)
	{
		if (v4_pt_in(mx, my, rx + rw - 80.0f * sc, bot_y + 7.0f * sc, 68.0f * sc, 21.0f * sc))
		{
			v4->recap.dismissed = 1;
			return 0;
		}
		if (v4_pt_in(mx, my, rx + 12.0f * sc, bot_y + feat_h - 36.0f * sc, rw - 24.0f * sc, 27.0f * sc))
		{
			out_act->kind = FS_V4_ACT_PLAY_EDITION;
			out_act->int_arg = v4->recap.edition_idx;
			return 1;
		}
	}
	else if (v4_pt_in(mx, my, rx + 12.0f * sc, bot_y + feat_h - 38.0f * sc, rw - 24.0f * sc, 28.0f * sc))
	{
		out_act->kind = FS_V4_ACT_OPEN_BLADE;
		out_act->int_arg = 3; /* 04 WORKSHOP */
		return 1;
	}
	if (v4_pt_in(mx, my, rx + 12.0f * sc, f10_y + f10_h - 34.0f * sc, rw - 24.0f * sc, 25.0f * sc))
	{
		out_act->kind = FS_V4_ACT_OPEN_FILESHARE;
		return 1;
	}
	return 0;
}

/* 03 Lobbies render and click handling. */

static const char *const k_lobby_filters[7] = { "ALL", "FABERCE", "OPENFORGE", "SPV3", "OPENCE", "HALO 3", "ODST" };
static const char *const k_lobby_slugs[7] = { "", "faberce", "openforge", "spv3", "opence", "faberh3", "faberodst" };

static int v4_lobby_matches_filter(const struct fs_lobby_entry *lb, int filt)
{
	if (filt <= 0 || filt >= 7) return 1;
	return _stricmp(lb->edition, k_lobby_slugs[filt]) == 0;
}

static int v4_pack_is_present_local(const char *pack_id)
{
	int cnt, i;
	if (!pack_id || !pack_id[0]) return 1;
	cnt = shared_forge_packs_count();
	for (i = 0; i < cnt; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		if (pi && pi->active && _stricmp(pi->id, pack_id) == 0)
			return 1;
	}
	return 0;
}

static void v4_classify_lobby_packs(
	const struct fs_lobby_entry *lb,
	const struct fs_pack_workshop_state *packs,
	int *out_have,
	int *out_cat,
	int *out_unlisted)
{
	int have = 0, cat = 0, unl = 0, k, c;
	if (!lb)
	{
		if (out_have) *out_have = 0;
		if (out_cat) *out_cat = 0;
		if (out_unlisted) *out_unlisted = 0;
		return;
	}
	for (k = 0; k < lb->required_pack_count && k < 8; k++)
	{
		const char *req_id = lb->required_packs[k];
		int in_cat = 0;
		if (!req_id[0] || v4_pack_is_present_local(req_id))
		{
			have++;
			continue;
		}
		if (packs)
		{
			for (c = 0; c < packs->catalog_count; c++)
			{
				if (_stricmp(packs->catalog[c].pack_id, req_id) == 0 && packs->catalog[c].download_url[0])
				{
					in_cat = 1;
					break;
				}
			}
		}
		if (in_cat) cat++;
		else unl++;
	}
	if (out_have) *out_have = have;
	if (out_cat) *out_cat = cat;
	if (out_unlisted) *out_unlisted = unl;
}

void fs_social_v4_render_lobbies(
	struct fs_art_ctx *art,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 860.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.65f ? 1.65f : s);
	float top_h = floorf(34.0f * sc), gap = floorf(10.0f * sc);
	float lw = floorf((w - gap) * 0.62f), rw = w - lw - gap, rx = x + lw + gap;
	float list_y = y + top_h + gap, list_h = h - top_h - gap;
	float lfg_h = floorf(list_h * 0.44f), chat_y = list_y + lfg_h + gap, chat_h = (y + h) - chat_y;
	int has_sync_banner;
	float banner_off;
	int i, shown = 0;
	char line[200];

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	has_sync_banner = (v4->pending_join_slug[0] != '\0' || v4->deferred_join_pending != 0);
	banner_off = has_sync_banner ? floorf(38.0f * sc) : 0.0f;

	/* Edition Filter Pills + HOST LOBBY */
	for (i = 0; i < 7; i++)
	{
		float fx = x + (float)i * floorf(76.0f * sc);
		fs_art_pill_button(art, fx, y, floorf(72.0f * sc), floorf(28.0f * sc), k_lobby_filters[i],
			v4_pt_in(mx, my, fx, y, floorf(72.0f * sc), floorf(28.0f * sc)),
			v4->lobby_filter_idx == i, T->pri_r, T->pri_g, T->pri_b, v4_px(9.0f, sc));
	}
	fs_art_button(art, x + w - 134.0f * sc, y, 134.0f * sc, 28.0f * sc,
		v4->host_modal_open ? "CANCEL HOST" : "+ HOST LOBBY",
		v4_pt_in(mx, my, x + w - 134.0f * sc, y, 134.0f * sc, 28.0f * sc), 1, 34, 197, 94, v4_px(10.5f, sc));
	fs_art_pill_button(art, x + w - 234.0f * sc, y, 92.0f * sc, 28.0f * sc, "REFRESH",
		v4_pt_in(mx, my, x + w - 234.0f * sc, y, 92.0f * sc, 28.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, v4_px(10.0f, sc));
	if (v4->host_active)
		fs_art_pill_button(art, x + w - 344.0f * sc, y, 102.0f * sc, 28.0f * sc, "CLOSE LOBBY",
			v4_pt_in(mx, my, x + w - 344.0f * sc, y, 102.0f * sc, 28.0f * sc), 0, 239, 68, 68, v4_px(9.5f, sc));

	/* Left: Live Server List */
	fs_art_draw_glass_panel(art, x, list_y, lw, list_h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "ACTIVE CUSTOM GAMES  |  1-CLICK AUTO-MOD JOIN",
		x + 12.0f * sc, list_y + 10.0f * sc, v4_px(11.5f, sc), T->pri_r, T->pri_g, T->pri_b, 255, lw - 24.0f * sc);

	if (has_sync_banner)
	{
		float by = list_y + floorf(34.0f * sc);
		char sync_txt[160];
		if (v4->deferred_join_pending)
		{
			snprintf(sync_txt, sizeof(sync_txt), "SYNCING MODS — Syncing Workshop catalog...");
		}
		else
		{
			int have_now = 0, tot_req = v4->pending_join_pack_count > 0 ? v4->pending_join_pack_count : v4->pending_join_total;
			int pk;
			for (pk = 0; pk < v4->pending_join_pack_count && pk < 8; pk++)
			{
				if (v4_pack_is_present_local(v4->pending_join_packs[pk]))
					have_now++;
			}
			snprintf(sync_txt, sizeof(sync_txt), "SYNCING MODS (%d/%d) — Waiting for verified .ofpack download...",
				have_now, tot_req);
		}
		fs_art_draw_glass_panel(art, x + 12.0f * sc, by, lw - 24.0f * sc, 32.0f * sc, 7.0f * sc,
			T->surf_r, T->surf_g, T->surf_b, 240, 56, 189, 248, 210, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, sync_txt,
			x + 22.0f * sc, by + 8.0f * sc, v4_px(9.8f, sc), 56, 189, 248, 255, lw - 184.0f * sc);
		fs_art_pill_button(art, x + lw - 150.0f * sc, by + 5.0f * sc, 138.0f * sc, 22.0f * sc, "CANCEL AUTO-JOIN",
			v4_pt_in(mx, my, x + lw - 150.0f * sc, by + 5.0f * sc, 138.0f * sc, 22.0f * sc),
			0, 239, 68, 68, v4_px(8.5f, sc));
	}

	if (v4->host_modal_open)
	{
		float hy = list_y + 38.0f * sc + banner_off;
		float pw_b = floorf((lw - 56.0f * sc) / 4.0f);
		fs_art_draw_rounded_box(art, x + 12.0f * sc, hy, lw - 24.0f * sc, 102.0f * sc, 8.0f * sc, T->surf_r, T->surf_g, T->surf_b, 244);
		snprintf(line, sizeof(line), "%s  |  %s  |  %s (%s)  |  Packs: %s",
			v4->host_title, k_lobby_filters[1 + (v4->host_ed_idx % 6)], v4->host_map, v4->host_mode,
			v4->host_include_packs ? "Auto-Sync ON" : "Vanilla");
		fs_art_draw_text(art, FS_FONT_BOLD, line, x + 22.0f * sc, hy + 8.0f * sc, v4_px(10.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, lw - 44.0f * sc);
		fs_art_pill_button(art, x + 22.0f * sc, hy + 32.0f * sc, pw_b, 24.0f * sc, "CYCLE EDITION",
			v4_pt_in(mx, my, x + 22.0f * sc, hy + 32.0f * sc, pw_b, 24.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, v4_px(9.0f, sc));
		fs_art_pill_button(art, x + 22.0f * sc + (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc, "CYCLE MAP",
			v4_pt_in(mx, my, x + 22.0f * sc + (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc), 0, T->sec_r, T->sec_g, T->sec_b, v4_px(9.0f, sc));
		fs_art_pill_button(art, x + 22.0f * sc + 2.0f * (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc, "CYCLE MODE",
			v4_pt_in(mx, my, x + 22.0f * sc + 2.0f * (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc), 0, 167, 139, 250, v4_px(9.0f, sc));
		fs_art_pill_button(art, x + 22.0f * sc + 3.0f * (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc,
			v4->host_include_packs ? "PACKS: ON" : "PACKS: OFF",
			v4_pt_in(mx, my, x + 22.0f * sc + 3.0f * (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc),
			v4->host_include_packs, 79, 209, 197, v4_px(9.0f, sc));
		fs_art_button(art, x + 22.0f * sc, hy + 64.0f * sc, 204.0f * sc, 28.0f * sc, "PUBLISH & LAUNCH HOST",
			v4_pt_in(mx, my, x + 22.0f * sc, hy + 64.0f * sc, 204.0f * sc, 28.0f * sc), 1, 34, 197, 94, v4_px(10.0f, sc));
	}

	{
		float ry0 = list_y + (v4->host_modal_open ? 148.0f : 38.0f) * sc + banner_off;
		float rh = floorf(56.0f * sc), rgap = floorf(7.0f * sc);
		int max_r = (int)((list_h - (v4->host_modal_open ? 156.0f : 46.0f) * sc - banner_off) / (rh + rgap));
		if (max_r < 0) max_r = 0;
		for (i = 0; i < v4->lobby_count && shown < max_r; i++)
		{
			const struct fs_lobby_entry *lb = &v4->lobbies[i];
			float ry;
			if (!v4_lobby_matches_filter(lb, v4->lobby_filter_idx)) continue;
			ry = ry0 + (float)shown * (rh + rgap);
			shown++;
			fs_art_draw_rounded_box(art, x + 10.0f * sc, ry, lw - 20.0f * sc, rh, 8.0f * sc, T->surf_r, T->surf_g, T->surf_b, 224);
			snprintf(line, sizeof(line), "[%s] %s", v4_pretty_edition(lb->edition), lb->title);
			fs_art_draw_text(art, FS_FONT_BOLD, line, x + 18.0f * sc, ry + 7.0f * sc, v4_px(12.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, lw - 204.0f * sc);
			snprintf(line, sizeof(line), "%s  |  %s  |  %d/%d Players  |  %s", lb->map_name, lb->gametype, lb->players, lb->max_players, lb->host_gamertag);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, x + 18.0f * sc, ry + 28.0f * sc, v4_px(10.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw - 204.0f * sc);
			if (lb->required_pack_count > 0)
			{
				int have_cnt = 0, cat_cnt = 0, unl_cnt = 0;
				const char *st_lbl = "AUTO-SYNC";
				unsigned char sr = 56, sg = 189, sb = 248;
				v4_classify_lobby_packs(lb, packs, &have_cnt, &cat_cnt, &unl_cnt);
				(void)cat_cnt;
				if (have_cnt == lb->required_pack_count)
				{
					st_lbl = "INSTALLED";
					sr = 52; sg = 211; sb = 153;
				}
				else if (unl_cnt > 0 && packs && packs->catalog_loaded)
				{
					st_lbl = "UNLISTED";
					sr = 245; sg = 166; sb = 35;
				}
				fs_art_draw_pill(art, x + lw - 188.0f * sc, ry + 14.0f * sc, 82.0f * sc, 24.0f * sc, st_lbl,
					T->chrome_r, T->chrome_g, T->chrome_b, 230, sr, sg, sb, 215, sr, sg, sb, 1, v4_px(8.8f, sc));
			}
			else if (lb->mythic_dlc)
			{
				fs_art_draw_pill(art, x + lw - 188.0f * sc, ry + 14.0f * sc, 82.0f * sc, 24.0f * sc, "MYTHIC DLC",
					T->chrome_r, T->chrome_g, T->chrome_b, 230, 245, 166, 35, 215, 245, 166, 35, 1, v4_px(8.4f, sc));
			}
			else if (lb->nat_mode[0])
			{
				int is_rel = (_stricmp(lb->nat_mode, "relay") == 0);
				fs_art_draw_pill(art, x + lw - 188.0f * sc, ry + 14.0f * sc, 82.0f * sc, 24.0f * sc,
					is_rel ? "RELAY" : "DIRECT",
					T->chrome_r, T->chrome_g, T->chrome_b, 230,
					is_rel ? 245 : 52, is_rel ? 166 : 211, is_rel ? 35 : 153, 215,
					is_rel ? 245 : 52, is_rel ? 166 : 211, is_rel ? 35 : 153, 1, v4_px(8.8f, sc));
			}
			fs_art_button(art, x + lw - 98.0f * sc, ry + 12.0f * sc, 80.0f * sc, 28.0f * sc, "JOIN",
				v4_pt_in(mx, my, x + lw - 98.0f * sc, ry + 12.0f * sc, 80.0f * sc, 28.0f * sc), 1, 34, 197, 94, v4_px(10.5f, sc));
		}
		if (shown == 0)
			fs_art_draw_text(art, FS_FONT_REGULAR, "No live lobbies matching this filter right now.",
				x + 14.0f * sc, ry0 + 10.0f * sc, v4_px(11.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw - 28.0f * sc);
	}

	/* Right Top: LFG Beacons */
	fs_art_draw_glass_panel(art, rx, list_y, rw, lfg_h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, 245, 166, 35, 180, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "LOOKING FOR SPARTANS",
		rx + 12.0f * sc, list_y + 10.0f * sc, v4_px(11.5f, sc), 245, 184, 61, 255, rw - 108.0f * sc);
	fs_art_pill_button(art, rx + rw - 92.0f * sc, list_y + 7.0f * sc, 80.0f * sc, 23.0f * sc, "POST LFG",
		v4_pt_in(mx, my, rx + rw - 92.0f * sc, list_y + 7.0f * sc, 80.0f * sc, 23.0f * sc), 1, 245, 166, 35, v4_px(9.5f, sc));
	for (i = 0; i < v4->lfg_count && i < 3; i++)
	{
		float by = list_y + 38.0f * sc + (float)i * floorf(46.0f * sc);
		const struct fs_lfg_entry *b = &v4->lfg[i];
		int can_sq = (b->player_id[0] != '\0');
		fs_art_draw_rounded_box(art, rx + 10.0f * sc, by, rw - 20.0f * sc, 40.0f * sc, 7.0f * sc, T->surf_r, T->surf_g, T->surf_b, 220);
		snprintf(line, sizeof(line), "%s [%s] (+%d)", b->gamertag, v4_pretty_edition(b->edition), b->slots_needed);
		fs_art_draw_text(art, FS_FONT_BOLD, line, rx + 16.0f * sc, by + 5.0f * sc, v4_px(10.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - (can_sq ? 92.0f : 32.0f) * sc);
		fs_art_draw_text(art, FS_FONT_REGULAR, b->message, rx + 16.0f * sc, by + 20.0f * sc, v4_px(9.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - (can_sq ? 92.0f : 32.0f) * sc);
		if (can_sq)
			fs_art_pill_button(art, rx + rw - 68.0f * sc, by + 9.0f * sc, 52.0f * sc, 22.0f * sc, "SQUAD",
				v4_pt_in(mx, my, rx + rw - 68.0f * sc, by + 9.0f * sc, 52.0f * sc, 22.0f * sc), 0, 56, 189, 248, v4_px(8.5f, sc));
	}

	/* Right Bottom: #GLOBAL Comms */
	fs_art_draw_glass_panel(art, rx, chat_y, rw, chat_h, 10.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 234, 167, 139, 250, 175, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "COMMS  |  #GLOBAL",
		rx + 12.0f * sc, chat_y + 10.0f * sc, v4_px(11.0f, sc), 167, 139, 250, 255, rw - 24.0f * sc);
	{
		int start = (live && live->message_count > 5) ? (live->message_count - 5) : 0;
		float cy0 = chat_y + 32.0f * sc;
		float in_y = chat_y + chat_h - 36.0f * sc;
		for (i = start; live && i < live->message_count && cy0 < in_y - 18.0f * sc; i++)
		{
			snprintf(line, sizeof(line), "%s: %s", live->messages[i].sender_name, live->messages[i].body);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, rx + 12.0f * sc, cy0, v4_px(10.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - 24.0f * sc);
			cy0 += 18.0f * sc;
		}
		fs_art_draw_glass_panel(art, rx + 10.0f * sc, in_y, rw - 82.0f * sc, 28.0f * sc, 6.0f * sc,
			T->surf_r, T->surf_g, T->surf_b, 240, v4->chat_focused ? 167 : T->border_r, v4->chat_focused ? 139 : T->border_g, v4->chat_focused ? 250 : T->border_b, 210, v4->chat_focused);
		fs_art_draw_text(art, FS_FONT_REGULAR, v4->chat_draft[0] ? v4->chat_draft : "Type message...",
			rx + 18.0f * sc, in_y + 6.0f * sc, v4_px(10.0f, sc), v4->chat_draft[0] ? T->txt_r : T->mut_r,
			v4->chat_draft[0] ? T->txt_g : T->mut_g, v4->chat_draft[0] ? T->txt_b : T->mut_b, 255, rw - 96.0f * sc);
		fs_art_button(art, rx + rw - 66.0f * sc, in_y, 56.0f * sc, 28.0f * sc, "SEND",
			v4_pt_in(mx, my, rx + rw - 66.0f * sc, in_y, 56.0f * sc, 28.0f * sc), 1, 167, 139, 250, v4_px(10.0f, sc));
	}
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
}

int fs_social_v4_click_lobbies(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act)
{
	float s = w / 860.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.65f ? 1.65f : s);
	float top_h = floorf(34.0f * sc), gap = floorf(10.0f * sc);
	float lw = floorf((w - gap) * 0.62f), rw = w - lw - gap, rx = x + lw + gap;
	float list_y = y + top_h + gap, list_h = h - top_h - gap;
	float lfg_h = floorf(list_h * 0.44f), chat_y = list_y + lfg_h + gap, chat_h = (y + h) - chat_y;
	int has_sync_banner = 0;
	float banner_off = 0.0f;
	int i, shown = 0;

	(void)packs;
	if (!out_act) return 0;
	memset(out_act, 0, sizeof(*out_act));

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	has_sync_banner = (v4->pending_join_slug[0] != '\0' || v4->deferred_join_pending != 0);
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	banner_off = has_sync_banner ? floorf(38.0f * sc) : 0.0f;

	if (has_sync_banner)
	{
		float by = list_y + floorf(34.0f * sc);
		if (v4_pt_in(mx, my, x + lw - 150.0f * sc, by + 5.0f * sc, 138.0f * sc, 22.0f * sc))
		{
			out_act->kind = FS_V4_ACT_CANCEL_AUTO_JOIN;
			return 1;
		}
	}

	for (i = 0; i < 7; i++)
	{
		float fx = x + (float)i * floorf(76.0f * sc);
		if (v4_pt_in(mx, my, fx, y, floorf(72.0f * sc), floorf(28.0f * sc)))
		{
			v4->lobby_filter_idx = i;
			return 1;
		}
	}
	if (v4_pt_in(mx, my, x + w - 134.0f * sc, y, 134.0f * sc, 28.0f * sc))
	{
		v4->host_modal_open = !v4->host_modal_open;
		return 1;
	}
	if (v4_pt_in(mx, my, x + w - 234.0f * sc, y, 92.0f * sc, 28.0f * sc))
	{
#ifdef _WIN32
		InterlockedExchange(&v4->req_refresh, 1);
		if (v4->ev) SetEvent((HANDLE)v4->ev);
#endif
		out_act->kind = FS_V4_ACT_TOAST;
		snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Refreshing live lobbies from HaloStats.cc...");
		return 1;
	}
	if (v4->host_active && v4_pt_in(mx, my, x + w - 344.0f * sc, y, 102.0f * sc, 28.0f * sc))
	{
#ifdef _WIN32
		InterlockedExchange(&v4->req_post_kind, 8);
		if (v4->ev) SetEvent((HANDLE)v4->ev);
#endif
		v4->host_active = 0;
		out_act->kind = FS_V4_ACT_TOAST;
		snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Closed live lobby listing.");
		return 1;
	}
	if (v4->host_modal_open)
	{
		static const char *const k_host_maps[6] = { "Blood Gulch", "Hang Em High", "Sidewinder", "Battle Creek", "Chill Out", "Prisoner" };
		static const char *const k_host_modes[5] = { "CTF", "Slayer", "King of the Hill", "Firefight", "Forge" };
		float hy = list_y + 38.0f * sc + banner_off;
		float pw_b = floorf((lw - 56.0f * sc) / 4.0f);
		if (v4_pt_in(mx, my, x + 22.0f * sc, hy + 32.0f * sc, pw_b, 24.0f * sc))
		{
			v4->host_ed_idx = (v4->host_ed_idx + 1) % 6;
			return 1;
		}
		if (v4_pt_in(mx, my, x + 22.0f * sc + (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc))
		{
			v4->host_map_idx = (v4->host_map_idx + 1) % 6;
			snprintf(v4->host_map, sizeof(v4->host_map), "%s", k_host_maps[v4->host_map_idx]);
			return 1;
		}
		if (v4_pt_in(mx, my, x + 22.0f * sc + 2.0f * (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc))
		{
			v4->host_mode_idx = (v4->host_mode_idx + 1) % 5;
			snprintf(v4->host_mode, sizeof(v4->host_mode), "%s", k_host_modes[v4->host_mode_idx]);
			return 1;
		}
		if (v4_pt_in(mx, my, x + 22.0f * sc + 3.0f * (pw_b + 6.0f * sc), hy + 32.0f * sc, pw_b, 24.0f * sc))
		{
			v4->host_include_packs = !v4->host_include_packs;
			return 1;
		}
		if (v4_pt_in(mx, my, x + 22.0f * sc, hy + 64.0f * sc, 204.0f * sc, 28.0f * sc))
		{
			const char *ed_slug = k_lobby_slugs[1 + (v4->host_ed_idx % 4)];
#ifdef _WIN32
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", ed_slug);
			snprintf(v4->post_p2, sizeof(v4->post_p2), "%s", v4->host_title);
			snprintf(v4->post_p3, sizeof(v4->post_p3), "%s", v4->host_map);
			snprintf(v4->post_p4, sizeof(v4->post_p4), "%s", v4->host_mode);
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			InterlockedExchange(&v4->req_post_kind, 2);
			if (v4->ev) SetEvent((HANDLE)v4->ev);
#endif
			v4->host_modal_open = 0;
			v4->host_active = 1;
			out_act->kind = FS_V4_ACT_HOST_LOBBY;
			snprintf(out_act->slug, sizeof(out_act->slug), "%s", ed_slug);
			return 1;
		}
	}

	{
		float ry0 = list_y + (v4->host_modal_open ? 148.0f : 38.0f) * sc + banner_off;
		float rh = floorf(56.0f * sc), rgap = floorf(7.0f * sc);
		int max_r = (int)((list_h - (v4->host_modal_open ? 156.0f : 46.0f) * sc - banner_off) / (rh + rgap));
		int lcnt, match_idx = -1;
		if (max_r < 0) max_r = 0;
#ifdef _WIN32
		if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		lcnt = v4->lobby_count;
		for (i = 0; i < lcnt && shown < max_r; i++)
		{
			float ry;
			if (!v4_lobby_matches_filter(&v4->lobbies[i], v4->lobby_filter_idx)) continue;
			ry = ry0 + (float)shown * (rh + rgap);
			shown++;
			if (v4_pt_in(mx, my, x + lw - 98.0f * sc, ry + 12.0f * sc, 80.0f * sc, 28.0f * sc))
			{
				match_idx = i;
				break;
			}
		}
#ifdef _WIN32
		if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
		if (match_idx >= 0)
		{
			out_act->kind = FS_V4_ACT_JOIN_LOBBY;
			out_act->int_arg = match_idx;
			return 1;
		}
	}

	if (v4_pt_in(mx, my, rx + rw - 92.0f * sc, list_y + 7.0f * sc, 80.0f * sc, 23.0f * sc))
	{
#ifdef _WIN32
		if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
		snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", v4->lobby_filter_idx > 0 ? k_lobby_slugs[v4->lobby_filter_idx] : "faberce");
		snprintf(v4->post_p2, sizeof(v4->post_p2), "Looking for Spartans to squad up!");
		if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
		InterlockedExchange(&v4->req_post_kind, 1);
		if (v4->ev) SetEvent((HANDLE)v4->ev);
#endif
		out_act->kind = FS_V4_ACT_TOAST;
		snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Posted Looking for Spartans beacon!");
		return 1;
	}

	for (i = 0; i < v4->lfg_count && i < 3; i++)
	{
		float by = list_y + 38.0f * sc + (float)i * floorf(46.0f * sc);
		if (v4->lfg[i].player_id[0] &&
			v4_pt_in(mx, my, rx + rw - 68.0f * sc, by + 9.0f * sc, 52.0f * sc, 22.0f * sc))
		{
#ifdef _WIN32
			if (!v4->preview_mode)
			{
				if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
				snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", v4->lfg[i].player_id);
				if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
				InterlockedExchange(&v4->req_post_kind, 7);
				if (v4->ev) SetEvent((HANDLE)v4->ev);
			}
#endif
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Joining %s's Fireteam...", v4->lfg[i].gamertag);
			return 1;
		}
	}

	{
		float in_y = chat_y + chat_h - 36.0f * sc;
		if (v4_pt_in(mx, my, rx + 10.0f * sc, in_y, rw - 82.0f * sc, 28.0f * sc))
		{
			v4->chat_focused = 1;
			v4->rail_chat_focused = 0;
			return 1;
		}
		if (v4_pt_in(mx, my, rx + rw - 66.0f * sc, in_y, 56.0f * sc, 28.0f * sc))
		{
			if (live && v4->chat_draft[0])
			{
				fs_faberlive_send_chat(live, live->selected_room, v4->chat_draft);
				v4->chat_draft[0] = '\0';
			}
			return 1;
		}
	}
	v4->chat_focused = 0;
	return 0;
}

/* Collapsible right-side fireteam dock. */

void fs_social_v4_render_fireteam_rail(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 234.0f;
	float sc = s < 0.85f ? 0.85f : (s > 1.12f ? 1.12f : s);
	const char *self_pid = live ? fs_faberlive_active_profile_id(live) : "";
	int in_party, is_leader;
	float row_y = y + 88.0f * sc;
	float fr_y = row_y + 190.0f * sc;
	float in_y = y + h - 38.0f * sc;
	int i;
	char hdr[64], line[120];

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	in_party = (v4->party_id[0] != '\0');
	is_leader = (!in_party || !live || !v4->party_leader_id[0] ||
		strcmp(v4->party_leader_id, (self_pid && self_pid[0]) ? self_pid : live->player_id) == 0 ||
		strcmp(v4->party_leader_id, "SELF") == 0);

	fs_art_draw_glass_panel(art, x, y, w, h, 11.0f * sc,
		T->chrome_r, T->chrome_g, T->chrome_b, 240, T->pri_r, T->pri_g, T->pri_b, 190, 0);
	snprintf(hdr, sizeof(hdr), "FIRETEAM (%d / 8)", in_party ? v4->party_member_count : 1);
	fs_art_draw_text(art, FS_FONT_HALO, hdr, x + 12.0f * sc, y + 10.0f * sc, v4_px(12.5f, sc), T->pri_r, T->pri_g, T->pri_b, 255, w - 24.0f * sc);

	if (!in_party)
	{
		row_y = y + 66.0f * sc;
		fr_y = row_y + 186.0f * sc;
		fs_art_button(art, x + 10.0f * sc, y + 34.0f * sc, w - 20.0f * sc, 26.0f * sc, "+ CREATE FIRETEAM",
			v4_pt_in(mx, my, x + 10.0f * sc, y + 34.0f * sc, w - 20.0f * sc, 26.0f * sc), 1, 34, 197, 94, v4_px(10.0f, sc));
	}
	else
	{
		float hw = floorf((w - 26.0f * sc) * 0.5f);
		char ed_lbl[32], code_lbl[32];
		fs_art_button(art, x + 10.0f * sc, y + 34.0f * sc, hw, 24.0f * sc, is_leader ? "LAUNCH" : "READY",
			v4_pt_in(mx, my, x + 10.0f * sc, y + 34.0f * sc, hw, 24.0f * sc), 1, 34, 197, 94, v4_px(9.5f, sc));
		fs_art_pill_button(art, x + 16.0f * sc + hw, y + 34.0f * sc, hw, 24.0f * sc, "LEAVE",
			v4_pt_in(mx, my, x + 16.0f * sc + hw, y + 34.0f * sc, hw, 24.0f * sc), 0, 239, 68, 68, v4_px(9.5f, sc));
		snprintf(ed_lbl, sizeof(ed_lbl), "ED: %s", v4_pretty_edition(v4->party_target_edition));
		snprintf(code_lbl, sizeof(code_lbl), "%s", v4->party_id);
		fs_art_pill_button(art, x + 10.0f * sc, y + 62.0f * sc, hw, 20.0f * sc, ed_lbl,
			v4_pt_in(mx, my, x + 10.0f * sc, y + 62.0f * sc, hw, 20.0f * sc), 0, 56, 189, 248, v4_px(8.5f, sc));
		fs_art_pill_button(art, x + 16.0f * sc + hw, y + 62.0f * sc, hw, 20.0f * sc, code_lbl,
			v4_pt_in(mx, my, x + 16.0f * sc + hw, y + 62.0f * sc, hw, 20.0f * sc), 0, T->sec_r, T->sec_g, T->sec_b, v4_px(8.5f, sc));
	}

	/* Fireteam Slots */
	if (in_party)
	{
		for (i = 0; i < v4->party_member_count && i < 5; i++)
		{
			const struct fs_party_member *pm = &v4->party_members[i];
			float ry = row_y + (float)i * 37.0f * sc;
			int is_m_leader = (v4->party_leader_id[0] && strcmp(pm->player_id, v4->party_leader_id) == 0);
			int can_kick = (is_leader && self_pid && strcmp(pm->player_id, self_pid) != 0 && strcmp(pm->player_id, "SELF") != 0);
			char tag_disp[48];
			snprintf(tag_disp, sizeof(tag_disp), "%s%s", is_m_leader ? "[L] " : "", pm->gamertag);
			fs_art_draw_rounded_box(art, x + 10.0f * sc, ry, w - 20.0f * sc, 33.0f * sc, 7.0f * sc, T->surf_r, T->surf_g, T->surf_b, 226);
			if (cos_ctx)
				fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, pm->nameplate, x + 12.0f * sc, ry + 2.0f * sc, w - 24.0f * sc, 29.0f * sc, 5.5f * sc, 0, 88);
			fs_art_draw_text(art, FS_FONT_BOLD, tag_disp, x + 18.0f * sc, ry + 5.0f * sc, v4_px(10.0f, sc), 255, 255, 255, 255, w - (can_kick ? 92.0f : 72.0f) * sc);
			fs_art_draw_text(art, FS_FONT_BOLD, pm->ready ? "READY" : "WAIT", x + w - (can_kick ? 72.0f : 52.0f) * sc, ry + 9.0f * sc,
				v4_px(8.8f, sc), pm->ready ? 52 : 245, pm->ready ? 211 : 166, pm->ready ? 153 : 35, 255, 42.0f * sc);
			if (can_kick)
				fs_art_pill_button(art, x + w - 30.0f * sc, ry + 6.0f * sc, 18.0f * sc, 20.0f * sc, "X",
					v4_pt_in(mx, my, x + w - 30.0f * sc, ry + 6.0f * sc, 18.0f * sc, 20.0f * sc), 0, 239, 68, 68, v4_px(8.5f, sc));
		}
	}
	else if (live)
	{
		fs_art_draw_rounded_box(art, x + 10.0f * sc, row_y, w - 20.0f * sc, 37.0f * sc, 7.0f * sc, T->surf_r, T->surf_g, T->surf_b, 226);
		if (cos_ctx)
			fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, live->cosmetics.nameplate, x + 12.0f * sc, row_y + 2.0f * sc, w - 24.0f * sc, 33.0f * sc, 5.5f * sc, 0, 96);
		fs_art_draw_text(art, FS_FONT_BOLD, live->gamertag[0] ? live->gamertag : "Spartan",
			x + 18.0f * sc, row_y + 10.0f * sc, v4_px(11.0f, sc), 255, 255, 255, 255, w - 36.0f * sc);
	}

	/* Online Friends / Spartans */
	fs_art_draw_text(art, FS_FONT_BOLD, "ONLINE FRIENDS", x + 12.0f * sc, fr_y, v4_px(10.0f, sc), T->sec_r, T->sec_g, T->sec_b, 255, w - 24.0f * sc);
	if (live && live->friend_count > 0)
	{
		int max_f = (int)((in_y - fr_y - 24.0f * sc) / (36.0f * sc));
		for (i = 0; i < live->friend_count && i < max_f; i++)
		{
			const struct fs_friend_entry *fe = &live->friends[i];
			float fy = fr_y + 18.0f * sc + (float)i * 36.0f * sc;
			fs_art_draw_rounded_box(art, x + 10.0f * sc, fy, w - 20.0f * sc, 32.0f * sc, 6.0f * sc, T->surf_r, T->surf_g, T->surf_b, 200);
			fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag, x + 16.0f * sc, fy + 4.0f * sc, v4_px(10.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 76.0f * sc);
			snprintf(line, sizeof(line), "%s", fe->active_game[0] ? v4_pretty_edition(fe->active_game) : (fe->online ? "Hub" : "Offline"));
			fs_art_draw_text(art, FS_FONT_REGULAR, line, x + 16.0f * sc, fy + 17.0f * sc, v4_px(8.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, w - 76.0f * sc);
			if (fe->online)
				fs_art_pill_button(art, x + w - 58.0f * sc, fy + 6.0f * sc, 44.0f * sc, 20.0f * sc, "JOIN",
					v4_pt_in(mx, my, x + w - 58.0f * sc, fy + 6.0f * sc, 44.0f * sc, 20.0f * sc), 0, 52, 211, 153, v4_px(8.5f, sc));
		}
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "Add friends in 05 SPARTAN to join & invite!",
			x + 12.0f * sc, fr_y + 20.0f * sc, v4_px(9.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, w - 24.0f * sc);
	}

	/* Quick Fireteam Chat */
	fs_art_draw_glass_panel(art, x + 10.0f * sc, in_y, w - 20.0f * sc, 28.0f * sc, 6.0f * sc,
		T->surf_r, T->surf_g, T->surf_b, 240, v4->rail_chat_focused ? 52 : T->border_r,
		v4->rail_chat_focused ? 211 : T->border_g, v4->rail_chat_focused ? 153 : T->border_b, 210, v4->rail_chat_focused);
	fs_art_draw_text(art, FS_FONT_REGULAR, v4->rail_chat_draft[0] ? v4->rail_chat_draft : "Quick Fireteam chat...",
		x + 16.0f * sc, in_y + 6.0f * sc, v4_px(9.5f, sc), v4->rail_chat_draft[0] ? T->txt_r : T->mut_r,
		v4->rail_chat_draft[0] ? T->txt_g : T->mut_g, v4->rail_chat_draft[0] ? T->txt_b : T->mut_b, 255, w - 32.0f * sc);
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
}

int fs_social_v4_click_fireteam_rail(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act)
{
	float s = w / 234.0f;
	float sc = s < 0.85f ? 0.85f : (s > 1.12f ? 1.12f : s);
	const char *self_pid_raw = live ? fs_faberlive_active_profile_id(live) : "";
	const char *self_pid = (self_pid_raw && self_pid_raw[0]) ? self_pid_raw : (live ? live->player_id : "");
	int in_party, is_leader, cur_ready = 0;
	char target_ed[24] = "faberce";
	float row_y = y + 88.0f * sc;
	float fr_y = row_y + 190.0f * sc;
	float in_y = y + h - 38.0f * sc;
	int i;

	if (!out_act) return 0;
	memset(out_act, 0, sizeof(*out_act));

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	in_party = (v4->party_id[0] != '\0');
	if (!in_party)
	{
		row_y = y + 66.0f * sc;
		fr_y = row_y + 186.0f * sc;
	}
	is_leader = (!in_party || !live || !v4->party_leader_id[0] ||
		strcmp(v4->party_leader_id, self_pid) == 0 || strcmp(v4->party_leader_id, "SELF") == 0);
	if (v4->party_target_edition[0])
		snprintf(target_ed, sizeof(target_ed), "%s", v4->party_target_edition);
	for (i = 0; i < v4->party_member_count && i < FS_MAX_PARTY; i++)
	{
		if (strcmp(v4->party_members[i].player_id, self_pid) == 0)
		{
			cur_ready = v4->party_members[i].ready ? 1 : 0;
			break;
		}
	}
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif

	if (!in_party && v4_pt_in(mx, my, x + 10.0f * sc, y + 34.0f * sc, w - 20.0f * sc, 26.0f * sc))
	{
#ifdef _WIN32
		if (!v4->preview_mode)
		{
			static const char *const k_dock_ed[4] = { "faberce", "openforge", "spv3", "opence" };
			static const char *const k_host_ed[4] = { "faberce", "openforge", "spv3", "stubbs" };
			const char *ed = "faberce";
			if (v4->party_target_edition[0])
				ed = v4->party_target_edition;
			else if (v4->lobby_filter_idx >= 1 && v4->lobby_filter_idx <= 4)
				ed = k_dock_ed[v4->lobby_filter_idx - 1];
			else if (v4->host_ed_idx >= 0 && v4->host_ed_idx < 4)
				ed = k_host_ed[v4->host_ed_idx];
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", ed);
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			InterlockedExchange(&v4->req_post_kind, 3);
			if (v4->ev) SetEvent((HANDLE)v4->ev);
		}
#endif
		out_act->kind = FS_V4_ACT_TOAST;
		snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Created Fireteam party!");
		return 1;
	}
	if (in_party)
	{
		float hw = floorf((w - 26.0f * sc) * 0.5f);
		if (v4_pt_in(mx, my, x + 10.0f * sc, y + 62.0f * sc, hw, 20.0f * sc) && is_leader)
		{
			static const char *const k_ft_eds[6] = { "faberce", "openforge", "spv3", "opence", "faberh3", "faberodst" };
			int cur_ei = 0, ei;
			for (ei = 0; ei < 6; ei++) { if (_stricmp(target_ed, k_ft_eds[ei]) == 0) { cur_ei = ei; break; } }
			cur_ei = (cur_ei + 1) % 6;
#ifdef _WIN32
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(v4->party_target_edition, sizeof(v4->party_target_edition), "%s", k_ft_eds[cur_ei]);
			snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", k_ft_eds[cur_ei]);
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			if (!v4->preview_mode) { InterlockedExchange(&v4->req_post_kind, 9); if (v4->ev) SetEvent((HANDLE)v4->ev); }
#else
			snprintf(v4->party_target_edition, sizeof(v4->party_target_edition), "%s", k_ft_eds[cur_ei]);
#endif
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Fireteam target set to %s", v4_pretty_edition(k_ft_eds[cur_ei]));
			return 1;
		}
		if (v4_pt_in(mx, my, x + 16.0f * sc + hw, y + 62.0f * sc, hw, 20.0f * sc))
		{
			SDL_SetClipboardText(v4->party_id);
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Copied Fireteam code: %s", v4->party_id);
			return 1;
		}
		if (v4_pt_in(mx, my, x + 10.0f * sc, y + 34.0f * sc, hw, 24.0f * sc))
		{
			if (is_leader)
			{
#ifdef _WIN32
				if (!v4->preview_mode)
				{
					if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
					snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", target_ed);
					v4->post_p3[0] = '\0';
					v4->post_p4[0] = '\0';
					if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
					InterlockedExchange(&v4->req_post_kind, 6);
					if (v4->ev) SetEvent((HANDLE)v4->ev);
				}
#endif
				out_act->kind = FS_V4_ACT_LAUNCH_FIRETEAM;
				snprintf(out_act->slug, sizeof(out_act->slug), "%s", target_ed);
				return 1;
			}
			else
			{
				int next_ready = cur_ready ? 0 : 1;
#ifdef _WIN32
				if (!v4->preview_mode)
				{
					if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
					snprintf(v4->post_p1, sizeof(v4->post_p1), "%d", next_ready);
					if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
					InterlockedExchange(&v4->req_post_kind, 4);
					if (v4->ev) SetEvent((HANDLE)v4->ev);
				}
#endif
				out_act->kind = FS_V4_ACT_TOAST;
				snprintf(out_act->str_arg, sizeof(out_act->str_arg),
					next_ready ? "Marked Ready in Fireteam." : "Marked Not Ready in Fireteam.");
				return 1;
			}
		}
		if (v4_pt_in(mx, my, x + 16.0f * sc + hw, y + 34.0f * sc, hw, 24.0f * sc))
		{
#ifdef _WIN32
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			v4->party_id[0] = '\0';
			v4->party_member_count = 0;
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			if (!v4->preview_mode) { InterlockedExchange(&v4->req_post_kind, 5); if (v4->ev) SetEvent((HANDLE)v4->ev); }
#else
			v4->party_id[0] = '\0';
			v4->party_member_count = 0;
#endif
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Left Fireteam.");
			return 1;
		}
		if (is_leader)
		{
			for (i = 0; i < v4->party_member_count && i < 5; i++)
			{
				float ry = row_y + (float)i * 37.0f * sc;
				const char *mpid = v4->party_members[i].player_id;
				if (self_pid && strcmp(mpid, self_pid) != 0 &&
					v4_pt_in(mx, my, x + w - 30.0f * sc, ry + 6.0f * sc, 18.0f * sc, 20.0f * sc))
				{
#ifdef _WIN32
					if (!v4->preview_mode)
					{
						if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
						snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", mpid);
						if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
						InterlockedExchange(&v4->req_post_kind, 10);
						if (v4->ev) SetEvent((HANDLE)v4->ev);
					}
#endif
					out_act->kind = FS_V4_ACT_TOAST;
					snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Removed %s from Fireteam.", v4->party_members[i].gamertag);
					return 1;
				}
			}
		}
	}

	if (live && live->friend_count > 0)
	{
		int max_f = (int)((in_y - fr_y - 24.0f * sc) / (36.0f * sc));
		for (i = 0; i < live->friend_count && i < max_f; i++)
		{
			float fy = fr_y + 18.0f * sc + (float)i * 36.0f * sc;
			if (live->friends[i].online && v4_pt_in(mx, my, x + w - 58.0f * sc, fy + 6.0f * sc, 44.0f * sc, 20.0f * sc))
			{
#ifdef _WIN32
				if (!v4->preview_mode)
				{
					if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
					snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", live->friends[i].player_id);
					if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
					InterlockedExchange(&v4->req_post_kind, 7);
					if (v4->ev) SetEvent((HANDLE)v4->ev);
				}
#endif
				out_act->kind = FS_V4_ACT_TOAST;
				snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Joining %s's Fireteam...", live->friends[i].gamertag);
				return 1;
			}
		}
	}

	if (v4_pt_in(mx, my, x + 10.0f * sc, in_y, w - 20.0f * sc, 28.0f * sc))
	{
		v4->rail_chat_focused = 1;
		v4->chat_focused = 0;
		return 1;
	}
	v4->rail_chat_focused = 0;
	return 0;
}

int fs_social_v4_handle_text_input(struct fs_social_v4_state *v4, const char *text)
{
	char *dst = NULL;
	size_t cap = 0, len;
	if (!v4 || !text || !text[0]) return 0;
	if (v4->chat_focused) { dst = v4->chat_draft; cap = sizeof(v4->chat_draft); }
	else if (v4->rail_chat_focused) { dst = v4->rail_chat_draft; cap = sizeof(v4->rail_chat_draft); }
	else return 0;
	len = strlen(dst);
	while (*text && len + 1 < cap)
	{
		unsigned char c = (unsigned char)*text++;
		if (c >= 32 && c < 127) dst[len++] = (char)c;
	}
	dst[len] = '\0';
	return 1;
}

int fs_social_v4_handle_backspace(struct fs_social_v4_state *v4)
{
	char *dst = NULL;
	size_t len;
	if (!v4) return 0;
	if (v4->chat_focused) dst = v4->chat_draft;
	else if (v4->rail_chat_focused) dst = v4->rail_chat_draft;
	else return 0;
	len = strlen(dst);
	if (len > 0) dst[len - 1] = '\0';
	return 1;
}

int fs_social_v4_handle_return(struct fs_social_v4_state *v4, struct fs_faberlive_state *live)
{
	if (!v4) return 0;
	if (v4->chat_focused && v4->chat_draft[0])
	{
		if (live) fs_faberlive_send_chat(live, live->selected_room, v4->chat_draft);
		v4->chat_draft[0] = '\0';
		return 1;
	}
	if (v4->rail_chat_focused && v4->rail_chat_draft[0])
	{
		if (live) fs_faberlive_send_chat(live, live->selected_room, v4->rail_chat_draft);
		v4->rail_chat_draft[0] = '\0';
		return 1;
	}
	return 0;
}

void fs_social_v4_voice_signal_async(
	struct fs_social_v4_state *v4,
	const char *stun_ep,
	const char *lan_ep,
	int muted)
{
	if (!v4) return;
#ifdef _WIN32
	if (v4->preview_mode) return;
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
	snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", stun_ep ? stun_ep : "");
	snprintf(v4->post_p2, sizeof(v4->post_p2), "%s", lan_ep ? lan_ep : "");
	snprintf(v4->post_p3, sizeof(v4->post_p3), "%d", muted ? 1 : 0);
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
	InterlockedExchange(&v4->req_post_kind, 11);
	if (v4->ev) SetEvent((HANDLE)v4->ev);
#else
	(void)stun_ep; (void)lan_ep; (void)muted;
#endif
}

void fs_social_v4_render_fireteam_blade(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float sc = v4_scale(w, h);
	float gap = floorf(12.0f * sc);
	float lw = floorf((w - gap) * 0.54f);
	float rx = x + lw + gap;
	float rw = w - lw - gap;
	float fr_h = floorf((h - gap) * 0.52f);
	float chat_y = y + fr_h + gap;
	float chat_h = h - fr_h - gap;
	float pad = floorf(14.0f * sc);
	float ctrl_y = y + floorf(44.0f * sc);
	float voice_y = ctrl_y + floorf(38.0f * sc);
	float voice_h = floorf(42.0f * sc);
	float slot_y0 = voice_y + voice_h + floorf(10.0f * sc);
	float slot_area_h = (y + h - pad) - slot_y0;
	float slot_gap = floorf(7.0f * sc);
	float slot_h;
	const char *self_pid_raw = live ? fs_faberlive_active_profile_id(live) : "";
	const char *self_pid = (self_pid_raw && self_pid_raw[0]) ? self_pid_raw : (live ? live->player_id : "");
	struct fs_voice_ctx *vc = v4 ? v4->voice_ref : NULL;
	int in_party, is_leader, i, mem_n, filled_n;
	int mic_muted = vc ? vc->mic_muted : 0;
	int ptt_on = (v4 && v4->cfg_ref) ? v4->cfg_ref->voice_push_to_talk : (vc ? vc->push_to_talk : 1);
	int ch_game = (v4 && v4->cfg_ref) ? v4->cfg_ref->voice_channel_mode : (vc ? vc->channel_mode : 0);
	float mic_lvl = vc ? fs_voice_get_input_level(vc) : 0.0f;
	char hdr[64], line[160];

	if (!art || !v4) return;

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	in_party = (v4->party_id[0] != '\0');
	mem_n = in_party ? v4->party_member_count : 1;
	filled_n = in_party ? v4->party_member_count : (live ? 1 : 0);
	if (filled_n < 0) filled_n = 0;
	if (filled_n > FS_MAX_PARTY) filled_n = FS_MAX_PARTY;
	slot_h = (filled_n <= 5) ? floorf(64.0f * sc) : floorf((slot_area_h - slot_gap * 7.0f) / 8.0f);
	if (slot_h < floorf(34.0f * sc)) slot_h = floorf(34.0f * sc);
	is_leader = (!in_party || !live || !v4->party_leader_id[0] ||
		strcmp(v4->party_leader_id, self_pid) == 0 ||
		strcmp(v4->party_leader_id, "SELF") == 0);

	/* Left Column: Squad Roster & Fireteam Controls */
	fs_art_draw_glass_panel(art, x, y, lw, h, 12.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 236, 52, 211, 153, 195, 0);
	snprintf(hdr, sizeof(hdr), "FIRETEAM (%d / 8)", mem_n);
	fs_art_draw_text(art, FS_FONT_HALO, hdr, x + pad, y + 11.0f * sc, v4_px(17.0f, sc), 52, 211, 153, 255, lw * 0.55f);
	fs_art_draw_text_right(art, FS_FONT_BOLD, in_party ? (is_leader ? "SQUAD LEADER" : "SQUAD MEMBER") : "SOLO LOBBY",
		x + lw - pad, y + 15.0f * sc, v4_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw * 0.40f);

	if (!in_party)
	{
		fs_art_button(art, x + pad, ctrl_y, lw - pad * 2.0f, floorf(32.0f * sc), "+ CREATE FIRETEAM",
			v4_pt_in(mx, my, x + pad, ctrl_y, lw - pad * 2.0f, floorf(32.0f * sc)), 1, 34, 197, 94, v4_px(11.5f, sc));
	}
	else
	{
		float bgap = floorf(8.0f * sc);
		float bw = floorf((lw - pad * 2.0f - bgap * 3.0f) * 0.25f);
		float bx = x + pad;
		float bh = floorf(31.0f * sc);
		char ed_lbl[36];
		fs_art_button(art, bx, ctrl_y, bw, bh, is_leader ? "LAUNCH" : "READY",
			v4_pt_in(mx, my, bx, ctrl_y, bw, bh), 1, 34, 197, 94, v4_px(10.5f, sc));
		bx += bw + bgap;
		fs_art_pill_button(art, bx, ctrl_y, bw, bh, "LEAVE",
			v4_pt_in(mx, my, bx, ctrl_y, bw, bh), 0, 239, 68, 68, v4_px(10.0f, sc));
		bx += bw + bgap;
		snprintf(ed_lbl, sizeof(ed_lbl), "ED: %s", v4_pretty_edition(v4->party_target_edition));
		fs_art_pill_button(art, bx, ctrl_y, bw, bh, ed_lbl,
			v4_pt_in(mx, my, bx, ctrl_y, bw, bh), 0, 56, 189, 248, v4_px(9.5f, sc));
		bx += bw + bgap;
		fs_art_pill_button(art, bx, ctrl_y, bw, bh, "COPY INVITE",
			v4_pt_in(mx, my, bx, ctrl_y, bw, bh), 0, T->sec_r, T->sec_g, T->sec_b, v4_px(9.5f, sc));
	}

	/* Party Voice Control Bar */
	{
		float vbw = lw - pad * 2.0f;
		float vbx = x + pad;
		float btn_h = floorf(26.0f * sc);
		float btn_y = voice_y + floorf((voice_h - btn_h) * 0.5f);
		float meter_w = floorf(56.0f * sc);
		float seg_w = floorf(6.0f * sc);
		float mbw = floorf(84.0f * sc);
		float ptt_w = floorf(82.0f * sc);
		float ch_w = floorf(94.0f * sc);
		const char *st_lbl = (mic_muted) ? "MIC MUTED" : ((vc && vc->party_connected) ? "P2P ENCRYPTED" : "VOICE READY");
		unsigned char sr = mic_muted ? 248 : ((vc && vc->party_connected) ? 52 : 56);
		unsigned char sg = mic_muted ? 113 : ((vc && vc->party_connected) ? 211 : 189);
		unsigned char sb = mic_muted ? 113 : ((vc && vc->party_connected) ? 153 : 248);
		int k;

		fs_art_draw_rounded_box(art, vbx, voice_y, vbw, voice_h, 8.0f * sc, 12, 24, 34, 232);
		fs_art_draw_rounded_outline(art, vbx, voice_y, vbw, voice_h, 8.0f * sc, sr, sg, sb, 185);

		/* Live mic level mini-bars */
		for (k = 0; k < 6; k++)
		{
			float thresh = (float)(k + 1) / 6.0f;
			int lit = (!mic_muted && ((vc && vc->preview_talking) ? (k < 4) : (mic_lvl >= thresh * 0.85f)));
			float bh = floorf((6.0f + (float)k * 2.8f) * sc);
			fs_art_draw_rounded_box(art, vbx + 8.0f * sc + (float)k * (seg_w + 2.5f * sc),
				voice_y + (voice_h - bh) * 0.5f, seg_w, bh, 1.5f,
				lit ? (k >= 5 ? 245 : 52) : 52,
				lit ? (k >= 5 ? 166 : 211) : 68,
				lit ? (k >= 5 ? 35 : 153) : 84,
				lit ? 255 : 150);
		}
		vbx += meter_w + 6.0f * sc;
		fs_art_pill_button(art, vbx, btn_y, mbw, btn_h, mic_muted ? "MUTED" : "LIVE MIC",
			v4_pt_in(mx, my, vbx, btn_y, mbw, btn_h), !mic_muted, mic_muted ? 239 : 52, mic_muted ? 68 : 211, mic_muted ? 68 : 153, v4_px(9.5f, sc));
		vbx += mbw + 6.0f * sc;
		fs_art_pill_button(art, vbx, btn_y, ptt_w, btn_h, ptt_on ? "PTT [V]" : "OPEN MIC",
			v4_pt_in(mx, my, vbx, btn_y, ptt_w, btn_h), ptt_on, 56, 189, 248, v4_px(9.5f, sc));
		vbx += ptt_w + 6.0f * sc;
		fs_art_pill_button(art, vbx, btn_y, ch_w, btn_h, ch_game ? "GAME CHAT" : "PARTY CHAT",
			v4_pt_in(mx, my, vbx, btn_y, ch_w, btn_h), !ch_game, 167, 139, 250, v4_px(9.0f, sc));

		if (x + pad + vbw - (vbx + ch_w) > floorf(98.0f * sc))
		{
			fs_art_draw_pill(art, x + pad + vbw - 108.0f * sc, btn_y, 102.0f * sc, btn_h, st_lbl,
				10, 26, 36, 235, sr, sg, sb, 215, sr, sg, sb, 1, v4_px(8.5f, sc));
		}
	}

	/* Occupied Squad Member Cards (full-height, clean typography) */
	for (i = 0; i < filled_n; i++)
	{
		float ry = slot_y0 + (float)i * (slot_h + slot_gap);
		float rw_in = lw - pad * 2.0f;
		float av_sz = slot_h - floorf(8.0f * sc);
		int filled = (in_party && i < v4->party_member_count) || (!in_party && i == 0 && live != NULL);
		if (filled && in_party)
		{
			const struct fs_party_member *pm = &v4->party_members[i];
			int is_m_leader = (v4->party_leader_id[0] && strcmp(pm->player_id, v4->party_leader_id) == 0);
			int is_self_m = ((self_pid && strcmp(pm->player_id, self_pid) == 0) || strcmp(pm->player_id, "SELF") == 0);
			int can_kick = (is_leader && !is_self_m);
			float talk_lvl = 0.0f;
			int is_talking = vc ? fs_voice_get_member_speaking_by_id(vc, pm->player_id, &talk_lvl) : 0;
			int is_lmuted = (!is_self_m && vc) ? fs_voice_is_member_local_muted(vc, pm->player_id) : 0;
			float right_x = x + pad + rw_in - 6.0f * sc;
			float pbh = floorf(21.0f * sc);
			float pby = ry + (slot_h - pbh) * 0.5f;
			char tag_disp[52];

			snprintf(tag_disp, sizeof(tag_disp), "%s%s", is_m_leader ? "[L] " : "", pm->gamertag);
			fs_art_draw_rounded_box(art, x + pad, ry, rw_in, slot_h, 8.0f * sc, T->surf_r, T->surf_g, T->surf_b, 232);
			if (cos_ctx)
			{
				fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, pm->nameplate, x + pad + 1.5f, ry + 1.5f, rw_in - 3.0f, slot_h - 3.0f, 6.5f * sc, 0, 108);
				fs_cosmetics_draw_emblem(cos_ctx, pm->emblem_fg, pm->emblem_bg, 1, 7, 11, 0,
					x + pad + 6.0f * sc, ry + 4.0f * sc, av_sz, 255);
			}
			if (is_talking)
			{
				fs_art_draw_rounded_outline(art, x + pad - 1.0f, ry - 1.0f, rw_in + 2.0f, slot_h + 2.0f, 8.5f * sc, 52, 211, 153, 255);
				fs_art_draw_rounded_outline(art, x + pad, ry, rw_in, slot_h, 8.0f * sc, 110, 231, 183, 255);
			}
			else
			{
				fs_art_draw_rounded_outline(art, x + pad, ry, rw_in, slot_h, 8.0f * sc,
					pm->ready ? 52 : 245, pm->ready ? 211 : 166, pm->ready ? 153 : 35, 195);
			}

			if (can_kick)
			{
				right_x -= 22.0f * sc;
				fs_art_pill_button(art, right_x, pby, 22.0f * sc, pbh, "X",
					v4_pt_in(mx, my, right_x, pby, 22.0f * sc, pbh),
					0, 239, 68, 68, v4_px(9.0f, sc));
				right_x -= 4.0f * sc;
			}
			if (!is_self_m)
			{
				right_x -= 20.0f * sc;
				fs_art_pill_button(art, right_x, pby, 20.0f * sc, pbh, "+",
					v4_pt_in(mx, my, right_x, pby, 20.0f * sc, pbh), 0, 56, 189, 248, v4_px(10.0f, sc));
				right_x -= 23.0f * sc;
				fs_art_pill_button(art, right_x, pby, 20.0f * sc, pbh, "-",
					v4_pt_in(mx, my, right_x, pby, 20.0f * sc, pbh), 0, 56, 189, 248, v4_px(10.0f, sc));
				right_x -= 42.0f * sc;
				fs_art_pill_button(art, right_x, pby, 38.0f * sc, pbh, is_lmuted ? "UNM" : "MUTE",
					v4_pt_in(mx, my, right_x, pby, 38.0f * sc, pbh),
					is_lmuted, is_lmuted ? 239 : 148, is_lmuted ? 68 : 163, is_lmuted ? 68 : 184, v4_px(8.0f, sc));
				right_x -= 5.0f * sc;
			}
			right_x -= 60.0f * sc;
			fs_art_draw_pill(art, right_x, pby, 60.0f * sc, pbh,
				is_talking ? "SPEAKING" : (pm->ready ? "READY" : "WAIT"),
				is_talking ? 6 : (pm->ready ? 10 : 54),
				is_talking ? 78 : (pm->ready ? 48 : 34),
				is_talking ? 59 : (pm->ready ? 36 : 10), 236,
				is_talking ? 110 : (pm->ready ? 52 : 245),
				is_talking ? 231 : (pm->ready ? 211 : 166),
				is_talking ? 183 : (pm->ready ? 153 : 35), 235,
				is_talking ? 209 : (pm->ready ? 52 : 245),
				is_talking ? 250 : (pm->ready ? 211 : 153),
				is_talking ? 229 : (pm->ready ? 153 : 35), 1, v4_px(8.0f, sc));

			fs_art_draw_text(art, FS_FONT_BOLD, tag_disp,
				x + pad + av_sz + 12.0f * sc, ry + (slot_h - 14.0f * sc) * 0.5f,
				v4_px(11.5f, sc), 255, 255, 255, 255, right_x - (x + pad + av_sz + 16.0f * sc));
		}
		else if (filled && live)
		{
			char tag_disp[52];
			snprintf(tag_disp, sizeof(tag_disp), "[L] %s", live->gamertag[0] ? live->gamertag : "Spartan");
			fs_art_draw_rounded_box(art, x + pad, ry, rw_in, slot_h, 8.0f * sc, T->surf_r, T->surf_g, T->surf_b, 236);
			if (cos_ctx)
			{
				fs_cosmetics_draw_nameplate_rounded(cos_ctx, art, live->cosmetics.nameplate, x + pad + 1.5f, ry + 1.5f, rw_in - 3.0f, slot_h - 3.0f, 6.5f * sc, 0, 118);
				fs_cosmetics_draw_emblem(cos_ctx, live->cosmetics.fg, live->cosmetics.bg,
					live->cosmetics.secondary_layer, live->cosmetics.primary_color,
					live->cosmetics.secondary_color, live->cosmetics.background_color,
					x + pad + 6.0f * sc, ry + 4.0f * sc, av_sz, 255);
			}
			fs_art_draw_rounded_outline(art, x + pad, ry, rw_in, slot_h, 8.0f * sc, 52, 211, 153, 215);
			fs_art_draw_text(art, FS_FONT_BOLD, tag_disp,
				x + pad + av_sz + 14.0f * sc, ry + (slot_h - 14.0f * sc) * 0.5f,
				v4_px(12.5f, sc), 255, 255, 255, 255, rw_in - av_sz - 110.0f * sc);
			fs_art_draw_pill(art, x + pad + rw_in - 68.0f * sc, ry + (slot_h - 22.0f * sc) * 0.5f,
				58.0f * sc, 22.0f * sc, "READY", 10, 48, 36, 230, 52, 211, 153, 220, 52, 211, 153, 1, v4_px(9.0f, sc));
		}
	}

	/* Single clean open-spots callout card instead of 7 repetitive empty bars */
	if (filled_n < FS_MAX_PARTY)
	{
		int open_n = FS_MAX_PARTY - filled_n;
		float oy = slot_y0 + (float)filled_n * (slot_h + slot_gap);
		float oh = (y + h - pad) - oy;
		float rw_in = lw - pad * 2.0f;
		float bx = x + pad + floorf(18.0f * sc);
		float bw = floorf(186.0f * sc);
		float bh = floorf(32.0f * sc);
		float by;
		if (oh > floorf(148.0f * sc)) oh = floorf(148.0f * sc);
		by = oy + oh - bh - floorf(16.0f * sc);
		if (open_n > 0 && oh >= floorf(74.0f * sc))
		{
			char open_hdr[72];
			snprintf(open_hdr, sizeof(open_hdr), "+ OPEN FIRETEAM SPOTS (%d OF 8 AVAILABLE)", open_n);
			fs_art_draw_rounded_box(art, x + pad, oy, rw_in, oh, 10.0f * sc, T->surf_r, T->surf_g, T->surf_b, 132);
			fs_art_draw_rounded_outline(art, x + pad, oy, rw_in, oh, 10.0f * sc, 52, 211, 153, 115);
			fs_art_draw_text(art, FS_FONT_BOLD, open_hdr,
				bx, oy + floorf(16.0f * sc), v4_px(13.0f, sc), 52, 211, 153, 245, rw_in - 36.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR,
				in_party ? "Share your invite code or click JOIN on an online friend to squad up."
						 : "Create a Fireteam to invite friends and talk across games.",
				bx, oy + floorf(42.0f * sc), v4_px(11.0f, sc), T->mut_r, T->mut_g, T->mut_b, 235, rw_in - 36.0f * sc);
			fs_art_button(art, bx, by, bw, bh, in_party ? "COPY INVITE CODE" : "+ CREATE FIRETEAM",
				v4_pt_in(mx, my, bx, by, bw, bh), 1, 52, 211, 153, v4_px(10.5f, sc));
		}
	}

	/* Right Top: Online Friends List */
	fs_art_draw_glass_panel(art, rx, y, rw, fr_h, 12.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 236, T->sec_r, T->sec_g, T->sec_b, 175, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "ONLINE FRIENDS",
		rx + pad, y + 12.0f * sc, v4_px(13.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, rw - pad * 2.0f);
	if (live && live->friend_count > 0)
	{
		float fy0 = y + floorf(40.0f * sc);
		float frow_h = floorf(52.0f * sc);
		float fgap = floorf(7.0f * sc);
		int max_f = (int)((fr_h - floorf(52.0f * sc)) / (frow_h + fgap));
		for (i = 0; i < live->friend_count && i < max_f; i++)
		{
			const struct fs_friend_entry *fe = &live->friends[i];
			float fy = fy0 + (float)i * (frow_h + fgap);
			fs_art_draw_rounded_box(art, rx + pad, fy, rw - pad * 2.0f, frow_h, 8.0f * sc, T->surf_r, T->surf_g, T->surf_b, 218);
			fs_art_draw_rounded_box(art, rx + pad + 10.0f * sc, fy + (frow_h - 9.0f * sc) * 0.5f,
				9.0f * sc, 9.0f * sc, 4.5f * sc,
				fe->online ? 52 : 120, fe->online ? 211 : 130, fe->online ? 153 : 145, 255);
			fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag,
				rx + pad + 28.0f * sc, fy + 8.0f * sc, v4_px(12.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - pad * 2.0f - 108.0f * sc);
			snprintf(line, sizeof(line), "%s", fe->active_game[0] ? v4_pretty_edition(fe->active_game) : (fe->online ? "In FaberOnline Hub" : "Offline"));
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				rx + pad + 28.0f * sc, fy + 28.0f * sc, v4_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - pad * 2.0f - 108.0f * sc);
			if (fe->online)
				fs_art_pill_button(art, rx + rw - pad - 68.0f * sc, fy + (frow_h - 26.0f * sc) * 0.5f,
					60.0f * sc, 26.0f * sc, "JOIN",
					v4_pt_in(mx, my, rx + rw - pad - 68.0f * sc, fy + (frow_h - 26.0f * sc) * 0.5f, 60.0f * sc, 26.0f * sc),
					0, 52, 211, 153, v4_px(10.0f, sc));
		}
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "Add friends in 05 SPARTAN to join & invite!",
			rx + pad, y + 46.0f * sc, v4_px(11.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - pad * 2.0f);
	}

	/* Right Bottom: Fireteam Comms Log + Quick Chat Input */
	fs_art_draw_glass_panel(art, rx, chat_y, rw, chat_h, 12.0f * sc,
		T->panel_r, T->panel_g, T->panel_b, 236, 167, 139, 250, 175, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "FIRETEAM COMMS  |  #GLOBAL",
		rx + pad, chat_y + 12.0f * sc, v4_px(13.0f, sc), 167, 139, 250, 255, rw - pad * 2.0f);
	{
		float in_h = floorf(38.0f * sc);
		float in_y = chat_y + chat_h - in_h - pad;
		float msg_y = chat_y + floorf(40.0f * sc);
		float msg_step = floorf(23.0f * sc);
		int max_msgs = (int)((in_y - msg_y - 6.0f * sc) / msg_step);
		int start;
		if (max_msgs < 1) max_msgs = 1;
		start = (live && live->message_count > max_msgs) ? (live->message_count - max_msgs) : 0;
		for (i = start; live && i < live->message_count && msg_y < in_y - 16.0f * sc; i++)
		{
			snprintf(line, sizeof(line), "%s: %s", live->messages[i].sender_name, live->messages[i].body);
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				rx + pad, msg_y, v4_px(11.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - pad * 2.0f);
			msg_y += msg_step;
		}
		if (!live || live->message_count == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, "No messages yet. Say hello to your squad.",
				rx + pad, msg_y, v4_px(11.5f, sc), T->mut_r, T->mut_g, T->mut_b, 210, rw - pad * 2.0f);
		}
		fs_art_draw_glass_panel(art, rx + pad, in_y, rw - pad * 2.0f - 76.0f * sc, in_h, 7.0f * sc,
			T->surf_r, T->surf_g, T->surf_b, 240,
			v4->rail_chat_focused ? 52 : T->border_r,
			v4->rail_chat_focused ? 211 : T->border_g,
			v4->rail_chat_focused ? 153 : T->border_b, 215, v4->rail_chat_focused);
		fs_art_draw_text(art, FS_FONT_REGULAR, v4->rail_chat_draft[0] ? v4->rail_chat_draft : "Quick Fireteam chat...",
			rx + pad + 10.0f * sc, in_y + 10.0f * sc, v4_px(11.5f, sc),
			v4->rail_chat_draft[0] ? T->txt_r : T->mut_r,
			v4->rail_chat_draft[0] ? T->txt_g : T->mut_g,
			v4->rail_chat_draft[0] ? T->txt_b : T->mut_b, 255, rw - pad * 2.0f - 96.0f * sc);
		fs_art_button(art, rx + rw - pad - 68.0f * sc, in_y, 68.0f * sc, in_h, "SEND",
			v4_pt_in(mx, my, rx + rw - pad - 68.0f * sc, in_y, 68.0f * sc, in_h), 1, 52, 211, 153, v4_px(11.0f, sc));
	}
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
}

int fs_social_v4_click_fireteam_blade(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act)
{
	float sc = v4_scale(w, h);
	float gap = floorf(12.0f * sc);
	float lw = floorf((w - gap) * 0.54f);
	float rx = x + lw + gap;
	float rw = w - lw - gap;
	float fr_h = floorf((h - gap) * 0.52f);
	float chat_y = y + fr_h + gap;
	float chat_h = h - fr_h - gap;
	float pad = floorf(14.0f * sc);
	float ctrl_y = y + floorf(44.0f * sc);
	float voice_y = ctrl_y + floorf(38.0f * sc);
	float voice_h = floorf(42.0f * sc);
	float slot_y0 = voice_y + voice_h + floorf(10.0f * sc);
	float slot_area_h = (y + h - pad) - slot_y0;
	float slot_gap = floorf(7.0f * sc);
	float slot_h;
	float in_h = floorf(38.0f * sc);
	float in_y = chat_y + chat_h - in_h - pad;
	const char *self_pid_raw = live ? fs_faberlive_active_profile_id(live) : "";
	const char *self_pid = (self_pid_raw && self_pid_raw[0]) ? self_pid_raw : (live ? live->player_id : "");
	struct fs_voice_ctx *vc = v4 ? v4->voice_ref : NULL;
	int in_party, is_leader, cur_ready = 0, i, filled_n;
	char target_ed[24] = "faberce";

	if (!out_act || !v4) return 0;
	memset(out_act, 0, sizeof(*out_act));

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	in_party = (v4->party_id[0] != '\0');
	filled_n = in_party ? v4->party_member_count : (live ? 1 : 0);
	if (filled_n < 0) filled_n = 0;
	if (filled_n > FS_MAX_PARTY) filled_n = FS_MAX_PARTY;
	slot_h = (filled_n <= 5) ? floorf(64.0f * sc) : floorf((slot_area_h - slot_gap * 7.0f) / 8.0f);
	if (slot_h < floorf(34.0f * sc)) slot_h = floorf(34.0f * sc);
	is_leader = (!in_party || !live || !v4->party_leader_id[0] ||
		strcmp(v4->party_leader_id, self_pid) == 0 || strcmp(v4->party_leader_id, "SELF") == 0);
	if (v4->party_target_edition[0])
		snprintf(target_ed, sizeof(target_ed), "%s", v4->party_target_edition);
	for (i = 0; i < v4->party_member_count && i < FS_MAX_PARTY; i++)
	{
		if (strcmp(v4->party_members[i].player_id, self_pid) == 0)
		{
			cur_ready = v4->party_members[i].ready ? 1 : 0;
			break;
		}
	}
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif

	/* Party Voice Bar clicks */
	{
		float vbx = x + pad + floorf(56.0f * sc) + 6.0f * sc;
		float btn_h = floorf(26.0f * sc);
		float btn_y = voice_y + floorf((voice_h - btn_h) * 0.5f);
		float mbw = floorf(84.0f * sc);
		float ptt_w = floorf(82.0f * sc);
		float ch_w = floorf(94.0f * sc);
		if (vc && v4_pt_in(mx, my, vbx, btn_y, mbw, btn_h))
		{
			fs_voice_set_mic_muted(vc, vc->mic_muted ? 0 : 1);
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), vc->mic_muted ? "Microphone muted." : "Microphone live.");
			return 1;
		}
		vbx += mbw + 6.0f * sc;
		if (v4_pt_in(mx, my, vbx, btn_y, ptt_w, btn_h))
		{
			int next_ptt = (v4->cfg_ref ? !v4->cfg_ref->voice_push_to_talk : (vc ? !vc->push_to_talk : 1));
			if (v4->cfg_ref)
			{
				v4->cfg_ref->voice_push_to_talk = next_ptt;
				if (v4->toml_path[0]) fs_config_save(v4->cfg_ref, v4->toml_path);
				if (vc) fs_voice_apply_config(vc, v4->cfg_ref);
			}
			else if (vc) vc->push_to_talk = next_ptt;
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), next_ptt ? "Voice mode: Push-to-Talk [V]." : "Voice mode: Open Mic (VAD).");
			return 1;
		}
		vbx += ptt_w + 6.0f * sc;
		if (v4_pt_in(mx, my, vbx, btn_y, ch_w, btn_h))
		{
			int next_ch = (v4->cfg_ref ? !v4->cfg_ref->voice_channel_mode : (vc ? !vc->channel_mode : 0));
			if (v4->cfg_ref)
			{
				v4->cfg_ref->voice_channel_mode = next_ch;
				if (v4->toml_path[0]) fs_config_save(v4->cfg_ref, v4->toml_path);
				if (vc) fs_voice_apply_config(vc, v4->cfg_ref);
			}
			else if (vc) vc->channel_mode = next_ch;
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), next_ch ? "Switched to Game Chat." : "Switched to Party Chat.");
			return 1;
		}
	}

	/* Open Fireteam Spots Callout button click */
	if (filled_n < FS_MAX_PARTY)
	{
		float oy = slot_y0 + (float)filled_n * (slot_h + slot_gap);
		float oh = (y + h - pad) - oy;
		float bx = x + pad + floorf(18.0f * sc);
		float bw = floorf(186.0f * sc);
		float bh = floorf(32.0f * sc);
		float by;
		if (oh > floorf(148.0f * sc)) oh = floorf(148.0f * sc);
		by = oy + oh - bh - floorf(16.0f * sc);
		if (oh >= floorf(74.0f * sc) && v4_pt_in(mx, my, bx, by, bw, bh))
		{
			if (in_party)
			{
				SDL_SetClipboardText(v4->party_id);
				out_act->kind = FS_V4_ACT_TOAST;
				snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Copied Fireteam invite code!");
				return 1;
			}
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Created Fireteam party!");
#ifdef _WIN32
			if (!v4->preview_mode)
			{
				if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
				snprintf(v4->post_p1, sizeof(v4->post_p1), "faberce");
				if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
				InterlockedExchange(&v4->req_post_kind, 3);
				if (v4->ev) SetEvent((HANDLE)v4->ev);
			}
#endif
			return 1;
		}
	}

	if (!in_party && v4_pt_in(mx, my, x + pad, ctrl_y, lw - pad * 2.0f, floorf(32.0f * sc)))
	{
#ifdef _WIN32
		if (!v4->preview_mode)
		{
			static const char *const k_dock_ed[4] = { "faberce", "openforge", "spv3", "opence" };
			static const char *const k_host_ed[4] = { "faberce", "openforge", "spv3", "stubbs" };
			const char *ed = "faberce";
			if (v4->party_target_edition[0]) ed = v4->party_target_edition;
			else if (v4->lobby_filter_idx >= 1 && v4->lobby_filter_idx <= 4) ed = k_dock_ed[v4->lobby_filter_idx - 1];
			else if (v4->host_ed_idx >= 0 && v4->host_ed_idx < 4) ed = k_host_ed[v4->host_ed_idx];
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", ed);
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			InterlockedExchange(&v4->req_post_kind, 3);
			if (v4->ev) SetEvent((HANDLE)v4->ev);
		}
#endif
		out_act->kind = FS_V4_ACT_TOAST;
		snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Created Fireteam party!");
		return 1;
	}

	if (in_party)
	{
		float bgap = floorf(8.0f * sc);
		float bw = floorf((lw - pad * 2.0f - bgap * 3.0f) * 0.25f);
		float bh = floorf(31.0f * sc);
		float bx0 = x + pad;
		float bx1 = bx0 + bw + bgap;
		float bx2 = bx1 + bw + bgap;
		float bx3 = bx2 + bw + bgap;

		if (v4_pt_in(mx, my, bx0, ctrl_y, bw, bh))
		{
			if (is_leader)
			{
#ifdef _WIN32
				if (!v4->preview_mode)
				{
					if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
					snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", target_ed);
					v4->post_p3[0] = '\0';
					v4->post_p4[0] = '\0';
					if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
					InterlockedExchange(&v4->req_post_kind, 6);
					if (v4->ev) SetEvent((HANDLE)v4->ev);
				}
#endif
				out_act->kind = FS_V4_ACT_LAUNCH_FIRETEAM;
				snprintf(out_act->slug, sizeof(out_act->slug), "%s", target_ed);
				return 1;
			}
			else
			{
				int next_ready = cur_ready ? 0 : 1;
#ifdef _WIN32
				if (!v4->preview_mode)
				{
					if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
					snprintf(v4->post_p1, sizeof(v4->post_p1), "%d", next_ready);
					if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
					InterlockedExchange(&v4->req_post_kind, 4);
					if (v4->ev) SetEvent((HANDLE)v4->ev);
				}
#endif
				out_act->kind = FS_V4_ACT_TOAST;
				snprintf(out_act->str_arg, sizeof(out_act->str_arg),
					next_ready ? "Marked Ready in Fireteam." : "Marked Not Ready in Fireteam.");
				return 1;
			}
		}
		if (v4_pt_in(mx, my, bx1, ctrl_y, bw, bh))
		{
#ifdef _WIN32
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			v4->party_id[0] = '\0';
			v4->party_member_count = 0;
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			if (!v4->preview_mode) { InterlockedExchange(&v4->req_post_kind, 5); if (v4->ev) SetEvent((HANDLE)v4->ev); }
#else
			v4->party_id[0] = '\0';
			v4->party_member_count = 0;
#endif
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Left Fireteam.");
			return 1;
		}
		if (v4_pt_in(mx, my, bx2, ctrl_y, bw, bh) && is_leader)
		{
			static const char *const k_ft_eds[6] = { "faberce", "openforge", "spv3", "opence", "faberh3", "faberodst" };
			int cur_ei = 0, ei;
			for (ei = 0; ei < 6; ei++) { if (_stricmp(target_ed, k_ft_eds[ei]) == 0) { cur_ei = ei; break; } }
			cur_ei = (cur_ei + 1) % 6;
#ifdef _WIN32
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(v4->party_target_edition, sizeof(v4->party_target_edition), "%s", k_ft_eds[cur_ei]);
			snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", k_ft_eds[cur_ei]);
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			if (!v4->preview_mode) { InterlockedExchange(&v4->req_post_kind, 9); if (v4->ev) SetEvent((HANDLE)v4->ev); }
#else
			snprintf(v4->party_target_edition, sizeof(v4->party_target_edition), "%s", k_ft_eds[cur_ei]);
#endif
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Fireteam target set to %s", v4_pretty_edition(k_ft_eds[cur_ei]));
			return 1;
		}
		if (v4_pt_in(mx, my, bx3, ctrl_y, bw, bh))
		{
			SDL_SetClipboardText(v4->party_id);
			out_act->kind = FS_V4_ACT_TOAST;
			snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Copied Fireteam invite code!");
			return 1;
		}
		{
			float rw_in = lw - pad * 2.0f;
			for (i = 0; i < v4->party_member_count && i < FS_MAX_PARTY; i++)
			{
				float ry = slot_y0 + (float)i * (slot_h + slot_gap);
				const char *mpid = v4->party_members[i].player_id;
				int is_self_m = ((self_pid && strcmp(mpid, self_pid) == 0) || strcmp(mpid, "SELF") == 0);
				int can_kick = (is_leader && !is_self_m);
				float right_x = x + pad + rw_in - 6.0f * sc;
				float pbh = floorf(21.0f * sc);
				float pby = ry + (slot_h - pbh) * 0.5f;

				if (can_kick)
				{
					right_x -= 22.0f * sc;
					if (v4_pt_in(mx, my, right_x, pby, 22.0f * sc, pbh))
					{
#ifdef _WIN32
						if (!v4->preview_mode)
						{
							if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
							snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", mpid);
							if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
							InterlockedExchange(&v4->req_post_kind, 10);
							if (v4->ev) SetEvent((HANDLE)v4->ev);
						}
#endif
						out_act->kind = FS_V4_ACT_TOAST;
						snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Removed %s from Fireteam.", v4->party_members[i].gamertag);
						return 1;
					}
					right_x -= 4.0f * sc;
				}
				if (!is_self_m && vc)
				{
					right_x -= 20.0f * sc;
					if (v4_pt_in(mx, my, right_x, pby, 20.0f * sc, pbh))
					{
						fs_voice_adjust_member_volume(vc, mpid, 0.15f);
						out_act->kind = FS_V4_ACT_TOAST;
						snprintf(out_act->str_arg, sizeof(out_act->str_arg), "%s volume: %d%%",
							v4->party_members[i].gamertag, (int)(fs_voice_get_member_volume(vc, mpid) * 100.0f + 0.5f));
						return 1;
					}
					right_x -= 23.0f * sc;
					if (v4_pt_in(mx, my, right_x, pby, 20.0f * sc, pbh))
					{
						fs_voice_adjust_member_volume(vc, mpid, -0.15f);
						out_act->kind = FS_V4_ACT_TOAST;
						snprintf(out_act->str_arg, sizeof(out_act->str_arg), "%s volume: %d%%",
							v4->party_members[i].gamertag, (int)(fs_voice_get_member_volume(vc, mpid) * 100.0f + 0.5f));
						return 1;
					}
					right_x -= 42.0f * sc;
					if (v4_pt_in(mx, my, right_x, pby, 38.0f * sc, pbh))
					{
						int cur_m = fs_voice_is_member_local_muted(vc, mpid);
						fs_voice_set_member_muted(vc, mpid, !cur_m);
						if (!v4->preview_mode && live)
						{
							fs_faberlive_set_safety(live, mpid, v4->party_members[i].gamertag, !cur_m,
								fs_faberlive_is_chat_muted(live, mpid), fs_faberlive_is_blocked(live, mpid));
						}
						out_act->kind = FS_V4_ACT_TOAST;
						snprintf(out_act->str_arg, sizeof(out_act->str_arg), !cur_m ? "Muted %s." : "Unmuted %s.", v4->party_members[i].gamertag);
						return 1;
					}
				}
			}
		}
	}

	if (live && live->friend_count > 0)
	{
		float fy0 = y + floorf(38.0f * sc);
		float frow_h = floorf(42.0f * sc);
		float fgap = floorf(6.0f * sc);
		int max_f = (int)((fr_h - floorf(50.0f * sc)) / (frow_h + fgap));
		for (i = 0; i < live->friend_count && i < max_f; i++)
		{
			float fy = fy0 + (float)i * (frow_h + fgap);
			if (live->friends[i].online &&
				v4_pt_in(mx, my, rx + rw - pad - 64.0f * sc, fy + (frow_h - 24.0f * sc) * 0.5f, 56.0f * sc, 24.0f * sc))
			{
#ifdef _WIN32
				if (!v4->preview_mode)
				{
					if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
					snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", live->friends[i].player_id);
					if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
					InterlockedExchange(&v4->req_post_kind, 7);
					if (v4->ev) SetEvent((HANDLE)v4->ev);
				}
#endif
				out_act->kind = FS_V4_ACT_TOAST;
				snprintf(out_act->str_arg, sizeof(out_act->str_arg), "Joining %s's Fireteam...", live->friends[i].gamertag);
				return 1;
			}
		}
	}

	/* Quick Fireteam Chat Input & Send Button */
	if (v4_pt_in(mx, my, rx + rw - pad - 62.0f * sc, in_y, 62.0f * sc, in_h))
	{
		if (live && v4->rail_chat_draft[0])
		{
			fs_faberlive_send_chat(live, live->selected_room, v4->rail_chat_draft);
			v4->rail_chat_draft[0] = '\0';
		}
		v4->rail_chat_focused = 1;
		v4->chat_focused = 0;
		return 1;
	}
	if (v4_pt_in(mx, my, rx + pad, in_y, rw - pad * 2.0f - 70.0f * sc, in_h))
	{
		v4->rail_chat_focused = 1;
		v4->chat_focused = 0;
		return 1;
	}
	v4->rail_chat_focused = 0;
	return 0;
}

void fs_social_v4_render_fireteam_dock(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float sc = w / 48.0f;
	int in_party, mem_cnt, i;
	float av_sz, ax, plus_y;
	char cnt_lbl[16];

	if (!art || !v4) return;
	if (sc < 0.78f) sc = 0.78f;
	if (sc > 1.25f) sc = 1.25f;
	av_sz = floorf(34.0f * sc);
	ax = x + floorf((w - av_sz) * 0.5f);

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	in_party = (v4->party_id[0] != '\0');
	mem_cnt = in_party ? v4->party_member_count : 1;

	fs_art_draw_glass_panel(art, x, y, w, h, 11.0f * sc,
		T->chrome_r, T->chrome_g, T->chrome_b, 238, 52, 211, 153, 180, 0);
	snprintf(cnt_lbl, sizeof(cnt_lbl), "%d/8", mem_cnt);
	fs_art_draw_pill(art, x + 6.0f * sc, y + 8.0f * sc, w - 12.0f * sc, 22.0f * sc, cnt_lbl,
		10, 46, 34, 235, 52, 211, 153, 215, 52, 211, 153, 1, v4_px(9.5f, sc));

	if (in_party)
	{
		for (i = 0; i < mem_cnt && i < 4; i++)
		{
			const struct fs_party_member *pm = &v4->party_members[i];
			float ay = y + 38.0f * sc + (float)i * (av_sz + 8.0f * sc);
			fs_art_draw_rounded_box(art, ax, ay, av_sz, av_sz, 7.0f * sc, T->surf_r, T->surf_g, T->surf_b, 235);
			if (cos_ctx)
			{
				fs_cosmetics_draw_emblem(cos_ctx, pm->emblem_fg, pm->emblem_bg, 1, 7, 11, 0,
					ax + 2.0f, ay + 2.0f, av_sz - 4.0f, 255);
			}
			fs_art_draw_rounded_outline(art, ax, ay, av_sz, av_sz, 7.0f * sc,
				pm->ready ? 52 : 245, pm->ready ? 211 : 166, pm->ready ? 153 : 35, 235);
		}
		plus_y = y + 38.0f * sc + (float)(mem_cnt < 4 ? mem_cnt : 4) * (av_sz + 8.0f * sc) + 2.0f * sc;
	}
	else
	{
		float ay = y + 38.0f * sc;
		fs_art_draw_rounded_box(art, ax, ay, av_sz, av_sz, 7.0f * sc, T->surf_r, T->surf_g, T->surf_b, 235);
		if (cos_ctx && live)
		{
			fs_cosmetics_draw_emblem(cos_ctx, live->cosmetics.fg, live->cosmetics.bg,
				live->cosmetics.secondary_layer, live->cosmetics.primary_color,
				live->cosmetics.secondary_color, live->cosmetics.background_color,
				ax + 2.0f, ay + 2.0f, av_sz - 4.0f, 255);
		}
		fs_art_draw_rounded_outline(art, ax, ay, av_sz, av_sz, 7.0f * sc, 52, 211, 153, 225);
		plus_y = ay + av_sz + 10.0f * sc;
	}
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif

	fs_art_pill_button(art, ax, plus_y, av_sz, av_sz, "+",
		v4_pt_in(mx, my, ax, plus_y, av_sz, av_sz), 0, T->pri_r, T->pri_g, T->pri_b, v4_px(15.0f, sc));
	fs_art_pill_button(art, ax, y + h - av_sz - 8.0f * sc, av_sz, av_sz, "<<",
		v4_pt_in(mx, my, ax, y + h - av_sz - 8.0f * sc, av_sz, av_sz), 0, T->sec_r, T->sec_g, T->sec_b, v4_px(10.0f, sc));
}

int fs_social_v4_click_fireteam_dock(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act)
{
	float sc = w / 48.0f;
	int in_party, mem_cnt;
	float av_sz, ax, plus_y;
	(void)live;

	if (!v4 || !out_act) return 0;
	memset(out_act, 0, sizeof(*out_act));
	if (sc < 0.78f) sc = 0.78f;
	if (sc > 1.25f) sc = 1.25f;
	av_sz = floorf(34.0f * sc);
	ax = x + floorf((w - av_sz) * 0.5f);

#ifdef _WIN32
	if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	in_party = (v4->party_id[0] != '\0');
	mem_cnt = in_party ? v4->party_member_count : 1;
#ifdef _WIN32
	if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
#endif
	plus_y = y + 38.0f * sc + (float)(in_party ? (mem_cnt < 4 ? mem_cnt : 4) : 1) * (av_sz + 8.0f * sc) + 2.0f * sc;

	if (!in_party && v4_pt_in(mx, my, ax, plus_y, av_sz, av_sz))
	{
#ifdef _WIN32
		if (!v4->preview_mode)
		{
			static const char *const k_dock_ed[4] = { "faberce", "openforge", "spv3", "opence" };
			static const char *const k_host_ed[4] = { "faberce", "openforge", "spv3", "stubbs" };
			const char *ed = "faberce";
			if (v4->party_target_edition[0])
				ed = v4->party_target_edition;
			else if (v4->lobby_filter_idx >= 1 && v4->lobby_filter_idx <= 4)
				ed = k_dock_ed[v4->lobby_filter_idx - 1];
			else if (v4->host_ed_idx >= 0 && v4->host_ed_idx < 4)
				ed = k_host_ed[v4->host_ed_idx];
			if (v4->lock) EnterCriticalSection((CRITICAL_SECTION *)v4->lock);
			snprintf(v4->post_p1, sizeof(v4->post_p1), "%s", ed);
			if (v4->lock) LeaveCriticalSection((CRITICAL_SECTION *)v4->lock);
			InterlockedExchange(&v4->req_post_kind, 3);
			if (v4->ev) SetEvent((HANDLE)v4->ev);
		}
#endif
		out_act->kind = FS_V4_ACT_TOGGLE_FIRETEAM;
		return 1;
	}
	if (v4_pt_in(mx, my, x, y, w, h))
	{
		out_act->kind = FS_V4_ACT_TOGGLE_FIRETEAM;
		return 1;
	}
	return 0;
}
