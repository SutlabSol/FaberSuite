#ifndef FS_PLATFORM_H
#define FS_PLATFORM_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct fs_screen_rect
{
	int x;
	int y;
	int w;
	int h;
};

/* Cross-platform filesystem & window helpers so Linux/macOS/Android plug in cleanly. */
int fs_plat_get_local_appdata(char *out, size_t cap);
int fs_plat_ensure_dir_recursive(const char *path);
int fs_plat_file_exists(const char *path);
int fs_plat_dir_exists(const char *path);
int fs_plat_get_primary_work_area(struct fs_screen_rect *out);
int fs_plat_get_window_client_rect_screen(void *native_hwnd, struct fs_screen_rect *out);
int fs_plat_get_drawer_rect_for_game(void *game_hwnd, int *out_x, int *out_y, int *out_w, int *out_h);
int fs_plat_position_overlay_drawer(void *overlay_hwnd, int x, int y, int w, int h, int focus);
void fs_plat_copy_to_clipboard(const char *utf8);
int fs_plat_open_url(const char *url);

#ifdef __cplusplus
}
#endif

#endif /* FS_PLATFORM_H */
