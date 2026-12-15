#ifndef FS_IMPORTERS_H
#define FS_IMPORTERS_H

#include <stddef.h>
#include "fs_config.h"

#ifdef __cplusplus
extern "C" {
#endif

struct fs_import_progress
{
	char stage[64];
	char current_file[160];
	int files_done;
	int files_total;
	unsigned long long bytes_done;
	unsigned long long bytes_total;
	float fraction; /* 0.0..1.0, or < 0 for indeterminate */
};

typedef void (*fs_import_progress_fn)(const struct fs_import_progress *prog, void *user);

int fs_pick_file_dialog(const char *filter, const char *title, char *out_path, size_t cap);
int fs_pick_folder_dialog(const char *title, char *out_path, size_t cap);

/* Zero-copy NTFS migration of legacy maps/, custom_maps/, mcc_maps/, stubbs_maps/, yelo_maps/, spv34_maps/, spv3_maps/ (and legacy MAPS/) -> GAME MAPS/ */
int fs_migrate_legacy_maps_to_root(
	const char *suite_root,
	const struct fs_config *cfg,
	int *out_moved,
	int *out_skipped,
	char *msg_buf,
	size_t msg_sz);

/* Extract Halo: CE Xbox .iso into <GAME MAPS> using port/linux/src/xiso.c */
int fs_import_xbox_iso(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz);
int fs_import_xbox_iso_ex(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Import an already-extracted Halo: CE Xbox maps folder (containing ui.map or maps/ui.map) into <GAME MAPS>/maps */
int fs_import_xbox_maps_folder(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz);
int fs_import_xbox_maps_folder_ex(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Import SPV3.4 (.zip or extracted SPV3.4 folder) into <GAME MAPS>/spv34_maps using spv3_extractor.c */
int fs_import_spv3(
	const char *source_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz);
int fs_import_spv3_ex(
	const char *source_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Delta-sync only new or updated SPV3.4 files from a full or partial folder into <GAME MAPS>/spv34_maps */
int fs_sync_spv34_delta_folder_ex(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Extract Stubbs the Zombie PC .iso (spanned Data1.cab + Data11.cab or loose .map) into <GAME MAPS>/stubbs_maps */
int fs_import_stubbs_iso(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz);
int fs_import_stubbs_iso_ex(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Import Stubbs PC maps/ folder into <GAME MAPS>/stubbs_maps */
int fs_import_stubbs_folder(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz);
int fs_import_stubbs_folder_ex(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_IMPORTERS_H */
