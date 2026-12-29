#ifndef FS_AUDIO_H
#define FS_AUDIO_H

#ifdef __cplusplus
extern "C" {
#endif

enum fs_sfx_id
{
	FS_SFX_HOVER = 0,
	FS_SFX_CLICK = 1,
	FS_SFX_BLADE = 2,
	FS_SFX_BACK = 3,
	FS_SFX_INVITE = 4,
	FS_SFX_LAUNCH = 5,
	FS_SFX_BLOOP = 6,
	FS_SFX_BLADE_LEFT = 7,
	FS_SFX_BLADE_RIGHT = 8,
	FS_SFX_GUIDE_OPEN = 9,
	FS_SFX_GUIDE_CLOSE = 10,
	FS_SFX_COUNT = 11
};

struct fs_sfx_clip
{
	float *samples;
	int frame_count;
};

struct fs_audio_ctx
{
	int initialized;
	int enabled;
	int muted;
	float volume;
	void *stream; /* SDL_AudioStream* */
	void *intro_stream; /* SDL_AudioStream* for boot intro */
	void *music_stream; /* SDL_AudioStream* for stereo 44.1kHz S16 background menu music */
	short *music_intro_pcm;
	int music_intro_frames;
	short *music_loop_pcm;
	int music_loop_frames;
	int music_playing;
	int music_phase; /* 0 = intro, 1 = loop */
	int music_cursor;
	float music_gain;
	char music_loaded_key[64];
	unsigned long last_hover_ms;
	struct fs_sfx_clip clips[FS_SFX_COUNT];
};

int fs_audio_init(struct fs_audio_ctx *audio, int headless);
void fs_audio_shutdown(struct fs_audio_ctx *audio);
void fs_audio_apply_config(struct fs_audio_ctx *audio, int enabled, int muted, int volume_pct);
void fs_audio_play(struct fs_audio_ctx *audio, int sfx_id);
void fs_audio_play_monolith_intro(struct fs_audio_ctx *audio);
void fs_audio_stop_intro(struct fs_audio_ctx *audio);

int fs_audio_music_start_wavs(struct fs_audio_ctx *audio, const char *key, const char *intro_wav_path, const char *loop_wav_path);
void fs_audio_music_tick(struct fs_audio_ctx *audio);
void fs_audio_music_stop(struct fs_audio_ctx *audio);
int fs_audio_music_is_playing(const struct fs_audio_ctx *audio);

#ifdef __cplusplus
}
#endif

#endif /* FS_AUDIO_H */
