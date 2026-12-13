#ifndef FS_LOADOUTS_H
#define FS_LOADOUTS_H

#include "fs_art.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_MAX_LOADOUTS 16
#define FS_LOADOUT_MAX_PACKS 16

enum fs_loadout_kind
{
	FS_LOADOUT_VANILLA = 0,
	FS_LOADOUT_ALL = 1,
	FS_LOADOUT_CUSTOM = 2
};

struct fs_mod_loadout
{
	char name[40];
	int kind; /* enum fs_loadout_kind */
	char pack_ids[FS_LOADOUT_MAX_PACKS][48];
	int pack_count;
};

struct fs_loadout_mgr
{
	char suite_root[600];
	char file_path[640];
	struct fs_mod_loadout items[FS_MAX_LOADOUTS];
	int count;
	int active_idx;
};

void fs_loadouts_init(struct fs_loadout_mgr *mgr, const char *suite_root);
void fs_loadouts_save(const struct fs_loadout_mgr *mgr);
int fs_loadouts_apply(struct fs_loadout_mgr *mgr, int idx, char *out_toast, size_t toast_sz);
int fs_loadouts_snapshot_current(struct fs_loadout_mgr *mgr, const char *name_opt, char *out_toast, size_t toast_sz);
int fs_loadouts_delete_custom(struct fs_loadout_mgr *mgr, int idx);

void fs_loadouts_render_panel(
	struct fs_art_ctx *art,
	const struct fs_loadout_mgr *mgr,
	float x, float y, float w, float h,
	float mx, float my);

int fs_loadouts_handle_click(
	struct fs_loadout_mgr *mgr,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_LOADOUTS_H */
