#ifndef FS_GAME_ASSET_CACHE_H
#define FS_GAME_ASSET_CACHE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct fs_app;

/*
 * BYOD Local Game-Asset Cache (strictly read-only on user installs).
 * Extracts real rank icons, achievement PNGs (including Xbox 360 .xex / .spa
 * XDBF embedded PNGs), and armor preview thumbnails into:
 *   %LOCALAPPDATA%\FaberOnline\cache\game_assets\<game_slug>\{ranks,achievements,emblems,armor}\
 * NEVER modifies retail game files and NEVER redistributes extracted media.
 */

int fs_game_assets_get_root(char *out, size_t cap);

/* Scans installed suite directories & MCC roots once (stamped per game).
 * Pass force_rescan=1 right after installing/linking a game. */
int fs_game_assets_scan_installed(struct fs_app *app, int force_rescan);

/* Extracts validated embedded PNGs (<=256 KiB each, valid PNG+IHDR+IEND) from
 * an Xbox 360 .xex/.spa/XDBF buffer or file into out_dir as ach_0.png, ach_1.png, ...
 * Returns number of PNGs extracted. */
int fs_game_assets_extract_xdbf_pngs_mem(
	const unsigned char *data,
	size_t data_len,
	const char *out_dir,
	int max_pngs);

int fs_game_assets_extract_xdbf_pngs_file(
	const char *src_path,
	const char *out_dir,
	int max_pngs);

/* O(1) cache resolvers — return 1 and write absolute file path if a real
 * locally extracted asset exists, else 0 (caller uses clean minimal fallback). */
int fs_game_assets_resolve_rank_icon(
	const char *game_slug,
	const char *rank_slug,
	int tier_idx,
	char *out_path,
	size_t cap);

int fs_game_assets_resolve_ach_icon(
	const char *game_slug,
	const char *ach_key,
	int idx,
	int unlocked,
	char *out_path,
	size_t cap);

int fs_game_assets_resolve_armor_preview(
	const char *game_slug,
	int armor_preset,
	char *out_path,
	size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_GAME_ASSET_CACHE_H */
