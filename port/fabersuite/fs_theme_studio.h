#ifndef FS_THEME_STUDIO_H
#define FS_THEME_STUDIO_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_overlay_theme.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum fs_theme_studio_action
{
	FS_TS_ACT_NONE = 0,
	FS_TS_ACT_SAVED_APPLIED = 1,
	FS_TS_ACT_EXPORTED_ZIP = 2,
	FS_TS_ACT_TOAST = 3
};

struct fs_theme_studio_state
{
	int initialized;
	struct fs_overlay_theme_entry draft;
	int selected_color_slot; /* 0=bg, 1=chrome, 2=panel, 3=primary, 4=secondary, 5=text */
	char export_folder[64];
	char last_zip_path[640];
	char last_sha256[68];
	uint64_t last_zip_size;
	char status_msg[192];
	int status_ok;
};

void fs_theme_studio_init(struct fs_theme_studio_state *st, const struct fs_overlay_theme_mgr *ov_themes);
void fs_theme_studio_sync_from_active(struct fs_theme_studio_state *st, const struct fs_overlay_theme_mgr *ov_themes);

void fs_theme_studio_render(
	struct fs_art_ctx *art,
	const struct fs_theme_studio_state *st,
	float x, float y, float w, float h,
	float mx, float my);

int fs_theme_studio_handle_click(
	struct fs_theme_studio_state *st,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_config *cfg,
	const char *toml_path,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_THEME_STUDIO_H */
