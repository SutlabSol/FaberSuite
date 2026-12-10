#include "fs_art.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windows.h>
#include <wincodec.h>
#endif

static const struct fs_theme_palette k_theme_palettes[FS_THEME_COUNT] = {
	/* FS_THEME_HALO_CE: Iconic 2001 Combat Evolved cobalt sapphire glass & bright cyan HUD */
	{
		"HALO CE CLASSIC", "HALO CE",
		 3, 13, 34,     /* bg */
		 5, 22, 52,     /* chrome */
		 7, 29, 64,     /* panel */
		12, 42, 86,     /* surf */
		58, 140, 218,   /* border */
		74, 192, 255,   /* pri */
		166, 234, 255,  /* sec */
		242, 250, 255,  /* txt */
		160, 206, 244,  /* mut */
		18, 176, 204
	},
	/* FS_THEME_FORERUNNER: Obsidian deep-space slate + cyan/amber */
	{
		"FORERUNNER ABYSS", "ABYSS",
		 6, 10, 18,
		 8, 13, 24,
		12, 18, 32,
		16, 24, 40,
		52, 72, 104,
		56, 189, 248,
		245, 166, 35,
		246, 250, 255,
		165, 184, 210,
		10, 170, 200
	},
	/* FS_THEME_UNSC: Pillar of Autumn armored olive-slate + HUD emerald & Mk.V gold */
	{
		"UNSC AUTUMN", "UNSC",
		 8, 14, 10,
		11, 20, 14,
		15, 27, 19,
		20, 36, 26,
		62, 104, 76,
		74, 222, 128,
		251, 191, 36,
		240, 252, 244,
		154, 194, 168,
		16, 182, 208
	},
	/* FS_THEME_COVENANT: High Charity royal indigo + plasma violet & energy-sword cyan */
	{
		"COVENANT PLASMA", "COVENANT",
		12,  7, 24,
		17, 10, 34,
		24, 14, 48,
		34, 20, 66,
		102, 68, 158,
		192, 132, 252,
		56, 189, 248,
		248, 244, 255,
		184, 166, 218,
		16, 186, 210
	},
	/* FS_THEME_CARTOGRAPHER: Silent Cartographer lagoon teal + turquoise & Forerunner gold */
	{
		"CARTOGRAPHER", "RING",
		 5, 18, 22,
		 7, 25, 31,
		10, 34, 42,
		15, 46, 56,
		52, 118, 132,
		45, 212, 191,
		245, 158, 11,
		240, 253, 252,
		156, 204, 206,
		13, 178, 204
	}
};

const struct fs_theme_palette *fs_art_theme_palette_by_id(int theme_id)
{
	if (theme_id < 0 || theme_id >= FS_THEME_COUNT)
		theme_id = FS_THEME_HALO_CE;
	return &k_theme_palettes[theme_id];
}

void fs_art_set_theme(struct fs_art_ctx *art, int theme_id)
{
	if (!art) return;
	if (theme_id < 0 || theme_id >= FS_THEME_COUNT)
		theme_id = FS_THEME_HALO_CE;
	art->theme_id = theme_id;
	art->theme = k_theme_palettes[theme_id];
}

void fs_art_apply_custom_palette(struct fs_art_ctx *art, const struct fs_theme_palette *pal)
{
	if (!art || !pal) return;
	art->theme = *pal;
}

void fs_art_clear_text_cache(struct fs_art_ctx *art)
{
	int i;
	if (!art) return;
	for (i = 0; i < FS_TEXT_CACHE_CAP; i++)
	{
		if (art->text_cache[i].tex)
			SDL_DestroyTexture(art->text_cache[i].tex);
		memset(&art->text_cache[i], 0, sizeof(art->text_cache[i]));
	}
}

void fs_art_override_fonts(struct fs_art_ctx *art, void *const info[3], const int ready[3])
{
	int i, changed = 0;
	if (!art) return;
	for (i = 0; i < 3; i++)
	{
		void *want_info = (info && ready && ready[i] && info[i]) ? info[i] : art->base_font_info[i];
		int want_ready = (info && ready && ready[i] && info[i]) ? 1 : art->base_font_ready[i];
		if (art->font_info[i] != want_info || art->font_ready[i] != want_ready)
			changed = 1;
		art->font_info[i] = want_info;
		art->font_ready[i] = want_ready;
	}
	if (changed)
		fs_art_clear_text_cache(art);
}

void fs_art_restore_fonts(struct fs_art_ctx *art)
{
	int i, changed = 0;
	if (!art) return;
	for (i = 0; i < 3; i++)
	{
		if (art->font_info[i] != art->base_font_info[i] || art->font_ready[i] != art->base_font_ready[i])
			changed = 1;
		art->font_info[i] = art->base_font_info[i];
		art->font_ready[i] = art->base_font_ready[i];
	}
	if (changed)
		fs_art_clear_text_cache(art);
}

const struct fs_theme_palette *fs_art_get_theme(const struct fs_art_ctx *art)
{
	if (!art) return &k_theme_palettes[FS_THEME_HALO_CE];
	return &art->theme;
}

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

static float sdf_rounded_box(float px, float py, float cx, float cy, float hx, float hy, float r)
{
	float dx = fabsf(px - cx) - (hx - r);
	float dy = fabsf(py - cy) - (hy - r);
	float mx = dx > 0.0f ? dx : 0.0f;
	float my = dy > 0.0f ? dy : 0.0f;
	float outside = sqrtf(mx * mx + my * my);
	float inside = dx > dy ? dx : dy;
	if (inside > 0.0f) inside = 0.0f;
	return outside + inside - r;
}

static SDL_Texture *build_sdf_round_fill(SDL_Renderer *ren)
{
	const int S = 128;
	const float R = 40.0f;
	unsigned int *pix = (unsigned int *)malloc((size_t)S * (size_t)S * 4u);
	SDL_Texture *tex;
	int x, y;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float d = sdf_rounded_box((float)x + 0.5f, (float)y + 0.5f, S * 0.5f, S * 0.5f, S * 0.5f - 2.0f, S * 0.5f - 2.0f, R);
			float a = 0.75f - d;
			unsigned char ua;
			if (a < 0.0f) a = 0.0f;
			if (a > 1.0f) a = 1.0f;
			ua = (unsigned char)(a * 255.0f + 0.5f);
			pix[y * S + x] = rgba_pack(255, 255, 255, ua);
		}
	}
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, S, S);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, S * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

static SDL_Texture *build_sdf_round_stroke(SDL_Renderer *ren)
{
	const int S = 128;
	const float R = 40.0f;
	unsigned int *pix = (unsigned int *)malloc((size_t)S * (size_t)S * 4u);
	SDL_Texture *tex;
	int x, y;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float d = sdf_rounded_box((float)x + 0.5f, (float)y + 0.5f, S * 0.5f, S * 0.5f, S * 0.5f - 2.5f, S * 0.5f - 2.5f, R);
			float a = 1.25f - fabsf(d);
			unsigned char ua;
			if (a < 0.0f) a = 0.0f;
			if (a > 1.0f) a = 1.0f;
			ua = (unsigned char)(a * 255.0f + 0.5f);
			pix[y * S + x] = rgba_pack(255, 255, 255, ua);
		}
	}
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, S, S);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, S * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

static SDL_Texture *build_sdf_round_shadow(SDL_Renderer *ren)
{
	const int S = 128;
	const float MARGIN = 24.0f;
	const float R = 26.0f;
	unsigned int *pix = (unsigned int *)malloc((size_t)S * (size_t)S * 4u);
	SDL_Texture *tex;
	int x, y;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float d = sdf_rounded_box((float)x + 0.5f, (float)y + 0.5f, S * 0.5f, S * 0.5f, S * 0.5f - MARGIN, S * 0.5f - MARGIN, R);
			float a = 0.0f;
			if (d <= 0.0f)
			{
				a = 0.92f;
			}
			else if (d < MARGIN)
			{
				float t = 1.0f - d / MARGIN;
				a = t * t * 0.92f;
			}
			pix[y * S + x] = rgba_pack(255, 255, 255, clamp_u8((int)(a * 255.0f + 0.5f)));
		}
	}
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, S, S);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, S * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

unsigned char *fs_art_load_image_rgba(const char *path, int *out_w, int *out_h)
{
#ifdef _WIN32
	IWICImagingFactory *factory = NULL;
	IWICBitmapDecoder *decoder = NULL;
	IWICBitmapFrameDecode *frame = NULL;
	IWICFormatConverter *conv = NULL;
	WCHAR wpath[600];
	UINT w = 0, h = 0;
	unsigned char *rgba = NULL;
	HRESULT hr;

	if (out_w) *out_w = 0;
	if (out_h) *out_h = 0;
	if (!path || !path[0]) return NULL;
	if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) return NULL;
	if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 600) <= 0) return NULL;

	hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (LPVOID *)&factory);
	if (FAILED(hr) || !factory) goto cleanup;

	hr = IWICImagingFactory_CreateDecoderFromFilename(factory, wpath, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
	if (FAILED(hr) || !decoder) goto cleanup;

	hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
	if (FAILED(hr) || !frame) goto cleanup;

	hr = IWICImagingFactory_CreateFormatConverter(factory, &conv);
	if (FAILED(hr) || !conv) goto cleanup;

	hr = IWICFormatConverter_Initialize(conv, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppRGBA,
		WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
	if (FAILED(hr)) goto cleanup;

	hr = IWICBitmapSource_GetSize((IWICBitmapSource *)conv, &w, &h);
	if (FAILED(hr) || w == 0 || h == 0 || w > 4096 || h > 4096) goto cleanup;

	rgba = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
	if (!rgba) goto cleanup;

	hr = IWICBitmapSource_CopyPixels((IWICBitmapSource *)conv, NULL, w * 4u, w * h * 4u, rgba);
	if (FAILED(hr))
	{
		free(rgba);
		rgba = NULL;
		goto cleanup;
	}
	if (out_w) *out_w = (int)w;
	if (out_h) *out_h = (int)h;

cleanup:
	if (conv) IWICFormatConverter_Release(conv);
	if (frame) IWICBitmapFrameDecode_Release(frame);
	if (decoder) IWICBitmapDecoder_Release(decoder);
	if (factory) IWICImagingFactory_Release(factory);
	return rgba;
#else
	(void)path;
	if (out_w) *out_w = 0;
	if (out_h) *out_h = 0;
	return NULL;
#endif
}

static SDL_Texture *load_wic_texture_file(SDL_Renderer *ren, const char *path)
{
	int w = 0, h = 0;
	unsigned char *rgba;
	SDL_Texture *tex = NULL;

	if (!ren || !path || !path[0]) return NULL;
	rgba = fs_art_load_image_rgba(path, &w, &h);
	if (!rgba || w <= 0 || h <= 0) { free(rgba); return NULL; }

	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, rgba, w * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(rgba);
	return tex;
}

static SDL_Texture *load_suite_art_asset(SDL_Renderer *ren, const char *suite_root, const char *filename)
{
	char p[600];
	SDL_Texture *t = NULL;
	if (suite_root && suite_root[0])
	{
		snprintf(p, sizeof(p), "%s\\Suite\\HubAssets\\art\\%s", suite_root, filename);
		t = load_wic_texture_file(ren, p);
		if (t) return t;
		snprintf(p, sizeof(p), "%s\\Suite\\FaberCE\\Faber_data\\suite_art\\%s", suite_root, filename);
		t = load_wic_texture_file(ren, p);
		if (t) return t;
		snprintf(p, sizeof(p), "%s\\Faber_data\\suite_art\\%s", suite_root, filename);
		t = load_wic_texture_file(ren, p);
		if (t) return t;
		snprintf(p, sizeof(p), "%s\\port\\fabersuite\\art\\%s", suite_root, filename);
		t = load_wic_texture_file(ren, p);
		if (t) return t;
	}
	return NULL;
}

int fs_art_init(struct fs_art_ctx *art, SDL_Renderer *renderer, const char *suite_root)
{
	static const char *const k_card_art_files[FS_EDITION_COUNT] = {
		"card_xbox.jpg",
		"card_faberce.jpg",
		"card_openforge.jpg",
		"card_spv3.jpg",
		"card_stubbs.jpg",
		"card_opence.jpg",
		"card_content_evolved.jpg",
		"card_chupathingy.jpg",
		"card_mantlecs.jpg"
	};
	static const char *const k_preset_files[6] = {
		"presets\\preset_forerunner.jpg",
		"presets\\preset_fantasy.jpg",
		"presets\\preset_modern_city.jpg",
		"presets\\preset_castle.jpg",
		"presets\\preset_landscape.jpg",
		"presets\\preset_space.jpg"
	};
	char p_reg[7][600], p_bold[7][600], p_halo[6][600];
	const char *reg_cands[7];
	const char *bold_cands[7];
	const char *halo_cands[6];
	int i;

	if (!art || !renderer) return 0;
	memset(art, 0, sizeof(*art));
	art->renderer = renderer;
	fs_art_set_theme(art, FS_THEME_HALO_CE);

#ifdef _WIN32
	{
		HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
		if (SUCCEEDED(hr)) art->com_initialized = 1;
	}
#endif

	snprintf(p_reg[0], sizeof(p_reg[0]), "%s\\Suite\\HubAssets\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[1], sizeof(p_reg[1]), "%s\\Suite\\FaberCore\\Faber_data\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[2], sizeof(p_reg[2]), "%s\\Suite\\FaberCE\\Faber_data\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[3], sizeof(p_reg[3]), "%s\\Faber_data\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[4], sizeof(p_reg[4]), "%s\\port\\assets\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_reg[5], sizeof(p_reg[5]), "%s\\Suite\\HubAssets\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_reg[6], sizeof(p_reg[6]), "C:\\Windows\\Fonts\\segoeui.ttf");
	for (i = 0; i < 7; i++) reg_cands[i] = p_reg[i];

	snprintf(p_bold[0], sizeof(p_bold[0]), "%s\\Suite\\HubAssets\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[1], sizeof(p_bold[1]), "%s\\Suite\\FaberCore\\Faber_data\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[2], sizeof(p_bold[2]), "%s\\Suite\\FaberCE\\Faber_data\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[3], sizeof(p_bold[3]), "%s\\Faber_data\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[4], sizeof(p_bold[4]), "%s\\port\\assets\\fonts\\Overpass-900.ttf", suite_root);
	snprintf(p_bold[5], sizeof(p_bold[5]), "%s\\Suite\\HubAssets\\fonts\\Overpass-750.ttf", suite_root);
	snprintf(p_bold[6], sizeof(p_bold[6]), "C:\\Windows\\Fonts\\segoeuib.ttf");
	for (i = 0; i < 7; i++) bold_cands[i] = p_bold[i];

	snprintf(p_halo[0], sizeof(p_halo[0]), "%s\\Suite\\HubAssets\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_halo[1], sizeof(p_halo[1]), "%s\\Suite\\FaberCore\\Faber_data\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_halo[2], sizeof(p_halo[2]), "%s\\Suite\\FaberCE\\Faber_data\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_halo[3], sizeof(p_halo[3]), "%s\\Faber_data\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_halo[4], sizeof(p_halo[4]), "%s\\port\\assets\\fonts\\OpenCE-Regular.ttf", suite_root);
	snprintf(p_halo[5], sizeof(p_halo[5]), "C:\\Windows\\Fonts\\segoeuib.ttf");
	for (i = 0; i < 6; i++) halo_cands[i] = p_halo[i];

	load_font_slot(art, FS_FONT_REGULAR, reg_cands, 7);
	load_font_slot(art, FS_FONT_BOLD, bold_cands, 7);
	load_font_slot(art, FS_FONT_HALO, halo_cands, 6);

	art->round_fill_tex = build_sdf_round_fill(renderer);
	art->round_stroke_tex = build_sdf_round_stroke(renderer);
	art->round_shadow_tex = build_sdf_round_shadow(renderer);

	art->bg_tex = load_suite_art_asset(renderer, suite_root, "bg_forerunner.jpg");
	if (!art->bg_tex) art->bg_tex = build_bg_texture(renderer);
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		art->card_art[i] = load_suite_art_asset(renderer, suite_root, k_card_art_files[i]);
		if (!art->card_art[i]) art->card_art[i] = build_edition_art(renderer, i);
	}

	for (i = 0; i < 3; i++)
	{
		art->base_font_info[i] = art->font_info[i];
		art->base_font_ready[i] = art->font_ready[i];
	}
	art->mantlecs_icon = load_suite_art_asset(renderer, suite_root, "mantlecs_icon.png");
	for (i = 0; i < 6; i++)
		art->preset_tex[i] = load_suite_art_asset(renderer, suite_root, k_preset_files[i]);
	return 1;
}

void fs_art_shutdown(struct fs_art_ctx *art)
{
	int i;
	if (!art) return;
	fs_art_restore_fonts(art);
	for (i = 0; i < FS_TEXT_CACHE_CAP; i++)
	{
		if (art->text_cache[i].tex) SDL_DestroyTexture(art->text_cache[i].tex);
	}
	if (art->round_fill_tex) SDL_DestroyTexture(art->round_fill_tex);
	if (art->round_stroke_tex) SDL_DestroyTexture(art->round_stroke_tex);
	if (art->round_shadow_tex) SDL_DestroyTexture(art->round_shadow_tex);
	if (art->bg_tex) SDL_DestroyTexture(art->bg_tex);
	if (art->mantlecs_icon) SDL_DestroyTexture(art->mantlecs_icon);
	for (i = 0; i < 6; i++)
	{
		if (art->preset_tex[i]) SDL_DestroyTexture(art->preset_tex[i]);
	}
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (art->card_art[i]) SDL_DestroyTexture(art->card_art[i]);
	}
	for (i = 0; i < 3; i++)
	{
		free(art->base_font_info[i]);
		free(art->font_buf[i]);
	}
#ifdef _WIN32
	if (art->com_initialized) CoUninitialize();
#endif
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
	int pen_x = 0, baseline, start_x = 1;
	int min_x = 0, max_x = 0, min_y = 0, max_y = 0, min_h;

	if (!art || !text || !text[0]) return NULL;
	if (font_id < 0 || font_id > 2) font_id = FS_FONT_REGULAR;
	if (!art->font_ready[font_id]) font_id = art->font_ready[1] ? 1 : (art->font_ready[0] ? 0 : 2);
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

	stbtt_GetFontVMetrics(fi, &ascent, &descent, &line_gap);
	/* Guard malformed positive descent (e.g. OpenCE-Regular.ttf hhea.descent = +190) */
	if (descent > 0) descent = -(ascent / 5);
	scale = (ascent - descent > 0)
		? ((float)px_size / (float)(ascent - descent))
		: stbtt_ScaleForPixelHeight(fi, (float)px_size);

	p = (const unsigned char *)text;
	while (*p)
	{
		int adv = 0, lsb = 0, x0, y0, x1, y1;
		stbtt_GetCodepointHMetrics(fi, *p, &adv, &lsb);
		stbtt_GetCodepointBitmapBox(fi, *p, scale, scale, &x0, &y0, &x1, &y1);
		if (pen_x + x0 < min_x) min_x = pen_x + x0;
		if (pen_x + x1 > max_x) max_x = pen_x + x1;
		if (y0 < min_y) min_y = y0;
		if (y1 > max_y) max_y = y1;
		pen_x += (int)(adv * scale + 0.5f);
		if (p[1]) pen_x += (int)(stbtt_GetCodepointKernAdvance(fi, p[0], p[1]) * scale);
		p++;
	}
	start_x = (min_x < 0) ? (1 - min_x) : 1;
	baseline = (int)(ascent * scale + 0.5f);
	if (baseline + min_y < 1) baseline = 1 - min_y;
	total_w = ((max_x > pen_x) ? max_x : pen_x) + start_x + 2;
	total_h = baseline + max_y + 2;
	min_h = (int)((ascent - descent) * scale + 3.0f);
	if (total_h < min_h) total_h = min_h;
	if (total_h < px_size + 2) total_h = px_size + 2;
	if (total_w < 4) total_w = 4;
	if (total_w > 2048) total_w = 2048;

	alpha_buf = (unsigned char *)calloc((size_t)total_w * (size_t)total_h, 1);
	rgba = (unsigned int *)malloc((size_t)total_w * (size_t)total_h * 4);
	if (!alpha_buf || !rgba) { free(alpha_buf); free(rgba); return NULL; }

	p = (const unsigned char *)text;
	pen_x = start_x;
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
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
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
	char clipped[256];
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
	src.w = (max_w > 0.0f && (float)e->w > max_w) ? floorf(max_w) : (float)e->w;
	src.h = (float)e->h;
	dst.x = floorf(x + 0.5f); dst.y = floorf(y + 0.5f);
	dst.w = src.w; dst.h = src.h;

	SDL_SetTextureColorMod(e->tex, r, g, b);
	SDL_SetTextureAlphaMod(e->tex, a);
	SDL_RenderTexture(art->renderer, e->tex, &src, &dst);
}

void fs_art_draw_text_right(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float right_x,
	float y,
	int px_size,
	unsigned char r,
	unsigned char g,
	unsigned char b,
	unsigned char a,
	float max_w)
{
	int tw;
	float draw_w;
	if (!art || !text || !text[0]) return;
	tw = fs_art_measure_text(art, font_id, px_size, text);
	draw_w = (max_w > 0.0f && (float)tw > max_w) ? max_w : (float)tw;
	fs_art_draw_text(art, font_id, text, right_x - draw_w, y, px_size, r, g, b, a, max_w);
}

void fs_art_draw_text_vertical(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float cx,
	float cy,
	int px_size,
	unsigned char r,
	unsigned char g,
	unsigned char b,
	unsigned char a,
	float max_h)
{
	struct fs_text_cache_entry *e;
	SDL_FRect src, dst;
	SDL_FPoint center;
	char clipped[256];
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

	if (max_h > 12.0f && (float)e->w > max_h)
	{
		size_t len = strlen(use_text);
		snprintf(clipped, sizeof(clipped), "%s", use_text);
		while (len > 4)
		{
			len--;
			strcpy(clipped + len, "...");
			e = get_or_rasterize_text(art, font_id, px_size, clipped);
			if (!e || (float)e->w <= max_h) break;
		}
		if (!e || !e->tex) return;
	}

	src.x = 0.0f; src.y = 0.0f;
	src.w = (max_h > 0.0f && (float)e->w > max_h) ? floorf(max_h) : (float)e->w;
	src.h = (float)e->h;
	dst.x = floorf(cx - src.w * 0.5f + 0.5f);
	dst.y = floorf(cy - src.h * 0.5f + 0.5f);
	dst.w = src.w;
	dst.h = src.h;
	center.x = src.w * 0.5f;
	center.y = src.h * 0.5f;

	SDL_SetTextureColorMod(e->tex, r, g, b);
	SDL_SetTextureAlphaMod(e->tex, a);
	SDL_RenderTextureRotated(art->renderer, e->tex, &src, &dst, -90.0, &center, SDL_FLIP_NONE);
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

static float clamp_radius(float w, float h, float r)
{
	float m = w < h ? w : h;
	if (r < 2.0f) r = 2.0f;
	if (r * 2.0f > m) r = m * 0.5f;
	return r;
}

void fs_art_draw_rounded_box(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	SDL_FRect dst = { x, y, w, h };
	float cr, sc;
	if (!art || !art->renderer || w <= 1.0f || h <= 1.0f || a == 0) return;
	if (!art->round_fill_tex)
	{
		fs_art_fill_rect(art->renderer, x, y, w, h, r, g, b, a);
		return;
	}
	cr = clamp_radius(w, h, radius);
	sc = cr / 40.0f;
	SDL_SetTextureColorMod(art->round_fill_tex, r, g, b);
	SDL_SetTextureAlphaMod(art->round_fill_tex, a);
	SDL_RenderTexture9Grid(art->renderer, art->round_fill_tex, NULL, 48.0f, 48.0f, 48.0f, 48.0f, sc, &dst);
}

void fs_art_draw_rounded_outline(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	SDL_FRect dst = { x, y, w, h };
	float cr, sc;
	if (!art || !art->renderer || w <= 1.0f || h <= 1.0f || a == 0) return;
	if (!art->round_stroke_tex)
	{
		fs_art_draw_rect(art->renderer, x, y, w, h, r, g, b, a);
		return;
	}
	cr = clamp_radius(w, h, radius);
	sc = cr / 40.0f;
	SDL_SetTextureColorMod(art->round_stroke_tex, r, g, b);
	SDL_SetTextureAlphaMod(art->round_stroke_tex, a);
	SDL_RenderTexture9Grid(art->renderer, art->round_stroke_tex, NULL, 48.0f, 48.0f, 48.0f, 48.0f, sc, &dst);
}

void fs_art_draw_shadow(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float spread, float radius, unsigned char alpha)
{
	SDL_FRect dst;
	float cr, sc;
	if (!art || !art->renderer || !art->round_shadow_tex || alpha == 0) return;
	if (spread < 4.0f) spread = 4.0f;
	dst.x = x - spread;
	dst.y = y - spread + 3.0f;
	dst.w = w + spread * 2.0f;
	dst.h = h + spread * 2.0f;
	cr = clamp_radius(w, h, radius);
	sc = (cr + spread * 0.5f) / 50.0f;
	if (sc < 0.35f) sc = 0.35f;
	SDL_SetTextureColorMod(art->round_shadow_tex, 2, 4, 10);
	SDL_SetTextureAlphaMod(art->round_shadow_tex, alpha);
	SDL_RenderTexture9Grid(art->renderer, art->round_shadow_tex, NULL, 50.0f, 50.0f, 50.0f, 50.0f, sc, &dst);
}

void fs_art_draw_vgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_top, unsigned char a_bot)
{
	SDL_Vertex v[4];
	static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
	float fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
	float fat = a_top / 255.0f, fab = a_bot / 255.0f;
	if (!art || !art->renderer || w <= 0.0f || h <= 0.0f) return;
	memset(v, 0, sizeof(v));
	v[0].position.x = x;     v[0].position.y = y;     v[0].color.r = fr; v[0].color.g = fg; v[0].color.b = fb; v[0].color.a = fat;
	v[1].position.x = x + w; v[1].position.y = y;     v[1].color.r = fr; v[1].color.g = fg; v[1].color.b = fb; v[1].color.a = fat;
	v[2].position.x = x + w; v[2].position.y = y + h; v[2].color.r = fr; v[2].color.g = fg; v[2].color.b = fb; v[2].color.a = fab;
	v[3].position.x = x;     v[3].position.y = y + h; v[3].color.r = fr; v[3].color.g = fg; v[3].color.b = fb; v[3].color.a = fab;
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, v, 4, idx, 6);
}

void fs_art_draw_scanlines(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	float step, unsigned char alpha_scale)
{
	float ly;
	unsigned char al;
	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f) return;
	if (step < 2.0f) step = 3.0f;
	al = (unsigned char)(((unsigned int)art->theme.scan_alpha * (unsigned int)alpha_scale) / 255U);
	if (al == 0) return;
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(art->renderer, art->theme.pri_r, art->theme.pri_g, art->theme.pri_b, al);
	for (ly = y; ly < y + h; ly += step)
		SDL_RenderLine(art->renderer, x, ly, x + w, ly);
}

void fs_art_draw_ce_brackets(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	float arm, float thick,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	if (!art || !art->renderer || w <= 8.0f || h <= 8.0f || a == 0) return;
	if (arm > w * 0.35f) arm = w * 0.35f;
	if (arm > h * 0.35f) arm = h * 0.35f;
	if (thick < 1.5f) thick = 1.5f;

	/* Top-Left */
	fs_art_fill_rect(art->renderer, x, y, arm, thick, r, g, b, a);
	fs_art_fill_rect(art->renderer, x, y, thick, arm, r, g, b, a);
	/* Top-Right */
	fs_art_fill_rect(art->renderer, x + w - arm, y, arm, thick, r, g, b, a);
	fs_art_fill_rect(art->renderer, x + w - thick, y, thick, arm, r, g, b, a);
	/* Bottom-Left */
	fs_art_fill_rect(art->renderer, x, y + h - thick, arm, thick, r, g, b, a);
	fs_art_fill_rect(art->renderer, x, y + h - arm, thick, arm, r, g, b, a);
	/* Bottom-Right */
	fs_art_fill_rect(art->renderer, x + w - arm, y + h - thick, arm, thick, r, g, b, a);
	fs_art_fill_rect(art->renderer, x + w - thick, y + h - arm, thick, arm, r, g, b, a);
}

void fs_art_draw_visor_bar(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	int segs = 6, i;
	float sw;
	if (!art || !art->renderer || w <= 24.0f || h <= 1.0f || a == 0) return;
	sw = (w - (float)(segs - 1) * 3.0f) / (float)segs;
	for (i = 0; i < segs; i++)
	{
		float sx = x + (float)i * (sw + 3.0f);
		unsigned char seg_a = (unsigned char)((i == 0 || i == segs - 1) ? a : (a * 3 / 4));
		fs_art_fill_rect(art->renderer, sx, y, sw, h, r, g, b, seg_a);
	}
}

void fs_art_draw_ring_emblem(
	struct fs_art_ctx *art,
	float cx, float cy, float radius,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char sec_r, unsigned char sec_g, unsigned char sec_b)
{
	enum { RING_SEGS = 28 };
	SDL_Vertex verts[RING_SEGS * 2];
	int indices[RING_SEGS * 6];
	float r_out = radius;
	float r_in = radius * 0.62f;
	float fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
	int i;
	if (!art || !art->renderer || radius < 4.0f) return;

	/* Subtle outer halo glow + crisp geometric ring */
	for (i = 0; i < RING_SEGS; i++)
	{
		float ang = (6.2831853f * (float)i) / (float)RING_SEGS;
		float ca = cosf(ang), sa = sinf(ang);
		int v0 = i * 2, v1 = i * 2 + 1;
		int nxt = ((i + 1) % RING_SEGS) * 2;
		verts[v0].position.x = cx + ca * r_in;
		verts[v0].position.y = cy + sa * r_in;
		verts[v0].color.r = fr; verts[v0].color.g = fg; verts[v0].color.b = fb; verts[v0].color.a = 0.96f;
		verts[v0].tex_coord.x = 0.0f; verts[v0].tex_coord.y = 0.0f;

		verts[v1].position.x = cx + ca * r_out;
		verts[v1].position.y = cy + sa * r_out;
		verts[v1].color.r = sec_r / 255.0f; verts[v1].color.g = sec_g / 255.0f; verts[v1].color.b = sec_b / 255.0f; verts[v1].color.a = 0.96f;
		verts[v1].tex_coord.x = 0.0f; verts[v1].tex_coord.y = 0.0f;

		indices[i * 6 + 0] = v0;
		indices[i * 6 + 1] = v1;
		indices[i * 6 + 2] = nxt + 1;
		indices[i * 6 + 3] = v0;
		indices[i * 6 + 4] = nxt + 1;
		indices[i * 6 + 5] = nxt;
	}
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, verts, RING_SEGS * 2, indices, RING_SEGS * 6);

	/* Inner UNSC tactical crosshair ticks */
	fs_art_fill_rect(art->renderer, cx - radius * 0.44f, cy - 1.0f, radius * 0.24f, 2.0f, sec_r, sec_g, sec_b, 220);
	fs_art_fill_rect(art->renderer, cx + radius * 0.20f, cy - 1.0f, radius * 0.24f, 2.0f, sec_r, sec_g, sec_b, 220);
	fs_art_fill_rect(art->renderer, cx - 1.0f, cy - radius * 0.44f, 2.0f, radius * 0.24f, sec_r, sec_g, sec_b, 220);
	fs_art_fill_rect(art->renderer, cx - 1.0f, cy + radius * 0.20f, 2.0f, radius * 0.24f, sec_r, sec_g, sec_b, 220);
}

void fs_art_draw_cover_texture(
	struct fs_art_ctx *art,
	SDL_Texture *tex,
	float x, float y, float w, float h, float radius,
	unsigned char mod_r, unsigned char mod_g, unsigned char mod_b, unsigned char alpha)
{
	float tw = 0.0f, th = 0.0f;
	float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
	float cr;
	if (!art || !art->renderer || !tex || w <= 2.0f || h <= 2.0f) return;

	if (SDL_GetTextureSize(tex, &tw, &th) && tw > 0.0f && th > 0.0f)
	{
		float dst_ar = w / h;
		float src_ar = tw / th;
		if (src_ar > dst_ar)
		{
			float keep = dst_ar / src_ar;
			u0 = (1.0f - keep) * 0.5f;
			u1 = 1.0f - u0;
		}
		else if (src_ar < dst_ar)
		{
			float keep = src_ar / dst_ar;
			v0 = (1.0f - keep) * 0.5f;
			v1 = 1.0f - v0;
		}
	}

	cr = radius > 0.5f ? clamp_radius(w, h, radius) : 0.0f;
	SDL_SetTextureColorMod(tex, mod_r, mod_g, mod_b);
	SDL_SetTextureAlphaMod(tex, alpha);
	if (cr <= 0.5f)
	{
		SDL_FRect src = { u0 * tw, v0 * th, (u1 - u0) * tw, (v1 - v0) * th };
		SDL_FRect dst = { x, y, w, h };
		SDL_RenderTexture(art->renderer, tex, (tw > 0.0f) ? &src : NULL, &dst);
		return;
	}

	/* Rounded polygon fan with cover-fit UVs */
	{
		enum { SEGS = 6, PERIM = SEGS * 4 + 4 };
		SDL_Vertex verts[1 + PERIM];
		int indices[PERIM * 3];
		float cxs[4] = { x + w - cr, x + w - cr, x + cr, x + cr };
		float cys[4] = { y + cr, y + h - cr, y + h - cr, y + cr };
		float a0s[4] = { -1.5707963f, 0.0f, 1.5707963f, 3.1415926f };
		float mr = mod_r / 255.0f, mg = mod_g / 255.0f, mb = mod_b / 255.0f, ma = alpha / 255.0f;
		int p = 1, c, s, i;

		verts[0].position.x = x + w * 0.5f;
		verts[0].position.y = y + h * 0.5f;
		verts[0].color.r = mr; verts[0].color.g = mg; verts[0].color.b = mb; verts[0].color.a = ma;
		verts[0].tex_coord.x = (u0 + u1) * 0.5f;
		verts[0].tex_coord.y = (v0 + v1) * 0.5f;

		for (c = 0; c < 4; c++)
		{
			for (s = 0; s <= SEGS; s++)
			{
				float ang = a0s[c] + (1.5707963f * (float)s) / (float)SEGS;
				float px = cxs[c] + cosf(ang) * cr;
				float py = cys[c] + sinf(ang) * cr;
				verts[p].position.x = px;
				verts[p].position.y = py;
				verts[p].color.r = mr; verts[p].color.g = mg; verts[p].color.b = mb; verts[p].color.a = ma;
				verts[p].tex_coord.x = u0 + ((px - x) / w) * (u1 - u0);
				verts[p].tex_coord.y = v0 + ((py - y) / h) * (v1 - v0);
				p++;
			}
		}
		for (i = 0; i < PERIM; i++)
		{
			indices[i * 3 + 0] = 0;
			indices[i * 3 + 1] = 1 + i;
			indices[i * 3 + 2] = 1 + ((i + 1) % PERIM);
		}
		SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
		SDL_RenderGeometry(art->renderer, tex, verts, 1 + PERIM, indices, PERIM * 3);
	}
}

void fs_art_draw_glass_panel(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow)
{
	if (!art || !art->renderer) return;
	fs_art_draw_shadow(art, x, y, w, h, glow ? 14.0f : 9.0f, radius, glow ? 135 : 85);
	if (glow)
	{
		fs_art_draw_rounded_outline(art, x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, radius + 2.0f, br_r, br_g, br_b, (unsigned char)(br_a / 4));
		fs_art_draw_rounded_outline(art, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, radius + 1.0f, br_r, br_g, br_b, (unsigned char)(br_a / 2));
	}
	fs_art_draw_rounded_box(art, x, y, w, h, radius, bg_r, bg_g, bg_b, bg_a);
	if (w > 24.0f)
		fs_art_fill_rect(art->renderer, x + radius, y + 1.0f, w - radius * 2.0f, 1.0f, 255, 255, 255, glow ? 45 : 24);
	fs_art_draw_rounded_outline(art, x, y, w, h, radius, br_r, br_g, br_b, br_a);
}

void fs_art_draw_pill(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const char *label,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	unsigned char txt_r, unsigned char txt_g, unsigned char txt_b,
	int bold, int px_size)
{
	int tw, fit_px, fid = bold ? FS_FONT_BOLD : FS_FONT_REGULAR;
	struct fs_text_cache_entry *e;
	float tx, ty;
	float rad = h * 0.5f;
	fs_art_draw_rounded_box(art, x, y, w, h, rad, bg_r, bg_g, bg_b, bg_a);
	fs_art_draw_rounded_outline(art, x, y, w, h, rad, br_r, br_g, br_b, br_a);
	if (label && label[0])
	{
		fit_px = px_size;
		while (fit_px > 9 && fs_art_measure_text(art, fid, fit_px, label) > (int)(w - 12.0f))
			fit_px--;
		e = get_or_rasterize_text(art, fid, fit_px, label);
		tw = e ? e->w : fs_art_measure_text(art, fid, fit_px, label);
		tx = x + (w - (float)tw) * 0.5f;
		if (tx < x + 6.0f) tx = x + 6.0f;
		ty = y + (h - (float)(e ? e->h : fit_px)) * 0.5f;
		fs_art_draw_text(art, fid, label, tx, ty, fit_px, txt_r, txt_g, txt_b, 255, w - 10.0f);
	}
}

void fs_art_draw_toggle(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int checked, int hovered,
	unsigned char ar, unsigned char ag, unsigned char ab)
{
	float rad = h * 0.5f;
	float knob_sz = h - 4.0f;
	float knob_x = checked ? (x + w - knob_sz - 2.0f) : (x + 2.0f);
	float knob_y = y + 2.0f;
	unsigned char tr_r = checked ? ar : (hovered ? 42 : 28);
	unsigned char tr_g = checked ? ag : (hovered ? 56 : 38);
	unsigned char tr_b = checked ? ab : (hovered ? 76 : 56);
	fs_art_draw_rounded_box(art, x, y, w, h, rad, tr_r, tr_g, tr_b, checked ? 235 : 220);
	fs_art_draw_rounded_outline(art, x, y, w, h, rad, checked ? ar : 80, checked ? ag : 102, checked ? ab : 134, 210);
	fs_art_draw_rounded_box(art, knob_x, knob_y, knob_sz, knob_sz, knob_sz * 0.5f, 245, 250, 255, 255);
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
	case FS_ED_MANTLECS:        *r = 56;  *g = 189; *b = 248; break; /* Sculpt Cyan */
	default:                    *r = 56;  *g = 189; *b = 248; break;
	}
}

void fs_art_draw_ce_panel(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char bg_a, int glow, int scanlines)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	if (!art || w <= 4.0f || h <= 4.0f) return;
	fs_art_draw_shadow(art, x, y, w, h, glow ? 13.0f : 8.0f, radius, glow ? 148 : 96);
	fs_art_draw_rounded_box(art, x, y, w, h, radius, T->panel_r, T->panel_g, T->panel_b, bg_a);
	fs_art_draw_vgrad(art, x + 2.0f, y + 2.0f, w - 4.0f, h * 0.34f, T->pri_r, T->pri_g, T->pri_b, 28, 0);
	if (scanlines)
		fs_art_draw_scanlines(art, x + 3.0f, y + 3.0f, w - 6.0f, h - 6.0f, 4.0f, 130);
	if (w > 18.0f && h > 18.0f)
		fs_art_draw_rounded_outline(art, x + 4.0f, y + 4.0f, w - 8.0f, h - 8.0f, radius > 3.0f ? radius - 2.0f : 1.0f,
			T->sec_r, T->sec_g, T->sec_b, 46);
	fs_art_draw_rounded_outline(art, x, y, w, h, radius,
		glow ? T->pri_r : T->border_r, glow ? T->pri_g : T->border_g, glow ? T->pri_b : T->border_b, glow ? 235 : 192);
	if (w > 40.0f)
	{
		fs_art_draw_visor_bar(art, x + 16.0f, y + 3.0f, w - 32.0f, 2.5f, T->sec_r, T->sec_g, T->sec_b, glow ? 195 : 95);
		fs_art_draw_visor_bar(art, x + 16.0f, y + h - 5.5f, w - 32.0f, 2.0f, T->pri_r, T->pri_g, T->pri_b, glow ? 115 : 55);
	}
}

void fs_art_draw_ce_focus_pill(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	int active, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	unsigned char br = active ? acc_r : (hovered ? T->pri_r : T->border_r);
	unsigned char bg = active ? acc_g : (hovered ? T->pri_g : T->border_g);
	unsigned char bb = active ? acc_b : (hovered ? T->pri_b : T->border_b);
	unsigned char sr = active ? T->surf_r : (hovered ? T->surf_r : T->chrome_r);
	unsigned char sg = active ? T->surf_g : (hovered ? T->surf_g : T->chrome_g);
	unsigned char sb = active ? T->surf_b : (hovered ? T->surf_b : T->chrome_b);
	fs_art_draw_glass_panel(art, x, y, w, h, radius, sr, sg, sb, active ? 245 : (hovered ? 235 : 210),
		br, bg, bb, active ? 250 : (hovered ? 225 : 170), active);
	if (active)
	{
		fs_art_draw_rounded_outline(art, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, radius + 1.0f, acc_r, acc_g, acc_b, 115);
		fs_art_fill_rect(art->renderer, x + 6.0f, y + 6.0f, 4.0f, h - 12.0f, acc_r, acc_g, acc_b, 240);
	}
}

static int draw_styled_button(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float rad,
	const char *label,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size)
{
	int tw, fit_px, fid = active ? FS_FONT_BOLD : FS_FONT_REGULAR;
	struct fs_text_cache_entry *e;
	float tx, ty;
	unsigned char bg_r = active ? acc_r : (hovered ? art->theme.surf_r : art->theme.panel_r);
	unsigned char bg_g = active ? acc_g : (hovered ? art->theme.surf_g : art->theme.panel_g);
	unsigned char bg_b = active ? acc_b : (hovered ? art->theme.surf_b : art->theme.panel_b);
	unsigned char bg_a = active ? 242 : (hovered ? 236 : 216);
	unsigned char txt_r = active ? 6 : art->theme.txt_r;
	unsigned char txt_g = active ? 12 : art->theme.txt_g;
	unsigned char txt_b = active ? 20 : art->theme.txt_b;

	fs_art_draw_glass_panel(
		art, x, y, w, h, rad,
		bg_r, bg_g, bg_b, bg_a,
		(hovered || active) ? acc_r : art->theme.border_r,
		(hovered || active) ? acc_g : art->theme.border_g,
		(hovered || active) ? acc_b : art->theme.border_b,
		(hovered || active) ? 238 : 178,
		hovered || active);
	if (active && w > 24.0f)
		fs_art_fill_rect(art->renderer, x + rad, y + 2.0f, w - rad * 2.0f, 1.5f, 255, 255, 255, 95);

	if (!label || !label[0]) return 1;
	fit_px = px_size;
	while (fit_px > 9 && fs_art_measure_text(art, fid, fit_px, label) > (int)(w - 12.0f))
		fit_px--;
	e = get_or_rasterize_text(art, fid, fit_px, label);
	tw = e ? e->w : fs_art_measure_text(art, fid, fit_px, label);
	tx = x + (w - (float)tw) * 0.5f;
	if (tx < x + 6.0f) tx = x + 6.0f;
	ty = y + (h - (float)(e ? e->h : fit_px)) * 0.5f;
	fs_art_draw_text(art, fid, label, tx, ty, fit_px, txt_r, txt_g, txt_b, 255, w - 12.0f);
	return 1;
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
	return draw_styled_button(art, x, y, w, h, 8.0f, label, hovered, active, acc_r, acc_g, acc_b, px_size);
}

int fs_art_pill_button(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const char *label,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size)
{
	return draw_styled_button(art, x, y, w, h, h * 0.5f, label, hovered, active, acc_r, acc_g, acc_b, px_size);
}
