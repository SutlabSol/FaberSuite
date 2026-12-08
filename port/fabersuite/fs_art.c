#include "fs_art.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char *read_entire_file(const char *path, size_t *out_sz)
{
	FILE *f = fopen(path, "rb");
	long sz;
	unsigned char *buf;
	if (!f) return NULL;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	if (sz <= 0 || sz > 16 * 1024 * 1024L) { fclose(f); return NULL; }
	fseek(f, 0, SEEK_SET);
	buf = (unsigned char *)malloc((size_t)sz);
	if (!buf) { fclose(f); return NULL; }
	if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return NULL; }
	fclose(f);
	if (out_sz) *out_sz = (size_t)sz;
	return buf;
}

static int load_font_slot(struct fs_art_ctx *art, int slot, const char **candidates, int count)
{
	int i;
	for (i = 0; i < count; i++)
	{
		size_t sz = 0;
		unsigned char *buf = read_entire_file(candidates[i], &sz);
		if (buf)
		{
			stbtt_fontinfo *fi = (stbtt_fontinfo *)calloc(1, sizeof(stbtt_fontinfo));
			if (fi && stbtt_InitFont(fi, buf, stbtt_GetFontOffsetForIndex(buf, 0)))
			{
				art->font_buf[slot] = buf;
				art->font_sz[slot] = sz;
				art->font_info[slot] = fi;
				art->font_ready[slot] = 1;
				return 1;
			}
			free(fi);
			free(buf);
		}
	}
	return 0;
}

static unsigned int rgba_pack(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	return ((unsigned int)r) | ((unsigned int)g << 8) | ((unsigned int)b << 16) | ((unsigned int)a << 24);
}

static unsigned char clamp_u8(int v)
{
	if (v < 0) return 0;
	if (v > 255) return 255;
	return (unsigned char)v;
}

static void blend_pixel(unsigned int *pix, int w, int h, int x, int y, unsigned char r, unsigned char g, unsigned char b, float alpha)
{
	unsigned int dst;
	float ia;
	unsigned char dr, dg, db;
	if (x < 0 || y < 0 || x >= w || y >= h || alpha <= 0.001f) return;
	if (alpha > 1.0f) alpha = 1.0f;
	ia = 1.0f - alpha;
	dst = pix[y * w + x];
	dr = (unsigned char)(dst & 0xFFU);
	dg = (unsigned char)((dst >> 8) & 0xFFU);
	db = (unsigned char)((dst >> 16) & 0xFFU);
	pix[y * w + x] = rgba_pack(
		clamp_u8((int)(dr * ia + r * alpha)),
		clamp_u8((int)(dg * ia + g * alpha)),
		clamp_u8((int)(db * ia + b * alpha)),
		255);
}

static void draw_ring(unsigned int *pix, int w, int h, float cx, float cy, float rad, float thick,
	unsigned char r, unsigned char g, unsigned char b, float intensity)
{
	int x0 = (int)(cx - rad - thick - 4), x1 = (int)(cx + rad + thick + 4);
	int y0 = (int)(cy - rad - thick - 4), y1 = (int)(cy + rad + thick + 4);
	int x, y;
	if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
	if (x1 >= w) x1 = w - 1; if (y1 >= h) y1 = h - 1;
	for (y = y0; y <= y1; y++)
	{
		for (x = x0; x <= x1; x++)
		{
			float dx = (float)x - cx, dy = (float)y - cy;
			float d = sqrtf(dx * dx + dy * dy);
			float diff = fabsf(d - rad);
			if (diff < thick)
			{
				float a = (1.0f - diff / thick) * intensity;
				blend_pixel(pix, w, h, x, y, r, g, b, a);
			}
		}
	}
}

static void draw_line_glow(unsigned int *pix, int w, int h, float x0, float y0, float x1, float y1, float thick,
	unsigned char r, unsigned char g, unsigned char b, float intensity)
{
	int steps = (int)(fabsf(x1 - x0) + fabsf(y1 - y0)) + 1;
	int s;
	if (steps < 1) steps = 1;
	for (s = 0; s <= steps; s++)
	{
		float t = (float)s / (float)steps;
		float px = x0 + (x1 - x0) * t;
		float py = y0 + (y1 - y0) * t;
		int ix, iy, ir = (int)thick + 1;
		for (iy = -ir; iy <= ir; iy++)
		{
			for (ix = -ir; ix <= ir; ix++)
			{
				float dd = sqrtf((float)(ix * ix + iy * iy));
				if (dd <= thick)
					blend_pixel(pix, w, h, (int)px + ix, (int)py + iy, r, g, b, (1.0f - dd / thick) * intensity);
			}
		}
	}
}

static SDL_Texture *build_bg_texture(SDL_Renderer *ren)
{
	const int W = 640, H = 360;
	unsigned int *pix = (unsigned int *)malloc((size_t)W * (size_t)H * 4);
	SDL_Texture *tex;
	int x, y;
	if (!pix) return NULL;
	for (y = 0; y < H; y++)
	{
		float fy = (float)y / (float)H;
		for (x = 0; x < W; x++)
		{
			float fx = (float)x / (float)W;
			float dx = fx - 0.5f, dy = fy - 0.35f;
			float rad = sqrtf(dx * dx + dy * dy);
			float glow = rad < 0.7f ? (1.0f - rad / 0.7f) : 0.0f;
			int r = (int)(7.0f + glow * 14.0f + (fx < 0.3f ? (0.3f - fx) * 18.0f : 0.0f));
			int g = (int)(11.0f + glow * 20.0f);
			int b = (int)(18.0f + glow * 34.0f + (fx > 0.7f ? (fx - 0.7f) * 26.0f : 0.0f));
			/* Subtle Forerunner panel grid */
			if ((x % 40 == 0 && y % 4 == 0) || (y % 40 == 0 && x % 4 == 0))
			{
				r += 5; g += 8; b += 13;
			}
			pix[y * W + x] = rgba_pack(clamp_u8(r), clamp_u8(g), clamp_u8(b), 255);
		}
	}
	/* Giant subtle Halo ring arc in background */
	draw_ring(pix, W, H, W * 0.78f, H * 0.58f, 220.0f, 18.0f, 56, 189, 248, 0.08f);
	draw_ring(pix, W, H, W * 0.14f, H * 0.18f, 160.0f, 14.0f, 245, 166, 35, 0.07f);

	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, W, H);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, W * 4);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

static SDL_Texture *build_edition_art(SDL_Renderer *ren, int ed_idx)
{
	const int W = 480, H = 270;
	unsigned int *pix = (unsigned int *)malloc((size_t)W * (size_t)H * 4);
	SDL_Texture *tex;
	int x, y;
	unsigned char ar, ag, ab;
	if (!pix) return NULL;
	fs_art_edition_accent(ed_idx, &ar, &ag, &ab);

	for (y = 0; y < H; y++)
	{
		float fy = (float)y / (float)H;
		for (x = 0; x < W; x++)
		{
			float fx = (float)x / (float)W;
			float d = sqrtf((fx - 0.52f) * (fx - 0.52f) + (fy - 0.44f) * (fy - 0.44f));
			float spot = d < 0.65f ? (1.0f - d / 0.65f) : 0.0f;
			int r = 10 + (int)(ar * spot * 0.28f);
			int g = 14 + (int)(ag * spot * 0.28f);
			int b = 22 + (int)(ab * spot * 0.28f);
			if (y % 4 == 0) { r -= 1; g -= 1; b -= 1; }
			pix[y * W + x] = rgba_pack(clamp_u8(r), clamp_u8(g), clamp_u8(b), 255);
		}
	}

	switch (ed_idx)
	{
	case FS_ED_FABERCE:
		/* Custom Forerunner obsidian pillars + amber/cyan conduits + hex core */
		for (x = 34; x < 78; x++)
			for (y = 18; y < H - 18; y++)
				blend_pixel(pix, W, H, x, y, 22, 30, 44, 0.85f);
		for (x = W - 78; x < W - 34; x++)
			for (y = 18; y < H - 18; y++)
				blend_pixel(pix, W, H, x, y, 22, 30, 44, 0.85f);
		draw_line_glow(pix, W, H, 88, 36, 195, 135, 3.0f, 56, 189, 248, 0.72f);
		draw_line_glow(pix, W, H, 88, H - 36, 195, 135, 3.0f, 245, 166, 35, 0.80f);
		draw_line_glow(pix, W, H, W - 88, 36, 285, 135, 3.0f, 56, 189, 248, 0.72f);
		draw_line_glow(pix, W, H, W - 88, H - 36, 285, 135, 3.0f, 245, 166, 35, 0.80f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 64.0f, 9.0f, 245, 166, 35, 0.85f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 44.0f, 4.5f, 56, 189, 248, 0.90f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 22.0f, 3.5f, 255, 224, 150, 0.85f);
		break;

	case FS_ED_XBOX:
		/* Classic 2001 Emerald X-Ring & Tilted Halo */
		draw_line_glow(pix, W, H, W * 0.34f, H * 0.20f, W * 0.66f, H * 0.80f, 10.0f, 34, 197, 94, 0.72f);
		draw_line_glow(pix, W, H, W * 0.66f, H * 0.20f, W * 0.34f, H * 0.80f, 10.0f, 34, 197, 94, 0.72f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 76.0f, 7.0f, 134, 239, 172, 0.70f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 52.0f, 3.0f, 34, 197, 94, 0.55f);
		break;

	case FS_ED_OPENFORGE:
		/* Blueprint grid + XYZ transform gizmo */
		for (x = 0; x < W; x += 24)
			draw_line_glow(pix, W, H, (float)x, 0, (float)x, (float)H, 1.2f, 14, 165, 233, 0.22f);
		for (y = 0; y < H; y += 24)
			draw_line_glow(pix, W, H, 0, (float)y, (float)W, (float)y, 1.2f, 14, 165, 233, 0.22f);
		draw_line_glow(pix, W, H, 240, 148, 240, 52, 4.5f, 56, 189, 248, 0.90f);
		draw_line_glow(pix, W, H, 240, 148, 326, 190, 4.5f, 249, 115, 22, 0.90f);
		draw_line_glow(pix, W, H, 240, 148, 154, 190, 4.5f, 34, 197, 94, 0.90f);
		draw_ring(pix, W, H, 240, 148, 42.0f, 3.5f, 224, 242, 254, 0.65f);
		break;

	case FS_ED_SPV3:
		/* Slipspace Violet Energy Pillar + Hexagonal Shield */
		draw_line_glow(pix, W, H, W * 0.5f, 10.0f, W * 0.5f, (float)H - 10.0f, 16.0f, 139, 92, 246, 0.72f);
		draw_line_glow(pix, W, H, W * 0.5f, 10.0f, W * 0.5f, (float)H - 10.0f, 5.0f, 221, 214, 254, 0.85f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 70.0f, 6.0f, 167, 139, 250, 0.65f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 94.0f, 3.0f, 99, 102, 241, 0.45f);
		break;

	case FS_ED_STUBBS:
		/* Punchbowl Skyline + Retro Neon Teal/Lime Glow */
		draw_ring(pix, W, H, W * 0.5f, H * 0.55f, 78.0f, 12.0f, 20, 184, 166, 0.45f);
		for (x = 40; x < W - 40; x += 38)
		{
			int bh = 55 + ((x * 37) % 85);
			int bx;
			for (bx = x; bx < x + 28 && bx < W; bx++)
				for (y = H - bh; y < H - 16; y++)
					blend_pixel(pix, W, H, bx, y, 12, 28, 32, 0.9f);
		}
		draw_line_glow(pix, W, H, 24, H - 18.0f, W - 24.0f, H - 18.0f, 4.0f, 132, 204, 22, 0.85f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.38f, 34.0f, 4.0f, 132, 204, 22, 0.80f);
		break;

	case FS_ED_OPENCE:
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 68.0f, 8.0f, 148, 163, 184, 0.80f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 52.0f, 3.0f, 56, 189, 248, 0.85f);
		draw_line_glow(pix, W, H, 40, H * 0.5f, W * 0.34f, H * 0.5f, 3.0f, 148, 163, 184, 0.60f);
		draw_line_glow(pix, W, H, W * 0.66f, H * 0.5f, W - 40.0f, H * 0.5f, 3.0f, 148, 163, 184, 0.60f);
		break;

	case FS_ED_CONTENT_EVOLVED:
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 68.0f, 8.0f, 249, 115, 22, 0.78f);
		draw_line_glow(pix, W, H, W * 0.30f, H * 0.25f, W * 0.70f, H * 0.25f, 3.5f, 251, 146, 60, 0.75f);
		draw_line_glow(pix, W, H, W * 0.30f, H * 0.75f, W * 0.70f, H * 0.75f, 3.5f, 251, 146, 60, 0.75f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 32.0f, 4.0f, 253, 186, 116, 0.85f);
		break;

	case FS_ED_CHUPATHINGY:
	default:
		draw_line_glow(pix, W, H, 28, H * 0.65f, W - 28.0f, H * 0.65f, 4.5f, 234, 179, 8, 0.80f);
		draw_line_glow(pix, W, H, 28, H * 0.75f, W - 28.0f, H * 0.75f, 2.5f, 163, 230, 53, 0.65f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.44f, 54.0f, 7.0f, 234, 179, 8, 0.85f);
		break;
	}

	/* Top accent rim inside artwork */
	draw_line_glow(pix, W, H, 0, 2, (float)W, 2, 2.5f, ar, ag, ab, 0.85f);

	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, W, H);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, W * 4);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

int fs_art_init(struct fs_art_ctx *art, SDL_Renderer *renderer, const char *suite_root)
{
	char p_reg[4][600], p_bold[4][600];
	const char *reg_cands[4];
	const char *bold_cands[4];
	int i;

	if (!art || !renderer) return 0;
	memset(art, 0, sizeof(*art));
	art->renderer = renderer;

	snprintf(p_reg[0], sizeof(p_reg[0]), "%s\\Faber_data\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[1], sizeof(p_reg[1]), "%s\\port\\assets\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[2], sizeof(p_reg[2]), "%s\\Faber_data\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_reg[3], sizeof(p_reg[3]), "C:\\Windows\\Fonts\\segoeui.ttf");
	for (i = 0; i < 4; i++) reg_cands[i] = p_reg[i];

	snprintf(p_bold[0], sizeof(p_bold[0]), "%s\\Faber_data\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[1], sizeof(p_bold[1]), "%s\\port\\assets\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[2], sizeof(p_bold[2]), "%s\\Faber_data\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_bold[3], sizeof(p_bold[3]), "C:\\Windows\\Fonts\\segoeuib.ttf");
	for (i = 0; i < 4; i++) bold_cands[i] = p_bold[i];

	load_font_slot(art, FS_FONT_REGULAR, reg_cands, 4);
	load_font_slot(art, FS_FONT_BOLD, bold_cands, 4);

	art->bg_tex = build_bg_texture(renderer);
	for (i = 0; i < FS_EDITION_COUNT; i++)
		art->card_art[i] = build_edition_art(renderer, i);

	return 1;
}

void fs_art_shutdown(struct fs_art_ctx *art)
{
	int i;
	if (!art) return;
	for (i = 0; i < FS_TEXT_CACHE_CAP; i++)
	{
		if (art->text_cache[i].tex) SDL_DestroyTexture(art->text_cache[i].tex);
	}
	if (art->bg_tex) SDL_DestroyTexture(art->bg_tex);
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (art->card_art[i]) SDL_DestroyTexture(art->card_art[i]);
	}
	for (i = 0; i < 2; i++)
	{
		free(art->font_info[i]);
		free(art->font_buf[i]);
	}
	memset(art, 0, sizeof(*art));
}

void fs_art_begin_frame(struct fs_art_ctx *art)
{
	if (art) art->frame_tick++;
}

static unsigned long long hash_text_key(const char *s, int font_id, int px_size)
{
	unsigned long long h = 14695981039346656037ULL;
	const unsigned char *p = (const unsigned char *)s;
	h ^= (unsigned long long)(font_id + 17) * 1099511628211ULL;
	h ^= (unsigned long long)(px_size + 31) * 1099511628211ULL;
	while (*p)
	{
		h ^= *p++;
		h *= 1099511628211ULL;
	}
	return h;
}

static struct fs_text_cache_entry *get_or_rasterize_text(struct fs_art_ctx *art, int font_id, int px_size, const char *text)
{
	stbtt_fontinfo *fi;
	unsigned long long h;
	int i, empty = -1, lru = 0;
	unsigned long oldest = 0xFFFFFFFFUL;
	float scale;
	int ascent, descent, line_gap;
	int total_w = 0, total_h;
	unsigned char *alpha_buf;
	unsigned int *rgba;
	SDL_Texture *tex;
	const unsigned char *p;
	int pen_x = 0, baseline;

	if (!art || !text || !text[0]) return NULL;
	if (font_id < 0 || font_id > 1) font_id = FS_FONT_REGULAR;
	if (!art->font_ready[font_id]) font_id = art->font_ready[0] ? 0 : 1;
	if (!art->font_ready[font_id]) return NULL;
	fi = (stbtt_fontinfo *)art->font_info[font_id];

	h = hash_text_key(text, font_id, px_size);
	for (i = 0; i < FS_TEXT_CACHE_CAP; i++)
	{
		struct fs_text_cache_entry *e = &art->text_cache[i];
		if (e->tex && e->hash == h && e->font_id == font_id && e->px_size == px_size &&
			strncmp(e->text, text, sizeof(e->text) - 1) == 0)
		{
			e->last_used = art->frame_tick;
			return e;
		}
		if (!e->tex && empty < 0) empty = i;
		if (e->tex && e->last_used < oldest) { oldest = e->last_used; lru = i; }
	}

	scale = stbtt_ScaleForPixelHeight(fi, (float)px_size);
	stbtt_GetFontVMetrics(fi, &ascent, &descent, &line_gap);
	baseline = (int)(ascent * scale + 0.5f);
	total_h = (int)((ascent - descent) * scale + 4.0f);
	if (total_h < px_size + 2) total_h = px_size + 2;

	p = (const unsigned char *)text;
	while (*p)
	{
		int adv = 0, lsb = 0;
		stbtt_GetCodepointHMetrics(fi, *p, &adv, &lsb);
		total_w += (int)(adv * scale + 0.5f);
		if (p[1]) total_w += (int)(stbtt_GetCodepointKernAdvance(fi, p[0], p[1]) * scale);
		p++;
	}
	total_w += 6;
	if (total_w < 4) total_w = 4;
	if (total_w > 2048) total_w = 2048;

	alpha_buf = (unsigned char *)calloc((size_t)total_w * (size_t)total_h, 1);
	rgba = (unsigned int *)malloc((size_t)total_w * (size_t)total_h * 4);
	if (!alpha_buf || !rgba) { free(alpha_buf); free(rgba); return NULL; }

	p = (const unsigned char *)text;
	pen_x = 1;
	while (*p)
	{
		int adv = 0, lsb = 0, x0, y0, x1, y1, gw, gh, gx, gy;
		stbtt_GetCodepointHMetrics(fi, *p, &adv, &lsb);
		stbtt_GetCodepointBitmapBox(fi, *p, scale, scale, &x0, &y0, &x1, &y1);
		gw = x1 - x0;
		gh = y1 - y0;
		if (gw > 0 && gh > 0)
		{
			unsigned char *gbuf = (unsigned char *)calloc((size_t)gw * (size_t)gh, 1);
			if (gbuf)
			{
				stbtt_MakeCodepointBitmap(fi, gbuf, gw, gh, gw, scale, scale, *p);
				for (gy = 0; gy < gh; gy++)
				{
					int dy = baseline + y0 + gy;
					if (dy < 0 || dy >= total_h) continue;
					for (gx = 0; gx < gw; gx++)
					{
						int dx = pen_x + x0 + gx;
						if (dx < 0 || dx >= total_w) continue;
						unsigned char v = gbuf[gy * gw + gx];
						if (v > alpha_buf[dy * total_w + dx])
							alpha_buf[dy * total_w + dx] = v;
					}
				}
				free(gbuf);
			}
		}
		pen_x += (int)(adv * scale + 0.5f);
		if (p[1]) pen_x += (int)(stbtt_GetCodepointKernAdvance(fi, p[0], p[1]) * scale);
		p++;
	}

	{
		size_t n = (size_t)total_w * (size_t)total_h, idx;
		for (idx = 0; idx < n; idx++)
		{
			unsigned char a = alpha_buf[idx];
			rgba[idx] = 0x00FFFFFFU | ((unsigned int)a << 24);
		}
	}

	tex = SDL_CreateTexture(art->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, total_w, total_h);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, rgba, total_w * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(alpha_buf);
	free(rgba);
	if (!tex) return NULL;

	i = (empty >= 0) ? empty : lru;
	if (art->text_cache[i].tex) SDL_DestroyTexture(art->text_cache[i].tex);
	art->text_cache[i].hash = h;
	art->text_cache[i].font_id = font_id;
	art->text_cache[i].px_size = px_size;
	art->text_cache[i].tex = tex;
	art->text_cache[i].w = total_w;
	art->text_cache[i].h = total_h;
	art->text_cache[i].last_used = art->frame_tick;
	snprintf(art->text_cache[i].text, sizeof(art->text_cache[i].text), "%s", text);
	return &art->text_cache[i];
}

int fs_art_measure_text(struct fs_art_ctx *art, int font_id, int px_size, const char *text)
{
	struct fs_text_cache_entry *e = get_or_rasterize_text(art, font_id, px_size, text);
	return e ? e->w : 0;
}

void fs_art_draw_text(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float x,
	float y,
	int px_size,
	unsigned char r,
	unsigned char g,
	unsigned char b,
	unsigned char a,
	float max_w)
{
	struct fs_text_cache_entry *e;
	SDL_FRect src, dst;
	char clipped[160];
	const char *use_text = text;

	if (!art || !art->renderer || !text || !text[0]) return;
	if (strlen(text) >= sizeof(clipped))
	{
		memcpy(clipped, text, sizeof(clipped) - 4);
		strcpy(clipped + sizeof(clipped) - 4, "...");
		use_text = clipped;
	}
	e = get_or_rasterize_text(art, font_id, px_size, use_text);
	if (!e || !e->tex) return;

	if (max_w > 12.0f && (float)e->w > max_w)
	{
		size_t len = strlen(use_text);
		snprintf(clipped, sizeof(clipped), "%s", use_text);
		while (len > 4)
		{
			len--;
			strcpy(clipped + len, "...");
			e = get_or_rasterize_text(art, font_id, px_size, clipped);
			if (!e || (float)e->w <= max_w) break;
		}
		if (!e || !e->tex) return;
	}

	src.x = 0.0f; src.y = 0.0f;
	src.w = (max_w > 0.0f && (float)e->w > max_w) ? max_w : (float)e->w;
	src.h = (float)e->h;
	dst.x = x; dst.y = y;
	dst.w = src.w; dst.h = src.h;

	SDL_SetTextureColorMod(e->tex, r, g, b);
	SDL_SetTextureAlphaMod(e->tex, a);
	SDL_RenderTexture(art->renderer, e->tex, &src, &dst);
}

void fs_art_fill_rect(SDL_Renderer *ren, float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	SDL_FRect rc = { x, y, w, h };
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(ren, r, g, b, a);
	SDL_RenderFillRect(ren, &rc);
}

void fs_art_draw_rect(SDL_Renderer *ren, float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	SDL_FRect rc = { x, y, w, h };
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(ren, r, g, b, a);
	SDL_RenderRect(ren, &rc);
}

void fs_art_draw_panel(
	SDL_Renderer *ren,
	float x, float y, float w, float h,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow)
{
	if (glow)
	{
		fs_art_draw_rect(ren, x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, br_r, br_g, br_b, (unsigned char)(br_a / 3));
		fs_art_draw_rect(ren, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, br_r, br_g, br_b, (unsigned char)(br_a / 2));
	}
	fs_art_fill_rect(ren, x, y, w, h, bg_r, bg_g, bg_b, bg_a);
	fs_art_draw_rect(ren, x, y, w, h, br_r, br_g, br_b, br_a);
}

void fs_art_edition_accent(int edition_idx, unsigned char *r, unsigned char *g, unsigned char *b)
{
	switch (edition_idx)
	{
	case FS_ED_XBOX:            *r = 34;  *g = 197; *b = 94;  break; /* Emerald */
	case FS_ED_FABERCE:         *r = 245; *g = 166; *b = 35;  break; /* Amber-Gold */
	case FS_ED_OPENFORGE:       *r = 56;  *g = 189; *b = 248; break; /* Blueprint Cyan */
	case FS_ED_SPV3:            *r = 167; *g = 139; *b = 250; break; /* Violet Slipspace */
	case FS_ED_STUBBS:          *r = 20;  *g = 184; *b = 166; break; /* Neon Teal */
	case FS_ED_OPENCE:          *r = 148; *g = 163; *b = 184; break; /* Gunmetal Steel */
	case FS_ED_CONTENT_EVOLVED: *r = 249; *g = 115; *b = 22;  break; /* Evolved Flame */
	case FS_ED_CHUPATHINGY:     *r = 234; *g = 179; *b = 8;   break; /* Puma Gold */
	default:                    *r = 56;  *g = 189; *b = 248; break;
	}
}

int fs_art_button(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const char *label,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size)
{
	int tw;
	float tx, ty;
	unsigned char bg_r = active ? acc_r : (hovered ? 32 : 16);
	unsigned char bg_g = active ? acc_g : (hovered ? 44 : 23);
	unsigned char bg_b = active ? acc_b : (hovered ? 62 : 36);
	unsigned char bg_a = active ? 235 : 225;
	unsigned char txt_r = active ? 10 : 236;
	unsigned char txt_g = active ? 14 : 242;
	unsigned char txt_b = active ? 22 : 250;

	fs_art_draw_panel(
		art->renderer, x, y, w, h,
		bg_r, bg_g, bg_b, bg_a,
		(hovered || active) ? acc_r : 60,
		(hovered || active) ? acc_g : 82,
		(hovered || active) ? acc_b : 112,
		(hovered || active) ? 230 : 180,
		hovered || active);

	tw = fs_art_measure_text(art, active ? FS_FONT_BOLD : FS_FONT_REGULAR, px_size, label);
	tx = x + (w - (float)tw) * 0.5f;
	if (tx < x + 6.0f) tx = x + 6.0f;
	ty = y + (h - (float)px_size) * 0.5f - 2.0f;
	fs_art_draw_text(art, active ? FS_FONT_BOLD : FS_FONT_REGULAR, label, tx, ty, px_size, txt_r, txt_g, txt_b, 255, w - 10.0f);
	return 1;
}
