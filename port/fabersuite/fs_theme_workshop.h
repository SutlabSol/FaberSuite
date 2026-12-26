#ifndef FS_THEME_WORKSHOP_H
#define FS_THEME_WORKSHOP_H

#include "fs_art.h"
#include "fs_faberlive.h"
#include "fs_overlay_theme.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_THEME_WORKSHOP_MAX 64

enum fs_theme_ws_tab
{
	FS_TW_TAB_COMMUNITY = 0,
	FS_TW_TAB_INSTALLED = 1,
	FS_TW_TAB_SUBMIT = 2
};

enum fs_theme_ws_action
{
	FS_TW_ACT_NONE = 0,
	FS_TW_ACT_TOAST = 1,
	FS_TW_ACT_APPLY_THEME = 2,
	FS_TW_ACT_RESCAN_THEMES = 3,
	FS_TW_ACT_QUEUE_INSTALL = 4,
	FS_TW_ACT_APPLY_FABERCE_THEME = 5,
	FS_TW_ACT_QUEUE_FABERCE_INSTALL = 6
};

struct fs_remote_theme_entry
{
	char theme_id[64];
	char title[64];
	char author_name[48];
	char version[32];
	char description[256];
	char download_url[512];
	char sha256[68];
	uint64_t size_bytes;
	char primary_color[16];
	char accent_color[16];
	char theme_kind[24]; /* "overlay" or "faberce_ui" */
	char ui_map_name[96];
	int install_count;
	int installed;
};

struct fs_theme_workshop_state
{
	char suite_root[600];
	char api_base[256];
	int tab;
	int kind_filter; /* 0=ALL, 1=OVERLAY, 2=FABERCE UI */
	int scroll_offset;
	int selected_idx;
	int preview_mode;

	struct fs_remote_theme_entry catalog[FS_THEME_WORKSHOP_MAX];
	int catalog_count;
	int catalog_loaded;

	/* Submit theme form state */
	int sub_is_faberce; /* 0=overlay (<=15MB), 1=faberce_ui (<=128MB) */
	char sub_ui_map[96];
	int sub_focus; /* 0=none, 1=id, 2=title, 3=ver, 4=url, 5=sha256, 6=size, 7=desc */
	char sub_theme_id[64];
	char sub_title[64];
	char sub_version[32];
	char sub_url[512];
	char sub_sha256[68];
	char sub_size_str[32];
	char sub_desc[256];

	char status_msg[256];
	int status_ok;

	void *job_lock;
	void *job_thread;
	int job_active;
	int job_finished;
	int job_ok;
	int job_kind; /* 1=refresh, 2=submit */
	char job_result_msg[256];
};

void fs_theme_workshop_init(struct fs_theme_workshop_state *st, const char *suite_root, const char *api_base, int preview_mode);
void fs_theme_workshop_shutdown(struct fs_theme_workshop_state *st);
void fs_theme_workshop_seed_preview(struct fs_theme_workshop_state *st);
void fs_theme_workshop_refresh_async(struct fs_theme_workshop_state *st, const struct fs_faberlive_state *live);

int fs_theme_workshop_tick(
	struct fs_theme_workshop_state *st,
	const struct fs_overlay_theme_mgr *ov_themes,
	char *out_toast,
	size_t toast_sz);

void fs_theme_workshop_render(
	struct fs_art_ctx *art,
	const struct fs_overlay_theme_mgr *ov_themes,
	struct fs_theme_workshop_state *st,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my);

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
	size_t toast_sz);

int fs_theme_workshop_text_active(const struct fs_theme_workshop_state *st);
void fs_theme_workshop_handle_text(struct fs_theme_workshop_state *st, const char *text);
void fs_theme_workshop_handle_backspace(struct fs_theme_workshop_state *st);
void fs_theme_workshop_handle_tab(struct fs_theme_workshop_state *st);
void fs_theme_workshop_handle_paste(struct fs_theme_workshop_state *st, const char *clip);
void fs_theme_workshop_handle_wheel(struct fs_theme_workshop_state *st, int wheel_y);

#ifdef __cplusplus
}
#endif

#endif /* FS_THEME_WORKSHOP_H */
