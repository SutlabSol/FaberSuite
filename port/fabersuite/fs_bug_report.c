#include "fs_bug_report.h"
#include "fs_version.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static const char *const k_prod_slugs[FS_BUG_PROD_COUNT] = {
	"faberonline", "halostats", "faberce", "openforge", "xbox", "spv3",
	"stubbs", "faberh2", "faberh3", "faberodst", "faberhr"
};

static const char *const k_prod_labels[FS_BUG_PROD_COUNT] = {
	"FaberOnline Hub", "halostats.cc", "FaberCE", "OpenForge", "Xbox Mode", "SPV3.4",
	"Stubbs", "FaberH2", "FaberH3", "FaberODST", "FaberHR"
};

static const char *const k_cat_slugs[FS_BUG_CAT_COUNT] = {
	"crash", "networking", "graphics", "audio", "input", "ui", "progression", "updater", "other"
};

static const char *const k_cat_labels[FS_BUG_CAT_COUNT] = {
	"Crash", "Networking", "Graphics", "Audio", "Input", "UI", "Progression", "Updater", "Other"
};

static const char *const k_sev_slugs[FS_BUG_SEV_COUNT] = {
	"low", "normal", "high", "blocker"
};

static const char *const k_sev_labels[FS_BUG_SEV_COUNT] = {
	"Low", "Normal", "High", "Blocker"
};

const char *fs_bug_product_slug(int idx)
{
	if (idx < 0 || idx >= FS_BUG_PROD_COUNT) return "faberonline";
	return k_prod_slugs[idx];
}

const char *fs_bug_product_label(int idx)
{
	if (idx < 0 || idx >= FS_BUG_PROD_COUNT) return "FaberOnline Hub";
	return k_prod_labels[idx];
}

const char *fs_bug_category_slug(int idx)
{
	if (idx < 0 || idx >= FS_BUG_CAT_COUNT) return "other";
	return k_cat_slugs[idx];
}

const char *fs_bug_category_label(int idx)
{
	if (idx < 0 || idx >= FS_BUG_CAT_COUNT) return "Other";
	return k_cat_labels[idx];
}

const char *fs_bug_severity_slug(int idx)
{
	if (idx < 0 || idx >= FS_BUG_SEV_COUNT) return "normal";
	return k_sev_slugs[idx];
}

const char *fs_bug_severity_label(int idx)
{
	if (idx < 0 || idx >= FS_BUG_SEV_COUNT) return "Normal";
	return k_sev_labels[idx];
}

void fs_bug_report_init(struct fs_bug_report_state *st)
{
	if (!st) return;
	memset(st, 0, sizeof(*st));
	st->product_idx = FS_BUG_PROD_FABERONLINE;
	st->category_idx = FS_BUG_CAT_OTHER;
	st->severity_idx = FS_BUG_SEV_NORMAL;
	st->attach_diag = 1;
	st->show_diag_preview = 1;
}

static int ed_idx_to_bug_product(int ed_idx)
{
	switch (ed_idx)
	{
	case FS_ED_XBOX:      return FS_BUG_PROD_XBOX;
	case FS_ED_FABERCE:   return FS_BUG_PROD_FABERCE;
	case FS_ED_OPENFORGE: return FS_BUG_PROD_OPENFORGE;
	case FS_ED_SPV3:      return FS_BUG_PROD_SPV3;
	case FS_ED_STUBBS:    return FS_BUG_PROD_STUBBS;
	case FS_ED_FABERH2:   return FS_BUG_PROD_FABERH2;
	case FS_ED_FABERH3:   return FS_BUG_PROD_FABERH3;
	case FS_ED_FABERODST: return FS_BUG_PROD_FABERODST;
	case FS_ED_FABERHR:   return FS_BUG_PROD_FABERHR;
	default:              return FS_BUG_PROD_FABERONLINE;
	}
}

static int bug_product_to_ed_idx(int prod_idx)
{
	switch (prod_idx)
	{
	case FS_BUG_PROD_XBOX:      return FS_ED_XBOX;
	case FS_BUG_PROD_FABERCE:   return FS_ED_FABERCE;
	case FS_BUG_PROD_OPENFORGE: return FS_ED_OPENFORGE;
	case FS_BUG_PROD_SPV3:      return FS_ED_SPV3;
	case FS_BUG_PROD_STUBBS:    return FS_ED_STUBBS;
	case FS_BUG_PROD_FABERH2:   return FS_ED_FABERH2;
	case FS_BUG_PROD_FABERH3:   return FS_ED_FABERH3;
	case FS_BUG_PROD_FABERODST: return FS_ED_FABERODST;
	case FS_BUG_PROD_FABERHR:   return FS_ED_FABERHR;
	default:                    return -1;
	}
}

static int match_ci_prefix(const char *s, const char *prefix)
{
	while (*prefix)
	{
		if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix))
			return 0;
		s++;
		prefix++;
	}
	return 1;
}

void fs_bug_report_redact_text(const char *src, char *out, size_t cap)
{
	size_t oi = 0;
	const char *p = src ? src : "";
	const char *k_red = "[REDACTED_TOKEN]";
	if (!out || cap == 0) return;
	out[0] = '\0';

	while (*p && oi + 1 < cap)
	{
		/* Scrub C:\Users\<name>\ -> C:\Users\<USER>\ */
		if (isalpha((unsigned char)p[0]) && p[1] == ':' && p[2] == '\\' && match_ci_prefix(p + 3, "Users\\"))
		{
			size_t prefix_len = 9; /* "C:\Users\" */
			if (oi + prefix_len + 7 < cap)
			{
				memcpy(out + oi, p, prefix_len);
				oi += prefix_len;
				memcpy(out + oi, "<USER>", 6);
				oi += 6;
			}
			p += prefix_len;
			while (*p && *p != '\\' && *p != '/' && *p != '\r' && *p != '\n' && *p != '"' && *p != '\'')
				p++;
			continue;
		}
		/* Scrub Bearer <tok>, X-Faber-Sig/EdSig/Enroll/PubKey, stats_key=, session_token= */
		if (match_ci_prefix(p, "Bearer ") ||
			match_ci_prefix(p, "X-Faber-Sig:") ||
			match_ci_prefix(p, "X-Faber-EdSig:") ||
			match_ci_prefix(p, "X-Faber-Enroll:") ||
			match_ci_prefix(p, "X-Faber-PubKey:") ||
			match_ci_prefix(p, "stats_key=") ||
			match_ci_prefix(p, "session_token="))
		{
			while (*p && *p != ' ' && *p != ':' && *p != '=' && oi + 1 < cap)
				out[oi++] = *p++;
			if ((*p == ':' || *p == '=') && oi + 1 < cap) out[oi++] = *p++;
			while ((*p == ' ' || *p == '\t') && oi + 1 < cap) out[oi++] = *p++;
			if (oi + strlen(k_red) + 1 < cap)
			{
				memcpy(out + oi, k_red, strlen(k_red));
				oi += strlen(k_red);
			}
			while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '"' && *p != '\'' && *p != '&')
				p++;
			continue;
		}
		out[oi++] = *p++;
	}
	out[oi] = '\0';
}

static int find_latest_log_file(const char *logs_dir, char *out_path, size_t cap)
{
#ifdef _WIN32
	char pat[640];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	FILETIME best_ft;
	int found = 0;

	if (!logs_dir || !logs_dir[0] || !out_path || cap == 0) return 0;
	out_path[0] = '\0';
	memset(&best_ft, 0, sizeof(best_ft));
	snprintf(pat, sizeof(pat), "%s\\*.log", logs_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return 0;
	do
	{
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			if (!found || CompareFileTime(&fd.ftLastWriteTime, &best_ft) > 0)
			{
				best_ft = fd.ftLastWriteTime;
				snprintf(out_path, cap, "%s\\%s", logs_dir, fd.cFileName);
				found = 1;
			}
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return found;
#else
	(void)logs_dir; (void)out_path; (void)cap;
	return 0;
#endif
}

static void read_tail_file(const char *path, char *out, size_t cap)
{
	FILE *f;
	long sz, start;
	size_t n;
	char *raw;

	if (!path || !path[0] || !out || cap < 2) return;
	out[0] = '\0';
	f = fopen(path, "rb");
	if (!f) return;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	if (sz <= 0) { fclose(f); return; }
	start = (sz > (long)(cap - 1)) ? (sz - (long)(cap - 1)) : 0;
	fseek(f, start, SEEK_SET);
	raw = (char *)malloc(cap);
	if (!raw) { fclose(f); return; }
	n = fread(raw, 1, cap - 1, f);
	fclose(f);
	raw[n] = '\0';
	fs_bug_report_redact_text(raw, out, cap);
	free(raw);
}

void fs_bug_report_collect_diagnostics(
	struct fs_bug_report_state *st,
	const char *suite_root,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const char *renderer_name,
	const char *hub_theme)
{
	int ed_idx;
	char target_ver[64] = FABERONLINE_VERSION_STRING;
	char os_str[64] = "Windows";
	char logs_dir[640] = "";
	char latest_log[680] = "";
	char tail_buf[3600] = "";

	if (!st) return;
	ed_idx = bug_product_to_ed_idx(st->product_idx);
	if (ed_idx >= 0 && rt && rt[ed_idx].installed_version[0])
		snprintf(target_ver, sizeof(target_ver), "%s", rt[ed_idx].installed_version);
	else if (st->product_idx == FS_BUG_PROD_HALOSTATS)
		snprintf(target_ver, sizeof(target_ver), "web v%s", FABERONLINE_VERSION_STRING);
	else
		snprintf(target_ver, sizeof(target_ver), "v%s", FABERONLINE_VERSION_STRING);

#ifdef _WIN32
	{
		DWORD maj = 10, bld = 0;
		HKEY hk;
		if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ, &hk) == ERROR_SUCCESS)
		{
			char bstr[32] = "";
			DWORD bsz = sizeof(bstr);
			if (RegQueryValueExA(hk, "CurrentBuildNumber", NULL, NULL, (LPBYTE)bstr, &bsz) == ERROR_SUCCESS && bstr[0])
			{
				bld = (DWORD)strtoul(bstr, NULL, 10);
				maj = (bld >= 22000) ? 11 : 10;
			}
			RegCloseKey(hk);
		}
		snprintf(os_str, sizeof(os_str), "Windows %lu Build %lu", (unsigned long)maj, (unsigned long)bld);
	}
#endif

	snprintf(st->client_version, sizeof(st->client_version), "%s %s",
		fs_bug_product_label(st->product_idx), target_ver);
	snprintf(st->platform_json, sizeof(st->platform_json),
		"{\"os\":\"%s\",\"hub\":\"v%s\",\"renderer\":\"%s\",\"theme\":\"%s\"}",
		os_str, FABERONLINE_VERSION_STRING,
		(renderer_name && renderer_name[0]) ? renderer_name : "SDL3",
		(hub_theme && hub_theme[0]) ? hub_theme : "Default");
	snprintf(st->diag_summary, sizeof(st->diag_summary),
		"FaberOnline: v%s\nTarget:      %s\nOS:          %s\nRenderer:    %s\nTheme:       %s",
		FABERONLINE_VERSION_STRING,
		st->client_version,
		os_str,
		(renderer_name && renderer_name[0]) ? renderer_name : "SDL3",
		(hub_theme && hub_theme[0]) ? hub_theme : "Default");

	if (ed_idx >= 0 && rt && rt[ed_idx].resolved_dir[0])
		snprintf(logs_dir, sizeof(logs_dir), "%s\\logs", rt[ed_idx].resolved_dir);
	else if (suite_root && suite_root[0])
		snprintf(logs_dir, sizeof(logs_dir), "%s\\logs", suite_root);

	if (logs_dir[0] && find_latest_log_file(logs_dir, latest_log, sizeof(latest_log)))
		read_tail_file(latest_log, tail_buf, sizeof(tail_buf));

	if (tail_buf[0])
	{
		snprintf(st->log_excerpt, sizeof(st->log_excerpt), "%s\n\n--- latest log tail (redacted) ---\n%s",
			st->diag_summary, tail_buf);
	}
	else
	{
		snprintf(st->log_excerpt, sizeof(st->log_excerpt), "%s\n\n(No recent .log file found)",
			st->diag_summary);
	}
}

void fs_bug_report_open(
	struct fs_bug_report_state *st,
	int active_ed_idx,
	int is_custom,
	const char *custom_name,
	const char *suite_root,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const char *renderer_name,
	const char *hub_theme)
{
	if (!st) return;
	if (!st->submitting)
	{
		st->submit_done = 0;
		st->submit_ok = 0;
		st->result_msg[0] = '\0';
	}
	st->third_party_notice = 0;
	st->third_party_name[0] = '\0';
	st->third_party_url[0] = '\0';
	st->focus_field = 1;

	if (is_custom)
	{
		st->third_party_notice = 1;
		snprintf(st->third_party_name, sizeof(st->third_party_name), "%s",
			(custom_name && custom_name[0]) ? custom_name : "Custom .EXE Shortcut");
		st->product_idx = FS_BUG_PROD_FABERONLINE;
	}
	else if (active_ed_idx == FS_ED_OPENCE)
	{
		st->third_party_notice = 1;
		snprintf(st->third_party_name, sizeof(st->third_party_name), "OpenCE");
		snprintf(st->third_party_url, sizeof(st->third_party_url), "https://github.com/OpenCommunityEdition/OpenCE/issues");
		st->product_idx = FS_BUG_PROD_FABERONLINE;
	}
	else if (active_ed_idx == FS_ED_CONTENT_EVOLVED)
	{
		st->third_party_notice = 1;
		snprintf(st->third_party_name, sizeof(st->third_party_name), "Content Evolved");
		snprintf(st->third_party_url, sizeof(st->third_party_url), "https://github.com/Watanoge/halo-content-evolved/issues");
		st->product_idx = FS_BUG_PROD_FABERONLINE;
	}
	else if (active_ed_idx == FS_ED_CHUPATHINGY)
	{
		st->third_party_notice = 1;
		snprintf(st->third_party_name, sizeof(st->third_party_name), "Chupathingy CE");
		snprintf(st->third_party_url, sizeof(st->third_party_url), "https://github.com/ChupathingyCE/chupathingyce/issues");
		st->product_idx = FS_BUG_PROD_FABERONLINE;
	}
	else if (active_ed_idx == FS_ED_MANTLECS)
	{
		st->third_party_notice = 1;
		snprintf(st->third_party_name, sizeof(st->third_party_name), "Mantle CS");
		st->product_idx = FS_BUG_PROD_FABERONLINE;
	}
	else
	{
		st->product_idx = ed_idx_to_bug_product(active_ed_idx);
	}

	fs_bug_report_collect_diagnostics(st, suite_root, rt, renderer_name, hub_theme);
}

void fs_bug_report_format_clipboard(const struct fs_bug_report_state *st, char *out, size_t cap)
{
	if (!st || !out || cap == 0) return;
	snprintf(out, cap,
		"### [%s] %s\n- Category: %s | Severity: %s\n- Version: %s\n\n%s\n\nRepro:\n%s\n\nDiagnostics:\n%s\n",
		fs_bug_product_label(st->product_idx),
		st->title[0] ? st->title : "(untitled)",
		fs_bug_category_label(st->category_idx),
		fs_bug_severity_label(st->severity_idx),
		st->client_version,
		st->desc,
		st->repro[0] ? st->repro : "(none)",
		st->attach_diag ? st->log_excerpt : "(not attached)");
}

void fs_bug_report_handle_text(struct fs_bug_report_state *st, const char *text)
{
	char *dst = NULL;
	size_t cap = 0, len;
	if (!st || !text || st->third_party_notice) return;
	if (st->focus_field == 1) { dst = st->title; cap = sizeof(st->title); }
	else if (st->focus_field == 2) { dst = st->desc; cap = sizeof(st->desc); }
	else if (st->focus_field == 3) { dst = st->repro; cap = sizeof(st->repro); }
	if (!dst || cap == 0) return;
	len = strlen(dst);
	while (*text && len + 1 < cap)
	{
		unsigned char c = (unsigned char)*text++;
		if (c >= 32 && c < 127)
			dst[len++] = (char)c;
	}
	dst[len] = '\0';
}

void fs_bug_report_handle_backspace(struct fs_bug_report_state *st)
{
	char *dst = NULL;
	size_t len;
	if (!st || st->third_party_notice) return;
	if (st->focus_field == 1) dst = st->title;
	else if (st->focus_field == 2) dst = st->desc;
	else if (st->focus_field == 3) dst = st->repro;
	if (!dst) return;
	len = strlen(dst);
	if (len > 0) dst[len - 1] = '\0';
}
