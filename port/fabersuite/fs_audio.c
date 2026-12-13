#include "fs_audio.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FS_AUDIO_RATE 44100
#define FS_TWO_PI 6.28318530718f

static int synth_tone_cue(struct fs_sfx_clip *clip, float dur_s, float f0, float f1, float f_sub, float gain, int two_step)
{
	int n = (int)(dur_s * (float)FS_AUDIO_RATE);
	int i;
	float phase = 0.0f, phase2 = 0.0f;
	if (n <= 0) return 0;
	clip->samples = (float *)calloc((size_t)n, sizeof(float));
	if (!clip->samples) return 0;
	clip->frame_count = n;

	for (i = 0; i < n; i++)
	{
		float t = (float)i / (float)FS_AUDIO_RATE;
		float u = (float)i / (float)n;
		float att = (t < 0.008f) ? (t / 0.008f) : 1.0f;
		float dec = expf(-u * (two_step ? 3.2f : 5.4f));
		float freq = f0 + (f1 - f0) * u;
		float env = att * dec;
		if (two_step && u > 0.48f)
		{
			float u2 = (u - 0.48f) / 0.52f;
			freq = f1 * (1.0f + 0.06f * (1.0f - u2));
			env *= (0.85f + 0.45f * expf(-u2 * 4.0f));
		}
		phase += (FS_TWO_PI * freq) / (float)FS_AUDIO_RATE;
		phase2 += (FS_TWO_PI * (f_sub > 1.0f ? f_sub : freq * 1.5f)) / (float)FS_AUDIO_RATE;
		clip->samples[i] = (sinf(phase) * 0.72f + sinf(phase2) * 0.28f) * env * gain;
	}
	return 1;
}

int fs_audio_init(struct fs_audio_ctx *audio, int headless)
{
	SDL_AudioSpec spec;
	if (!audio) return 0;
	memset(audio, 0, sizeof(*audio));
	audio->enabled = 1;
	audio->muted = 0;
	audio->volume = 0.65f;

	if (headless)
		return 0;

	if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
		return 0;

	SDL_zero(spec);
	spec.format = SDL_AUDIO_F32;
	spec.channels = 1;
	spec.freq = FS_AUDIO_RATE;

	audio->stream = (void *)SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
	if (!audio->stream)
	{
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return 0;
	}

	/* Subtle Halo CE-inspired synthesized hologram UI chimes */
	synth_tone_cue(&audio->clips[FS_SFX_HOVER],  0.045f, 920.0f,  1180.0f, 1840.0f, 0.14f, 0);
	synth_tone_cue(&audio->clips[FS_SFX_CLICK],  0.095f, 680.0f,  1020.0f, 1530.0f, 0.26f, 0);
	synth_tone_cue(&audio->clips[FS_SFX_BLADE],  0.145f, 420.0f,   760.0f, 1140.0f, 0.24f, 1);
	synth_tone_cue(&audio->clips[FS_SFX_BACK],   0.105f, 760.0f,   430.0f,  860.0f, 0.22f, 0);
	synth_tone_cue(&audio->clips[FS_SFX_INVITE], 0.240f, 587.3f,   880.0f, 1318.5f, 0.28f, 1);
	synth_tone_cue(&audio->clips[FS_SFX_LAUNCH], 0.260f, 440.0f,   880.0f, 1320.0f, 0.30f, 1);

	SDL_ResumeAudioStreamDevice((SDL_AudioStream *)audio->stream);
	audio->initialized = 1;
	return 1;
}

void fs_audio_shutdown(struct fs_audio_ctx *audio)
{
	int i;
	if (!audio) return;
	if (audio->stream)
	{
		SDL_DestroyAudioStream((SDL_AudioStream *)audio->stream);
		audio->stream = NULL;
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
	}
	for (i = 0; i < FS_SFX_COUNT; i++)
	{
		free(audio->clips[i].samples);
		audio->clips[i].samples = NULL;
		audio->clips[i].frame_count = 0;
	}
	audio->initialized = 0;
}

void fs_audio_apply_config(struct fs_audio_ctx *audio, int enabled, int muted, int volume_pct)
{
	if (!audio) return;
	audio->enabled = enabled ? 1 : 0;
	audio->muted = muted ? 1 : 0;
	if (volume_pct < 0) volume_pct = 0;
	if (volume_pct > 100) volume_pct = 100;
	audio->volume = (float)volume_pct / 100.0f;
}

void fs_audio_play(struct fs_audio_ctx *audio, int sfx_id)
{
	float chunk[1024];
	int n, off, i;
	float g;
	const struct fs_sfx_clip *cl;
	if (!audio || !audio->initialized || !audio->stream) return;
	if (!audio->enabled || audio->muted || audio->volume <= 0.005f) return;
	if (sfx_id < 0 || sfx_id >= FS_SFX_COUNT) return;

	if (sfx_id == FS_SFX_HOVER)
	{
		unsigned long now = (unsigned long)SDL_GetTicks();
		if (now - audio->last_hover_ms < 75UL)
			return;
		audio->last_hover_ms = now;
	}

	cl = &audio->clips[sfx_id];
	if (!cl->samples || cl->frame_count <= 0) return;
	n = cl->frame_count;
	g = audio->volume;
	for (off = 0; off < n; off += (int)(sizeof(chunk) / sizeof(chunk[0])))
	{
		int cnt = n - off;
		if (cnt > (int)(sizeof(chunk) / sizeof(chunk[0])))
			cnt = (int)(sizeof(chunk) / sizeof(chunk[0]));
		for (i = 0; i < cnt; i++)
			chunk[i] = cl->samples[off + i] * g;
		SDL_PutAudioStreamData((SDL_AudioStream *)audio->stream, chunk, cnt * (int)sizeof(float));
	}
}
