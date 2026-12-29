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
	int playback_started;
	int video_eof;
	int mf_started;
	int com_owned;

	float elapsed_s;
	float duration_s;
	float fade_out_t;
	float preview_time_s;
	float video_pts_s;
	unsigned long start_tick_ms;
	unsigned long last_tick_ms;

	char status_text[128];

	SDL_Renderer *renderer;
	SDL_Texture *video_tex;
	int vid_w;
	int vid_h;
	int vid_stride;
	void *video_reader; /* IMFSourceReader* */

	void *audio_stream; /* SDL_AudioStream* */
	int audio_total_bytes;
	int audio_bytes_per_sec;
	float audio_volume;
	int audio_enabled;
};

int fs_intro_init_ex(
	struct fs_intro_state *st,
	SDL_Renderer *ren,
	const char *suite_root,
	int audio_enabled,
	float audio_volume,
	float preview_time_s);
int fs_intro_init(struct fs_intro_state *st, SDL_Renderer *ren, const char *suite_root);
void fs_intro_shutdown(struct fs_intro_state *st);
void fs_intro_set_progress(struct fs_intro_state *st, int stage, const char *msg, int done);
void fs_intro_set_audio(struct fs_intro_state *st, int enabled, int muted, float volume);
void fs_intro_request_skip(struct fs_intro_state *st);
int fs_intro_tick(struct fs_intro_state *st, unsigned long now_ms);
void fs_intro_render(struct fs_intro_state *st, struct fs_art_ctx *art, float win_w, float win_h);

#ifdef __cplusplus
}
#endif

#endif /* FS_INTRO_H */
