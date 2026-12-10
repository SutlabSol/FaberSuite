#ifndef FS_PACK_WORKSHOP_H
#define FS_PACK_WORKSHOP_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_faberlive.h"
#include "fs_overlay_theme.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_WORKSHOP_MAX_CATALOG 128

enum fs_pack_workshop_tab
{
	FS_PACK_TAB_COMMUNITY = 0,
	FS_PACK_TAB_INSTALLED = 1,
	FS_PACK_TAB_SUBMIT = 2
};

enum fs_pack_job_kind
{
	FS_PACK_JOB_NONE = 0,
	FS_PACK_JOB_REFRESH = 1,
	FS_PACK_JOB_INSTALL = 2,
	FS_PACK_JOB_UNSUBSCRIBE = 3,
	FS_PACK_JOB_SUBMIT = 4
};

struct fs_remote_pack_entry
{
	char pack_id[64];
	char title[64];
	char author_name[48];
	char version[32];
	char category[32];
	char description[256];
	char download_url[512];
	char sha256[68];
	uint64_t size_bytes;
	int tag_count;
	int entry_count;
	int subscriber_count;
	int subscribed;
	int installed;
	int update_available;
};

struct fs_pack_workshop_state
{
	char suite_root[600];
	char api_base[256];
	int tab;
	int category_filter; /* 0=All, 1=Props, 2=Weapons, 3=Vehicles, 4=Structures */
	int scroll_offset;
	int selected_idx;

	struct fs_remote_pack_entry catalog[FS_WORKSHOP_MAX_CATALOG];
	int catalog_count;
	int catalog_loaded;

	/* Submit .ofpack form state */
	int sub_focus; /* 0=none, 1=id, 2=title, 3=ver, 4=cat, 5=url, 6=sha256, 7=size, 8=desc */
	char sub_pack_id[64];
	char sub_title[64];
	char sub_version[32];
	char sub_category[32];
	char sub_url[512];
	char sub_sha256[68];
	char sub_size_str[32];
	int sub_tag_count;
	int sub_entry_count;
	char sub_desc[256];

	char active_summary[256];
	char status_msg[256];
	int status_ok;

	void *job_lock;
	void *job_thread;
	volatile long job_cancel;
	int job_active;
	int job_finished;
	int job_ok;
	int job_kind;
	char job_title[96];
	char job_stage[96];
	char job_file[160];
	uint64_t job_bytes_done;
	uint64_t job_bytes_total;
	float job_fraction;
	char job_result_msg[256];
};

void fs_pack_workshop_init(struct fs_pack_workshop_state *st, const char *suite_root, const char *api_base);
void fs_pack_workshop_shutdown(struct fs_pack_workshop_state *st);
int fs_pack_workshop_is_busy(const struct fs_pack_workshop_state *st);
void fs_pack_workshop_cancel(struct fs_pack_workshop_state *st);

void fs_pack_workshop_rescan_local(struct fs_pack_workshop_state *st);
void fs_pack_workshop_refresh_async(struct fs_pack_workshop_state *st, const struct fs_faberlive_state *live);

int fs_pack_workshop_tick(struct fs_pack_workshop_state *st, const struct fs_faberlive_state *live, char *out_toast, size_t toast_sz);

void fs_pack_workshop_render(
	struct fs_art_ctx *art,
	const struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *st,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my);

int fs_pack_workshop_handle_click(
	struct fs_pack_workshop_state *st,
	const struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz);

int fs_pack_workshop_text_active(const struct fs_pack_workshop_state *st);
void fs_pack_workshop_handle_text(struct fs_pack_workshop_state *st, const char *text);
void fs_pack_workshop_handle_backspace(struct fs_pack_workshop_state *st);
void fs_pack_workshop_handle_tab(struct fs_pack_workshop_state *st);
void fs_pack_workshop_handle_paste(struct fs_pack_workshop_state *st, const char *clip);
void fs_pack_workshop_handle_wheel(struct fs_pack_workshop_state *st, int wheel_y);

#ifdef __cplusplus
}
#endif

#endif /* FS_PACK_WORKSHOP_H */
