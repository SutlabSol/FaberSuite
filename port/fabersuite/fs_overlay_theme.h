#ifndef FS_OVERLAY_THEME_H
#define FS_OVERLAY_THEME_H

#include "fs_art.h"
#include <SDL3/SDL.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_OVERLAY_THEME_MAX 64

enum fs_ov_bitmap_slot
{
	FS_OV_BMP_PANEL_BG = 0,
	FS_OV_BMP_PANEL_HEADER = 1,
	FS_OV_BMP_TAB_IDLE = 2,
	FS_OV_BMP_TAB_ACTIVE = 3,
	FS_OV_BMP_BTN_IDLE = 4,
	FS_OV_BMP_BTN_HOVER = 5,
	FS_OV_BMP_BTN_ACTIVE = 6,
	FS_OV_BMP_CARD_BG = 7,
	FS_OV_BMP_INPUT_BG = 8,
	FS_OV_BMP_DIVIDER = 9,
	FS_OV_BMP_COUNT = 10
};

enum fs_ov_block_id
{
	FS_OV_BLK_HEADER_TITLE = 0,
	FS_OV_BLK_HEADER_STATUS = 1,
	FS_OV_BLK_TAB_BAR = 2,
	FS_OV_BLK_PROFILE_CARD = 3,
	FS_OV_BLK_FRIENDS_LIST = 4,
	FS_OV_BLK_CHAT_LOG = 5,
	FS_OV_BLK_PACKS_LIST = 6,
	FS_OV_BLK_CUSTOMIZE_PANEL = 7,
	FS_OV_BLK_THEME_PICKER = 8,
	FS_OV_BLK_FOOTER_BAR = 9,
	FS_OV_BLK_COUNT = 10
};

struct fs_ov_rgba
{
	unsigned char r, g, b, a;
};

struct fs_ov_bitmap_asset
{
	int loaded;
	SDL_Texture *tex;
	int w;
	int h;
	float left;
	float right;
	float top;
	float bottom;
	char rel_path[160];
};

struct fs_ov_block_style
{
	int has_font;
	int font_id;
	int has_font_size;
	int font_size;
	int has_color;
	struct fs_ov_rgba color;
	int has_bg;
	struct fs_ov_rgba bg_color;
	int has_border;
	struct fs_ov_rgba border_color;
	int has_radius;
	float radius;
};

struct fs_ov_strings
{
	char title[64];
	char tab_profile[32];
	char tab_customize[32];
	char tab_friends[32];
	char tab_packs[32];
	char tab_stats[32];
	char tab_chat[32];
	char tab_themes[32];
	char close_btn[32];
	char guide_btn[32];
};

struct fs_overlay_theme_entry
{
	char folder[64];
	char dir_path[600];
	char name[64];
	char short_name[32];
	char author[64];
	char version[32];
	char description[160];

	int schema_version;
	float corner_radius;
	float panel_padding;
	float tab_height;
	unsigned char overlay_alpha;
	unsigned char scanline_alpha;
	int use_9slice_bitmaps;

	struct fs_theme_palette palette;
	struct fs_ov_rgba accent_ok;
	struct fs_ov_rgba accent_warn;
	struct fs_ov_rgba accent_err;

	char font_rel[3][160];
	struct fs_ov_block_style blocks[FS_OV_BLK_COUNT];
	struct fs_ov_strings strings;
};

struct fs_overlay_theme_mgr
{
	SDL_Renderer *renderer;
	char suite_root[600];
	char themes_dir[600];
	struct fs_overlay_theme_entry items[FS_OVERLAY_THEME_MAX];
	int count;
	int active_idx;

	/* Loaded GPU & font resources strictly for the active overlay theme */
	struct fs_ov_bitmap_asset active_bmps[FS_OV_BMP_COUNT];
	unsigned char *active_font_buf[3];
	size_t active_font_sz[3];
	void *active_font_info[3];
	int active_font_ready[3];
};

void fs_overlay_theme_init(struct fs_overlay_theme_mgr *mgr, SDL_Renderer *renderer, const char *suite_root);
void fs_overlay_theme_shutdown(struct fs_overlay_theme_mgr *mgr);
int fs_overlay_theme_rescan(struct fs_overlay_theme_mgr *mgr, const char *preferred_folder);
int fs_overlay_theme_select_by_folder(struct fs_overlay_theme_mgr *mgr, const char *folder_name);
int fs_overlay_theme_select_index(struct fs_overlay_theme_mgr *mgr, int index);
int fs_overlay_theme_cycle_next(struct fs_overlay_theme_mgr *mgr);

const struct fs_overlay_theme_entry *fs_overlay_theme_active(const struct fs_overlay_theme_mgr *mgr);
const struct fs_overlay_theme_entry *fs_overlay_theme_get(const struct fs_overlay_theme_mgr *mgr, int index);

/* Opens Suite/OverlayThemes in Windows Explorer. */
void fs_overlay_theme_open_folder(const struct fs_overlay_theme_mgr *mgr);

/* Draws a 9-slice theme bitmap if loaded & enabled, else falls back cleanly to rounded Halo CE glass. */
void fs_overlay_theme_draw_9slice(
	const struct fs_overlay_theme_mgr *mgr,
	struct fs_art_ctx *art,
	int bmp_slot,
	float x, float y, float w, float h,
	float fallback_rad,
	unsigned char fb_bg_r, unsigned char fb_bg_g, unsigned char fb_bg_b, unsigned char fb_bg_a,
	unsigned char fb_br_r, unsigned char fb_br_g, unsigned char fb_br_b, unsigned char fb_br_a,
	int glow);

#define FS_MAX_FABERCE_THEME_ZIP_BYTES (128ULL * 1024ULL * 1024ULL)

/* Packages a local Overlay Theme folder into a stored .zip archive (<= 15 MB) and returns SHA-256 & byte size. */
int fs_overlay_theme_export_zip(
	const char *theme_dir,
	const char *out_zip_path,
	char *out_sha256,
	size_t sha_cap,
	uint64_t *out_size_bytes,
	char *out_err,
	size_t err_cap);

/* Packages a FaberCE UI Theme folder into a streaming stored .zip (<= 128 MB), auto-bundling its
 * linked non-stock custom ui.map into maps/<name>.map and normalizing theme.toml inside the archive. */
int fs_faberce_theme_export_zip(
	const char *suite_root,
	const char *theme_dir,
	const char *out_zip_path,
	char *out_ui_map_name,
	size_t ui_map_cap,
	char *out_sha256,
	size_t sha_cap,
	uint64_t *out_size_bytes,
	char *out_err,
	size_t err_cap);

int fs_faberce_theme_is_installed(const char *suite_root, const char *theme_id);
int fs_faberce_read_active_theme(const char *suite_root, char *out_id, size_t cap);
int fs_faberce_apply_ui_theme(const char *suite_root, const char *theme_id, char *out_msg, size_t msg_cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_OVERLAY_THEME_H */
