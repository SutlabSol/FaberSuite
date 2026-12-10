#include "stubbs_cosmetics_io.h"
#include "zlib_prefixed.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SC_FG_COUNT 164
#define SC_BG_COUNT 16
#define SC_COLOR_COUNT 18
#define SC_NP_W 512
#define SC_NP_H 128
#define SC_EM_DIM 64

static const unsigned char k_sc_colors[SC_COLOR_COUNT][3] = {
	{236, 236, 236}, { 38,  38,  42}, {214,  43,  43}, { 36,  94, 224},
	{126, 132, 140}, {240, 200,  41}, { 51, 166,  60}, {242, 120, 176},
	{133,  60, 196}, { 41, 212, 230}, { 31,  66, 166}, {240, 128,  31},
	{ 31, 150, 140}, { 94, 128,  73}, {117,  78,  48}, {199, 176, 128},
	{130,  28,  38}, {240, 115, 107}
};

static int sc_clamp(int v, int lo, int hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static unsigned char *s_fg_atlas = NULL;
static int s_fg_w = 0, s_fg_h = 0, s_fg_tried = 0;
static unsigned char *s_bg_atlas = NULL;
static int s_bg_w = 0, s_bg_h = 0, s_bg_tried = 0;

static void get_cosmetics_dir(char *out, size_t cap)
{
	const char *env_dir = SDL_getenv("HALO_FABER_COSMETICS_DIR");
	if (env_dir && env_dir[0])
	{
		snprintf(out, cap, "%s", env_dir);
		return;
	}
	snprintf(out, cap, "..\\FaberCE\\Faber_data\\cosmetics");
}

static unsigned char *load_png_rgba(const char *path, int *out_w, int *out_h)
{
	SDL_IOStream *io;
	SDL_Surface *surf, *conv;
	unsigned char *buf;
	size_t bytes;
	int y;

	if (!path || !path[0])
		return NULL;
	io = SDL_IOFromFile(path, "rb");
	if (!io)
		return NULL;
	surf = SDL_LoadPNG_IO(io, true);
	if (!surf)
		return NULL;
	if (surf->format != SDL_PIXELFORMAT_RGBA32)
	{
		conv = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA32);
		SDL_DestroySurface(surf);
		surf = conv;
		if (!surf)
			return NULL;
	}
	if (surf->w <= 0 || surf->h <= 0)
	{
		SDL_DestroySurface(surf);
		return NULL;
	}
	bytes = (size_t)surf->w * (size_t)surf->h * 4u;
	buf = (unsigned char *)malloc(bytes);
	if (buf)
	{
		for (y = 0; y < surf->h; y++)
		{
			memcpy(buf + (size_t)y * (size_t)surf->w * 4u,
				(const unsigned char *)surf->pixels + (size_t)y * (size_t)surf->pitch,
				(size_t)surf->w * 4u);
		}
		*out_w = surf->w;
		*out_h = surf->h;
	}
	SDL_DestroySurface(surf);
	return buf;
}

static void ensure_atlases_loaded(void)
{
	char base[512], path[600];
	get_cosmetics_dir(base, sizeof(base));
	if (!s_fg_tried)
	{
		s_fg_tried = 1;
		snprintf(path, sizeof(path), "%s/emblems_fg_atlas.png", base);
		s_fg_atlas = load_png_rgba(path, &s_fg_w, &s_fg_h);
		if (!s_fg_atlas)
			s_fg_atlas = load_png_rgba("Faber_data/cosmetics/emblems_fg_atlas.png", &s_fg_w, &s_fg_h);
	}
	if (!s_bg_tried)
	{
		s_bg_tried = 1;
		snprintf(path, sizeof(path), "%s/emblems_bg_atlas.png", base);
		s_bg_atlas = load_png_rgba(path, &s_bg_w, &s_bg_h);
		if (!s_bg_atlas)
			s_bg_atlas = load_png_rgba("Faber_data/cosmetics/emblems_bg_atlas.png", &s_bg_w, &s_bg_h);
	}
}

int stubbs_cosmetics_io_poll(struct stubbs_faber_cosmetics_cfg *out_cfg)
{
	static Uint64 s_last_poll_ms = 0;
	static struct stubbs_faber_cosmetics_cfg s_cached = { 0, 0, 1, 1, 11, 0, 3, 0, 0 };
	Uint64 now_ms;
	const char *cpath;
	char fallback[512];
	FILE *fp;
	char line[256];

	if (!out_cfg)
		return 0;

	now_ms = SDL_GetTicks();
	if (s_last_poll_ms != 0 && (now_ms - s_last_poll_ms) < 750)
	{
		*out_cfg = s_cached;
		return s_cached.valid;
	}
	s_last_poll_ms = now_ms ? now_ms : 1;

	cpath = SDL_getenv("HALO_FABER_COSMETICS_FILE");
	if (!cpath || !cpath[0])
	{
		snprintf(fallback, sizeof(fallback), "..\\FaberLive_data\\faberce_cosmetics.txt");
		cpath = fallback;
	}
	fp = fopen(cpath, "rb");
	if (fp)
	{
		int fg = 0, bg = 1, sec = 1, c1 = 11, c2 = 0, c3 = 3, np = 0;
		while (fgets(line, sizeof(line), fp))
		{
			if (strncmp(line, "EMBLEM:", 7) == 0)
			{
				if (sscanf(line + 7, "%d:%d:%d:%d:%d:%d:%d", &fg, &bg, &sec, &c1, &c2, &c3, &np) >= 6)
				{
					fg = sc_clamp(fg, 0, SC_FG_COUNT - 1);
					bg = sc_clamp(bg, 0, SC_BG_COUNT - 1);
					sec = sec ? 1 : 0;
					c1 = sc_clamp(c1, 0, SC_COLOR_COUNT - 1);
					c2 = sc_clamp(c2, 0, SC_COLOR_COUNT - 1);
					c3 = sc_clamp(c3, 0, SC_COLOR_COUNT - 1);
					if (np < 0) np = 0;
					if (np > 511) np = 511;
					if (!s_cached.valid ||
						s_cached.fg != fg || s_cached.bg != bg || s_cached.sec != sec ||
						s_cached.c1 != c1 || s_cached.c2 != c2 || s_cached.c3 != c3 ||
						s_cached.np != np)
					{
						s_cached.valid = 1;
						s_cached.fg = fg;
						s_cached.bg = bg;
						s_cached.sec = sec;
						s_cached.c1 = c1;
						s_cached.c2 = c2;
						s_cached.c3 = c3;
						s_cached.np = np;
						s_cached.stamp++;
					}
				}
				break;
			}
		}
		fclose(fp);
	}
	*out_cfg = s_cached;
	return s_cached.valid;
}

struct stubbs_pack_find_ctx
{
	int target_id;
	char out_path[640];
	int found;
};

static SDL_EnumerationResult SDLCALL find_pack_fnp_cb(void *userdata, const char *dirname, const char *fname)
{
	char man_path[640], line[384];
	FILE *fp;
	struct stubbs_pack_find_ctx *ctx;

	ctx = (struct stubbs_pack_find_ctx *)userdata;
	if (ctx->found || !fname || fname[0] == '.')
		return SDL_ENUM_CONTINUE;
	snprintf(man_path, sizeof(man_path), "%s%s/manifest.txt", dirname, fname);
	fp = fopen(man_path, "rb");
	if (!fp)
		return SDL_ENUM_CONTINUE;
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n'))
			line[--ln] = '\0';
		if (strncmp(line, "ITEM:", 5) == 0)
		{
			char *p = line + 5;
			char *toks[7];
			int nt = 0;
			toks[nt++] = p;
			while (*p && nt < 7)
			{
				if (*p == '|') { *p = '\0'; toks[nt++] = p + 1; }
				p++;
			}
			if (nt >= 7 && atoi(toks[0]) == ctx->target_id)
			{
				snprintf(ctx->out_path, sizeof(ctx->out_path), "%s%s/%s", dirname, fname, toks[6]);
				ctx->found = 1;
				fclose(fp);
				return SDL_ENUM_SUCCESS;
			}
		}
	}
	fclose(fp);
	return SDL_ENUM_CONTINUE;
}

int stubbs_cosmetics_io_load_nameplate(int np_id, uint32_t *out_argb, int w, int h)
{
	char base[512], path[640];
	FILE *fp = NULL;
	unsigned char hdr[16];
	unsigned short fw, fh;
	unsigned long comp_sz, raw_sz;
	unsigned char *comp_buf, *rgba_buf;
	z_stream strm;
	int rc;
	int i, total;

	if (!out_argb || w != SC_NP_W || h != SC_NP_H || np_id < 0 || np_id > 511)
		return 0;

	get_cosmetics_dir(base, sizeof(base));
	if (np_id < 84)
	{
		snprintf(path, sizeof(path), "%s/nameplates/np_%02d.fnp", base, np_id);
		fp = fopen(path, "rb");
		if (!fp)
		{
			snprintf(path, sizeof(path), "Faber_data/cosmetics/nameplates/np_%02d.fnp", np_id);
			fp = fopen(path, "rb");
		}
	}
	else
	{
		struct stubbs_pack_find_ctx pctx;
		char pdir[600];
		pctx.target_id = np_id;
		pctx.out_path[0] = '\0';
		pctx.found = 0;
		snprintf(pdir, sizeof(pdir), "%s/packs", base);
		SDL_EnumerateDirectory(pdir, find_pack_fnp_cb, &pctx);
		if (pctx.found)
			fp = fopen(pctx.out_path, "rb");
	}
	if (!fp)
		return 0;

	if (fread(hdr, 1, 16, fp) != 16 || memcmp(hdr, "FNP1", 4) != 0)
	{
		fclose(fp);
		return 0;
	}
	fw = (unsigned short)hdr[4] | ((unsigned short)hdr[5] << 8);
	fh = (unsigned short)hdr[6] | ((unsigned short)hdr[7] << 8);
	comp_sz = (unsigned long)hdr[8] | ((unsigned long)hdr[9] << 8) |
		((unsigned long)hdr[10] << 16) | ((unsigned long)hdr[11] << 24);
	raw_sz = (unsigned long)hdr[12] | ((unsigned long)hdr[13] << 8) |
		((unsigned long)hdr[14] << 16) | ((unsigned long)hdr[15] << 24);
	if (fw != SC_NP_W || fh != SC_NP_H || raw_sz != (unsigned long)(SC_NP_W * SC_NP_H * 4) ||
		comp_sz == 0 || comp_sz > (2UL * 1024UL * 1024UL))
	{
		fclose(fp);
		return 0;
	}
	comp_buf = (unsigned char *)malloc(comp_sz);
	rgba_buf = (unsigned char *)malloc(raw_sz);
	if (!comp_buf || !rgba_buf)
	{
		free(comp_buf);
		free(rgba_buf);
		fclose(fp);
		return 0;
	}
	if (fread(comp_buf, 1, comp_sz, fp) != comp_sz)
	{
		free(comp_buf);
		free(rgba_buf);
		fclose(fp);
		return 0;
	}
	fclose(fp);

	memset(&strm, 0, sizeof(strm));
	strm.next_in = comp_buf;
	strm.avail_in = (uInt)comp_sz;
	strm.next_out = rgba_buf;
	strm.avail_out = (uInt)raw_sz;
	if (inflateInit(&strm) != Z_OK)
	{
		free(comp_buf);
		free(rgba_buf);
		return 0;
	}
	rc = inflate(&strm, Z_FINISH);
	inflateEnd(&strm);
	free(comp_buf);

	if (rc != Z_STREAM_END && !(rc == Z_OK && strm.total_out == raw_sz))
	{
		free(rgba_buf);
		return 0;
	}
	/* FNP1 stores RGBA; convert to A8R8G8B8 */
	total = SC_NP_W * SC_NP_H;
	for (i = 0; i < total; i++)
	{
		uint32_t r = rgba_buf[i * 4 + 0];
		uint32_t g = rgba_buf[i * 4 + 1];
		uint32_t b = rgba_buf[i * 4 + 2];
		uint32_t a = rgba_buf[i * 4 + 3];
		out_argb[i] = (a << 24) | (r << 16) | (g << 8) | b;
	}
	free(rgba_buf);
	return 1;
}

int stubbs_cosmetics_io_build_emblem(
	int fg, int bg, int sec, int c1, int c2, int c3,
	uint32_t *out_argb64)
{
	int fg_tx, fg_ty, bg_tx, bg_ty;
	int have_fg, have_bg;
	float pri_r, pri_g, pri_b, sec_r, sec_g, sec_b, bg_r, bg_g, bg_b;
	int py, px;

	if (!out_argb64)
		return 0;
	ensure_atlases_loaded();
	fg = sc_clamp(fg, 0, SC_FG_COUNT - 1);
	bg = sc_clamp(bg, 0, SC_BG_COUNT - 1);
	sec = sec ? 1 : 0;
	c1 = sc_clamp(c1, 0, SC_COLOR_COUNT - 1);
	c2 = sc_clamp(c2, 0, SC_COLOR_COUNT - 1);
	c3 = sc_clamp(c3, 0, SC_COLOR_COUNT - 1);

	fg_tx = (fg % 16) * SC_EM_DIM;
	fg_ty = (fg / 16) * SC_EM_DIM;
	bg_tx = (bg % 4) * SC_EM_DIM;
	bg_ty = (bg / 4) * SC_EM_DIM;
	have_fg = (s_fg_atlas && s_fg_w >= fg_tx + SC_EM_DIM && s_fg_h >= fg_ty + SC_EM_DIM);
	have_bg = (bg > 0 && s_bg_atlas && s_bg_w >= bg_tx + SC_EM_DIM && s_bg_h >= bg_ty + SC_EM_DIM);
	if (!have_fg && !have_bg)
		return 0;

	pri_r = (float)k_sc_colors[c1][0]; pri_g = (float)k_sc_colors[c1][1]; pri_b = (float)k_sc_colors[c1][2];
	sec_r = sec ? (float)k_sc_colors[c2][0] : pri_r;
	sec_g = sec ? (float)k_sc_colors[c2][1] : pri_g;
	sec_b = sec ? (float)k_sc_colors[c2][2] : pri_b;
	bg_r  = (float)k_sc_colors[c3][0]; bg_g  = (float)k_sc_colors[c3][1]; bg_b  = (float)k_sc_colors[c3][2];

	memset(out_argb64, 0, (size_t)(SC_EM_DIM * SC_EM_DIM) * sizeof(uint32_t));
	for (py = 0; py < SC_EM_DIM; py++)
	{
		for (px = 0; px < SC_EM_DIM; px++)
		{
			float out_r = 0.0f, out_g = 0.0f, out_b = 0.0f, out_a = 0.0f;
			if (have_bg)
			{
				size_t bi = ((size_t)(bg_ty + py) * (size_t)s_bg_w + (size_t)(bg_tx + px)) * 4u;
				unsigned char ba = s_bg_atlas[bi];
				unsigned char blum = s_bg_atlas[bi + 1];
				if (ba > 0)
				{
					float af = (float)ba / 255.0f;
					if (blum <= 24) { out_r = 6.0f; out_g = 10.0f; out_b = 18.0f; }
					else if (blum <= 165)
					{
						float sh = (float)blum / 148.0f;
						out_r = bg_r * sh; out_g = bg_g * sh; out_b = bg_b * sh;
						if (out_r > 255.0f) out_r = 255.0f;
						if (out_g > 255.0f) out_g = 255.0f;
						if (out_b > 255.0f) out_b = 255.0f;
					}
					else
					{
						float st = (float)(blum - 165) / 90.0f;
						float br = bg_r * 1.12f, bgc = bg_g * 1.12f, bb = bg_b * 1.12f;
						if (br > 255.0f) br = 255.0f;
						if (bgc > 255.0f) bgc = 255.0f;
						if (bb > 255.0f) bb = 255.0f;
						out_r = br + (255.0f - br) * st * 0.85f;
						out_g = bgc + (255.0f - bgc) * st * 0.85f;
						out_b = bb + (255.0f - bb) * st * 0.85f;
					}
					out_a = af;
				}
			}
			if (have_fg)
			{
				size_t fi;
				unsigned char b0, lum, cls, a6;
				if (px >= 1 && py >= 2)
				{
					size_t si = ((size_t)(fg_ty + py - 2) * (size_t)s_fg_w + (size_t)(fg_tx + px - 1)) * 4u;
					unsigned char sb0 = s_fg_atlas[si];
					unsigned char scls = (unsigned char)(sb0 >> 6);
					unsigned char sa6 = (unsigned char)(sb0 & 63);
					if (scls != 0 && (sec || scls != 2) && sa6 > 0)
					{
						float sh_a = ((float)sa6 / 63.0f) * 0.55f;
						out_r *= (1.0f - sh_a); out_g *= (1.0f - sh_a); out_b *= (1.0f - sh_a);
						if (!have_bg && out_a < sh_a) { out_a = sh_a; out_r = 4.0f; out_g = 8.0f; out_b = 16.0f; }
					}
				}
				fi = ((size_t)(fg_ty + py) * (size_t)s_fg_w + (size_t)(fg_tx + px)) * 4u;
				b0 = s_fg_atlas[fi]; lum = s_fg_atlas[fi + 1];
				cls = (unsigned char)(b0 >> 6); a6 = (unsigned char)(b0 & 63);
				if (cls != 0 && (sec || cls != 2) && a6 > 0)
				{
					float fa = (float)a6 / 63.0f;
					float flum = (float)lum / 255.0f;
					float fr, fg_c, fb, comb_a;
					if (cls == 3) { fr = 8.0f; fg_c = 12.0f; fb = 20.0f; }
					else if (cls == 2)
					{
						float sh = 0.28f + 0.72f * flum;
						float sp = (flum > 0.88f) ? (flum - 0.88f) * 1.4f * 255.0f : 0.0f;
						fr = sec_r * sh + sp; fg_c = sec_g * sh + sp; fb = sec_b * sh + sp;
					}
					else
					{
						float sh = 0.22f + 0.78f * flum;
						float sp = (flum > 0.90f) ? (flum - 0.90f) * 1.6f * 255.0f : 0.0f;
						fr = pri_r * sh + sp; fg_c = pri_g * sh + sp; fb = pri_b * sh + sp;
					}
					if (fr > 255.0f) fr = 255.0f;
					if (fg_c > 255.0f) fg_c = 255.0f;
					if (fb > 255.0f) fb = 255.0f;
					comb_a = fa + out_a * (1.0f - fa);
					if (comb_a > 0.001f)
					{
						out_r = (fr * fa + out_r * out_a * (1.0f - fa)) / comb_a;
						out_g = (fg_c * fa + out_g * out_a * (1.0f - fa)) / comb_a;
						out_b = (fb * fa + out_b * out_a * (1.0f - fa)) / comb_a;
					}
					out_a = comb_a;
				}
			}
			if (out_a > 0.01f)
			{
				uint32_t ur = (uint32_t)sc_clamp((int)(out_r + 0.5f), 0, 255);
				uint32_t ug = (uint32_t)sc_clamp((int)(out_g + 0.5f), 0, 255);
				uint32_t ub = (uint32_t)sc_clamp((int)(out_b + 0.5f), 0, 255);
				uint32_t ua = (uint32_t)sc_clamp((int)(out_a * 255.0f + 0.5f), 0, 255);
				out_argb64[py * SC_EM_DIM + px] = (ua << 24) | (ur << 16) | (ug << 8) | ub;
			}
		}
	}
	return 1;
}
