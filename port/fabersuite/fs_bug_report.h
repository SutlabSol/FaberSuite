#ifndef FS_BUG_REPORT_H
#define FS_BUG_REPORT_H

#include "fs_editions.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum fs_bug_product_id
{
	FS_BUG_PROD_FABERONLINE = 0,
	FS_BUG_PROD_HALOSTATS = 1,
	FS_BUG_PROD_FABERCE = 2,
	FS_BUG_PROD_OPENFORGE = 3,
	FS_BUG_PROD_XBOX = 4,
	FS_BUG_PROD_SPV3 = 5,
	FS_BUG_PROD_STUBBS = 6,
	FS_BUG_PROD_FABERH2 = 7,
	FS_BUG_PROD_FABERH3 = 8,
	FS_BUG_PROD_FABERODST = 9,
	FS_BUG_PROD_FABERHR = 10,
	FS_BUG_PROD_COUNT = 11
};

enum fs_bug_category_id
{
	FS_BUG_CAT_CRASH = 0,
	FS_BUG_CAT_NETWORKING = 1,
	FS_BUG_CAT_GRAPHICS = 2,
	FS_BUG_CAT_AUDIO = 3,
	FS_BUG_CAT_INPUT = 4,
	FS_BUG_CAT_UI = 5,
	FS_BUG_CAT_PROGRESSION = 6,
	FS_BUG_CAT_UPDATER = 7,
	FS_BUG_CAT_OTHER = 8,
	FS_BUG_CAT_COUNT = 9
};

enum fs_bug_severity_id
{
	FS_BUG_SEV_LOW = 0,
	FS_BUG_SEV_NORMAL = 1,
	FS_BUG_SEV_HIGH = 2,
	FS_BUG_SEV_BLOCKER = 3,
	FS_BUG_SEV_COUNT = 4
};

struct fs_bug_report_state
{
	int product_idx;
	int category_idx;
	int severity_idx;
	int attach_diag;
	int show_diag_preview;
	int focus_field; /* 0=none, 1=title, 2=desc, 3=repro */

	int third_party_notice;
	char third_party_name[48];
	char third_party_url[160];

	char title[128];
	char desc[1024];
	char repro[512];
	char client_version[64];
	char platform_json[384];
	char diag_summary[512];
	char log_excerpt[4096];

	volatile long submitting;
	int submit_done;
	int submit_ok;
	char result_msg[200];
};

void fs_bug_report_init(struct fs_bug_report_state *st);
void fs_bug_report_open(
	struct fs_bug_report_state *st,
	int active_ed_idx,
	int is_custom,
	const char *custom_name,
	const char *suite_root,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const char *renderer_name,
	const char *hub_theme);
void fs_bug_report_redact_text(const char *src, char *out, size_t cap);
void fs_bug_report_collect_diagnostics(
	struct fs_bug_report_state *st,
	const char *suite_root,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const char *renderer_name,
	const char *hub_theme);
void fs_bug_report_format_clipboard(const struct fs_bug_report_state *st, char *out, size_t cap);
void fs_bug_report_handle_text(struct fs_bug_report_state *st, const char *text);
void fs_bug_report_handle_backspace(struct fs_bug_report_state *st);

const char *fs_bug_product_slug(int idx);
const char *fs_bug_product_label(int idx);
const char *fs_bug_category_slug(int idx);
const char *fs_bug_category_label(int idx);
const char *fs_bug_severity_slug(int idx);
const char *fs_bug_severity_label(int idx);

#ifdef __cplusplus
}
#endif

#endif /* FS_BUG_REPORT_H */
