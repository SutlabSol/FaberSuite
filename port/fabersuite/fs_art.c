#include "fs_art.h"
#include "fs_hub_chrome.h"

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
	int pl, tl, ml;
	if (!art || !pal) return;
	art->theme = *pal;
	/* Enforce crisp readable text/muted luminance floors on dark themes */
	pl = ((int)art->theme.panel_r * 299 + (int)art->theme.panel_g * 587 + (int)art->theme.panel_b * 114) / 1000;
	if (pl < 110)
	{
		tl = ((int)art->theme.txt_r * 299 + (int)art->theme.txt_g * 587 + (int)art->theme.txt_b * 114) / 1000;
		if (tl < 224)
		{
			art->theme.txt_r = 244;
			art->theme.txt_g = 249;
			art->theme.txt_b = 255;
		}
		ml = ((int)art->theme.mut_r * 299 + (int)art->theme.mut_g * 587 + (int)art->theme.mut_b * 114) / 1000;
		if (ml < 158)
		{
			float k = (float)(166 - ml) / 166.0f;
			if (k > 0.78f) k = 0.78f;
			if (k < 0.25f) k = 0.25f;
			art->theme.mut_r = (unsigned char)((float)art->theme.mut_r + (196.0f - (float)art->theme.mut_r) * k);
			art->theme.mut_g = (unsigned char)((float)art->theme.mut_g + (212.0f - (float)art->theme.mut_g) * k);
			art->theme.mut_b = (unsigned char)((float)art->theme.mut_b + (232.0f - (float)art->theme.mut_b) * k);
		}
	}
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

	case FS_ED_OPENH2:
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 68.0f, 8.0f, 96, 165, 250, 0.80f);
		draw_ring(pix, W, H, W * 0.5f, H * 0.5f, 44.0f, 4.0f, 72, 168, 255, 0.85f);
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
	const int S = 256;
	const float R = 88.0f;
	unsigned int *pix = (unsigned int *)malloc((size_t)S * (size_t)S * 4u);
	SDL_Texture *tex;
	int x, y;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float d = sdf_rounded_box((float)x + 0.5f, (float)y + 0.5f, S * 0.5f, S * 0.5f, S * 0.5f - 2.0f, S * 0.5f - 2.0f, R);
			float a = 0.75f - d * 0.65f;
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
	const int S = 256;
	const float R = 88.0f;
	unsigned int *pix = (unsigned int *)malloc((size_t)S * (size_t)S * 4u);
	SDL_Texture *tex;
	int x, y;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float d = sdf_rounded_box((float)x + 0.5f, (float)y + 0.5f, S * 0.5f, S * 0.5f, S * 0.5f - 2.5f, S * 0.5f - 2.5f, R);
			float a = 1.50f - fabsf(d) * 0.45f;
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
	const int S = 256;
	const float MARGIN = 48.0f;
	const float R = 52.0f;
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
		"card_mantlecs.jpg",
		"card_faberh2.jpg",
		"card_faberh3.jpg",
		"card_faberodst.jpg",
		"card_faberhr.jpg",
		"card_faberh2.jpg"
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
	{
		unsigned int bpix[128 * 128];
		unsigned int seed = 0x360B1AD0U;
		int by, bx;
		for (by = 0; by < 128; by++)
		{
			unsigned int row_hash = (unsigned int)(by * 2654435761U) ^ 0x9E3779B9U;
			unsigned int streak = 212U + ((row_hash >> 24) & 31U);
			unsigned int row_a = 16U + ((row_hash >> 19) & 19U);
			for (bx = 0; bx < 128; bx++)
			{
				unsigned int grain;
				unsigned char v, a;
				seed = seed * 1664525U + 1013904223U;
				grain = (seed >> 26) & 15U;
				v = clamp_u8((int)streak + (int)grain - 8);
				a = clamp_u8((int)row_a + (int)((grain >> 1) & 7U));
				bpix[by * 128 + bx] = rgba_pack(v, v, v, a);
			}
		}
		art->brushed_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 128, 128);
		if (art->brushed_tex)
		{
			SDL_UpdateTexture(art->brushed_tex, NULL, bpix, 128 * 4);
			SDL_SetTextureBlendMode(art->brushed_tex, SDL_BLENDMODE_BLEND);
			SDL_SetTextureScaleMode(art->brushed_tex, SDL_SCALEMODE_LINEAR);
		}
	}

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
	if (art->brushed_tex) SDL_DestroyTexture(art->brushed_tex);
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
	float pen_xf = 0.0f;
	int baseline, start_x = 1;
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
		int adv = 0, lsb = 0, x0, y0, x1, y1, px_i;
		stbtt_GetCodepointHMetrics(fi, *p, &adv, &lsb);
		stbtt_GetCodepointBitmapBox(fi, *p, scale, scale, &x0, &y0, &x1, &y1);
		px_i = (int)(pen_xf + 0.5f);
		if (px_i + x0 < min_x) min_x = px_i + x0;
		if (px_i + x1 > max_x) max_x = px_i + x1;
		if (y0 < min_y) min_y = y0;
		if (y1 > max_y) max_y = y1;
		pen_xf += (float)adv * scale;
		if (p[1]) pen_xf += (float)stbtt_GetCodepointKernAdvance(fi, p[0], p[1]) * scale;
		p++;
	}
	start_x = (min_x < 0) ? (1 - min_x) : 1;
	baseline = (int)(ascent * scale + 0.5f);
	if (baseline + min_y < 1) baseline = 1 - min_y;
	{
		int pen_end = (int)(pen_xf + 1.0f);
		total_w = ((max_x > pen_end) ? max_x : pen_end) + start_x + 4;
	}
	total_h = baseline + max_y + 2;
	min_h = (int)((ascent - descent) * scale + 3.0f);
	if (total_h < min_h) total_h = min_h;
	if (total_h < px_size + 2) total_h = px_size + 2;
	if (total_w < 4) total_w = 4;
	if (total_w > 2048) total_w = 2048;

	alpha_buf = (unsigned char *)calloc((size_t)total_w * (size_t)total_h, 1);
	rgba = (unsigned int *)malloc((size_t)total_w * (size_t)total_h * 4);
	if (!alpha_buf || !rgba) { free(alpha_buf); free(rgba); return NULL; }

	/* 2x supersampled glyph rasterization with crisp stem darkening */
	{
		int ss_w = total_w * 2;
		int ss_h = total_h * 2;
		float scale2 = scale * 2.0f;
		unsigned char *ss_buf = (unsigned char *)calloc((size_t)ss_w * (size_t)ss_h, 1);
		int x2, y2;
		if (ss_buf)
		{
			p = (const unsigned char *)text;
			pen_xf = (float)start_x * 2.0f;
			while (*p)
			{
				int adv = 0, lsb = 0, x0, y0, x1, y1, gw, gh, gx, gy;
				int pen_x2 = (int)(pen_xf + 0.5f);
				stbtt_GetCodepointHMetrics(fi, *p, &adv, &lsb);
				stbtt_GetCodepointBitmapBox(fi, *p, scale2, scale2, &x0, &y0, &x1, &y1);
				gw = x1 - x0;
				gh = y1 - y0;
				if (gw > 0 && gh > 0)
				{
					unsigned char *gbuf = (unsigned char *)calloc((size_t)gw * (size_t)gh, 1);
					if (gbuf)
					{
						stbtt_MakeCodepointBitmap(fi, gbuf, gw, gh, gw, scale2, scale2, *p);
						for (gy = 0; gy < gh; gy++)
						{
							int dy = baseline * 2 + y0 + gy;
							if (dy < 0 || dy >= ss_h) continue;
							for (gx = 0; gx < gw; gx++)
							{
								int dx = pen_x2 + x0 + gx;
								if (dx < 0 || dx >= ss_w) continue;
								unsigned char v = gbuf[gy * gw + gx];
								if (v > ss_buf[dy * ss_w + dx])
									ss_buf[dy * ss_w + dx] = v;
							}
						}
						free(gbuf);
					}
				}
				pen_xf += (float)adv * scale2;
				if (p[1]) pen_xf += (float)stbtt_GetCodepointKernAdvance(fi, p[0], p[1]) * scale2;
				p++;
			}
			for (y2 = 0; y2 < total_h; y2++)
			{
				for (x2 = 0; x2 < total_w; x2++)
				{
					int sum = (int)ss_buf[(y2 * 2) * ss_w + (x2 * 2)]
						+ (int)ss_buf[(y2 * 2) * ss_w + (x2 * 2 + 1)]
						+ (int)ss_buf[(y2 * 2 + 1) * ss_w + (x2 * 2)]
						+ (int)ss_buf[(y2 * 2 + 1) * ss_w + (x2 * 2 + 1)];
					float fa = ((float)sum / 1020.0f);
					if (fa > 0.01f)
						fa = powf(fa, 0.78f);
					if (fa > 1.0f) fa = 1.0f;
					alpha_buf[y2 * total_w + x2] = (unsigned char)(fa * 255.0f + 0.5f);
				}
			}
			free(ss_buf);
		}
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

void fs_art_draw_text_rotated(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float cx,
	float cy,
	int px_size,
	double angle_deg,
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
	SDL_RenderTextureRotated(art->renderer, e->tex, &src, &dst, angle_deg, &center, SDL_FLIP_NONE);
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
	fs_art_draw_text_rotated(art, font_id, text, cx, cy, px_size, -90.0, r, g, b, a, max_h);
}

void fs_art_draw_text_curved_blade(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float lead_base_x,
	float y,
	float h,
	float bow,
	float ear_w,
	float curve_dir,
	float s,
	int px_size,
	unsigned char r,
	unsigned char g,
	unsigned char b,
	unsigned char a,
	int emboss)
{
	float adv[64];
	float total_len = 0.0f;
	float track = 0.0f;
	float cur_dist;
	/* Position right in the curved upper shoulder of the blade */
	float center_y = y + h * 0.26f;
	float start_y;
	size_t n = 0, i;
	int pass;

	if (!art || !art->renderer || !text || !text[0] || h < 60.0f) return;
	for (i = 0; text[i] && i < 63; i++)
	{
		char ch[2];
		int gw;
		ch[0] = text[i];
		ch[1] = '\0';
		gw = fs_art_measure_text(art, font_id, px_size, ch);
		if (gw < 2) gw = (int)(px_size * 0.30f);
		/* Tight natural kerning for rotated engraved typography */
		adv[i] = (float)gw * 0.80f + track;
		if (adv[i] < (float)px_size * 0.20f) adv[i] = (float)px_size * 0.20f;
		total_len += adv[i];
		n++;
	}
	if (n == 0) return;
	if (total_len > h * 0.31f)
	{
		float sc = (h * 0.31f) / total_len;
		for (i = 0; i < n; i++) adv[i] *= sc;
		total_len = h * 0.31f;
	}
	start_y = center_y + total_len * 0.5f;

	for (pass = emboss ? 0 : 1; pass < 2; pass++)
	{
		unsigned char cr = (pass == 0) ? 248 : r;
		unsigned char cg = (pass == 0) ? 250 : g;
		unsigned char cb = (pass == 0) ? 252 : b;
		unsigned char ca = (pass == 0) ? (unsigned char)((int)a * 62 / 100) : a;
		float off = (pass == 0) ? (0.85f * s) : 0.0f;
		cur_dist = 0.0f;
		for (i = 0; i < n; i++)
		{
			char ch[2];
			struct fs_text_cache_entry *e;
			float mid_d = cur_dist + adv[i] * 0.5f;
			float gy = start_y - mid_d;
			float t = (gy - y) / h;
			float t0, t1, x0, x1, dx_dt, gx, angle_deg;
			SDL_FRect src, dst;
			SDL_FPoint center;

			cur_dist += adv[i];
			if (text[i] == ' ') continue;
			if (t < 0.05f) t = 0.05f;
			if (t > 0.95f) t = 0.95f;
			t0 = (t > 0.015f) ? (t - 0.015f) : 0.0f;
			t1 = (t < 0.985f) ? (t + 0.015f) : 1.0f;
			x0 = curve_dir * (sinf(3.14159265f * t0) * bow + fs_blade_tab_ear(t0) * ear_w);
			x1 = curve_dir * (sinf(3.14159265f * t1) * bow + fs_blade_tab_ear(t1) * ear_w);
			dx_dt = (x1 - x0) / (t1 - t0);
			/* Exact tangent angle moving bottom-to-top (-y direction) matching blade edge (SDL clockwise +) */
			angle_deg = -90.0 - atan2((double)dx_dt, (double)h) * (180.0 / 3.14159265358979);
			gx = lead_base_x + curve_dir * (sinf(3.14159265f * t) * bow + fs_blade_tab_ear(t) * ear_w) - curve_dir * (19.5f * s);

			ch[0] = text[i];
			ch[1] = '\0';
			e = get_or_rasterize_text(art, font_id, px_size, ch);
			if (!e || !e->tex) continue;
			src.x = 0.0f; src.y = 0.0f; src.w = (float)e->w; src.h = (float)e->h;
			dst.x = gx + off - src.w * 0.5f;
			dst.y = gy + off - src.h * 0.5f;
			dst.w = src.w;
			dst.h = src.h;
			center.x = src.w * 0.5f;
			center.y = src.h * 0.5f;
			SDL_SetTextureColorMod(e->tex, cr, cg, cb);
			SDL_SetTextureAlphaMod(e->tex, ca);
			SDL_RenderTextureRotated(art->renderer, e->tex, &src, &dst, angle_deg, &center, SDL_FLIP_NONE);
		}
	}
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
	sc = cr / 88.0f;
	{
		float max_sc = ((w < h ? w : h) * 0.495f) / 96.0f;
		if (sc > max_sc) sc = max_sc;
	}
	SDL_SetTextureColorMod(art->round_fill_tex, r, g, b);
	SDL_SetTextureAlphaMod(art->round_fill_tex, a);
	SDL_RenderTexture9Grid(art->renderer, art->round_fill_tex, NULL, 96.0f, 96.0f, 96.0f, 96.0f, sc, &dst);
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
	sc = cr / 88.0f;
	{
		float max_sc = ((w < h ? w : h) * 0.495f) / 96.0f;
		if (sc > max_sc) sc = max_sc;
	}
	SDL_SetTextureColorMod(art->round_stroke_tex, r, g, b);
	SDL_SetTextureAlphaMod(art->round_stroke_tex, a);
	SDL_RenderTexture9Grid(art->renderer, art->round_stroke_tex, NULL, 96.0f, 96.0f, 96.0f, 96.0f, sc, &dst);
}

void fs_art_draw_shadow(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float spread, float radius, unsigned char alpha)
{
	SDL_FRect dst;
	float cr, sc, max_sc;
	if (!art || !art->renderer || !art->round_shadow_tex || alpha == 0) return;
	if (spread < 4.0f) spread = 4.0f;
	dst.x = x - spread;
	dst.y = y - spread + 3.0f;
	dst.w = w + spread * 2.0f;
	dst.h = h + spread * 2.0f;
	cr = clamp_radius(w, h, radius);
	sc = (cr + spread * 0.5f) / 100.0f;
	if (sc < 0.18f) sc = 0.18f;
	max_sc = ((dst.w < dst.h ? dst.w : dst.h) * 0.495f) / 100.0f;
	if (sc > max_sc) sc = max_sc;
	SDL_SetTextureColorMod(art->round_shadow_tex, 2, 4, 10);
	SDL_SetTextureAlphaMod(art->round_shadow_tex, alpha);
	SDL_RenderTexture9Grid(art->renderer, art->round_shadow_tex, NULL, 100.0f, 100.0f, 100.0f, 100.0f, sc, &dst);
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

static unsigned char fs_mix_u8(unsigned char a, unsigned char b, float t)
{
	float v = (float)a + ((float)b - (float)a) * t;
	if (v < 0.0f) v = 0.0f;
	if (v > 255.0f) v = 255.0f;
	return (unsigned char)(v + 0.5f);
}

int fs_art_rgb_is_bright(unsigned char r, unsigned char g, unsigned char b)
{
	return ((int)r * 299 + (int)g * 587 + (int)b * 114) >= 150000;
}

void fs_art_draw_vgrad2(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1)
{
	SDL_Vertex v[4];
	static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
	if (!art || !art->renderer || w <= 0.0f || h <= 0.0f) return;
	memset(v, 0, sizeof(v));
	v[0].position.x = x;     v[0].position.y = y;     v[0].color.r = r0 / 255.0f; v[0].color.g = g0 / 255.0f; v[0].color.b = b0 / 255.0f; v[0].color.a = a0 / 255.0f;
	v[1].position.x = x + w; v[1].position.y = y;     v[1].color.r = r0 / 255.0f; v[1].color.g = g0 / 255.0f; v[1].color.b = b0 / 255.0f; v[1].color.a = a0 / 255.0f;
	v[2].position.x = x + w; v[2].position.y = y + h; v[2].color.r = r1 / 255.0f; v[2].color.g = g1 / 255.0f; v[2].color.b = b1 / 255.0f; v[2].color.a = a1 / 255.0f;
	v[3].position.x = x;     v[3].position.y = y + h; v[3].color.r = r1 / 255.0f; v[3].color.g = g1 / 255.0f; v[3].color.b = b1 / 255.0f; v[3].color.a = a1 / 255.0f;
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, v, 4, idx, 6);
}

void fs_art_draw_hgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1)
{
	SDL_Vertex v[4];
	static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
	if (!art || !art->renderer || w <= 0.0f || h <= 0.0f) return;
	memset(v, 0, sizeof(v));
	v[0].position.x = x;     v[0].position.y = y;     v[0].color.r = r0 / 255.0f; v[0].color.g = g0 / 255.0f; v[0].color.b = b0 / 255.0f; v[0].color.a = a0 / 255.0f;
	v[1].position.x = x + w; v[1].position.y = y;     v[1].color.r = r1 / 255.0f; v[1].color.g = g1 / 255.0f; v[1].color.b = b1 / 255.0f; v[1].color.a = a1 / 255.0f;
	v[2].position.x = x + w; v[2].position.y = y + h; v[2].color.r = r1 / 255.0f; v[2].color.g = g1 / 255.0f; v[2].color.b = b1 / 255.0f; v[2].color.a = a1 / 255.0f;
	v[3].position.x = x;     v[3].position.y = y + h; v[3].color.r = r0 / 255.0f; v[3].color.g = g0 / 255.0f; v[3].color.b = b0 / 255.0f; v[3].color.a = a0 / 255.0f;
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, v, 4, idx, 6);
}

static void draw_rounded_poly_grad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius, int horizontal,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1)
{
	enum { SEGS = 10, PERIM = (SEGS + 1) * 4 };
	SDL_Vertex verts[1 + PERIM];
	int indices[PERIM * 3];
	float cr, cxs[4], cys[4], a0s[4];
	int p = 1, c, s, i;
	if (!art || !art->renderer || w <= 1.0f || h <= 1.0f) return;
	cr = clamp_radius(w, h, radius);
	cxs[0] = x + w - cr; cys[0] = y + cr;     a0s[0] = -1.5707963f;
	cxs[1] = x + w - cr; cys[1] = y + h - cr; a0s[1] =  0.0f;
	cxs[2] = x + cr;     cys[2] = y + h - cr; a0s[2] =  1.5707963f;
	cxs[3] = x + cr;     cys[3] = y + cr;     a0s[3] =  3.1415926f;

	verts[0].position.x = x + w * 0.5f;
	verts[0].position.y = y + h * 0.5f;
	verts[0].color.r = ((float)r0 + (float)r1) / 510.0f;
	verts[0].color.g = ((float)g0 + (float)g1) / 510.0f;
	verts[0].color.b = ((float)b0 + (float)b1) / 510.0f;
	verts[0].color.a = ((float)a0 + (float)a1) / 510.0f;
	verts[0].tex_coord.x = 0.0f; verts[0].tex_coord.y = 0.0f;

	for (c = 0; c < 4; c++)
	{
		for (s = 0; s <= SEGS; s++)
		{
			float ang = a0s[c] + (1.5707963f * (float)s) / (float)SEGS;
			float px = cxs[c] + cosf(ang) * cr;
			float py = cys[c] + sinf(ang) * cr;
			float t = horizontal ? ((px - x) / w) : ((py - y) / h);
			if (t < 0.0f) t = 0.0f;
			if (t > 1.0f) t = 1.0f;
			verts[p].position.x = px;
			verts[p].position.y = py;
			verts[p].color.r = ((float)r0 + ((float)r1 - (float)r0) * t) / 255.0f;
			verts[p].color.g = ((float)g0 + ((float)g1 - (float)g0) * t) / 255.0f;
			verts[p].color.b = ((float)b0 + ((float)b1 - (float)b0) * t) / 255.0f;
			verts[p].color.a = ((float)a0 + ((float)a1 - (float)a0) * t) / 255.0f;
			verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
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
	SDL_RenderGeometry(art->renderer, NULL, verts, 1 + PERIM, indices, PERIM * 3);
}

void fs_art_draw_rounded_vgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1)
{
	draw_rounded_poly_grad(art, x, y, w, h, radius, 0, r0, g0, b0, a0, r1, g1, b1, a1);
}

void fs_art_draw_rounded_hgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1)
{
	draw_rounded_poly_grad(art, x, y, w, h, radius, 1, r0, g0, b0, a0, r1, g1, b1, a1);
}

void fs_art_draw_rounded_top_gloss(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius, float frac,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_top, unsigned char a_bot)
{
	enum { SEGS = 10 };
	SDL_Vertex verts[1 + (SEGS + 1) * 2 + 2];
	int indices[((SEGS + 1) * 2 + 2) * 3];
	float cr, gh, ang_span, fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
	float fat = a_top / 255.0f, fab = a_bot / 255.0f;
	int p = 1, s, i;
	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f || frac <= 0.02f) return;
	if (frac > 1.0f) frac = 1.0f;
	cr = clamp_radius(w, h, radius);
	gh = h * frac;
	if (gh < cr)
	{
		float ratio = (cr - gh) / cr;
		if (ratio > 1.0f) ratio = 1.0f;
		if (ratio < -1.0f) ratio = -1.0f;
		ang_span = acosf(ratio);
	}
	else
	{
		ang_span = 1.5707963f;
	}

	verts[0].position.x = x + w * 0.5f;
	verts[0].position.y = y + gh * 0.5f;
	verts[0].color.r = fr; verts[0].color.g = fg; verts[0].color.b = fb; verts[0].color.a = (fat + fab) * 0.5f;
	verts[0].tex_coord.x = 0.0f; verts[0].tex_coord.y = 0.0f;

	/* Left straight edge bottom corner when gloss extends below top corner radius */
	if (gh > cr)
	{
		verts[p].position.x = x; verts[p].position.y = y + gh;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb; verts[p].color.a = fab;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}

	/* Left arc from bottom of gloss up to top-left tangent */
	for (s = 0; s <= SEGS; s++)
	{
		float ang = (3.1415926f + (1.5707963f - ang_span)) + (ang_span * (float)s) / (float)SEGS;
		float px = (x + cr) + cosf(ang) * cr;
		float py = (y + cr) + sinf(ang) * cr;
		float t = (py - y) / gh;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		verts[p].position.x = px; verts[p].position.y = py;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb;
		verts[p].color.a = fat + (fab - fat) * t;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}
	/* Right arc from top-right tangent down to bottom of gloss */
	for (s = 0; s <= SEGS; s++)
	{
		float ang = -1.5707963f + (ang_span * (float)s) / (float)SEGS;
		float px = (x + w - cr) + cosf(ang) * cr;
		float py = (y + cr) + sinf(ang) * cr;
		float t = (py - y) / gh;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		verts[p].position.x = px; verts[p].position.y = py;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb;
		verts[p].color.a = fat + (fab - fat) * t;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}

	/* Right straight edge bottom corner when gloss extends below top corner radius */
	if (gh > cr)
	{
		verts[p].position.x = x + w; verts[p].position.y = y + gh;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb; verts[p].color.a = fab;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}
	for (i = 0; i < (p - 1); i++)
	{
		indices[i * 3 + 0] = 0;
		indices[i * 3 + 1] = 1 + i;
		indices[i * 3 + 2] = 1 + ((i + 1) % (p - 1));
	}
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, verts, p, indices, (p - 1) * 3);
}

void fs_art_draw_rounded_bottom_vignette(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius, float frac,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_top, unsigned char a_bot)
{
	enum { SEGS = 10 };
	SDL_Vertex verts[1 + (SEGS + 1) * 2 + 2];
	int indices[((SEGS + 1) * 2 + 2) * 3];
	float cr, vh, y0, ang_span, fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
	float fat = a_top / 255.0f, fab = a_bot / 255.0f;
	int p = 1, s, i;
	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f || frac <= 0.02f) return;
	if (frac > 1.0f) frac = 1.0f;
	cr = clamp_radius(w, h, radius);
	vh = h * frac;
	y0 = y + h - vh;
	if (vh < cr)
	{
		float ratio = (cr - vh) / cr;
		if (ratio > 1.0f) ratio = 1.0f;
		if (ratio < -1.0f) ratio = -1.0f;
		ang_span = acosf(ratio);
	}
	else
	{
		ang_span = 1.5707963f;
	}

	verts[0].position.x = x + w * 0.5f;
	verts[0].position.y = y0 + vh * 0.5f;
	verts[0].color.r = fr; verts[0].color.g = fg; verts[0].color.b = fb; verts[0].color.a = (fat + fab) * 0.5f;
	verts[0].tex_coord.x = 0.0f; verts[0].tex_coord.y = 0.0f;

	/* Right straight edge top corner when vignette extends above bottom corner radius */
	if (vh > cr)
	{
		verts[p].position.x = x + w; verts[p].position.y = y0;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb; verts[p].color.a = fat;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}

	/* Right arc from top of vignette down to bottom-right tangent */
	for (s = 0; s <= SEGS; s++)
	{
		float ang = (1.5707963f - ang_span) + (ang_span * (float)s) / (float)SEGS;
		float px = (x + w - cr) + cosf(ang) * cr;
		float py = (y + h - cr) + sinf(ang) * cr;
		float t = (py - y0) / vh;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		verts[p].position.x = px; verts[p].position.y = py;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb;
		verts[p].color.a = fat + (fab - fat) * t;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}
	/* Left arc from bottom-left tangent up to top of vignette */
	for (s = 0; s <= SEGS; s++)
	{
		float ang = 1.5707963f + (ang_span * (float)s) / (float)SEGS;
		float px = (x + cr) + cosf(ang) * cr;
		float py = (y + h - cr) + sinf(ang) * cr;
		float t = (py - y0) / vh;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		verts[p].position.x = px; verts[p].position.y = py;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb;
		verts[p].color.a = fat + (fab - fat) * t;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}

	/* Left straight edge top corner when vignette extends above bottom corner radius */
	if (vh > cr)
	{
		verts[p].position.x = x; verts[p].position.y = y0;
		verts[p].color.r = fr; verts[p].color.g = fg; verts[p].color.b = fb; verts[p].color.a = fat;
		verts[p].tex_coord.x = 0.0f; verts[p].tex_coord.y = 0.0f;
		p++;
	}
	for (i = 0; i < (p - 1); i++)
	{
		indices[i * 3 + 0] = 0;
		indices[i * 3 + 1] = 1 + i;
		indices[i * 3 + 2] = 1 + ((i + 1) % (p - 1));
	}
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, verts, p, indices, (p - 1) * 3);
}

void fs_art_draw_rounded_top_texture(
	struct fs_art_ctx *art,
	SDL_Texture *tex,
	float x, float y, float w, float h, float radius,
	unsigned char mod_r, unsigned char mod_g, unsigned char mod_b, unsigned char alpha)
{
	enum { SEGS = 10, PERIM = (SEGS + 1) * 2 + 2 };
	SDL_Vertex verts[1 + PERIM];
	int indices[PERIM * 3];
	float tw = 0.0f, th = 0.0f, u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
	float cr, mr = mod_r / 255.0f, mg = mod_g / 255.0f, mb = mod_b / 255.0f, ma = alpha / 255.0f;
	int p = 1, s, i;
	if (!art || !art->renderer || !tex || w <= 2.0f || h <= 2.0f || alpha == 0) return;
	if (SDL_GetTextureSize(tex, &tw, &th) && tw > 0.0f && th > 0.0f)
	{
		float dst_ar = w / h, src_ar = tw / th;
		if (src_ar > dst_ar) { float keep = dst_ar / src_ar; u0 = (1.0f - keep) * 0.5f; u1 = 1.0f - u0; }
		else if (src_ar < dst_ar) { float keep = src_ar / dst_ar; v0 = (1.0f - keep) * 0.5f; v1 = 1.0f - v0; }
	}
	cr = clamp_radius(w, h, radius);
	if (cr > h) cr = h;

	verts[0].position.x = x + w * 0.5f; verts[0].position.y = y + h * 0.5f;
	verts[0].color.r = mr; verts[0].color.g = mg; verts[0].color.b = mb; verts[0].color.a = ma;
	verts[0].tex_coord.x = (u0 + u1) * 0.5f; verts[0].tex_coord.y = (v0 + v1) * 0.5f;

	for (s = 0; s <= SEGS; s++)
	{
		float ang = 3.1415926f + (1.5707963f * (float)s) / (float)SEGS;
		float px = (x + cr) + cosf(ang) * cr, py = (y + cr) + sinf(ang) * cr;
		verts[p].position.x = px; verts[p].position.y = py;
		verts[p].color = verts[0].color;
		verts[p].tex_coord.x = u0 + ((px - x) / w) * (u1 - u0);
		verts[p].tex_coord.y = v0 + ((py - y) / h) * (v1 - v0);
		p++;
	}
	for (s = 0; s <= SEGS; s++)
	{
		float ang = -1.5707963f + (1.5707963f * (float)s) / (float)SEGS;
		float px = (x + w - cr) + cosf(ang) * cr, py = (y + cr) + sinf(ang) * cr;
		verts[p].position.x = px; verts[p].position.y = py;
		verts[p].color = verts[0].color;
		verts[p].tex_coord.x = u0 + ((px - x) / w) * (u1 - u0);
		verts[p].tex_coord.y = v0 + ((py - y) / h) * (v1 - v0);
		p++;
	}
	/* Flat bottom-right and bottom-left corners */
	verts[p].position.x = x + w; verts[p].position.y = y + h;
	verts[p].color = verts[0].color;
	verts[p].tex_coord.x = u1; verts[p].tex_coord.y = v1; p++;
	verts[p].position.x = x; verts[p].position.y = y + h;
	verts[p].color = verts[0].color;
	verts[p].tex_coord.x = u0; verts[p].tex_coord.y = v1; p++;

	for (i = 0; i < (p - 1); i++)
	{
		indices[i * 3 + 0] = 0;
		indices[i * 3 + 1] = 1 + i;
		indices[i * 3 + 2] = 1 + ((i + 1) % (p - 1));
	}
	SDL_SetTextureColorMod(tex, mod_r, mod_g, mod_b);
	SDL_SetTextureAlphaMod(tex, alpha);
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, tex, verts, p, indices, (p - 1) * 3);
}

void fs_art_draw_radial_glow(
	struct fs_art_ctx *art,
	float cx, float cy, float rx, float ry,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_center)
{
	enum { SEGS = 32 };
	SDL_Vertex v[SEGS + 1];
	int idx[SEGS * 3];
	int i;
	float fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
	float fa = a_center / 255.0f;
	if (!art || !art->renderer || rx <= 1.0f || ry <= 1.0f || a_center == 0) return;
	memset(v, 0, sizeof(v));
	v[0].position.x = cx;
	v[0].position.y = cy;
	v[0].color.r = fr; v[0].color.g = fg; v[0].color.b = fb; v[0].color.a = fa;
	for (i = 0; i < SEGS; i++)
	{
		float ang = (float)i * 6.2831853f / (float)SEGS;
		v[i + 1].position.x = cx + cosf(ang) * rx;
		v[i + 1].position.y = cy + sinf(ang) * ry;
		v[i + 1].color.r = fr; v[i + 1].color.g = fg; v[i + 1].color.b = fb; v[i + 1].color.a = 0.0f;
		idx[i * 3 + 0] = 0;
		idx[i * 3 + 1] = i + 1;
		idx[i * 3 + 2] = (i + 1 < SEGS) ? (i + 2) : 1;
	}
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, v, SEGS + 1, idx, SEGS * 3);
}

void fs_art_draw_xbox_dot(
	struct fs_art_ctx *art,
	float cx, float cy, float radius,
	const char *letter,
	unsigned char r, unsigned char g, unsigned char b)
{
	float d = radius * 2.0f;
	int px, tw;
	struct fs_text_cache_entry *e;
	if (!art || !art->renderer || radius < 4.0f) return;
	fs_art_draw_rounded_box(art, cx - radius, cy - radius + 1.5f, d, d, radius, 0, 0, 0, 145);
	fs_art_draw_rounded_box(art, cx - radius, cy - radius, d, d, radius,
		fs_mix_u8(r, 0, 0.25f), fs_mix_u8(g, 0, 0.25f), fs_mix_u8(b, 0, 0.25f), 255);
	fs_art_draw_rounded_box(art, cx - radius + 1.5f, cy - radius + 1.5f, d - 3.0f, d - 3.0f, radius - 1.5f, r, g, b, 255);
	/* Crisp upper glass highlight crescent */
	fs_art_draw_rounded_box(art, cx - radius * 0.68f, cy - radius + 2.0f, radius * 1.36f, radius * 0.72f, radius * 0.36f,
		255, 255, 255, 118);
	fs_art_draw_rounded_outline(art, cx - radius, cy - radius, d, d, radius, 255, 255, 255, 195);
	if (letter && letter[0])
	{
		px = (int)(radius * 1.18f + 0.5f);
		if (px < 9) px = 9;
		e = get_or_rasterize_text(art, FS_FONT_BOLD, px, letter);
		tw = e ? e->w : fs_art_measure_text(art, FS_FONT_BOLD, px, letter);
		fs_art_draw_text(art, FS_FONT_BOLD, letter,
			cx - (float)tw * 0.5f + 0.5f, cy - (float)(e ? e->h : px) * 0.5f + 0.5f,
			px, 0, 0, 0, 185, d);
		fs_art_draw_text(art, FS_FONT_BOLD, letter,
			cx - (float)tw * 0.5f, cy - (float)(e ? e->h : px) * 0.5f - 0.5f,
			px, 255, 255, 255, 255, d);
	}
}

void fs_art_draw_blade_chrome_spine(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float rad,
	int is_right, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *num, const char *title, float s)
{
	const struct fs_theme_palette *T;
	int is_classic;
	unsigned char top_r, top_g, top_b;
	unsigned char bot_r, bot_g, bot_b;
	unsigned char ink_r, ink_g, ink_b;
	int num_px, num_w, lbl_px;
	float strip_x;
	if (!art || !art->renderer || w < 10.0f || h < 40.0f) return;
	T = fs_art_get_theme(art);
	is_classic = (T->short_name && _stricmp(T->short_name, "360 BLADES") == 0);

	/* Soft sculpted drop shadow behind the blade spine */
	fs_art_draw_shadow(art, x, y, w, h, hovered ? 12.0f : 8.0f, rad, hovered ? 145 : 105);

	if (is_classic)
	{
		/* Classic 360 brushed silver-titanium blades */
		top_r = hovered ? 248 : 230;
		top_g = hovered ? 250 : 235;
		top_b = hovered ? 253 : 241;
		bot_r = hovered ? 152 : 124;
		bot_g = hovered ? 160 : 132;
		bot_b = hovered ? 172 : 144;
		ink_r = 14; ink_g = 22; ink_b = 32;
	}
	else
	{
		/* Theme-aware anodized dark-gunmetal titanium blades (zero clashing white slabs!) */
		top_r = fs_mix_u8(hovered ? 62 : 44, T->surf_r, 0.35f);
		top_g = fs_mix_u8(hovered ? 76 : 56, T->surf_g, 0.35f);
		top_b = fs_mix_u8(hovered ? 96 : 74, T->surf_b, 0.35f);
		bot_r = fs_mix_u8(hovered ? 34 : 22, T->chrome_r, 0.40f);
		bot_g = fs_mix_u8(hovered ? 44 : 30, T->chrome_g, 0.40f);
		bot_b = fs_mix_u8(hovered ? 58 : 42, T->chrome_b, 0.40f);
		ink_r = 238; ink_g = 246; ink_b = 255;
	}

	/* 100% rounded-contour gradient & cylindrical sheen (ZERO square corner leaks!) */
	fs_art_draw_rounded_vgrad(art, x, y, w, h, rad, top_r, top_g, top_b, 255, bot_r, bot_g, bot_b, 255);
	if (is_right)
	{
		fs_art_draw_rounded_hgrad(art, x, y, w, h, rad, 0, 0, 0, is_classic ? 55 : 70, 255, 255, 255, hovered ? 52 : (is_classic ? 72 : 28));
	}
	else
	{
		fs_art_draw_rounded_hgrad(art, x, y, w, h, rad, 255, 255, 255, hovered ? 52 : (is_classic ? 72 : 28), 0, 0, 0, is_classic ? 55 : 70);
	}
	fs_art_draw_rounded_top_gloss(art, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, rad > 1.0f ? rad - 1.0f : rad, 0.16f,
		255, 255, 255, hovered ? 68 : (is_classic ? 82 : 34), 0);

	/* Outer crisp specular rim */
	fs_art_draw_rounded_outline(art, x, y, w, h, rad,
		hovered ? acc_r : (is_classic ? 248 : fs_mix_u8(152, T->border_r, 0.42f)),
		hovered ? acc_g : (is_classic ? 250 : fs_mix_u8(170, T->border_g, 0.42f)),
		hovered ? acc_b : (is_classic ? 252 : fs_mix_u8(194, T->border_b, 0.42f)),
		hovered ? 250 : (is_classic ? 225 : 210));

	/* Colored blade accent notch cleanly inset inside rounded top/bottom */
	strip_x = is_right ? (x + w - floorf(7.5f * s)) : (x + floorf(4.5f * s));
	fs_art_draw_rounded_box(art, strip_x, y + floorf(22.0f * s), floorf(3.0f * s), h - floorf(44.0f * s),
		floorf(1.5f * s), acc_r, acc_g, acc_b, hovered ? 255 : 220);

	/* Larger readable vertical label (blade numbers removed) */
	(void)num;
	(void)num_px;
	(void)num_w;
	if (title && title[0])
	{
		lbl_px = (int)(15.5f * s + 0.5f);
		if (lbl_px < 13) lbl_px = 13;
		fs_art_draw_text_vertical(art, FS_FONT_BOLD, title,
			x + w * 0.5f + (is_right ? -1.5f : 1.5f) * s, y + h * 0.44f, lbl_px,
			is_classic ? (hovered ? 31 : 75) : ink_r,
			is_classic ? (hovered ? 38 : 85) : ink_g,
			is_classic ? (hovered ? 46 : 96) : ink_b,
			hovered ? 255 : 242, h - floorf(76.0f * s));
	}
}

/* =========================================================================
 * Xbox 360 Blades (Build 1888) Curved Metallic & Halo CE Guide Primitives
 * ========================================================================= */

static float fs_smoothstep01(float t)
{
	if (t <= 0.0f) return 0.0f;
	if (t >= 1.0f) return 1.0f;
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float fs_art_blade_curve_x(float t, float bow, int is_right)
{
	return fs_blade_curve_x(t, bow, is_right);
}

float fs_art_blade_tab_ear(float t)
{
	return fs_blade_tab_ear(t);
}

float fs_art_guide_spine_x(float base_x, float y, float h, float bow, float bump_cy, float bump_r)
{
	float t = (h > 1.0f) ? (y / h) : 0.0f;
	float curve;
	float dy, bump = 0.0f, span;
	if (t < 0.0f) t = 0.0f;
	if (t > 1.0f) t = 1.0f;
	/* Gentle outward bow peaking near the upper-mid height */
	curve = sinf(3.14159265f * t) * bow;
	/* Smooth circular thumb-bump housing the 4-quadrant status ring */
	span = bump_r * 1.65f;
	dy = y - bump_cy;
	if (dy > -span && dy < span)
	{
		float u = dy / span;
		float dome = cosf(u * 1.5707963f);
		bump = dome * dome * bump_r * 0.92f;
	}
	return base_x + curve + bump;
}

void fs_art_draw_brushed_overlay(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char alpha)
{
	SDL_FRect dst;
	if (!art || !art->renderer || !art->brushed_tex || w <= 2.0f || h <= 2.0f || alpha == 0) return;
	dst.x = x; dst.y = y; dst.w = w; dst.h = h;
	SDL_SetTextureAlphaMod(art->brushed_tex, alpha);
	SDL_SetTextureColorMod(art->brushed_tex, 255, 255, 255);
	SDL_RenderTexture(art->renderer, art->brushed_tex, NULL, &dst);
}

static void draw_quad_ribbon_strip(
	SDL_Renderer *ren,
	const float *lx, const float *rx, const float *ys, int n,
	unsigned char lr0, unsigned char lg0, unsigned char lb0, unsigned char la0,
	unsigned char lr1, unsigned char lg1, unsigned char lb1, unsigned char la1,
	unsigned char rr0, unsigned char rg0, unsigned char rb0, unsigned char ra0,
	unsigned char rr1, unsigned char rg1, unsigned char rb1, unsigned char ra1)
{
	SDL_Vertex verts[208];
	int indices[624];
	int i;
	if (!ren || n < 2 || n > 104) return;
	for (i = 0; i < n; i++)
	{
		float t = (float)i / (float)(n - 1);
		float lr = ((float)lr0 + ((float)lr1 - (float)lr0) * t) / 255.0f;
		float lg = ((float)lg0 + ((float)lg1 - (float)lg0) * t) / 255.0f;
		float lb = ((float)lb0 + ((float)lb1 - (float)lb0) * t) / 255.0f;
		float la = ((float)la0 + ((float)la1 - (float)la0) * t) / 255.0f;
		float rr = ((float)rr0 + ((float)rr1 - (float)rr0) * t) / 255.0f;
		float rg = ((float)rg0 + ((float)rg1 - (float)rg0) * t) / 255.0f;
		float rb = ((float)rb0 + ((float)rb1 - (float)rb0) * t) / 255.0f;
		float ra = ((float)ra0 + ((float)ra1 - (float)ra0) * t) / 255.0f;
		int v0 = i * 2, v1 = i * 2 + 1;
		verts[v0].position.x = lx[i]; verts[v0].position.y = ys[i];
		verts[v0].color.r = lr; verts[v0].color.g = lg; verts[v0].color.b = lb; verts[v0].color.a = la;
		verts[v0].tex_coord.x = 0.0f; verts[v0].tex_coord.y = t;
		verts[v1].position.x = rx[i]; verts[v1].position.y = ys[i];
		verts[v1].color.r = rr; verts[v1].color.g = rg; verts[v1].color.b = rb; verts[v1].color.a = ra;
		verts[v1].tex_coord.x = 1.0f; verts[v1].tex_coord.y = t;
	}
	for (i = 0; i < n - 1; i++)
	{
		int v0 = i * 2, v1 = v0 + 1, v2 = v0 + 2, v3 = v0 + 3;
		indices[i * 6 + 0] = v0; indices[i * 6 + 1] = v1; indices[i * 6 + 2] = v3;
		indices[i * 6 + 3] = v0; indices[i * 6 + 4] = v3; indices[i * 6 + 5] = v2;
	}
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(ren, NULL, verts, n * 2, indices, (n - 1) * 6);
}

void fs_art_draw_curved_blade_spine_ex(
	struct fs_art_ctx *art,
	float lead_base_x, float y, float w, float h,
	float curve_dir, int depth_ord, int is_edge_flush, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *title, float s)
{
	enum { SEGS = 96 };
	const struct fs_theme_palette *T;
	int is_classic;
	int is_right = (curve_dir < 0.0f) ? 1 : 0;
	float bow = floorf(20.0f * s);
	float ear_w = floorf(9.0f * s);
	float x = is_right ? lead_base_x : (lead_base_x - w);
	float lx[SEGS + 1], rx[SEGS + 1], ys[SEGS + 1];
	float body_lx[SEGS + 1], body_rx[SEGS + 1];
	float slx[SEGS + 1], srx[SEGS + 1];
	float depth_k;
	unsigned char lt_r, lt_g, lt_b, lb_r, lb_g, lb_b;
	unsigned char rt_r, rt_g, rt_b, rb_r, rb_g, rb_b;
	unsigned char rim_t_r, rim_t_g, rim_t_b, rim_b_r, rim_b_g, rim_b_b;
	unsigned char ink_r, ink_g, ink_b;
	int i, lbl_px;
	char low_title[48];
	size_t ti;

	if (!art || !art->renderer || w < 10.0f || h < 40.0f) return;
	T = fs_art_get_theme(art);
	is_classic = (T->short_name && _stricmp(T->short_name, "360 BLADES") == 0);

	depth_k = (float)depth_ord * 0.22f;
	if (depth_k > 1.0f) depth_k = 1.0f;

	for (i = 0; i <= SEGS; i++)
	{
		float t = (float)i / (float)SEGS;
		float cx = curve_dir * (sinf(3.14159265f * t) * bow + fs_art_blade_tab_ear(t) * ear_w);
		float lead_x = lead_base_x + cx;
		ys[i] = y + h * t;
		if (is_right)
		{
			lx[i] = lead_x;
			rx[i] = is_edge_flush ? (lead_base_x + w + bow + 20.0f * s) : (lead_base_x + w + cx + 14.0f * s);
			body_lx[i] = lx[i] + 0.5f * s;
			body_rx[i] = rx[i];
			slx[i] = lx[i] - 12.0f * s;
			srx[i] = lx[i] + 2.0f * s;
		}
		else
		{
			lx[i] = (is_edge_flush || x <= 2.0f) ? 0.0f : (lead_base_x - w + cx - 14.0f * s);
			rx[i] = lead_x;
			body_lx[i] = lx[i];
			body_rx[i] = rx[i] - 0.5f * s;
			slx[i] = rx[i] - 2.0f * s;
			srx[i] = rx[i] + 12.0f * s;
		}
	}

	/* 1. Soft directional cast shadow tucked under the overlapping curved leading edge */
	if (is_right)
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, hovered ? 145 : 118, 0, 0, 0, hovered ? 145 : 118);
	else
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			0, 0, 0, hovered ? 145 : 118, 0, 0, 0, hovered ? 145 : 118,
			0, 0, 0, 0, 0, 0, 0, 0);

	/* 2. Bright depth-stepped brushed aluminum gradient (keeps grey inactive labels crisp on ALL blades!) */
	if (is_classic)
	{
		unsigned char bright_top = (unsigned char)((hovered ? 242 : 230) - (int)(depth_k * 34.0f));
		unsigned char bright_bot = (unsigned char)((hovered ? 204 : 192) - (int)(depth_k * 32.0f));
		unsigned char edge_top = (unsigned char)((hovered ? 216 : 204) - (int)(depth_k * 30.0f));
		unsigned char edge_bot = (unsigned char)((hovered ? 174 : 160) - (int)(depth_k * 28.0f));
		if (is_right)
		{
			lt_r = bright_top; lt_g = clamp_u8(bright_top + 4); lt_b = clamp_u8(bright_top + 9);
			lb_r = bright_bot; lb_g = clamp_u8(bright_bot + 5); lb_b = clamp_u8(bright_bot + 10);
			rt_r = edge_top;   rt_g = clamp_u8(edge_top + 4);   rt_b = clamp_u8(edge_top + 9);
			rb_r = edge_bot;   rb_g = clamp_u8(edge_bot + 5);   rb_b = clamp_u8(edge_bot + 10);
		}
		else
		{
			rt_r = bright_top; rt_g = clamp_u8(bright_top + 4); rt_b = clamp_u8(bright_top + 9);
			rb_r = bright_bot; rb_g = clamp_u8(bright_bot + 5); rb_b = clamp_u8(bright_bot + 10);
			lt_r = edge_top;   lt_g = clamp_u8(edge_top + 4);   lt_b = clamp_u8(edge_top + 9);
			lb_r = edge_bot;   lb_g = clamp_u8(edge_bot + 5);   lb_b = clamp_u8(edge_bot + 10);
		}
		ink_r = hovered ? 31 : 75;
		ink_g = hovered ? 38 : 85;
		ink_b = hovered ? 46 : 96;
	}
	else
	{
		unsigned char b0 = fs_mix_u8(hovered ? 74 : 58, T->surf_r, 0.40f);
		unsigned char g0 = fs_mix_u8(hovered ? 90 : 72, T->surf_g, 0.40f);
		unsigned char bl0 = fs_mix_u8(hovered ? 114 : 94, T->surf_b, 0.40f);
		lt_r = fs_mix_u8(b0, T->chrome_r, depth_k * 0.48f);
		lt_g = fs_mix_u8(g0, T->chrome_g, depth_k * 0.48f);
		lt_b = fs_mix_u8(bl0, T->chrome_b, depth_k * 0.48f);
		lb_r = fs_mix_u8(lt_r, 8, 0.35f);
		lb_g = fs_mix_u8(lt_g, 12, 0.35f);
		lb_b = fs_mix_u8(lt_b, 18, 0.35f);
		rt_r = fs_mix_u8(lt_r, 12, 0.25f);
		rt_g = fs_mix_u8(lt_g, 16, 0.25f);
		rt_b = fs_mix_u8(lt_b, 22, 0.25f);
		rb_r = fs_mix_u8(lb_r, 6, 0.25f);
		rb_g = fs_mix_u8(lb_g, 8, 0.25f);
		rb_b = fs_mix_u8(lb_b, 12, 0.25f);
		ink_r = hovered ? 255 : 196;
		ink_g = hovered ? 255 : 206;
		ink_b = hovered ? 255 : 220;
	}
	draw_quad_ribbon_strip(art->renderer, body_lx, body_rx, ys, SEGS + 1,
		lt_r, lt_g, lt_b, 255, lb_r, lb_g, lb_b, 255,
		rt_r, rt_g, rt_b, 255, rb_r, rb_g, rb_b, 255);

	/* 3. Subtle horizontal brushed-aluminum texture overlay */
	if (art->brushed_tex)
	{
		SDL_Vertex bverts[(SEGS + 1) * 2];
		int bind[SEGS * 6];
		for (i = 0; i <= SEGS; i++)
		{
			float t = (float)i / (float)SEGS;
			bverts[i * 2].position.x = body_lx[i]; bverts[i * 2].position.y = ys[i];
			bverts[i * 2].color.r = 1.0f; bverts[i * 2].color.g = 1.0f; bverts[i * 2].color.b = 1.0f; bverts[i * 2].color.a = 0.22f;
			bverts[i * 2].tex_coord.x = 0.0f; bverts[i * 2].tex_coord.y = t * 2.5f;
			bverts[i * 2 + 1].position.x = body_rx[i]; bverts[i * 2 + 1].position.y = ys[i];
			bverts[i * 2 + 1].color.r = 1.0f; bverts[i * 2 + 1].color.g = 1.0f; bverts[i * 2 + 1].color.b = 1.0f; bverts[i * 2 + 1].color.a = 0.14f;
			bverts[i * 2 + 1].tex_coord.x = 1.0f; bverts[i * 2 + 1].tex_coord.y = t * 2.5f;
		}
		for (i = 0; i < SEGS; i++)
		{
			int v0 = i * 2;
			bind[i * 6 + 0] = v0; bind[i * 6 + 1] = v0 + 1; bind[i * 6 + 2] = v0 + 3;
			bind[i * 6 + 3] = v0; bind[i * 6 + 4] = v0 + 3; bind[i * 6 + 5] = v0 + 2;
		}
		SDL_RenderGeometry(art->renderer, art->brushed_tex, bverts, (SEGS + 1) * 2, bind, SEGS * 6);
	}

	/* 4. Continuous 3-strip AA plateau specular rim */
	if (hovered)
	{
		rim_t_r = acc_r; rim_t_g = acc_g; rim_t_b = acc_b;
		rim_b_r = acc_r; rim_b_g = acc_g; rim_b_b = acc_b;
	}
	else
	{
		rim_t_r = is_classic ? 255 : fs_mix_u8(190, acc_r, 0.35f);
		rim_t_g = is_classic ? 255 : fs_mix_u8(205, acc_g, 0.35f);
		rim_t_b = is_classic ? 255 : fs_mix_u8(224, acc_b, 0.35f);
		rim_b_r = is_classic ? 226 : fs_mix_u8(140, acc_r, 0.35f);
		rim_b_g = is_classic ? 232 : fs_mix_u8(154, acc_g, 0.35f);
		rim_b_b = is_classic ? 238 : fs_mix_u8(172, acc_b, 0.35f);
	}
	if (is_right)
	{
		for (i = 0; i <= SEGS; i++) { slx[i] = lx[i] - 2.1f * s; srx[i] = lx[i] - 0.6f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			rim_t_r, rim_t_g, rim_t_b, 0,   rim_b_r, rim_b_g, rim_b_b, 0,
			rim_t_r, rim_t_g, rim_t_b, 255, rim_b_r, rim_b_g, rim_b_b, 255);
		for (i = 0; i <= SEGS; i++) { slx[i] = lx[i] - 0.6f * s; srx[i] = lx[i] + 0.6f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			rim_t_r, rim_t_g, rim_t_b, 255, rim_b_r, rim_b_g, rim_b_b, 255,
			rim_t_r, rim_t_g, rim_t_b, 255, rim_b_r, rim_b_g, rim_b_b, 255);
		for (i = 0; i <= SEGS; i++) { slx[i] = lx[i] + 0.6f * s; srx[i] = lx[i] + 3.0f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			rim_t_r, rim_t_g, rim_t_b, 248, rim_b_r, rim_b_g, rim_b_b, 248,
			rim_t_r, rim_t_g, rim_t_b, 0,   rim_b_r, rim_b_g, rim_b_b, 0);
	}
	else
	{
		for (i = 0; i <= SEGS; i++) { slx[i] = rx[i] - 3.0f * s; srx[i] = rx[i] - 0.6f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			rim_t_r, rim_t_g, rim_t_b, 0,   rim_b_r, rim_b_g, rim_b_b, 0,
			rim_t_r, rim_t_g, rim_t_b, 248, rim_b_r, rim_b_g, rim_b_b, 248);
		for (i = 0; i <= SEGS; i++) { slx[i] = rx[i] - 0.6f * s; srx[i] = rx[i] + 0.6f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			rim_t_r, rim_t_g, rim_t_b, 255, rim_b_r, rim_b_g, rim_b_b, 255,
			rim_t_r, rim_t_g, rim_t_b, 255, rim_b_r, rim_b_g, rim_b_b, 255);
		for (i = 0; i <= SEGS; i++) { slx[i] = rx[i] + 0.6f * s; srx[i] = rx[i] + 2.1f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			rim_t_r, rim_t_g, rim_t_b, 255, rim_b_r, rim_b_g, rim_b_b, 255,
			rim_t_r, rim_t_g, rim_t_b, 0,   rim_b_r, rim_b_g, rim_b_b, 0);
	}

	/* 5. Milled inner channel groove centered at 4.2*s */
	if (is_right)
	{
		for (i = 0; i <= SEGS; i++) { slx[i] = lx[i] + 2.4f * s; srx[i] = lx[i] + 4.2f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			14, 18, 24, 0,  14, 18, 24, 0,
			14, 18, 24, 62, 14, 18, 24, 62);
		for (i = 0; i <= SEGS; i++) { slx[i] = lx[i] + 4.2f * s; srx[i] = lx[i] + 6.0f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			14, 18, 24, 62, 14, 18, 24, 62,
			14, 18, 24, 0,  14, 18, 24, 0);
	}
	else
	{
		for (i = 0; i <= SEGS; i++) { slx[i] = rx[i] - 6.0f * s; srx[i] = rx[i] - 4.2f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			14, 18, 24, 0,  14, 18, 24, 0,
			14, 18, 24, 62, 14, 18, 24, 62);
		for (i = 0; i <= SEGS; i++) { slx[i] = rx[i] - 4.2f * s; srx[i] = rx[i] - 2.4f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			14, 18, 24, 62, 14, 18, 24, 62,
			14, 18, 24, 0,  14, 18, 24, 0);
	}

	/* 6. Colored indicator pill nestled cleanly at t = 0.115 + curved engraved label (ZERO blade numbers!) */
	{
		float pill_t = 0.115f;
		float pill_cx = lead_base_x + curve_dir * (sinf(3.14159265f * pill_t) * bow + fs_art_blade_tab_ear(pill_t) * ear_w) - curve_dir * (19.5f * s);
		float bar_y = y + h * pill_t;
		fs_art_draw_rounded_box(art, pill_cx - 9.5f * s, bar_y - 1.8f * s, 19.0f * s, 3.6f * s, 1.8f * s,
			acc_r, acc_g, acc_b, hovered ? 255 : 230);

		if (title && title[0])
		{
			for (ti = 0; title[ti] && ti + 1 < sizeof(low_title); ti++)
			{
				char ch = title[ti];
				low_title[ti] = (is_classic && ch >= 'A' && ch <= 'Z') ? (char)(ch - 'A' + 'a') : ch;
			}
			low_title[ti] = '\0';
			lbl_px = (int)(16.0f * s + 0.5f);
			if (lbl_px < 13) lbl_px = 13;
			fs_art_draw_text_curved_blade(art, FS_FONT_BOLD, low_title,
				lead_base_x, y, h, bow, ear_w, curve_dir, s, lbl_px,
				ink_r, ink_g, ink_b, hovered ? 255 : 245, is_classic ? 1 : 0);
		}
	}
}

void fs_art_draw_curved_blade_spine(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int is_right, int depth_ord, int is_edge_flush, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *num, const char *title, float s)
{
	(void)num;
	fs_art_draw_curved_blade_spine_ex(art,
		is_right ? x : (x + w), y, w, h,
		is_right ? -1.0f : 1.0f, depth_ord, is_edge_flush, hovered,
		acc_r, acc_g, acc_b, title, s);
}

void fs_art_draw_curved_page_wipe(
	struct fs_art_ctx *art,
	SDL_Texture *page_tex,
	float tex_w, float tex_h,
	float top_y, float body_h,
	float lead_x, float end_lead_x,
	float clip_l, float clip_r,
	int going_right, float at,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *title, float s)
{
	enum { SEGS = 96 };
	const struct fs_theme_palette *T;
	int is_classic;
	float bow = floorf(20.0f * s);
	float ear_w = floorf(9.0f * s);
	float curve_dir = going_right ? -1.0f : 1.0f;
	float page_dx = lead_x - end_lead_x;
	float ys[SEGS + 1], seam[SEGS + 1];
	float slx[SEGS + 1], srx[SEGS + 1];
	SDL_Vertex verts[(SEGS + 1) * 2];
	int indices[SEGS * 6];
	float lip_fade;
	int i;

	(void)title;
	if (!art || !art->renderer || !page_tex || tex_w < 16.0f || tex_h < 16.0f || body_h < 40.0f) return;
	T = fs_art_get_theme(art);
	is_classic = (T->short_name && _stricmp(T->short_name, "360 BLADES") == 0);

	for (i = 0; i <= SEGS; i++)
	{
		float t = (float)i / (float)SEGS;
		ys[i] = top_y + body_h * t;
		seam[i] = lead_x + curve_dir * (sinf(3.14159265f * t) * bow + fs_art_blade_tab_ear(t) * ear_w);
	}

	/* 1. Curved drop shadow cast ahead onto the receding old blade underneath */
	if (going_right)
	{
		for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] - 30.0f * s; srx[i] = seam[i] + 2.0f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			0, 0, 0, 0,   0, 0, 0, 0,
			0, 0, 0, 165, 0, 0, 0, 165);
	}
	else
	{
		for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] - 2.0f * s; srx[i] = seam[i] + 30.0f * s; }
		draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
			0, 0, 0, 165, 0, 0, 0, 165,
			0, 0, 0, 0,   0, 0, 0, 0);
	}

	/* 2. Textured curved opening page sweeping cleanly over the old page */
	for (i = 0; i <= SEGS; i++)
	{
		float x0 = going_right ? seam[i] : clip_l;
		float x1 = going_right ? clip_r : seam[i];
		float u0, u1, tv;
		int v0 = i * 2, v1 = v0 + 1;
		if (x1 < x0)
		{
			if (going_right) x0 = x1;
			else x1 = x0;
		}
		u0 = (x0 - page_dx) / tex_w;
		u1 = (x1 - page_dx) / tex_w;
		tv = ys[i] / tex_h;
		if (u0 < 0.0f) u0 = 0.0f;
		if (u0 > 1.0f) u0 = 1.0f;
		if (u1 < 0.0f) u1 = 0.0f;
		if (u1 > 1.0f) u1 = 1.0f;
		if (tv < 0.0f) tv = 0.0f;
		if (tv > 1.0f) tv = 1.0f;
		verts[v0].position.x = x0; verts[v0].position.y = ys[i];
		verts[v0].color.r = 1.0f; verts[v0].color.g = 1.0f; verts[v0].color.b = 1.0f; verts[v0].color.a = 1.0f;
		verts[v0].tex_coord.x = u0; verts[v0].tex_coord.y = tv;
		verts[v1].position.x = x1; verts[v1].position.y = ys[i];
		verts[v1].color.r = 1.0f; verts[v1].color.g = 1.0f; verts[v1].color.b = 1.0f; verts[v1].color.a = 1.0f;
		verts[v1].tex_coord.x = u1; verts[v1].tex_coord.y = tv;
	}
	for (i = 0; i < SEGS; i++)
	{
		int v0 = i * 2, v1 = v0 + 1, v2 = v0 + 2, v3 = v0 + 3;
		indices[i * 6 + 0] = v0; indices[i * 6 + 1] = v1; indices[i * 6 + 2] = v3;
		indices[i * 6 + 3] = v0; indices[i * 6 + 4] = v3; indices[i * 6 + 5] = v2;
	}
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, page_tex, verts, (SEGS + 1) * 2, indices, SEGS * 6);

	/* 3. Sculpted curved brushed-aluminum leading lip / pulling handle fading smoothly into rest */
	lip_fade = (at < 0.70f) ? 1.0f : (1.0f - (at - 0.70f) / 0.30f);
	if (lip_fade < 0.0f) lip_fade = 0.0f;
	if (lip_fade > 1.0f) lip_fade = 1.0f;
	if (lip_fade > 0.02f)
	{
		float lip_w = floorf(26.0f * s);
		unsigned char a_hi = (unsigned char)(238.0f * lip_fade);
		unsigned char a_lo = (unsigned char)(24.0f * lip_fade);
		unsigned char a_acc = (unsigned char)(230.0f * lip_fade);
		unsigned char a_rim = (unsigned char)(255.0f * lip_fade);
		unsigned char bt_r = is_classic ? 236 : fs_mix_u8(T->chrome_r, acc_r, 0.25f);
		unsigned char bt_g = is_classic ? 240 : fs_mix_u8(T->chrome_g, acc_g, 0.25f);
		unsigned char bt_b = is_classic ? 245 : fs_mix_u8(T->chrome_b, acc_b, 0.25f);
		unsigned char bb_r = is_classic ? 194 : T->chrome_r;
		unsigned char bb_g = is_classic ? 200 : T->chrome_g;
		unsigned char bb_b = is_classic ? 208 : T->chrome_b;
		if (going_right)
		{
			for (i = 0; i <= SEGS; i++) { slx[i] = seam[i]; srx[i] = seam[i] + lip_w; }
			draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
				bt_r, bt_g, bt_b, a_hi, bb_r, bb_g, bb_b, a_hi,
				bt_r, bt_g, bt_b, a_lo, bb_r, bb_g, bb_b, a_lo);
			for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] + 5.0f * s; srx[i] = seam[i] + 8.5f * s; }
			draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
				acc_r, acc_g, acc_b, a_acc, acc_r, acc_g, acc_b, a_acc,
				acc_r, acc_g, acc_b, a_acc, acc_r, acc_g, acc_b, a_acc);
			for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] - 0.8f * s; srx[i] = seam[i] + 1.4f * s; }
			draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
				255, 255, 255, a_rim, 236, 244, 252, a_rim,
				255, 255, 255, a_rim, 236, 244, 252, a_rim);
		}
		else
		{
			for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] - lip_w; srx[i] = seam[i]; }
			draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
				bt_r, bt_g, bt_b, a_lo, bb_r, bb_g, bb_b, a_lo,
				bt_r, bt_g, bt_b, a_hi, bb_r, bb_g, bb_b, a_hi);
			for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] - 8.5f * s; srx[i] = seam[i] - 5.0f * s; }
			draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
				acc_r, acc_g, acc_b, a_acc, acc_r, acc_g, acc_b, a_acc,
				acc_r, acc_g, acc_b, a_acc, acc_r, acc_g, acc_b, a_acc);
			for (i = 0; i <= SEGS; i++) { slx[i] = seam[i] - 1.4f * s; srx[i] = seam[i] + 0.8f * s; }
			draw_quad_ribbon_strip(art->renderer, slx, srx, ys, SEGS + 1,
				255, 255, 255, a_rim, 236, 244, 252, a_rim,
				255, 255, 255, a_rim, 236, 244, 252, a_rim);
		}
	}
}

void fs_art_draw_curved_bezel_bar(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int is_top, int is_classic, float s)
{
	const struct fs_theme_palette *T;
	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f) return;
	T = fs_art_get_theme(art);
	if (is_classic)
	{
		if (is_top)
		{
			fs_art_draw_vgrad2(art, x, y, w, h, 88, 95, 92, 255, 42, 48, 46, 255);
			fs_art_draw_brushed_overlay(art, x, y, w, h, 38);
			fs_art_draw_vgrad(art, x, y, w, h * 0.34f, 255, 255, 255, 44, 0);
			fs_art_fill_rect(art->renderer, x, y + h - 2.0f, w, 2.0f, 226, 232, 238, 220);
			fs_art_draw_vgrad(art, x, y + h, w, floorf(12.0f * s), 0, 0, 0, 128, 0);
		}
		else
		{
			fs_art_draw_vgrad(art, x, y - floorf(10.0f * s), w, floorf(10.0f * s), 0, 0, 0, 0, 118);
			fs_art_draw_vgrad2(art, x, y, w, h, 62, 68, 65, 255, 32, 37, 36, 255);
			fs_art_draw_brushed_overlay(art, x, y, w, h, 34);
			fs_art_fill_rect(art->renderer, x, y, w, 2.0f, 226, 232, 238, 210);
		}
	}
	else
	{
		unsigned char r0 = fs_mix_u8(T->chrome_r, 64, 0.28f);
		unsigned char g0 = fs_mix_u8(T->chrome_g, 80, 0.28f);
		unsigned char b0 = fs_mix_u8(T->chrome_b, 102, 0.28f);
		if (is_top)
		{
			fs_art_draw_vgrad2(art, x, y, w, h, r0, g0, b0, 252, T->chrome_r, T->chrome_g, T->chrome_b, 252);
			fs_art_draw_brushed_overlay(art, x, y, w, h, 26);
			fs_art_draw_vgrad(art, x, y, w, h * 0.34f, 255, 255, 255, 30, 0);
			fs_art_fill_rect(art->renderer, x, y + h - 2.0f, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 200);
			fs_art_draw_vgrad(art, x, y + h, w, floorf(10.0f * s), 0, 0, 0, 115, 0);
		}
		else
		{
			fs_art_draw_vgrad(art, x, y - floorf(8.0f * s), w, floorf(8.0f * s), 0, 0, 0, 0, 105);
			fs_art_draw_vgrad2(art, x, y, w, h, r0, g0, b0, 252, T->chrome_r, T->chrome_g, T->chrome_b, 252);
			fs_art_draw_brushed_overlay(art, x, y, w, h, 24);
			fs_art_fill_rect(art->renderer, x, y, w, 2.0f, T->pri_r, T->pri_g, T->pri_b, 185);
		}
	}
}

void fs_art_draw_blades_focus_card(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float rad,
	int ce_style,
	unsigned char glow_r, unsigned char glow_g, unsigned char glow_b,
	int hovered)
{
	if (!art || !art->renderer || w <= 4.0f || h <= 4.0f) return;
	/* Soft luminous under-edge glow bleeding below focused card (signature 360 Blades 1888 cue) */
	fs_art_draw_radial_glow(art, x + w * 0.5f, y + h + 2.0f, w * 0.48f, 14.0f,
		glow_r, glow_g, glow_b, hovered ? 165 : 132);
	fs_art_draw_shadow(art, x, y, w, h, 10.0f, rad, 128);
	if (ce_style)
	{
		/* Frosted luminous ice-blue/white Halo CE focus card */
		fs_art_draw_rounded_vgrad(art, x, y, w, h, rad,
			236, 248, 255, 252,
			190, 228, 250, 252);
		fs_art_draw_rounded_top_gloss(art, x + 1.5f, y + 1.5f, w - 3.0f, h - 3.0f,
			rad > 1.5f ? rad - 1.5f : rad, 0.44f, 255, 255, 255, 138, 0);
		fs_art_draw_rounded_outline(art, x, y, w, h, rad, 152, 226, 255, 255);
		fs_art_draw_rounded_outline(art, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f,
			rad > 1.0f ? rad - 1.0f : rad, 255, 255, 255, 195);
	}
	else
	{
		/* Classic 2005 Xbox 360 Blades frosted ivory-silver focus card */
		fs_art_draw_rounded_vgrad(art, x, y, w, h, rad,
			248, 250, 246, 252,
			218, 226, 214, 252);
		fs_art_draw_rounded_top_gloss(art, x + 1.5f, y + 1.5f, w - 3.0f, h - 3.0f,
			rad > 1.5f ? rad - 1.5f : rad, 0.46f, 255, 255, 255, 165, 0);
		fs_art_draw_rounded_outline(art, x, y, w, h, rad, 255, 255, 255, 255);
		fs_art_fill_rect(art->renderer, x + rad, y + h - 2.0f, w - rad * 2.0f, 2.0f, glow_r, glow_g, glow_b, 210);
	}
}

void fs_art_draw_ring_of_light(
	struct fs_art_ctx *art,
	float cx, float cy, float radius,
	unsigned char r, unsigned char g, unsigned char b,
	int active_quads)
{
	enum { QSEGS = 8 };
	float r_in = radius * 0.56f;
	float r_out = radius;
	int q, i;
	if (!art || !art->renderer || radius < 4.0f) return;

	/* Soft recessed dark ring socket */
	fs_art_draw_rounded_box(art, cx - r_out - 2.0f, cy - r_out - 2.0f,
		(r_out + 2.0f) * 2.0f, (r_out + 2.0f) * 2.0f, r_out + 2.0f, 8, 16, 24, 185);
	fs_art_draw_radial_glow(art, cx, cy, r_out * 1.45f, r_out * 1.45f, r, g, b, 118);

	/* 4 glowing quadrant arcs with crisp dark divider gaps */
	for (q = 0; q < 4; q++)
	{
		SDL_Vertex verts[(QSEGS + 1) * 2];
		int idx[QSEGS * 6];
		float a_start = -1.5707963f + (float)q * 1.5707963f + 0.14f;
		float a_end   = -1.5707963f + (float)(q + 1) * 1.5707963f - 0.14f;
		int lit = (active_quads & (1 << q)) ? 1 : 0;
		float cr = lit ? (r / 255.0f) : 0.28f;
		float cg = lit ? (g / 255.0f) : 0.34f;
		float cb = lit ? (b / 255.0f) : 0.40f;
		float ca = lit ? 0.98f : 0.55f;
		for (i = 0; i <= QSEGS; i++)
		{
			float ang = a_start + (a_end - a_start) * ((float)i / (float)QSEGS);
			float cs = cosf(ang), sn = sinf(ang);
			int v0 = i * 2, v1 = v0 + 1;
			verts[v0].position.x = cx + cs * r_in;  verts[v0].position.y = cy + sn * r_in;
			verts[v0].color.r = cr; verts[v0].color.g = cg; verts[v0].color.b = cb; verts[v0].color.a = ca;
			verts[v0].tex_coord.x = 0.0f; verts[v0].tex_coord.y = 0.0f;
			verts[v1].position.x = cx + cs * r_out; verts[v1].position.y = cy + sn * r_out;
			verts[v1].color.r = lit ? ((cr + 1.0f) * 0.5f) : cr;
			verts[v1].color.g = lit ? ((cg + 1.0f) * 0.5f) : cg;
			verts[v1].color.b = lit ? ((cb + 1.0f) * 0.5f) : cb;
			verts[v1].color.a = ca;
			verts[v1].tex_coord.x = 0.0f; verts[v1].tex_coord.y = 0.0f;
		}
		for (i = 0; i < QSEGS; i++)
		{
			int v0 = i * 2;
			idx[i * 6 + 0] = v0; idx[i * 6 + 1] = v0 + 1; idx[i * 6 + 2] = v0 + 3;
			idx[i * 6 + 3] = v0; idx[i * 6 + 4] = v0 + 3; idx[i * 6 + 5] = v0 + 2;
		}
		SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
		SDL_RenderGeometry(art->renderer, NULL, verts, (QSEGS + 1) * 2, idx, QSEGS * 6);
	}
	/* Inner frosted center dome */
	fs_art_draw_rounded_box(art, cx - r_in * 0.78f, cy - r_in * 0.78f,
		r_in * 1.56f, r_in * 1.56f, r_in * 0.78f, 18, 30, 44, 240);
	fs_art_draw_rounded_outline(art, cx - r_in * 0.78f, cy - r_in * 0.78f,
		r_in * 1.56f, r_in * 1.56f, r_in * 0.78f, r, g, b, 155);
}

void fs_art_draw_curved_guide_shell(
	struct fs_art_ctx *art,
	float guide_w, float h,
	float bow, float bump_cy, float bump_r,
	int ce_style,
	unsigned char ring_r, unsigned char ring_g, unsigned char ring_b,
	float s)
{
	enum { SEGS = 96 };
	float lx[SEGS + 1], rx[SEGS + 1], sp_lx[SEGS + 1], sp_rx[SEGS + 1], ys[SEGS + 1];
	float spine_w = floorf(34.0f * s);
	float cap_h = floorf(56.0f * s);
	float bot_h = floorf(62.0f * s);
	int i;

	if (!art || !art->renderer || guide_w < 120.0f || h < 200.0f) return;

	for (i = 0; i <= SEGS; i++)
	{
		float y = h * ((float)i / (float)SEGS);
		float edge_x = fs_art_guide_spine_x(guide_w - spine_w * 0.65f, y, h, bow, bump_cy, bump_r);
		ys[i] = y;
		lx[i] = 0.0f;
		rx[i] = edge_x;
		sp_lx[i] = edge_x - spine_w;
		sp_rx[i] = edge_x + 2.0f;
	}

	/* 1. Soft right-side shadow outside the curved spine (visible inside previews / dim backdrop) */
	{
		float sh_l[SEGS + 1], sh_r[SEGS + 1];
		for (i = 0; i <= SEGS; i++) { sh_l[i] = rx[i] - 2.0f; sh_r[i] = rx[i] + 18.0f * s; }
		draw_quad_ribbon_strip(art->renderer, sh_l, sh_r, ys, SEGS + 1,
			0, 0, 0, 145, 0, 0, 0, 145, 0, 0, 0, 0, 0, 0, 0, 0);
	}

	/* 2. Main Guide Blade Interior Body */
	if (ce_style)
		draw_quad_ribbon_strip(art->renderer, lx, sp_lx, ys, SEGS + 1,
			6, 22, 48, 250, 4, 15, 34, 250,
			12, 40, 82, 248, 8, 26, 54, 248);
	else
		draw_quad_ribbon_strip(art->renderer, lx, sp_lx, ys, SEGS + 1,
			184, 190, 194, 255, 162, 168, 174, 255,
			206, 212, 216, 255, 176, 182, 188, 255);

	/* Subtle brushed grain & (for CE) horizontal hologram scanlines */
	if (art->brushed_tex)
	{
		SDL_Vertex bverts[(SEGS + 1) * 2];
		int bind[SEGS * 6];
		for (i = 0; i <= SEGS; i++)
		{
			float t = (float)i / (float)SEGS;
			bverts[i * 2].position.x = 0.0f; bverts[i * 2].position.y = ys[i];
			bverts[i * 2].color.r = 1.0f; bverts[i * 2].color.g = 1.0f; bverts[i * 2].color.b = 1.0f;
			bverts[i * 2].color.a = ce_style ? 0.14f : 0.28f;
			bverts[i * 2].tex_coord.x = 0.0f; bverts[i * 2].tex_coord.y = t * 3.0f;
			bverts[i * 2 + 1].position.x = sp_lx[i]; bverts[i * 2 + 1].position.y = ys[i];
			bverts[i * 2 + 1].color.r = 1.0f; bverts[i * 2 + 1].color.g = 1.0f; bverts[i * 2 + 1].color.b = 1.0f;
			bverts[i * 2 + 1].color.a = ce_style ? 0.12f : 0.22f;
			bverts[i * 2 + 1].tex_coord.x = 1.0f; bverts[i * 2 + 1].tex_coord.y = t * 3.0f;
		}
		for (i = 0; i < SEGS; i++)
		{
			int v0 = i * 2;
			bind[i * 6 + 0] = v0; bind[i * 6 + 1] = v0 + 1; bind[i * 6 + 2] = v0 + 3;
			bind[i * 6 + 3] = v0; bind[i * 6 + 4] = v0 + 3; bind[i * 6 + 5] = v0 + 2;
		}
		SDL_RenderGeometry(art->renderer, art->brushed_tex, bverts, (SEGS + 1) * 2, bind, SEGS * 6);
	}
	if (ce_style)
	{
		fs_art_draw_scanlines(art, 0.0f, cap_h, guide_w - spine_w, h - cap_h - bot_h, 4.0f, 38);
		fs_art_draw_radial_glow(art, guide_w * 0.35f, h * 0.22f, guide_w * 0.55f, h * 0.28f, 64, 178, 255, 42);
	}

	/* 3. Curved Top Cap Bezel & Bottom Cap Bezel */
	{
		float tx[8], trx[8], tys[8];
		for (i = 0; i < 8; i++)
		{
			float y = cap_h * ((float)i / 7.0f);
			tys[i] = y;
			tx[i] = 0.0f;
			trx[i] = fs_art_guide_spine_x(guide_w - spine_w * 0.65f, y, h, bow, bump_cy, bump_r) - spine_w;
		}
		if (ce_style)
			draw_quad_ribbon_strip(art->renderer, tx, trx, tys, 8,
				12, 34, 68, 252, 6, 20, 44, 252,
				18, 48, 92, 252, 10, 28, 56, 252);
		else
			draw_quad_ribbon_strip(art->renderer, tx, trx, tys, 8,
				112, 120, 104, 255, 86, 94, 80, 255,
				132, 140, 124, 255, 96, 104, 90, 255);
		fs_art_fill_rect(art->renderer, 0.0f, cap_h - 1.5f, trx[7], 2.0f,
			ce_style ? 98 : 238, ce_style ? 198 : 242, ce_style ? 255 : 246, 210);

		for (i = 0; i < 8; i++)
		{
			float y = (h - bot_h) + bot_h * ((float)i / 7.0f);
			tys[i] = y;
			tx[i] = 0.0f;
			trx[i] = fs_art_guide_spine_x(guide_w - spine_w * 0.65f, y, h, bow, bump_cy, bump_r) - spine_w;
		}
		if (ce_style)
			draw_quad_ribbon_strip(art->renderer, tx, trx, tys, 8,
				8, 24, 52, 252, 4, 14, 30, 252,
				14, 38, 76, 252, 7, 19, 40, 252);
		else
			draw_quad_ribbon_strip(art->renderer, tx, trx, tys, 8,
				96, 104, 90, 255, 72, 78, 66, 255,
				116, 124, 110, 255, 82, 90, 76, 255);
		fs_art_fill_rect(art->renderer, 0.0f, h - bot_h, trx[0], 2.0f,
			ce_style ? 98 : 238, ce_style ? 198 : 242, ce_style ? 255 : 246, 195);
	}

	/* 4. Sculpted Curved Metallic Spine Ribbon (tuck right edge 0.5*s under AA plateau rim) */
	{
		float sp_body_rx[SEGS + 1];
		for (i = 0; i <= SEGS; i++) sp_body_rx[i] = sp_rx[i] - 0.5f * s;
		if (ce_style)
			draw_quad_ribbon_strip(art->renderer, sp_lx, sp_body_rx, ys, SEGS + 1,
				28, 62, 108, 255, 16, 40, 74, 255,
				12, 32, 62, 255, 8, 22, 44, 255);
		else
			draw_quad_ribbon_strip(art->renderer, sp_lx, sp_body_rx, ys, SEGS + 1,
				224, 228, 232, 255, 196, 200, 206, 255,
				148, 154, 162, 255, 124, 130, 138, 255);
	}

	/* Symmetrical soft 2-strip inner rim along sp_lx & 3-strip AA plateau rim along sp_rx */
	{
		float rl[SEGS + 1], rr[SEGS + 1];
		for (i = 0; i <= SEGS; i++) { rl[i] = sp_lx[i] - 1.2f * s; rr[i] = sp_lx[i]; }
		draw_quad_ribbon_strip(art->renderer, rl, rr, ys, SEGS + 1,
			ce_style ? 124 : 250, ce_style ? 214 : 252, ce_style ? 255 : 255, 0,
			ce_style ? 72 : 210,  ce_style ? 168 : 216, ce_style ? 235 : 220, 0,
			ce_style ? 124 : 250, ce_style ? 214 : 252, ce_style ? 255 : 255, 205,
			ce_style ? 72 : 210,  ce_style ? 168 : 216, ce_style ? 235 : 220, 195);
		for (i = 0; i <= SEGS; i++) { rl[i] = sp_lx[i]; rr[i] = sp_lx[i] + 2.4f * s; }
		draw_quad_ribbon_strip(art->renderer, rl, rr, ys, SEGS + 1,
			ce_style ? 124 : 250, ce_style ? 214 : 252, ce_style ? 255 : 255, 205,
			ce_style ? 72 : 210,  ce_style ? 168 : 216, ce_style ? 235 : 220, 195,
			ce_style ? 40 : 190,  ce_style ? 110 : 196, ce_style ? 170 : 202, 0,
			ce_style ? 40 : 170,  ce_style ? 110 : 176, ce_style ? 170 : 182, 0);

		/* 3-strip AA plateau rim along sp_rx burying tucked body edge at sp_rx - 0.5*s */
		for (i = 0; i <= SEGS; i++) { rl[i] = sp_rx[i] - 3.0f * s; rr[i] = sp_rx[i] - 0.6f * s; }
		draw_quad_ribbon_strip(art->renderer, rl, rr, ys, SEGS + 1,
			ce_style ? 160 : 255, ce_style ? 228 : 255, ce_style ? 255 : 255, 0,
			ce_style ? 96 : 230,  ce_style ? 186 : 235, ce_style ? 250 : 240, 0,
			ce_style ? 180 : 255, ce_style ? 236 : 255, ce_style ? 255 : 255, 245,
			ce_style ? 120 : 235, ce_style ? 200 : 240, ce_style ? 255 : 245, 235);
		for (i = 0; i <= SEGS; i++) { rl[i] = sp_rx[i] - 0.6f * s; rr[i] = sp_rx[i] + 0.6f * s; }
		draw_quad_ribbon_strip(art->renderer, rl, rr, ys, SEGS + 1,
			ce_style ? 180 : 255, ce_style ? 236 : 255, ce_style ? 255 : 255, 255,
			ce_style ? 120 : 235, ce_style ? 200 : 240, ce_style ? 255 : 245, 255,
			ce_style ? 180 : 255, ce_style ? 236 : 255, ce_style ? 255 : 255, 255,
			ce_style ? 120 : 235, ce_style ? 200 : 240, ce_style ? 255 : 245, 255);
		for (i = 0; i <= SEGS; i++) { rl[i] = sp_rx[i] + 0.6f * s; rr[i] = sp_rx[i] + 2.1f * s; }
		draw_quad_ribbon_strip(art->renderer, rl, rr, ys, SEGS + 1,
			ce_style ? 180 : 255, ce_style ? 236 : 255, ce_style ? 255 : 255, 255,
			ce_style ? 120 : 235, ce_style ? 200 : 240, ce_style ? 255 : 245, 255,
			ce_style ? 180 : 255, ce_style ? 236 : 255, ce_style ? 255 : 255, 0,
			ce_style ? 120 : 235, ce_style ? 200 : 240, ce_style ? 255 : 245, 0);
	}

	/* 5. Glowing 4-Quadrant Status Ring tucked cleanly inside the circular thumb-bump */
	{
		float bump_edge = fs_art_guide_spine_x(guide_w - spine_w * 0.65f, bump_cy, h, bow, bump_cy, bump_r);
		float ring_cx = bump_edge - spine_w * 0.50f;
		fs_art_draw_ring_of_light(art, ring_cx, bump_cy, bump_r * 0.80f, ring_r, ring_g, ring_b, 0x0F);
	}

	/* Subtle Halo CE targeting corner brackets inside primary Guide blade */
	if (ce_style)
		fs_art_draw_ce_brackets(art, 10.0f * s, cap_h + 8.0f * s, guide_w - spine_w - 24.0f * s, h - cap_h - bot_h - 16.0f * s,
			14.0f * s, 1.5f * s, 124, 214, 255, 130);
}

void fs_art_draw_curved_subblade_shell(
	struct fs_art_ctx *art,
	float seam_x, float right_x, float top_y, float bot_y,
	float bow, int ce_style,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	float s)
{
	enum { SEGS = 96 };
	float lx[SEGS + 1], rx[SEGS + 1], ys[SEGS + 1];
	float sh_l[SEGS + 1], sh_r[SEGS + 1];
	float h = bot_y - top_y;
	int i;

	if (!art || !art->renderer || right_x - seam_x < 60.0f || h < 80.0f) return;

	for (i = 0; i <= SEGS; i++)
	{
		float t = (float)i / (float)SEGS;
		float corner_taper = 0.0f;
		if (t < 0.06f) corner_taper = (1.0f - fs_smoothstep01(t / 0.06f)) * 14.0f * s;
		else if (t > 0.94f) corner_taper = (1.0f - fs_smoothstep01((1.0f - t) / 0.06f)) * 14.0f * s;
		ys[i] = top_y + h * t;
		lx[i] = seam_x - 24.0f * s;
		rx[i] = right_x + sinf(3.14159265f * t) * bow - corner_taper;
		sh_l[i] = seam_x;
		sh_r[i] = seam_x + 28.0f * s;
	}

	/* Deep translucent Halo CE cobalt-sapphire frosted body (tuck right edge 0.5*s under AA plateau rim) */
	for (i = 0; i <= SEGS; i++) sh_r[i] = rx[i] - 0.5f * s;
	if (ce_style)
		draw_quad_ribbon_strip(art->renderer, lx, sh_r, ys, SEGS + 1,
			5, 18, 42, 244, 4, 14, 32, 244,
			10, 34, 68, 240, 7, 22, 46, 240);
	else
		draw_quad_ribbon_strip(art->renderer, lx, sh_r, ys, SEGS + 1,
			22, 34, 48, 246, 14, 24, 36, 246,
			34, 52, 72, 244, 22, 34, 48, 244);

	/* Cast shadow along left seam emerging from beneath the primary Guide spine */
	for (i = 0; i <= SEGS; i++) sh_r[i] = seam_x + 28.0f * s;
	draw_quad_ribbon_strip(art->renderer, sh_l, sh_r, ys, SEGS + 1,
		0, 0, 0, 145, 0, 0, 0, 145,
		0, 0, 0, 0, 0, 0, 0, 0);

	if (ce_style)
		fs_art_draw_scanlines(art, seam_x, top_y, (right_x - seam_x), h, 4.0f, 34);

	/* Top & bottom horizontal rim bars */
	fs_art_fill_rect(art->renderer, seam_x - 10.0f * s, top_y, right_x - seam_x - 4.0f * s, 2.0f, acc_r, acc_g, acc_b, 210);
	fs_art_fill_rect(art->renderer, seam_x - 10.0f * s, bot_y - 2.0f, right_x - seam_x - 4.0f * s, 2.0f, acc_r, acc_g, acc_b, 195);

	/* Glowing curved right outer rim: 3-strip AA plateau burying tucked body edge at rx - 0.5*s */
	for (i = 0; i <= SEGS; i++) { sh_l[i] = rx[i] - 3.0f * s; sh_r[i] = rx[i] - 0.6f * s; }
	draw_quad_ribbon_strip(art->renderer, sh_l, sh_r, ys, SEGS + 1,
		acc_r, acc_g, acc_b, 0, acc_r, acc_g, acc_b, 0,
		210, 244, 255, 245, acc_r, acc_g, acc_b, 235);
	for (i = 0; i <= SEGS; i++) { sh_l[i] = rx[i] - 0.6f * s; sh_r[i] = rx[i] + 0.6f * s; }
	draw_quad_ribbon_strip(art->renderer, sh_l, sh_r, ys, SEGS + 1,
		210, 244, 255, 255, acc_r, acc_g, acc_b, 255,
		210, 244, 255, 255, acc_r, acc_g, acc_b, 255);
	for (i = 0; i <= SEGS; i++) { sh_l[i] = rx[i] + 0.6f * s; sh_r[i] = rx[i] + 2.1f * s; }
	draw_quad_ribbon_strip(art->renderer, sh_l, sh_r, ys, SEGS + 1,
		210, 244, 255, 255, acc_r, acc_g, acc_b, 255,
		210, 244, 255, 0, acc_r, acc_g, acc_b, 0);

	if (ce_style)
		fs_art_draw_ce_brackets(art, seam_x + 12.0f * s, top_y + 10.0f * s, (right_x - seam_x) - 28.0f * s, h - 20.0f * s,
			16.0f * s, 1.5f * s, 166, 234, 255, 160);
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

void fs_art_draw_rounded_scanlines(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	float step, unsigned char alpha_scale)
{
	float ly, cr;
	unsigned char al;
	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f) return;
	if (step < 2.0f) step = 3.0f;
	al = (unsigned char)(((unsigned int)art->theme.scan_alpha * (unsigned int)alpha_scale) / 255U);
	if (al == 0) return;
	cr = radius > 0.5f ? clamp_radius(w, h, radius) : 0.0f;
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(art->renderer, art->theme.pri_r, art->theme.pri_g, art->theme.pri_b, al);
	for (ly = y; ly < y + h; ly += step)
	{
		float inset = 0.0f;
		if (cr > 0.5f)
		{
			if (ly < y + cr)
			{
				float dy = (y + cr) - ly;
				float inside = cr * cr - dy * dy;
				inset = (inside > 0.0f) ? (cr - sqrtf(inside)) : cr;
			}
			else if (ly > y + h - cr)
			{
				float dy = ly - (y + h - cr);
				float inside = cr * cr - dy * dy;
				inset = (inside > 0.0f) ? (cr - sqrtf(inside)) : cr;
			}
		}
		if (x + inset < x + w - inset)
			SDL_RenderLine(art->renderer, x + inset, ly, x + w - inset, ly);
	}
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
		enum { SEGS = 12, PERIM = SEGS * 4 + 4 };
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
	unsigned char eff_a = (bg_a >= 180 && bg_a < 238) ? 238 : bg_a;
	int bright_bg = fs_art_rgb_is_bright(bg_r, bg_g, bg_b);
	struct fs_text_cache_entry *e;
	float tx, ty;
	float rad = h * 0.5f;
	fs_art_draw_rounded_box(art, x, y, w, h, rad, bg_r, bg_g, bg_b, eff_a);
	if (h >= 16.0f && w >= 24.0f)
		fs_art_draw_rounded_top_gloss(art, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, rad > 1.0f ? rad - 1.0f : rad, 0.48f,
			255, 255, 255, bright_bg ? 58 : 26, 0);
	fs_art_draw_rounded_outline(art, x, y, w, h, rad, br_r, br_g, br_b, br_a > 210 ? br_a : 210);
	if (label && label[0])
	{
		fit_px = px_size < 11 ? 11 : px_size;
		while (fit_px > 10 && fs_art_measure_text(art, fid, fit_px, label) > (int)(w - 12.0f))
			fit_px--;
		e = get_or_rasterize_text(art, fid, fit_px, label);
		tw = e ? e->w : fs_art_measure_text(art, fid, fit_px, label);
		tx = x + (w - (float)tw) * 0.5f;
		if (tx < x + 6.0f) tx = x + 6.0f;
		ty = y + (h - (float)(e ? e->h : fit_px)) * 0.5f;
		if (!bright_bg)
			fs_art_draw_text(art, fid, label, tx, ty + 1.0f, fit_px, 0, 0, 0, 175, w - 10.0f);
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
	case FS_ED_FABERH2:         *r = 72;  *g = 168; *b = 255; break; /* Delta Halo Steel Blue */
	case FS_ED_FABERH3:         *r = 235; *g = 178; *b = 52;  break; /* Chief Gold */
	case FS_ED_FABERODST:       *r = 245; *g = 196; *b = 48;  break; /* VISR Amber */
	case FS_ED_FABERHR:         *r = 120; *g = 198; *b = 224; break; /* Noble Slate Teal */
	case FS_ED_OPENH2:          *r = 96;  *g = 165; *b = 250; break; /* OpenH2 Steel Blue */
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
	fs_art_draw_shadow(art, x, y, w, h, glow ? 14.0f : 9.0f, radius, glow ? 155 : 102);
	fs_art_draw_rounded_box(art, x, y, w, h, radius, T->panel_r, T->panel_g, T->panel_b, bg_a);
	/* Crisp upper glass reflection strictly clipped to rounded contour */
	if (h > 20.0f && w > 24.0f)
		fs_art_draw_rounded_top_gloss(art, x + 1.5f, y + 1.5f, w - 3.0f, h - 3.0f, radius > 1.5f ? radius - 1.5f : radius, 0.24f,
			255, 255, 255, glow ? 26 : 16, 0);
	if (scanlines)
		fs_art_draw_rounded_scanlines(art, x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f,
			radius > 2.0f ? radius - 2.0f : radius, 4.0f, 32);
	if (w > 20.0f && h > 20.0f)
		fs_art_draw_rounded_outline(art, x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f, radius > 2.0f ? radius - 2.0f : 1.0f,
			255, 255, 255, glow ? 62 : 34);
	fs_art_draw_rounded_outline(art, x, y, w, h, radius,
		glow ? 236 : T->border_r, glow ? 242 : T->border_g, glow ? 248 : T->border_b, glow ? 220 : 196);
	if (w > 48.0f)
		fs_art_fill_rect(art->renderer, x + radius, y + 1.0f, w - radius * 2.0f, 1.5f, 255, 255, 255, glow ? 150 : 75);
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
	int tw, fit_px, fid = FS_FONT_BOLD;
	struct fs_text_cache_entry *e;
	float tx, ty;
	unsigned char top_r, top_g, top_b, bot_r, bot_g, bot_b;
	unsigned char br_r, br_g, br_b, br_a;
	unsigned char txt_r, txt_g, txt_b;
	int bright_acc;
	const struct fs_theme_palette *T = &art->theme;

	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f) return 0;

	bright_acc = fs_art_rgb_is_bright(acc_r, acc_g, acc_b);

	if (active)
	{
		if (bright_acc)
		{
			/* Cohesive accent-tinted frosted highlight with crisp jet-dark ink */
			top_r = fs_mix_u8(236, acc_r, 0.34f);
			top_g = fs_mix_u8(244, acc_g, 0.34f);
			top_b = fs_mix_u8(246, acc_b, 0.34f);
			bot_r = fs_mix_u8(196, acc_r, 0.46f);
			bot_g = fs_mix_u8(208, acc_g, 0.46f);
			bot_b = fs_mix_u8(216, acc_b, 0.46f);
			txt_r = 8; txt_g = 17; txt_b = 24;
		}
		else
		{
			top_r = fs_mix_u8(acc_r, 255, 0.16f);
			top_g = fs_mix_u8(acc_g, 255, 0.16f);
			top_b = fs_mix_u8(acc_b, 255, 0.16f);
			bot_r = fs_mix_u8(acc_r, 0, 0.18f);
			bot_g = fs_mix_u8(acc_g, 0, 0.18f);
			bot_b = fs_mix_u8(acc_b, 0, 0.18f);
			txt_r = 255; txt_g = 255; txt_b = 255;
		}
		br_r = fs_mix_u8(acc_r, 255, 0.42f);
		br_g = fs_mix_u8(acc_g, 255, 0.42f);
		br_b = fs_mix_u8(acc_b, 255, 0.42f);
		br_a = 255;
		fs_art_draw_shadow(art, x, y, w, h, 9.0f, rad, 122);
		fs_art_draw_rounded_outline(art, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, rad + 1.0f, acc_r, acc_g, acc_b, 105);
	}
	else if (hovered)
	{
		/* Elevated glossy steel-slate hover plate with crisp accent border */
		top_r = fs_mix_u8(62, T->surf_r, 0.25f);
		top_g = fs_mix_u8(84, T->surf_g, 0.25f);
		top_b = fs_mix_u8(112, T->surf_b, 0.25f);
		bot_r = fs_mix_u8(40, T->chrome_r, 0.28f);
		bot_g = fs_mix_u8(56, T->chrome_g, 0.28f);
		bot_b = fs_mix_u8(78, T->chrome_b, 0.28f);
		br_r = acc_r; br_g = acc_g; br_b = acc_b; br_a = 250;
		txt_r = 255; txt_g = 255; txt_b = 255;
		fs_art_draw_shadow(art, x, y, w, h, 8.0f, rad, 110);
	}
	else
	{
		/* High-contrast elevated brushed gunmetal-slate idle button */
		top_r = fs_mix_u8(44, T->surf_r, 0.28f);
		top_g = fs_mix_u8(58, T->surf_g, 0.28f);
		top_b = fs_mix_u8(78, T->surf_b, 0.28f);
		bot_r = fs_mix_u8(28, T->chrome_r, 0.30f);
		bot_g = fs_mix_u8(39, T->chrome_g, 0.30f);
		bot_b = fs_mix_u8(55, T->chrome_b, 0.30f);
		br_r = fs_mix_u8(146, T->border_r, 0.32f);
		br_g = fs_mix_u8(168, T->border_g, 0.32f);
		br_b = fs_mix_u8(194, T->border_b, 0.32f);
		br_a = 225;
		txt_r = 248; txt_g = 252; txt_b = 255;
		fs_art_draw_shadow(art, x, y, w, h, 5.0f, rad, 78);
	}

	/* 100% rounded-contour gradient & gloss (ZERO square corner ears!) */
	fs_art_draw_rounded_vgrad(art, x, y, w, h, rad, top_r, top_g, top_b, active ? 255 : 246, bot_r, bot_g, bot_b, active ? 255 : 248);
	if (h >= 14.0f && w > 8.0f)
		fs_art_draw_rounded_top_gloss(art, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, rad > 1.0f ? rad - 1.0f : rad, 0.48f,
			255, 255, 255, active ? (bright_acc ? 96 : 56) : (hovered ? 48 : 26), 0);
	fs_art_draw_rounded_outline(art, x, y, w, h, rad, br_r, br_g, br_b, br_a);

	if (!label || !label[0]) return 1;
	fit_px = px_size < 11 ? 11 : px_size;
	while (fit_px > 10 && fs_art_measure_text(art, fid, fit_px, label) > (int)(w - 12.0f))
		fit_px--;
	e = get_or_rasterize_text(art, fid, fit_px, label);
	tw = e ? e->w : fs_art_measure_text(art, fid, fit_px, label);
	tx = x + (w - (float)tw) * 0.5f;
	if (tx < x + 6.0f) tx = x + 6.0f;
	ty = y + (h - (float)(e ? e->h : fit_px)) * 0.5f;
	if (!active || !bright_acc)
		fs_art_draw_text(art, fid, label, tx, ty + 1.0f, fit_px, 0, 0, 0, 185, w - 12.0f);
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

static void build_asym_rounded_ring(
	float x, float y, float w, float h,
	float rad_l, float rad_r,
	SDL_FPoint out_pts[36])
{
	/* Corners: 0=TR, 1=BR, 2=BL, 3=TL; 9 points per corner (0..8) = 36 perimeter pts. */
	float max_r = (w < h ? w : h) * 0.48f;
	float r[4];
	float cxs[4], cys[4], a0s[4];
	int c, s, p = 0;

	if (rad_l < 1.0f) rad_l = 1.0f;
	if (rad_r < 1.0f) rad_r = 1.0f;
	if (rad_l > max_r) rad_l = max_r;
	if (rad_r > max_r) rad_r = max_r;
	r[0] = rad_r; r[1] = rad_r; r[2] = rad_l; r[3] = rad_l;
	cxs[0] = x + w - r[0]; cys[0] = y + r[0];     a0s[0] = -1.5707963f;
	cxs[1] = x + w - r[1]; cys[1] = y + h - r[1]; a0s[1] =  0.0f;
	cxs[2] = x + r[2];     cys[2] = y + h - r[2]; a0s[2] =  1.5707963f;
	cxs[3] = x + r[3];     cys[3] = y + r[3];     a0s[3] =  3.1415926f;

	for (c = 0; c < 4; c++)
	{
		for (s = 0; s <= 8; s++)
		{
			float ang = a0s[c] + (1.5707963f * (float)s) / 8.0f;
			out_pts[p].x = cxs[c] + cosf(ang) * r[c];
			out_pts[p].y = cys[c] + sinf(ang) * r[c];
			p++;
		}
	}
}

int fs_art_split_button_half(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int is_right_half,
	const char *label,
	int chevron_dir,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size)
{
	enum { PERIM = 36 };
	SDL_FPoint pts[PERIM], line_pts[PERIM + 1];
	SDL_Vertex verts[1 + PERIM];
	int indices[PERIM * 3];
	float rad_l = is_right_half ? 2.0f : 8.0f;
	float rad_r = is_right_half ? 8.0f : 2.0f;
	unsigned char top_r, top_g, top_b, bot_r, bot_g, bot_b;
	unsigned char br_r, br_g, br_b, br_a;
	unsigned char txt_r, txt_g, txt_b;
	int bright_acc, i;
	const struct fs_theme_palette *T;

	if (!art || !art->renderer || w <= 2.0f || h <= 2.0f) return 0;
	T = &art->theme;
	bright_acc = fs_art_rgb_is_bright(acc_r, acc_g, acc_b);

	if (active)
	{
		if (bright_acc)
		{
			top_r = fs_mix_u8(236, acc_r, hovered ? 0.22f : 0.34f);
			top_g = fs_mix_u8(244, acc_g, hovered ? 0.22f : 0.34f);
			top_b = fs_mix_u8(246, acc_b, hovered ? 0.22f : 0.34f);
			bot_r = fs_mix_u8(196, acc_r, hovered ? 0.32f : 0.46f);
			bot_g = fs_mix_u8(208, acc_g, hovered ? 0.32f : 0.46f);
			bot_b = fs_mix_u8(216, acc_b, hovered ? 0.32f : 0.46f);
			txt_r = 8; txt_g = 17; txt_b = 24;
		}
		else
		{
			top_r = fs_mix_u8(acc_r, 255, hovered ? 0.28f : 0.16f);
			top_g = fs_mix_u8(acc_g, 255, hovered ? 0.28f : 0.16f);
			top_b = fs_mix_u8(acc_b, 255, hovered ? 0.28f : 0.16f);
			bot_r = fs_mix_u8(acc_r, 0, hovered ? 0.08f : 0.18f);
			bot_g = fs_mix_u8(acc_g, 0, hovered ? 0.08f : 0.18f);
			bot_b = fs_mix_u8(acc_b, 0, hovered ? 0.08f : 0.18f);
			txt_r = 255; txt_g = 255; txt_b = 255;
		}
		br_r = fs_mix_u8(acc_r, 255, hovered ? 0.62f : 0.42f);
		br_g = fs_mix_u8(acc_g, 255, hovered ? 0.62f : 0.42f);
		br_b = fs_mix_u8(acc_b, 255, hovered ? 0.62f : 0.42f);
		br_a = 255;
	}
	else if (hovered)
	{
		top_r = fs_mix_u8(62, T->surf_r, 0.25f);
		top_g = fs_mix_u8(84, T->surf_g, 0.25f);
		top_b = fs_mix_u8(112, T->surf_b, 0.25f);
		bot_r = fs_mix_u8(40, T->chrome_r, 0.28f);
		bot_g = fs_mix_u8(56, T->chrome_g, 0.28f);
		bot_b = fs_mix_u8(78, T->chrome_b, 0.28f);
		br_r = acc_r; br_g = acc_g; br_b = acc_b; br_a = 250;
		txt_r = 255; txt_g = 255; txt_b = 255;
	}
	else
	{
		top_r = fs_mix_u8(44, T->surf_r, 0.28f);
		top_g = fs_mix_u8(58, T->surf_g, 0.28f);
		top_b = fs_mix_u8(78, T->surf_b, 0.28f);
		bot_r = fs_mix_u8(28, T->chrome_r, 0.30f);
		bot_g = fs_mix_u8(39, T->chrome_g, 0.30f);
		bot_b = fs_mix_u8(55, T->chrome_b, 0.30f);
		br_r = fs_mix_u8(146, T->border_r, 0.32f);
		br_g = fs_mix_u8(168, T->border_g, 0.32f);
		br_b = fs_mix_u8(194, T->border_b, 0.32f);
		br_a = 225;
		txt_r = 248; txt_g = 252; txt_b = 255;
	}

	fs_art_draw_shadow(art, x, y, w, h, active ? 8.0f : 5.0f, 6.0f, active ? 116 : 78);
	build_asym_rounded_ring(x, y, w, h, rad_l, rad_r, pts);
	memset(verts, 0, sizeof(verts));
	verts[0].position.x = x + w * 0.5f;
	verts[0].position.y = y + h * 0.5f;
	verts[0].color.r = ((float)top_r + (float)bot_r) / 510.0f;
	verts[0].color.g = ((float)top_g + (float)bot_g) / 510.0f;
	verts[0].color.b = ((float)top_b + (float)bot_b) / 510.0f;
	verts[0].color.a = 1.0f;
	for (i = 0; i < PERIM; i++)
	{
		float t = (pts[i].y - y) / h;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		verts[1 + i].position = pts[i];
		verts[1 + i].color.r = ((float)top_r + ((float)bot_r - (float)top_r) * t) / 255.0f;
		verts[1 + i].color.g = ((float)top_g + ((float)bot_g - (float)top_g) * t) / 255.0f;
		verts[1 + i].color.b = ((float)top_b + ((float)bot_b - (float)top_b) * t) / 255.0f;
		verts[1 + i].color.a = active ? 1.0f : 0.97f;
		indices[i * 3 + 0] = 0;
		indices[i * 3 + 1] = 1 + i;
		indices[i * 3 + 2] = 1 + ((i + 1) % PERIM);
	}
	SDL_SetRenderDrawBlendMode(art->renderer, SDL_BLENDMODE_BLEND);
	SDL_RenderGeometry(art->renderer, NULL, verts, 1 + PERIM, indices, PERIM * 3);

	/* Subtle top gloss highlight */
	if (h >= 16.0f && w > 12.0f)
	{
		float gl_l = x + rad_l * 0.6f;
		float gl_r = x + w - rad_r * 0.6f;
		if (gl_r > gl_l + 2.0f)
			fs_art_draw_vgrad(art, gl_l, y + 1.0f, gl_r - gl_l, h * 0.44f, 255, 255, 255,
				active ? (bright_acc ? 92 : 58) : (hovered ? 48 : 26), 0);
	}

	/* Crisp asymmetric border outline */
	for (i = 0; i < PERIM; i++) line_pts[i] = pts[i];
	line_pts[PERIM] = pts[0];
	SDL_SetRenderDrawColor(art->renderer, br_r, br_g, br_b, br_a);
	SDL_RenderLines(art->renderer, line_pts, PERIM + 1);

	/* Optional centered chevron triangle (downward > 0, upward < 0) */
	if (chevron_dir != 0)
	{
		SDL_Vertex tri[3];
		static const int ti[3] = { 0, 1, 2 };
		float cx = x + w * 0.5f;
		float cy = y + h * 0.5f + ((chevron_dir > 0) ? 1.0f : -1.0f);
		float half_w = 5.5f;
		float half_h = 3.5f;
		float fr = txt_r / 255.0f, fg = txt_g / 255.0f, fb = txt_b / 255.0f;
		memset(tri, 0, sizeof(tri));
		if (chevron_dir > 0)
		{
			tri[0].position.x = cx - half_w; tri[0].position.y = cy - half_h;
			tri[1].position.x = cx + half_w; tri[1].position.y = cy - half_h;
			tri[2].position.x = cx;          tri[2].position.y = cy + half_h;
		}
		else
		{
			tri[0].position.x = cx - half_w; tri[0].position.y = cy + half_h;
			tri[1].position.x = cx + half_w; tri[1].position.y = cy + half_h;
			tri[2].position.x = cx;          tri[2].position.y = cy - half_h;
		}
		for (i = 0; i < 3; i++)
		{
			tri[i].color.r = fr; tri[i].color.g = fg; tri[i].color.b = fb; tri[i].color.a = 1.0f;
		}
		SDL_RenderGeometry(art->renderer, NULL, tri, 3, ti, 3);
	}

	if (label && label[0])
	{
		int fit_px = px_size < 11 ? 11 : px_size;
		struct fs_text_cache_entry *e;
		int tw;
		float tx, ty;
		while (fit_px > 10 && fs_art_measure_text(art, FS_FONT_BOLD, fit_px, label) > (int)(w - 14.0f))
			fit_px--;
		e = get_or_rasterize_text(art, FS_FONT_BOLD, fit_px, label);
		tw = e ? e->w : fs_art_measure_text(art, FS_FONT_BOLD, fit_px, label);
		tx = x + (w - (float)tw) * 0.5f;
		if (tx < x + 6.0f) tx = x + 6.0f;
		ty = y + (h - (float)(e ? e->h : fit_px)) * 0.5f;
		if (!active || !bright_acc)
			fs_art_draw_text(art, FS_FONT_BOLD, label, tx, ty + 1.0f, fit_px, 0, 0, 0, 185, w - 12.0f);
		fs_art_draw_text(art, FS_FONT_BOLD, label, tx, ty, fit_px, txt_r, txt_g, txt_b, 255, w - 12.0f);
	}
	return 1;
}
