#include "fs_pack_workshop.h"
#include "fs_importers.h"
#include "fs_updater.h"
#include "shared_forge_packs.h"
#include "shared_forge_paths.h"
#include "../linux/src/sha256.h"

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
#include <shellapi.h>
#include <winhttp.h>
#endif

#define FS_MAX_OFPACK_BYTES 2147483648ULL /* 2 GiB GitHub Release cap */

static int pw_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int pw_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 9 ? 9 : v;
}

static void pw_format_bytes(uint64_t bytes, char *out, size_t cap)
{
	if (bytes >= 1073741824ULL)
		snprintf(out, cap, "%.2f GB", (double)bytes / 1073741824.0);
	else if (bytes >= 1048576ULL)
		snprintf(out, cap, "%.1f MB", (double)bytes / 1048576.0);
	else if (bytes >= 1024ULL)
		snprintf(out, cap, "%llu KB", (unsigned long long)(bytes / 1024ULL));
	else
		snprintf(out, cap, "%llu B", (unsigned long long)bytes);
}

static uint32_t pw_r32(const uint8_t *b)
{
	return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static uint64_t pw_r64(const uint8_t *b)
{
	return (uint64_t)pw_r32(b) | ((uint64_t)pw_r32(b + 4) << 32);
}

static int pw_validate_and_hash_ofpack(
	const char *path,
	char *out_pack_id, size_t id_sz,
	char *out_sha256, size_t sha_sz,
	uint64_t *out_size,
	int *out_tag_count,
	char *err_buf, size_t err_sz)
{
	FILE *f;
	uint8_t hdr[SF_PACK_HEADER_BYTES];
	uint32_t magic, ver, man_off, man_sz, chk_off, chk_cnt, ent_off, ent_cnt;
	uint64_t total_len = 0ULL;
	struct sha256 ctx_full, ctx_payload;
	uint8_t dig_full[32], dig_payload[32];
	uint8_t buf[65536];
	size_t n;
	int i;

	if (out_pack_id && id_sz) out_pack_id[0] = '\0';
	if (out_sha256 && sha_sz) out_sha256[0] = '\0';
	if (out_size) *out_size = 0ULL;
	if (out_tag_count) *out_tag_count = 0;

	f = fopen(path, "rb");
	if (!f)
	{
		if (err_buf) snprintf(err_buf, err_sz, "Cannot open file.");
		return 0;
	}
	if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr))
	{
		fclose(f);
		if (err_buf) snprintf(err_buf, err_sz, "File smaller than OFPK 96-byte header.");
		return 0;
	}
	magic = pw_r32(hdr + 0);
	ver = pw_r32(hdr + 4);
	man_off = pw_r32(hdr + 12);
	man_sz = pw_r32(hdr + 16);
	chk_off = pw_r32(hdr + 20);
	chk_cnt = pw_r32(hdr + 24);
	ent_off = pw_r32(hdr + 28);
	ent_cnt = pw_r32(hdr + 32);

	if (magic != SF_PACK_MAGIC || ver != SF_PACK_VERSION)
	{
		fclose(f);
		if (err_buf) snprintf(err_buf, err_sz, "Invalid .ofpack signature (expected OFPK v1).");
		return 0;
	}
	if (ent_cnt > 16384u)
	{
		fclose(f);
		if (err_buf) snprintf(err_buf, err_sz, "Corrupt .ofpack entry table.");
		return 0;
	}

	sha256_begin(&ctx_full);
	sha256_add(&ctx_full, hdr, (int)sizeof(hdr));
	sha256_begin(&ctx_payload);
	total_len = sizeof(hdr);

	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
	{
		sha256_add(&ctx_full, buf, (int)n);
		sha256_add(&ctx_payload, buf, (int)n);
		total_len += (uint64_t)n;
		if (total_len > FS_MAX_OFPACK_BYTES)
		{
			fclose(f);
			if (err_buf) snprintf(err_buf, err_sz, "Pack exceeds 2 GiB limit.");
			return 0;
		}
	}

	sha256_end(&ctx_full, dig_full);
	sha256_end(&ctx_payload, dig_payload);

	if ((uint64_t)man_off + (uint64_t)man_sz > total_len ||
		(uint64_t)chk_off + (uint64_t)chk_cnt * SF_PACK_CHUNK_DESC_BYTES > total_len ||
		(uint64_t)ent_off + (uint64_t)ent_cnt * SF_PACK_ENTRY_DESC_BYTES > total_len)
	{
		fclose(f);
		if (err_buf) snprintf(err_buf, err_sz, "OFPK table offsets out of bounds.");
		return 0;
	}
	if (memcmp(dig_payload, hdr + 64u, 32u) != 0)
	{
		fclose(f);
		if (err_buf) snprintf(err_buf, err_sz, "OFPK internal payload SHA-256 check failed.");
		return 0;
	}

	if (out_pack_id && id_sz && man_sz > 0u && man_sz < 4096u)
	{
		char *mbuf = (char *)malloc((size_t)man_sz + 1u);
		if (mbuf)
		{
			if (_fseeki64(f, (long long)man_off, SEEK_SET) == 0 && fread(mbuf, 1, man_sz, f) == man_sz)
			{
				char *p = mbuf, *nl;
				mbuf[man_sz] = '\0';
				while (*p)
				{
					nl = strchr(p, '\n');
					if (nl) *nl = '\0';
					if (strncmp(p, "id=", 3) == 0)
					{
						size_t ln = strlen(p + 3);
						while (ln > 0 && p[3 + ln - 1] == '\r') ln--;
						if (ln > 0)
						{
							if (ln >= id_sz) ln = id_sz - 1u;
							memcpy(out_pack_id, p + 3, ln);
							out_pack_id[ln] = '\0';
						}
						break;
					}
					if (!nl) break;
					p = nl + 1;
				}
			}
			free(mbuf);
		}
	}
	fclose(f);

	if (out_tag_count) *out_tag_count = (int)ent_cnt;
	if (out_sha256 && sha_sz >= 65)
	{
		for (i = 0; i < 32; i++)
			snprintf(out_sha256 + i * 2, sha_sz - (size_t)(i * 2), "%02x", dig_full[i]);
	}
	if (out_size) *out_size = total_len;
	(void)pw_r64;
	return 1;
}

#ifdef _WIN32
static int pw_crack_url(const char *url, wchar_t *host, DWORD hcap, INTERNET_PORT *port, wchar_t *path, DWORD pcap, int *is_https)
{
	wchar_t wurl[1024];
	URL_COMPONENTSW uc;
	if (!url || !url[0]) return 0;
	MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, (int)(sizeof(wurl) / sizeof(wurl[0])));
	memset(&uc, 0, sizeof(uc));
	uc.dwStructSize = sizeof(uc);
	uc.lpszHostName = host; uc.dwHostNameLength = hcap;
	uc.lpszUrlPath = path; uc.dwUrlPathLength = pcap;
	if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
		return 0;
	if (!host[0])
		return 0;
	if (uc.nScheme == INTERNET_SCHEME_HTTP)
	{
		if (_wcsicmp(host, L"127.0.0.1") != 0 && _wcsicmp(host, L"localhost") != 0)
			return 0;
		*port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTP_PORT;
		if (is_https) *is_https = 0;
		return 1;
	}
	if (uc.nScheme != INTERNET_SCHEME_HTTPS)
		return 0;
	*port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
	if (is_https) *is_https = 1;
	return 1;
}

static int pw_http_json(
	const char *method,
	const char *url,
	const char *bearer_token,
	const char *body_json,
	char **out_buf,
	size_t *out_sz,
	DWORD *out_status,
	char *err_buf,
	size_t err_sz)
{
	wchar_t host[256], path[768], wmethod[16], hdrs[512];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1;
	HINTERNET hSess = NULL, hConn = NULL, hReq = NULL;
	DWORD body_len = body_json ? (DWORD)strlen(body_json) : 0;
	DWORD status = 0, ssz = sizeof(status), avail = 0, got = 0;
	char *buf;
	size_t cap = 65536, used = 0;

	*out_buf = NULL;
	if (out_sz) *out_sz = 0;
	if (out_status) *out_status = 0;

	if (!pw_crack_url(url, host, 256, &port, path, 768, &is_https))
	{
		if (err_buf) snprintf(err_buf, err_sz, "Invalid API URL.");
		return 0;
	}
	MultiByteToWideChar(CP_UTF8, 0, method, -1, wmethod, 16);

	hSess = WinHttpOpen(L"FaberOnline-Workshop/4.4.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
		WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSess) { if (err_buf) snprintf(err_buf, err_sz, "WinHttpOpen failed."); return 0; }
	WinHttpSetTimeouts(hSess, 8000, 10000, 15000, 30000);
	hConn = WinHttpConnect(hSess, host, port, 0);
	if (!hConn) { WinHttpCloseHandle(hSess); if (err_buf) snprintf(err_buf, err_sz, "Connection failed."); return 0; }

	hReq = WinHttpOpenRequest(hConn, wmethod, path, NULL, WINHTTP_NO_REFERER,
		WINHTTP_DEFAULT_ACCEPT_TYPES, is_https ? WINHTTP_FLAG_SECURE : 0);
	if (!hReq)
	{
		WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		if (err_buf) snprintf(err_buf, err_sz, "WinHttpOpenRequest failed.");
		return 0;
	}
	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
		WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
	}

	if (bearer_token && bearer_token[0])
	{
		char hbuf[384];
		snprintf(hbuf, sizeof(hbuf), "Content-Type: application/json\r\nAuthorization: Bearer %s\r\n", bearer_token);
		MultiByteToWideChar(CP_UTF8, 0, hbuf, -1, hdrs, (int)(sizeof(hdrs) / sizeof(hdrs[0])));
	}
	else
	{
		wcscpy(hdrs, L"Content-Type: application/json\r\n");
	}
	WinHttpAddRequestHeaders(hReq, hdrs, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);

	if (!WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
		(LPVOID)(body_json ? body_json : ""), body_len, body_len, 0) ||
		!WinHttpReceiveResponse(hReq, NULL))
	{
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		if (err_buf) snprintf(err_buf, err_sz, "HTTP request failed.");
		return 0;
	}
	WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &ssz, NULL);
	if (out_status) *out_status = status;

	buf = (char *)malloc(cap);
	if (!buf)
	{
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		return 0;
	}
	while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0)
	{
		if (used + avail + 1 > cap)
		{
			size_t ncap = cap * 2;
			char *nb;
			while (ncap < used + avail + 1) ncap *= 2;
			if (ncap > 4u * 1024u * 1024u) break;
			nb = (char *)realloc(buf, ncap);
			if (!nb) break;
			buf = nb; cap = ncap;
		}
		if (!WinHttpReadData(hReq, buf + used, avail, &got) || got == 0)
			break;
		used += got;
	}
	buf[used] = '\0';
	WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
	*out_buf = buf;
	if (out_sz) *out_sz = used;
	return 1;
}
#endif

static int jsmn_eq(const char *json, const jsmntok_t *tok, const char *s)
{
	int len = tok->end - tok->start;
	return tok->type == JSMN_STRING && (int)strlen(s) == len && strncmp(json + tok->start, s, (size_t)len) == 0;
}

static int jsmn_skip(const jsmntok_t *toks, int idx)
{
	int i, next = idx + 1;
	if (toks[idx].type == JSMN_OBJECT)
	{
		for (i = 0; i < toks[idx].size; i++)
		{
			next = jsmn_skip(toks, next);
			next = jsmn_skip(toks, next);
		}
	}
	else if (toks[idx].type == JSMN_ARRAY)
	{
		for (i = 0; i < toks[idx].size; i++)
			next = jsmn_skip(toks, next);
	}
	return next;
}

static void jsmn_copy_str(const char *json, const jsmntok_t *tok, char *out, size_t cap)
{
	int len, n;
	if (!out || cap == 0) return;
	out[0] = '\0';
	if (!tok || tok->start < 0 || tok->end < tok->start) return;
	len = tok->end - tok->start;
	n = (len < (int)cap - 1) ? len : (int)cap - 1;
	if (n > 0) memcpy(out, json + tok->start, (size_t)n);
	out[n] = '\0';
}

static int parse_catalog_json(
	const char *json,
	size_t json_len,
	struct fs_remote_pack_entry *out_list,
	int max_items,
	int *out_count,
	char *out_err,
	size_t err_sz)
{
	jsmn_parser p;
	jsmntok_t *toks;
	int r, i, sub_count = 0;
	char sub_ids[64][64];

	*out_count = 0;
	toks = (jsmntok_t *)calloc(4096, sizeof(jsmntok_t));
	if (!toks) return 0;

	jsmn_init(&p);
	r = jsmn_parse(&p, json, json_len, toks, 4096);
	if (r < 1 || toks[0].type != JSMN_OBJECT)
	{
		free(toks);
		if (out_err) snprintf(out_err, err_sz, "Malformed JSON response from /api/packs.");
		return 0;
	}

	/* Pass 1: find error string & subscribed_ids */
	i = 1;
	while (i < r)
	{
		if (jsmn_eq(json, &toks[i], "error") && i + 1 < r && out_err && toks[i + 1].type == JSMN_STRING)
		{
			jsmn_copy_str(json, &toks[i + 1], out_err, err_sz);
		}
		else if (jsmn_eq(json, &toks[i], "subscribed_ids") && i + 1 < r && toks[i + 1].type == JSMN_ARRAY)
		{
			int arr_n = toks[i + 1].size;
			int k = i + 2;
			int a;
			for (a = 0; a < arr_n && k < r; a++)
			{
				if (sub_count < 64 && toks[k].type == JSMN_STRING)
					jsmn_copy_str(json, &toks[k], sub_ids[sub_count++], 64);
				k = jsmn_skip(toks, k);
			}
		}
		i = jsmn_skip(toks, i + 1);
	}

	/* Pass 2: parse packs array */
	i = 1;
	while (i < r)
	{
		if (jsmn_eq(json, &toks[i], "packs") && i + 1 < r && toks[i + 1].type == JSMN_ARRAY)
		{
			int arr_n = toks[i + 1].size;
			int k = i + 2;
			int a;
			for (a = 0; a < arr_n && k < r && *out_count < max_items; a++)
			{
				if (toks[k].type == JSMN_OBJECT)
				{
					struct fs_remote_pack_entry item;
					int obj_keys = toks[k].size;
					int m = k + 1;
					int ok_idx;
					memset(&item, 0, sizeof(item));
					for (ok_idx = 0; ok_idx < obj_keys && m + 1 < r; ok_idx++)
					{
						const jsmntok_t *kt = &toks[m];
						const jsmntok_t *vt = &toks[m + 1];
						char tmp[512];
						if (jsmn_eq(json, kt, "pack_id")) jsmn_copy_str(json, vt, item.pack_id, sizeof(item.pack_id));
						else if (jsmn_eq(json, kt, "title")) jsmn_copy_str(json, vt, item.title, sizeof(item.title));
						else if (jsmn_eq(json, kt, "author_name")) jsmn_copy_str(json, vt, item.author_name, sizeof(item.author_name));
						else if (jsmn_eq(json, kt, "version")) jsmn_copy_str(json, vt, item.version, sizeof(item.version));
						else if (jsmn_eq(json, kt, "category")) jsmn_copy_str(json, vt, item.category, sizeof(item.category));
						else if (jsmn_eq(json, kt, "description")) jsmn_copy_str(json, vt, item.description, sizeof(item.description));
						else if (jsmn_eq(json, kt, "download_url")) jsmn_copy_str(json, vt, item.download_url, sizeof(item.download_url));
						else if (jsmn_eq(json, kt, "sha256")) jsmn_copy_str(json, vt, item.sha256, sizeof(item.sha256));
						else if (jsmn_eq(json, kt, "size_bytes")) { jsmn_copy_str(json, vt, tmp, sizeof(tmp)); item.size_bytes = _strtoui64(tmp, NULL, 10); }
						else if (jsmn_eq(json, kt, "tag_count")) { jsmn_copy_str(json, vt, tmp, sizeof(tmp)); item.tag_count = atoi(tmp); }
						else if (jsmn_eq(json, kt, "entry_count")) { jsmn_copy_str(json, vt, tmp, sizeof(tmp)); item.entry_count = atoi(tmp); }
						else if (jsmn_eq(json, kt, "subscriber_count")) { jsmn_copy_str(json, vt, tmp, sizeof(tmp)); item.subscriber_count = atoi(tmp); }
						m = jsmn_skip(toks, m + 1);
					}
					for (ok_idx = 0; ok_idx < sub_count; ok_idx++)
					{
						if (_stricmp(item.pack_id, sub_ids[ok_idx]) == 0)
						{
							item.subscribed = 1;
							break;
						}
					}
					if (item.pack_id[0])
						out_list[(*out_count)++] = item;
				}
				k = jsmn_skip(toks, k);
			}
			break;
		}
		i = jsmn_skip(toks, i + 1);
	}

	free(toks);
	return 1;
}

static void sync_local_flags_with_catalog(struct fs_pack_workshop_state *st)
{
	int i, j;
	int loc_n = shared_forge_packs_count();
	for (i = 0; i < st->catalog_count; i++)
	{
		struct fs_remote_pack_entry *re = &st->catalog[i];
		re->installed = 0;
		re->update_available = 0;
		for (j = 0; j < loc_n; j++)
		{
			const struct shared_forge_pack_info *lp = shared_forge_packs_get(j);
			if (lp && lp->active && _stricmp(lp->id, re->pack_id) == 0)
			{
				re->installed = 1;
				if (re->version[0] && lp->version[0] && _stricmp(lp->version, re->version) != 0)
					re->update_available = 1;
				break;
			}
		}
	}
	shared_forge_packs_format_active_summary(st->active_summary, sizeof(st->active_summary));
}

#ifdef _WIN32
struct pw_worker_args
{
	struct fs_pack_workshop_state *st;
	int kind;
	char api_base[256];
	char bearer_token[96];
	struct fs_remote_pack_entry target;
	char sub_pack_id[64];
	char sub_title[64];
	char sub_version[32];
	char sub_category[32];
	char sub_url[512];
	char sub_sha256[68];
	uint64_t sub_size_bytes;
	int sub_tag_count;
	int sub_entry_count;
	char sub_desc[256];
};

static void pw_progress_cb(const struct fs_import_progress *prog, void *user)
{
	struct fs_pack_workshop_state *st = (struct fs_pack_workshop_state *)user;
	if (!st || !prog) return;
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	if (prog->stage[0]) snprintf(st->job_stage, sizeof(st->job_stage), "%s", prog->stage);
	if (prog->current_file[0]) snprintf(st->job_file, sizeof(st->job_file), "%s", prog->current_file);
	st->job_bytes_done = prog->bytes_done;
	st->job_bytes_total = prog->bytes_total;
	st->job_fraction = prog->fraction;
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
}

static void json_escape_into(const char *src, char *dst, size_t cap)
{
	size_t oi = 0;
	if (!dst || cap == 0) return;
	for (; src && *src && oi + 4 < cap; src++)
	{
		unsigned char c = (unsigned char)*src;
		if (c == '"' || c == '\\') { dst[oi++] = '\\'; dst[oi++] = (char)c; }
		else if (c < 0x20) { dst[oi++] = ' '; }
		else { dst[oi++] = (char)c; }
	}
	dst[oi] = '\0';
}

static DWORD WINAPI pw_worker_proc(LPVOID param)
{
	struct pw_worker_args *a = (struct pw_worker_args *)param;
	struct fs_pack_workshop_state *st = a->st;
	char msg[256] = "";
	int ok = 0;

	if (a->kind == FS_PACK_JOB_REFRESH)
	{
		char url[320], err[160] = "";
		char *resp = NULL;
		size_t rsz = 0;
		DWORD status = 0;
		snprintf(url, sizeof(url), "%s/api/packs", a->api_base[0] ? a->api_base : "https://halostats.cc");
		if (pw_http_json("GET", url, a->bearer_token, NULL, &resp, &rsz, &status, err, sizeof(err)))
		{
			if (status >= 200 && status < 300)
			{
				struct fs_remote_pack_entry list[FS_WORKSHOP_MAX_CATALOG];
				int cnt = 0;
				if (parse_catalog_json(resp, rsz, list, FS_WORKSHOP_MAX_CATALOG, &cnt, err, sizeof(err)))
				{
					if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
					memcpy(st->catalog, list, (size_t)cnt * sizeof(list[0]));
					st->catalog_count = cnt;
					st->catalog_loaded = 1;
					if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
					snprintf(msg, sizeof(msg), "Loaded %d approved community asset packs.", cnt);
					ok = 1;
				}
				else
				{
					snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Failed parsing asset pack catalog.");
				}
			}
			else
			{
				snprintf(msg, sizeof(msg), "Catalog HTTP %lu: %s", (unsigned long)status, err);
			}
			free(resp);
		}
		else
		{
			snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Could not reach Asset Pack registry.");
		}
	}
	else if (a->kind == FS_PACK_JOB_INSTALL)
	{
		char packs_dir[512], part_path[600], final_path[600], err[160] = "";
		char calc_sha[68], ofpk_id[64];
		uint64_t fsz = 0ULL;
		int ftags = 0, id_ok = 1;
		size_t pk_i;
		for (pk_i = 0; a->target.pack_id[pk_i]; pk_i++)
		{
			char ch = a->target.pack_id[pk_i];
			if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
				(ch >= '0' && ch <= '9') || ch == '_' || ch == '-'))
			{
				id_ok = 0;
				break;
			}
		}
		if (pk_i < 3 || pk_i > 48) id_ok = 0;

		shared_forge_ensure_dirs();
		if (!id_ok)
		{
			snprintf(msg, sizeof(msg), "Invalid pack_id (blocked path traversal).");
		}
		else if (!fs_updater_url_is_trusted(a->target.download_url) || strlen(a->target.sha256) != 64u)
		{
			snprintf(msg, sizeof(msg), "Untrusted download URL or missing SHA-256 digest.");
		}
		else if (!shared_forge_packs_dir(packs_dir, sizeof(packs_dir)))
		{
			snprintf(msg, sizeof(msg), "SharedForge packs directory unavailable.");
		}
		else if (a->target.size_bytes > FS_MAX_OFPACK_BYTES)
		{
			snprintf(msg, sizeof(msg), "Pack exceeds 2 GiB GitHub Release cap.");
		}
		else
		{
			if (a->bearer_token[0])
			{
				char surl[320], sbody[160];
				char *sresp = NULL;
				DWORD sstat = 0;
				snprintf(surl, sizeof(surl), "%s/api/packs", a->api_base[0] ? a->api_base : "https://halostats.cc");
				snprintf(sbody, sizeof(sbody), "{\"action\":\"subscribe\",\"pack_id\":\"%s\"}", a->target.pack_id);
				pw_http_json("POST", surl, a->bearer_token, sbody, &sresp, NULL, &sstat, NULL, 0);
				if (sresp) free(sresp);
			}

			snprintf(part_path, sizeof(part_path), "%s\\%s.ofpack.part", packs_dir, a->target.pack_id);
			snprintf(final_path, sizeof(final_path), "%s\\%s.ofpack", packs_dir, a->target.pack_id);

			if (!fs_updater_download_to_file_ex(a->target.download_url, part_path,
				pw_progress_cb, st, &st->job_cancel, err, sizeof(err)))
			{
				remove(part_path);
				snprintf(msg, sizeof(msg), "Download failed: %s", err);
			}
			else
			{
				if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
				snprintf(st->job_stage, sizeof(st->job_stage), "Verifying SHA-256 & OFPK header...");
				st->job_fraction = -1.0f;
				if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);

				if (!pw_validate_and_hash_ofpack(part_path, ofpk_id, sizeof(ofpk_id), calc_sha, sizeof(calc_sha),
					&fsz, &ftags, err, sizeof(err)))
				{
					remove(part_path);
					snprintf(msg, sizeof(msg), "Pack verification failed: %s", err);
				}
				else if (a->target.sha256[0] && _stricmp(calc_sha, a->target.sha256) != 0)
				{
					remove(part_path);
					snprintf(msg, sizeof(msg), "SHA-256 mismatch! Aborted install for safety.");
				}
				else if (!MoveFileExA(part_path, final_path, MOVEFILE_REPLACE_EXISTING))
				{
					remove(part_path);
					snprintf(msg, sizeof(msg), "Could not write %s.ofpack to SharedForge.", a->target.pack_id);
				}
				else
				{
					snprintf(msg, sizeof(msg), "Installed %s (%s) into SharedForge\\packs.", a->target.title, ofpk_id[0] ? ofpk_id : a->target.pack_id);
					ok = 1;
				}
			}
		}
	}
	else if (a->kind == FS_PACK_JOB_UNSUBSCRIBE)
	{
		char url[320], body[160], err[160] = "";
		char *resp = NULL;
		DWORD status = 0;
		snprintf(url, sizeof(url), "%s/api/packs", a->api_base[0] ? a->api_base : "https://halostats.cc");
		snprintf(body, sizeof(body), "{\"action\":\"unsubscribe\",\"pack_id\":\"%s\"}", a->target.pack_id);
		if (pw_http_json("POST", url, a->bearer_token, body, &resp, NULL, &status, err, sizeof(err)))
		{
			if (resp) free(resp);
			if (status >= 200 && status < 300)
			{
				snprintf(msg, sizeof(msg), "Unsubscribed from %s.", a->target.title);
				ok = 1;
			}
			else
				snprintf(msg, sizeof(msg), "Unsubscribe returned HTTP %lu.", (unsigned long)status);
		}
		else
			snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Unsubscribe failed.");
	}
	else if (a->kind == FS_PACK_JOB_SUBMIT)
	{
		char url[320], err[160] = "";
		char e_id[128], e_title[128], e_ver[64], e_cat[64], e_url[1024], e_desc[512];
		char body[2304];
		char *resp = NULL;
		size_t rsz = 0;
		DWORD status = 0;

		json_escape_into(a->sub_pack_id, e_id, sizeof(e_id));
		json_escape_into(a->sub_title, e_title, sizeof(e_title));
		json_escape_into(a->sub_version, e_ver, sizeof(e_ver));
		json_escape_into(a->sub_category, e_cat, sizeof(e_cat));
		json_escape_into(a->sub_url, e_url, sizeof(e_url));
		json_escape_into(a->sub_desc, e_desc, sizeof(e_desc));

		snprintf(body, sizeof(body),
			"{\"action\":\"submit\",\"pack_id\":\"%s\",\"title\":\"%s\",\"version\":\"%s\","
			"\"category\":\"%s\",\"download_url\":\"%s\",\"sha256\":\"%s\","
			"\"size_bytes\":%llu,\"tag_count\":%d,\"entry_count\":%d,\"description\":\"%s\"}",
			e_id, e_title, e_ver, e_cat, e_url, a->sub_sha256,
			(unsigned long long)a->sub_size_bytes, a->sub_tag_count, a->sub_entry_count, e_desc);

		snprintf(url, sizeof(url), "%s/api/packs", a->api_base[0] ? a->api_base : "https://halostats.cc");
		if (pw_http_json("POST", url, a->bearer_token, body, &resp, &rsz, &status, err, sizeof(err)))
		{
			char jerr[160] = "";
			if (resp && rsz > 0)
			{
				jsmn_parser jp;
				jsmntok_t toks[64];
				int jr, k;
				jsmn_init(&jp);
				jr = jsmn_parse(&jp, resp, rsz, toks, 64);
				for (k = 1; k + 1 < jr; k++)
				{
					if (jsmn_eq(resp, &toks[k], "error"))
						jsmn_copy_str(resp, &toks[k + 1], jerr, sizeof(jerr));
				}
			}
			if (resp) free(resp);
			if (status >= 200 && status < 300)
			{
				snprintf(msg, sizeof(msg), "Submitted '%s' to HaloStats.cc Admin Review Queue.", a->sub_title);
				ok = 1;
			}
			else
				snprintf(msg, sizeof(msg), "Submit failed: %s", jerr[0] ? jerr : "Check release URL / SHA-256.");
		}
		else
			snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Could not reach submission API.");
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

static int pw_start_job(struct fs_pack_workshop_state *st, struct pw_worker_args *a, const char *title)
{
	HANDLE h;
	DWORD tid = 0;
	if (!st || fs_pack_workshop_is_busy(st))
	{
		free(a);
		return 0;
	}
	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, INFINITE);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	InterlockedExchange(&st->job_cancel, 0);
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	st->job_active = 1;
	st->job_finished = 0;
	st->job_ok = 0;
	st->job_kind = a->kind;
	snprintf(st->job_title, sizeof(st->job_title), "%s", title ? title : "ASSET PACK TASK");
	snprintf(st->job_stage, sizeof(st->job_stage), "Connecting...");
	st->job_file[0] = '\0';
	st->job_bytes_done = 0ULL;
	st->job_bytes_total = 0ULL;
	st->job_fraction = -1.0f;
	st->job_result_msg[0] = '\0';
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);

	h = CreateThread(NULL, 0, pw_worker_proc, a, 0, &tid);
	if (!h)
	{
		if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
		st->job_active = 0;
		if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
		free(a);
		return 0;
	}
	st->job_thread = (void *)h;
	return 1;
}
#endif

void fs_pack_workshop_init(struct fs_pack_workshop_state *st, const char *suite_root, const char *api_base)
{
	if (!st) return;
	memset(st, 0, sizeof(*st));
	snprintf(st->suite_root, sizeof(st->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(st->api_base, sizeof(st->api_base), "%s", (api_base && api_base[0]) ? api_base : "https://halostats.cc");
	snprintf(st->sub_version, sizeof(st->sub_version), "1.0.0");
	snprintf(st->sub_category, sizeof(st->sub_category), "props");
#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		if (cs) { InitializeCriticalSection(cs); st->job_lock = cs; }
	}
#endif
	shared_forge_ensure_dirs();
	shared_forge_packs_init();
	fs_pack_workshop_rescan_local(st);
}

void fs_pack_workshop_shutdown(struct fs_pack_workshop_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->job_cancel, 1);
	DWORD wait_rc = WAIT_OBJECT_0;
	if (st->job_thread)
	{
		wait_rc = WaitForSingleObject((HANDLE)st->job_thread, 4000);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	if (wait_rc == WAIT_OBJECT_0 && st->job_lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)st->job_lock);
		free(st->job_lock);
		st->job_lock = NULL;
	}
#endif
}

int fs_pack_workshop_is_busy(const struct fs_pack_workshop_state *st)
{
	int act = 0;
	if (!st) return 0;
#ifdef _WIN32
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	act = st->job_active ? 1 : 0;
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
#endif
	return act;
}

void fs_pack_workshop_cancel(struct fs_pack_workshop_state *st)
{
#ifdef _WIN32
	if (st) InterlockedExchange(&st->job_cancel, 1);
#else
	(void)st;
#endif
}

void fs_pack_workshop_rescan_local(struct fs_pack_workshop_state *st)
{
	if (!st) return;
	shared_forge_packs_scan(1);
	sync_local_flags_with_catalog(st);
}

void fs_pack_workshop_refresh_async(struct fs_pack_workshop_state *st, const struct fs_faberlive_state *live)
{
#ifdef _WIN32
	struct pw_worker_args *a;
	if (!st || fs_pack_workshop_is_busy(st)) return;
	a = (struct pw_worker_args *)calloc(1, sizeof(*a));
	if (!a) return;
	a->st = st;
	a->kind = FS_PACK_JOB_REFRESH;
	snprintf(a->api_base, sizeof(a->api_base), "%s", st->api_base);
	if (live && live->session_token[0])
		snprintf(a->bearer_token, sizeof(a->bearer_token), "%s", live->session_token);
	pw_start_job(st, a, "REFRESHING COMMUNITY ASSET PACKS");
#else
	(void)st; (void)live;
#endif
}

int fs_pack_workshop_tick(struct fs_pack_workshop_state *st, const struct fs_faberlive_state *live, char *out_toast, size_t toast_sz)
{
#ifdef _WIN32
	int finished = 0, ok = 0, kind = 0;
	char msg[256] = "";
	(void)live;
	if (!st) return 0;
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	if (st->job_finished)
	{
		finished = 1;
		ok = st->job_ok;
		kind = st->job_kind;
		snprintf(msg, sizeof(msg), "%s", st->job_result_msg);
		st->job_finished = 0;
	}
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
	if (!finished) return 0;

	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, 2000);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	st->status_ok = ok;
	snprintf(st->status_msg, sizeof(st->status_msg), "%s", msg);
	if (kind == FS_PACK_JOB_INSTALL || kind == FS_PACK_JOB_REFRESH)
		fs_pack_workshop_rescan_local(st);
	if (out_toast && toast_sz) snprintf(out_toast, toast_sz, "%s", msg);
	return 1;
#else
	(void)st; (void)live; (void)out_toast; (void)toast_sz;
	return 0;
#endif
}

static void draw_pack_panel(
	const struct fs_overlay_theme_mgr *ov,
	struct fs_art_ctx *art,
	int slot,
	float x, float y, float w, float h,
	float rad,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow)
{
	if (ov)
		fs_overlay_theme_draw_9slice(ov, art, slot, x, y, w, h, rad, bg_r, bg_g, bg_b, bg_a, br_r, br_g, br_b, br_a, glow);
	else
		fs_art_draw_glass_panel(art, x, y, w, h, rad, bg_r, bg_g, bg_b, bg_a, br_r, br_g, br_b, br_a, glow);
}

static int filter_match_cat(const char *cat, int filter)
{
	if (filter == 0) return 1;
	if (filter == 1) return _stricmp(cat, "props") == 0;
	if (filter == 2) return _stricmp(cat, "weapons") == 0;
	if (filter == 3) return _stricmp(cat, "vehicles") == 0;
	if (filter == 4) return _stricmp(cat, "structures") == 0;
	return 1;
}

void fs_pack_workshop_render(
	struct fs_art_ctx *art,
	const struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *st,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float sx = w / 1000.0f, sy = h / 540.0f;
	float s = sx < sy ? sx : sy;
	float pad = floorf(14.0f * s);
	float top_y = y + pad;
	float sub_w = floorf(148.0f * s), sub_h = floorf(30.0f * s), gap = floorf(8.0f * s);
	const char *sub_lbls[3] = { "COMMUNITY CATALOG", "INSTALLED PACKS", "SUBMIT FOR REVIEW" };
	float rx;
	float body_y, body_h;
	char line[320];
	int i;

	if (s < 0.78f) s = 0.78f;
	if (s > 1.75f) s = 1.75f;
	(void)live;

	/* Subtabs */
	for (i = 0; i < 3; i++)
	{
		float bx = x + pad + (float)i * (sub_w + gap);
		int act = (st->tab == i);
		int hov = pw_pt_in(mx, my, bx, top_y, sub_w, sub_h);
		draw_pack_panel(ov_themes, art, act ? FS_OV_BMP_TAB_ACTIVE : FS_OV_BMP_TAB_IDLE,
			bx, top_y, sub_w, sub_h, 8.0f * s,
			act ? T->surf_r : T->chrome_r, act ? T->surf_g : T->chrome_g, act ? T->surf_b : T->chrome_b, act ? 245 : 210,
			act ? T->pri_r : (hov ? T->sec_r : T->border_r), act ? T->pri_g : (hov ? T->sec_g : T->border_g),
			act ? T->pri_b : (hov ? T->sec_b : T->border_b), act ? 255 : 185, act);
		fs_art_draw_text(art, FS_FONT_BOLD, sub_lbls[i], bx + 10.0f * s, top_y + 8.0f * s,
			pw_px(10.5f, s), act ? T->pri_r : T->txt_r, act ? T->pri_g : T->txt_g, act ? T->pri_b : T->txt_b, 255, sub_w - 18.0f * s);
	}

	/* Right utility buttons */
	rx = x + w - pad;
	{
		float bopen_w = floorf(122.0f * s);
		float bref_w = floorf(104.0f * s);
		rx -= bopen_w;
		fs_art_pill_button(art, rx, top_y, bopen_w, sub_h, "OPEN PACKS DIR",
			pw_pt_in(mx, my, rx, top_y, bopen_w, sub_h), 0, T->sec_r, T->sec_g, T->sec_b, pw_px(10.0f, s));
		rx -= (bref_w + gap);
		fs_art_pill_button(art, rx, top_y, bref_w, sub_h, "SYNC CATALOG",
			pw_pt_in(mx, my, rx, top_y, bref_w, sub_h), 0, T->pri_r, T->pri_g, T->pri_b, pw_px(10.0f, s));
	}

	body_y = top_y + sub_h + floorf(10.0f * s);
	body_h = h - (body_y - y) - floorf(42.0f * s);

	if (st->tab == FS_PACK_TAB_COMMUNITY)
	{
		const char *cats[5] = { "ALL", "PROPS", "WEAPONS", "VEHICLES", "STRUCTURES" };
		float cx = x + pad;
		float cy = body_y;
		float cw_btn = floorf(90.0f * s), ch_btn = floorf(24.0f * s);
		float list_y = cy + ch_btn + floorf(8.0f * s);
		float list_h = body_h - ch_btn - floorf(8.0f * s);
		float lw = floorf((w - pad * 2.0f) * 0.56f);
		float rw = (w - pad * 2.0f) - lw - floorf(12.0f * s);
		float rx_p = x + pad + lw + floorf(12.0f * s);
		int matches[FS_WORKSHOP_MAX_CATALOG];
		int mcnt = 0;

		for (i = 0; i < 5; i++)
		{
			float px = cx + (float)i * (cw_btn + 6.0f * s);
			fs_art_pill_button(art, px, cy, cw_btn, ch_btn, cats[i],
				pw_pt_in(mx, my, px, cy, cw_btn, ch_btn), st->category_filter == i, T->pri_r, T->pri_g, T->pri_b, pw_px(9.5f, s));
		}

		for (i = 0; i < st->catalog_count; i++)
		{
			if (filter_match_cat(st->catalog[i].category, st->category_filter))
				matches[mcnt++] = i;
		}
		if (st->selected_idx < 0 || st->selected_idx >= mcnt) st->selected_idx = 0;

		draw_pack_panel(ov_themes, art, FS_OV_BMP_CARD_BG, x + pad, list_y, lw, list_h, 10.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 185, 0);

		if (mcnt == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR,
				st->catalog_loaded ? "No approved packs match this filter yet. Check back or submit one!" : "Click SYNC CATALOG above to browse community GitHub Release .ofpack packs.",
				x + pad + 16.0f * s, list_y + 20.0f * s, pw_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, lw - 32.0f * s);
		}
		else
		{
			float row_h = floorf(56.0f * s);
			int max_vis = (int)((list_h - 14.0f * s) / row_h);
			int start = st->scroll_offset;
			if (start > mcnt - max_vis) start = mcnt - max_vis;
			if (start < 0) start = 0;
			for (i = 0; i < max_vis && (start + i) < mcnt; i++)
			{
				const struct fs_remote_pack_entry *pe = &st->catalog[matches[start + i]];
				float ry = list_y + 8.0f * s + (float)i * row_h;
				int sel = ((start + i) == st->selected_idx);
				int hov = pw_pt_in(mx, my, x + pad + 8.0f * s, ry, lw - 16.0f * s, row_h - 5.0f * s);
				char sz_s[32];
				pw_format_bytes(pe->size_bytes, sz_s, sizeof(sz_s));
				draw_pack_panel(ov_themes, art, sel ? FS_OV_BMP_BTN_ACTIVE : FS_OV_BMP_CARD_BG,
					x + pad + 8.0f * s, ry, lw - 16.0f * s, row_h - 5.0f * s, 8.0f * s,
					sel ? T->surf_r : T->chrome_r, sel ? T->surf_g : T->chrome_g, sel ? T->surf_b : T->chrome_b, 230,
					sel ? T->pri_r : (hov ? T->sec_r : T->border_r), sel ? T->pri_g : (hov ? T->sec_g : T->border_g),
					sel ? T->pri_b : (hov ? T->sec_b : T->border_b), sel ? 255 : 165, sel);
				fs_art_draw_text(art, FS_FONT_BOLD, pe->title,
					x + pad + 18.0f * s, ry + 7.0f * s, pw_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, lw - 148.0f * s);
				snprintf(line, sizeof(line), "%s  |  v%s  |  %s  |  %d subs", pe->author_name, pe->version, sz_s, pe->subscriber_count);
				fs_art_draw_text(art, FS_FONT_REGULAR, line,
					x + pad + 18.0f * s, ry + 27.0f * s, pw_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, lw - 148.0f * s);
				fs_art_draw_pill(art, x + pad + lw - 120.0f * s, ry + 13.0f * s, 102.0f * s, 22.0f * s,
					pe->installed ? (pe->update_available ? "UPDATE" : "INSTALLED") : (pe->subscribed ? "SUBSCRIBED" : "GET PACK"),
					T->chrome_r, T->chrome_g, T->chrome_b, 230,
					pe->installed ? 52 : T->pri_r, pe->installed ? 211 : T->pri_g, pe->installed ? 153 : T->pri_b, 210,
					pe->installed ? 52 : T->txt_r, pe->installed ? 211 : T->txt_g, pe->installed ? 153 : T->txt_b, 1, pw_px(9.5f, s));
			}
		}

		/* Right Details Card */
		draw_pack_panel(ov_themes, art, FS_OV_BMP_CARD_BG, rx_p, list_y, rw, list_h, 10.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, T->pri_r, T->pri_g, T->pri_b, 185, 0);
		if (mcnt > 0 && st->selected_idx >= 0 && st->selected_idx < mcnt)
		{
			const struct fs_remote_pack_entry *pe = &st->catalog[matches[st->selected_idx]];
			char sz_s[32];
			float bx_btn = rx_p + 14.0f * s, by_btn = list_y + list_h - 46.0f * s;
			pw_format_bytes(pe->size_bytes, sz_s, sizeof(sz_s));
			fs_art_draw_text(art, FS_FONT_HALO, pe->title, rx_p + 14.0f * s, list_y + 14.0f * s, pw_px(17.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, rw - 28.0f * s);
			snprintf(line, sizeof(line), "ID: %s  |  v%s  |  %s", pe->pack_id, pe->version, pe->category);
			fs_art_draw_text(art, FS_FONT_BOLD, line, rx_p + 14.0f * s, list_y + 42.0f * s, pw_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, rw - 28.0f * s);
			snprintf(line, sizeof(line), "Author: %s   |   Size: %s   |   Tags: %d", pe->author_name, sz_s, pe->tag_count);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, rx_p + 14.0f * s, list_y + 62.0f * s, pw_px(11.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - 28.0f * s);
			snprintf(line, sizeof(line), "SHA-256: %.20s...", pe->sha256);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, rx_p + 14.0f * s, list_y + 82.0f * s, pw_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - 28.0f * s);
			fs_art_draw_text(art, FS_FONT_REGULAR, pe->description[0] ? pe->description : "SharedForge .ofpack asset library for FaberCE & OpenForge.",
				rx_p + 14.0f * s, list_y + 108.0f * s, pw_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - 28.0f * s);

			fs_art_button(art, bx_btn, by_btn, floorf(168.0f * s), floorf(32.0f * s),
				pe->installed ? (pe->update_available ? "UPDATE PACK" : "REINSTALL PACK") : "SUBSCRIBE + DOWNLOAD",
				pw_pt_in(mx, my, bx_btn, by_btn, floorf(168.0f * s), floorf(32.0f * s)), 1, 34, 197, 94, pw_px(10.5f, s));
			if (pe->subscribed)
			{
				float ux = bx_btn + floorf(178.0f * s);
				fs_art_pill_button(art, ux, by_btn, floorf(120.0f * s), floorf(32.0f * s), "UNSUBSCRIBE",
					pw_pt_in(mx, my, ux, by_btn, floorf(120.0f * s), floorf(32.0f * s)), 0, 245, 158, 11, pw_px(10.0f, s));
			}
		}
	}
	else if (st->tab == FS_PACK_TAB_INSTALLED)
	{
		int cnt = shared_forge_packs_count();
		float imp_w = floorf(168.0f * s), btn_h = floorf(28.0f * s);
		float row_y0 = body_y + btn_h + floorf(8.0f * s);
		float list_h = body_h - btn_h - floorf(8.0f * s);
		fs_art_button(art, x + pad, body_y, imp_w, btn_h, "IMPORT LOCAL .OFPACK",
			pw_pt_in(mx, my, x + pad, body_y, imp_w, btn_h), 1, 34, 197, 94, pw_px(10.5f, s));
		snprintf(line, sizeof(line), "Active Multiplayer Manifest: %s",
			st->active_summary[0] ? st->active_summary : "(no enabled .ofpack packs)");
		fs_art_draw_text(art, FS_FONT_REGULAR, line, x + pad + imp_w + 14.0f * s, body_y + 6.0f * s,
			pw_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, w - pad * 2.0f - imp_w - 20.0f * s);

		draw_pack_panel(ov_themes, art, FS_OV_BMP_CARD_BG, x + pad, row_y0, w - pad * 2.0f, list_h, 10.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 185, 0);
		if (cnt == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, "No .ofpack packs installed in Suite\\SharedForge\\packs\\ yet.",
				x + pad + 16.0f * s, row_y0 + 20.0f * s, pw_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, w - pad * 2.0f - 32.0f * s);
		}
		else
		{
			float row_h = floorf(52.0f * s);
			int max_vis = (int)((list_h - 14.0f * s) / row_h);
			for (i = 0; i < cnt && i < max_vis; i++)
			{
				const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
				float ry = row_y0 + 8.0f * s + (float)i * row_h;
				float bw = floorf(98.0f * s);
				float bx2 = x + w - pad - 14.0f * s - bw;
				float bx1 = bx2 - bw - 8.0f * s;
				char sz_s[32];
				if (!pi || !pi->active) continue;
				pw_format_bytes(pi->total_stored_bytes, sz_s, sizeof(sz_s));
				fs_art_draw_rounded_box(art, x + pad + 10.0f * s, ry, w - pad * 2.0f - 20.0f * s, row_h - 5.0f * s, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 224);
				fs_art_draw_text(art, FS_FONT_BOLD, pi->name[0] ? pi->name : pi->id,
					x + pad + 20.0f * s, ry + 6.0f * s, pw_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, bx1 - x - pad - 30.0f * s);
				snprintf(line, sizeof(line), "%s  |  v%s  |  %u tags  |  %s  |  by %s",
					pi->id, pi->version, pi->entry_count, sz_s, pi->author);
				fs_art_draw_text(art, FS_FONT_REGULAR, line,
					x + pad + 20.0f * s, ry + 25.0f * s, pw_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, bx1 - x - pad - 30.0f * s);
				fs_art_pill_button(art, bx1, ry + 10.0f * s, bw, floorf(26.0f * s), pi->enabled ? "ENABLED" : "DISABLED",
					pw_pt_in(mx, my, bx1, ry + 10.0f * s, bw, floorf(26.0f * s)), pi->enabled, 52, 211, 153, pw_px(10.0f, s));
				fs_art_pill_button(art, bx2, ry + 10.0f * s, bw, floorf(26.0f * s), "REMOVE",
					pw_pt_in(mx, my, bx2, ry + 10.0f * s, bw, floorf(26.0f * s)), 0, 239, 68, 68, pw_px(10.0f, s));
			}
		}
	}
	else /* FS_PACK_TAB_SUBMIT */
	{
		float fx = x + pad, fy = body_y, fw = w - pad * 2.0f;
		const char *lbls[7] = { "PACK ID:", "TITLE:", "VERSION:", "CATEGORY:", "GITHUB RELEASE .OFPACK URL:", "SHA-256 + SIZE:", "DESCRIPTION:" };
		const char *vals[7];
		char sz_meta[96];
		snprintf(sz_meta, sizeof(sz_meta), "%s  (%s bytes, %d tags)",
			st->sub_sha256[0] ? st->sub_sha256 : "<pick .ofpack to auto-fill SHA-256>",
			st->sub_size_str[0] ? st->sub_size_str : "0", st->sub_tag_count);
		vals[0] = st->sub_pack_id; vals[1] = st->sub_title; vals[2] = st->sub_version;
		vals[3] = st->sub_category; vals[4] = st->sub_url; vals[5] = sz_meta; vals[6] = st->sub_desc;

		draw_pack_panel(ov_themes, art, FS_OV_BMP_CARD_BG, fx, fy, fw, body_h, 10.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 185, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "SUBMIT COMMUNITY .OFPACK (HOSTED VIA GITHUB RELEASES UP TO 2 GB)",
			fx + 14.0f * s, fy + 10.0f * s, pw_px(12.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, fw - 220.0f * s);
		fs_art_button(art, fx + fw - floorf(196.0f * s), fy + 8.0f * s, floorf(182.0f * s), floorf(26.0f * s), "INSPECT LOCAL .OFPACK",
			pw_pt_in(mx, my, fx + fw - floorf(196.0f * s), fy + 8.0f * s, floorf(182.0f * s), floorf(26.0f * s)), 0, T->pri_r, T->pri_g, T->pri_b, pw_px(10.0f, s));

		for (i = 0; i < 7; i++)
		{
			float row_y = fy + 40.0f * s + (float)i * floorf(32.0f * s);
			int f_id = (i < 5) ? (i + 1) : ((i == 5) ? 6 : 8);
			int foc = (st->sub_focus == f_id);
			fs_art_draw_text(art, FS_FONT_BOLD, lbls[i], fx + 14.0f * s, row_y + 6.0f * s, pw_px(10.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, floorf(180.0f * s));
			draw_pack_panel(ov_themes, art, FS_OV_BMP_INPUT_BG, fx + floorf(200.0f * s), row_y, fw - floorf(214.0f * s), floorf(26.0f * s), 6.0f * s,
				T->chrome_r, T->chrome_g, T->chrome_b, 240,
				foc ? 52 : T->border_r, foc ? 211 : T->border_g, foc ? 153 : T->border_b, foc ? 245 : 175, foc);
			fs_art_draw_text(art, FS_FONT_REGULAR, vals[i][0] ? vals[i] : "(click to type...)",
				fx + floorf(208.0f * s), row_y + 6.0f * s, pw_px(11.0f, s),
				vals[i][0] ? T->txt_r : T->mut_r, vals[i][0] ? T->txt_g : T->mut_g, vals[i][0] ? T->txt_b : T->mut_b, 255, fw - floorf(230.0f * s));
		}

		fs_art_button(art, fx + fw - floorf(196.0f * s), fy + body_h - floorf(38.0f * s), floorf(182.0f * s), floorf(30.0f * s),
			"SUBMIT FOR REVIEW", pw_pt_in(mx, my, fx + fw - floorf(196.0f * s), fy + body_h - floorf(38.0f * s), floorf(182.0f * s), floorf(30.0f * s)),
			1, 34, 197, 94, pw_px(11.0f, s));
	}

	/* Status / Active progress footer */
	{
		float fy = y + h - floorf(32.0f * s);
		char st_txt[280];
		if (fs_pack_workshop_is_busy(st))
		{
			char bd[32], bt[32];
			pw_format_bytes(st->job_bytes_done, bd, sizeof(bd));
			pw_format_bytes(st->job_bytes_total, bt, sizeof(bt));
			snprintf(st_txt, sizeof(st_txt), "%s: %s (%s / %s)", st->job_title, st->job_stage, bd, bt);
		}
		else
			snprintf(st_txt, sizeof(st_txt), "%s", st->status_msg[0] ? st->status_msg : "SharedForge Vault: packs/ ready for FaberCE & OpenForge (!FP: Guard)");
		fs_art_draw_text(art, FS_FONT_REGULAR, st_txt, x + pad, fy + 4.0f * s, pw_px(11.0f, s),
			st->status_ok ? 52 : T->mut_r, st->status_ok ? 211 : T->mut_g, st->status_ok ? 153 : T->mut_b, 255, w - pad * 2.0f);
	}
}

int fs_pack_workshop_handle_click(
	struct fs_pack_workshop_state *st,
	const struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz)
{
	float sx = w / 1000.0f, sy = h / 540.0f;
	float s = sx < sy ? sx : sy;
	float pad = floorf(14.0f * s);
	float top_y = y + pad;
	float sub_w = floorf(148.0f * s), sub_h = floorf(30.0f * s), gap = floorf(8.0f * s);
	float rx = x + w - pad;
	float body_y, body_h;
	int i;

	if (!st) return 0;
	if (s < 0.78f) s = 0.78f;
	if (s > 1.75f) s = 1.75f;

	for (i = 0; i < 3; i++)
	{
		float bx = x + pad + (float)i * (sub_w + gap);
		if (pw_pt_in(mx, my, bx, top_y, sub_w, sub_h))
		{
			st->tab = i;
			st->sub_focus = 0;
			return 1;
		}
	}

	{
		float bopen_w = floorf(122.0f * s);
		float bref_w = floorf(104.0f * s);
		rx -= bopen_w;
		if (pw_pt_in(mx, my, rx, top_y, bopen_w, sub_h))
		{
#ifdef _WIN32
			char pdir[512];
			shared_forge_ensure_dirs();
			if (shared_forge_packs_dir(pdir, sizeof(pdir)))
				ShellExecuteA(NULL, "open", pdir, NULL, NULL, SW_SHOWNORMAL);
#endif
			return 1;
		}
		rx -= (bref_w + gap);
		if (pw_pt_in(mx, my, rx, top_y, bref_w, sub_h))
		{
			fs_pack_workshop_refresh_async(st, live);
			return 1;
		}
	}

	body_y = top_y + sub_h + floorf(10.0f * s);
	body_h = h - (body_y - y) - floorf(42.0f * s);

	if (st->tab == FS_PACK_TAB_COMMUNITY)
	{
		float cw_btn = floorf(90.0f * s), ch_btn = floorf(24.0f * s);
		float list_y = body_y + ch_btn + floorf(8.0f * s);
		float list_h = body_h - ch_btn - floorf(8.0f * s);
		float lw = floorf((w - pad * 2.0f) * 0.56f);
		float rw = (w - pad * 2.0f) - lw - floorf(12.0f * s);
		float rx_p = x + pad + lw + floorf(12.0f * s);
		int matches[FS_WORKSHOP_MAX_CATALOG];
		int mcnt = 0;

		for (i = 0; i < 5; i++)
		{
			float px = x + pad + (float)i * (cw_btn + 6.0f * s);
			if (pw_pt_in(mx, my, px, body_y, cw_btn, ch_btn))
			{
				st->category_filter = i;
				st->selected_idx = 0;
				st->scroll_offset = 0;
				return 1;
			}
		}

		for (i = 0; i < st->catalog_count; i++)
			if (filter_match_cat(st->catalog[i].category, st->category_filter))
				matches[mcnt++] = i;

		if (mcnt > 0)
		{
			float row_h = floorf(56.0f * s);
			int max_vis = (int)((list_h - 14.0f * s) / row_h);
			int start = st->scroll_offset;
			if (start > mcnt - max_vis) start = mcnt - max_vis;
			if (start < 0) start = 0;
			for (i = 0; i < max_vis && (start + i) < mcnt; i++)
			{
				float ry = list_y + 8.0f * s + (float)i * row_h;
				if (pw_pt_in(mx, my, x + pad + 8.0f * s, ry, lw - 16.0f * s, row_h - 5.0f * s))
				{
					st->selected_idx = start + i;
					return 1;
				}
			}

			if (st->selected_idx >= 0 && st->selected_idx < mcnt)
			{
				const struct fs_remote_pack_entry *pe = &st->catalog[matches[st->selected_idx]];
				float bx_btn = rx_p + 14.0f * s, by_btn = list_y + list_h - 46.0f * s;
				(void)rw;
				if (pw_pt_in(mx, my, bx_btn, by_btn, floorf(168.0f * s), floorf(32.0f * s)))
				{
#ifdef _WIN32
					struct pw_worker_args *a = (struct pw_worker_args *)calloc(1, sizeof(*a));
					if (a)
					{
						char tbuf[96];
						a->st = st;
						a->kind = FS_PACK_JOB_INSTALL;
						snprintf(a->api_base, sizeof(a->api_base), "%s", st->api_base);
						if (live && live->session_token[0]) snprintf(a->bearer_token, sizeof(a->bearer_token), "%s", live->session_token);
						a->target = *pe;
						snprintf(tbuf, sizeof(tbuf), "INSTALLING %s", pe->title);
						pw_start_job(st, a, tbuf);
					}
#endif
					return 1;
				}
				if (pe->subscribed && pw_pt_in(mx, my, bx_btn + floorf(178.0f * s), by_btn, floorf(120.0f * s), floorf(32.0f * s)))
				{
#ifdef _WIN32
					struct pw_worker_args *a = (struct pw_worker_args *)calloc(1, sizeof(*a));
					if (a)
					{
						a->st = st;
						a->kind = FS_PACK_JOB_UNSUBSCRIBE;
						snprintf(a->api_base, sizeof(a->api_base), "%s", st->api_base);
						if (live && live->session_token[0]) snprintf(a->bearer_token, sizeof(a->bearer_token), "%s", live->session_token);
						a->target = *pe;
						pw_start_job(st, a, "UNSUBSCRIBING PACK");
					}
#endif
					return 1;
				}
			}
		}
	}
	else if (st->tab == FS_PACK_TAB_INSTALLED)
	{
		float imp_w = floorf(168.0f * s), btn_h = floorf(28.0f * s);
		float row_y0 = body_y + btn_h + floorf(8.0f * s);
		float list_h = body_h - btn_h - floorf(8.0f * s);
		int cnt = shared_forge_packs_count();

		if (pw_pt_in(mx, my, x + pad, body_y, imp_w, btn_h))
		{
			char picked[600], err[160] = "";
			if (fs_pick_file_dialog("OpenForge Asset Pack (*.ofpack)\0*.ofpack\0All Files (*.*)\0*.*\0",
				"Select SharedForge .ofpack Asset Pack", picked, sizeof(picked)))
			{
				shared_forge_ensure_dirs();
				if (shared_forge_packs_install_copy(picked, err, sizeof(err)))
				{
					fs_pack_workshop_rescan_local(st);
					snprintf(st->status_msg, sizeof(st->status_msg), "Imported local .ofpack into SharedForge.");
					st->status_ok = 1;
				}
				else
				{
					snprintf(st->status_msg, sizeof(st->status_msg), "Import failed: %s", err);
					st->status_ok = 0;
				}
				if (out_toast && toast_sz) snprintf(out_toast, toast_sz, "%s", st->status_msg);
			}
			return 1;
		}

		{
			float row_h = floorf(52.0f * s);
			int max_vis = (int)((list_h - 14.0f * s) / row_h);
			for (i = 0; i < cnt && i < max_vis; i++)
			{
				float ry = row_y0 + 8.0f * s + (float)i * row_h;
				float bw = floorf(98.0f * s);
				float bx2 = x + w - pad - 14.0f * s - bw;
				float bx1 = bx2 - bw - 8.0f * s;
				if (pw_pt_in(mx, my, bx1, ry + 10.0f * s, bw, floorf(26.0f * s)))
				{
					shared_forge_packs_toggle_enabled(i);
					fs_pack_workshop_rescan_local(st);
					return 1;
				}
				if (pw_pt_in(mx, my, bx2, ry + 10.0f * s, bw, floorf(26.0f * s)))
				{
					shared_forge_packs_remove(i);
					fs_pack_workshop_rescan_local(st);
					return 1;
				}
			}
		}
	}
	else if (st->tab == FS_PACK_TAB_SUBMIT)
	{
		float fx = x + pad, fy = body_y, fw = w - pad * 2.0f;
		if (pw_pt_in(mx, my, fx + fw - floorf(196.0f * s), fy + 8.0f * s, floorf(182.0f * s), floorf(26.0f * s)))
		{
			char picked[600], pid[64], sha[68], err[160] = "";
			uint64_t fsz = 0ULL;
			int tags = 0;
			if (fs_pick_file_dialog("OpenForge Asset Pack (*.ofpack)\0*.ofpack\0", "Inspect .ofpack for Submission", picked, sizeof(picked)))
			{
				if (pw_validate_and_hash_ofpack(picked, pid, sizeof(pid), sha, sizeof(sha), &fsz, &tags, err, sizeof(err)))
				{
					if (pid[0] && !st->sub_pack_id[0]) snprintf(st->sub_pack_id, sizeof(st->sub_pack_id), "%s", pid);
					snprintf(st->sub_sha256, sizeof(st->sub_sha256), "%s", sha);
					snprintf(st->sub_size_str, sizeof(st->sub_size_str), "%llu", (unsigned long long)fsz);
					st->sub_tag_count = tags;
					st->sub_entry_count = tags;
					snprintf(st->status_msg, sizeof(st->status_msg), "Verified .ofpack: SHA-256 computed, %d tags.", tags);
					st->status_ok = 1;
				}
				else
				{
					snprintf(st->status_msg, sizeof(st->status_msg), "%s", err);
					st->status_ok = 0;
				}
			}
			return 1;
		}
		for (i = 0; i < 7; i++)
		{
			float row_y = fy + 40.0f * s + (float)i * floorf(32.0f * s);
			if (pw_pt_in(mx, my, fx + floorf(200.0f * s), row_y, fw - floorf(214.0f * s), floorf(26.0f * s)))
			{
				st->sub_focus = (i < 5) ? (i + 1) : ((i == 5) ? 6 : 8);
				return 1;
			}
		}
		if (pw_pt_in(mx, my, fx + fw - floorf(196.0f * s), fy + body_h - floorf(38.0f * s), floorf(182.0f * s), floorf(30.0f * s)))
		{
			if (!live || !live->session_token[0])
			{
				snprintf(st->status_msg, sizeof(st->status_msg), "Sign in with your FaberLive account to submit packs.");
				st->status_ok = 0;
				return 1;
			}
#ifdef _WIN32
			{
				struct pw_worker_args *a = (struct pw_worker_args *)calloc(1, sizeof(*a));
				if (a)
				{
					a->st = st;
					a->kind = FS_PACK_JOB_SUBMIT;
					snprintf(a->api_base, sizeof(a->api_base), "%s", st->api_base);
					snprintf(a->bearer_token, sizeof(a->bearer_token), "%s", live->session_token);
					snprintf(a->sub_pack_id, sizeof(a->sub_pack_id), "%s", st->sub_pack_id);
					snprintf(a->sub_title, sizeof(a->sub_title), "%s", st->sub_title);
					snprintf(a->sub_version, sizeof(a->sub_version), "%s", st->sub_version);
					snprintf(a->sub_category, sizeof(a->sub_category), "%s", st->sub_category);
					snprintf(a->sub_url, sizeof(a->sub_url), "%s", st->sub_url);
					snprintf(a->sub_sha256, sizeof(a->sub_sha256), "%s", st->sub_sha256);
					a->sub_size_bytes = _strtoui64(st->sub_size_str, NULL, 10);
					a->sub_tag_count = st->sub_tag_count;
					a->sub_entry_count = st->sub_entry_count;
					snprintf(a->sub_desc, sizeof(a->sub_desc), "%s", st->sub_desc);
					pw_start_job(st, a, "SUBMITTING PACK FOR REVIEW");
				}
			}
#endif
			return 1;
		}
		st->sub_focus = 0;
	}
	return 0;
}

static char *active_sub_buf(struct fs_pack_workshop_state *st, size_t *out_cap)
{
	switch (st->sub_focus)
	{
	case 1: *out_cap = sizeof(st->sub_pack_id); return st->sub_pack_id;
	case 2: *out_cap = sizeof(st->sub_title); return st->sub_title;
	case 3: *out_cap = sizeof(st->sub_version); return st->sub_version;
	case 4: *out_cap = sizeof(st->sub_category); return st->sub_category;
	case 5: *out_cap = sizeof(st->sub_url); return st->sub_url;
	case 6: *out_cap = sizeof(st->sub_sha256); return st->sub_sha256;
	case 8: *out_cap = sizeof(st->sub_desc); return st->sub_desc;
	default: *out_cap = 0; return NULL;
	}
}

int fs_pack_workshop_text_active(const struct fs_pack_workshop_state *st)
{
	return (st && st->tab == FS_PACK_TAB_SUBMIT && st->sub_focus > 0) ? 1 : 0;
}

void fs_pack_workshop_handle_text(struct fs_pack_workshop_state *st, const char *text)
{
	size_t cap = 0, len;
	char *dst;
	if (!st || !text || !fs_pack_workshop_text_active(st)) return;
	dst = active_sub_buf(st, &cap);
	if (!dst || cap == 0) return;
	len = strlen(dst);
	while (*text && len + 1 < cap)
	{
		unsigned char c = (unsigned char)*text++;
		if (c >= 32 && c < 127) dst[len++] = (char)c;
	}
	dst[len] = '\0';
}

void fs_pack_workshop_handle_backspace(struct fs_pack_workshop_state *st)
{
	size_t cap = 0, len;
	char *dst;
	if (!st || !fs_pack_workshop_text_active(st)) return;
	dst = active_sub_buf(st, &cap);
	if (!dst) return;
	len = strlen(dst);
	if (len > 0) dst[len - 1] = '\0';
}

void fs_pack_workshop_handle_tab(struct fs_pack_workshop_state *st)
{
	static const int order[7] = { 1, 2, 3, 4, 5, 6, 8 };
	int i;
	if (!st || st->tab != FS_PACK_TAB_SUBMIT) return;
	for (i = 0; i < 7; i++)
	{
		if (st->sub_focus == order[i])
		{
			st->sub_focus = order[(i + 1) % 7];
			return;
		}
	}
	st->sub_focus = 1;
}

void fs_pack_workshop_handle_paste(struct fs_pack_workshop_state *st, const char *clip)
{
	fs_pack_workshop_handle_text(st, clip);
}

void fs_pack_workshop_handle_wheel(struct fs_pack_workshop_state *st, int wheel_y)
{
	if (!st) return;
	st->scroll_offset -= wheel_y;
	if (st->scroll_offset < 0) st->scroll_offset = 0;
}
