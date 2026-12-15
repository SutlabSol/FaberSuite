#ifndef FS_UPDATER_H
#define FS_UPDATER_H

#include <stddef.h>
#include "fs_editions.h"

#ifdef __cplusplus
extern "C" {
#endif

struct fs_parsed_version
{
	int scheme;   /* FS_VER_* */
	int major;
	int minor;
	int patch;
	int letter;   /* 0 or 1..26 ('a'..'z') */
	int build;    /* for build-<N> */
	int valid;
};

int fs_version_parse(const char *tag, int scheme_hint, struct fs_parsed_version *out);
/* Returns >0 if candidate a is newer than b, <0 if older, 0 if equal */
int fs_version_compare(const char *ver_a, const char *ver_b, int scheme_hint);

struct fs_github_release
{
	int ok;
	char tag_name[64];
	char asset_name[128];
	char download_url[512];
	char error[128];
};

int fs_updater_query_github_release(
	const char *repo,
	const char *preferred_asset,
	const char *fallback_asset,
	struct fs_github_release *out);

int fs_updater_download_to_file(
	const char *url,
	const char *dest_path,
	char *err_buf,
	size_t err_sz);
int fs_updater_download_to_file_resumable(
	const char *url,
	const char *dest_path,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *pause_flag,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz);
int fs_updater_download_to_file_ex(
	const char *url,
	const char *dest_path,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz);

int fs_updater_check_and_install_edition(
	int edition_idx,
	const char *suite_root,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	char *msg_buf,
	size_t msg_sz);
int fs_updater_check_and_install_edition_ex(
	int edition_idx,
	const char *suite_root,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);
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
	size_t msg_sz);

int fs_updater_check_and_install_mantlecs_ex(
	const char *suite_root,
	int is_beta,
	int download_and_install,
	struct fs_edition_runtime *rt_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);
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
	size_t msg_sz);

/* Goal 2: Hub self-update manifest metadata & SHA-256 verification */
struct fs_hub_update_info
{
	int has_update;
	char latest_version[32];
	char release_tag[32];
	char release_notes[512];
	char zip_url[512];
	char zip_sha256[68];
	char lite_dll_version[32];
	char lite_dll_url[512];
	char lite_dll_sha256[68];
	char spv3_download_url[512];
};

int fs_updater_verify_file_sha256(const char *path, const char *expected_hex, char *actual_hex_out, size_t actual_cap);
int fs_updater_url_is_trusted(const char *url);

int fs_updater_check_hub_manifest(
	const char *api_base_url,
	const char *channel,
	const char *current_version,
	struct fs_hub_update_info *out_info,
	char *err_buf,
	size_t err_sz);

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
	size_t msg_sz);

int fs_updater_apply_staged_update(
	unsigned long wait_pid,
	const char *payload_dir,
	const char *suite_root,
	int relaunch,
	char *err_buf,
	size_t err_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_UPDATER_H */
