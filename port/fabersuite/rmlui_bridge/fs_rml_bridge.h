#ifndef FS_RML_BRIDGE_H
#define FS_RML_BRIDGE_H

#include "fs_backend_api.h"
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

int fs_rml_init(SDL_Window *win, SDL_Renderer *ren, const char *ui_root);
void fs_rml_shutdown(void);
int fs_rml_is_ready(void);

void fs_rml_set_mode(int mode);
void fs_rml_set_theme(const char *theme_slug);
void fs_rml_sync_state(const struct fs_ui_snapshot *snap);
int fs_rml_process_sdl_event(const SDL_Event *ev);
void fs_rml_update_and_render(int win_w, int win_h, float dpi_scale);
int fs_rml_poll_command(struct fs_ui_command *out_cmd);

void fs_rml_set_dump_override(const char *view_name, const char *theme_slug);
void fs_rml_set_clear_bg(int clear_bg);

#ifdef __cplusplus
}
#endif

#endif /* FS_RML_BRIDGE_H */
