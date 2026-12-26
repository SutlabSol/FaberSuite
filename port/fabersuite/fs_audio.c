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

static unsigned int sfx_rng_next(unsigned int *state)
{
	*state = (*state) * 1664525U + 1013904223U;
	return *state;
}

static float sfx_rng_f(unsigned int *state)
{
	return ((float)(sfx_rng_next(state) & 0xFFFFFFU) / (float)0x800000U) - 1.0f;
}

static int synth_blade_swipe_cue(struct fs_sfx_clip *clip, int forward)
{
	/* Original procedural 3-layer Xbox 360-inspired pneumatic aluminum blade swipe */
	const float dur_s = 0.245f;
	const int n = (int)(dur_s * (float)FS_AUDIO_RATE);
	unsigned int rng = forward ? 0x360B1AD1U : 0x360B1AD2U;
	float svf_lp = 0.0f, svf_bp = 0.0f;
	float sub_ph = 0.0f, clk_ph = 0.0f;
	float q = 2.6f;
	float damp = 1.0f / q;
	int i;

	if (n <= 0) return 0;
	clip->samples = (float *)calloc((size_t)n, sizeof(float));
	if (!clip->samples) return 0;
	clip->frame_count = n;

	for (i = 0; i < n; i++)
	{
		float t = (float)i / (float)FS_AUDIO_RATE;
		float u = (float)i / (float)n;
		float noise = sfx_rng_f(&rng);
		float fc, f_norm, n_env, s_freq, s_env, c_sample = 0.0f;
		float svf_hp, out;

		/* Layer 1: Silky resonant bandpass air whoosh (arch sweep) */
		if (u < 0.35f)
		{
			float a = u / 0.35f;
			fc = forward ? (360.0f * powf(2150.0f / 360.0f, a)) : (520.0f * powf(1550.0f / 520.0f, a));
		}
		else
		{
			float d = (u - 0.35f) / 0.65f;
			fc = forward ? (2150.0f * powf(780.0f / 2150.0f, d)) : (1550.0f * powf(440.0f / 1550.0f, d));
		}
		f_norm = 2.0f * sinf(3.14159265f * fc / (float)FS_AUDIO_RATE);
		if (f_norm > 0.85f) f_norm = 0.85f;
		svf_hp = noise - svf_lp - damp * svf_bp;
		svf_bp += f_norm * svf_hp;
		svf_lp += f_norm * svf_bp;
		if (t < 0.035f)
			n_env = t / 0.035f;
		else
			n_env = expf(-(t - 0.035f) / 0.072f);

		/* Layer 2: Warm pneumatic sub-body sine sweep */
		s_freq = forward ? (145.0f * powf(210.0f / 145.0f, u)) : (195.0f * powf(125.0f / 195.0f, u));
		sub_ph += (FS_TWO_PI * s_freq) / (float)FS_AUDIO_RATE;
		s_env = (t < 0.018f ? (t / 0.018f) : expf(-(t - 0.018f) / 0.055f));

		/* Layer 3: Soft micro-detent aluminum settle transient at t=12ms..40ms */
		if (t >= 0.012f && t <= 0.045f)
		{
			float ct = t - 0.012f;
			float cu = ct / 0.033f;
			float c_freq = forward ? (1180.0f * powf(760.0f / 1180.0f, cu)) : (960.0f * powf(620.0f / 960.0f, cu));
			float c_env = (ct < 0.004f ? (ct / 0.004f) : expf(-(ct - 0.004f) / 0.009f));
			float tri;
			clk_ph += c_freq / (float)FS_AUDIO_RATE;
			clk_ph -= floorf(clk_ph);
			tri = 4.0f * fabsf(clk_ph - 0.5f) - 1.0f;
			c_sample = tri * c_env * 0.055f;
		}

		out = svf_bp * n_env * 0.28f + sinf(sub_ph) * s_env * 0.09f + c_sample;
		clip->samples[i] = tanhf(out * 1.15f);
	}
	return 1;
}

static int synth_guide_whoosh_cue(struct fs_sfx_clip *clip, int opening)
{
	const float dur_s = opening ? 0.275f : 0.205f;
	const int n = (int)(dur_s * (float)FS_AUDIO_RATE);
	unsigned int rng = opening ? 0x901DE001U : 0x901DE002U;
	float svf_lp = 0.0f, svf_bp = 0.0f;
	float ph1 = 0.0f, ph2 = 0.0f;
	float damp = 1.0f / 2.4f;
	int i;

	if (n <= 0) return 0;
	clip->samples = (float *)calloc((size_t)n, sizeof(float));
	if (!clip->samples) return 0;
	clip->frame_count = n;

	for (i = 0; i < n; i++)
	{
		float t = (float)i / (float)FS_AUDIO_RATE;
		float u = (float)i / (float)n;
		float noise = sfx_rng_f(&rng);
		float fc, f_norm, n_env, svf_hp, out;
		float shim = 0.0f;

		if (opening)
		{
			if (u < 0.38f)
				fc = 280.0f * powf(1850.0f / 280.0f, u / 0.38f);
			else
				fc = 1850.0f * powf(920.0f / 1850.0f, (u - 0.38f) / 0.62f);
			n_env = (t < 0.040f) ? (t / 0.040f) : expf(-(t - 0.040f) / 0.088f);
		}
		else
		{
			fc = 1250.0f * powf(320.0f / 1250.0f, u);
			n_env = (t < 0.025f) ? (t / 0.025f) : expf(-(t - 0.025f) / 0.062f);
		}
		f_norm = 2.0f * sinf(3.14159265f * fc / (float)FS_AUDIO_RATE);
		if (f_norm > 0.85f) f_norm = 0.85f;
		svf_hp = noise - svf_lp - damp * svf_bp;
		svf_bp += f_norm * svf_hp;
		svf_lp += f_norm * svf_bp;

		if (opening)
		{
			/* Soft glassy two-note harmonic shimmer (E4 + B4) */
			float t1 = t;
			float t2 = t - 0.032f;
			float e1 = (t1 < 0.020f ? (t1 / 0.020f) : expf(-(t1 - 0.020f) / 0.078f));
			ph1 += (FS_TWO_PI * 329.63f) / (float)FS_AUDIO_RATE;
			shim += sinf(ph1) * e1 * 0.045f;
			if (t2 > 0.0f)
			{
				float e2 = (t2 < 0.020f ? (t2 / 0.020f) : expf(-(t2 - 0.020f) / 0.078f));
				ph2 += (FS_TWO_PI * 493.88f) / (float)FS_AUDIO_RATE;
				shim += sinf(ph2) * e2 * 0.045f;
			}
		}

		out = svf_bp * n_env * (opening ? 0.25f : 0.20f) + shim;
		clip->samples[i] = tanhf(out * 1.15f);
	}
	return 1;
}

static int synth_bloop_cue(struct fs_sfx_clip *clip)
{
	/* Iconic warm ascending two-note Xbox 360 notification chime */
	int n = (int)(0.42f * (float)FS_AUDIO_RATE);
	int i;
	float ph1 = 0.0f, ph2 = 0.0f, ph3 = 0.0f;
	if (n <= 0) return 0;
	clip->samples = (float *)calloc((size_t)n, sizeof(float));
	if (!clip->samples) return 0;
	clip->frame_count = n;
	for (i = 0; i < n; i++)
	{
		float t = (float)i / (float)FS_AUDIO_RATE;
		float f1 = (t < 0.095f) ? 659.25f : 987.77f; /* E5 -> B5 */
		float local_t = (t < 0.095f) ? t : (t - 0.095f);
		float att = (local_t < 0.008f) ? (local_t / 0.008f) : 1.0f;
		float dec = (t < 0.095f) ? expf(-local_t * 14.0f) : expf(-local_t * 7.8f);
		float env = att * dec;
		ph1 += (FS_TWO_PI * f1) / (float)FS_AUDIO_RATE;
		ph2 += (FS_TWO_PI * (f1 * 2.0f)) / (float)FS_AUDIO_RATE;
		ph3 += (FS_TWO_PI * (f1 * 1.5f)) / (float)FS_AUDIO_RATE;
		clip->samples[i] = (sinf(ph1) * 0.72f + sinf(ph2) * 0.16f + sinf(ph3) * 0.12f) * env * 0.34f;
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
	audio->intro_stream = (void *)SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);

	/* Subtle Halo CE & Xbox 360-inspired synthesized UI cues */
	synth_tone_cue(&audio->clips[FS_SFX_HOVER],  0.045f, 920.0f,  1180.0f, 1840.0f, 0.14f, 0);
	synth_tone_cue(&audio->clips[FS_SFX_CLICK],  0.095f, 680.0f,  1020.0f, 1530.0f, 0.26f, 0);
	synth_blade_swipe_cue(&audio->clips[FS_SFX_BLADE], 1);
	synth_tone_cue(&audio->clips[FS_SFX_BACK],   0.105f, 760.0f,   430.0f,  860.0f, 0.22f, 0);
	synth_tone_cue(&audio->clips[FS_SFX_INVITE], 0.240f, 587.3f,   880.0f, 1318.5f, 0.28f, 1);
	synth_tone_cue(&audio->clips[FS_SFX_LAUNCH], 0.260f, 440.0f,   880.0f, 1320.0f, 0.30f, 1);
	synth_bloop_cue(&audio->clips[FS_SFX_BLOOP]);
	synth_blade_swipe_cue(&audio->clips[FS_SFX_BLADE_LEFT], 0);
	synth_blade_swipe_cue(&audio->clips[FS_SFX_BLADE_RIGHT], 1);
	synth_guide_whoosh_cue(&audio->clips[FS_SFX_GUIDE_OPEN], 1);
	synth_guide_whoosh_cue(&audio->clips[FS_SFX_GUIDE_CLOSE], 0);

	SDL_ResumeAudioStreamDevice((SDL_AudioStream *)audio->stream);
	if (audio->intro_stream)
		SDL_ResumeAudioStreamDevice((SDL_AudioStream *)audio->intro_stream);
	audio->initialized = 1;
	return 1;
}

void fs_audio_shutdown(struct fs_audio_ctx *audio)
{
	int i;
	if (!audio) return;
	if (audio->intro_stream)
	{
		SDL_DestroyAudioStream((SDL_AudioStream *)audio->intro_stream);
		audio->intro_stream = NULL;
	}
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

static unsigned int intro_rng_next(unsigned int *state)
{
	*state = (*state) * 1664525U + 1013904223U;
	return *state;
}

static float intro_rng_f(unsigned int *state)
{
	return ((float)(intro_rng_next(state) & 0xFFFFFFU) / (float)0x800000U) - 1.0f;
}

static void mix_intro_tone(
	float *buf, int total_n, int wave,
	float f0, float f1, float t_start, float dur,
	float peak, float attack_s, float lp_hz)
{
	int i0 = (int)(t_start * (float)FS_AUDIO_RATE);
	int n = (int)(dur * (float)FS_AUDIO_RATE);
	int i;
	float phase = 0.0f;
	float lp_state = 0.0f;
	float lp_a = 1.0f;
	float atk_n;
	if (i0 < 0) i0 = 0;
	if (i0 >= total_n || n <= 0) return;
	if (i0 + n > total_n) n = total_n - i0;
	if (lp_hz > 10.0f)
	{
		lp_a = 1.0f - expf(-FS_TWO_PI * lp_hz / (float)FS_AUDIO_RATE);
		if (lp_a < 0.002f) lp_a = 0.002f;
		if (lp_a > 1.0f) lp_a = 1.0f;
	}
	atk_n = attack_s * (float)FS_AUDIO_RATE;
	if (atk_n < 1.0f) atk_n = 1.0f;
	if (atk_n > (float)n * 0.45f) atk_n = (float)n * 0.45f;

	for (i = 0; i < n; i++)
	{
		float u = (float)i / (float)n;
		float freq = f0 * powf((f1 > 20.0f ? f1 : 20.0f) / (f0 > 20.0f ? f0 : 20.0f), u);
		float s, env;
		phase += freq / (float)FS_AUDIO_RATE;
		phase -= floorf(phase);
		if (wave == 1)
			s = 2.0f * phase - 1.0f; /* sawtooth */
		else if (wave == 2)
			s = 4.0f * fabsf(phase - 0.5f) - 1.0f; /* triangle */
		else
			s = sinf(phase * FS_TWO_PI); /* sine */
		if (lp_hz > 10.0f)
		{
			lp_state += lp_a * (s - lp_state);
			s = lp_state;
		}
		if ((float)i < atk_n)
			env = (float)i / atk_n;
		else
			env = expf(-((float)i - atk_n) / ((float)n - atk_n + 1.0f) * 3.8f);
		buf[i0 + i] += s * env * peak;
	}
}

static void mix_intro_whoosh(
	float *buf, int total_n, unsigned int *rng,
	float t_start, float dur, float f0, float f1, float peak, int lowpass_only)
{
	int i0 = (int)(t_start * (float)FS_AUDIO_RATE);
	int n = (int)(dur * (float)FS_AUDIO_RATE);
	int i;
	float lp1 = 0.0f, lp2 = 0.0f;
	if (i0 < 0) i0 = 0;
	if (i0 >= total_n || n <= 0) return;
	if (i0 + n > total_n) n = total_n - i0;

	for (i = 0; i < n; i++)
	{
		float u = (float)i / (float)n;
		float fc = f0 * powf((f1 > 30.0f ? f1 : 30.0f) / (f0 > 30.0f ? f0 : 30.0f), u);
		float a = 1.0f - expf(-FS_TWO_PI * fc / (float)FS_AUDIO_RATE);
		float noise = intro_rng_f(rng);
		float s, env;
		if (a < 0.002f) a = 0.002f;
		if (a > 0.98f) a = 0.98f;
		lp1 += a * (noise - lp1);
		if (lowpass_only)
			s = lp1;
		else
		{
			lp2 += (a * 0.45f) * (lp1 - lp2);
			s = (lp1 - lp2) * 1.45f;
		}
		if (u < 0.42f)
			env = u / 0.42f;
		else
			env = expf(-(u - 0.42f) / 0.58f * 4.2f);
		buf[i0 + i] += s * env * peak;
	}
}

void fs_audio_stop_intro(struct fs_audio_ctx *audio)
{
	if (!audio || !audio->intro_stream) return;
	SDL_ClearAudioStream((SDL_AudioStream *)audio->intro_stream);
}

void fs_audio_play_monolith_intro(struct fs_audio_ctx *audio)
{
	const float dur_s = 5.6f;
	const int total_n = (int)(dur_s * (float)FS_AUDIO_RATE);
	float *buf;
	unsigned int rng = 0x51C0FFEEU;
	int i;
	float g;
	static const float k_chimes_t[4] = { 0.55f, 1.05f, 1.55f, 2.02f };
	static const float k_chimes_f[4] = { 440.0f, 587.33f, 659.25f, 880.0f };
	static const float k_locks_t[3] = { 1.38f, 1.88f, 2.38f };
	static const float k_locks_f0[3] = { 120.0f, 108.0f, 96.0f };
	static const float k_locks_f1[3] = { 62.0f, 54.0f, 46.0f };
	static const float k_locks_pk[3] = { 0.14f, 0.18f, 0.24f };
	static const float k_chord_f[6] = { 146.83f, 220.0f, 293.66f, 329.63f, 440.0f, 659.25f };

	if (!audio || !audio->initialized || !audio->intro_stream) return;
	if (!audio->enabled || audio->muted || audio->volume <= 0.005f) return;

	buf = (float *)calloc((size_t)total_n, sizeof(float));
	if (!buf) return;

	/* Deep misty PS2-inspired low-pass detuned saw pad + swell */
	mix_intro_whoosh(buf, total_n, &rng, 0.04f, 2.90f, 140.0f, 880.0f, 0.20f, 1);
	mix_intro_tone(buf, total_n, 1, 73.42f, 73.42f, 0.04f, 3.40f, 0.15f, 0.85f, 320.0f);
	mix_intro_tone(buf, total_n, 1, 73.84f, 73.84f, 0.04f, 3.40f, 0.12f, 0.85f, 300.0f);
	mix_intro_tone(buf, total_n, 1, 110.00f, 110.00f, 0.08f, 3.30f, 0.10f, 1.00f, 410.0f);

	/* Floor matrix laser sweep */
	mix_intro_whoosh(buf, total_n, &rng, 0.08f, 0.95f, 650.0f, 2600.0f, 0.12f, 0);

	/* 4 glass-tower harmonic chimes (D-add9) */
	for (i = 0; i < 4; i++)
	{
		mix_intro_tone(buf, total_n, 0, k_chimes_f[i], k_chimes_f[i] * 0.997f, k_chimes_t[i], 1.20f, 0.11f, 0.03f, 0.0f);
		mix_intro_tone(buf, total_n, 2, k_chimes_f[i] * 2.0f, k_chimes_f[i] * 2.0f, k_chimes_t[i], 0.72f, 0.03f, 0.02f, 3800.0f);
	}

	/* 3 architectural tier-clamp thuds & crisp noise transients */
	for (i = 0; i < 3; i++)
	{
		mix_intro_tone(buf, total_n, 0, k_locks_f0[i], k_locks_f1[i], k_locks_t[i], 0.28f, k_locks_pk[i], 0.01f, 0.0f);
		mix_intro_whoosh(buf, total_n, &rng, k_locks_t[i], 0.11f, 2200.0f, 680.0f, k_locks_pk[i] * 0.55f, 0);
	}

	/* Vortex Doppler swoosh -> sub-bass bloom -> cathedral D-add9 chord */
	mix_intro_whoosh(buf, total_n, &rng, 2.22f, 0.72f, 380.0f, 3900.0f, 0.28f, 0);
	mix_intro_tone(buf, total_n, 0, 146.83f, 52.0f, 2.84f, 1.40f, 0.42f, 0.014f, 0.0f);
	mix_intro_whoosh(buf, total_n, &rng, 2.84f, 0.90f, 2400.0f, 260.0f, 0.17f, 1);
	for (i = 0; i < 6; i++)
		mix_intro_tone(buf, total_n, 1, k_chord_f[i], k_chord_f[i], 2.88f, 2.70f, 0.068f, 0.14f, 1250.0f + (float)i * 260.0f);

	/* Crisp high shimmer chime on FABER LIVE reveal + subtle tail */
	mix_intro_whoosh(buf, total_n, &rng, 3.78f, 0.48f, 2900.0f, 5400.0f, 0.085f, 0);
	mix_intro_tone(buf, total_n, 0, 1174.66f, 1174.66f, 3.86f, 1.60f, 0.055f, 0.04f, 0.0f);
	mix_intro_tone(buf, total_n, 0, 293.66f, 293.66f, 4.00f, 1.58f, 0.036f, 0.45f, 0.0f);
	mix_intro_tone(buf, total_n, 0, 440.00f, 440.00f, 4.10f, 1.48f, 0.030f, 0.45f, 0.0f);

	/* Soft limit + apply master Hub volume */
	g = audio->volume * 0.62f;
	for (i = 0; i < total_n; i++)
		buf[i] = tanhf(buf[i]) * g;

	SDL_ClearAudioStream((SDL_AudioStream *)audio->intro_stream);
	SDL_PutAudioStreamData((SDL_AudioStream *)audio->intro_stream, buf, total_n * (int)sizeof(float));
	free(buf);
}
