#ifndef FS_EDITIONS_H
#define FS_EDITIONS_H

#include <stddef.h>
#include "fs_config.h"
#include "fs_custom_games.h"
#include "fs_importers.h"

#ifdef __cplusplus
extern "C" {
#endif

enum fs_edition_id
{
	FS_ED_XBOX = 0,
	FS_ED_FABERCE = 1,
	FS_ED_OPENFORGE = 2,
	FS_ED_SPV3 = 3,
	FS_ED_STUBBS = 4,
	FS_ED_MANTLECS = 5,
	FS_ED_FABERH2 = 6,
	FS_ED_FABERH3 = 7,
	FS_ED_FABERODST = 8,
	FS_ED_FABERHR = 9,
	FS_ED_FABERTHEATER = 10,
	FS_EDITION_COUNT = 11
};

enum fs_bridge_mode
{
	FS_BRIDGE_NONE = 0,
	FS_BRIDGE_FABERONLINE = 1,
	FS_BRIDGE_EXCLUSIVE = 2
};

enum fs_version_scheme
{
	FS_VER_SEMVER = 0,      /* vX.Y.Z (FaberOnline / Suite EXEs) */
	FS_VER_BUILD_NUM = 1,   /* build-<N> (OpenCE, Content Evolved) */
	FS_VER_SEMVER_LETTER = 2/* vX.Y.Z[a-z] (ChupathingyCE) */
};

struct fs_edition_desc
{
	int id;
	const char *slug;           /* e.g. "faberce", "content_evolved" */
	const char *title;
	const char *subtitle;
	const char *room_slug;      /* Chat room slug for FaberLive */
	const char *install_subdir; /* Relative to SuiteRoot, e.g. "Suite\\FaberCore" or "External\\FaberCE" */
	const char *exe_name;       /* e.g. "FaberCore.exe", "FaberCE.exe", "halo.exe" */
	const char *fallback_exe_name; /* optional legacy executable, e.g. "halo.exe" */
	const char *default_args;   /* e.g. "--mode xbox" */
	const char *github_repo;    /* NULL for first-party exclusive EXEs (updated with FaberOnline) */
	const char *release_asset;  /* Primary ZIP asset filename */
	const char *fallback_asset; /* Secondary ZIP asset filename or suffix pattern */
	int ver_scheme;
	int is_external;            /* 1 = External/ */
	int always_visible;         /* 1 = xbox & faberce */
	int bridge_mode;            /* enum fs_bridge_mode */
};

struct fs_edition_runtime
{
	int installed;
	int exe_present;
	int data_ready;
	int visible;
	int is_linked;
	char installed_version[64];
	char latest_version[64];
	int update_available;
	char status_label[96];
	char resolved_dir[600];
};

const struct fs_edition_desc *fs_editions_get(int index);
int fs_editions_find_by_slug(const char *slug);
int fs_edition_is_visible(int index, const struct fs_config *cfg);
int fs_edition_is_wip(int index);
int fs_edition_clean_beta_available(int ed_idx, const char *suite_root, char *out_exe, size_t out_cap);
int fs_edition_decomp_available(int ed_idx, const char *suite_root, char *out_exe, size_t out_cap);
void fs_edition_set_visible(int index, struct fs_config *cfg, int visible);

void fs_editions_refresh_status(
	const char *suite_root,
	const struct fs_config *cfg,
	struct fs_edition_runtime out_rt[FS_EDITION_COUNT]);

int fs_edition_read_json_version(const char *install_dir, char *out_ver, size_t cap);
int fs_edition_write_json(const char *install_dir, const struct fs_edition_desc *ed, const char *version);

/* Inspects a ZIP for safe relative paths (rejecting '..' / drive prefixes) and matching EXE,
 * extracts atomically via .partial, preserves config.toml & saves/, and writes edition.json. */
int fs_zip_validate_and_install_edition(
	int edition_idx,
	const char *zip_path,
	const char *suite_root,
	const char *version_opt,
	char *err_buf,
	size_t err_sz);
int fs_zip_validate_and_install_edition_ex(
	int edition_idx,
	const char *zip_path,
	const char *suite_root,
	const char *version_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz);

/* General zip-slip-safe extractor supporting optional required basename,
 * optional NULL-terminated extension allowlist (e.g. {".toml", ".png", NULL}),
 * and total uncompressed size cap. Extracts atomically via .partial first. */
int fs_zip_extract_checked(
	const char *zip_path,
	const char *dest_dir,
	const char *required_entry_opt,
	const char *const *allowed_exts_opt,
	unsigned long long max_total_bytes,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz);

int fs_edition_uninstall_external(int edition_idx, const char *suite_root);
int fs_edition_link_existing(int edition_idx, const char *exe_path, struct fs_config *cfg);
int fs_edition_unlink(int edition_idx, struct fs_config *cfg);
void fs_derive_xuid_from_player_id(const char *player_id, char out_hex[17]);
int fs_blam_live_is_valid_session_id(const char *s);
int fs_blam_live_is_safe_url(const char *url);

struct fs_game_session
{
	int active;
	int edition_idx;
	int is_external;
	int is_custom;
	void *process_handle;
	void *thread_handle;
	void *job_handle;
	unsigned long pid;
	void *game_hwnd;
	unsigned long overlay_host_pid;
	char custom_id[32];
	char custom_title[64];
	char pend_ret_target[64];
	char pend_ret_args[256];
	char handoff_path[600];
	char active_args[256];
};

int fs_session_start(
	struct fs_game_session *sess,
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg,
	unsigned long overlay_host_pid,
	char *err_buf,
	size_t err_sz);

int fs_session_start_with_join(
	struct fs_game_session *sess,
	int edition_idx,
	const char *args_opt,
	const char *join_addr,
	const char *join_invite,
	const char *suite_root,
	const struct fs_config *cfg,
	unsigned long overlay_host_pid,
	char *err_buf,
	size_t err_sz);

int fs_session_start_custom(
	struct fs_game_session *sess,
	const struct fs_custom_game *cg,
	unsigned long overlay_host_pid,
	char *err_buf,
	size_t err_sz);

int fs_session_matches_pid(const struct fs_game_session *sess, unsigned long pid);

int fs_session_attach_pid(
	struct fs_game_session *sess,
	unsigned long target_pid,
	int edition_idx,
	const char *custom_title_opt,
	unsigned long overlay_host_pid);

/* Non-blocking poll: returns 1 while still running (or switched to handoff target), 0 once exited. */
int fs_session_poll(
	struct fs_game_session *sess,
	const char *suite_root,
	const struct fs_config *cfg,
	int *out_switched_ed,
	int *out_exited,
	char *err_buf,
	size_t err_sz);

void *fs_session_get_game_hwnd(struct fs_game_session *sess);
int fs_session_request_close(struct fs_game_session *sess);

/* Launches target process under isolated env vars, updating heartbeat periodically while child runs,
 * and seamlessly executing FaberLive_data/handoff.txt round-trips (exit code 42 -> OpenForge --studio -> FaberCE --forge-menu). */
int fs_launch_and_supervise(
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg,
	void (*idle_tick_fn)(const char *active_game, const char *detail, int is_external, void *user),
	void *idle_user,
	char *err_buf,
	size_t err_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_EDITIONS_H */
