#ifndef FS_DOWNLOADS_H
#define FS_DOWNLOADS_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_editions.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_DL_QUEUE_CAP 16
#define FS_DL_HIST_CAP 16
#define FS_DL_HIST_SAMPLES 48

enum fs_dl_kind
{
	FS_DL_NONE = 0,
	FS_DL_EDITION = 1,
	FS_DL_PACK = 2,
	FS_DL_SPV3_IMPORT = 3,
	FS_DL_SELF_UPDATE = 4,
	FS_DL_THEME = 5,
	FS_DL_FABERCE_UI_THEME = 6
};

struct fs_dl_item
{
	int kind;
	int edition_idx;
	int is_beta;
	char id[64];
	char title[96];
	char source[512]; /* URL or local path */
	char expected_sha256[68];
};

struct fs_dl_history_item
{
	int kind;
	int edition_idx;
	int ok;
	char title[96];
	char result[192];
};

struct fs_downloads_state
{
	char suite_root[600];
	struct fs_config cfg_copy;

	void *lock;
	void *worker_thread;
	void *check_thread;
	volatile long pause_flag;
	volatile long cancel_flag;

	int active;
	int job_finished;
	int job_ok;
	struct fs_dl_item current;
	char stage[96];
	char current_file[160];
	unsigned long long bytes_done;
	unsigned long long bytes_total;
	int files_done;
	int files_total;
	float fraction;
	char job_result[192];

	struct fs_dl_item queue[FS_DL_QUEUE_CAP];
	int queue_count;

	struct fs_dl_history_item completed[FS_DL_HIST_CAP];
	int completed_count;

	/* Rolling 1-second speed telemetry */
	float net_mbps[FS_DL_HIST_SAMPLES];
	float disk_mbps[FS_DL_HIST_SAMPLES];
	float cur_net_mbps;
	float peak_net_mbps;
	float cur_disk_mbps;
	unsigned long long total_bytes_downloaded;
	unsigned long long last_sample_bytes;
	unsigned long long last_sample_disk;
	unsigned long last_sample_ms;

	/* Background installed-only update checker */
	int checking_updates;
	int check_finished;
	int check_has_upd[FS_EDITION_COUNT];
	char check_latest[FS_EDITION_COUNT][64];
	char last_check_summary[160];

	/* Hub self-update state */
	int hub_update_available;
	char hub_latest_ver[32];
	char hub_release_tag[32];
	char hub_zip_url[512];
	char hub_zip_sha256[68];
	int check_hub_upd;
	char check_hub_ver[32];
	char check_hub_tag[32];
	char check_hub_url[512];
	char check_hub_sha[68];
	int hub_restart_pending;
	char hub_helper_exe[600];
	char hub_payload_dir[600];
	char spv3_download_url[512];
	char check_spv3_url[512];
	int last_job_kind;
	int last_job_ok;
	int last_pack_failed;
	int theme_installed_flag;

	int scroll_offset;
};

void fs_downloads_init(
	struct fs_downloads_state *dl,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT]);
void fs_downloads_shutdown(struct fs_downloads_state *dl);

int fs_downloads_queue_edition(struct fs_downloads_state *dl, int edition_idx, int is_beta);
int fs_downloads_queue_pack(struct fs_downloads_state *dl, const char *pack_id, const char *title, const char *url);
int fs_downloads_queue_pack_verified(struct fs_downloads_state *dl, const char *pack_id, const char *title, const char *url, const char *expected_sha256);
int fs_downloads_queue_theme(struct fs_downloads_state *dl, const char *theme_id, const char *title, const char *url, const char *expected_sha256);
int fs_downloads_queue_faberce_theme(struct fs_downloads_state *dl, const char *theme_id, const char *title, const char *url, const char *expected_sha256);
int fs_downloads_queue_spv3_import(struct fs_downloads_state *dl, const char *source_path);
int fs_downloads_queue_self_update(struct fs_downloads_state *dl);
void fs_downloads_check_installed_async(
	struct fs_downloads_state *dl,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	int mantle_beta);

int fs_downloads_tick(
	struct fs_downloads_state *dl,
	const struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	int *out_need_refresh,
	char *out_toast,
	size_t toast_sz);

void fs_downloads_active_summary(
	const struct fs_downloads_state *dl,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	char *out_buf,
	size_t cap,
	int *out_badge_count);
int fs_downloads_has_pending_work(const struct fs_downloads_state *dl);

void fs_downloads_render(
	struct fs_art_ctx *art,
	struct fs_downloads_state *dl,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_config *cfg,
	float x, float y, float w, float h,
	float mx, float my);

int fs_downloads_handle_click(
	struct fs_downloads_state *dl,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_config *cfg,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz);

void fs_downloads_handle_wheel(struct fs_downloads_state *dl, int delta_y);

#ifdef __cplusplus
}
#endif

#endif /* FS_DOWNLOADS_H */
