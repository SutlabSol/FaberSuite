#ifndef FS_PALETTE_H
#define FS_PALETTE_H

#include "fs_art.h"
#include "fs_editions.h"
#include "fs_faberlive.h"
#include "fs_loadouts.h"
#include "fs_social_v4.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_PALETTE_MAX_ITEMS 48
#define FS_PALETTE_VIS_ITEMS 6

enum fs_palette_kind
{
	FS_PAL_EDITION = 0,
	FS_PAL_MAP     = 1,
	FS_PAL_LOBBY   = 2,
	FS_PAL_LOADOUT = 3,
	FS_PAL_FRIEND  = 4,
	FS_PAL_CMD     = 5
};

enum fs_palette_cmd_id
{
	FS_PAL_CMD_DOWNLOADS = 0,
	FS_PAL_CMD_HEALTH    = 1,
	FS_PAL_CMD_THEME     = 2,
	FS_PAL_CMD_HOST      = 3,
	FS_PAL_CMD_FIRETEAM  = 4,
	FS_PAL_CMD_CREDITS   = 5,
	FS_PAL_CMD_LICENSES  = 6,
	FS_PAL_CMD_GITHUB    = 7,
	FS_PAL_CMD_BUG_REPORT = 8
};

struct fs_palette_item
{
	int kind;
	int idx;
	char badge[16];
	char title[128];
	char tag[28];
	unsigned char r, g, b;
};

struct fs_palette_state
{
	int open;
	char query[96];
	int selected_idx;
	struct fs_palette_item items[FS_PALETTE_MAX_ITEMS];
	int count;
};

struct fs_map_vault_state;

void fs_palette_open(struct fs_palette_state *pal);
void fs_palette_close(struct fs_palette_state *pal);

void fs_palette_rebuild(
	struct fs_palette_state *pal,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_social_v4_state *v4,
	const struct fs_loadout_mgr *loadouts,
	const struct fs_faberlive_state *live,
	const struct fs_map_vault_state *vault_opt);

void fs_palette_handle_text(struct fs_palette_state *pal, const char *text);
void fs_palette_handle_backspace(struct fs_palette_state *pal);
void fs_palette_move_sel(struct fs_palette_state *pal, int delta);

void fs_palette_render(
	struct fs_art_ctx *art,
	const struct fs_palette_state *pal,
	float win_w,
	float win_h,
	float s,
	float mx,
	float my);

/* Returns 1 if an item should be executed into out_item, -1 if closed, 0 if handled internally/ignored */
int fs_palette_handle_click(
	struct fs_palette_state *pal,
	float mx, float my,
	float win_w, float win_h, float s,
	struct fs_palette_item *out_item);

#ifdef __cplusplus
}
#endif

#endif /* FS_PALETTE_H */
