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

/* Probe whether an Xbox 360 ISO is Halo 3: ODST Disc 2 (Halo 3: Mythic 13-map DLC disc) */
int fs_is_odst_disc2_iso(const char *iso_path);

/* Check whether Halo 3: ODST Disc 2 Mythic DLC maps are installed for FaberH3 */
int fs_h3_odst_dlc_installed(const char *suite_root);

/* Extract Halo 3: ODST Disc 2 (Halo 3: Mythic 13-map DLC + 1,750 G 4D5307E6.spa) into
 * Suite\FaberH3\saves\dlc\odst_mythic\ using Suite\FaberH3\extract-odst-dlc.exe */
int fs_import_h3_odst_dlc_ex(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Extract Halo 2 (OG Xbox), Halo 3 (Xbox 360), Halo 3: ODST (Xbox 360), or
 * Halo: Reach (Xbox 360) disc image into GAME MAPS\<title>_xbox[360]\ */
int fs_import_nextgen_iso_ex(
	int edition_idx,
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz);

/* Zero-copy Steam MCC auto-detection via Registry + libraryfolders.vdf */
int fs_detect_steam_mcc_root(char *out_mcc_root, size_t cap);

/* Zero-copy Steam Workshop (app 976730) auto-detection via cfg override, Registry + libraryfolders.vdf */
int fs_detect_steam_workshop_root(const struct fs_config *cfg, char *out_ws_root, size_t cap);

/* Count Workshop mods in ws_root whose ModInfo.json matches engine_name (e.g. "Halo3" or "Halo3ODST") */
int fs_count_workshop_mods_for_engine(const char *ws_root, const char *engine_name);

/* Resolve MCC maps folder for a next-gen title without copying any files */
int fs_detect_mcc_game_dir(int edition_idx, const struct fs_config *cfg, char *out_dir, size_t cap);

/* Resolve preferred content source ("auto", "mcc", or "xbox") for a next-gen title */
int fs_resolve_nextgen_content(
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg,
	char *out_source,
	size_t src_cap,
	char *out_dir,
	size_t dir_cap,
	int *out_has_xbox,
	int *out_has_mcc);

/* Helper returning GAME MAPS subfolder name for FS_ED_FABERH2..FS_ED_FABERHR */
const char *fs_nextgen_xbox_subdir(int edition_idx);

/* Helper returning MCC relative maps subpath for FS_ED_FABERH2..FS_ED_FABERHR */
const char *fs_nextgen_mcc_relpath(int edition_idx);

/* Helper returning integer game_id for multi-game opence-master-server (2..5) */
int fs_nextgen_master_game_id(int edition_idx);

#ifdef __cplusplus
}
#endif

#endif /* FS_IMPORTERS_H */
