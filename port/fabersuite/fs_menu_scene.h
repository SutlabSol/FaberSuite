#ifndef FS_MENU_SCENE_H
#define FS_MENU_SCENE_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

struct fs_audio_ctx;

/* Updates candidate map roots searched for Halo 1 ui.map (+ bitmaps.map / sounds.map). */
void fs_menu_scene_set_roots(const char *maps_dir, const char *suite_root, const char *mcc_root);

/* Returns 1 if live main menu music & 3D background are available for theme_slug (BYOD check). */
int fs_menu_scene_is_available(const char *theme_slug);

/* Enables or disables live menu ambience (music + 3D background). Off by default. */
void fs_menu_scene_set_active(const char *theme_slug, int enabled, struct fs_audio_ctx *audio);

/* Call once per frame from main loop to start music as soon as background extraction completes. */
void fs_menu_scene_tick(struct fs_audio_ctx *audio);

/* Renders the live 3D main menu background to ren before RmlUi.
 * Returns 1 if rendered (caller should pass clear_bg=0 to RmlUi), else 0. */
int fs_menu_scene_render(SDL_Renderer *ren, int win_w, int win_h, unsigned long now_ms);

/* 0=idle, 1=loading, 2=ready, 3=unavailable */
int fs_menu_scene_get_state(void);

/* Blocks briefly (up to timeout_ms) for background extraction worker (used by --dump-frame). */
void fs_menu_scene_wait_idle(unsigned long timeout_ms);

void fs_menu_scene_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* FS_MENU_SCENE_H */
