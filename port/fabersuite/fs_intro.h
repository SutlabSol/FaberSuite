#ifndef FS_INTRO_H
#define FS_INTRO_H

#include <SDL3/SDL.h>
#include "fs_art.h"

#ifdef __cplusplus
extern "C" {
#endif

struct fs_intro_state
{
	int active;
	int exiting;
	int skip_requested;
	int bg_load_done;
	int bg_load_stage;
	int preview_mode;

	float elapsed_s;
	float fade_out_t;
	float preview_time_s;
	unsigned long last_tick_ms;

	char status_text[128];

	SDL_Renderer *renderer;
	SDL_Texture *bg_tex;
	SDL_Texture *sphere_tex;
	SDL_Texture *morph_atlas_tex;
	SDL_Texture *emblem_tex;
	SDL_Texture *wordmark_tex;
	SDL_Texture *glow_tex;
	SDL_Texture *shadow_tex;
	int bg_w, bg_h;
	int emblem_w, emblem_h;
	int wm_w, wm_h;
	int atlas_w, atlas_h;
};

int fs_intro_init(struct fs_intro_state *st, SDL_Renderer *ren, const char *suite_root);
void fs_intro_shutdown(struct fs_intro_state *st);
void fs_intro_set_progress(struct fs_intro_state *st, int stage, const char *msg, int done);
void fs_intro_request_skip(struct fs_intro_state *st);
int fs_intro_tick(struct fs_intro_state *st, unsigned long now_ms);
void fs_intro_render(struct fs_intro_state *st, struct fs_art_ctx *art, float win_w, float win_h);

#ifdef __cplusplus
}
#endif

#endif /* FS_INTRO_H */
