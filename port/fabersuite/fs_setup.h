#ifndef FS_SETUP_H
#define FS_SETUP_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_editions.h"

#ifdef __cplusplus
extern "C" {
#endif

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
};

void fs_setup_refresh_counts(struct fs_setup_state *st, const char *suite_root, const struct fs_config *cfg);

int fs_setup_handle_click(
	struct fs_setup_state *st,
	float mx, float my,
	float x, float y, float w, float h,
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
