#ifndef FS_CUSTOM_GAMES_H
#define FS_CUSTOM_GAMES_H

#include <SDL3/SDL.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_MAX_CUSTOM_GAMES 32
#define FS_CUSTOM_PRESET_COUNT 6

enum fs_custom_art_mode
{
	FS_CUSTOM_ART_PRESET = 0,
	FS_CUSTOM_ART_IMAGE = 1,
	FS_CUSTOM_ART_SOLID = 2
};

struct fs_custom_game
{
	char id[32];
	char name[64];
	char description[192];
	char exe_path[512];
	char working_dir[512];
	char launch_args[256];
	int artwork_mode;        /* FS_CUSTOM_ART_* */
	char artwork_path[512];
	int preset_id;           /* 0..5 */
	char solid_color[16];    /* #RRGGBB */
};

struct fs_custom_games_mgr
{
	char toml_path[600];
	SDL_Renderer *renderer;
	struct fs_custom_game items[FS_MAX_CUSTOM_GAMES];
	int count;
	SDL_Texture *custom_tex[FS_MAX_CUSTOM_GAMES];
};

const char *fs_custom_preset_name(int preset_id);
const char *fs_custom_preset_file(int preset_id);
void fs_custom_parse_solid_rgb(const char *hex, unsigned char *r, unsigned char *g, unsigned char *b);

void fs_custom_games_init(struct fs_custom_games_mgr *mgr, SDL_Renderer *renderer, const char *suite_root);
void fs_custom_games_shutdown(struct fs_custom_games_mgr *mgr);
int fs_custom_games_load(struct fs_custom_games_mgr *mgr);
int fs_custom_games_save(const struct fs_custom_games_mgr *mgr);

int fs_custom_games_add_or_update(struct fs_custom_games_mgr *mgr, int edit_idx, const struct fs_custom_game *entry);
int fs_custom_games_remove(struct fs_custom_games_mgr *mgr, int index);
SDL_Texture *fs_custom_games_get_image_tex(struct fs_custom_games_mgr *mgr, int index);

#ifdef __cplusplus
}
#endif

#endif /* FS_CUSTOM_GAMES_H */
