#include "fs_menu_scene.h"
#include "fs_audio.h"
#include "fs_platform.h"
#include "xbox_adpcm.h"
#include "zlib_prefixed.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

extern int stb_vorbis_decode_memory(const unsigned char *mem, int len, int *channels, int *sample_rate, short **output);

#define MSC_XBOX_TAG_BASE 0x803A6000u
#define MSC_PC_TAG_BASE   0x40440000u
#define MSC_MAX_PARTS     12
#define MSC_MAX_VERTS     16384
#define MSC_MAX_TRIS      24576
#define MSC_MAX_BITMAP_PX (2u * 1024u * 1024u)
#define MSC_MAX_WAV_BYTES (36u * 1024u * 1024u)
#define MSC_TARGET_RATE   44100
#define MSC_TWO_PI        6.28318530718f

enum
{
	MSC_STATE_IDLE = 0,
	MSC_STATE_LOADING = 1,
	MSC_STATE_READY = 2,
	MSC_STATE_UNAVAILABLE = 3
};

enum
{
	MSC_PART_SPACE_DOME = 0,
	MSC_PART_GALAXY = 1,
	MSC_PART_THRESHOLD = 2,
	MSC_PART_BASIS = 3,
	MSC_PART_HALO_INNER = 4,
	MSC_PART_HALO_OUTER = 5,
	MSC_PART_HALO_SHADOW = 6
};

struct msc_vert
{
	float x, y, z;
	float nx, ny, nz;
	float u, v;
};

struct msc_tri
{
	unsigned short a, b, c;
};

struct msc_part
{
	int kind; /* MSC_PART_* */
	int blend_mode; /* 0=opaque, 1=blend, 2=add */
	int vert_count;
	int tri_count;
	struct msc_vert *verts;
	struct msc_tri *tris;
	int tex_w;
	int tex_h;
	unsigned char *tex_rgba;
	SDL_Texture *sdl_tex;
	int sdl_tex_dirty;
};

struct msc_scene_data
{
	int part_count;
	struct msc_part parts[MSC_MAX_PARTS];
	char intro_wav[640];
	char loop_wav[640];
};

static char s_maps_dir[512];
static char s_suite_root[512];
static char s_mcc_root[512];
static char s_cached_ui_map[640];
static int s_cached_avail = -1;
static unsigned long s_last_avail_check_ms = 0;

static volatile int s_state = MSC_STATE_IDLE;
static volatile int s_stopping = 0;
static int s_active = 0;
static int s_music_started = 0;
static struct msc_scene_data s_scene;
static struct msc_scene_data s_pending;
static int s_has_pending = 0;

#ifdef _WIN32
static CRITICAL_SECTION s_lock;
static int s_lock_init = 0;
static HANDLE s_thread = NULL;
#endif

struct msc_tri_sort
{
	float depth;
	int idx;
};

static struct msc_tri_sort *s_sort_buf = NULL;
static int s_sort_cap = 0;
static SDL_Vertex *s_gpu_verts = NULL;
static int s_gpu_cap = 0;
static SDL_Renderer *s_tex_ren = NULL;

static void msc_ensure_lock(void)
{
#ifdef _WIN32
	if (!s_lock_init)
	{
		InitializeCriticalSection(&s_lock);
		s_lock_init = 1;
	}
#endif
}

static unsigned short mrd_u16(const unsigned char *p)
{
	return (unsigned short)p[0] | ((unsigned short)p[1] << 8);
}

static short mrd_i16(const unsigned char *p)
{
	return (short)mrd_u16(p);
}

static unsigned int mrd_u32(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

static float mrd_f32(const unsigned char *p)
{
	float f = 0.0f;
	memcpy(&f, p, 4);
	return f;
}

static void mwr_u16(unsigned char *p, unsigned short v)
{
	p[0] = (unsigned char)(v & 0xFFu);
	p[1] = (unsigned char)((v >> 8) & 0xFFu);
}

static void mwr_u32(unsigned char *p, unsigned int v)
{
	p[0] = (unsigned char)(v & 0xFFu);
	p[1] = (unsigned char)((v >> 8) & 0xFFu);
	p[2] = (unsigned char)((v >> 16) & 0xFFu);
	p[3] = (unsigned char)((v >> 24) & 0xFFu);
}

static int mci_streq(const char *a, const char *b)
{
	if (!a || !b) return 0;
	while (*a && *b)
	{
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return 0;
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

static int mci_starts_with(const char *s, const char *prefix)
{
	if (!s || !prefix) return 0;
	while (*prefix)
	{
		if (!*s || tolower((unsigned char)*s) != tolower((unsigned char)*prefix))
			return 0;
		s++;
		prefix++;
	}
	return 1;
}

static void msc_unpack_normal_11_11_10(unsigned int c, float *ox, float *oy, float *oz)
{
	int s0 = (int)(c << 21);
	int s1, s2;
	float vx, vy, vz, len;
	vx = ((float)s0 * (1.0f / 1048576.0f) + 1.0f) * (1.0f / 2047.0f);
	c >>= 11;
	s1 = (int)(c << 21);
	vy = ((float)s1 * (1.0f / 1048576.0f) + 1.0f) * (1.0f / 2047.0f);
	c >>= 11;
	s2 = (int)(c << 22);
	vz = ((float)s2 * (1.0f / 2097152.0f) + 1.0f) * (1.0f / 1023.0f);
	len = sqrtf(vx * vx + vy * vy + vz * vz);
	if (len > 1e-5f)
	{
		vx /= len;
		vy /= len;
		vz /= len;
	}
	else
	{
		vx = 0.0f;
		vy = 0.0f;
		vz = 1.0f;
	}
	*ox = vx;
	*oy = vy;
	*oz = vz;
}

static void msc_free_scene_data(struct msc_scene_data *sc)
{
	int i;
	if (!sc) return;
	for (i = 0; i < MSC_MAX_PARTS; i++)
	{
		free(sc->parts[i].verts);
		free(sc->parts[i].tris);
		free(sc->parts[i].tex_rgba);
		if (sc->parts[i].sdl_tex)
			SDL_DestroyTexture(sc->parts[i].sdl_tex);
	}
	memset(sc, 0, sizeof(*sc));
}

static int msc_cache_dir(char *out, size_t cap)
{
	char local[512] = "";
#ifdef _WIN32
	DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", local, (DWORD)sizeof(local));
	if (n == 0 || n >= sizeof(local)) return 0;
#else
	const char *h = getenv("HOME");
	if (!h || !h[0]) return 0;
	snprintf(local, sizeof(local), "%s/.local/share", h);
#endif
	snprintf(out, cap, "%s\\FaberOnline\\cache\\game_assets\\halo_ce\\menu_scene", local);
	fs_plat_ensure_dir_recursive(out);
	return 1;
}

static int probe_ui_map_ver(const char *path)
{
	FILE *fp;
	unsigned char hdr[16];
	int ver = -1;
	if (!path || !path[0] || !fs_plat_file_exists(path))
		return -1;
	fp = fopen(path, "rb");
	if (!fp) return -1;
	if (fread(hdr, 1, 16, fp) == 16 && memcmp(hdr, "daeh", 4) == 0)
		ver = (int)mrd_u32(hdr + 4);
	fclose(fp);
	if (ver == 5 || ver == 7 || ver == 609)
		return ver;
	return -1;
}

static int find_best_ui_map(char *out_path, size_t out_cap)
{
	char cands[10][640];
	int n = 0, i;
	char best_pc[640] = "";

	if (out_path && out_cap > 0) out_path[0] = '\0';
	if (s_maps_dir[0])
	{
		snprintf(cands[n++], sizeof(cands[0]), "%s\\maps\\ui.map", s_maps_dir);
		snprintf(cands[n++], sizeof(cands[0]), "%s\\ui.map", s_maps_dir);
		snprintf(cands[n++], sizeof(cands[0]), "%s\\custom_maps\\ui.map", s_maps_dir);
	}
	if (s_suite_root[0])
	{
		snprintf(cands[n++], sizeof(cands[0]), "%s\\GAME MAPS\\maps\\ui.map", s_suite_root);
		snprintf(cands[n++], sizeof(cands[0]), "%s\\GAME MAPS\\custom_maps\\ui.map", s_suite_root);
		snprintf(cands[n++], sizeof(cands[0]), "%s\\External\\FaberCE\\maps\\ui.map", s_suite_root);
		snprintf(cands[n++], sizeof(cands[0]), "%s\\External\\OpenForge\\maps\\ui.map", s_suite_root);
	}
	if (s_mcc_root[0])
	{
		snprintf(cands[n++], sizeof(cands[0]), "%s\\halo1\\maps\\ui.map", s_mcc_root);
		snprintf(cands[n++], sizeof(cands[0]), "%s\\ui.map", s_mcc_root);
	}

	/* Prefer self-contained Xbox v5 ui.map (embedded bitmaps + ADPCM music). */
	for (i = 0; i < n; i++)
	{
		int ver = probe_ui_map_ver(cands[i]);
		if (ver == 5)
		{
			if (out_path && out_cap > 0)
				snprintf(out_path, out_cap, "%s", cands[i]);
			return 5;
		}
		if ((ver == 7 || ver == 609) && !best_pc[0])
			snprintf(best_pc, sizeof(best_pc), "%s", cands[i]);
	}
	if (best_pc[0])
	{
		if (out_path && out_cap > 0)
			snprintf(out_path, out_cap, "%s", best_pc);
		return probe_ui_map_ver(best_pc);
	}
	return -1;
}

static void msc_rgb565(unsigned short v, int *r, int *g, int *b)
{
	*r = ((v >> 11) & 31) * 255 / 31;
	*g = ((v >> 5) & 63) * 255 / 63;
	*b = (v & 31) * 255 / 31;
}

static unsigned int msc_morton_index(unsigned int x, unsigned int y, unsigned int w, unsigned int h)
{
	unsigned int bit = 1u, idx = 0, mx = 1u, my = 1u;
	unsigned int mask_x = w - 1u, mask_y = h - 1u;
	while (mx <= mask_x || my <= mask_y)
	{
		if (mx <= mask_x)
		{
			if (x & mx) idx |= bit;
			bit <<= 1;
			mx <<= 1;
		}
		if (my <= mask_y)
		{
			if (y & my) idx |= bit;
			bit <<= 1;
			my <<= 1;
		}
	}
	return idx;
}

static unsigned char *msc_decode_bitmap(
	const unsigned char *src, unsigned int src_size,
	unsigned int w, unsigned int h, int format, int swizzled)
{
	unsigned char *out;
	unsigned int x, y, bx, by, bw, bh;
	if (!src || w == 0 || h == 0 || w > 2048u || h > 2048u)
		return NULL;
	out = (unsigned char *)calloc((size_t)w * (size_t)h * 4u, 1);
	if (!out) return NULL;

	if (format == 10 || format == 11) /* X8R8G8B8 / A8R8G8B8 */
	{
		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				unsigned int off = (swizzled ? msc_morton_index(x, y, w, h) : (y * w + x)) * 4u;
				unsigned char *d = &out[(y * w + x) * 4u];
				if (off + 4u <= src_size)
				{
					d[0] = src[off + 2];
					d[1] = src[off + 1];
					d[2] = src[off + 0];
					d[3] = (format == 10) ? 255 : src[off + 3];
				}
			}
		}
		return out;
	}
	if (format == 6 || format == 8 || format == 9) /* R5G6B5 / A1R5G5B5 / A4R4G4B4 */
	{
		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				unsigned int off = (swizzled ? msc_morton_index(x, y, w, h) : (y * w + x)) * 2u;
				unsigned char *d = &out[(y * w + x) * 4u];
				if (off + 2u <= src_size)
				{
					unsigned short v = mrd_u16(src + off);
					if (format == 6)
					{
						int r, g, b;
						msc_rgb565(v, &r, &g, &b);
						d[0] = (unsigned char)r; d[1] = (unsigned char)g; d[2] = (unsigned char)b; d[3] = 255;
					}
					else if (format == 8)
					{
						d[0] = (unsigned char)(((v >> 10) & 31) * 255 / 31);
						d[1] = (unsigned char)(((v >> 5) & 31) * 255 / 31);
						d[2] = (unsigned char)((v & 31) * 255 / 31);
						d[3] = (v & 0x8000) ? 255 : 0;
					}
					else
					{
						d[0] = (unsigned char)(((v >> 8) & 15) * 17);
						d[1] = (unsigned char)(((v >> 4) & 15) * 17);
						d[2] = (unsigned char)((v & 15) * 17);
						d[3] = (unsigned char)(((v >> 12) & 15) * 17);
					}
				}
			}
		}
		return out;
	}
	if (format == 0 || format == 1 || format == 2 || format == 3) /* A8 / Y8 / AY8 / A8Y8 */
	{
		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				unsigned int idx = swizzled ? msc_morton_index(x, y, w, h) : (y * w + x);
				unsigned char *d = &out[(y * w + x) * 4u];
				if (format == 3)
				{
					if (idx * 2u + 2u <= src_size)
					{
						unsigned char yv = src[idx * 2u];
						unsigned char av = src[idx * 2u + 1];
						d[0] = yv; d[1] = yv; d[2] = yv; d[3] = av;
					}
				}
				else if (idx < src_size)
				{
					unsigned char v = src[idx];
					if (format == 0) { d[0] = 255; d[1] = 255; d[2] = 255; d[3] = v; }
					else if (format == 1) { d[0] = v; d[1] = v; d[2] = v; d[3] = 255; }
					else { d[0] = v; d[1] = v; d[2] = v; d[3] = v; }
				}
			}
		}
		return out;
	}
	if (format == 14 || format == 15 || format == 16) /* DXT1 / DXT3 / DXT5 */
	{
		unsigned int bstride = (format == 14) ? 8u : 16u;
		bw = (w + 3u) / 4u;
		bh = (h + 3u) / 4u;
		for (by = 0; by < bh; by++)
		{
			for (bx = 0; bx < bw; bx++)
			{
				unsigned int boff = (by * bw + bx) * bstride;
				unsigned short c0, c1;
				int cr[4], cg[4], cb[4], ca[4];
				unsigned int cidx;
				int px, py;
				if (boff + bstride > src_size) continue;
				if (format == 16)
				{
					int a0 = src[boff + 0], a1 = src[boff + 1], pal[8], i;
					unsigned long long abits = 0;
					pal[0] = a0; pal[1] = a1;
					if (a0 > a1)
					{
						for (i = 0; i < 6; i++)
							pal[2 + i] = ((6 - i) * a0 + (1 + i) * a1 + 3) / 7;
					}
					else
					{
						for (i = 0; i < 4; i++)
							pal[2 + i] = ((4 - i) * a0 + (1 + i) * a1 + 2) / 5;
						pal[6] = 0; pal[7] = 255;
					}
					for (i = 0; i < 6; i++)
						abits |= ((unsigned long long)src[boff + 2 + i]) << (i * 8);
					c0 = mrd_u16(src + boff + 8);
					c1 = mrd_u16(src + boff + 10);
					cidx = mrd_u32(src + boff + 12);
					msc_rgb565(c0, &cr[0], &cg[0], &cb[0]);
					msc_rgb565(c1, &cr[1], &cg[1], &cb[1]);
					cr[2] = (2 * cr[0] + cr[1] + 1) / 3; cg[2] = (2 * cg[0] + cg[1] + 1) / 3; cb[2] = (2 * cb[0] + cb[1] + 1) / 3;
					cr[3] = (cr[0] + 2 * cr[1] + 1) / 3; cg[3] = (cg[0] + 2 * cg[1] + 1) / 3; cb[3] = (cb[0] + 2 * cb[1] + 1) / 3;
					for (py = 0; py < 4; py++)
					{
						for (px = 0; px < 4; px++)
						{
							unsigned int tx = bx * 4u + (unsigned int)px;
							unsigned int ty = by * 4u + (unsigned int)py;
							int bit = py * 4 + px;
							if (tx < w && ty < h)
							{
								unsigned int ci = (cidx >> (bit * 2)) & 3u;
								unsigned int ai = (unsigned int)((abits >> (bit * 3)) & 7ULL);
								unsigned char *d = &out[(ty * w + tx) * 4u];
								d[0] = (unsigned char)cr[ci]; d[1] = (unsigned char)cg[ci];
								d[2] = (unsigned char)cb[ci]; d[3] = (unsigned char)pal[ai];
							}
						}
					}
				}
				else if (format == 15)
				{
					c0 = mrd_u16(src + boff + 8);
					c1 = mrd_u16(src + boff + 10);
					cidx = mrd_u32(src + boff + 12);
					msc_rgb565(c0, &cr[0], &cg[0], &cb[0]);
					msc_rgb565(c1, &cr[1], &cg[1], &cb[1]);
					cr[2] = (2 * cr[0] + cr[1] + 1) / 3; cg[2] = (2 * cg[0] + cg[1] + 1) / 3; cb[2] = (2 * cb[0] + cb[1] + 1) / 3;
					cr[3] = (cr[0] + 2 * cr[1] + 1) / 3; cg[3] = (cg[0] + 2 * cg[1] + 1) / 3; cb[3] = (cb[0] + 2 * cb[1] + 1) / 3;
					for (py = 0; py < 4; py++)
					{
						unsigned short arow = mrd_u16(src + boff + (unsigned int)py * 2u);
						for (px = 0; px < 4; px++)
						{
							unsigned int tx = bx * 4u + (unsigned int)px;
							unsigned int ty = by * 4u + (unsigned int)py;
							int bit = py * 4 + px;
							if (tx < w && ty < h)
							{
								unsigned int ci = (cidx >> (bit * 2)) & 3u;
								unsigned int al = (unsigned int)((arow >> (px * 4)) & 15u) * 17u;
								unsigned char *d = &out[(ty * w + tx) * 4u];
								d[0] = (unsigned char)cr[ci]; d[1] = (unsigned char)cg[ci];
								d[2] = (unsigned char)cb[ci]; d[3] = (unsigned char)al;
							}
						}
					}
				}
				else
				{
					c0 = mrd_u16(src + boff + 0);
					c1 = mrd_u16(src + boff + 2);
					cidx = mrd_u32(src + boff + 4);
					msc_rgb565(c0, &cr[0], &cg[0], &cb[0]);
					msc_rgb565(c1, &cr[1], &cg[1], &cb[1]);
					ca[0] = 255; ca[1] = 255;
					if (c0 > c1)
					{
						cr[2] = (2 * cr[0] + cr[1] + 1) / 3; cg[2] = (2 * cg[0] + cg[1] + 1) / 3; cb[2] = (2 * cb[0] + cb[1] + 1) / 3; ca[2] = 255;
						cr[3] = (cr[0] + 2 * cr[1] + 1) / 3; cg[3] = (cg[0] + 2 * cg[1] + 1) / 3; cb[3] = (cb[0] + 2 * cb[1] + 1) / 3; ca[3] = 255;
					}
					else
					{
						cr[2] = (cr[0] + cr[1]) / 2; cg[2] = (cg[0] + cg[1]) / 2; cb[2] = (cb[0] + cb[1]) / 2; ca[2] = 255;
						cr[3] = 0; cg[3] = 0; cb[3] = 0; ca[3] = 0;
					}
					for (py = 0; py < 4; py++)
					{
						for (px = 0; px < 4; px++)
						{
							unsigned int tx = bx * 4u + (unsigned int)px;
							unsigned int ty = by * 4u + (unsigned int)py;
							int bit = py * 4 + px;
							if (tx < w && ty < h)
							{
								unsigned int ci = (cidx >> (bit * 2)) & 3u;
								unsigned char *d = &out[(ty * w + tx) * 4u];
								d[0] = (unsigned char)cr[ci]; d[1] = (unsigned char)cg[ci];
								d[2] = (unsigned char)cb[ci]; d[3] = (unsigned char)ca[ci];
							}
						}
					}
				}
			}
		}
		return out;
	}
	free(out);
	return NULL;
}

static unsigned int msc_find_tag_off(
	const unsigned char *data, unsigned int total_len,
	unsigned int index_off, unsigned int hdr_sz, unsigned int magic,
	const char *want_cls, const char *want_name)
{
	unsigned int tag_cnt, i;
	if (index_off + hdr_sz > total_len) return 0;
	tag_cnt = mrd_u32(data + index_off + 12u);
	if (tag_cnt == 0 || tag_cnt > 65535u || index_off + hdr_sz + tag_cnt * 32u > total_len)
		return 0;
	for (i = 0; i < tag_cnt; i++)
	{
		const unsigned char *e = data + index_off + hdr_sz + i * 32u;
		char cls[5];
		unsigned int np, dp;
		cls[0] = (char)e[3]; cls[1] = (char)e[2]; cls[2] = (char)e[1]; cls[3] = (char)e[0]; cls[4] = '\0';
		if (strcmp(cls, want_cls) != 0) continue;
		np = mrd_u32(e + 16u);
		dp = mrd_u32(e + 20u);
		if (np < magic || dp < magic) continue;
		if (np - magic >= total_len || dp - magic >= total_len) continue;
		if (mci_streq((const char *)(data + (np - magic)), want_name))
			return dp - magic;
	}
	return 0;
}

static unsigned int msc_find_tag_by_id(
	const unsigned char *data, unsigned int total_len,
	unsigned int index_off, unsigned int hdr_sz, unsigned int magic,
	unsigned int want_tid, char out_cls[5])
{
	unsigned int tag_cnt, i;
	if (out_cls) out_cls[0] = '\0';
	if (want_tid == 0 || want_tid == 0xFFFFFFFFu || index_off + hdr_sz > total_len)
		return 0;
	tag_cnt = mrd_u32(data + index_off + 12u);
	if (tag_cnt == 0 || tag_cnt > 65535u || index_off + hdr_sz + tag_cnt * 32u > total_len)
		return 0;
	for (i = 0; i < tag_cnt; i++)
	{
		const unsigned char *e = data + index_off + hdr_sz + i * 32u;
		if (mrd_u32(e + 12u) == want_tid)
		{
			unsigned int dp = mrd_u32(e + 20u);
			if (dp < magic || dp - magic >= total_len) return 0;
			if (out_cls)
			{
				out_cls[0] = (char)e[3]; out_cls[1] = (char)e[2];
				out_cls[2] = (char)e[1]; out_cls[3] = (char)e[0];
				out_cls[4] = '\0';
			}
			return dp - magic;
		}
	}
	return 0;
}

static int write_wav_header(FILE *fp, unsigned int data_bytes)
{
	unsigned char h[44];
	memcpy(h + 0, "RIFF", 4);
	mwr_u32(h + 4, 36u + data_bytes);
	memcpy(h + 8, "WAVE", 4);
	memcpy(h + 12, "fmt ", 4);
	mwr_u32(h + 16, 16u);
	mwr_u16(h + 20, 1u); /* PCM */
	mwr_u16(h + 22, 2u); /* stereo */
	mwr_u32(h + 24, (unsigned int)MSC_TARGET_RATE);
	mwr_u32(h + 28, (unsigned int)(MSC_TARGET_RATE * 4));
	mwr_u16(h + 32, 4u);
	mwr_u16(h + 34, 16u);
	memcpy(h + 36, "data", 4);
	mwr_u32(h + 40, data_bytes);
	return (fseek(fp, 0, SEEK_SET) == 0 && fwrite(h, 1, 44, fp) == 44) ? 1 : 0;
}

static unsigned int append_pcm_as_stereo_44k(
	FILE *out_fp, const short *pcm, int frames, int channels, int rate, unsigned int written_bytes)
{
	short buf[2048 * 2];
	int i = 0;
	if (!out_fp || !pcm || frames <= 0 || channels <= 0) return written_bytes;
	if (rate == MSC_TARGET_RATE && channels == 2)
	{
		unsigned int nb = (unsigned int)frames * 4u;
		if (written_bytes + nb > MSC_MAX_WAV_BYTES)
		{
			frames = (int)((MSC_MAX_WAV_BYTES - written_bytes) / 4u);
			nb = (unsigned int)frames * 4u;
		}
		if (frames > 0)
		{
			fwrite(pcm, 4, (size_t)frames, out_fp);
			written_bytes += nb;
		}
		return written_bytes;
	}
	/* Simple upsample/stereo fold (22050 -> 44100 or mono -> stereo). */
	while (i < frames && written_bytes < MSC_MAX_WAV_BYTES)
	{
		int chunk = 0;
		if (rate == 22050)
		{
			while (i < frames && chunk < 2046)
			{
				short l0 = pcm[i * channels];
				short r0 = (channels > 1) ? pcm[i * channels + 1] : l0;
				short l1 = (i + 1 < frames) ? pcm[(i + 1) * channels] : l0;
				short r1 = (i + 1 < frames) ? ((channels > 1) ? pcm[(i + 1) * channels + 1] : l1) : r0;
				buf[chunk * 2 + 0] = l0;
				buf[chunk * 2 + 1] = r0;
				chunk++;
				buf[chunk * 2 + 0] = (short)(((int)l0 + (int)l1) / 2);
				buf[chunk * 2 + 1] = (short)(((int)r0 + (int)r1) / 2);
				chunk++;
				i++;
			}
		}
		else
		{
			while (i < frames && chunk < 2048)
			{
				short l = pcm[i * channels];
				short r = (channels > 1) ? pcm[i * channels + 1] : l;
				buf[chunk * 2 + 0] = l;
				buf[chunk * 2 + 1] = r;
				chunk++;
				i++;
			}
		}
		if (chunk > 0)
		{
			unsigned int nb = (unsigned int)chunk * 4u;
			if (written_bytes + nb > MSC_MAX_WAV_BYTES)
			{
				chunk = (int)((MSC_MAX_WAV_BYTES - written_bytes) / 4u);
				nb = (unsigned int)chunk * 4u;
			}
			if (chunk <= 0) break;
			fwrite(buf, 4, (size_t)chunk, out_fp);
			written_bytes += nb;
		}
	}
	return written_bytes;
}

static int extract_h1_music_wav(
	const unsigned char *data, unsigned int total_len,
	unsigned int index_off, unsigned int hdr_sz, unsigned int magic,
	int is_xbox, const char *sounds_map_path,
	const char *snd_tag_name, const char *prefer_perm_prefix,
	const char *out_wav_path)
{
	unsigned int sdo, pr_cnt, pr_ptr, pr_off, perm_cnt, perm_ptr, perm_off;
	unsigned short srate_enum, enc_enum, comp_enum;
	int rate, channels, start_idx = 0, cur, steps = 0;
	unsigned char visited[256];
	unsigned int written = 0;
	FILE *out_fp = NULL;
	FILE *snd_fp = NULL;
	unsigned long snd_len = 0;
	unsigned int i;

	sdo = msc_find_tag_off(data, total_len, index_off, hdr_sz, magic, "snd!", snd_tag_name);
	if (sdo == 0 || sdo + 0xA0u > total_len) return 0;

	srate_enum = mrd_u16(data + sdo + 0x06u);
	enc_enum = mrd_u16(data + sdo + 0x6Cu);
	comp_enum = mrd_u16(data + sdo + 0x6Eu);
	rate = (srate_enum == 0) ? 22050 : MSC_TARGET_RATE;
	channels = (enc_enum == 1) ? 2 : 1;

	pr_cnt = mrd_u32(data + sdo + 0x98u);
	pr_ptr = mrd_u32(data + sdo + 0x9Cu);
	if (pr_cnt == 0 || pr_ptr < magic) return 0;
	pr_off = pr_ptr - magic;
	if (pr_off + 72u > total_len) return 0;

	perm_cnt = mrd_u32(data + pr_off + 60u);
	perm_ptr = mrd_u32(data + pr_off + 64u);
	if (perm_cnt == 0 || perm_cnt > 256u || perm_ptr < magic) return 0;
	perm_off = perm_ptr - magic;
	if (perm_off + perm_cnt * 124u > total_len) return 0;

	if (prefer_perm_prefix && prefer_perm_prefix[0])
	{
		for (i = 0; i < perm_cnt; i++)
		{
			const char *pn = (const char *)(data + perm_off + i * 124u);
			if (mci_starts_with(pn, prefer_perm_prefix))
			{
				start_idx = (int)i;
				break;
			}
		}
	}

	if (!is_xbox && sounds_map_path && sounds_map_path[0])
	{
		snd_fp = fopen(sounds_map_path, "rb");
		if (snd_fp)
		{
			fseek(snd_fp, 0, SEEK_END);
			snd_len = (unsigned long)ftell(snd_fp);
		}
	}

	out_fp = fopen(out_wav_path, "wb");
	if (!out_fp)
	{
		if (snd_fp) fclose(snd_fp);
		return 0;
	}
	write_wav_header(out_fp, 0);

	memset(visited, 0, sizeof(visited));
	cur = start_idx;
	while (cur >= 0 && (unsigned int)cur < perm_cnt && !visited[cur] && steps < 96 && written < MSC_MAX_WAV_BYTES && !s_stopping)
	{
		unsigned int po = perm_off + (unsigned int)cur * 124u;
		short next_idx = mrd_i16(data + po + 42u);
		unsigned int ssize = mrd_u32(data + po + 64u);
		unsigned int sflags = mrd_u32(data + po + 68u);
		unsigned int sfoff = mrd_u32(data + po + 72u);
		const unsigned char *raw = NULL;
		unsigned char *raw_alloc = NULL;

		visited[cur] = 1;
		steps++;

		if (ssize > 0 && ssize < 8u * 1024u * 1024u)
		{
			if (is_xbox)
			{
				if (sfoff + ssize <= total_len)
					raw = data + sfoff;
			}
			else if ((sflags & 1u) && snd_fp && (unsigned long)sfoff + ssize <= snd_len)
			{
				raw_alloc = (unsigned char *)malloc(ssize);
				if (raw_alloc && fseek(snd_fp, (long)sfoff, SEEK_SET) == 0 && fread(raw_alloc, 1, ssize, snd_fp) == ssize)
					raw = raw_alloc;
			}
			else if (!(sflags & 1u) && sfoff + ssize <= total_len)
			{
				raw = data + sfoff;
			}
		}

		if (raw)
		{
			if (comp_enum == 1) /* Xbox ADPCM */
			{
				unsigned int blk_sz = (unsigned int)(XBOX_ADPCM_BLOCK_BYTES * channels);
				unsigned int nblk = ssize / blk_sz;
				short blk_out[XBOX_ADPCM_BLOCK_SAMPLES * 2];
				unsigned int b;
				for (b = 0; b < nblk && written < MSC_MAX_WAV_BYTES; b++)
				{
					xbox_adpcm_decode_block(raw + b * blk_sz, (unsigned long)channels, blk_out, 0);
					written = append_pcm_as_stereo_44k(out_fp, blk_out, XBOX_ADPCM_BLOCK_SAMPLES, channels, rate, written);
				}
			}
			else if (comp_enum == 3) /* Ogg Vorbis */
			{
				int vch = 0, vrate = 0;
				short *vpcm = NULL;
				int vframes = stb_vorbis_decode_memory(raw, (int)ssize, &vch, &vrate, &vpcm);
				if (vframes > 0 && vpcm)
					written = append_pcm_as_stereo_44k(out_fp, vpcm, vframes, vch > 0 ? vch : channels, vrate > 0 ? vrate : rate, written);
				free(vpcm);
			}
			else if (comp_enum == 0) /* Uncompressed PCM16 */
			{
				int nfr = (int)(ssize / (unsigned int)(channels * 2));
				if (nfr > 0)
					written = append_pcm_as_stereo_44k(out_fp, (const short *)raw, nfr, channels, rate, written);
			}
		}
		free(raw_alloc);
		cur = (int)next_idx;
	}

	if (snd_fp) fclose(snd_fp);
	if (written < 4400u)
	{
		fclose(out_fp);
		remove(out_wav_path);
		return 0;
	}
	write_wav_header(out_fp, written);
	fclose(out_fp);
	return 1;
}

static int msc_decode_bitm_from_map(
	const unsigned char *data, unsigned int total_len,
	unsigned int index_off, unsigned int hdr_sz, unsigned int magic,
	int is_xbox, const char *bitmaps_map_path,
	unsigned int bitm_tid, unsigned char **out_rgba, int *out_w, int *out_h)
{
	char cls[5] = "";
	unsigned int bdo, bc, bp, bo, w, h, fmt, flags, po, ps;
	*out_rgba = NULL;
	*out_w = 0;
	*out_h = 0;

	bdo = msc_find_tag_by_id(data, total_len, index_off, hdr_sz, magic, bitm_tid, cls);
	if (bdo == 0 || strcmp(cls, "bitm") != 0 || bdo + 0x68u > total_len) return 0;
	bc = mrd_u32(data + bdo + 0x60u);
	bp = mrd_u32(data + bdo + 0x64u);
	if (bc == 0 || bp < magic) return 0;
	bo = bp - magic;
	if (bo + 48u > total_len) return 0;

	w = mrd_u16(data + bo + 4u);
	h = mrd_u16(data + bo + 6u);
	fmt = mrd_u16(data + bo + 12u);
	flags = mrd_u16(data + bo + 14u);
	po = mrd_u32(data + bo + 24u);
	ps = mrd_u32(data + bo + 28u);
	if (w == 0 || h == 0 || w > 2048u || h > 2048u || ps == 0 || ps > MSC_MAX_BITMAP_PX)
		return 0;

	if (is_xbox)
	{
		if (po + ps <= total_len)
		{
			unsigned char *rgba = msc_decode_bitmap(data + po, ps, w, h, (int)fmt, (flags & 8u) != 0);
			if (rgba) { *out_rgba = rgba; *out_w = (int)w; *out_h = (int)h; return 1; }
		}
	}
	else if (bitmaps_map_path && bitmaps_map_path[0])
	{
		FILE *bf = fopen(bitmaps_map_path, "rb");
		if (bf)
		{
			unsigned long blen;
			fseek(bf, 0, SEEK_END);
			blen = (unsigned long)ftell(bf);
			if ((unsigned long)po + ps <= blen)
			{
				unsigned char *raw = (unsigned char *)malloc(ps);
				if (raw && fseek(bf, (long)po, SEEK_SET) == 0 && fread(raw, 1, ps, bf) == ps)
				{
					unsigned char *rgba = msc_decode_bitmap(raw, ps, w, h, (int)fmt, 0);
					if (rgba) { *out_rgba = rgba; *out_w = (int)w; *out_h = (int)h; }
				}
				free(raw);
			}
			fclose(bf);
			return (*out_rgba != NULL) ? 1 : 0;
		}
	}
	return 0;
}

static unsigned int resolve_shader_bitmap_tid(
	const unsigned char *data, unsigned int total_len,
	unsigned int index_off, unsigned int hdr_sz, unsigned int magic,
	unsigned int sh_tid, int prefer_map_idx)
{
	char cls[5] = "";
	unsigned int sdo = msc_find_tag_by_id(data, total_len, index_off, hdr_sz, magic, sh_tid, cls);
	if (sdo == 0) return 0;

	if (strcmp(cls, "soso") == 0 && sdo + 0xB8u <= total_len)
	{
		return mrd_u32(data + sdo + 0xB0u);
	}
	if (strcmp(cls, "sotr") == 0 && sdo + 0x98u <= total_len)
	{
		unsigned int tid = mrd_u32(data + sdo + 0x94u);
		if (tid != 0 && tid != 0xFFFFFFFFu) return tid;
	}
	if (strcmp(cls, "schi") == 0 && sdo + 0x60u <= total_len)
	{
		unsigned int mc = mrd_u32(data + sdo + 0x54u);
		unsigned int mp = mrd_u32(data + sdo + 0x58u);
		if (mc > 0 && mc <= 8u && mp >= magic)
		{
			unsigned int idx = (prefer_map_idx >= 0 && (unsigned int)prefer_map_idx < mc)
				? (unsigned int)prefer_map_idx : 0u;
			unsigned int mo = (mp - magic) + idx * 220u;
			if (mo + 128u <= total_len)
			{
				unsigned int tid = mrd_u32(data + mo + 120u);
				if (tid != 0 && tid != 0xFFFFFFFFu) return tid;
				tid = mrd_u32(data + mo + 40u);
				if (tid != 0 && tid != 0xFFFFFFFFu) return tid;
			}
		}
	}
	return 0;
}

static int build_tris_from_indices(
	const unsigned short *idxs, unsigned int icnt, unsigned short ttype,
	unsigned int vcnt, struct msc_tri **out_tris, int *out_tcnt)
{
	unsigned int cap = (ttype == 1) ? (icnt > 2 ? icnt - 2 : 0) : (icnt / 3);
	struct msc_tri *tris;
	unsigned int n = 0, i;

	*out_tris = NULL;
	*out_tcnt = 0;
	if (cap == 0 || cap > MSC_MAX_TRIS) return 0;
	tris = (struct msc_tri *)malloc((size_t)cap * sizeof(*tris));
	if (!tris) return 0;

	if (ttype == 1)
	{
		for (i = 0; i + 2 < icnt; i++)
		{
			unsigned short a = idxs[i];
			unsigned short b = idxs[i + 1];
			unsigned short c = idxs[i + 2];
			if (i & 1) { unsigned short t = b; b = c; c = t; }
			if (a == 0xFFFFu || b == 0xFFFFu || c == 0xFFFFu) continue;
			if (a >= vcnt || b >= vcnt || c >= vcnt) continue;
			if (a == b || b == c || a == c) continue;
			tris[n].a = a; tris[n].b = b; tris[n].c = c;
			n++;
		}
	}
	else
	{
		for (i = 0; i + 2 < icnt; i += 3)
		{
			unsigned short a = idxs[i];
			unsigned short b = idxs[i + 1];
			unsigned short c = idxs[i + 2];
			if (a >= vcnt || b >= vcnt || c >= vcnt) continue;
			if (a == b || b == c || a == c) continue;
			tris[n].a = a; tris[n].b = b; tris[n].c = c;
			n++;
		}
	}
	if (n == 0) { free(tris); return 0; }
	*out_tris = tris;
	*out_tcnt = (int)n;
	return 1;
}

static void extract_model_parts(
	const unsigned char *data, unsigned int total_len,
	unsigned int index_off, unsigned int hdr_sz, unsigned int magic,
	int is_xbox, const char *bitmaps_map_path,
	const char *model_name, int is_sky, struct msc_scene_data *out)
{
	const char *cls = is_xbox ? "mode" : "mod2";
	unsigned int mdo, gc, gp, sc, sp, gi;
	unsigned int vert_base = 0, idx_base = 0;
	float u_sc, v_sc;

	mdo = msc_find_tag_off(data, total_len, index_off, hdr_sz, magic, cls, model_name);
	if (mdo == 0 || mdo + 0xE8u > total_len) return;

	if (!is_xbox)
	{
		vert_base = mrd_u32(data + index_off + 20u);
		idx_base = vert_base + mrd_u32(data + index_off + 28u);
	}

	u_sc = mrd_f32(data + mdo + 0x30u);
	v_sc = mrd_f32(data + mdo + 0x34u);
	if (!(u_sc > 0.01f && u_sc < 100.0f)) u_sc = 1.0f;
	if (!(v_sc > 0.01f && v_sc < 100.0f)) v_sc = 1.0f;

	gc = mrd_u32(data + mdo + 0xD0u);
	gp = mrd_u32(data + mdo + 0xD4u);
	sc = mrd_u32(data + mdo + 0xDCu);
	sp = mrd_u32(data + mdo + 0xE0u);
	if (gc == 0 || gc > 16u || gp < magic || sp < magic) return;

	for (gi = 0; gi < gc && out->part_count < MSC_MAX_PARTS; gi++)
	{
		unsigned int go = (gp - magic) + gi * 48u;
		unsigned int pc, pp, pi;
		if (go + 48u > total_len) break;
		pc = mrd_u32(data + go + 0x24u);
		pp = mrd_u32(data + go + 0x28u);
		if (pc == 0 || pc > 12u || pp < magic) continue;

		for (pi = 0; pi < pc && out->part_count < MSC_MAX_PARTS; pi++)
		{
			unsigned int psz = is_xbox ? 0x68u : 0x84u;
			unsigned int pto = (pp - magic) + pi * psz;
			short sh_idx;
			unsigned short ttype;
			unsigned int tcnt, icnt, vcnt, k;
			struct msc_vert *verts = NULL;
			unsigned short *idxs = NULL;
			struct msc_tri *tris = NULL;
			int tri_cnt = 0;
			int part_kind = MSC_PART_HALO_INNER;
			int blend = 0;
			int prefer_map = 0;
			unsigned int sh_tid = 0, bitm_tid = 0;
			unsigned char *rgba = NULL;
			int bw = 0, bh = 0;

			if (pto + psz > total_len) continue;
			sh_idx = mrd_i16(data + pto + 4u);
			ttype = mrd_u16(data + pto + 0x44u);
			tcnt = mrd_u32(data + pto + 0x48u);
			icnt = (ttype == 1) ? (tcnt + 2u) : (tcnt * 3u);
			vcnt = mrd_u32(data + pto + 0x58u);
			if (vcnt == 0 || vcnt > MSC_MAX_VERTS || tcnt == 0 || icnt > MSC_MAX_TRIS * 3u) continue;

			if (is_xbox)
			{
				unsigned int taddr = mrd_u32(data + pto + 0x4Cu);
				unsigned short vtype = mrd_u16(data + pto + 0x54u);
				unsigned int vhw = mrd_u32(data + pto + 0x64u);
				unsigned int vstride = (vtype == 5) ? 32u : ((vtype == 4) ? 68u : 0u);
				unsigned int vdata_va, voff, toff;
				if (vstride == 0 || taddr < magic || vhw < magic) continue;
				if ((vhw - magic) + 12u > total_len) continue;
				vdata_va = mrd_u32(data + (vhw - magic) + 4u);
				if (vdata_va < magic) continue;
				voff = vdata_va - magic;
				toff = taddr - magic;
				if (voff + vcnt * vstride > total_len || toff + icnt * 2u > total_len) continue;

				verts = (struct msc_vert *)malloc((size_t)vcnt * sizeof(*verts));
				idxs = (unsigned short *)malloc((size_t)icnt * sizeof(*idxs));
				if (!verts || !idxs) { free(verts); free(idxs); continue; }
				for (k = 0; k < vcnt; k++)
				{
					const unsigned char *vp = data + voff + k * vstride;
					verts[k].x = mrd_f32(vp + 0);
					verts[k].y = mrd_f32(vp + 4);
					verts[k].z = mrd_f32(vp + 8);
					if (vtype == 5)
					{
						msc_unpack_normal_11_11_10(mrd_u32(vp + 12), &verts[k].nx, &verts[k].ny, &verts[k].nz);
						verts[k].u = ((float)mrd_i16(vp + 24) / 32767.0f) * u_sc;
						verts[k].v = ((float)mrd_i16(vp + 26) / 32767.0f) * v_sc;
					}
					else
					{
						verts[k].nx = mrd_f32(vp + 12);
						verts[k].ny = mrd_f32(vp + 16);
						verts[k].nz = mrd_f32(vp + 20);
						verts[k].u = mrd_f32(vp + 48) * u_sc;
						verts[k].v = mrd_f32(vp + 52) * v_sc;
					}
				}
				for (k = 0; k < icnt; k++)
					idxs[k] = mrd_u16(data + toff + k * 2u);
			}
			else
			{
				unsigned int strip_off = mrd_u32(data + pto + 0x4Cu);
				unsigned int vert_off = mrd_u32(data + pto + 0x64u);
				unsigned int av = vert_base + vert_off;
				unsigned int ai = idx_base + strip_off;
				if (av + vcnt * 68u > total_len || ai + icnt * 2u > total_len) continue;
				verts = (struct msc_vert *)malloc((size_t)vcnt * sizeof(*verts));
				idxs = (unsigned short *)malloc((size_t)icnt * sizeof(*idxs));
				if (!verts || !idxs) { free(verts); free(idxs); continue; }
				for (k = 0; k < vcnt; k++)
				{
					const unsigned char *vp = data + av + k * 68u;
					verts[k].x = mrd_f32(vp + 0);
					verts[k].y = mrd_f32(vp + 4);
					verts[k].z = mrd_f32(vp + 8);
					verts[k].nx = mrd_f32(vp + 12);
					verts[k].ny = mrd_f32(vp + 16);
					verts[k].nz = mrd_f32(vp + 20);
					verts[k].u = mrd_f32(vp + 48) * u_sc;
					verts[k].v = mrd_f32(vp + 52) * v_sc;
				}
				for (k = 0; k < icnt; k++)
					idxs[k] = mrd_u16(data + ai + k * 2u);
			}

			if (!build_tris_from_indices(idxs, icnt, ttype, vcnt, &tris, &tri_cnt))
			{
				free(verts);
				free(idxs);
				continue;
			}
			free(idxs);

			if (is_sky)
			{
				if (sh_idx == 0) { part_kind = MSC_PART_SPACE_DOME; blend = 0; prefer_map = 2; }
				else if (sh_idx == 3) { part_kind = MSC_PART_GALAXY; blend = 2; prefer_map = 0; }
				else if (sh_idx == 1) { part_kind = MSC_PART_THRESHOLD; blend = 1; prefer_map = 0; }
				else { part_kind = MSC_PART_BASIS; blend = 1; prefer_map = 0; }
			}
			else
			{
				if (sh_idx == 0) { part_kind = MSC_PART_HALO_INNER; blend = 0; }
				else if (sh_idx == 1) { part_kind = MSC_PART_HALO_OUTER; blend = 0; }
				else { part_kind = MSC_PART_HALO_SHADOW; blend = 1; }
			}

			if (sh_idx >= 0 && (unsigned int)sh_idx < sc)
			{
				unsigned int so = (sp - magic) + (unsigned int)sh_idx * 32u;
				if (so + 16u <= total_len)
				{
					sh_tid = mrd_u32(data + so + 12u);
					bitm_tid = resolve_shader_bitmap_tid(data, total_len, index_off, hdr_sz, magic, sh_tid, prefer_map);
					if (bitm_tid)
						msc_decode_bitm_from_map(data, total_len, index_off, hdr_sz, magic, is_xbox, bitmaps_map_path,
							bitm_tid, &rgba, &bw, &bh);
				}
			}

			{
				struct msc_part *dst = &out->parts[out->part_count++];
				memset(dst, 0, sizeof(*dst));
				dst->kind = part_kind;
				dst->blend_mode = blend;
				dst->vert_count = (int)vcnt;
				dst->tri_count = tri_cnt;
				dst->verts = verts;
				dst->tris = tris;
				dst->tex_w = bw;
				dst->tex_h = bh;
				dst->tex_rgba = rgba;
				dst->sdl_tex_dirty = (rgba != NULL) ? 1 : 0;
			}
		}
	}
}

static int save_fms_cache(const char *path, const struct msc_scene_data *sc)
{
	FILE *fp = fopen(path, "wb");
	unsigned char hdr[8];
	int i;
	if (!fp) return 0;
	memcpy(hdr, "FMS2", 4);
	mwr_u32(hdr + 4, (unsigned int)sc->part_count);
	fwrite(hdr, 1, 8, fp);
	for (i = 0; i < sc->part_count; i++)
	{
		const struct msc_part *p = &sc->parts[i];
		unsigned char ph[24];
		mwr_u32(ph + 0, (unsigned int)p->kind);
		mwr_u32(ph + 4, (unsigned int)p->blend_mode);
		mwr_u32(ph + 8, (unsigned int)p->vert_count);
		mwr_u32(ph + 12, (unsigned int)p->tri_count);
		mwr_u32(ph + 16, (unsigned int)p->tex_w);
		mwr_u32(ph + 20, (unsigned int)p->tex_h);
		fwrite(ph, 1, 24, fp);
		if (p->vert_count > 0 && p->verts)
			fwrite(p->verts, sizeof(struct msc_vert), (size_t)p->vert_count, fp);
		if (p->tri_count > 0 && p->tris)
			fwrite(p->tris, sizeof(struct msc_tri), (size_t)p->tri_count, fp);
		if (p->tex_w > 0 && p->tex_h > 0 && p->tex_rgba)
			fwrite(p->tex_rgba, 4, (size_t)p->tex_w * (size_t)p->tex_h, fp);
	}
	fclose(fp);
	return 1;
}

static int load_fms_cache(const char *path, struct msc_scene_data *sc)
{
	FILE *fp = fopen(path, "rb");
	unsigned char hdr[8];
	unsigned int pcnt, i;
	if (!fp) return 0;
	if (fread(hdr, 1, 8, fp) != 8 || memcmp(hdr, "FMS2", 4) != 0)
	{
		fclose(fp);
		return 0;
	}
	pcnt = mrd_u32(hdr + 4);
	if (pcnt == 0 || pcnt > MSC_MAX_PARTS)
	{
		fclose(fp);
		return 0;
	}
	for (i = 0; i < pcnt; i++)
	{
		unsigned char ph[24];
		struct msc_part *p = &sc->parts[i];
		unsigned int vc, tc, tw, th;
		if (fread(ph, 1, 24, fp) != 24) goto fail;
		p->kind = (int)mrd_u32(ph + 0);
		p->blend_mode = (int)mrd_u32(ph + 4);
		vc = mrd_u32(ph + 8);
		tc = mrd_u32(ph + 12);
		tw = mrd_u32(ph + 16);
		th = mrd_u32(ph + 20);
		if (vc == 0 || vc > MSC_MAX_VERTS || tc == 0 || tc > MSC_MAX_TRIS) goto fail;
		if (tw > 2048u || th > 2048u) goto fail;
		p->vert_count = (int)vc;
		p->tri_count = (int)tc;
		p->tex_w = (int)tw;
		p->tex_h = (int)th;
		p->verts = (struct msc_vert *)malloc((size_t)vc * sizeof(*p->verts));
		p->tris = (struct msc_tri *)malloc((size_t)tc * sizeof(*p->tris));
		if (!p->verts || !p->tris) goto fail;
		if (fread(p->verts, sizeof(struct msc_vert), (size_t)vc, fp) != (size_t)vc) goto fail;
		if (fread(p->tris, sizeof(struct msc_tri), (size_t)tc, fp) != (size_t)tc) goto fail;
		if (tw > 0 && th > 0)
		{
			size_t nb = (size_t)tw * (size_t)th * 4u;
			p->tex_rgba = (unsigned char *)malloc(nb);
			if (!p->tex_rgba || fread(p->tex_rgba, 1, nb, fp) != nb) goto fail;
			p->sdl_tex_dirty = 1;
		}
		sc->part_count++;
	}
	fclose(fp);
	return 1;
fail:
	fclose(fp);
	msc_free_scene_data(sc);
	return 0;
}

static unsigned char *load_full_map(const char *path, int *out_ver, unsigned int *out_len)
{
	FILE *fp;
	long fsz;
	unsigned char *raw, *decomp;
	int ver;

	*out_ver = -1;
	*out_len = 0;
	fp = fopen(path, "rb");
	if (!fp) return NULL;
	fseek(fp, 0, SEEK_END);
	fsz = ftell(fp);
	if (fsz < 2048 || fsz > 128L * 1024L * 1024L) { fclose(fp); return NULL; }
	fseek(fp, 0, SEEK_SET);
	raw = (unsigned char *)malloc((size_t)fsz);
	if (!raw || fread(raw, 1, (size_t)fsz, fp) != (size_t)fsz)
	{
		free(raw);
		fclose(fp);
		return NULL;
	}
	fclose(fp);

	ver = (int)mrd_u32(raw + 4);
	*out_ver = ver;
	if (ver == 5)
	{
		/* Xbox maps: 2048-byte header + zlib-compressed body. */
		unsigned int cap = 40u * 1024u * 1024u;
		z_stream zs;
		int ret;
		decomp = (unsigned char *)malloc(cap);
		if (!decomp) { free(raw); return NULL; }
		memcpy(decomp, raw, 2048);
		memset(&zs, 0, sizeof(zs));
		zs.next_in = raw + 2048;
		zs.avail_in = (uInt)(fsz - 2048);
		zs.next_out = decomp + 2048;
		zs.avail_out = cap - 2048u;
		if (inflateInit(&zs) != Z_OK)
		{
			free(decomp);
			free(raw);
			return NULL;
		}
		ret = inflate(&zs, Z_FINISH);
		inflateEnd(&zs);
		free(raw);
		if (ret != Z_STREAM_END && zs.total_out < 1024u * 1024u)
		{
			free(decomp);
			return NULL;
		}
		*out_len = 2048u + (unsigned int)zs.total_out;
		return decomp;
	}
	*out_len = (unsigned int)fsz;
	return raw;
}

static int extract_or_load_h1_scene(struct msc_scene_data *out)
{
	char cdir[560], fms_path[640], in_wav[640], loop_wav[640];
	char ui_map[640], bmp_map[640] = "", snd_map[640] = "";
	int ver;
	unsigned int total_len = 0, index_off, idx_base, hdr_sz, magic;
	unsigned char *map_data;
	int have_fms, have_loop;

	memset(out, 0, sizeof(*out));
	if (!msc_cache_dir(cdir, sizeof(cdir))) return 0;
	snprintf(fms_path, sizeof(fms_path), "%s\\h1_scene.fms", cdir);
	snprintf(in_wav, sizeof(in_wav), "%s\\h1_title_in.wav", cdir);
	snprintf(loop_wav, sizeof(loop_wav), "%s\\h1_title_loop.wav", cdir);

	have_fms = load_fms_cache(fms_path, out);
	have_loop = fs_plat_file_exists(loop_wav);
	if (have_fms && have_loop)
	{
		if (fs_plat_file_exists(in_wav))
			snprintf(out->intro_wav, sizeof(out->intro_wav), "%s", in_wav);
		snprintf(out->loop_wav, sizeof(out->loop_wav), "%s", loop_wav);
		return 1;
	}

	ver = find_best_ui_map(ui_map, sizeof(ui_map));
	if (ver < 0 || !ui_map[0])
	{
		msc_free_scene_data(out);
		return 0;
	}
	{
		const char *sl = strrchr(ui_map, '\\');
		if (!sl) sl = strrchr(ui_map, '/');
		if (sl)
		{
			size_t dlen = (size_t)(sl - ui_map);
			snprintf(bmp_map, sizeof(bmp_map), "%.*s\\bitmaps.map", (int)dlen, ui_map);
			snprintf(snd_map, sizeof(snd_map), "%.*s\\sounds.map", (int)dlen, ui_map);
		}
	}

	map_data = load_full_map(ui_map, &ver, &total_len);
	if (!map_data || total_len < 4096u)
	{
		free(map_data);
		msc_free_scene_data(out);
		return 0;
	}
	index_off = mrd_u32(map_data + 16u);
	hdr_sz = (ver == 5) ? 36u : 40u;
	if (index_off + hdr_sz > total_len)
	{
		free(map_data);
		msc_free_scene_data(out);
		return 0;
	}
	idx_base = mrd_u32(map_data + index_off);
	magic = idx_base - (index_off + hdr_sz);

	if (!have_loop)
	{
		extract_h1_music_wav(map_data, total_len, index_off, hdr_sz, magic,
			(ver == 5), snd_map, "sound\\music\\title1\\in", "monks1b", in_wav);
		extract_h1_music_wav(map_data, total_len, index_off, hdr_sz, magic,
			(ver == 5), snd_map, "sound\\music\\title1\\loops", "halo_orig", loop_wav);
	}
	if (!have_fms)
	{
		msc_free_scene_data(out);
		extract_model_parts(map_data, total_len, index_off, hdr_sz, magic,
			(ver == 5), bmp_map, "sky\\sky_ui\\sky_ui", 1, out);
		extract_model_parts(map_data, total_len, index_off, hdr_sz, magic,
			(ver == 5), bmp_map, "scenery\\halo\\halo", 0, out);
		if (out->part_count > 0)
			save_fms_cache(fms_path, out);
	}
	free(map_data);

	if (fs_plat_file_exists(in_wav))
		snprintf(out->intro_wav, sizeof(out->intro_wav), "%s", in_wav);
	if (fs_plat_file_exists(loop_wav))
		snprintf(out->loop_wav, sizeof(out->loop_wav), "%s", loop_wav);

	return (out->part_count > 0) ? 1 : 0;
}

#ifdef _WIN32
static DWORD WINAPI msc_worker_proc(LPVOID param)
{
	struct msc_scene_data loaded;
	int ok;
	(void)param;
	ok = extract_or_load_h1_scene(&loaded);
	msc_ensure_lock();
	EnterCriticalSection(&s_lock);
	if (ok && !s_stopping)
	{
		msc_free_scene_data(&s_pending);
		s_pending = loaded;
		s_has_pending = 1;
		s_state = MSC_STATE_READY;
	}
	else
	{
		msc_free_scene_data(&loaded);
		s_state = MSC_STATE_UNAVAILABLE;
	}
	LeaveCriticalSection(&s_lock);
	return 0;
}
#endif

static void msc_start_load_if_needed(void)
{
	if (s_state == MSC_STATE_LOADING || s_state == MSC_STATE_READY)
		return;
	s_state = MSC_STATE_LOADING;
#ifdef _WIN32
	msc_ensure_lock();
	if (s_thread)
	{
		WaitForSingleObject(s_thread, 200);
		CloseHandle(s_thread);
		s_thread = NULL;
	}
	s_thread = CreateThread(NULL, 0, msc_worker_proc, NULL, 0, NULL);
	if (!s_thread)
		s_state = MSC_STATE_UNAVAILABLE;
#else
	if (extract_or_load_h1_scene(&s_pending))
	{
		s_has_pending = 1;
		s_state = MSC_STATE_READY;
	}
	else
	{
		s_state = MSC_STATE_UNAVAILABLE;
	}
#endif
}

static void msc_promote_pending(void)
{
	if (!s_has_pending) return;
#ifdef _WIN32
	msc_ensure_lock();
	EnterCriticalSection(&s_lock);
#endif
	if (s_has_pending)
	{
		msc_free_scene_data(&s_scene);
		s_scene = s_pending;
		memset(&s_pending, 0, sizeof(s_pending));
		s_has_pending = 0;
	}
#ifdef _WIN32
	LeaveCriticalSection(&s_lock);
#endif
}

/* =========================================================================
 * Public API
 * ========================================================================= */

void fs_menu_scene_set_roots(const char *maps_dir, const char *suite_root, const char *mcc_root)
{
	snprintf(s_maps_dir, sizeof(s_maps_dir), "%s", maps_dir ? maps_dir : "");
	snprintf(s_suite_root, sizeof(s_suite_root), "%s", suite_root ? suite_root : "");
	snprintf(s_mcc_root, sizeof(s_mcc_root), "%s", mcc_root ? mcc_root : "");
	s_cached_avail = -1;
	s_cached_ui_map[0] = '\0';
}

int fs_menu_scene_is_available(const char *theme_slug)
{
	unsigned long now;
	if (!theme_slug || strcmp(theme_slug, "halo_ce") != 0)
		return 0;
	now = (unsigned long)SDL_GetTicks();
	if (s_cached_avail < 0 || (now - s_last_avail_check_ms) > 4000UL)
	{
		s_last_avail_check_ms = now;
		s_cached_avail = (find_best_ui_map(s_cached_ui_map, sizeof(s_cached_ui_map)) >= 0) ? 1 : 0;
	}
	return s_cached_avail;
}

void fs_menu_scene_set_active(const char *theme_slug, int enabled, struct fs_audio_ctx *audio)
{
	if (!enabled || !fs_menu_scene_is_available(theme_slug))
	{
		s_active = 0;
		s_music_started = 0;
		if (audio) fs_audio_music_stop(audio);
		return;
	}
	s_active = 1;
	s_music_started = 0;
	if (s_state == MSC_STATE_READY)
	{
		msc_promote_pending();
		if (audio && s_scene.loop_wav[0])
		{
			fs_audio_music_start_wavs(audio, "halo_ce_title1",
				s_scene.intro_wav[0] ? s_scene.intro_wav : NULL, s_scene.loop_wav);
			s_music_started = 1;
		}
	}
	else if (s_state == MSC_STATE_IDLE || s_state == MSC_STATE_UNAVAILABLE)
	{
		msc_start_load_if_needed();
	}
}

void fs_menu_scene_tick(struct fs_audio_ctx *audio)
{
	if (!s_active) return;
	if (s_state == MSC_STATE_READY)
	{
		msc_promote_pending();
		if (!s_music_started && audio && s_scene.loop_wav[0])
		{
			fs_audio_music_start_wavs(audio, "halo_ce_title1",
				s_scene.intro_wav[0] ? s_scene.intro_wav : NULL, s_scene.loop_wav);
			s_music_started = 1;
		}
	}
}

int fs_menu_scene_get_state(void)
{
	return (int)s_state;
}

void fs_menu_scene_wait_idle(unsigned long timeout_ms)
{
#ifdef _WIN32
	if (s_thread)
		WaitForSingleObject(s_thread, (DWORD)timeout_ms);
#else
	(void)timeout_ms;
#endif
	if (s_state == MSC_STATE_READY)
		msc_promote_pending();
}

void fs_menu_scene_shutdown(void)
{
	s_stopping = 1;
	s_active = 0;
#ifdef _WIN32
	if (s_thread)
	{
		WaitForSingleObject(s_thread, 2000);
		CloseHandle(s_thread);
		s_thread = NULL;
	}
#endif
	msc_free_scene_data(&s_scene);
	msc_free_scene_data(&s_pending);
	free(s_sort_buf); s_sort_buf = NULL; s_sort_cap = 0;
	free(s_gpu_verts); s_gpu_verts = NULL; s_gpu_cap = 0;
	s_tex_ren = NULL;
	s_state = MSC_STATE_IDLE;
#ifdef _WIN32
	if (s_lock_init)
	{
		DeleteCriticalSection(&s_lock);
		s_lock_init = 0;
	}
#endif
}

/* =========================================================================
 * Real-time 60fps SDL3 GPU Renderer (Sky Dome + Threshold + Rotating Halo Ring)
 * ========================================================================= */

struct msc_clip_v
{
	float x, y, z;
	float u, v;
	float lum;
};

static int msc_sort_cmp(const void *pa, const void *pb)
{
	const struct msc_tri_sort *a = (const struct msc_tri_sort *)pa;
	const struct msc_tri_sort *b = (const struct msc_tri_sort *)pb;
	if (a->depth > b->depth) return -1;
	if (a->depth < b->depth) return 1;
	return 0;
}

static void msc_ensure_part_tex(SDL_Renderer *ren, struct msc_part *p)
{
	if (!ren || !p) return;
	if (s_tex_ren != ren && p->sdl_tex)
	{
		SDL_DestroyTexture(p->sdl_tex);
		p->sdl_tex = NULL;
		p->sdl_tex_dirty = (p->tex_rgba != NULL);
	}
	if (p->sdl_tex_dirty && p->tex_rgba && p->tex_w > 0 && p->tex_h > 0)
	{
		if (p->sdl_tex) SDL_DestroyTexture(p->sdl_tex);
		p->sdl_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, p->tex_w, p->tex_h);
		if (p->sdl_tex)
		{
			SDL_UpdateTexture(p->sdl_tex, NULL, p->tex_rgba, p->tex_w * 4);
			SDL_SetTextureScaleMode(p->sdl_tex, SDL_SCALEMODE_LINEAR);
			if (p->blend_mode == 2)
				SDL_SetTextureBlendMode(p->sdl_tex, SDL_BLENDMODE_ADD);
			else if (p->blend_mode == 1)
				SDL_SetTextureBlendMode(p->sdl_tex, SDL_BLENDMODE_BLEND);
			else
				SDL_SetTextureBlendMode(p->sdl_tex, SDL_BLENDMODE_NONE);
		}
		p->sdl_tex_dirty = 0;
	}
}

static int clip_tri_near(const struct msc_clip_v in[3], float z_near, struct msc_clip_v out[4])
{
	int out_n = 0, i;
	for (i = 0; i < 3; i++)
	{
		const struct msc_clip_v *a = &in[i];
		const struct msc_clip_v *b = &in[(i + 1) % 3];
		int a_in = (a->z >= z_near);
		int b_in = (b->z >= z_near);
		if (a_in && b_in)
		{
			out[out_n++] = *b;
		}
		else if (a_in && !b_in)
		{
			float t = (z_near - a->z) / (b->z - a->z);
			out[out_n].x = a->x + (b->x - a->x) * t;
			out[out_n].y = a->y + (b->y - a->y) * t;
			out[out_n].z = z_near;
			out[out_n].u = a->u + (b->u - a->u) * t;
			out[out_n].v = a->v + (b->v - a->v) * t;
			out[out_n].lum = a->lum + (b->lum - a->lum) * t;
			out_n++;
		}
		else if (!a_in && b_in)
		{
			float t = (z_near - a->z) / (b->z - a->z);
			out[out_n].x = a->x + (b->x - a->x) * t;
			out[out_n].y = a->y + (b->y - a->y) * t;
			out[out_n].z = z_near;
			out[out_n].u = a->u + (b->u - a->u) * t;
			out[out_n].v = a->v + (b->v - a->v) * t;
			out[out_n].lum = a->lum + (b->lum - a->lum) * t;
			out_n++;
			out[out_n++] = *b;
		}
	}
	return out_n;
}

static void render_part_mesh(
	SDL_Renderer *ren, struct msc_part *p,
	int win_w, int win_h, float fov_px,
	float r00, float r01, float r02,
	float r10, float r11, float r12,
	float r20, float r21, float r22,
	float tx, float ty, float tz,
	float z_near, float alpha_mul, float tint_r, float tint_g, float tint_b, int do_light)
{
	float cx = (float)win_w * 0.5f;
	float cy = (float)win_h * 0.5f;
	int i, out_v = 0;

	if (!p || p->vert_count <= 0 || p->tri_count <= 0) return;
	msc_ensure_part_tex(ren, p);
	if (!p->sdl_tex) return;

	if (p->tri_count > s_sort_cap)
	{
		s_sort_cap = p->tri_count + 1024;
		s_sort_buf = (struct msc_tri_sort *)realloc(s_sort_buf, (size_t)s_sort_cap * sizeof(*s_sort_buf));
	}
	if (p->tri_count * 6 > s_gpu_cap)
	{
		s_gpu_cap = p->tri_count * 6 + 1024;
		s_gpu_verts = (SDL_Vertex *)realloc(s_gpu_verts, (size_t)s_gpu_cap * sizeof(*s_gpu_verts));
	}
	if (!s_sort_buf || !s_gpu_verts) return;

	for (i = 0; i < p->tri_count; i++)
	{
		const struct msc_tri *tr = &p->tris[i];
		const struct msc_vert *va = &p->verts[tr->a];
		const struct msc_vert *vb = &p->verts[tr->b];
		const struct msc_vert *vc = &p->verts[tr->c];
		float za = r20 * va->x + r21 * va->y + r22 * va->z + tz;
		float zb = r20 * vb->x + r21 * vb->y + r22 * vb->z + tz;
		float zc = r20 * vc->x + r21 * vc->y + r22 * vc->z + tz;
		s_sort_buf[i].idx = i;
		s_sort_buf[i].depth = (za + zb + zc) * 0.333333f;
	}
	qsort(s_sort_buf, (size_t)p->tri_count, sizeof(*s_sort_buf), msc_sort_cmp);

	for (i = 0; i < p->tri_count; i++)
	{
		const struct msc_tri *tr = &p->tris[s_sort_buf[i].idx];
		const struct msc_vert *vs[3];
		struct msc_clip_v inv[3], clipped[4];
		int k, cn;

		vs[0] = &p->verts[tr->a];
		vs[1] = &p->verts[tr->b];
		vs[2] = &p->verts[tr->c];

		for (k = 0; k < 3; k++)
		{
			const struct msc_vert *v = vs[k];
			float vx = r00 * v->x + r01 * v->y + r02 * v->z + tx;
			float vy = r10 * v->x + r11 * v->y + r12 * v->z + ty;
			float vz = r20 * v->x + r21 * v->y + r22 * v->z + tz;
			float lum = 1.0f;
			if (do_light)
			{
				float nx = r00 * v->nx + r01 * v->ny + r02 * v->nz;
				float ny = r10 * v->nx + r11 * v->ny + r12 * v->nz;
				float nz = r20 * v->nx + r21 * v->ny + r22 * v->nz;
				float ndl = nx * 0.65f + ny * 0.45f - nz * 0.60f;
				if (ndl < 0.0f) ndl = 0.0f;
				lum = 0.28f + 0.72f * ndl;
			}
			inv[k].x = vx; inv[k].y = vy; inv[k].z = vz;
			inv[k].u = v->u; inv[k].v = v->v; inv[k].lum = lum;
		}
		if (inv[0].z < z_near && inv[1].z < z_near && inv[2].z < z_near)
			continue;

		cn = clip_tri_near(inv, z_near, clipped);
		if (cn < 3) continue;

		{
			int t;
			for (t = 1; t + 1 < cn; t++)
			{
				const struct msc_clip_v *cv[3];
				int m;
				cv[0] = &clipped[0];
				cv[1] = &clipped[t];
				cv[2] = &clipped[t + 1];
				for (m = 0; m < 3; m++)
				{
					float iw = 1.0f / cv[m]->z;
					SDL_Vertex *gv = &s_gpu_verts[out_v++];
					gv->position.x = cx + cv[m]->x * iw * fov_px;
					gv->position.y = cy - cv[m]->y * iw * fov_px;
					gv->tex_coord.x = cv[m]->u;
					gv->tex_coord.y = cv[m]->v;
					gv->color.r = tint_r * cv[m]->lum;
					gv->color.g = tint_g * cv[m]->lum;
					gv->color.b = tint_b * cv[m]->lum;
					gv->color.a = alpha_mul;
				}
			}
		}
	}

	if (out_v >= 3)
	{
		SDL_SetRenderDrawBlendMode(ren, (p->blend_mode == 2) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
		SDL_RenderGeometry(ren, p->sdl_tex, s_gpu_verts, out_v, NULL, 0);
	}
}

static void draw_subtle_stars(SDL_Renderer *ren, int win_w, int win_h, float t_s)
{
	unsigned int rng = 0x104A1004u;
	int i;
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	for (i = 0; i < 160; i++)
	{
		float rx, ry, tw;
		unsigned char a;
		rng = rng * 1664525u + 1013904223u;
		rx = (float)(rng & 0xFFFFu) / 65535.0f;
		rng = rng * 1664525u + 1013904223u;
		ry = (float)(rng & 0xFFFFu) / 65535.0f;
		tw = 0.65f + 0.35f * sinf(t_s * (0.9f + (float)(i % 7) * 0.25f) + (float)i);
		a = (unsigned char)(110.0f * tw + (i % 5 == 0 ? 75.0f : 0.0f));
		SDL_SetRenderDrawColor(ren, 210, 228, 255, a);
		{
			SDL_FRect r;
			r.x = fmodf(rx * (float)win_w + t_s * 1.6f, (float)win_w);
			r.y = ry * (float)win_h;
			r.w = (i % 9 == 0) ? 2.0f : 1.0f;
			r.h = r.w;
			SDL_RenderFillRect(ren, &r);
		}
	}
}

int fs_menu_scene_render(SDL_Renderer *ren, int win_w, int win_h, unsigned long now_ms)
{
	float t_s, sky_yaw, fov_px;
	float cyaw, syaw, cp, sp, cr, sr;
	float r00, r01, r02, r10, r11, r12, r20, r21, r22;
	float spin, cspin, sspin, tilt, ct, st, roll, croll, sroll;
	float h00, h01, h02, h10, h11, h12, h20, h21, h22;
	float a00, a01, a02, a10, a11, a12, a20, a21, a22;
	int i;

	if (!ren || !s_active || s_state != MSC_STATE_READY || win_w < 64 || win_h < 64)
		return 0;

	msc_promote_pending();
	if (s_scene.part_count <= 0)
		return 0;
	if (s_tex_ren != ren)
		s_tex_ren = ren;

	t_s = (float)now_ms * 0.001f;
	fov_px = (float)win_h * 0.92f;

	/* Deep space clear */
	SDL_SetRenderViewport(ren, NULL);
	SDL_SetRenderClipRect(ren, NULL);
	SDL_SetRenderDrawColor(ren, 2, 6, 13, 255);
	SDL_RenderClear(ren);

	/* Pass 1: Skybox (space dome + galaxy + Threshold + Basis) */
	sky_yaw = 1.65f + sinf(t_s * 0.032f) * 0.10f;
	cyaw = cosf(sky_yaw); syaw = sinf(sky_yaw);
	cp = cosf(0.12f); sp = sinf(0.12f);
	cr = cosf(0.0f); sr = sinf(0.0f);
	(void)cr; (void)sr;
	r00 = cyaw; r01 = syaw; r02 = 0.0f;
	r10 = -sp * syaw; r11 = sp * cyaw; r12 = cp;
	r20 = -cp * syaw; r21 = cp * cyaw; r22 = -sp;

	for (i = 0; i < s_scene.part_count; i++)
	{
		struct msc_part *p = &s_scene.parts[i];
		if (p->kind == MSC_PART_SPACE_DOME)
			render_part_mesh(ren, p, win_w, win_h, fov_px,
				r00, r01, r02, r10, r11, r12, r20, r21, r22,
				0.0f, 0.0f, 0.0f, 40.0f, 1.0f, 0.78f, 0.86f, 1.0f, 0);
	}
	draw_subtle_stars(ren, win_w, win_h, t_s);
	for (i = 0; i < s_scene.part_count; i++)
	{
		struct msc_part *p = &s_scene.parts[i];
		if (p->kind == MSC_PART_GALAXY)
			render_part_mesh(ren, p, win_w, win_h, fov_px,
				r00, r01, r02, r10, r11, r12, r20, r21, r22,
				0.0f, 0.0f, 0.0f, 40.0f, 0.62f, 0.82f, 0.90f, 1.0f, 0);
		else if (p->kind == MSC_PART_THRESHOLD || p->kind == MSC_PART_BASIS)
			render_part_mesh(ren, p, win_w, win_h, fov_px,
				r00, r01, r02, r10, r11, r12, r20, r21, r22,
				0.0f, 0.0f, 0.0f, 40.0f, 0.96f, 1.0f, 1.0f, 1.0f, 0);
	}

	/* Pass 2: Iconic slowly-rotating Halo Installation 04 ringworld (scenery\halo\halo) */
	spin = t_s * 0.055f + 0.65f;
	tilt = 0.52f + sinf(t_s * 0.08f) * 0.03f;
	roll = -0.32f + cosf(t_s * 0.06f) * 0.02f;
	cspin = cosf(spin); sspin = sinf(spin);
	ct = cosf(tilt); st = sinf(tilt);
	croll = cosf(roll); sroll = sinf(roll);

	/* R_y(spin) */
	a00 = cspin; a01 = 0.0f; a02 = sspin;
	a10 = 0.0f;  a11 = 1.0f; a12 = 0.0f;
	a20 = -sspin; a21 = 0.0f; a22 = cspin;

	/* R_z(roll) * R_x(tilt) * R_y(spin) */
	h00 = croll * a00 - sroll * (ct * a10 - st * a20);
	h01 = croll * a01 - sroll * (ct * a11 - st * a21);
	h02 = croll * a02 - sroll * (ct * a12 - st * a22);
	h10 = sroll * a00 + croll * (ct * a10 - st * a20);
	h11 = sroll * a01 + croll * (ct * a11 - st * a21);
	h12 = sroll * a02 + croll * (ct * a12 - st * a22);
	h20 = st * a10 + ct * a20;
	h21 = st * a11 + ct * a21;
	h22 = st * a12 + ct * a22;

	for (i = 0; i < s_scene.part_count; i++)
	{
		struct msc_part *p = &s_scene.parts[i];
		if (p->kind == MSC_PART_HALO_OUTER)
			render_part_mesh(ren, p, win_w, win_h, fov_px,
				h00, h01, h02, h10, h11, h12, h20, h21, h22,
				3.2f, -1.2f, 41.0f, 1.0f, 1.0f, 0.94f, 0.97f, 1.0f, 1);
	}
	for (i = 0; i < s_scene.part_count; i++)
	{
		struct msc_part *p = &s_scene.parts[i];
		if (p->kind == MSC_PART_HALO_INNER)
			render_part_mesh(ren, p, win_w, win_h, fov_px,
				h00, h01, h02, h10, h11, h12, h20, h21, h22,
				3.2f, -1.2f, 41.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1);
	}
	for (i = 0; i < s_scene.part_count; i++)
	{
		struct msc_part *p = &s_scene.parts[i];
		if (p->kind == MSC_PART_HALO_SHADOW)
			render_part_mesh(ren, p, win_w, win_h, fov_px,
				h00, h01, h02, h10, h11, h12, h20, h21, h22,
				3.2f, -1.2f, 41.0f, 1.0f, 0.45f, 0.85f, 0.90f, 1.0f, 0);
	}

	/* Soft atmospheric readability wash behind RmlUi panels */
	{
		SDL_FRect full;
		full.x = 0.0f; full.y = 0.0f; full.w = (float)win_w; full.h = (float)win_h;
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(ren, 3, 9, 18, 28);
		SDL_RenderFillRect(ren, &full);
	}
	return 1;
}
