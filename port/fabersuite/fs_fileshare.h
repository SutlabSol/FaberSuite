#ifndef FS_FILESHARE_H
#define FS_FILESHARE_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_faberlive.h"
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_FILESHARE_LOCAL_MAX 24
#define FS_FILESHARE_REMOTE_MAX 24

struct fs_local_capture
{
	char path[600];
	char filename[96];
	SDL_Texture *tex;
	int loaded;
	int uploaded;
	unsigned long long mtime;
};

struct fs_remote_fileshare_item
{
	char item_id[64];
	char gamertag[40];
	char title[72];
	char edition[24];
	int likes;
	SDL_Texture *tex;
};

struct fs_fileshare_state
{
	char suite_root[600];
	char api_base_url[256];
	char last_maps_dir[600];
	struct fs_local_capture locals[FS_FILESHARE_LOCAL_MAX];
	int local_count;
	int selected_local;

	struct fs_remote_fileshare_item remotes[FS_FILESHARE_REMOTE_MAX];
	int remote_count;
	int selected_remote;

	char upload_title[64];
	char status_msg[160];
	char pending_toast[192];
	volatile long busy;
	void *lock;
	void *upload_thread;
	volatile long stop_flag;
};

void fs_fileshare_init(struct fs_fileshare_state *fs, const char *suite_root, const char *api_base_url);
void fs_fileshare_shutdown(struct fs_fileshare_state *fs);
void fs_fileshare_scan_local(struct fs_fileshare_state *fs, const struct fs_config *cfg);
void fs_fileshare_tick(struct fs_fileshare_state *fs, char *out_toast, size_t toast_sz);
SDL_Texture *fs_fileshare_get_local_tex(struct fs_fileshare_state *fs, struct fs_art_ctx *art, int idx);

void fs_fileshare_render_strip(
	struct fs_art_ctx *art,
	struct fs_fileshare_state *fs,
	float x, float y, float w, float h,
	float mx, float my);

void fs_fileshare_render_gallery(
	struct fs_art_ctx *art,
	struct fs_fileshare_state *fs,
	float x, float y, float w, float h,
	float mx, float my);

int fs_fileshare_click_gallery(
	struct fs_fileshare_state *fs,
	const struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_FILESHARE_H */
