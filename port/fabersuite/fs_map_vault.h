#ifndef FS_MAP_VAULT_H
#define FS_MAP_VAULT_H

#include "fs_art.h"
#include "fs_config.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_MAP_VAULT_MAX 256

enum fs_map_vault_action
{
	FS_MV_ACT_NONE = 0,
	FS_MV_ACT_LAUNCH_MAP = 1,
	FS_MV_ACT_OPEN_FORGE = 2,
	FS_MV_ACT_TOAST = 3
};

struct fs_map_entry
{
	char file_name[96];
	char scenario_name[48];
	char build_str[40];
	char folder_tag[24];
	char full_path[640];
	unsigned int version;
	int scenario_type; /* 0=Campaign, 1=Multiplayer */
	int is_custom_edition;
	int favorite;
	uint64_t file_size_bytes;
};

struct fs_map_vault_state
{
	char suite_root[600];
	char maps_root[600];
	struct fs_map_entry items[FS_MAP_VAULT_MAX];
	int count;
	int filter_mode; /* 0=ALL, 1=MULTIPLAYER, 2=CAMPAIGN, 3=CUSTOM EDITION, 4=FAVORITES */
	int page;
	int selected_idx;
	int scanned;
};

void fs_map_vault_init(struct fs_map_vault_state *mv, const char *suite_root);
void fs_map_vault_scan(struct fs_map_vault_state *mv, const char *suite_root, const struct fs_config *cfg);
int fs_map_vault_scan_dir(struct fs_map_vault_state *mv, const char *dir_path, const char *folder_tag);
int fs_map_vault_parse_header(const char *full_path, const char *file_name, const char *folder_tag, struct fs_map_entry *out);
void fs_map_vault_seed_preview(struct fs_map_vault_state *mv);
void fs_map_vault_save_favorites(const struct fs_map_vault_state *mv);

void fs_map_vault_render(
	struct fs_art_ctx *art,
	const struct fs_map_vault_state *mv,
	float x, float y, float w, float h,
	float mx, float my);

int fs_map_vault_handle_click(
	struct fs_map_vault_state *mv,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_map_name,
	size_t map_name_sz,
	char *out_toast,
	size_t toast_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_MAP_VAULT_H */
