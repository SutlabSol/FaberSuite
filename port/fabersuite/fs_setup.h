#ifndef FS_SETUP_H
#define FS_SETUP_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_editions.h"

struct fs_voice_ctx;
struct fs_audio_ctx;
struct fs_faberlive_state;

#ifdef __cplusplus
extern "C" {
#endif

enum fs_setup_job_kind
{
	FS_JOB_NONE = 0,
	FS_JOB_XBOX_FOLDER = 1,
	FS_JOB_XBOX_ISO = 2,
	FS_JOB_SPV3 = 3,
	FS_JOB_STUBBS = 4,
	FS_JOB_STUBBS_ISO = 8,
	FS_JOB_EXT_ZIP = 5,
	FS_JOB_EXT_DOWNLOAD = 6,
	FS_JOB_EXT_CHECK = 7,
	FS_JOB_MANTLECS_INSTALL = 9,
	FS_JOB_MANTLECS_CHECK = 10,
	FS_JOB_H2_ISO = 11,
	FS_JOB_H3_ISO = 12,
	FS_JOB_ODST_ISO = 13,
	FS_JOB_HR_ISO = 14,
	FS_JOB_H3_ODST_DLC = 15
};

struct fs_setup_state
{
	char status_msg[256];
	int status_ok;
	int map_counts_valid;
	int xbox_maps_count;
	int custom_maps_count;
	int mcc_maps_count;
	int stubbs_maps_count;
	int yelo_maps_count;
	int spv3_maps_count;
	int h2_xbox_ready;
	int h2_mcc_ready;
	int h3_xbox_ready;
	int h3_mcc_ready;
	int odst_xbox_ready;
	int odst_mcc_ready;
	int hr_xbox_ready;
	int hr_mcc_ready;
	char mcc_root_path[512];
	char workshop_root_path[512];
	int workshop_h3_mods;
	int workshop_odst_mods;

	void *job_lock;
	void *job_thread;
	volatile long job_cancel;
	int job_active;
	int job_finished;
	int job_ok;
	int job_kind;
	int job_edition_idx;
	char job_title[96];
	char job_stage[96];
	char job_file[160];
	int job_files_done;
	int job_files_total;
	unsigned long long job_bytes_done;
	unsigned long long job_bytes_total;
	float job_fraction;
	unsigned long job_started_ms;
	char job_result_msg[256];

	int preview_progress;
	int view_mode;    /* 0=HEALTH DIAGNOSTICS, 1=ADVANCED IMPORTERS, 2=VOICE & MIC */
	int health_focus; /* 0..5 focused card for gamepad/keyboard UX */
	struct fs_voice_ctx *voice_ref;
	struct fs_audio_ctx *audio_ref;
	struct fs_faberlive_state *live_ref;
};

void fs_setup_init(struct fs_setup_state *st);
void fs_setup_shutdown(struct fs_setup_state *st);
int fs_setup_is_busy(const struct fs_setup_state *st);
void fs_setup_cancel_job(struct fs_setup_state *st);

int fs_setup_tick(
	struct fs_setup_state *st,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	char *out_toast,
	size_t toast_sz);

void fs_setup_refresh_counts(struct fs_setup_state *st, const char *suite_root, const struct fs_config *cfg);
int fs_setup_verify_and_repair(
	struct fs_setup_state *st,
	const char *suite_root,
	const struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	char *out_summary,
	size_t cap);
int fs_setup_start_mantlecs_job(
	struct fs_setup_state *st,
	int download_and_install,
	int is_beta,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime *rt_item);
int fs_setup_start_ext_job(
	struct fs_setup_state *st,
	int edition_idx,
	int download_and_install,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime *rt_item);
int fs_setup_start_ext_zip_job(
	struct fs_setup_state *st,
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg);
int fs_setup_start_import_job(
	struct fs_setup_state *st,
	int job_kind,
	const char *suite_root,
	const struct fs_config *cfg);

int fs_setup_handle_click(
	struct fs_setup_state *st,
	float mx, float my,
	float x, float y, float w, float h,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT]);

int fs_setup_activate_health_card(
	struct fs_setup_state *st,
	int card_idx,
	int secondary_btn,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT]);

void fs_setup_render(
	struct fs_art_ctx *art,
	struct fs_setup_state *st,
	float x, float y, float w, float h,
	float mx, float my,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT]);

#ifdef __cplusplus
}
#endif

#endif /* FS_SETUP_H */
