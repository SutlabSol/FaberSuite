#include "fs_updater.h"
#include "fs_version.h"
#include "sha256.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#endif

int fs_version_parse(const char *tag, int scheme_hint, struct fs_parsed_version *out)
{
	const char *p = tag;
	memset(out, 0, sizeof(*out));
	if (!tag || !tag[0])
		return 0;
	while (*p && isspace((unsigned char)*p)) p++;

	if (_strnicmp(p, "build-", 6) == 0 || _strnicmp(p, "build_", 6) == 0 ||
		(scheme_hint == FS_VER_BUILD_NUM && isdigit((unsigned char)*p) && !strchr(p, '.')))
	{
		if (!isdigit((unsigned char)*p))
			p += 6;
		out->scheme = FS_VER_BUILD_NUM;
		out->build = atoi(p);
		out->valid = (out->build > 0) ? 1 : 0;
		return out->valid;
	}

	if (*p == 'v' || *p == 'V')
		p++;
	if (sscanf(p, "%d.%d.%d", &out->major, &out->minor, &out->patch) >= 2)
	{
		size_t len = strlen(p);
		out->scheme = (scheme_hint == FS_VER_SEMVER_LETTER) ? FS_VER_SEMVER_LETTER : FS_VER_SEMVER;
		if (len > 0 && isalpha((unsigned char)p[len - 1]))
		{
			char lc = (char)tolower((unsigned char)p[len - 1]);
			out->letter = (lc - 'a') + 1;
			out->scheme = FS_VER_SEMVER_LETTER;
		}
		out->valid = 1;
		return 1;
	}
	return 0;
}

int fs_version_compare(const char *ver_a, const char *ver_b, int scheme_hint)
{
	struct fs_parsed_version a, b;
	int va = fs_version_parse(ver_a, scheme_hint, &a);
	int vb = fs_version_parse(ver_b, scheme_hint, &b);
	if (!va && !vb) return 0;
	if (va && !vb) return 1;
	if (!va && vb) return -1;

	if (a.scheme == FS_VER_BUILD_NUM || b.scheme == FS_VER_BUILD_NUM)
	{
		if (a.build != b.build) return (a.build > b.build) ? 1 : -1;
		return 0;
	}
	if (a.major != b.major) return (a.major > b.major) ? 1 : -1;
	if (a.minor != b.minor) return (a.minor > b.minor) ? 1 : -1;
	if (a.patch != b.patch) return (a.patch > b.patch) ? 1 : -1;
	if (a.letter != b.letter) return (a.letter > b.letter) ? 1 : -1;
	return 0;
}

#ifdef _WIN32
static int winhttp_crack_url_safe(const char *url, wchar_t *host, size_t hcap, INTERNET_PORT *port, wchar_t *path, size_t pcap, int *out_is_https)
{
	URL_COMPONENTSW uc;
	wchar_t wurl[1024];
	size_t i;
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
	if (uc.nScheme != INTERNET_SCHEME_HTTPS)
		return 0;
	if (out_is_https) *out_is_https = 1;
	*port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
	return 1;
}

static int winhttp_fetch_mem(const char *url, const char *accept_hdr, char **out_buf, size_t *out_sz, char *err_buf, size_t err_sz)
{
	wchar_t host[256], path[768], hdr[256];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1;
	HINTERNET hSess = NULL, hConn = NULL, hReq = NULL;
	DWORD status = 0, ssz = sizeof(status), avail = 0, got = 0;
	char *buf = NULL;
	size_t cap = 65536u, used = 0;

	if (!winhttp_crack_url_safe(url, host, 256, &port, path, 768, &is_https))
	{
		if (err_buf) snprintf(err_buf, err_sz, "Bad or untrusted URL");
		return 0;
	}
	hSess = WinHttpOpen(L"FaberOnline/5.23.4", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSess) return 0;
	WinHttpSetTimeouts(hSess, 6000, 8000, 8000, 15000);
	hConn = WinHttpConnect(hSess, host, port, 0);
	if (!hConn) { WinHttpCloseHandle(hSess); return 0; }
	hReq = WinHttpOpenRequest(hConn, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, is_https ? WINHTTP_FLAG_SECURE : 0);
	if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return 0; }

	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
		WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
	}
	_snwprintf(hdr, 256, L"Accept: %S\r\nUser-Agent: FaberOnline/5.23.4\r\n", accept_hdr ? accept_hdr : "*/*");
	if (!WinHttpSendRequest(hReq, hdr, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
		!WinHttpReceiveResponse(hReq, NULL))
	{
		if (err_buf) snprintf(err_buf, err_sz, "Network request failed (%lu)", (unsigned long)GetLastError());
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		return 0;
	}
	WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
	if (status < 200 || status >= 300)
	{
		if (err_buf) snprintf(err_buf, err_sz, "GitHub HTTP %lu", (unsigned long)status);
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		return 0;
	}

	buf = (char *)malloc(cap);
	if (!buf) { WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return 0; }
	{
		int rd_ok = 1;
		while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0)
		{
			if (used + avail + 1 > cap)
			{
				size_t ncap = cap * 2;
				char *nb;
				while (ncap < used + avail + 1) ncap *= 2;
				if (ncap > 8u * 1024u * 1024u) { rd_ok = 0; break; }
				nb = (char *)realloc(buf, ncap);
				if (!nb) { rd_ok = 0; break; }
				buf = nb; cap = ncap;
			}
			if (!WinHttpReadData(hReq, buf + used, avail, &got))
			{
				rd_ok = 0;
				break;
			}
			if (got == 0) break;
			used += got;
		}
		if (!rd_ok)
		{
			if (err_buf) snprintf(err_buf, err_sz, "Response read failed or too large");
			free(buf);
			WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
			return 0;
		}
	}
	buf[used] = '\0';
	WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
	*out_buf = buf;
	if (out_sz) *out_sz = used;
	return 1;
}
#endif

static int extract_json_str(const char *hay, const char *key, char *out, size_t cap)
{
	char pat[96];
	const char *p;
	size_t i = 0;
	snprintf(pat, sizeof(pat), "\"%s\"", key);
	p = strstr(hay, pat);
	if (!p) return 0;
	p += strlen(pat);
	while (*p && (*p == ' ' || *p == ':')) p++;
	if (*p != '"') return 0;
	p++;
	while (p[i] && p[i] != '"' && i + 1 < cap)
	{
		out[i] = p[i];
		i++;
	}
	out[i] = '\0';
	return out[0] ? 1 : 0;
}

int fs_updater_query_github_release(
	const char *repo,
	const char *preferred_asset,
	const char *fallback_asset,
	struct fs_github_release *out)
{
	memset(out, 0, sizeof(*out));
	if (!repo || !repo[0])
	{
		snprintf(out->error, sizeof(out->error), "No GitHub repo");
		return 0;
	}
#ifdef _WIN32
	{
		char url[512];
		char *json = NULL;
		size_t jsz = 0;
		const char *try_names[2];
		int ti;
		snprintf(url, sizeof(url), "https://api.github.com/repos/%s/releases/latest", repo);
		if (!winhttp_fetch_mem(url, "application/vnd.github+json", &json, &jsz, out->error, sizeof(out->error)))
			return 0;
		extract_json_str(json, "tag_name", out->tag_name, sizeof(out->tag_name));
		try_names[0] = preferred_asset;
		try_names[1] = fallback_asset;
		for (ti = 0; ti < 2 && !out->download_url[0]; ti++)
		{
			const char *pat = try_names[ti];
			const char *scan;
			int is_suffix;
			if (!pat || !pat[0]) continue;
			is_suffix = (pat[0] == '-' || pat[0] == '*') ? 1 : 0;
			if (pat[0] == '*') pat++;
			scan = json;
			while ((scan = strstr(scan, pat)) != NULL)
			{
				const char *du = NULL;
				if (is_suffix)
				{
					/* Verify pattern ends an asset filename or URL token (quoted) */
					size_t plen = strlen(pat);
					const char *back = scan;
					while (back > json && (back[-1] != '"')) back--;
					if (scan[plen] == '"' && strncmp(back, "http", 4) != 0)
					{
						size_t alen = (size_t)(scan + plen - back);
						if (alen < sizeof(out->asset_name))
						{
							memcpy(out->asset_name, back, alen);
							out->asset_name[alen] = '\0';
						}
						du = strstr(scan, "\"browser_download_url\"");
					}
				}
				else
				{
					du = strstr(scan, "\"browser_download_url\"");
					if (!du) du = scan;
					snprintf(out->asset_name, sizeof(out->asset_name), "%s", pat);
				}
				if (du && extract_json_str(du, "browser_download_url", out->download_url, sizeof(out->download_url)))
					break;
				scan += strlen(pat);
			}
		}
		if (!out->download_url[0] && preferred_asset && preferred_asset[0] != '-' && preferred_asset[0] != '*' && out->tag_name[0])
		{
			snprintf(out->asset_name, sizeof(out->asset_name), "%s", preferred_asset);
			snprintf(out->download_url, sizeof(out->download_url),
				"https://github.com/%s/releases/download/%s/%s", repo, out->tag_name, preferred_asset);
		}
		free(json);
		out->ok = (out->tag_name[0] && out->download_url[0]) ? 1 : 0;
		return out->ok;
	}
#else
	(void)preferred_asset; (void)fallback_asset;
	snprintf(out->error, sizeof(out->error), "WinHTTP required");
	return 0;
#endif
}

int fs_updater_download_to_file_resumable(
	const char *url,
	const char *dest_path,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *pause_flag,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	wchar_t host[256], path[768], extra_hdr[256];
	INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
	int is_https = 1;
	HINTERNET hSess = NULL, hConn = NULL, hReq = NULL;
	DWORD status = 0, ssz = sizeof(status), avail = 0, got = 0;
	unsigned long long total_len = 0ULL, done_bytes = 0ULL, resume_off = 0ULL;
	FILE *f;
	char tmp_path[600];
	uint8_t buf[65536];

	if (!winhttp_crack_url_safe(url, host, 256, &port, path, 768, &is_https))
		return 0;
	snprintf(tmp_path, sizeof(tmp_path), "%s.dl", dest_path);
	{
		FILE *rf = fopen(tmp_path, "rb");
		if (rf)
		{
			_fseeki64(rf, 0, SEEK_END);
			long long sz = _ftelli64(rf);
			if (sz > 0) resume_off = (unsigned long long)sz;
			fclose(rf);
		}
	}

	hSess = WinHttpOpen(L"FaberOnline/5.23.4", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSess) return 0;
	WinHttpSetTimeouts(hSess, 8000, 10000, 15000, 60000);
	hConn = WinHttpConnect(hSess, host, port, 0);
	if (!hConn) { WinHttpCloseHandle(hSess); return 0; }
	hReq = WinHttpOpenRequest(hConn, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, is_https ? WINHTTP_FLAG_SECURE : 0);
	if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return 0; }
	{
		DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
		WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
	}
	if (resume_off > 0ULL)
		_snwprintf(extra_hdr, 256, L"User-Agent: FaberOnline/5.23.4\r\nRange: bytes=%llu-\r\n", resume_off);
	else
		_snwprintf(extra_hdr, 256, L"User-Agent: FaberOnline/5.23.4\r\n");

	if (!WinHttpSendRequest(hReq, extra_hdr, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
		!WinHttpReceiveResponse(hReq, NULL))
	{
		if (err_buf) snprintf(err_buf, err_sz, "Download failed (%lu)", (unsigned long)GetLastError());
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		return 0;
	}
	WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
	if (status == 416 && resume_off > 0ULL)
	{
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		if (!MoveFileExA(tmp_path, dest_path, MOVEFILE_REPLACE_EXISTING) && rename(tmp_path, dest_path) != 0)
		{
			if (err_buf) snprintf(err_buf, err_sz, "Cannot finalize resumed download");
			return 0;
		}
		return 1;
	}
	if (status < 200 || status >= 300)
	{
		if (err_buf) snprintf(err_buf, err_sz, "Download HTTP %lu", (unsigned long)status);
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		return 0;
	}
	if (status != 206)
		resume_off = 0ULL;
	{
		wchar_t cl_buf[64] = { 0 };
		DWORD cl_sz = sizeof(cl_buf);
		if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, cl_buf, &cl_sz, WINHTTP_NO_HEADER_INDEX))
			total_len = resume_off + (unsigned long long)_wcstoui64(cl_buf, NULL, 10);
	}
	done_bytes = resume_off;

	f = fopen(tmp_path, (status == 206 && resume_off > 0ULL) ? "ab" : "wb");
	if (!f)
	{
		if (err_buf) snprintf(err_buf, err_sz, "Cannot write temp download");
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		return 0;
	}
	{
		int io_err = 0;
		while (1)
		{
			while (pause_flag && *pause_flag)
			{
				if (cancel_flag && *cancel_flag) break;
				if (progress_cb)
				{
					struct fs_import_progress pr;
					const char *leaf = strrchr(dest_path, '\\');
					memset(&pr, 0, sizeof(pr));
					snprintf(pr.stage, sizeof(pr.stage), "Download paused");
					snprintf(pr.current_file, sizeof(pr.current_file), "%s", leaf ? leaf + 1 : dest_path);
					pr.files_done = 0;
					pr.files_total = 1;
					pr.bytes_done = done_bytes;
					pr.bytes_total = total_len;
					pr.fraction = (total_len > 0ULL) ? (float)((double)done_bytes / (double)total_len) : -1.0f;
					progress_cb(&pr, progress_user);
				}
				Sleep(100);
			}
			if (cancel_flag && *cancel_flag)
			{
				fclose(f);
				remove(tmp_path);
				WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
				if (err_buf) snprintf(err_buf, err_sz, "Download cancelled");
				return 0;
			}
			if (!WinHttpQueryDataAvailable(hReq, &avail))
			{
				io_err = 1;
				break;
			}
			if (avail == 0)
				break;
			{
				DWORD chunk = (avail > (DWORD)sizeof(buf)) ? (DWORD)sizeof(buf) : avail;
				if (!WinHttpReadData(hReq, buf, chunk, &got))
				{
					io_err = 1;
					break;
				}
				if (got == 0) break;
				if (fwrite(buf, 1, got, f) != got)
				{
					io_err = 1;
					break;
				}
				done_bytes += (unsigned long long)got;
				if (progress_cb)
				{
					struct fs_import_progress pr;
					const char *leaf = strrchr(dest_path, '\\');
					memset(&pr, 0, sizeof(pr));
					snprintf(pr.stage, sizeof(pr.stage), "Downloading release archive...");
					snprintf(pr.current_file, sizeof(pr.current_file), "%s", leaf ? leaf + 1 : dest_path);
					pr.files_done = 0;
					pr.files_total = 1;
					pr.bytes_done = done_bytes;
					pr.bytes_total = total_len;
					pr.fraction = (total_len > 0ULL) ? (float)((double)done_bytes / (double)total_len) : -1.0f;
					progress_cb(&pr, progress_user);
				}
			}
		}
		fclose(f);
		WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess);
		if (io_err)
		{
			if (err_buf) snprintf(err_buf, err_sz, "Download stream interrupted or disk write failed");
			return 0;
		}
	}

	if (!MoveFileExA(tmp_path, dest_path, MOVEFILE_REPLACE_EXISTING))
	{
		remove(dest_path);
		if (rename(tmp_path, dest_path) != 0)
		{
			if (err_buf) snprintf(err_buf, err_sz, "Failed finalizing downloaded file");
			return 0;
		}
	}
	return 1;
#else
	(void)url; (void)dest_path; (void)progress_cb; (void)progress_user; (void)pause_flag; (void)cancel_flag; (void)err_buf; (void)err_sz;
	return 0;
#endif
}

int fs_updater_download_to_file_ex(
	const char *url,
	const char *dest_path,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz)
{
	return fs_updater_download_to_file_resumable(
		url, dest_path, progress_cb, progress_user, NULL, cancel_flag, err_buf, err_sz);
}

int fs_updater_download_to_file(
	const char *url,
	const char *dest_path,
	char *err_buf,
	size_t err_sz)
{
	return fs_updater_download_to_file_ex(url, dest_path, NULL, NULL, NULL, err_buf, err_sz);
}

int fs_updater_check_and_install_edition_stream(
	int edition_idx,
	const char *suite_root,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *pause_flag,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	const struct fs_edition_desc *ed = fs_editions_get(edition_idx);
	struct fs_github_release rel;
	char tmp_zip[600];
	char err[128] = "";

	if (msg_buf && msg_sz) msg_buf[0] = '\0';
	if (rt_opt && (strstr(rt_opt->installed_version, "(MIT DECOMP)") || strstr(rt_opt->installed_version, "(CLEAN BETA)")))
	{
		snprintf(rt_opt->latest_version, sizeof(rt_opt->latest_version), "%s", rt_opt->installed_version);
		rt_opt->update_available = 0;
		if (msg_buf) snprintf(msg_buf, msg_sz, "Managed by FaberSuite (%s)", rt_opt->installed_version);
		return 1;
	}
	if (!ed || !ed->github_repo)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Updated with FaberOnline releases");
		return 0;
	}
	if (progress_cb)
	{
		struct fs_import_progress pr;
		memset(&pr, 0, sizeof(pr));
		snprintf(pr.stage, sizeof(pr.stage), "Checking GitHub latest release...");
		snprintf(pr.current_file, sizeof(pr.current_file), "%s", ed->github_repo);
		pr.fraction = -1.0f;
		progress_cb(&pr, progress_user);
	}
	if (!fs_updater_query_github_release(ed->github_repo, ed->release_asset, ed->fallback_asset, &rel))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", rel.error[0] ? rel.error : "Release lookup failed");
		return 0;
	}
	if (rt_opt)
	{
		snprintf(rt_opt->latest_version, sizeof(rt_opt->latest_version), "%s", rel.tag_name);
		if (rt_opt->installed && rt_opt->installed_version[0] &&
			fs_version_compare(rel.tag_name, rt_opt->installed_version, ed->ver_scheme) > 0)
		{
			rt_opt->update_available = 1;
		}
		else
		{
			rt_opt->update_available = 0;
		}
	}
	if (!download_and_install)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Latest on GitHub: %s", rel.tag_name);
		return 1;
	}

	snprintf(tmp_zip, sizeof(tmp_zip), "%s\\External\\%s_release.zip", suite_root, ed->slug);
#ifdef _WIN32
	{
		char ext_dir[600];
		snprintf(ext_dir, sizeof(ext_dir), "%s\\External", suite_root);
		CreateDirectoryA(ext_dir, NULL);
	}
#endif
	if (!fs_updater_download_to_file_resumable(rel.download_url, tmp_zip, progress_cb, progress_user, pause_flag, cancel_flag, err, sizeof(err)))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Download failed");
		return 0;
	}
	if (!fs_zip_validate_and_install_edition_ex(edition_idx, tmp_zip, suite_root, rel.tag_name,
		progress_cb, progress_user, cancel_flag, err, sizeof(err)))
	{
		remove(tmp_zip);
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Install failed");
		return 0;
	}
	remove(tmp_zip);
	if (msg_buf) snprintf(msg_buf, msg_sz, "Installed %s (%s)", ed->title, rel.tag_name);
	return 1;
}

int fs_updater_check_and_install_edition_ex(
	int edition_idx,
	const char *suite_root,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_updater_check_and_install_edition_stream(
		edition_idx, suite_root, download_and_install, rt_opt,
		progress_cb, progress_user, NULL, cancel_flag, msg_buf, msg_sz);
}

int fs_updater_check_and_install_edition(
	int edition_idx,
	const char *suite_root,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_updater_check_and_install_edition_ex(
		edition_idx, suite_root, download_and_install, rt_opt, NULL, NULL, NULL, msg_buf, msg_sz);
}

int fs_updater_check_and_install_mantlecs_stream(
	const char *suite_root,
	int is_beta,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *pause_flag,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	const struct fs_edition_desc *ed = fs_editions_get(FS_ED_MANTLECS);
	char ver_str[64] = "";
	char err[160] = "";
	char *json = NULL;
	size_t jsz = 0;

	if (msg_buf && msg_sz) msg_buf[0] = '\0';
	if (progress_cb)
	{
		struct fs_import_progress pr;
		memset(&pr, 0, sizeof(pr));
		snprintf(pr.stage, sizeof(pr.stage), "Checking Mantle CS %s channel...", is_beta ? "Beta" : "Stable");
		snprintf(pr.current_file, sizeof(pr.current_file), "hub.mantlecs.com");
		pr.fraction = -1.0f;
		progress_cb(&pr, progress_user);
	}

	if (winhttp_fetch_mem("https://hub.mantlecs.com/v1/updates/latest.json",
		"application/json", &json, &jsz, err, sizeof(err)) && json)
	{
		const char *sect = is_beta ? strstr(json, "\"beta\"") : strstr(json, "\"stable\"");
		if (!sect) sect = is_beta ? strstr(json, "\"prerelease\"") : strstr(json, "\"standard\"");
		if (!sect) sect = json;
		if (!extract_json_str(sect, "version", ver_str, sizeof(ver_str)))
			extract_json_str(json, "version", ver_str, sizeof(ver_str));
		free(json);
	}
	if (!ver_str[0])
		snprintf(ver_str, sizeof(ver_str), "%s", is_beta ? "beta-portable" : "stable-portable");

	if (rt_opt)
	{
		snprintf(rt_opt->latest_version, sizeof(rt_opt->latest_version), "%s", ver_str);
		rt_opt->update_available = (rt_opt->installed && strcmp(ver_str, rt_opt->installed_version) != 0) ? 1 : 0;
	}

	if (!download_and_install)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Mantle CS (%s): %s", is_beta ? "Beta" : "Stable", ver_str);
		return 1;
	}

	{
		const char *dl_url = is_beta
			? "https://mantlecs.com/downloads/beta/portable"
			: "https://mantlecs.com/downloads/standard/portable";
		char ext_dir[600], tool_dir[600], part_exe[600], final_exe[600], ed_json[600];
		FILE *check_fp, *jf;
		unsigned char mz[2] = { 0, 0 };
		long long exe_sz = 0;

		snprintf(ext_dir, sizeof(ext_dir), "%s\\External", suite_root);
		CreateDirectoryA(ext_dir, NULL);
		snprintf(tool_dir, sizeof(tool_dir), "%s\\External\\MantleCS", suite_root);
		CreateDirectoryA(tool_dir, NULL);
		snprintf(part_exe, sizeof(part_exe), "%s\\Mantle.CS.exe.partial", tool_dir);
		snprintf(final_exe, sizeof(final_exe), "%s\\Mantle.CS.exe", tool_dir);

		if (!fs_updater_download_to_file_resumable(dl_url, part_exe, progress_cb, progress_user, pause_flag, cancel_flag, err, sizeof(err)))
		{
			remove(part_exe);
			if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Mantle CS portable download failed.");
			return 0;
		}

		check_fp = fopen(part_exe, "rb");
		if (check_fp)
		{
			fread(mz, 1, 2, check_fp);
			_fseeki64(check_fp, 0, SEEK_END);
			exe_sz = _ftelli64(check_fp);
			fclose(check_fp);
		}
		if (mz[0] != 'M' || mz[1] != 'Z' || exe_sz < (1024LL * 1024LL))
		{
			remove(part_exe);
			if (msg_buf) snprintf(msg_buf, msg_sz, "Downloaded file is not a valid Mantle CS portable executable.");
			return 0;
		}
		if (!MoveFileExA(part_exe, final_exe, MOVEFILE_REPLACE_EXISTING))
		{
			remove(final_exe);
			if (rename(part_exe, final_exe) != 0)
			{
				remove(part_exe);
				if (msg_buf) snprintf(msg_buf, msg_sz, "Failed moving Mantle.CS.exe into place (is it running?).");
				return 0;
			}
		}

		snprintf(ed_json, sizeof(ed_json), "%s\\edition.json", tool_dir);
		jf = fopen(ed_json, "wb");
		if (jf)
		{
			fprintf(jf,
				"{\n"
				"  \"id\": \"mantlecs\",\n"
				"  \"title\": \"%s\",\n"
				"  \"channel\": \"%s\",\n"
				"  \"version\": \"%s (%s)\",\n"
				"  \"external\": true\n"
				"}\n",
				ed ? ed->title : "MANTLE CS",
				is_beta ? "beta" : "stable",
				ver_str,
				is_beta ? "beta" : "stable");
			fclose(jf);
		}
		if (msg_buf) snprintf(msg_buf, msg_sz, "Installed Mantle CS Portable (%s - %s).", ver_str, is_beta ? "Beta" : "Stable");
		return 1;
	}
#else
	(void)suite_root; (void)is_beta; (void)download_and_install; (void)rt_opt;
	(void)progress_cb; (void)progress_user; (void)pause_flag; (void)cancel_flag;
	if (msg_buf && msg_sz) snprintf(msg_buf, msg_sz, "WinHTTP required");
	return 0;
#endif
}

int fs_updater_check_and_install_mantlecs_ex(
	const char *suite_root,
	int is_beta,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_updater_check_and_install_mantlecs_stream(
		suite_root, is_beta, download_and_install, rt_opt,
		progress_cb, progress_user, NULL, cancel_flag, msg_buf, msg_sz);
}

static int is_valid_sha256_hex(const char *s)
{
	size_t i;
	if (!s || strlen(s) != 64u)
		return 0;
	for (i = 0; i < 64u; i++)
	{
		char c = s[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
			return 0;
	}
	return 1;
}

int fs_updater_verify_file_sha256(const char *path, const char *expected_hex, char *actual_hex_out, size_t actual_cap)
{
	FILE *f;
	struct sha256 ctx;
	unsigned char digest[32];
	unsigned char buf[65536];
	size_t n;
	char hex[65];
	static const char k_hex[] = "0123456789abcdef";
	int i;

	if (actual_hex_out && actual_cap) actual_hex_out[0] = '\0';
	if (!path || !path[0])
		return 0;
	if (expected_hex && !is_valid_sha256_hex(expected_hex))
		return 0;

	f = fopen(path, "rb");
	if (!f)
		return 0;
	sha256_begin(&ctx);
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		sha256_add(&ctx, buf, (int)n);
	fclose(f);
	sha256_end(&ctx, digest);

	for (i = 0; i < 32; i++)
	{
		hex[i * 2] = k_hex[(digest[i] >> 4) & 0x0F];
		hex[i * 2 + 1] = k_hex[digest[i] & 0x0F];
	}
	hex[64] = '\0';
	if (actual_hex_out && actual_cap)
		snprintf(actual_hex_out, actual_cap, "%s", hex);
	if (!expected_hex)
		return 1;
	return _stricmp(hex, expected_hex) == 0 ? 1 : 0;
}

int fs_updater_url_is_trusted(const char *url)
{
	if (!url || !url[0])
		return 0;
	if (_strnicmp(url, "http://127.0.0.1/", 17) == 0 ||
		_strnicmp(url, "http://127.0.0.1:", 17) == 0 ||
		_strnicmp(url, "http://localhost/", 17) == 0 ||
		_strnicmp(url, "http://localhost:", 17) == 0)
		return 1;
	if (_strnicmp(url, "https://halostats.cc/", 21) == 0 ||
		_strnicmp(url, "https://www.halostats.cc/", 25) == 0 ||
		_strnicmp(url, "https://github.com/SutlabSol/", 29) == 0 ||
		_strnicmp(url, "https://objects.githubusercontent.com/", 38) == 0 ||
		_strnicmp(url, "https://release-assets.githubusercontent.com/", 45) == 0 ||
		_strnicmp(url, "https://api.github.com/repos/SutlabSol/", 39) == 0)
		return 1;
	return 0;
}

int fs_updater_check_hub_manifest(
	const char *api_base_url,
	const char *channel,
	const char *current_version,
	struct fs_hub_update_info *out_info,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	char base[256];
	char url[512];
	const char *ch;
	char *json = NULL;
	size_t jsz = 0;
	size_t blen;

	if (err_buf && err_sz) err_buf[0] = '\0';
	if (!out_info) return 0;
	memset(out_info, 0, sizeof(*out_info));

	snprintf(base, sizeof(base), "%s", (api_base_url && api_base_url[0]) ? api_base_url : "https://halostats.cc");
	blen = strlen(base);
	while (blen > 0 && base[blen - 1] == '/') base[--blen] = '\0';
	ch = (channel && _stricmp(channel, "testing") == 0) ? "testing" : "stable";
	snprintf(url, sizeof(url), "%s/api/lite-manifest?channel=%s", base, ch);

	if (!fs_updater_url_is_trusted(url))
	{
		if (err_buf) snprintf(err_buf, err_sz, "Untrusted manifest URL");
		return 0;
	}
	if (!winhttp_fetch_mem(url, "application/json", &json, &jsz, err_buf, err_sz))
		return 0;

	extract_json_str(json, "hub_version", out_info->latest_version, sizeof(out_info->latest_version));
	extract_json_str(json, "hub_release_tag", out_info->release_tag, sizeof(out_info->release_tag));
	extract_json_str(json, "hub_release_notes", out_info->release_notes, sizeof(out_info->release_notes));
	extract_json_str(json, "hub_zip_url", out_info->zip_url, sizeof(out_info->zip_url));
	extract_json_str(json, "hub_zip_sha256", out_info->zip_sha256, sizeof(out_info->zip_sha256));
	extract_json_str(json, "lite_dll_version", out_info->lite_dll_version, sizeof(out_info->lite_dll_version));
	extract_json_str(json, "lite_dll_url", out_info->lite_dll_url, sizeof(out_info->lite_dll_url));
	extract_json_str(json, "lite_dll_sha256", out_info->lite_dll_sha256, sizeof(out_info->lite_dll_sha256));
	{
		char spv3_cand[512] = "";
		if (!extract_json_str(json, "spv3_download_url", spv3_cand, sizeof(spv3_cand)))
			extract_json_str(json, "spv3_moddb_url", spv3_cand, sizeof(spv3_cand));
		if (spv3_cand[0])
		{
			size_t si;
			int bad_char = 0;
			for (si = 0; spv3_cand[si]; si++)
			{
				unsigned char ch = (unsigned char)spv3_cand[si];
				if (ch <= 0x20 || ch == '"' || ch == '\'' || ch == '<' || ch == '>')
				{
					bad_char = 1;
					break;
				}
			}
			if (!bad_char && (
				_strnicmp(spv3_cand, "https://www.mediafire.com/", 26) == 0 ||
				_strnicmp(spv3_cand, "https://mediafire.com/", 22) == 0 ||
				_strnicmp(spv3_cand, "https://www.moddb.com/", 22) == 0 ||
				_strnicmp(spv3_cand, "https://moddb.com/", 18) == 0 ||
				_strnicmp(spv3_cand, "https://github.com/", 19) == 0 ||
				_strnicmp(spv3_cand, "https://halostats.cc/", 21) == 0))
			{
				snprintf(out_info->spv3_download_url, sizeof(out_info->spv3_download_url), "%s", spv3_cand);
			}
		}
	}
	free(json);

	if (!out_info->latest_version[0])
	{
		if (err_buf) snprintf(err_buf, err_sz, "Manifest missing hub_version");
		return 0;
	}
	if (out_info->latest_version[0] &&
		fs_version_compare(out_info->latest_version,
			(current_version && current_version[0]) ? current_version : FABERONLINE_VERSION_STRING,
			FS_VER_SEMVER) > 0 &&
		fs_updater_url_is_trusted(out_info->zip_url) &&
		is_valid_sha256_hex(out_info->zip_sha256))
	{
		out_info->has_update = 1;
	}
	return 1;
#else
	(void)api_base_url; (void)channel; (void)current_version; (void)out_info;
	if (err_buf && err_sz) snprintf(err_buf, err_sz, "WinHTTP required");
	return 0;
#endif
}

#ifdef _WIN32
static void ensure_dir_chain(const char *dir_path)
{
	char tmp[600];
	size_t i, len;
	snprintf(tmp, sizeof(tmp), "%s", dir_path);
	len = strlen(tmp);
	for (i = 0; i < len; i++)
	{
		if ((tmp[i] == '\\' || tmp[i] == '/') && i > 2)
		{
			char saved = tmp[i];
			tmp[i] = '\0';
			CreateDirectoryA(tmp, NULL);
			tmp[i] = saved;
		}
	}
	CreateDirectoryA(tmp, NULL);
}

static int copy_tree_overwrite(const char *src_dir, const char *dst_dir)
{
	WIN32_FIND_DATAA fd;
	HANDLE hFind;
	char pat[600];
	char sp[600], dp[600];

	ensure_dir_chain(dst_dir);
	snprintf(pat, sizeof(pat), "%s\\*", src_dir);
	hFind = FindFirstFileA(pat, &fd);
	if (hFind == INVALID_HANDLE_VALUE)
		return 0;
	do
	{
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		snprintf(sp, sizeof(sp), "%s\\%s", src_dir, fd.cFileName);
		snprintf(dp, sizeof(dp), "%s\\%s", dst_dir, fd.cFileName);
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (!copy_tree_overwrite(sp, dp))
			{
				FindClose(hFind);
				return 0;
			}
		}
		else
		{
			char oldp[620];
			DWORD attr = GetFileAttributesA(dp);
			if (attr != INVALID_FILE_ATTRIBUTES)
			{
				snprintf(oldp, sizeof(oldp), "%s.old", dp);
				DeleteFileA(oldp);
				MoveFileExA(dp, oldp, MOVEFILE_REPLACE_EXISTING);
			}
			if (!CopyFileA(sp, dp, FALSE))
			{
				FindClose(hFind);
				return 0;
			}
		}
	} while (FindNextFileA(hFind, &fd));
	FindClose(hFind);
	return 1;
}
#endif

int fs_updater_stage_hub_self_update(
	const char *suite_root,
	const struct fs_hub_update_info *info,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *pause_flag,
	volatile long *cancel_flag,
	char *out_payload_dir,
	size_t payload_cap,
	char *out_helper_exe,
	size_t helper_cap,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char stage_dir[600];
	char zip_path[600];
	char payload_dir[600];
	char payload_exe[600];
	char helper_exe[600];
	char actual_hex[68];
	char err[160] = "";

	if (msg_buf && msg_sz) msg_buf[0] = '\0';
	if (out_payload_dir && payload_cap) out_payload_dir[0] = '\0';
	if (out_helper_exe && helper_cap) out_helper_exe[0] = '\0';
	if (!suite_root || !suite_root[0] || !info)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Missing update info");
		return 0;
	}
	if (!fs_updater_url_is_trusted(info->zip_url))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Untrusted Hub update URL rejected");
		return 0;
	}
	if (!is_valid_sha256_hex(info->zip_sha256))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Missing or invalid Hub SHA-256 digest");
		return 0;
	}

	snprintf(stage_dir, sizeof(stage_dir), "%s\\Suite\\_update_stage", suite_root);
	ensure_dir_chain(stage_dir);
	snprintf(zip_path, sizeof(zip_path), "%s\\FaberOnline-update.zip", stage_dir);
	snprintf(payload_dir, sizeof(payload_dir), "%s\\payload", stage_dir);
	remove(zip_path);
	{
		char dl_part[620];
		snprintf(dl_part, sizeof(dl_part), "%s.dl", zip_path);
		remove(dl_part);
	}

	if (!fs_updater_download_to_file_resumable(
			info->zip_url, zip_path, progress_cb, progress_user, pause_flag, cancel_flag, err, sizeof(err)))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Hub update download failed");
		return 0;
	}

	if (progress_cb)
	{
		struct fs_import_progress pr;
		memset(&pr, 0, sizeof(pr));
		snprintf(pr.stage, sizeof(pr.stage), "Verifying SHA-256 checksum...");
		snprintf(pr.current_file, sizeof(pr.current_file), "FaberOnline-update.zip");
		pr.fraction = -1.0f;
		progress_cb(&pr, progress_user);
	}

	if (!fs_updater_verify_file_sha256(zip_path, info->zip_sha256, actual_hex, sizeof(actual_hex)))
	{
		remove(zip_path);
		if (msg_buf) snprintf(msg_buf, msg_sz, "SHA-256 mismatch on Hub update archive");
		return 0;
	}

	if (!fs_zip_extract_checked(
			zip_path, payload_dir, "FaberOnline.exe", NULL,
			512ULL * 1024ULL * 1024ULL, progress_cb, progress_user, cancel_flag, err, sizeof(err)))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Failed extracting Hub update archive");
		return 0;
	}

	snprintf(payload_exe, sizeof(payload_exe), "%s\\FaberOnline.exe", payload_dir);
	snprintf(helper_exe, sizeof(helper_exe), "%s\\FaberOnline.updater.exe", stage_dir);
	if (!CopyFileA(payload_exe, helper_exe, FALSE))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed staging updater binary");
		return 0;
	}

	if (out_payload_dir && payload_cap)
		snprintf(out_payload_dir, payload_cap, "%s", payload_dir);
	if (out_helper_exe && helper_cap)
		snprintf(out_helper_exe, helper_cap, "%s", helper_exe);
	if (msg_buf) snprintf(msg_buf, msg_sz, "Staged FaberOnline v%s (SHA-256 verified)", info->latest_version);
	return 1;
#else
	(void)suite_root; (void)info; (void)progress_cb; (void)progress_user;
	(void)pause_flag; (void)cancel_flag; (void)out_payload_dir; (void)payload_cap;
	(void)out_helper_exe; (void)helper_cap;
	if (msg_buf && msg_sz) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}

int fs_updater_apply_staged_update(
	unsigned long wait_pid,
	const char *payload_dir,
	const char *suite_root,
	int relaunch,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	static const char *const k_root_files[] = {
		"FaberOnlineLite.dll",
		"SDL3.dll",
		"WebView2Loader.dll",
		"brokers.txt",
		"masters.txt"
	};
	static const char *const k_sub_trees[] = {
		"Suite\\FaberCore",
		"Suite\\Stubbs",
		"Suite\\HubAssets"
	};
	static const char *const k_stock_themes[] = {
		"Halo_CE_Classic",
		"Forerunner_Abyss",
		"UNSC_Autumn",
		"Covenant_Plasma",
		"Silent_Cartographer"
	};
	char src_exe[600], dst_exe[600], old_exe[600];
	size_t i;

	if (err_buf && err_sz) err_buf[0] = '\0';
	if (!payload_dir || !payload_dir[0] || !suite_root || !suite_root[0])
	{
		if (err_buf) snprintf(err_buf, err_sz, "Missing payload_dir or suite_root");
		return 0;
	}

	if (wait_pid != 0)
	{
		HANDLE hProc = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)wait_pid);
		if (hProc)
		{
			WaitForSingleObject(hProc, 15000);
			CloseHandle(hProc);
		}
	}

	snprintf(src_exe, sizeof(src_exe), "%s\\FaberOnline.exe", payload_dir);
	snprintf(dst_exe, sizeof(dst_exe), "%s\\FaberOnline.exe", suite_root);
	snprintf(old_exe, sizeof(old_exe), "%s\\FaberOnline.exe.old", suite_root);
	if (GetFileAttributesA(src_exe) == INVALID_FILE_ATTRIBUTES)
	{
		if (err_buf) snprintf(err_buf, err_sz, "Payload missing FaberOnline.exe");
		return 0;
	}

	ensure_dir_chain(suite_root);
	DeleteFileA(old_exe);
	if (GetFileAttributesA(dst_exe) != INVALID_FILE_ATTRIBUTES)
		MoveFileExA(dst_exe, old_exe, MOVEFILE_REPLACE_EXISTING);
	if (!CopyFileA(src_exe, dst_exe, FALSE))
	{
		DWORD errc = GetLastError();
		if (GetFileAttributesA(old_exe) != INVALID_FILE_ATTRIBUTES)
			MoveFileExA(old_exe, dst_exe, MOVEFILE_REPLACE_EXISTING);
		if (err_buf) snprintf(err_buf, err_sz, "Failed replacing FaberOnline.exe (%lu)", (unsigned long)errc);
		return 0;
	}

	for (i = 0; i < sizeof(k_root_files) / sizeof(k_root_files[0]); i++)
	{
		char sp[600], dp[600], op[620];
		snprintf(sp, sizeof(sp), "%s\\%s", payload_dir, k_root_files[i]);
		if (GetFileAttributesA(sp) == INVALID_FILE_ATTRIBUTES)
			continue;
		snprintf(dp, sizeof(dp), "%s\\%s", suite_root, k_root_files[i]);
		snprintf(op, sizeof(op), "%s.old", dp);
		DeleteFileA(op);
		if (GetFileAttributesA(dp) != INVALID_FILE_ATTRIBUTES)
			MoveFileExA(dp, op, MOVEFILE_REPLACE_EXISTING);
		CopyFileA(sp, dp, FALSE);
	}

	for (i = 0; i < sizeof(k_sub_trees) / sizeof(k_sub_trees[0]); i++)
	{
		char sp[600], dp[600];
		snprintf(sp, sizeof(sp), "%s\\%s", payload_dir, k_sub_trees[i]);
		if (GetFileAttributesA(sp) == INVALID_FILE_ATTRIBUTES)
			continue;
		snprintf(dp, sizeof(dp), "%s\\%s", suite_root, k_sub_trees[i]);
		copy_tree_overwrite(sp, dp);
	}

	/* Mirror only the 5 stock OverlayThemes preset folders; preserve all custom user themes */
	for (i = 0; i < sizeof(k_stock_themes) / sizeof(k_stock_themes[0]); i++)
	{
		char sp[600], dp[600];
		snprintf(sp, sizeof(sp), "%s\\Suite\\OverlayThemes\\%s", payload_dir, k_stock_themes[i]);
		if (GetFileAttributesA(sp) == INVALID_FILE_ATTRIBUTES)
			continue;
		snprintf(dp, sizeof(dp), "%s\\Suite\\OverlayThemes\\%s", suite_root, k_stock_themes[i]);
		copy_tree_overwrite(sp, dp);
	}

	/* Mirror FaberOnlineLite.dll + runtime_version.txt into %LOCALAPPDATA%\FaberOnline\runtime */
	{
		char local_app[512];
		char src_lite[600];
		snprintf(src_lite, sizeof(src_lite), "%s\\FaberOnlineLite.dll", payload_dir);
		if (GetFileAttributesA(src_lite) != INVALID_FILE_ATTRIBUTES &&
			GetEnvironmentVariableA("LOCALAPPDATA", local_app, sizeof(local_app)) > 0)
		{
			char rt_dir[600], dst_lite[620], old_lite[620], ver_txt[620];
			FILE *vf;
			snprintf(rt_dir, sizeof(rt_dir), "%s\\FaberOnline\\runtime", local_app);
			ensure_dir_chain(rt_dir);
			snprintf(dst_lite, sizeof(dst_lite), "%s\\FaberOnlineLite.dll", rt_dir);
			snprintf(old_lite, sizeof(old_lite), "%s\\FaberOnlineLite.dll.old", rt_dir);
			DeleteFileA(old_lite);
			if (GetFileAttributesA(dst_lite) != INVALID_FILE_ATTRIBUTES)
				MoveFileExA(dst_lite, old_lite, MOVEFILE_REPLACE_EXISTING);
			CopyFileA(src_lite, dst_lite, FALSE);
			snprintf(ver_txt, sizeof(ver_txt), "%s\\runtime_version.txt", rt_dir);
			vf = fopen(ver_txt, "wb");
			if (vf)
			{
				fprintf(vf, "%s\n", FABERONLINE_VERSION_STRING);
				fclose(vf);
			}
		}
	}

	if (relaunch)
	{
		STARTUPINFOA si;
		PROCESS_INFORMATION pi;
		char cmd[700];
		memset(&si, 0, sizeof(si));
		si.cb = sizeof(si);
		memset(&pi, 0, sizeof(pi));
		snprintf(cmd, sizeof(cmd), "\"%s\" --post-update", dst_exe);
		if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, suite_root, &si, &pi))
		{
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
		}
	}
	return 1;
#else
	(void)wait_pid; (void)payload_dir; (void)suite_root; (void)relaunch;
	if (err_buf && err_sz) snprintf(err_buf, err_sz, "Windows required");
	return 0;
#endif
}
