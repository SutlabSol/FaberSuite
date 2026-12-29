#include "fs_intro.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS_INTRO_DEFAULT_DURATION_S 7.80f
#define FS_INTRO_FADEOUT_S          0.35f
#define FS_INTRO_MAX_FRAMES_TICK    4

static float clampf_01(float v)
{
	if (v < 0.0f) return 0.0f;
	if (v > 1.0f) return 1.0f;
	return v;
}

static float ease_out_cubic(float x)
{
	float u = 1.0f - clampf_01(x);
	return 1.0f - u * u * u;
}

#ifdef _WIN32

#define COBJMACROS
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

static int resolve_intro_mp4(const char *suite_root, char *out_path, size_t out_cap)
{
	char cand[2][640];
	DWORD attr;
	int i;

	if (!suite_root || !suite_root[0] || !out_path || out_cap == 0)
		return 0;

	snprintf(cand[0], sizeof(cand[0]), "%s\\Suite\\HubAssets\\ui\\media\\faberonline_intro.mp4", suite_root);
	snprintf(cand[1], sizeof(cand[1]), "%s\\port\\fabersuite\\ui\\media\\faberonline_intro.mp4", suite_root);

	for (i = 0; i < 2; i++)
	{
		attr = GetFileAttributesA(cand[i]);
		if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY))
		{
			snprintf(out_path, out_cap, "%s", cand[i]);
			return 1;
		}
	}
	return 0;
}

static int decode_next_video_frame(struct fs_intro_state *st)
{
	IMFSourceReader *vreader;
	IMFSample *sample = NULL;
	IMFMediaBuffer *buf = NULL;
	DWORD flags = 0;
	LONGLONG ts_100ns = 0;
	BYTE *src_base = NULL;
	DWORD max_len = 0, cur_len = 0;
	void *tex_pixels = NULL;
	int tex_pitch = 0;
	int abs_stride;
	int row_bytes;
	int y;
	HRESULT hr;

	if (!st || !st->video_reader || !st->video_tex || st->video_eof)
		return 0;

	vreader = (IMFSourceReader *)st->video_reader;
	hr = IMFSourceReader_ReadSample(
		vreader,
		(DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM,
		0,
		NULL,
		&flags,
		&ts_100ns,
		&sample);
	if (FAILED(hr))
	{
		st->video_eof = 1;
		return 0;
	}
	if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
	{
		if (sample) IMFSample_Release(sample);
		st->video_eof = 1;
		return 0;
	}
	if (!sample)
		return 0;

	hr = IMFSample_ConvertToContiguousBuffer(sample, &buf);
	if (FAILED(hr) || !buf)
	{
		IMFSample_Release(sample);
		return 0;
	}

	hr = IMFMediaBuffer_Lock(buf, &src_base, &max_len, &cur_len);
	if (SUCCEEDED(hr) && src_base && st->vid_w > 0 && st->vid_h > 0)
	{
		abs_stride = (st->vid_stride < 0) ? -st->vid_stride : st->vid_stride;
		if (abs_stride <= 0)
			abs_stride = st->vid_w * 4;
		row_bytes = st->vid_w * 4;
		if (row_bytes > abs_stride)
			row_bytes = abs_stride;

		if ((DWORD)(abs_stride * st->vid_h) <= cur_len)
		{
			if (SDL_LockTexture(st->video_tex, NULL, &tex_pixels, &tex_pitch))
			{
				BYTE *dst_base = (BYTE *)tex_pixels;
				for (y = 0; y < st->vid_h; y++)
				{
					const BYTE *src_row;
					BYTE *dst_row;
					if (st->vid_stride < 0)
						src_row = src_base + (size_t)(st->vid_h - 1 - y) * (size_t)abs_stride;
					else
						src_row = src_base + (size_t)y * (size_t)abs_stride;
					dst_row = dst_base + (size_t)y * (size_t)tex_pitch;
					memcpy(dst_row, src_row, (size_t)row_bytes);
				}
				SDL_UnlockTexture(st->video_tex);
			}
		}
		IMFMediaBuffer_Unlock(buf);
	}

	IMFMediaBuffer_Release(buf);
	IMFSample_Release(sample);
	st->video_pts_s = (float)((double)ts_100ns * 1e-7);
	return 1;
}

static void predecode_intro_audio(struct fs_intro_state *st, const WCHAR *wpath)
{
	IMFSourceReader *areader = NULL;
	IMFMediaType *req_type = NULL;
	IMFMediaType *cur_type = NULL;
	UINT32 ch = 0, srate = 0, bits = 0;
	SDL_AudioSpec spec;
	SDL_AudioStream *astream = NULL;
	HRESULT hr;

	if (!st || !wpath || !st->audio_enabled || st->audio_volume <= 0.005f)
		return;

	hr = MFCreateSourceReaderFromURL(wpath, NULL, &areader);
	if (FAILED(hr) || !areader)
		return;

	IMFSourceReader_SetStreamSelection(areader, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
	hr = IMFSourceReader_SetStreamSelection(areader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
	if (FAILED(hr))
	{
		IMFSourceReader_Release(areader);
		return;
	}

	hr = MFCreateMediaType(&req_type);
	if (SUCCEEDED(hr) && req_type)
	{
		IMFMediaType_SetGUID(req_type, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
		IMFMediaType_SetGUID(req_type, &MF_MT_SUBTYPE, &MFAudioFormat_PCM);
		IMFMediaType_SetUINT32(req_type, &MF_MT_AUDIO_NUM_CHANNELS, 2);
		IMFMediaType_SetUINT32(req_type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000);
		IMFMediaType_SetUINT32(req_type, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
		hr = IMFSourceReader_SetCurrentMediaType(areader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, req_type);
		IMFMediaType_Release(req_type);
	}
	if (FAILED(hr))
	{
		IMFSourceReader_Release(areader);
		return;
	}

	hr = IMFSourceReader_GetCurrentMediaType(areader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &cur_type);
	if (SUCCEEDED(hr) && cur_type)
	{
		IMFMediaType_GetUINT32(cur_type, &MF_MT_AUDIO_NUM_CHANNELS, &ch);
		IMFMediaType_GetUINT32(cur_type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &srate);
		IMFMediaType_GetUINT32(cur_type, &MF_MT_AUDIO_BITS_PER_SAMPLE, &bits);
		IMFMediaType_Release(cur_type);
	}
	if (ch == 0 || srate == 0 || bits != 16)
	{
		IMFSourceReader_Release(areader);
		return;
	}

	memset(&spec, 0, sizeof(spec));
	spec.format = SDL_AUDIO_S16;
	spec.channels = (int)ch;
	spec.freq = (int)srate;

	/* SDL3 audio device streams start paused until SDL_ResumeAudioStreamDevice is called. */
	astream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
	if (!astream)
	{
		IMFSourceReader_Release(areader);
		return;
	}

	SDL_SetAudioStreamGain(astream, st->audio_volume);
	st->audio_stream = (void *)astream;
	st->audio_total_bytes = 0;
	st->audio_bytes_per_sec = (int)(ch * srate * 2U);

	for (;;)
	{
		IMFSample *sample = NULL;
		IMFMediaBuffer *buf = NULL;
		DWORD flags = 0;
		LONGLONG ts = 0;
		BYTE *ptr = NULL;
		DWORD max_len = 0, cur_len = 0;

		hr = IMFSourceReader_ReadSample(
			areader,
			(DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM,
			0,
			NULL,
			&flags,
			&ts,
			&sample);
		if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM))
		{
			if (sample) IMFSample_Release(sample);
			break;
		}
		if (!sample)
			continue;

		hr = IMFSample_ConvertToContiguousBuffer(sample, &buf);
		if (SUCCEEDED(hr) && buf)
		{
			if (SUCCEEDED(IMFMediaBuffer_Lock(buf, &ptr, &max_len, &cur_len)) && ptr && cur_len > 0)
			{
				if (SDL_PutAudioStreamData(astream, ptr, (int)cur_len))
					st->audio_total_bytes += (int)cur_len;
				IMFMediaBuffer_Unlock(buf);
			}
			IMFMediaBuffer_Release(buf);
		}
		IMFSample_Release(sample);
	}

	IMFSourceReader_Release(areader);
	if (st->audio_total_bytes <= 0)
	{
		SDL_DestroyAudioStream(astream);
		st->audio_stream = NULL;
		st->audio_bytes_per_sec = 0;
	}
	else
	{
		/* Flush so SDL3's resampler drains final buffered samples instead of holding queued > 0 forever. */
		SDL_FlushAudioStream(astream);
	}
}

int fs_intro_init_ex(
	struct fs_intro_state *st,
	SDL_Renderer *ren,
	const char *suite_root,
	int audio_enabled,
	float audio_volume,
	float preview_time_s)
{
	char mp4_path[640];
	WCHAR wpath[640];
	HMODULE h_mfplat;
	HMODULE h_mfread;
	IMFAttributes *attrs = NULL;
	IMFSourceReader *vreader = NULL;
	IMFMediaType *req_type = NULL;
	IMFMediaType *cur_type = NULL;
	UINT64 fsize = 0;
	UINT32 stride_u32 = 0;
	PROPVARIANT var;
	HRESULT hr;
	int wlen;

	if (!st || !ren || !suite_root || !suite_root[0])
		return 0;

	memset(st, 0, sizeof(*st));
	st->renderer = ren;
	st->duration_s = FS_INTRO_DEFAULT_DURATION_S;
	st->audio_enabled = audio_enabled ? 1 : 0;
	st->audio_volume = clampf_01(audio_volume);

	if (!resolve_intro_mp4(suite_root, mp4_path, sizeof(mp4_path)))
		return 0;

	/* Probe Media Foundation DLLs safely before invoking delay-loaded exports (Windows N safety). */
	h_mfplat = LoadLibraryA("mfplat.dll");
	h_mfread = LoadLibraryA("mfreadwrite.dll");
	if (!h_mfplat || !h_mfread)
	{
		if (h_mfplat) FreeLibrary(h_mfplat);
		if (h_mfread) FreeLibrary(h_mfread);
		return 0;
	}
	FreeLibrary(h_mfplat);
	FreeLibrary(h_mfread);

	hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (hr == S_OK || hr == S_FALSE)
		st->com_owned = 1;

	hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
	if (FAILED(hr))
	{
		fs_intro_shutdown(st);
		return 0;
	}
	st->mf_started = 1;

	wlen = MultiByteToWideChar(CP_UTF8, 0, mp4_path, -1, wpath, (int)(sizeof(wpath) / sizeof(wpath[0])));
	if (wlen <= 0)
	{
		fs_intro_shutdown(st);
		return 0;
	}

	hr = MFCreateAttributes(&attrs, 1);
	if (SUCCEEDED(hr) && attrs)
	{
		IMFAttributes_SetUINT32(attrs, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, 1);
		hr = MFCreateSourceReaderFromURL(wpath, attrs, &vreader);
		IMFAttributes_Release(attrs);
	}
	else
	{
		hr = MFCreateSourceReaderFromURL(wpath, NULL, &vreader);
	}
	if (FAILED(hr) || !vreader)
	{
		fs_intro_shutdown(st);
		return 0;
	}
	st->video_reader = (void *)vreader;

	IMFSourceReader_SetStreamSelection(vreader, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
	hr = IMFSourceReader_SetStreamSelection(vreader, (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
	if (FAILED(hr))
	{
		fs_intro_shutdown(st);
		return 0;
	}

	hr = MFCreateMediaType(&req_type);
	if (SUCCEEDED(hr) && req_type)
	{
		IMFMediaType_SetGUID(req_type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
		IMFMediaType_SetGUID(req_type, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32);
		hr = IMFSourceReader_SetCurrentMediaType(vreader, (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, req_type);
		IMFMediaType_Release(req_type);
	}
	if (FAILED(hr))
	{
		fs_intro_shutdown(st);
		return 0;
	}

	hr = IMFSourceReader_GetCurrentMediaType(vreader, (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur_type);
	if (SUCCEEDED(hr) && cur_type)
	{
		if (SUCCEEDED(IMFAttributes_GetUINT64((IMFAttributes *)cur_type, &MF_MT_FRAME_SIZE, &fsize)))
		{
			st->vid_w = (int)(fsize >> 32);
			st->vid_h = (int)(fsize & 0xFFFFFFFFULL);
		}
		if (SUCCEEDED(IMFAttributes_GetUINT32((IMFAttributes *)cur_type, &MF_MT_DEFAULT_STRIDE, &stride_u32)))
			st->vid_stride = (int)stride_u32;
		IMFMediaType_Release(cur_type);
	}
	if (st->vid_w <= 0 || st->vid_h <= 0)
	{
		fs_intro_shutdown(st);
		return 0;
	}
	if (st->vid_stride == 0)
		st->vid_stride = st->vid_w * 4;

	PropVariantInit(&var);
	if (SUCCEEDED(IMFSourceReader_GetPresentationAttribute(
		vreader, (DWORD)MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &var)))
	{
		if (var.vt == VT_UI8 && var.uhVal.QuadPart > 0)
			st->duration_s = (float)((double)var.uhVal.QuadPart * 1e-7);
		else if (var.vt == VT_I8 && var.hVal.QuadPart > 0)
			st->duration_s = (float)((double)var.hVal.QuadPart * 1e-7);
		PropVariantClear(&var);
	}

	/* MFVideoFormat_RGB32 writes 0x00 in the alpha byte; XRGB8888 treats pixels as opaque. */
	st->video_tex = SDL_CreateTexture(
		ren,
		SDL_PIXELFORMAT_XRGB8888,
		SDL_TEXTUREACCESS_STREAMING,
		st->vid_w,
		st->vid_h);
	if (!st->video_tex)
	{
		fs_intro_shutdown(st);
		return 0;
	}
	SDL_SetTextureScaleMode(st->video_tex, SDL_SCALEMODE_LINEAR);
	SDL_SetTextureBlendMode(st->video_tex, SDL_BLENDMODE_BLEND);

	if (preview_time_s >= 0.0f)
	{
		PROPVARIANT pos;
		int guard = 0;

		st->preview_mode = 1;
		st->preview_time_s = preview_time_s;
		st->elapsed_s = preview_time_s;

		PropVariantInit(&pos);
		pos.vt = VT_I8;
		pos.hVal.QuadPart = (LONGLONG)((double)preview_time_s * 10000000.0);
		IMFSourceReader_SetCurrentPosition(vreader, &GUID_NULL, &pos);
		PropVariantClear(&pos);

		while (!st->video_eof && guard < 300)
		{
			if (!decode_next_video_frame(st))
				break;
			if (st->video_pts_s >= preview_time_s - 0.02f)
				break;
			guard++;
		}
	}
	else
	{
		if (st->audio_enabled && st->audio_volume > 0.005f)
			predecode_intro_audio(st, wpath);
		decode_next_video_frame(st);
	}

	st->active = 1;
	st->bg_load_done = 1;
	snprintf(st->status_text, sizeof(st->status_text), "READY");
	return 1;
}

void fs_intro_shutdown(struct fs_intro_state *st)
{
	if (!st) return;

	if (st->audio_stream)
	{
		SDL_ClearAudioStream((SDL_AudioStream *)st->audio_stream);
		SDL_DestroyAudioStream((SDL_AudioStream *)st->audio_stream);
		st->audio_stream = NULL;
	}
	st->audio_total_bytes = 0;
	st->audio_bytes_per_sec = 0;

	if (st->video_tex)
	{
		SDL_DestroyTexture(st->video_tex);
		st->video_tex = NULL;
	}
	if (st->video_reader)
	{
		IMFSourceReader_Release((IMFSourceReader *)st->video_reader);
		st->video_reader = NULL;
	}
	if (st->mf_started)
	{
		MFShutdown();
		st->mf_started = 0;
	}
	if (st->com_owned)
	{
		CoUninitialize();
		st->com_owned = 0;
	}
	st->active = 0;
	st->exiting = 0;
	st->playback_started = 0;
	st->video_eof = 0;
}

int fs_intro_tick(struct fs_intro_state *st, unsigned long now_ms)
{
	float dt;
	float wall_s;
	int decoded = 0;

	if (!st || !st->active)
		return 0;
	if (st->preview_mode)
		return 1;

	if (!st->playback_started)
	{
		st->playback_started = 1;
		st->start_tick_ms = now_ms;
		st->last_tick_ms = now_ms;
		if (st->audio_stream)
			SDL_ResumeAudioStreamDevice((SDL_AudioStream *)st->audio_stream);
	}

	dt = (float)(now_ms - st->last_tick_ms) * 0.001f;
	st->last_tick_ms = now_ms;
	if (dt < 0.0f) dt = 0.0f;
	if (dt > 0.05f) dt = 0.05f;
	wall_s = (float)(now_ms - st->start_tick_ms) * 0.001f;

	if (!st->exiting)
	{
		float next_s = wall_s;
		int audio_queued = 0;
		int audio_done = 1;
		if (st->audio_stream && st->audio_total_bytes > 0 && st->audio_bytes_per_sec > 0)
		{
			audio_queued = SDL_GetAudioStreamQueued((SDL_AudioStream *)st->audio_stream);
			audio_done = (audio_queued <= 0);
			if (!st->video_eof && audio_queued > 0 && audio_queued <= st->audio_total_bytes)
			{
				float audio_s = (float)(st->audio_total_bytes - audio_queued) / (float)st->audio_bytes_per_sec;
				if (wall_s <= audio_s + 0.35f)
					next_s = audio_s;
			}
		}
		if (next_s > st->elapsed_s)
			st->elapsed_s = next_s;

		while (!st->video_eof && st->video_pts_s < st->elapsed_s && decoded < FS_INTRO_MAX_FRAMES_TICK)
		{
			if (!decode_next_video_frame(st))
				break;
			decoded++;
		}

		if ((st->skip_requested ||
			 (st->video_eof && (wall_s >= st->duration_s - 0.04f || audio_done)) ||
			 wall_s >= st->duration_s + 0.15f) &&
			st->bg_load_done)
		{
			st->exiting = 1;
			st->fade_out_t = 0.0f;
		}
	}
	else
	{
		st->fade_out_t += dt / FS_INTRO_FADEOUT_S;
		if (st->audio_stream)
		{
			float g = st->audio_volume * clampf_01(1.0f - st->fade_out_t);
			SDL_SetAudioStreamGain((SDL_AudioStream *)st->audio_stream, g);
		}
		if (st->fade_out_t >= 1.0f)
		{
			st->fade_out_t = 1.0f;
			fs_intro_shutdown(st);
		}
	}
	return st->active;
}

#else /* !_WIN32 */

int fs_intro_init_ex(
	struct fs_intro_state *st,
	SDL_Renderer *ren,
	const char *suite_root,
	int audio_enabled,
	float audio_volume,
	float preview_time_s)
{
	(void)ren; (void)suite_root; (void)audio_enabled; (void)audio_volume; (void)preview_time_s;
	if (st) memset(st, 0, sizeof(*st));
	return 0;
}

void fs_intro_shutdown(struct fs_intro_state *st)
{
	if (st) st->active = 0;
}

int fs_intro_tick(struct fs_intro_state *st, unsigned long now_ms)
{
	(void)now_ms;
	return (st && st->active) ? 1 : 0;
}

#endif /* _WIN32 */

int fs_intro_init(struct fs_intro_state *st, SDL_Renderer *ren, const char *suite_root)
{
	return fs_intro_init_ex(st, ren, suite_root, 1, 1.0f, -1.0f);
}

void fs_intro_set_progress(struct fs_intro_state *st, int stage, const char *msg, int done)
{
	if (!st) return;
	st->bg_load_stage = stage;
	st->bg_load_done = done ? 1 : 0;
	if (msg && msg[0])
		snprintf(st->status_text, sizeof(st->status_text), "%s", msg);
}

void fs_intro_set_audio(struct fs_intro_state *st, int enabled, int muted, float volume)
{
	if (!st) return;
	st->audio_enabled = (enabled && !muted) ? 1 : 0;
	st->audio_volume = clampf_01(volume);
	if (st->audio_stream)
		SDL_SetAudioStreamGain((SDL_AudioStream *)st->audio_stream, st->audio_enabled ? st->audio_volume : 0.0f);
}

void fs_intro_request_skip(struct fs_intro_state *st)
{
	if (!st || !st->active) return;
	st->skip_requested = 1;
}

void fs_intro_render(struct fs_intro_state *st, struct fs_art_ctx *art, float win_w, float win_h)
{
	SDL_Renderer *ren;
	float alpha_mul;
	float vid_aspect, win_aspect;
	SDL_FRect dst;

	(void)art;
	if (!st || !st->active || !st->renderer || !st->video_tex)
		return;
	if (win_w <= 1.0f || win_h <= 1.0f || st->vid_w <= 0 || st->vid_h <= 0)
		return;

	ren = st->renderer;
	alpha_mul = st->exiting ? (1.0f - ease_out_cubic(st->fade_out_t)) : 1.0f;
	if (alpha_mul <= 0.004f)
		return;

	if (st->exiting)
	{
		SDL_FRect full;
		full.x = 0.0f;
		full.y = 0.0f;
		full.w = win_w;
		full.h = win_h;
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(ren, 0, 0, 0, (Uint8)(alpha_mul * 255.0f));
		SDL_RenderFillRect(ren, &full);
	}
	else
	{
		SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
		SDL_RenderClear(ren);
	}

	/* Aspect-fit inside viewport (full-bleed 16:9, pillarbox/letterbox otherwise). */
	vid_aspect = (float)st->vid_w / (float)st->vid_h;
	win_aspect = win_w / win_h;
	if (win_aspect >= vid_aspect)
	{
		dst.h = win_h;
		dst.w = win_h * vid_aspect;
		dst.x = (win_w - dst.w) * 0.5f;
		dst.y = 0.0f;
	}
	else
	{
		dst.w = win_w;
		dst.h = win_w / vid_aspect;
		dst.x = 0.0f;
		dst.y = (win_h - dst.h) * 0.5f;
	}

	SDL_SetTextureAlphaMod(st->video_tex, (Uint8)(alpha_mul * 255.0f));
	SDL_RenderTexture(ren, st->video_tex, NULL, &dst);
}
