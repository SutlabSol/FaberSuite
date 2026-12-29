#include "fs_model3d.h"
#include "fs_cosmetics.h"
#include "fs_game_asset_cache.h"
#include "fs_platform.h"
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

#define M3D_XBOX_TAG_BASE 0x803A6000u
#define M3D_PC_TAG_BASE   0x40440000u
#define M3D_MAX_TAG_BYTES (64u * 1024u * 1024u)
#define M3D_MAX_VERTS     32768
#define M3D_MAX_TRIS      65536
#define M3D_MAX_SHADERS   16
#define M3D_MAX_BITMAP_PX (2u * 1024u * 1024u)

enum
{
	M3D_SLOT_SPARTAN = 0,
	M3D_SLOT_ELITE_BASE = 1,
	M3D_SLOT_ELITE_ARMORED = 2,
	M3D_SLOT_COUNT = 3
};

enum
{
	M3D_STATE_IDLE = 0,
	M3D_STATE_LOADING = 1,
	M3D_STATE_READY = 2,
	M3D_STATE_UNAVAILABLE = 3
};

enum
{
	M3D_MAT_PRIMARY = 0,
	M3D_MAT_SECONDARY = 1,
	M3D_MAT_VISOR = 2,
	M3D_MAT_TEETH = 3
};

struct m3d_vert
{
	float x, y, z;
	float nx, ny, nz;
	float u, v;
};

struct m3d_tri
{
	unsigned short v0, v1, v2;
	unsigned char mat;
	unsigned char shader_idx;
};

struct m3d_bitmap_img
{
	unsigned char *rgba;
	int w, h;
};

struct m3d_shader_tex
{
	unsigned char mat;
	struct m3d_bitmap_img base;
	struct m3d_bitmap_img multi;
};

struct m3d_mesh
{
	struct m3d_vert *verts;
	int vert_count;
	struct m3d_tri *tris;
	int tri_count;
	struct m3d_shader_tex shaders[M3D_MAX_SHADERS];
	int shader_count;
	int is_xbox_multi;
	float cx, cy, cz;
	float min_z, max_z;
	float radius;
};

struct m3d_proj_vert
{
	float sx, sy, vz, iw;
	float cnx, cny, cnz;
	float u, v;
};

struct m3d_tex_cache
{
	int valid;
	int pri, sec, vis, vis_style, armor_skin;
	unsigned char *rgba[M3D_MAX_SHADERS];
	int bw[M3D_MAX_SHADERS];
	int bh[M3D_MAX_SHADERS];
};

#define M3D_MAX_ROOTS 12
static char s_roots[M3D_MAX_ROOTS][512];
static int s_root_count = 0;
static volatile int s_loader_running = 0;
static struct m3d_mesh s_meshes[M3D_SLOT_COUNT];
static int s_states[M3D_SLOT_COUNT] = { M3D_STATE_IDLE, M3D_STATE_IDLE, M3D_STATE_IDLE };
static struct m3d_tex_cache s_tex_cache[M3D_SLOT_COUNT];
static int s_started = 0;
static volatile int s_stopping = 0;

static float s_yaw = 0.48f;
static float s_yaw_vel = 0.0f;
static float s_pitch = -0.08f;
static float s_zoom = 1.16f;
static float s_zoom_target = 1.16f;
static int s_dragging = 0;
static float s_last_mx = 0.0f;
static float s_last_my = 0.0f;
static float s_last_rx = 0.0f, s_last_ry = 0.0f, s_last_rw = 0.0f, s_last_rh = 0.0f;
static int s_has_viewport = 0;
static unsigned long s_last_tick_ms = 0;

static struct m3d_proj_vert *s_pv = NULL;
static int s_pv_cap = 0;
static SDL_Texture *s_fb_tex = NULL;
static int s_fb_w = 0, s_fb_h = 0;
static unsigned char *s_fb_rgba = NULL;
static float *s_fb_depth = NULL;

#ifdef _WIN32
static CRITICAL_SECTION s_lock;
static int s_lock_init = 0;
static HANDLE s_thread = NULL;
#endif

static unsigned short rd_u16(const unsigned char *p)
{
	return (unsigned short)p[0] | ((unsigned short)p[1] << 8);
}

static short rd_i16(const unsigned char *p)
{
	return (short)rd_u16(p);
}

static unsigned int rd_u32(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

static float rd_f32(const unsigned char *p)
{
	float f = 0.0f;
	memcpy(&f, p, 4);
	return f;
}

static int ci_strstr(const char *hay, const char *needle)
{
	size_t nlen;
	if (!hay || !needle) return 0;
	nlen = strlen(needle);
	if (nlen == 0) return 1;
	while (*hay)
	{
		size_t i;
		int eq = 1;
		for (i = 0; i < nlen; i++)
		{
			if (!hay[i] || tolower((unsigned char)hay[i]) != tolower((unsigned char)needle[i]))
			{
				eq = 0;
				break;
			}
		}
		if (eq) return 1;
		hay++;
	}
	return 0;
}

static int ci_streq(const char *a, const char *b)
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

static void unpack_normal_11_11_10(unsigned int c, float *ox, float *oy, float *oz)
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

static unsigned char classify_shader_mat(const char *name, int is_elite, int *out_skip)
{
	if (out_skip) *out_skip = 0;
	if (!name || !name[0]) return M3D_MAT_PRIMARY;
	if (!is_elite && ci_strstr(name, "shield"))
	{
		if (out_skip) *out_skip = 1;
		return M3D_MAT_PRIMARY;
	}
	if (ci_strstr(name, "visor") || ci_strstr(name, "inset") || ci_strstr(name, "light"))
		return M3D_MAT_VISOR;
	if (ci_strstr(name, "teeth"))
		return M3D_MAT_TEETH;
	if (ci_strstr(name, "heada") || ci_strstr(name, "legsa") ||
		ci_strstr(name, "secondary") || ci_strstr(name, "undersuit"))
		return M3D_MAT_SECONDARY;
	return M3D_MAT_PRIMARY;
}

/* =========================================================================
 * Self-contained Halo CE Bitmap Decoder (DXT1/3/5 + uncompressed + Morton)
 * ========================================================================= */

static void m3d_rgb565(unsigned short v, int *r, int *g, int *b)
{
	*r = ((v >> 11) & 31) * 255 / 31;
	*g = ((v >> 5) & 63) * 255 / 63;
	*b = (v & 31) * 255 / 31;
}

static unsigned int m3d_morton_index(unsigned int x, unsigned int y, unsigned int w, unsigned int h)
{
	unsigned int bit, idx = 0, mx = 1, my = 1;
	unsigned int mask_x = w - 1u, mask_y = h - 1u;
	bit = 1u;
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

static unsigned char *m3d_decode_bitmap(
	const unsigned char *src, unsigned int src_size,
	unsigned int w, unsigned int h, int format, int swizzled)
{
	unsigned char *out;
	unsigned int x, y, bx, by, bw, bh;
	if (!src || w == 0 || h == 0 || w > 1024u || h > 1024u)
		return NULL;
	out = (unsigned char *)calloc((size_t)w * (size_t)h * 4u, 1);
	if (!out)
		return NULL;

	if (format == 10 || format == 11) /* X8R8G8B8 / A8R8G8B8 */
	{
		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				unsigned int off = (swizzled ? m3d_morton_index(x, y, w, h) : (y * w + x)) * 4u;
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
				unsigned int off = (swizzled ? m3d_morton_index(x, y, w, h) : (y * w + x)) * 2u;
				unsigned char *d = &out[(y * w + x) * 4u];
				if (off + 2u <= src_size)
				{
					unsigned short v = rd_u16(src + off);
					if (format == 6)
					{
						int r, g, b;
						m3d_rgb565(v, &r, &g, &b);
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

				if (boff + bstride > src_size)
					continue;
				if (format == 16) /* DXT5 */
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
					c0 = rd_u16(src + boff + 8);
					c1 = rd_u16(src + boff + 10);
					cidx = rd_u32(src + boff + 12);
					m3d_rgb565(c0, &cr[0], &cg[0], &cb[0]);
					m3d_rgb565(c1, &cr[1], &cg[1], &cb[1]);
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
				else if (format == 15) /* DXT3 */
				{
					c0 = rd_u16(src + boff + 8);
					c1 = rd_u16(src + boff + 10);
					cidx = rd_u32(src + boff + 12);
					m3d_rgb565(c0, &cr[0], &cg[0], &cb[0]);
					m3d_rgb565(c1, &cr[1], &cg[1], &cb[1]);
					cr[2] = (2 * cr[0] + cr[1] + 1) / 3; cg[2] = (2 * cg[0] + cg[1] + 1) / 3; cb[2] = (2 * cb[0] + cb[1] + 1) / 3;
					cr[3] = (cr[0] + 2 * cr[1] + 1) / 3; cg[3] = (cg[0] + 2 * cg[1] + 1) / 3; cb[3] = (cb[0] + 2 * cb[1] + 1) / 3;
					for (py = 0; py < 4; py++)
					{
						unsigned short arow = rd_u16(src + boff + (unsigned int)py * 2u);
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
				else /* DXT1 */
				{
					c0 = rd_u16(src + boff + 0);
					c1 = rd_u16(src + boff + 2);
					cidx = rd_u32(src + boff + 4);
					m3d_rgb565(c0, &cr[0], &cg[0], &cb[0]);
					m3d_rgb565(c1, &cr[1], &cg[1], &cb[1]);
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

static void free_bitmap_img(struct m3d_bitmap_img *bi)
{
	if (!bi) return;
	if (bi->rgba) free(bi->rgba);
	bi->rgba = NULL;
	bi->w = 0;
	bi->h = 0;
}

static void free_mesh(struct m3d_mesh *m)
{
	int i;
	if (!m) return;
	if (m->verts) free(m->verts);
	if (m->tris) free(m->tris);
	for (i = 0; i < M3D_MAX_SHADERS; i++)
	{
		free_bitmap_img(&m->shaders[i].base);
		free_bitmap_img(&m->shaders[i].multi);
	}
	memset(m, 0, sizeof(*m));
}

static void free_tex_cache(struct m3d_tex_cache *tc)
{
	int i;
	if (!tc) return;
	for (i = 0; i < M3D_MAX_SHADERS; i++)
	{
		if (tc->rgba[i])
		{
			free(tc->rgba[i]);
			tc->rgba[i] = NULL;
		}
		tc->bw[i] = 0;
		tc->bh[i] = 0;
	}
	tc->valid = 0;
}

static void finalize_mesh_bounds(struct m3d_mesh *m)
{
	int i;
	float min_x = 1e9f, max_x = -1e9f;
	float min_y = 1e9f, max_y = -1e9f;
	float min_z = 1e9f, max_z = -1e9f;
	float dx, dy, dz;
	if (!m || m->vert_count <= 0) return;
	for (i = 0; i < m->vert_count; i++)
	{
		if (m->verts[i].x < min_x) min_x = m->verts[i].x;
		if (m->verts[i].x > max_x) max_x = m->verts[i].x;
		if (m->verts[i].y < min_y) min_y = m->verts[i].y;
		if (m->verts[i].y > max_y) max_y = m->verts[i].y;
		if (m->verts[i].z < min_z) min_z = m->verts[i].z;
		if (m->verts[i].z > max_z) max_z = m->verts[i].z;
	}
	m->cx = (min_x + max_x) * 0.5f;
	m->cy = (min_y + max_y) * 0.5f;
	m->cz = (min_z + max_z) * 0.5f;
	m->min_z = min_z;
	m->max_z = max_z;
	dx = max_x - min_x;
	dy = max_y - min_y;
	dz = max_z - min_z;
	m->radius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
	if (m->radius < 0.1f) m->radius = 0.45f;
}

static int append_mesh_part(
	struct m3d_mesh *dst,
	const struct m3d_vert *pverts, int vcnt,
	const unsigned short *indices, int icnt, int ttype,
	unsigned char mat, unsigned char shader_idx,
	int *vert_cap, int *tri_cap)
{
	int base_v, i;
	if (vcnt <= 0 || icnt < 3 || !pverts || !indices) return 1;
	if (dst->vert_count + vcnt > M3D_MAX_VERTS) return 0;

	if (dst->vert_count + vcnt > *vert_cap)
	{
		int ncap = (*vert_cap < 2048) ? 2048 : *vert_cap * 2;
		struct m3d_vert *nv;
		while (ncap < dst->vert_count + vcnt) ncap *= 2;
		nv = (struct m3d_vert *)realloc(dst->verts, (size_t)ncap * sizeof(*nv));
		if (!nv) return 0;
		dst->verts = nv;
		*vert_cap = ncap;
	}
	base_v = dst->vert_count;
	memcpy(dst->verts + base_v, pverts, (size_t)vcnt * sizeof(*pverts));
	dst->vert_count += vcnt;

	if (ttype == 1)
	{
		for (i = 0; i + 2 < icnt; i++)
		{
			unsigned short a = indices[i];
			unsigned short b = indices[i + 1];
			unsigned short c = indices[i + 2];
			if (i & 1) { unsigned short tmp = b; b = c; c = tmp; }
			if ((int)a >= vcnt || (int)b >= vcnt || (int)c >= vcnt) continue;
			if (a == b || b == c || a == c) continue;
			if (dst->tri_count >= M3D_MAX_TRIS) break;
			if (dst->tri_count + 1 > *tri_cap)
			{
				int ncap = (*tri_cap < 4096) ? 4096 : *tri_cap * 2;
				struct m3d_tri *nt = (struct m3d_tri *)realloc(dst->tris, (size_t)ncap * sizeof(*nt));
				if (!nt) return 0;
				dst->tris = nt;
				*tri_cap = ncap;
			}
			dst->tris[dst->tri_count].v0 = (unsigned short)(base_v + (int)a);
			dst->tris[dst->tri_count].v1 = (unsigned short)(base_v + (int)b);
			dst->tris[dst->tri_count].v2 = (unsigned short)(base_v + (int)c);
			dst->tris[dst->tri_count].mat = mat;
			dst->tris[dst->tri_count].shader_idx = shader_idx;
			dst->tri_count++;
		}
	}
	else if (ttype == 0)
	{
		for (i = 0; i + 2 < icnt; i += 3)
		{
			unsigned short a = indices[i];
			unsigned short b = indices[i + 1];
			unsigned short c = indices[i + 2];
			if ((int)a >= vcnt || (int)b >= vcnt || (int)c >= vcnt) continue;
			if (a == b || b == c || a == c) continue;
			if (dst->tri_count >= M3D_MAX_TRIS) break;
			if (dst->tri_count + 1 > *tri_cap)
			{
				int ncap = (*tri_cap < 4096) ? 4096 : *tri_cap * 2;
				struct m3d_tri *nt = (struct m3d_tri *)realloc(dst->tris, (size_t)ncap * sizeof(*nt));
				if (!nt) return 0;
				dst->tris = nt;
				*tri_cap = ncap;
			}
			dst->tris[dst->tri_count].v0 = (unsigned short)(base_v + (int)a);
			dst->tris[dst->tri_count].v1 = (unsigned short)(base_v + (int)b);
			dst->tris[dst->tri_count].v2 = (unsigned short)(base_v + (int)c);
			dst->tris[dst->tri_count].mat = mat;
			dst->tris[dst->tri_count].shader_idx = shader_idx;
			dst->tri_count++;
		}
	}
	return 1;
}

/* =========================================================================
 * Multi-span Zlib Extractor (reads tag data + bitmaps in minimal passes)
 * ========================================================================= */

struct m3d_span
{
	unsigned long long start;
	unsigned long long size;
	unsigned char *buf;
};

static int xbox_extract_spans(FILE *fp, struct m3d_span *spans, int count)
{
	z_stream zs;
	unsigned char *inbuf = NULL, *outbuf = NULL;
	unsigned long long out_pos = 0, max_end = 0;
	int i, ret;

	if (!fp || !spans || count <= 0) return 0;
	for (i = 0; i < count; i++)
	{
		unsigned long long end;
		spans[i].buf = NULL;
		if (spans[i].size == 0) continue;
		end = spans[i].start + spans[i].size;
		if (end > max_end) max_end = end;
		spans[i].buf = (unsigned char *)malloc((size_t)spans[i].size);
		if (!spans[i].buf)
		{
			int j;
			for (j = 0; j < i; j++) { free(spans[j].buf); spans[j].buf = NULL; }
			return 0;
		}
	}
	if (max_end == 0) return 0;

	inbuf = (unsigned char *)malloc(65536u);
	outbuf = (unsigned char *)malloc(65536u);
	if (!inbuf || !outbuf)
	{
		free(inbuf); free(outbuf);
		for (i = 0; i < count; i++) { free(spans[i].buf); spans[i].buf = NULL; }
		return 0;
	}
	if (fseek(fp, 2048L, SEEK_SET) != 0)
	{
		free(inbuf); free(outbuf);
		for (i = 0; i < count; i++) { free(spans[i].buf); spans[i].buf = NULL; }
		return 0;
	}
	memset(&zs, 0, sizeof(zs));
	if (inflateInit(&zs) != Z_OK)
	{
		free(inbuf); free(outbuf);
		for (i = 0; i < count; i++) { free(spans[i].buf); spans[i].buf = NULL; }
		return 0;
	}

	ret = Z_OK;
	while (ret != Z_STREAM_END && out_pos < max_end && !s_stopping)
	{
		unsigned int produced;
		if (zs.avail_in == 0)
		{
			size_t nr = fread(inbuf, 1, 65536u, fp);
			if (nr == 0) break;
			zs.next_in = inbuf;
			zs.avail_in = (uInt)nr;
		}
		zs.next_out = outbuf;
		zs.avail_out = 65536u;
		ret = inflate(&zs, Z_NO_FLUSH);
		if (ret != Z_OK && ret != Z_STREAM_END)
			break;
		produced = 65536u - (unsigned int)zs.avail_out;
		if (produced > 0)
		{
			unsigned long long seg_end = out_pos + (unsigned long long)produced;
			for (i = 0; i < count; i++)
			{
				unsigned long long s0 = spans[i].start;
				unsigned long long s1 = s0 + spans[i].size;
				if (!spans[i].buf || spans[i].size == 0) continue;
				if (seg_end > s0 && out_pos < s1)
				{
					unsigned long long c0 = out_pos > s0 ? out_pos : s0;
					unsigned long long c1 = seg_end < s1 ? seg_end : s1;
					memcpy(spans[i].buf + (size_t)(c0 - s0), outbuf + (size_t)(c0 - out_pos), (size_t)(c1 - c0));
				}
			}
			out_pos = seg_end;
		}
	}
	inflateEnd(&zs);
	free(inbuf);
	free(outbuf);
	if (s_stopping || out_pos < max_end)
	{
		for (i = 0; i < count; i++) { free(spans[i].buf); spans[i].buf = NULL; }
		return 0;
	}
	return 1;
}

static unsigned int find_tag_data_off(
	const unsigned char *td, unsigned int tag_sz, unsigned int tag_base,
	unsigned int want_tid, char out_cls[5])
{
	unsigned int idx_va, tag_cnt, off0, i;
	if (out_cls) out_cls[0] = '\0';
	if (want_tid == 0 || want_tid == 0xFFFFFFFFu || tag_sz < 40u) return 0;
	idx_va = rd_u32(td + 0);
	tag_cnt = rd_u32(td + 12);
	if (idx_va < tag_base) return 0;
	off0 = idx_va - tag_base;
	if (tag_cnt == 0 || tag_cnt > 65535u || off0 + tag_cnt * 32u > tag_sz) return 0;
	for (i = 0; i < tag_cnt; i++)
	{
		unsigned int o = off0 + i * 32u;
		const unsigned char *e = td + o;
		unsigned int tid = rd_u32(e + 12);
		if (tid == want_tid)
		{
			unsigned int dp = rd_u32(e + 20);
			if (dp < tag_base || dp - tag_base >= tag_sz) return 0;
			if (out_cls)
			{
				out_cls[0] = (char)e[3];
				out_cls[1] = (char)e[2];
				out_cls[2] = (char)e[1];
				out_cls[3] = (char)e[0];
				out_cls[4] = '\0';
			}
			return dp - tag_base;
		}
	}
	return 0;
}

struct m3d_bitm_ref
{
	unsigned int tid;
	unsigned int w, h, fmt, flags;
	unsigned int po, ps;
	int span_idx;
};

static int lookup_bitm_ref(
	const unsigned char *td, unsigned int tag_sz, unsigned int tag_base,
	unsigned int bitm_tid, struct m3d_bitm_ref *refs, int *ref_cnt, int max_refs)
{
	int i;
	char cls[5] = "";
	unsigned int bdo, bc, bp, bo;
	unsigned int w, h, fmt, flags, po, ps;

	if (bitm_tid == 0 || bitm_tid == 0xFFFFFFFFu) return -1;
	for (i = 0; i < *ref_cnt; i++)
	{
		if (refs[i].tid == bitm_tid)
			return i;
	}
	if (*ref_cnt >= max_refs) return -1;
	bdo = find_tag_data_off(td, tag_sz, tag_base, bitm_tid, cls);
	if (bdo == 0 || strcmp(cls, "bitm") != 0 || bdo + 0x68u > tag_sz) return -1;
	bc = rd_u32(td + bdo + 0x60u);
	bp = rd_u32(td + bdo + 0x64u);
	if (bc == 0 || bp < tag_base) return -1;
	bo = bp - tag_base;
	if (bo + 48u > tag_sz) return -1;
	w = rd_u16(td + bo + 4);
	h = rd_u16(td + bo + 6);
	fmt = rd_u16(td + bo + 12);
	flags = rd_u16(td + bo + 14);
	po = rd_u32(td + bo + 24);
	ps = rd_u32(td + bo + 28);
	if (w == 0 || h == 0 || w > 1024u || h > 1024u || ps == 0 || ps > M3D_MAX_BITMAP_PX) return -1;

	i = (*ref_cnt)++;
	refs[i].tid = bitm_tid;
	refs[i].w = w;
	refs[i].h = h;
	refs[i].fmt = fmt;
	refs[i].flags = flags;
	refs[i].po = po;
	refs[i].ps = ps;
	refs[i].span_idx = -1;
	return i;
}

static void extract_shader_bitmaps(
	FILE *fp, const char *map_path, int is_xbox, unsigned long long file_len,
	const unsigned char *td, unsigned int tag_sz, unsigned int tag_base,
	const unsigned int sh_tids[M3D_MAX_SHADERS], int sh_cnt,
	struct m3d_mesh *out)
{
	struct m3d_bitm_ref refs[M3D_MAX_SHADERS * 2];
	int ref_cnt = 0;
	int base_ref[M3D_MAX_SHADERS], multi_ref[M3D_MAX_SHADERS];
	struct m3d_bitmap_img decoded[M3D_MAX_SHADERS * 2];
	int i;

	memset(decoded, 0, sizeof(decoded));
	for (i = 0; i < M3D_MAX_SHADERS; i++) { base_ref[i] = -1; multi_ref[i] = -1; }
	if (sh_cnt > M3D_MAX_SHADERS) sh_cnt = M3D_MAX_SHADERS;

	for (i = 0; i < sh_cnt; i++)
	{
		char scls[5] = "";
		unsigned int sdo;
		sdo = find_tag_data_off(td, tag_sz, tag_base, sh_tids[i], scls);
		if (sdo == 0) continue;
		if (strcmp(scls, "soso") == 0 && sdo + 0xD0u <= tag_sz)
		{
			unsigned int btid = rd_u32(td + sdo + 0xB0u);
			unsigned int mtid = rd_u32(td + sdo + 0xC8u);
			base_ref[i] = lookup_bitm_ref(td, tag_sz, tag_base, btid, refs, &ref_cnt, M3D_MAX_SHADERS * 2);
			multi_ref[i] = lookup_bitm_ref(td, tag_sz, tag_base, mtid, refs, &ref_cnt, M3D_MAX_SHADERS * 2);
		}
		else if (strcmp(scls, "sotr") == 0 && sdo + 0x98u <= tag_sz)
		{
			unsigned int btid = rd_u32(td + sdo + 0x94u);
			base_ref[i] = lookup_bitm_ref(td, tag_sz, tag_base, btid, refs, &ref_cnt, M3D_MAX_SHADERS * 2);
		}
	}
	if (ref_cnt == 0) return;

	if (is_xbox)
	{
		struct m3d_span spans[M3D_MAX_SHADERS * 2];
		int scnt = 0;
		for (i = 0; i < ref_cnt; i++)
		{
			if (refs[i].po >= 2048u && !(refs[i].flags & 0x100u))
			{
				refs[i].span_idx = scnt;
				spans[scnt].start = (unsigned long long)(refs[i].po - 2048u);
				spans[scnt].size = (unsigned long long)refs[i].ps;
				spans[scnt].buf = NULL;
				scnt++;
			}
		}
		if (scnt > 0 && xbox_extract_spans(fp, spans, scnt))
		{
			for (i = 0; i < ref_cnt; i++)
			{
				int si = refs[i].span_idx;
				if (si >= 0 && spans[si].buf)
				{
					unsigned char *rgba = m3d_decode_bitmap(
						spans[si].buf, refs[i].ps, refs[i].w, refs[i].h,
						(int)refs[i].fmt, (refs[i].flags & 8u) != 0);
					if (rgba)
					{
						decoded[i].rgba = rgba;
						decoded[i].w = (int)refs[i].w;
						decoded[i].h = (int)refs[i].h;
					}
				}
			}
			for (i = 0; i < scnt; i++)
				free(spans[i].buf);
		}
	}
	else
	{
		FILE *bmp_fp = NULL;
		for (i = 0; i < ref_cnt; i++)
		{
			FILE *src_fp = fp;
			unsigned long long slen = file_len;
			if (refs[i].flags & 0x100u)
			{
				if (!bmp_fp && map_path && map_path[0])
				{
					char bp[700], *sl;
					snprintf(bp, sizeof(bp), "%s", map_path);
					sl = strrchr(bp, '\\');
					if (!sl) sl = strrchr(bp, '/');
					if (sl) { strcpy(sl + 1, "bitmaps.map"); bmp_fp = fopen(bp, "rb"); }
				}
				src_fp = bmp_fp;
				slen = 0;
				if (src_fp)
				{
					fseek(src_fp, 0, SEEK_END);
					slen = (unsigned long long)ftell(src_fp);
				}
			}
			if (src_fp && (unsigned long long)refs[i].po + (unsigned long long)refs[i].ps <= slen)
			{
				unsigned char *raw = (unsigned char *)malloc((size_t)refs[i].ps);
				if (raw)
				{
					if (fseek(src_fp, (long)refs[i].po, SEEK_SET) == 0 && fread(raw, 1, (size_t)refs[i].ps, src_fp) == (size_t)refs[i].ps)
					{
						unsigned char *rgba = m3d_decode_bitmap(
							raw, refs[i].ps, refs[i].w, refs[i].h, (int)refs[i].fmt, 0);
						if (rgba)
						{
							decoded[i].rgba = rgba;
							decoded[i].w = (int)refs[i].w;
							decoded[i].h = (int)refs[i].h;
						}
					}
					free(raw);
				}
			}
		}
		if (bmp_fp) fclose(bmp_fp);
	}

	/* Clone decoded RGBA into per-shader slots (freed independently in free_mesh) */
	for (i = 0; i < sh_cnt; i++)
	{
		if (base_ref[i] >= 0 && decoded[base_ref[i]].rgba)
		{
			const struct m3d_bitmap_img *src = &decoded[base_ref[i]];
			size_t nb = (size_t)src->w * (size_t)src->h * 4u;
			unsigned char *cp = (unsigned char *)malloc(nb);
			if (cp) { memcpy(cp, src->rgba, nb); out->shaders[i].base.rgba = cp; out->shaders[i].base.w = src->w; out->shaders[i].base.h = src->h; }
		}
		if (multi_ref[i] >= 0 && decoded[multi_ref[i]].rgba)
		{
			const struct m3d_bitmap_img *src = &decoded[multi_ref[i]];
			size_t nb = (size_t)src->w * (size_t)src->h * 4u;
			unsigned char *cp = (unsigned char *)malloc(nb);
			if (cp) { memcpy(cp, src->rgba, nb); out->shaders[i].multi.rgba = cp; out->shaders[i].multi.w = src->w; out->shaders[i].multi.h = src->h; }
		}
	}
	for (i = 0; i < ref_cnt; i++)
		free_bitmap_img(&decoded[i]);
}

/* =========================================================================
 * Xbox (ver 5) & PC/CE (ver 7/609) Model Parsers with UVs + Shaders
 * ========================================================================= */

static int parse_xbox_mode(
	FILE *fp, const char *map_path,
	const unsigned char *td, unsigned int tag_sz,
	const char *target_tag, int perm_pref, int is_elite, struct m3d_mesh *out)
{
	unsigned int idx_va, tag_cnt, off0, mode_off = 0, i;
	unsigned int rc, rp, gc, gp, sc, sp;
	unsigned char shdr_skip[M3D_MAX_SHADERS];
	unsigned int shdr_tids[M3D_MAX_SHADERS];
	int shdr_cnt = 0;
	int geom_seen[64];
	int vert_cap = 0, tri_cap = 0;
	float u_sc = 1.0f, v_sc = 1.0f;

	memset(shdr_skip, 0, sizeof(shdr_skip));
	memset(shdr_tids, 0, sizeof(shdr_tids));
	memset(geom_seen, 0, sizeof(geom_seen));
	memset(out, 0, sizeof(*out));
	out->is_xbox_multi = 1;

	if (tag_sz < 40u) return 0;
	idx_va = rd_u32(td + 0);
	tag_cnt = rd_u32(td + 12);
	if (idx_va < M3D_XBOX_TAG_BASE) return 0;
	off0 = idx_va - M3D_XBOX_TAG_BASE;
	if (tag_cnt == 0 || tag_cnt > 65535u || off0 + tag_cnt * 32u > tag_sz) return 0;

	for (i = 0; i < tag_cnt; i++)
	{
		unsigned int o = off0 + i * 32u;
		const unsigned char *e = td + o;
		unsigned int np, dp;
		if (e[3] != 'm' || e[2] != 'o' || e[1] != 'd' || e[0] != 'e')
			continue;
		np = rd_u32(e + 16);
		dp = rd_u32(e + 20);
		if (np < M3D_XBOX_TAG_BASE || dp < M3D_XBOX_TAG_BASE) continue;
		if (np - M3D_XBOX_TAG_BASE >= tag_sz || dp - M3D_XBOX_TAG_BASE + 0xE8u > tag_sz) continue;
		{
			const char *nm = (const char *)(td + (np - M3D_XBOX_TAG_BASE));
			size_t maxn = (size_t)(tag_sz - (np - M3D_XBOX_TAG_BASE));
			if (memchr(nm, '\0', maxn < 256 ? maxn : 256) && ci_streq(nm, target_tag))
			{
				mode_off = dp - M3D_XBOX_TAG_BASE;
				break;
			}
		}
	}
	if (mode_off == 0) return 0;

	u_sc = rd_f32(td + mode_off + 0x30u);
	v_sc = rd_f32(td + mode_off + 0x34u);
	if (!(u_sc > 0.01f && u_sc < 100.0f)) u_sc = 1.0f;
	if (!(v_sc > 0.01f && v_sc < 100.0f)) v_sc = 1.0f;

	sc = rd_u32(td + mode_off + 0xDCu);
	sp = rd_u32(td + mode_off + 0xE0u);
	if (sc > M3D_MAX_SHADERS) sc = M3D_MAX_SHADERS;
	if (sc > 0 && sp >= M3D_XBOX_TAG_BASE && (sp - M3D_XBOX_TAG_BASE) + sc * 32u <= tag_sz)
	{
		shdr_cnt = (int)sc;
		out->shader_count = shdr_cnt;
		for (i = 0; i < sc; i++)
		{
			unsigned int so = (sp - M3D_XBOX_TAG_BASE) + i * 32u;
			unsigned int snp = rd_u32(td + so + 4);
			int skip = 0;
			const char *snm = "";
			shdr_tids[i] = rd_u32(td + so + 12);
			if (snp >= M3D_XBOX_TAG_BASE && snp - M3D_XBOX_TAG_BASE < tag_sz)
			{
				const char *cand = (const char *)(td + (snp - M3D_XBOX_TAG_BASE));
				size_t rem = (size_t)(tag_sz - (snp - M3D_XBOX_TAG_BASE));
				if (memchr(cand, '\0', rem < 256 ? rem : 256))
					snm = cand;
			}
			out->shaders[i].mat = classify_shader_mat(snm, is_elite, &skip);
			shdr_skip[i] = (unsigned char)(skip ? 1 : 0);
		}
	}

	rc = rd_u32(td + mode_off + 0xC4u);
	rp = rd_u32(td + mode_off + 0xC8u);
	gc = rd_u32(td + mode_off + 0xD0u);
	gp = rd_u32(td + mode_off + 0xD4u);
	if (rc == 0 || gc == 0 || rc > 32u || gc > 64u) return 0;
	if (rp < M3D_XBOX_TAG_BASE || gp < M3D_XBOX_TAG_BASE) return 0;
	if ((rp - M3D_XBOX_TAG_BASE) + rc * 76u > tag_sz) return 0;
	if ((gp - M3D_XBOX_TAG_BASE) + gc * 48u > tag_sz) return 0;

	for (i = 0; i < rc; i++)
	{
		unsigned int ro = (rp - M3D_XBOX_TAG_BASE) + i * 76u;
		unsigned int pc = rd_u32(td + ro + 64u);
		unsigned int pp = rd_u32(td + ro + 68u);
		unsigned int pick = (unsigned int)perm_pref;
		unsigned int po;
		short gidx;
		if (pc == 0 || pp < M3D_XBOX_TAG_BASE) continue;
		if (pick >= pc) pick = 0;
		po = (pp - M3D_XBOX_TAG_BASE) + pick * 88u;
		if (po + 88u > tag_sz) continue;
		gidx = rd_i16(td + po + 72u);
		if (gidx < 0 || (unsigned int)gidx >= gc) gidx = rd_i16(td + po + 64u);
		if (gidx >= 0 && (unsigned int)gidx < gc && !geom_seen[gidx])
		{
			unsigned int go = (gp - M3D_XBOX_TAG_BASE) + (unsigned int)gidx * 48u;
			unsigned int part_c = rd_u32(td + go + 0x24u);
			unsigned int part_p = rd_u32(td + go + 0x28u);
			unsigned int pi;
			geom_seen[gidx] = 1;
			if (part_c == 0 || part_p < M3D_XBOX_TAG_BASE || (part_p - M3D_XBOX_TAG_BASE) + part_c * 0x68u > tag_sz)
				continue;
			for (pi = 0; pi < part_c; pi++)
			{
				unsigned int pto = (part_p - M3D_XBOX_TAG_BASE) + pi * 0x68u;
				short sh_idx = rd_i16(td + pto + 4u);
				unsigned short ttype = rd_u16(td + pto + 0x44u);
				unsigned int tcnt = rd_u32(td + pto + 0x48u);
				unsigned int taddr = rd_u32(td + pto + 0x4Cu);
				unsigned short vtype = rd_u16(td + pto + 0x54u);
				unsigned int vcnt = rd_u32(td + pto + 0x58u);
				unsigned int vhw = rd_u32(td + pto + 0x64u);
				unsigned int vstride = (vtype == 5) ? 32u : ((vtype == 4) ? 68u : 0u);
				unsigned int vdata_va, voff, toff, icnt, k;
				unsigned char mat = M3D_MAT_PRIMARY, safe_sh = 0;
				struct m3d_vert *pverts;
				unsigned short *pidxs;

				if (sh_idx >= 0 && sh_idx < shdr_cnt)
				{
					if (shdr_skip[sh_idx]) continue;
					mat = out->shaders[sh_idx].mat;
					safe_sh = (unsigned char)sh_idx;
				}
				if (vstride == 0 || vcnt == 0 || vcnt > 32768u || tcnt == 0 || tcnt > 65535u) continue;
				if (taddr < M3D_XBOX_TAG_BASE || vhw < M3D_XBOX_TAG_BASE) continue;
				if ((vhw - M3D_XBOX_TAG_BASE) + 12u > tag_sz) continue;
				vdata_va = rd_u32(td + (vhw - M3D_XBOX_TAG_BASE) + 4u);
				if (vdata_va < M3D_XBOX_TAG_BASE) continue;
				voff = vdata_va - M3D_XBOX_TAG_BASE;
				toff = taddr - M3D_XBOX_TAG_BASE;
				icnt = (ttype == 1) ? (tcnt + 2u) : (tcnt * 3u);
				if (voff + vcnt * vstride > tag_sz) continue;
				if (toff + icnt * 2u > tag_sz) continue;

				pverts = (struct m3d_vert *)malloc((size_t)vcnt * sizeof(*pverts));
				pidxs = (unsigned short *)malloc((size_t)icnt * sizeof(*pidxs));
				if (!pverts || !pidxs)
				{
					free(pverts); free(pidxs);
					free_mesh(out);
					return 0;
				}
				for (k = 0; k < vcnt; k++)
				{
					const unsigned char *vp = td + voff + k * vstride;
					pverts[k].x = rd_f32(vp + 0);
					pverts[k].y = rd_f32(vp + 4);
					pverts[k].z = rd_f32(vp + 8);
					if (vtype == 5)
					{
						unpack_normal_11_11_10(rd_u32(vp + 12), &pverts[k].nx, &pverts[k].ny, &pverts[k].nz);
						pverts[k].u = ((float)rd_i16(vp + 24) / 32767.0f) * u_sc;
						pverts[k].v = ((float)rd_i16(vp + 26) / 32767.0f) * v_sc;
					}
					else
					{
						pverts[k].nx = rd_f32(vp + 12);
						pverts[k].ny = rd_f32(vp + 16);
						pverts[k].nz = rd_f32(vp + 20);
						pverts[k].u = rd_f32(vp + 48) * u_sc;
						pverts[k].v = rd_f32(vp + 52) * v_sc;
					}
				}
				for (k = 0; k < icnt; k++)
					pidxs[k] = rd_u16(td + toff + k * 2u);

				if (!append_mesh_part(out, pverts, (int)vcnt, pidxs, (int)icnt, (int)ttype, mat, safe_sh, &vert_cap, &tri_cap))
				{
					free(pverts); free(pidxs);
					free_mesh(out);
					return 0;
				}
				free(pverts);
				free(pidxs);
			}
		}
	}

	if (out->vert_count <= 0 || out->tri_count <= 0)
	{
		free_mesh(out);
		return 0;
	}
	finalize_mesh_bounds(out);
	extract_shader_bitmaps(fp, map_path, 1, 0, td, tag_sz, M3D_XBOX_TAG_BASE, shdr_tids, shdr_cnt, out);
	return 1;
}

static int parse_pc_mod2(
	FILE *fp, const char *map_path, unsigned long long file_len,
	unsigned int tag_off, unsigned int tag_sz,
	const char *target_tag, int perm_pref, int is_elite, struct m3d_mesh *out)
{
	unsigned char *td;
	unsigned int idx_va, model_data_off, idx_part_off, tag_cnt, off0, mod_off = 0, i;
	unsigned int rc, rp, gc, gp, sc, sp;
	unsigned char shdr_skip[M3D_MAX_SHADERS];
	unsigned int shdr_tids[M3D_MAX_SHADERS];
	int shdr_cnt = 0;
	int geom_seen[64];
	int vert_cap = 0, tri_cap = 0;
	float u_sc = 1.0f, v_sc = 1.0f;

	memset(shdr_skip, 0, sizeof(shdr_skip));
	memset(shdr_tids, 0, sizeof(shdr_tids));
	memset(geom_seen, 0, sizeof(geom_seen));
	memset(out, 0, sizeof(*out));
	out->is_xbox_multi = 0;

	if (tag_sz < 40u || tag_sz > M3D_MAX_TAG_BYTES) return 0;
	if ((unsigned long long)tag_off + (unsigned long long)tag_sz > file_len) return 0;
	td = (unsigned char *)malloc(tag_sz);
	if (!td) return 0;
	if (fseek(fp, (long)tag_off, SEEK_SET) != 0 || fread(td, 1, tag_sz, fp) != tag_sz)
	{
		free(td);
		return 0;
	}

	idx_va = rd_u32(td + 0);
	tag_cnt = rd_u32(td + 12);
	model_data_off = rd_u32(td + 20);
	idx_part_off = rd_u32(td + 28);
	if (idx_va < M3D_PC_TAG_BASE) { free(td); return 0; }
	off0 = idx_va - M3D_PC_TAG_BASE;
	if (tag_cnt == 0 || tag_cnt > 65535u || off0 + tag_cnt * 32u > tag_sz) { free(td); return 0; }

	for (i = 0; i < tag_cnt; i++)
	{
		unsigned int o = off0 + i * 32u;
		const unsigned char *e = td + o;
		unsigned int np, dp;
		if (e[3] != 'm' || e[2] != 'o' || e[1] != 'd' || e[0] != '2')
			continue;
		np = rd_u32(e + 16);
		dp = rd_u32(e + 20);
		if (np < M3D_PC_TAG_BASE || dp < M3D_PC_TAG_BASE) continue;
		if (np - M3D_PC_TAG_BASE >= tag_sz || dp - M3D_PC_TAG_BASE + 0xE8u > tag_sz) continue;
		{
			const char *nm = (const char *)(td + (np - M3D_PC_TAG_BASE));
			size_t maxn = (size_t)(tag_sz - (np - M3D_PC_TAG_BASE));
			if (memchr(nm, '\0', maxn < 256 ? maxn : 256) && ci_streq(nm, target_tag))
			{
				mod_off = dp - M3D_PC_TAG_BASE;
				break;
			}
		}
	}
	if (mod_off == 0) { free(td); return 0; }

	u_sc = rd_f32(td + mod_off + 0x30u);
	v_sc = rd_f32(td + mod_off + 0x34u);
	if (!(u_sc > 0.01f && u_sc < 100.0f)) u_sc = 1.0f;
	if (!(v_sc > 0.01f && v_sc < 100.0f)) v_sc = 1.0f;

	sc = rd_u32(td + mod_off + 0xDCu);
	sp = rd_u32(td + mod_off + 0xE0u);
	if (sc > M3D_MAX_SHADERS) sc = M3D_MAX_SHADERS;
	if (sc > 0 && sp >= M3D_PC_TAG_BASE && (sp - M3D_PC_TAG_BASE) + sc * 32u <= tag_sz)
	{
		shdr_cnt = (int)sc;
		out->shader_count = shdr_cnt;
		for (i = 0; i < sc; i++)
		{
			unsigned int so = (sp - M3D_PC_TAG_BASE) + i * 32u;
			unsigned int snp = rd_u32(td + so + 4);
			int skip = 0;
			const char *snm = "";
			shdr_tids[i] = rd_u32(td + so + 12);
			if (snp >= M3D_PC_TAG_BASE && snp - M3D_PC_TAG_BASE < tag_sz)
			{
				const char *cand = (const char *)(td + (snp - M3D_PC_TAG_BASE));
				size_t rem = (size_t)(tag_sz - (snp - M3D_PC_TAG_BASE));
				if (memchr(cand, '\0', rem < 256 ? rem : 256))
					snm = cand;
			}
			out->shaders[i].mat = classify_shader_mat(snm, is_elite, &skip);
			shdr_skip[i] = (unsigned char)(skip ? 1 : 0);
		}
	}

	rc = rd_u32(td + mod_off + 0xC4u);
	rp = rd_u32(td + mod_off + 0xC8u);
	gc = rd_u32(td + mod_off + 0xD0u);
	gp = rd_u32(td + mod_off + 0xD4u);
	if (rc == 0 || gc == 0 || rc > 32u || gc > 64u || rp < M3D_PC_TAG_BASE || gp < M3D_PC_TAG_BASE)
	{
		free(td);
		return 0;
	}
	if ((rp - M3D_PC_TAG_BASE) + rc * 76u > tag_sz || (gp - M3D_PC_TAG_BASE) + gc * 48u > tag_sz)
	{
		free(td);
		return 0;
	}

	for (i = 0; i < rc; i++)
	{
		unsigned int ro = (rp - M3D_PC_TAG_BASE) + i * 76u;
		unsigned int pc = rd_u32(td + ro + 64u);
		unsigned int pp = rd_u32(td + ro + 68u);
		unsigned int pick = (unsigned int)perm_pref;
		unsigned int po;
		short gidx;
		if (pc == 0 || pp < M3D_PC_TAG_BASE) continue;
		if (pick >= pc) pick = 0;
		po = (pp - M3D_PC_TAG_BASE) + pick * 88u;
		if (po + 88u > tag_sz) continue;
		gidx = rd_i16(td + po + 72u);
		if (gidx < 0 || (unsigned int)gidx >= gc) gidx = rd_i16(td + po + 64u);
		if (gidx >= 0 && (unsigned int)gidx < gc && !geom_seen[gidx])
		{
			unsigned int go = (gp - M3D_PC_TAG_BASE) + (unsigned int)gidx * 48u;
			unsigned int part_c = rd_u32(td + go + 0x24u);
			unsigned int part_p = rd_u32(td + go + 0x28u);
			unsigned int pi;
			geom_seen[gidx] = 1;
			if (part_c == 0 || part_p < M3D_PC_TAG_BASE || (part_p - M3D_PC_TAG_BASE) + part_c * 0x84u > tag_sz)
				continue;
			for (pi = 0; pi < part_c; pi++)
			{
				unsigned int pto = (part_p - M3D_PC_TAG_BASE) + pi * 0x84u;
				short sh_idx = rd_i16(td + pto + 4u);
				unsigned short ttype = rd_u16(td + pto + 0x44u);
				unsigned int tcnt = rd_u32(td + pto + 0x48u);
				unsigned int strip_off = rd_u32(td + pto + 0x4Cu);
				unsigned int vcnt = rd_u32(td + pto + 0x58u);
				unsigned int vert_off = rd_u32(td + pto + 0x64u);
				unsigned int icnt = (ttype == 1) ? (tcnt + 2u) : (tcnt * 3u);
				unsigned long long abs_v = (unsigned long long)model_data_off + (unsigned long long)vert_off;
				unsigned long long abs_i = (unsigned long long)model_data_off + (unsigned long long)idx_part_off + (unsigned long long)strip_off;
				unsigned char *vraw = NULL, *iraw = NULL;
				struct m3d_vert *pverts = NULL;
				unsigned short *pidxs = NULL;
				unsigned char mat = M3D_MAT_PRIMARY, safe_sh = 0;
				unsigned int k;

				if (sh_idx >= 0 && sh_idx < shdr_cnt)
				{
					if (shdr_skip[sh_idx]) continue;
					mat = out->shaders[sh_idx].mat;
					safe_sh = (unsigned char)sh_idx;
				}
				if (vcnt == 0 || vcnt > 32768u || tcnt == 0 || tcnt > 65535u) continue;
				if (abs_v + (unsigned long long)vcnt * 68u > file_len) continue;
				if (abs_i + (unsigned long long)icnt * 2u > file_len) continue;

				vraw = (unsigned char *)malloc((size_t)vcnt * 68u);
				iraw = (unsigned char *)malloc((size_t)icnt * 2u);
				pverts = (struct m3d_vert *)malloc((size_t)vcnt * sizeof(*pverts));
				pidxs = (unsigned short *)malloc((size_t)icnt * sizeof(*pidxs));
				if (!vraw || !iraw || !pverts || !pidxs)
				{
					free(vraw); free(iraw); free(pverts); free(pidxs);
					free_mesh(out);
					free(td);
					return 0;
				}
				if (fseek(fp, (long)abs_v, SEEK_SET) != 0 || fread(vraw, 1, (size_t)vcnt * 68u, fp) != (size_t)vcnt * 68u ||
					fseek(fp, (long)abs_i, SEEK_SET) != 0 || fread(iraw, 1, (size_t)icnt * 2u, fp) != (size_t)icnt * 2u)
				{
					free(vraw); free(iraw); free(pverts); free(pidxs);
					free_mesh(out);
					free(td);
					return 0;
				}
				for (k = 0; k < vcnt; k++)
				{
					const unsigned char *vp = vraw + k * 68u;
					pverts[k].x = rd_f32(vp + 0);
					pverts[k].y = rd_f32(vp + 4);
					pverts[k].z = rd_f32(vp + 8);
					pverts[k].nx = rd_f32(vp + 12);
					pverts[k].ny = rd_f32(vp + 16);
					pverts[k].nz = rd_f32(vp + 20);
					pverts[k].u = rd_f32(vp + 48) * u_sc;
					pverts[k].v = rd_f32(vp + 52) * v_sc;
				}
				for (k = 0; k < icnt; k++)
					pidxs[k] = rd_u16(iraw + k * 2u);
				free(vraw);
				free(iraw);

				if (!append_mesh_part(out, pverts, (int)vcnt, pidxs, (int)icnt, (int)ttype, mat, safe_sh, &vert_cap, &tri_cap))
				{
					free(pverts); free(pidxs);
					free_mesh(out);
					free(td);
					return 0;
				}
				free(pverts);
				free(pidxs);
			}
		}
	}

	if (out->vert_count <= 0 || out->tri_count <= 0)
	{
		free(td);
		free_mesh(out);
		return 0;
	}
	finalize_mesh_bounds(out);
	extract_shader_bitmaps(fp, map_path, 0, file_len, td, tag_sz, M3D_PC_TAG_BASE, shdr_tids, shdr_cnt, out);
	free(td);
	return 1;
}

static int load_model_from_map(const char *path, const char *target_tag, int perm_pref, int is_elite, struct m3d_mesh *out)
{
	FILE *fp;
	unsigned char hdr[2048];
	unsigned long long flen;
	unsigned int sig, ver, tag_off, tag_sz;
	int ok = 0;

	fp = fopen(path, "rb");
	if (!fp) return 0;
	if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
	flen = (unsigned long long)ftell(fp);
	if (flen < 2048u || fseek(fp, 0, SEEK_SET) != 0 || fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr))
	{
		fclose(fp);
		return 0;
	}
	sig = rd_u32(hdr + 0);
	ver = rd_u32(hdr + 4);
	tag_off = rd_u32(hdr + 16);
	tag_sz = rd_u32(hdr + 20);
	if (sig != 0x68656164u) /* 'head' LE */
	{
		fclose(fp);
		return 0;
	}
	if (ver == 5u && tag_off >= 2048u && tag_sz >= 40u && tag_sz <= M3D_MAX_TAG_BYTES)
	{
		struct m3d_span sp;
		sp.start = (unsigned long long)(tag_off - 2048u);
		sp.size = (unsigned long long)tag_sz;
		sp.buf = NULL;
		if (xbox_extract_spans(fp, &sp, 1) && sp.buf)
		{
			ok = parse_xbox_mode(fp, path, sp.buf, tag_sz, target_tag, perm_pref, is_elite, out);
			free(sp.buf);
		}
	}
	else if (ver == 7u || ver == 609u)
	{
		ok = parse_pc_mod2(fp, path, flen, tag_off, tag_sz, target_tag, perm_pref, is_elite, out);
	}
	fclose(fp);
	return ok;
}

static int ci_starts_with(const char *s, const char *pref)
{
	if (!s || !pref) return 0;
	while (*pref)
	{
		if (!*s || tolower((unsigned char)*s) != tolower((unsigned char)*pref))
			return 0;
		s++;
		pref++;
	}
	return 1;
}

static void m3d_norm_dir(const char *in, char *out, size_t cap)
{
	size_t n;
	if (!out || cap == 0) return;
	out[0] = '\0';
	if (!in || !in[0]) return;
	snprintf(out, cap, "%s", in);
	n = strlen(out);
	while (n > 0 && (out[n - 1] == '\\' || out[n - 1] == '/' || out[n - 1] == ' '))
		out[--n] = '\0';
}

static int m3d_is_ignored_map(const char *fname)
{
	if (!fname || !fname[0]) return 1;
	if (ci_streq(fname, "bitmaps.map") ||
		ci_streq(fname, "sounds.map") ||
		ci_streq(fname, "loc.map") ||
		ci_streq(fname, "ui.map"))
		return 1;
	if (ci_starts_with(fname, "cache"))
		return 1;
	return 0;
}

static int load_elite_pair_from_map(
	const char *path, int need_base, int need_arm,
	struct m3d_mesh *out_base, struct m3d_mesh *out_arm,
	int *got_base, int *got_arm)
{
	FILE *fp;
	unsigned char hdr[2048];
	unsigned long long flen;
	unsigned int sig, ver, tag_off, tag_sz;

	if (got_base) *got_base = 0;
	if (got_arm) *got_arm = 0;
	if (!need_base && !need_arm) return 0;

	fp = fopen(path, "rb");
	if (!fp) return 0;
	if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
	flen = (unsigned long long)ftell(fp);
	if (flen < 2048u || fseek(fp, 0, SEEK_SET) != 0 || fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr))
	{
		fclose(fp);
		return 0;
	}
	sig = rd_u32(hdr + 0);
	ver = rd_u32(hdr + 4);
	tag_off = rd_u32(hdr + 16);
	tag_sz = rd_u32(hdr + 20);
	if (sig != 0x68656164u) /* 'head' LE */
	{
		fclose(fp);
		return 0;
	}
	if (ver == 5u && tag_off >= 2048u && tag_sz >= 40u && tag_sz <= M3D_MAX_TAG_BYTES)
	{
		struct m3d_span sp;
		sp.start = (unsigned long long)(tag_off - 2048u);
		sp.size = (unsigned long long)tag_sz;
		sp.buf = NULL;
		if (xbox_extract_spans(fp, &sp, 1) && sp.buf)
		{
			if (need_base && parse_xbox_mode(fp, path, sp.buf, tag_sz, "characters\\elite\\elite", 0, 1, out_base))
			{
				if (got_base) *got_base = 1;
			}
			if (need_arm && !s_stopping && parse_xbox_mode(fp, path, sp.buf, tag_sz, "characters\\elite\\elite", 1, 1, out_arm))
			{
				if (got_arm) *got_arm = 1;
			}
			free(sp.buf);
		}
	}
	else if (ver == 7u || ver == 609u)
	{
		if (need_base && parse_pc_mod2(fp, path, flen, tag_off, tag_sz, "characters\\elite\\elite", 0, 1, out_base))
		{
			if (got_base) *got_base = 1;
		}
		if (need_arm && !s_stopping && parse_pc_mod2(fp, path, flen, tag_off, tag_sz, "characters\\elite\\elite", 1, 1, out_arm))
		{
			if (got_arm) *got_arm = 1;
		}
	}
	fclose(fp);
	return ((got_base && *got_base) || (got_arm && *got_arm)) ? 1 : 0;
}

static int try_load_in_dir(
	const char *dir, int slot,
	int need_base, int need_arm,
	struct m3d_mesh *m0, struct m3d_mesh *m1,
	int *got0, int *got1, int scan_all)
{
	static const char *const k_spartan_files[] = {
		"bloodgulch.map", "beavercreek.map", "chillout.map", "hangemhigh.map",
		"sidewinder.map", "damnation.map", "wizard.map", "a10.map"
	};
	static const char *const k_elite_files[] = {
		"a10.map", "a30.map", "a50.map", "b30.map", "b40.map",
		"c10.map", "c40.map", "d20.map", "d40.map"
	};
	const char *const *files = (slot == M3D_SLOT_SPARTAN) ? k_spartan_files : k_elite_files;
	int nfiles = (int)((slot == M3D_SLOT_SPARTAN)
		? (sizeof(k_spartan_files) / sizeof(k_spartan_files[0]))
		: (sizeof(k_elite_files) / sizeof(k_elite_files[0])));
	char full[768];
	int i;

	if (!dir || !dir[0] || s_stopping) return 0;

	if (!scan_all)
	{
		for (i = 0; i < nfiles && !s_stopping; i++)
		{
			snprintf(full, sizeof(full), "%s\\%s", dir, files[i]);
			if (slot == M3D_SLOT_SPARTAN)
			{
				if (load_model_from_map(full, "characters\\cyborg\\cyborg", 0, 0, m0))
				{
					if (got0) *got0 = 1;
					return 1;
				}
			}
			else
			{
				int gb = 0, ga = 0;
				if (load_elite_pair_from_map(full, need_base, need_arm, m0, m1, &gb, &ga))
				{
					if (gb && got0) *got0 = 1;
					if (ga && got1) *got1 = 1;
					return 1;
				}
			}
		}
		return 0;
	}

#ifdef _WIN32
	{
		WIN32_FIND_DATAA fd;
		HANDLE hf;
		char pat[768];
		snprintf(pat, sizeof(pat), "%s\\*.map", dir);
		hf = FindFirstFileA(pat, &fd);
		if (hf != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (s_stopping) break;
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
				if (m3d_is_ignored_map(fd.cFileName)) continue;
				snprintf(full, sizeof(full), "%s\\%s", dir, fd.cFileName);
				if (slot == M3D_SLOT_SPARTAN)
				{
					if (load_model_from_map(full, "characters\\cyborg\\cyborg", 0, 0, m0))
					{
						if (got0) *got0 = 1;
						FindClose(hf);
						return 1;
					}
				}
				else
				{
					int gb = 0, ga = 0;
					if (load_elite_pair_from_map(full, need_base, need_arm, m0, m1, &gb, &ga))
					{
						if (gb && got0) *got0 = 1;
						if (ga && got1) *got1 = 1;
						FindClose(hf);
						return 1;
					}
				}
			} while (FindNextFileA(hf, &fd));
			FindClose(hf);
		}
	}
#endif
	return 0;
}

static int try_load_slot_roots(
	const char roots[M3D_MAX_ROOTS][512], int root_cnt,
	int slot, int need_base, int need_arm,
	struct m3d_mesh *m0, struct m3d_mesh *m1,
	int *got0, int *got1)
{
	static const char *const k_subdirs[] = {
		"", "maps", "custom_maps", "mcc_maps", "GAME MAPS\\maps", "GAME MAPS\\custom_maps", "GAME MAPS\\mcc_maps"
	};
	int nsub = (int)(sizeof(k_subdirs) / sizeof(k_subdirs[0]));
	int pass, r, sd;
	char dir[768];

	if (got0) *got0 = 0;
	if (got1) *got1 = 0;
	for (pass = 0; pass < 2 && !s_stopping; pass++)
	{
		for (r = 0; r < root_cnt && !s_stopping; r++)
		{
			if (!roots[r][0]) continue;
			for (sd = 0; sd < nsub && !s_stopping; sd++)
			{
				if (k_subdirs[sd][0])
					snprintf(dir, sizeof(dir), "%s\\%s", roots[r], k_subdirs[sd]);
				else
					snprintf(dir, sizeof(dir), "%s", roots[r]);
				if (try_load_in_dir(dir, slot, need_base, need_arm, m0, m1, got0, got1, pass))
					return 1;
			}
		}
	}
	return 0;
}

#ifdef _WIN32
static void m3d_ensure_lock(void)
{
	if (!s_lock_init)
	{
		InitializeCriticalSection(&s_lock);
		s_lock_init = 1;
	}
}

static void m3d_norm_slashes(char *p)
{
	if (!p) return;
	for (; *p; p++)
	{
		if (*p == '\\')
			*p = '/';
	}
}

static void m3d_put_be32(unsigned char *p, unsigned long v)
{
	p[0] = (unsigned char)((v >> 24) & 0xFFu);
	p[1] = (unsigned char)((v >> 16) & 0xFFu);
	p[2] = (unsigned char)((v >> 8) & 0xFFu);
	p[3] = (unsigned char)(v & 0xFFu);
}

static int m3d_png_chunk(FILE *f, const char tag[4], const unsigned char *data, unsigned long len)
{
	unsigned char hdr[8];
	unsigned char crcb[4];
	uLong crc;
	m3d_put_be32(hdr, len);
	memcpy(hdr + 4, tag, 4);
	if (fwrite(hdr, 1, 8, f) != 8)
		return 0;
	crc = crc32(0L, Z_NULL, 0);
	crc = crc32(crc, (const Bytef *)tag, 4u);
	if (len > 0 && data)
	{
		if (fwrite(data, 1, (size_t)len, f) != (size_t)len)
			return 0;
		crc = crc32(crc, (const Bytef *)data, (uInt)len);
	}
	m3d_put_be32(crcb, (unsigned long)crc);
	return fwrite(crcb, 1, 4, f) == 4;
}

static int m3d_write_rgba_png(const char *path, const unsigned char *rgba, int w, int h)
{
	static const unsigned char k_sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	unsigned char ihdr[13];
	size_t stride, raw_len, zcap;
	unsigned char *raw, *zbuf;
	char tmp[640];
	z_stream zs;
	FILE *f;
	int y, zok = 0, ok = 0;

	if (!path || !rgba || w <= 0 || h <= 0)
		return 0;
	stride = (size_t)w * 4u;
	raw_len = (stride + 1u) * (size_t)h;
	raw = (unsigned char *)malloc(raw_len);
	if (!raw)
		return 0;
	for (y = 0; y < h; y++)
	{
		raw[(size_t)y * (stride + 1u)] = 0u;
		memcpy(raw + (size_t)y * (stride + 1u) + 1u, rgba + (size_t)y * stride, stride);
	}
	zcap = raw_len + (raw_len >> 12) + (raw_len >> 14) + 64u;
	zbuf = (unsigned char *)malloc(zcap);
	if (!zbuf)
	{
		free(raw);
		return 0;
	}
	memset(&zs, 0, sizeof(zs));
	if (deflateInit(&zs, 6) == Z_OK)
	{
		zs.next_in = raw;
		zs.avail_in = (uInt)raw_len;
		zs.next_out = zbuf;
		zs.avail_out = (uInt)zcap;
		if (deflate(&zs, Z_FINISH) == Z_STREAM_END)
		{
			zcap = (size_t)zs.total_out;
			zok = 1;
		}
		deflateEnd(&zs);
	}
	if (zok)
	{
		snprintf(tmp, sizeof(tmp), "%s.tmp", path);
		f = fopen(tmp, "wb");
		if (f)
		{
			m3d_put_be32(ihdr, (unsigned long)w);
			m3d_put_be32(ihdr + 4, (unsigned long)h);
			ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
			ok = (fwrite(k_sig, 1, 8, f) == 8) &&
				m3d_png_chunk(f, "IHDR", ihdr, 13u) &&
				m3d_png_chunk(f, "IDAT", zbuf, (unsigned long)zcap) &&
				m3d_png_chunk(f, "IEND", NULL, 0u);
			fclose(f);
			if (ok)
			{
#ifdef _WIN32
				if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
					{ remove(tmp); ok = 0; }
#else
				if (rename(tmp, path) != 0)
					{ remove(tmp); ok = 0; }
#endif
			}
			else
			{
				remove(tmp);
			}
		}
	}
	free(zbuf);
	free(raw);
	return ok;
}

static int m3d_cache_slot_path(int slot, char *out_path, size_t cap)
{
	char root[512];
	char dir[600];
	if (slot < 0 || slot >= M3D_SLOT_COUNT || !out_path || cap == 0)
		return 0;
	if (!fs_game_assets_get_root(root, sizeof(root)))
		return 0;
	snprintf(dir, sizeof(dir), "%s\\halo_ce\\models", root);
	fs_plat_ensure_dir_recursive(dir);
	snprintf(out_path, cap, "%s\\slot_%d.f3d", dir, slot);
	return 1;
}

static int m3d_write_zbuf(FILE *f, const struct m3d_bitmap_img *img)
{
	unsigned int hdr[3];
	size_t raw_len, zcap;
	unsigned char *zbuf;
	z_stream zs;
	int zok = 0;

	if (!img || !img->rgba || img->w <= 0 || img->h <= 0 ||
		(size_t)img->w * (size_t)img->h > M3D_MAX_BITMAP_PX)
	{
		hdr[0] = 0; hdr[1] = 0; hdr[2] = 0;
		return fwrite(hdr, sizeof(hdr), 1, f) == 1;
	}
	raw_len = (size_t)img->w * (size_t)img->h * 4u;
	zcap = raw_len + (raw_len >> 12) + (raw_len >> 14) + 64u;
	zbuf = (unsigned char *)malloc(zcap);
	if (!zbuf)
		return 0;
	memset(&zs, 0, sizeof(zs));
	if (deflateInit(&zs, 3) == Z_OK)
	{
		zs.next_in = img->rgba;
		zs.avail_in = (uInt)raw_len;
		zs.next_out = zbuf;
		zs.avail_out = (uInt)zcap;
		if (deflate(&zs, Z_FINISH) == Z_STREAM_END)
		{
			zcap = (size_t)zs.total_out;
			zok = 1;
		}
		deflateEnd(&zs);
	}
	if (!zok)
	{
		free(zbuf);
		return 0;
	}
	hdr[0] = (unsigned int)img->w;
	hdr[1] = (unsigned int)img->h;
	hdr[2] = (unsigned int)zcap;
	if (fwrite(hdr, sizeof(hdr), 1, f) != 1 || fwrite(zbuf, 1, zcap, f) != zcap)
	{
		free(zbuf);
		return 0;
	}
	free(zbuf);
	return 1;
}

static int m3d_read_zbuf(FILE *f, struct m3d_bitmap_img *out)
{
	unsigned int hdr[3];
	size_t raw_len, zlen;
	unsigned char *zbuf, *raw;
	z_stream zs;
	int rc;

	memset(out, 0, sizeof(*out));
	if (fread(hdr, sizeof(hdr), 1, f) != 1)
		return 0;
	if (hdr[0] == 0 && hdr[1] == 0 && hdr[2] == 0)
		return 1;
	if (hdr[0] == 0 || hdr[1] == 0 || hdr[0] > 2048u || hdr[1] > 2048u)
		return 0;
	if ((size_t)hdr[0] * (size_t)hdr[1] > M3D_MAX_BITMAP_PX)
		return 0;
	raw_len = (size_t)hdr[0] * (size_t)hdr[1] * 4u;
	zlen = (size_t)hdr[2];
	if (zlen == 0 || zlen > raw_len + 65536u)
		return 0;
	zbuf = (unsigned char *)malloc(zlen);
	raw = (unsigned char *)malloc(raw_len);
	if (!zbuf || !raw)
	{
		free(zbuf);
		free(raw);
		return 0;
	}
	if (fread(zbuf, 1, zlen, f) != zlen)
	{
		free(zbuf);
		free(raw);
		return 0;
	}
	memset(&zs, 0, sizeof(zs));
	zs.next_in = zbuf;
	zs.avail_in = (uInt)zlen;
	zs.next_out = raw;
	zs.avail_out = (uInt)raw_len;
	if (inflateInit(&zs) != Z_OK)
	{
		free(zbuf);
		free(raw);
		return 0;
	}
	rc = inflate(&zs, Z_FINISH);
	inflateEnd(&zs);
	free(zbuf);
	if (rc != Z_STREAM_END && !(rc == Z_OK && zs.total_out == raw_len))
	{
		free(raw);
		return 0;
	}
	out->rgba = raw;
	out->w = (int)hdr[0];
	out->h = (int)hdr[1];
	return 1;
}

struct m3d_cache_hdr
{
	char magic[4]; /* "F3D1" */
	unsigned int version;
	int vert_count;
	int tri_count;
	int shader_count;
	int is_xbox_multi;
	float cx, cy, cz;
	float min_z, max_z;
	float radius;
};

static int m3d_save_mesh_cache(int slot, const struct m3d_mesh *m)
{
	char path[640], tmp[660];
	struct m3d_cache_hdr hdr;
	FILE *f;
	int i, ok = 1;

	if (!m || !m->verts || m->vert_count <= 0 || m->vert_count > M3D_MAX_VERTS ||
		!m->tris || m->tri_count <= 0 || m->tri_count > M3D_MAX_TRIS ||
		m->shader_count < 0 || m->shader_count > M3D_MAX_SHADERS)
		return 0;
	if (!m3d_cache_slot_path(slot, path, sizeof(path)))
		return 0;
	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	f = fopen(tmp, "wb");
	if (!f)
		return 0;
	memset(&hdr, 0, sizeof(hdr));
	memcpy(hdr.magic, "F3D1", 4);
	hdr.version = 1u;
	hdr.vert_count = m->vert_count;
	hdr.tri_count = m->tri_count;
	hdr.shader_count = m->shader_count;
	hdr.is_xbox_multi = m->is_xbox_multi;
	hdr.cx = m->cx; hdr.cy = m->cy; hdr.cz = m->cz;
	hdr.min_z = m->min_z; hdr.max_z = m->max_z;
	hdr.radius = m->radius;

	ok = (fwrite(&hdr, sizeof(hdr), 1, f) == 1) &&
		(fwrite(m->verts, sizeof(*m->verts), (size_t)m->vert_count, f) == (size_t)m->vert_count) &&
		(fwrite(m->tris, sizeof(*m->tris), (size_t)m->tri_count, f) == (size_t)m->tri_count);
	for (i = 0; ok && i < m->shader_count; i++)
	{
		unsigned char mat = m->shaders[i].mat;
		if (fwrite(&mat, 1, 1, f) != 1 ||
			!m3d_write_zbuf(f, &m->shaders[i].base) ||
			!m3d_write_zbuf(f, &m->shaders[i].multi))
			ok = 0;
	}
	fclose(f);
	if (!ok)
	{
		remove(tmp);
		return 0;
	}
#ifdef _WIN32
	if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		remove(tmp);
		return 0;
	}
	return 1;
#else
	if (rename(tmp, path) != 0)
	{
		remove(tmp);
		return 0;
	}
	return 1;
#endif
}

static int m3d_load_mesh_cache(int slot, struct m3d_mesh *out)
{
	char path[640];
	struct m3d_cache_hdr hdr;
	FILE *f;
	int i;

	if (!out)
		return 0;
	memset(out, 0, sizeof(*out));
	if (!m3d_cache_slot_path(slot, path, sizeof(path)))
		return 0;
	f = fopen(path, "rb");
	if (!f)
		return 0;
	if (fread(&hdr, sizeof(hdr), 1, f) != 1 ||
		memcmp(hdr.magic, "F3D1", 4) != 0 ||
		hdr.version != 1u ||
		hdr.vert_count <= 0 || hdr.vert_count > M3D_MAX_VERTS ||
		hdr.tri_count <= 0 || hdr.tri_count > M3D_MAX_TRIS ||
		hdr.shader_count < 0 || hdr.shader_count > M3D_MAX_SHADERS)
	{
		fclose(f);
		return 0;
	}
	out->verts = (struct m3d_vert *)malloc((size_t)hdr.vert_count * sizeof(*out->verts));
	out->tris = (struct m3d_tri *)malloc((size_t)hdr.tri_count * sizeof(*out->tris));
	if (!out->verts || !out->tris)
	{
		fclose(f);
		free_mesh(out);
		return 0;
	}
	if (fread(out->verts, sizeof(*out->verts), (size_t)hdr.vert_count, f) != (size_t)hdr.vert_count ||
		fread(out->tris, sizeof(*out->tris), (size_t)hdr.tri_count, f) != (size_t)hdr.tri_count)
	{
		fclose(f);
		free_mesh(out);
		return 0;
	}
	for (i = 0; i < hdr.tri_count; i++)
	{
		if ((int)out->tris[i].v0 >= hdr.vert_count ||
			(int)out->tris[i].v1 >= hdr.vert_count ||
			(int)out->tris[i].v2 >= hdr.vert_count)
		{
			fclose(f);
			free_mesh(out);
			return 0;
		}
	}
	for (i = 0; i < hdr.shader_count; i++)
	{
		unsigned char mat = 0;
		if (fread(&mat, 1, 1, f) != 1 ||
			!m3d_read_zbuf(f, &out->shaders[i].base) ||
			!m3d_read_zbuf(f, &out->shaders[i].multi))
		{
			fclose(f);
			free_mesh(out);
			return 0;
		}
		out->shaders[i].mat = mat;
	}
	fclose(f);
	out->vert_count = hdr.vert_count;
	out->tri_count = hdr.tri_count;
	out->shader_count = hdr.shader_count;
	out->is_xbox_multi = hdr.is_xbox_multi;
	out->cx = hdr.cx; out->cy = hdr.cy; out->cz = hdr.cz;
	out->min_z = hdr.min_z; out->max_z = hdr.max_z;
	out->radius = hdr.radius;
	return 1;
}

static DWORD WINAPI loader_thread_proc(LPVOID param)
{
	char roots[M3D_MAX_ROOTS][512];
	int root_cnt = 0;
	int need_sp = 0, need_eb = 0, need_ea = 0;
	(void)param;

	s_loader_running = 1;
	EnterCriticalSection(&s_lock);
	root_cnt = s_root_count;
	if (root_cnt > M3D_MAX_ROOTS) root_cnt = M3D_MAX_ROOTS;
	if (root_cnt > 0)
		memcpy(roots, s_roots, (size_t)root_cnt * sizeof(roots[0]));
	need_sp = (s_states[M3D_SLOT_SPARTAN] != M3D_STATE_READY);
	need_eb = (s_states[M3D_SLOT_ELITE_BASE] != M3D_STATE_READY);
	need_ea = (s_states[M3D_SLOT_ELITE_ARMORED] != M3D_STATE_READY);
	LeaveCriticalSection(&s_lock);

	if (need_sp && !s_stopping)
	{
		struct m3d_mesh m;
		int got = 0;
		memset(&m, 0, sizeof(m));
		if (root_cnt > 0 && m3d_load_mesh_cache(M3D_SLOT_SPARTAN, &m))
		{
			got = 1;
		}
		else
		{
			try_load_slot_roots(roots, root_cnt, M3D_SLOT_SPARTAN, 1, 0, &m, NULL, &got, NULL);
			if (got && !s_stopping)
				m3d_save_mesh_cache(M3D_SLOT_SPARTAN, &m);
		}
		if (!s_stopping)
		{
			EnterCriticalSection(&s_lock);
			if (got)
			{
				free_mesh(&s_meshes[M3D_SLOT_SPARTAN]);
				s_meshes[M3D_SLOT_SPARTAN] = m;
				s_states[M3D_SLOT_SPARTAN] = M3D_STATE_READY;
			}
			else if (s_states[M3D_SLOT_SPARTAN] != M3D_STATE_READY)
			{
				s_states[M3D_SLOT_SPARTAN] = M3D_STATE_UNAVAILABLE;
			}
			LeaveCriticalSection(&s_lock);
		}
		else if (got)
		{
			free_mesh(&m);
		}
	}

	if ((need_eb || need_ea) && !s_stopping)
	{
		struct m3d_mesh mb, ma;
		int gb = 0, ga = 0;
		int need_eb_map = need_eb, need_ea_map = need_ea;
		memset(&mb, 0, sizeof(mb));
		memset(&ma, 0, sizeof(ma));
		if (root_cnt > 0 && need_eb && m3d_load_mesh_cache(M3D_SLOT_ELITE_BASE, &mb))
		{
			gb = 1;
			need_eb_map = 0;
		}
		if (root_cnt > 0 && need_ea && m3d_load_mesh_cache(M3D_SLOT_ELITE_ARMORED, &ma))
		{
			ga = 1;
			need_ea_map = 0;
		}
		if (need_eb_map || need_ea_map)
		{
			int map_gb = 0, map_ga = 0;
			try_load_slot_roots(roots, root_cnt, M3D_SLOT_ELITE_BASE, need_eb_map, need_ea_map, &mb, &ma, &map_gb, &map_ga);
			if (map_gb)
			{
				gb = 1;
				if (!s_stopping) m3d_save_mesh_cache(M3D_SLOT_ELITE_BASE, &mb);
			}
			if (map_ga)
			{
				ga = 1;
				if (!s_stopping) m3d_save_mesh_cache(M3D_SLOT_ELITE_ARMORED, &ma);
			}
		}
		if (!s_stopping)
		{
			EnterCriticalSection(&s_lock);
			if (gb)
			{
				free_mesh(&s_meshes[M3D_SLOT_ELITE_BASE]);
				s_meshes[M3D_SLOT_ELITE_BASE] = mb;
				s_states[M3D_SLOT_ELITE_BASE] = M3D_STATE_READY;
			}
			else if (need_eb && s_states[M3D_SLOT_ELITE_BASE] != M3D_STATE_READY)
			{
				s_states[M3D_SLOT_ELITE_BASE] = M3D_STATE_UNAVAILABLE;
			}
			if (ga)
			{
				free_mesh(&s_meshes[M3D_SLOT_ELITE_ARMORED]);
				s_meshes[M3D_SLOT_ELITE_ARMORED] = ma;
				s_states[M3D_SLOT_ELITE_ARMORED] = M3D_STATE_READY;
			}
			else if (need_ea && s_states[M3D_SLOT_ELITE_ARMORED] != M3D_STATE_READY)
			{
				s_states[M3D_SLOT_ELITE_ARMORED] = M3D_STATE_UNAVAILABLE;
			}
			LeaveCriticalSection(&s_lock);
		}
		else
		{
			if (gb) free_mesh(&mb);
			if (ga) free_mesh(&ma);
		}
	}

	s_loader_running = 0;
	return 0;
}
#endif

static void ensure_loader_started(void)
{
#ifdef _WIN32
	int i, any_needed = 0;
	if (s_stopping || s_root_count <= 0) return;
	if (s_started) return;
	m3d_ensure_lock();
	EnterCriticalSection(&s_lock);
	for (i = 0; i < M3D_SLOT_COUNT; i++)
	{
		if (s_states[i] != M3D_STATE_READY)
		{
			s_states[i] = M3D_STATE_LOADING;
			any_needed = 1;
		}
	}
	LeaveCriticalSection(&s_lock);
	if (!any_needed) return;
	s_started = 1;
	s_thread = CreateThread(NULL, 0, loader_thread_proc, NULL, 0, NULL);
	if (!s_thread)
	{
		EnterCriticalSection(&s_lock);
		for (i = 0; i < M3D_SLOT_COUNT; i++)
		{
			if (s_states[i] != M3D_STATE_READY)
				s_states[i] = M3D_STATE_UNAVAILABLE;
		}
		LeaveCriticalSection(&s_lock);
		s_started = 0;
	}
	else
	{
		SetThreadPriority(s_thread, THREAD_PRIORITY_BELOW_NORMAL);
	}
#endif
}

void fs_model3d_set_data_root(const char *maps_root)
{
	char norm[512];
	int i, need_retry = 0;
	m3d_norm_dir(maps_root, norm, sizeof(norm));
#ifdef _WIN32
	m3d_ensure_lock();
	EnterCriticalSection(&s_lock);
	if (norm[0])
	{
		snprintf(s_roots[0], sizeof(s_roots[0]), "%s", norm);
		if (s_root_count < 1) s_root_count = 1;
	}
	for (i = 0; i < M3D_SLOT_COUNT; i++)
	{
		if (s_states[i] == M3D_STATE_UNAVAILABLE) need_retry = 1;
	}
	LeaveCriticalSection(&s_lock);
#else
	if (norm[0])
	{
		snprintf(s_roots[0], sizeof(s_roots[0]), "%s", norm);
		if (s_root_count < 1) s_root_count = 1;
	}
	(void)i;
#endif
	if (need_retry)
		fs_model3d_retry();
}

void fs_model3d_add_fallback_root(const char *dir)
{
	char norm[512];
	int i, exists = 0, need_retry = 0;
	m3d_norm_dir(dir, norm, sizeof(norm));
	if (!norm[0]) return;
#ifdef _WIN32
	m3d_ensure_lock();
	EnterCriticalSection(&s_lock);
	for (i = 0; i < s_root_count; i++)
	{
		if (ci_streq(s_roots[i], norm))
		{
			exists = 1;
			break;
		}
	}
	if (!exists && s_root_count < M3D_MAX_ROOTS)
		snprintf(s_roots[s_root_count++], sizeof(s_roots[0]), "%s", norm);
	for (i = 0; i < M3D_SLOT_COUNT; i++)
	{
		if (s_states[i] == M3D_STATE_UNAVAILABLE) need_retry = 1;
	}
	LeaveCriticalSection(&s_lock);
#else
	for (i = 0; i < s_root_count; i++)
	{
		if (ci_streq(s_roots[i], norm)) { exists = 1; break; }
	}
	if (!exists && s_root_count < M3D_MAX_ROOTS)
		snprintf(s_roots[s_root_count++], sizeof(s_roots[0]), "%s", norm);
#endif
	if (!exists && need_retry)
		fs_model3d_retry();
}

void fs_model3d_preload(void)
{
	ensure_loader_started();
}

void fs_model3d_retry(void)
{
#ifdef _WIN32
	int i, need = 0;
	if (s_stopping || s_root_count <= 0 || s_loader_running) return;
	m3d_ensure_lock();
	EnterCriticalSection(&s_lock);
	for (i = 0; i < M3D_SLOT_COUNT; i++)
	{
		if (s_states[i] == M3D_STATE_UNAVAILABLE || s_states[i] == M3D_STATE_IDLE)
			need = 1;
	}
	if (need)
	{
		for (i = 0; i < M3D_SLOT_COUNT; i++)
		{
			if (s_states[i] != M3D_STATE_READY)
				s_states[i] = M3D_STATE_LOADING;
		}
	}
	LeaveCriticalSection(&s_lock);
	if (!need) return;
	if (s_thread)
	{
		WaitForSingleObject(s_thread, 200);
		CloseHandle(s_thread);
		s_thread = NULL;
	}
	s_started = 1;
	s_thread = CreateThread(NULL, 0, loader_thread_proc, NULL, 0, NULL);
	if (!s_thread)
	{
		EnterCriticalSection(&s_lock);
		for (i = 0; i < M3D_SLOT_COUNT; i++)
		{
			if (s_states[i] != M3D_STATE_READY)
				s_states[i] = M3D_STATE_UNAVAILABLE;
		}
		LeaveCriticalSection(&s_lock);
		s_started = 0;
	}
	else
	{
		SetThreadPriority(s_thread, THREAD_PRIORITY_BELOW_NORMAL);
	}
#endif
}

void fs_model3d_wait_idle(unsigned long timeout_ms)
{
#ifdef _WIN32
	if (s_thread)
		WaitForSingleObject(s_thread, (DWORD)timeout_ms);
#else
	(void)timeout_ms;
#endif
}

void fs_model3d_shutdown(void)
{
	int i;
	s_stopping = 1;
#ifdef _WIN32
	if (s_thread)
	{
		WaitForSingleObject(s_thread, 4000);
		CloseHandle(s_thread);
		s_thread = NULL;
	}
	if (s_lock_init)
	{
		DeleteCriticalSection(&s_lock);
		s_lock_init = 0;
	}
#endif
	for (i = 0; i < M3D_SLOT_COUNT; i++)
	{
		free_tex_cache(&s_tex_cache[i]);
		free_mesh(&s_meshes[i]);
		s_states[i] = M3D_STATE_IDLE;
	}
	if (s_pv) { free(s_pv); s_pv = NULL; s_pv_cap = 0; }
	if (s_fb_tex) { SDL_DestroyTexture(s_fb_tex); s_fb_tex = NULL; }
	if (s_fb_rgba) { free(s_fb_rgba); s_fb_rgba = NULL; }
	if (s_fb_depth) { free(s_fb_depth); s_fb_depth = NULL; }
	s_fb_w = 0;
	s_fb_h = 0;
	s_has_viewport = 0;
	s_started = 0;
	s_loader_running = 0;
	s_root_count = 0;
	s_stopping = 0;
}

/* =========================================================================
 * Per-Shader Halo CE Color-Change Texture Baking (Render Thread)
 * ========================================================================= */

static float clamp01(float v)
{
	if (v < 0.0f) return 0.0f;
	if (v > 1.0f) return 1.0f;
	return v;
}

static void bake_slot_textures(
	SDL_Renderer *ren, int slot, const struct m3d_mesh *mesh,
	int pri_idx, int sec_idx, int vis_idx, int vis_style, int armor_skin,
	const float pri_rgb[3], const float sec_rgb[3], const float vis_rgb[3])
{
	struct m3d_tex_cache *tc = &s_tex_cache[slot];
	const struct fs_skin_desc *askin = (armor_skin > 0) ? fs_cosmetics_armor_skin_get(armor_skin) : NULL;
	int si;

	if (tc->valid &&
		tc->pri == pri_idx && tc->sec == sec_idx &&
		tc->vis == vis_idx && tc->vis_style == vis_style &&
		tc->armor_skin == armor_skin)
	{
		return;
	}
	free_tex_cache(tc);
	tc->pri = pri_idx;
	tc->sec = sec_idx;
	tc->vis = vis_idx;
	tc->vis_style = vis_style;
	tc->armor_skin = armor_skin;
	tc->valid = 1;

	for (si = 0; si < mesh->shader_count && si < M3D_MAX_SHADERS; si++)
	{
		const struct m3d_shader_tex *st = &mesh->shaders[si];
		int w = st->base.w, h = st->base.h;
		int y, x;
		unsigned char *baked;
		const float *tint = (st->mat == M3D_MAT_SECONDARY) ? sec_rgb : pri_rgb;

		if (!st->base.rgba || w <= 0 || h <= 0)
			continue;
		baked = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
		if (!baked)
			continue;

		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				size_t o = ((size_t)y * (size_t)w + (size_t)x) * 4u;
				float dr = st->base.rgba[o + 0] / 255.0f;
				float dg = st->base.rgba[o + 1] / 255.0f;
				float db = st->base.rgba[o + 2] / 255.0f;
				float spec = 0.0f, si_m = 0.0f, cc = 0.0f;
				float or_, og, ob;

				if (st->multi.rgba && st->multi.w > 0 && st->multi.h > 0)
				{
					int mx = (x * st->multi.w) / w;
					int my = (y * st->multi.h) / h;
					size_t mo = ((size_t)my * (size_t)st->multi.w + (size_t)mx) * 4u;
					if (mesh->is_xbox_multi)
					{
						spec = st->multi.rgba[mo + 0] / 255.0f;
						si_m = st->multi.rgba[mo + 1] / 255.0f;
						cc   = st->multi.rgba[mo + 2] / 255.0f;
					}
					else
					{
						spec = st->multi.rgba[mo + 2] / 255.0f;
						si_m = st->multi.rgba[mo + 1] / 255.0f;
						cc   = st->multi.rgba[mo + 3] / 255.0f;
					}
				}

				if (st->mat == M3D_MAT_TEETH)
				{
					or_ = dr; og = dg; ob = db;
				}
				else if (st->mat == M3D_MAT_VISOR)
				{
					float dmix = 0.35f + 0.65f * ((dr + dg + db) * 0.3333f);
					or_ = dmix * vis_rgb[0] + spec * 0.28f;
					og = dmix * vis_rgb[1] + spec * 0.26f;
					ob = dmix * vis_rgb[2] + spec * 0.24f;
					if (si_m > 0.05f)
					{
						or_ += si_m * vis_rgb[0] * 0.65f;
						og += si_m * vis_rgb[1] * 0.65f;
						ob += si_m * vis_rgb[2] * 0.65f;
					}
				}
				else
				{
					float tr = tint[0], tg = tint[1], tb = tint[2];
					if (askin && askin->pattern != FS_SKIN_PAT_STOCK && cc > 0.25f)
					{
						int pat_hi = 0;
						if (askin->pattern == FS_SKIN_PAT_CAMO)
							pat_hi = (((x / 18) ^ (y / 14)) + ((x + y) / 28)) & 1;
						else if (askin->pattern == FS_SKIN_PAT_STRIPE || askin->pattern == FS_SKIN_PAT_HAZARD)
							pat_hi = (((x + y) / 14) & 1);
						else if (askin->pattern == FS_SKIN_PAT_CIRCUIT)
							pat_hi = ((x % 24 < 3) || (y % 24 < 3));
						else
							pat_hi = ((x + y) & 8) ? 1 : 0;
						if (pat_hi)
						{
							tr = tr * 0.52f + (askin->hi_r / 255.0f) * 0.48f;
							tg = tg * 0.52f + (askin->hi_g / 255.0f) * 0.48f;
							tb = tb * 0.52f + (askin->hi_b / 255.0f) * 0.48f;
						}
						else
						{
							tr = tr * 0.62f + (askin->lo_r / 255.0f) * 0.38f;
							tg = tg * 0.62f + (askin->lo_g / 255.0f) * 0.38f;
							tb = tb * 0.62f + (askin->lo_b / 255.0f) * 0.38f;
						}
					}
					/* Halo CE color-change multiply: preserves matte-black undersuit & grey Elite skin */
					or_ = dr * (1.0f + cc * (tr * 1.18f - 1.0f)) + spec * 0.14f + si_m * vis_rgb[0] * 0.85f;
					og  = dg * (1.0f + cc * (tg * 1.18f - 1.0f)) + spec * 0.14f + si_m * vis_rgb[1] * 0.85f;
					ob  = db * (1.0f + cc * (tb * 1.18f - 1.0f)) + spec * 0.14f + si_m * vis_rgb[2] * 0.85f;
				}

				baked[o + 0] = (unsigned char)(clamp01(or_) * 255.0f + 0.5f);
				baked[o + 1] = (unsigned char)(clamp01(og) * 255.0f + 0.5f);
				baked[o + 2] = (unsigned char)(clamp01(ob) * 255.0f + 0.5f);
				baked[o + 3] = 255;
			}
		}

		tc->rgba[si] = baked;
		tc->bw[si] = w;
		tc->bh[si] = h;
	}
}

static void sample_tex_bilinear(
	const unsigned char *rgba, int w, int h, float u, float v,
	float *out_r, float *out_g, float *out_b)
{
	float fu = u - floorf(u);
	float fv = v - floorf(v);
	float fx, fy, tx, ty;
	int x0, y0, x1, y1;
	size_t o00, o10, o01, o11;
	float r0, g0, b0, r1, g1, b1;
	if (fu < 0.0f) fu += 1.0f;
	if (fv < 0.0f) fv += 1.0f;
	fx = fu * (float)w - 0.5f;
	fy = fv * (float)h - 0.5f;
	if (fx < 0.0f) fx += (float)w;
	if (fy < 0.0f) fy += (float)h;
	x0 = ((int)fx) % w;
	y0 = ((int)fy) % h;
	if (x0 < 0) x0 += w;
	if (y0 < 0) y0 += h;
	x1 = (x0 + 1) % w;
	y1 = (y0 + 1) % h;
	tx = fx - floorf(fx);
	ty = fy - floorf(fy);
	o00 = ((size_t)y0 * (size_t)w + (size_t)x0) * 4u;
	o10 = ((size_t)y0 * (size_t)w + (size_t)x1) * 4u;
	o01 = ((size_t)y1 * (size_t)w + (size_t)x0) * 4u;
	o11 = ((size_t)y1 * (size_t)w + (size_t)x1) * 4u;
	r0 = (float)rgba[o00 + 0] + ((float)rgba[o10 + 0] - (float)rgba[o00 + 0]) * tx;
	g0 = (float)rgba[o00 + 1] + ((float)rgba[o10 + 1] - (float)rgba[o00 + 1]) * tx;
	b0 = (float)rgba[o00 + 2] + ((float)rgba[o10 + 2] - (float)rgba[o00 + 2]) * tx;
	r1 = (float)rgba[o01 + 0] + ((float)rgba[o11 + 0] - (float)rgba[o01 + 0]) * tx;
	g1 = (float)rgba[o01 + 1] + ((float)rgba[o11 + 1] - (float)rgba[o01 + 1]) * tx;
	b1 = (float)rgba[o01 + 2] + ((float)rgba[o11 + 2] - (float)rgba[o01 + 2]) * tx;
	*out_r = (r0 + (r1 - r0) * ty) * (1.0f / 255.0f);
	*out_g = (g0 + (g1 - g0) * ty) * (1.0f / 255.0f);
	*out_b = (b0 + (b1 - b0) * ty) * (1.0f / 255.0f);
}

static void draw_ellipse_ring(
	SDL_Renderer *ren, float cx, float cy, float rx, float ry,
	int segs, unsigned char r, unsigned char g, unsigned char b, unsigned char a, int fill)
{
	SDL_FPoint pts[49];
	SDL_Vertex verts[48 * 3];
	int i;
	if (!ren || segs < 8 || segs > 48 || rx < 1.0f || ry < 1.0f) return;
	if (fill)
	{
		float rf = r / 255.0f, gf = g / 255.0f, bf = b / 255.0f, af = a / 255.0f;
		for (i = 0; i < segs; i++)
		{
			float a0 = (float)i * 6.2831853f / (float)segs;
			float a1 = (float)(i + 1) * 6.2831853f / (float)segs;
			SDL_Vertex *v = &verts[i * 3];
			v[0].position.x = cx;
			v[0].position.y = cy;
			v[0].color = (SDL_FColor){ rf, gf, bf, af };
			v[1].position.x = cx + cosf(a0) * rx;
			v[1].position.y = cy + sinf(a0) * ry;
			v[1].color = (SDL_FColor){ rf, gf, bf, 0.0f };
			v[2].position.x = cx + cosf(a1) * rx;
			v[2].position.y = cy + sinf(a1) * ry;
			v[2].color = (SDL_FColor){ rf, gf, bf, 0.0f };
		}
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_RenderGeometry(ren, NULL, verts, segs * 3, NULL, 0);
	}
	else
	{
		for (i = 0; i <= segs; i++)
		{
			float ang = (float)i * 6.2831853f / (float)segs;
			pts[i].x = cx + cosf(ang) * rx;
			pts[i].y = cy + sinf(ang) * ry;
		}
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(ren, r, g, b, a);
		SDL_RenderLines(ren, pts, segs + 1);
	}
}

static int ensure_fb(SDL_Renderer *ren, int w, int h)
{
	if (w < 64) w = 64;
	if (h < 64) h = 64;
	if (w > 384) { h = (h * 384) / w; w = 384; }
	if (h > 512) { w = (w * 512) / h; h = 512; }
	if (w < 64) w = 64;
	if (h < 64) h = 64;
	if (s_fb_tex && s_fb_w == w && s_fb_h == h && s_fb_rgba && s_fb_depth)
		return 1;
	if (s_fb_tex) { SDL_DestroyTexture(s_fb_tex); s_fb_tex = NULL; }
	free(s_fb_rgba); s_fb_rgba = NULL;
	free(s_fb_depth); s_fb_depth = NULL;
	s_fb_rgba = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
	s_fb_depth = (float *)malloc((size_t)w * (size_t)h * sizeof(float));
	if (!s_fb_rgba || !s_fb_depth)
	{
		free(s_fb_rgba); s_fb_rgba = NULL;
		free(s_fb_depth); s_fb_depth = NULL;
		s_fb_w = 0; s_fb_h = 0;
		return 0;
	}
	s_fb_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
	if (!s_fb_tex)
	{
		free(s_fb_rgba); s_fb_rgba = NULL;
		free(s_fb_depth); s_fb_depth = NULL;
		s_fb_w = 0; s_fb_h = 0;
		return 0;
	}
	SDL_SetTextureScaleMode(s_fb_tex, SDL_SCALEMODE_LINEAR);
	SDL_SetTextureBlendMode(s_fb_tex, SDL_BLENDMODE_BLEND);
	s_fb_w = w;
	s_fb_h = h;
	return 1;
}

int fs_model3d_handle_wheel(float mx, float my, int wheel_y)
{
	if (!s_has_viewport || wheel_y == 0)
		return 0;
	if (mx < s_last_rx || mx > s_last_rx + s_last_rw || my < s_last_ry || my > s_last_ry + s_last_rh)
		return 0;
	s_zoom_target += (float)wheel_y * 0.10f;
	if (s_zoom_target < 0.82f) s_zoom_target = 0.82f;
	if (s_zoom_target > 1.55f) s_zoom_target = 1.55f;
	return 1;
}

void fs_model3d_reset_view(void)
{
	s_yaw = 0.48f;
	s_yaw_vel = 0.0f;
	s_pitch = -0.08f;
	s_zoom = 1.16f;
	s_zoom_target = 1.16f;
}

/* =========================================================================
 * Perspective-Correct Z-Buffered Rasterization & Pedestal Showcase
 * ========================================================================= */

static void shade_vertex(
	const struct m3d_proj_vert *pv,
	float br, float bg, float bb, int is_visor, int textured,
	SDL_FColor *out)
{
	float nx = pv->cnx, ny = pv->cny, nz = pv->cnz;
	float key, rim, fill, spec, h1x, h1y, h1z, hlen, r, g, b;
	if (nz < 0.0f) { nx = -nx; ny = -ny; nz = -nz; }
	key = nx * 0.45f - ny * 0.58f + nz * 0.68f;
	if (key < 0.0f) key = 0.0f;
	rim = -nx * 0.70f - ny * 0.25f + (1.0f - nz) * 0.45f;
	if (rim < 0.0f) rim = 0.0f;
	fill = (ny > 0.0f) ? (ny * 0.30f) : 0.0f;

	h1x = 0.45f; h1y = -0.58f; h1z = 1.68f;
	hlen = sqrtf(h1x * h1x + h1y * h1y + h1z * h1z);
	spec = (nx * h1x + ny * h1y + nz * h1z) / hlen;
	if (spec < 0.0f) spec = 0.0f;
	spec = is_visor ? powf(spec, 16.0f) * 0.55f : powf(spec, 10.0f) * (textured ? 0.16f : 0.28f);

	if (textured)
	{
		float amb = is_visor ? 0.72f : 0.52f;
		float lit = amb + 0.58f * key + 0.18f * fill;
		r = lit + rim * 0.10f + spec;
		g = lit + rim * 0.16f + spec;
		b = lit + rim * 0.22f + spec;
	}
	else
	{
		r = br * (0.24f + 0.78f * key + 0.14f * fill) + rim * 0.12f + spec * (is_visor ? 0.95f : 0.85f);
		g = bg * (0.24f + 0.78f * key + 0.14f * fill) + rim * 0.22f + spec * (is_visor ? 0.92f : 0.90f);
		b = bb * (0.25f + 0.76f * key + 0.16f * fill) + rim * 0.32f + spec * (is_visor ? 0.88f : 1.00f);
	}

	out->r = clamp01(r);
	out->g = clamp01(g);
	out->b = clamp01(b);
	out->a = 1.0f;
}

int fs_model3d_render(
	struct fs_art_ctx *art,
	float rx, float ry, float rw, float rh, float s,
	int is_elite, int preset,
	int primary_idx, int secondary_idx, int visor_idx, int visor_style, int armor_skin, int armor_fx,
	float mx, float my,
	const struct fs_theme_palette *T)
{
	int slot = is_elite ? ((preset >= 2) ? M3D_SLOT_ELITE_ARMORED : M3D_SLOT_ELITE_BASE) : M3D_SLOT_SPARTAN;
	int st;
	struct m3d_mesh local_copy;
	unsigned long now_ms;
	float dt;
	SDL_MouseButtonFlags mb;
	int inside;

	if (!art || !art->renderer || !T || rw <= 10.0f || rh <= 10.0f) return 0;
	ensure_loader_started();
	s_last_rx = rx;
	s_last_ry = ry;
	s_last_rw = rw;
	s_last_rh = rh;
	s_has_viewport = 1;

	memset(&local_copy, 0, sizeof(local_copy));
#ifdef _WIN32
	if (!s_lock_init) return 0;
	EnterCriticalSection(&s_lock);
	st = s_states[slot];
	if (st != M3D_STATE_READY && is_elite && slot == M3D_SLOT_ELITE_ARMORED && s_states[M3D_SLOT_ELITE_BASE] == M3D_STATE_READY)
	{
		slot = M3D_SLOT_ELITE_BASE;
		st = M3D_STATE_READY;
	}
	if (st == M3D_STATE_READY)
		local_copy = s_meshes[slot];
	LeaveCriticalSection(&s_lock);
#else
	st = M3D_STATE_UNAVAILABLE;
#endif

	if (st == M3D_STATE_UNAVAILABLE) return 0;

	/* Draw 3D showcase backing card */
	fs_art_draw_glass_panel(art, rx, ry, rw, rh, 9.0f * s,
		T->chrome_r, T->chrome_g, T->chrome_b, 244, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_rounded_vgrad(art, rx + 1.5f, ry + 1.5f, rw - 3.0f, rh - 3.0f, 7.5f * s, T->bg_r, T->bg_g, T->bg_b, 16, T->bg_r, T->bg_g, T->bg_b, 168);

	if (st != M3D_STATE_READY || !local_copy.verts || local_copy.tri_count <= 0)
	{
		int px = (int)(11.5f * s + 0.5f);
		fs_art_draw_text(art, FS_FONT_BOLD, "LOADING 3D MODEL...",
			rx + 14.0f * s, ry + rh * 0.46f, px < 11 ? 11 : px, T->pri_r, T->pri_g, T->pri_b, 220, rw - 28.0f * s);
		return 1;
	}

	now_ms = (unsigned long)SDL_GetTicks();
	dt = (s_last_tick_ms != 0 && now_ms > s_last_tick_ms && now_ms - s_last_tick_ms < 200UL)
		? ((float)(now_ms - s_last_tick_ms) * 0.001f)
		: 0.016f;
	s_last_tick_ms = now_ms;

	/* Smooth zoom approach */
	s_zoom += (s_zoom_target - s_zoom) * clamp01(10.0f * dt);

	mb = SDL_GetMouseState(NULL, NULL);
	inside = (mx >= rx && mx <= rx + rw && my >= ry && my <= ry + rh) ? 1 : 0;
	if ((mb & SDL_BUTTON_LMASK) && (inside || s_dragging))
	{
		if (!s_dragging)
		{
			s_dragging = 1;
			s_last_mx = mx;
			s_last_my = my;
			s_yaw_vel = 0.0f;
		}
		else
		{
			float dyaw = (mx - s_last_mx) * 0.012f;
			float inv_dt = (dt > 0.004f) ? (1.0f / dt) : 62.5f;
			s_yaw += dyaw;
			s_yaw_vel = dyaw * inv_dt;
			if (s_yaw_vel > 8.0f) s_yaw_vel = 8.0f;
			if (s_yaw_vel < -8.0f) s_yaw_vel = -8.0f;
			s_pitch += (my - s_last_my) * 0.008f;
			if (s_pitch > 0.45f) s_pitch = 0.45f;
			if (s_pitch < -0.55f) s_pitch = -0.55f;
			s_last_mx = mx;
			s_last_my = my;
		}
	}
	else
	{
		float idle = 0.36f;
		s_dragging = 0;
		if (fabsf(s_yaw_vel) > idle)
		{
			s_yaw += s_yaw_vel * dt;
			s_yaw_vel *= (1.0f - clamp01(5.5f * dt));
		}
		else
		{
			s_yaw_vel = idle;
			s_yaw += idle * dt;
		}
	}

	if (local_copy.vert_count > s_pv_cap)
	{
		free(s_pv);
		s_pv = (struct m3d_proj_vert *)malloc((size_t)local_copy.vert_count * sizeof(*s_pv));
		s_pv_cap = s_pv ? local_copy.vert_count : 0;
	}

	if (s_pv && ensure_fb(art->renderer, (int)(rw + 0.5f), (int)(rh + 0.5f)))
	{
		float cy = cosf(s_yaw), sy = sinf(s_yaw);
		float cp = cosf(s_pitch), sp = sinf(s_pitch);
		float model_h = local_copy.max_z - local_copy.min_z;
		float fit_h = rh - 52.0f * s;
		float fit_w = rw - 16.0f * s;
		float scale;
		float cam_d = 2.6f;
		float z_bot = local_copy.min_z - local_copy.cz;
		float vy_bot = -z_bot * cp;
		float vz_bot = -z_bot * sp;
		float persp_bot = cam_d / (cam_d - vz_bot > 0.25f ? cam_d - vz_bot : 0.25f);
		float foot_target_y = ry + rh - 36.0f * s;
		float screen_cx = rx + rw * 0.5f;
		float screen_cy;
		float fb_sx = (float)s_fb_w / rw;
		float fb_sy = (float)s_fb_h / rh;
		float ped_rx = rw * 0.30f * (0.85f + 0.15f * s_zoom);
		float ped_ry = ped_rx * 0.20f;
		int i;
		unsigned char pr, pg, pb, sr, sg, sb, vr, vg, vb;
		float pri_rgb[3], sec_rgb[3], vis_rgb[3];
		const struct fs_visor_style_desc *vsd = (visor_style > 0) ? fs_cosmetics_visor_get(visor_style) : NULL;
		const struct fs_armor_fx_desc *fxd = (armor_fx > 0) ? fs_cosmetics_armor_fx_get(armor_fx) : NULL;
		SDL_Rect clip, prev_clip;
		int had_clip = 0;

		if (model_h < 0.25f) model_h = 0.70f;
		scale = ((fit_h * 0.90f) / model_h) * s_zoom;
		if (scale * (local_copy.radius * 1.38f) > fit_w * 0.54f * s_zoom)
			scale = ((fit_w * 0.54f) / (local_copy.radius * 1.38f)) * s_zoom;

		screen_cy = foot_target_y - (vy_bot * scale * persp_bot);

		/* Perspective holographic pedestal + grounded soft shadow centered on the feet */
		draw_ellipse_ring(art->renderer, screen_cx, foot_target_y, ped_rx * 1.25f, ped_ry * 1.25f, 36, 0, 0, 0, 128, 1);
		draw_ellipse_ring(art->renderer, screen_cx, foot_target_y, ped_rx * 1.05f, ped_ry * 1.05f, 36, T->pri_r, T->pri_g, T->pri_b, 48, 1);
		draw_ellipse_ring(art->renderer, screen_cx, foot_target_y, ped_rx * 1.04f, ped_ry * 1.04f, 36, T->pri_r, T->pri_g, T->pri_b, 145, 0);
		draw_ellipse_ring(art->renderer, screen_cx, foot_target_y, ped_rx * 0.74f, ped_ry * 0.74f, 32, T->pri_r, T->pri_g, T->pri_b, 96, 0);

		fs_cosmetics_color_rgb(primary_idx, &pr, &pg, &pb);
		fs_cosmetics_color_rgb(secondary_idx, &sr, &sg, &sb);
		fs_cosmetics_color_rgb(visor_idx, &vr, &vg, &vb);
		if (vsd) { vr = vsd->hi_r; vg = vsd->hi_g; vb = vsd->hi_b; }
		pri_rgb[0] = pr / 255.0f; pri_rgb[1] = pg / 255.0f; pri_rgb[2] = pb / 255.0f;
		sec_rgb[0] = sr / 255.0f; sec_rgb[1] = sg / 255.0f; sec_rgb[2] = sb / 255.0f;
		vis_rgb[0] = vr / 255.0f; vis_rgb[1] = vg / 255.0f; vis_rgb[2] = vb / 255.0f;

		bake_slot_textures(art->renderer, slot, &local_copy,
			primary_idx, secondary_idx, visor_idx, visor_style, armor_skin,
			pri_rgb, sec_rgb, vis_rgb);

		memset(s_fb_rgba, 0, (size_t)s_fb_w * (size_t)s_fb_h * 4u);
		memset(s_fb_depth, 0, (size_t)s_fb_w * (size_t)s_fb_h * sizeof(float));

		for (i = 0; i < local_copy.vert_count; i++)
		{
			const struct m3d_vert *v = &local_copy.verts[i];
			float x = v->x - local_copy.cx;
			float y = v->y - local_copy.cy;
			float z = v->z - local_copy.cz;
			float x1 = x * cy - y * sy;
			float y1 = x * sy + y * cy;
			float vx0 = -y1;
			float vy0 = -z;
			float vz0 = x1;
			float vy = vy0 * cp - vz0 * sp;
			float vz = vy0 * sp + vz0 * cp;
			float denom = cam_d - vz;
			float iw, persp;
			float nx1 = v->nx * cy - v->ny * sy;
			float ny1 = v->nx * sy + v->ny * cy;
			float vnx0 = -ny1;
			float vny0 = -v->nz;
			float vnz0 = nx1;

			if (denom < 0.25f) denom = 0.25f;
			iw = 1.0f / denom;
			persp = cam_d * iw;

			s_pv[i].sx = ((screen_cx - rx) + vx0 * scale * persp) * fb_sx;
			s_pv[i].sy = ((screen_cy - ry) + vy * scale * persp) * fb_sy;
			s_pv[i].vz = vz;
			s_pv[i].iw = iw;
			s_pv[i].cnx = vnx0;
			s_pv[i].cny = vny0 * cp - vnz0 * sp;
			s_pv[i].cnz = vny0 * sp + vnz0 * cp;
			s_pv[i].u = v->u;
			s_pv[i].v = v->v;
		}

		/* Perspective-correct software Z-buffer rasterization */
		for (i = 0; i < local_copy.tri_count; i++)
		{
			const struct m3d_tri *t = &local_copy.tris[i];
			const struct m3d_proj_vert *p0 = &s_pv[t->v0];
			const struct m3d_proj_vert *p1 = &s_pv[t->v1];
			const struct m3d_proj_vert *p2 = &s_pv[t->v2];
			float x0 = p0->sx, y0 = p0->sy;
			float x1 = p1->sx, y1 = p1->sy;
			float x2 = p2->sx, y2 = p2->sy;
			float area2 = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
			float inv_area, min_xf, max_xf, min_yf, max_yf;
			int min_x, max_x, min_y, max_y, py, px;
			int sh = (int)t->shader_idx;
			const unsigned char *tex_rgba = (sh >= 0 && sh < M3D_MAX_SHADERS) ? s_tex_cache[slot].rgba[sh] : NULL;
			int tex_w = (sh >= 0 && sh < M3D_MAX_SHADERS) ? s_tex_cache[slot].bw[sh] : 0;
			int tex_h = (sh >= 0 && sh < M3D_MAX_SHADERS) ? s_tex_cache[slot].bh[sh] : 0;
			int has_tex = (tex_rgba && tex_w > 0 && tex_h > 0) ? 1 : 0;
			int is_vis = (t->mat == M3D_MAT_VISOR) ? 1 : 0;
			float br = 1.0f, bg = 1.0f, bb = 1.0f;
			SDL_FColor c0, c1, c2;
			float iw0 = p0->iw, iw1 = p1->iw, iw2 = p2->iw;
			float uw0 = p0->u * iw0, uw1 = p1->u * iw1, uw2 = p2->u * iw2;
			float vw0 = p0->v * iw0, vw1 = p1->v * iw1, vw2 = p2->v * iw2;
			float e0_dx = y1 - y2;
			float e1_dx = y2 - y0;
			float e2_dx = y0 - y1;

			/* Proven Halo winding: front-facing triangles have area2 < 0 */
			if (area2 >= -0.001f) continue;
			inv_area = 1.0f / area2;

			min_xf = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
			max_xf = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
			min_yf = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
			max_yf = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
			min_x = (int)floorf(min_xf); if (min_x < 0) min_x = 0;
			max_x = (int)ceilf(max_xf);  if (max_x >= s_fb_w) max_x = s_fb_w - 1;
			min_y = (int)floorf(min_yf); if (min_y < 0) min_y = 0;
			max_y = (int)ceilf(max_yf);  if (max_y >= s_fb_h) max_y = s_fb_h - 1;
			if (min_x > max_x || min_y > max_y) continue;

			if (!has_tex)
			{
				if (t->mat == M3D_MAT_VISOR) { br = vis_rgb[0]; bg = vis_rgb[1]; bb = vis_rgb[2]; }
				else if (t->mat == M3D_MAT_SECONDARY) { br = sec_rgb[0]; bg = sec_rgb[1]; bb = sec_rgb[2]; }
				else if (t->mat == M3D_MAT_TEETH) { br = 0.88f; bg = 0.86f; bb = 0.78f; }
				else { br = pri_rgb[0]; bg = pri_rgb[1]; bb = pri_rgb[2]; }
			}
			shade_vertex(p0, br, bg, bb, is_vis, has_tex, &c0);
			shade_vertex(p1, br, bg, bb, is_vis, has_tex, &c1);
			shade_vertex(p2, br, bg, bb, is_vis, has_tex, &c2);

			for (py = min_y; py <= max_y; py++)
			{
				float sy_p = (float)py + 0.5f;
				float sx_start = (float)min_x + 0.5f;
				float e0 = (x2 - x1) * (sy_p - y1) - (y2 - y1) * (sx_start - x1);
				float e1 = (x0 - x2) * (sy_p - y2) - (y0 - y2) * (sx_start - x2);
				float e2 = (x1 - x0) * (sy_p - y0) - (y1 - y0) * (sx_start - x0);
				size_t row_off = (size_t)py * (size_t)s_fb_w;

				for (px = min_x; px <= max_x; px++)
				{
					if (e0 <= 0.0f && e1 <= 0.0f && e2 <= 0.0f)
					{
						float w0 = e0 * inv_area;
						float w1 = e1 * inv_area;
						float w2 = 1.0f - w0 - w1;
						float iw = w0 * iw0 + w1 * iw1 + w2 * iw2;
						size_t idx = row_off + (size_t)px;
						if (iw > s_fb_depth[idx])
						{
							float lr = w0 * c0.r + w1 * c1.r + w2 * c2.r;
							float lg = w0 * c0.g + w1 * c1.g + w2 * c2.g;
							float lb = w0 * c0.b + w1 * c1.b + w2 * c2.b;
							float out_r = lr, out_g = lg, out_b = lb;
							size_t po = idx * 4u;
							s_fb_depth[idx] = iw;
							if (has_tex)
							{
								float inv_iw = 1.0f / iw;
								float tu = (w0 * uw0 + w1 * uw1 + w2 * uw2) * inv_iw;
								float tv = (w0 * vw0 + w1 * vw1 + w2 * vw2) * inv_iw;
								float tr, tg, tb;
								sample_tex_bilinear(tex_rgba, tex_w, tex_h, tu, tv, &tr, &tg, &tb);
								out_r = tr * lr;
								out_g = tg * lg;
								out_b = tb * lb;
							}
							if (is_vis)
							{
								float cnx = w0 * p0->cnx + w1 * p1->cnx + w2 * p2->cnx;
								float cnz = w0 * p0->cnz + w1 * p1->cnz + w2 * p2->cnz;
								float fr = 1.0f - clamp01(fabsf(cnz));
								float fresnel = fr * fr * 0.55f;
								float sheen = 0.5f + 0.5f * sinf(s_yaw * 2.0f + cnx * 2.6f);
								float gl = fresnel * (0.45f + 0.55f * sheen);
								out_r += gl * (0.35f + 0.65f * vis_rgb[0]);
								out_g += gl * (0.35f + 0.65f * vis_rgb[1]);
								out_b += gl * (0.35f + 0.65f * vis_rgb[2]);
							}
							s_fb_rgba[po + 0] = (unsigned char)(clamp01(out_r) * 255.0f + 0.5f);
							s_fb_rgba[po + 1] = (unsigned char)(clamp01(out_g) * 255.0f + 0.5f);
							s_fb_rgba[po + 2] = (unsigned char)(clamp01(out_b) * 255.0f + 0.5f);
							s_fb_rgba[po + 3] = 255;
						}
					}
					e0 += e0_dx;
					e1 += e1_dx;
					e2 += e2_dx;
				}
			}
		}

		SDL_UpdateTexture(s_fb_tex, NULL, s_fb_rgba, s_fb_w * 4);

		memset(&prev_clip, 0, sizeof(prev_clip));
		if (SDL_RenderClipEnabled(art->renderer) && SDL_GetRenderClipRect(art->renderer, &prev_clip))
			had_clip = (prev_clip.w > 0 && prev_clip.h > 0) ? 1 : 0;

		clip.x = (int)(rx + 2.0f);
		clip.y = (int)(ry + 2.0f);
		clip.w = (int)(rw - 4.0f);
		clip.h = (int)(rh - 4.0f);
		if (clip.w > 0 && clip.h > 0)
		{
			SDL_FRect dst = { rx, ry, rw, rh };
			SDL_SetRenderClipRect(art->renderer, &clip);
			SDL_RenderTexture(art->renderer, s_fb_tex, NULL, &dst);

			/* Subtle orbiting armor FX accents around the projected helmet/shoulders */
			if (fxd && armor_fx > 0)
			{
				float z_top = (local_copy.max_z - local_copy.cz) * 0.88f;
				float vy_top = -z_top * cp;
				float vz_top = -z_top * sp;
				float pt_top = cam_d / (cam_d - vz_top > 0.25f ? cam_d - vz_top : 0.25f);
				float hy = screen_cy + vy_top * scale * pt_top;
				float hr = rw * 0.14f * s_zoom;
				int k;
				draw_ellipse_ring(art->renderer, screen_cx, hy, hr, hr * 0.30f, 24, fxd->hi_r, fxd->hi_g, fxd->hi_b, 145, 0);
				for (k = 0; k < 3; k++)
				{
					float ang = s_yaw * 1.8f + (float)k * 2.094395f;
					float fx_x = screen_cx + cosf(ang) * hr;
					float fx_y = hy + sinf(ang) * hr * 0.30f;
					float dr = 4.5f * s;
					fs_art_draw_rounded_box(art, fx_x - dr, fx_y - dr, dr * 2.0f, dr * 2.0f, dr, fxd->hi_r, fxd->hi_g, fxd->hi_b, 215);
				}
			}

			SDL_SetRenderClipRect(art->renderer, had_clip ? &prev_clip : NULL);
		}
	}

	{
		int bpx = (int)(11.0f * s + 0.5f);
		if (bpx < 11) bpx = 11;
		fs_art_draw_text(art, FS_FONT_BOLD, is_elite ? "3D  //  SANGHEILI ELITE" : "3D  //  SPARTAN-II",
			rx + 10.0f * s, ry + 8.0f * s, bpx, T->pri_r, T->pri_g, T->pri_b, 235, rw - 20.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, "DRAG TO ROTATE  |  SCROLL ZOOM",
			rx + 10.0f * s, ry + rh - 20.0f * s, bpx, T->mut_r, T->mut_g, T->mut_b, 210, rw - 20.0f * s);
	}
	return 1;
}

int fs_model3d_get_state(int is_elite, int preset)
{
	int slot = is_elite ? ((preset >= 2) ? M3D_SLOT_ELITE_ARMORED : M3D_SLOT_ELITE_BASE) : M3D_SLOT_SPARTAN;
	int st = M3D_STATE_UNAVAILABLE;
	ensure_loader_started();
#ifdef _WIN32
	if (!s_lock_init)
		return M3D_STATE_UNAVAILABLE;
	EnterCriticalSection(&s_lock);
	st = s_states[slot];
	if (st != M3D_STATE_READY && is_elite && slot == M3D_SLOT_ELITE_ARMORED && s_states[M3D_SLOT_ELITE_BASE] == M3D_STATE_READY)
		st = M3D_STATE_READY;
	LeaveCriticalSection(&s_lock);
#else
	(void)slot;
#endif
	return st;
}

static void m3d_cleanup_old_previews(const char *armor_dir, const char *keep_name)
{
#ifdef _WIN32
	char pat[640], full[660];
	WIN32_FIND_DATAA fd;
	HANDLE hf;
	snprintf(pat, sizeof(pat), "%s\\m3d_*.png", armor_dir);
	hf = FindFirstFileA(pat, &fd);
	if (hf == INVALID_HANDLE_VALUE)
		return;
	do
	{
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		if (keep_name && _stricmp(fd.cFileName, keep_name) == 0)
			continue;
		snprintf(full, sizeof(full), "%s\\%s", armor_dir, fd.cFileName);
		remove(full);
	} while (FindNextFileA(hf, &fd));
	FindClose(hf);
#else
	(void)armor_dir; (void)keep_name;
#endif
}

int fs_model3d_render_preview_png(
	const char *game_slug,
	int is_elite, int preset,
	unsigned char pr, unsigned char pg, unsigned char pb,
	unsigned char sr, unsigned char sg, unsigned char sb,
	unsigned char vr, unsigned char vg, unsigned char vb,
	int visor_style, int armor_skin,
	float yaw_deg,
	char *out_path, size_t out_cap)
{
	int slot = is_elite ? ((preset >= 2) ? M3D_SLOT_ELITE_ARMORED : M3D_SLOT_ELITE_BASE) : M3D_SLOT_SPARTAN;
	struct m3d_mesh local_copy;
	int st = M3D_STATE_UNAVAILABLE;
	char root[512], armor_dir[600], fname[128], full[680];
	const int W = 300, H = 400;
	int yaw_i;
	unsigned int key_p, key_s, key_v;
	unsigned char *rgba = NULL;
	float *depth = NULL;
	struct m3d_proj_vert *pv = NULL;
	float pri_rgb[3], sec_rgb[3], vis_rgb[3];
	const struct fs_visor_style_desc *vsd;
	unsigned char *baked[M3D_MAX_SHADERS];
	int bw[M3D_MAX_SHADERS], bh[M3D_MAX_SHADERS];
	int i, y, x, si, ok = 0;

	if (!game_slug || !game_slug[0] || !out_path || out_cap == 0)
		return 0;
	ensure_loader_started();
	memset(&local_copy, 0, sizeof(local_copy));
	memset(baked, 0, sizeof(baked));
	memset(bw, 0, sizeof(bw));
	memset(bh, 0, sizeof(bh));

#ifdef _WIN32
	if (!s_lock_init)
		return 0;
	EnterCriticalSection(&s_lock);
	st = s_states[slot];
	if (st != M3D_STATE_READY && is_elite && slot == M3D_SLOT_ELITE_ARMORED && s_states[M3D_SLOT_ELITE_BASE] == M3D_STATE_READY)
	{
		slot = M3D_SLOT_ELITE_BASE;
		st = M3D_STATE_READY;
	}
	if (st == M3D_STATE_READY)
		local_copy = s_meshes[slot];
	LeaveCriticalSection(&s_lock);
#endif
	if (st != M3D_STATE_READY || !local_copy.verts || local_copy.tri_count <= 0)
		return 0;

	yaw_i = ((int)floorf(yaw_deg + 0.5f)) % 360;
	if (yaw_i < 0) yaw_i += 360;
	vsd = (visor_style > 0) ? fs_cosmetics_visor_get(visor_style) : NULL;
	if (vsd) { vr = vsd->hi_r; vg = vsd->hi_g; vb = vsd->hi_b; }
	key_p = ((unsigned int)pr << 16) | ((unsigned int)pg << 8) | (unsigned int)pb;
	key_s = ((unsigned int)sr << 16) | ((unsigned int)sg << 8) | (unsigned int)sb;
	key_v = ((unsigned int)vr << 16) | ((unsigned int)vg << 8) | (unsigned int)vb;

	if (!fs_game_assets_get_root(root, sizeof(root)))
		return 0;
	snprintf(armor_dir, sizeof(armor_dir), "%s\\%s\\armor", root, game_slug);
	fs_plat_ensure_dir_recursive(armor_dir);
	snprintf(fname, sizeof(fname), "m3d_%d_%06X_%06X_%06X_%d_%d_%d.png",
		slot, key_p, key_s, key_v, visor_style, armor_skin, yaw_i);
	snprintf(full, sizeof(full), "%s\\%s", armor_dir, fname);
	if (fs_plat_file_exists(full))
	{
		snprintf(out_path, out_cap, "%s", full);
		m3d_norm_slashes(out_path);
		return 1;
	}

	rgba = (unsigned char *)malloc((size_t)W * (size_t)H * 4u);
	depth = (float *)calloc((size_t)W * (size_t)H, sizeof(float));
	pv = (struct m3d_proj_vert *)malloc((size_t)local_copy.vert_count * sizeof(*pv));
	if (!rgba || !depth || !pv)
	{
		free(rgba);
		free(depth);
		free(pv);
		return 0;
	}

	/* Dark radial studio backdrop + subtle holographic pedestal ellipse */
	for (y = 0; y < H; y++)
	{
		float ny = ((float)y / (float)(H - 1)) - 0.48f;
		for (x = 0; x < W; x++)
		{
			float nx = ((float)x / (float)(W - 1)) - 0.5f;
			float dist = sqrtf(nx * nx * 2.2f + ny * ny * 1.4f);
			float g = 1.0f - clamp01(dist);
			float ped_dx = nx / 0.30f;
			float ped_dy = (((float)y - (float)(H - 36)) / 18.0f);
			float ped = ped_dx * ped_dx + ped_dy * ped_dy;
			float rr = 14.0f + 26.0f * g;
			float gg = 19.0f + 34.0f * g;
			float bb = 26.0f + 46.0f * g;
			size_t oi = ((size_t)y * (size_t)W + (size_t)x) * 4u;
			if (ped < 1.0f)
			{
				float rim = (ped > 0.72f) ? (1.0f - fabsf(ped - 0.86f) / 0.14f) : 0.0f;
				rr += 12.0f * (1.0f - ped) + 34.0f * clamp01(rim);
				gg += 24.0f * (1.0f - ped) + 74.0f * clamp01(rim);
				bb += 38.0f * (1.0f - ped) + 115.0f * clamp01(rim);
			}
			rgba[oi + 0] = (unsigned char)(rr > 255.0f ? 255.0f : rr);
			rgba[oi + 1] = (unsigned char)(gg > 255.0f ? 255.0f : gg);
			rgba[oi + 2] = (unsigned char)(bb > 255.0f ? 255.0f : bb);
			rgba[oi + 3] = 255u;
		}
	}

	pri_rgb[0] = (float)pr / 255.0f; pri_rgb[1] = (float)pg / 255.0f; pri_rgb[2] = (float)pb / 255.0f;
	sec_rgb[0] = (float)sr / 255.0f; sec_rgb[1] = (float)sg / 255.0f; sec_rgb[2] = (float)sb / 255.0f;
	vis_rgb[0] = (float)vr / 255.0f; vis_rgb[1] = (float)vg / 255.0f; vis_rgb[2] = (float)vb / 255.0f;

	for (si = 0; si < local_copy.shader_count && si < M3D_MAX_SHADERS; si++)
	{
		const struct m3d_shader_tex *sht = &local_copy.shaders[si];
		int tw = sht->base.w, th = sht->base.h;
		const float *tint = (sht->mat == M3D_MAT_SECONDARY) ? sec_rgb : pri_rgb;
		unsigned char *tb;
		if (!sht->base.rgba || tw <= 0 || th <= 0)
			continue;
		tb = (unsigned char *)malloc((size_t)tw * (size_t)th * 4u);
		if (!tb)
			continue;
		for (y = 0; y < th; y++)
		{
			for (x = 0; x < tw; x++)
			{
				size_t o = ((size_t)y * (size_t)tw + (size_t)x) * 4u;
				float dr = (float)sht->base.rgba[o + 0] / 255.0f;
				float dg = (float)sht->base.rgba[o + 1] / 255.0f;
				float db = (float)sht->base.rgba[o + 2] / 255.0f;
				float spec = 0.0f, si_m = 0.0f, cc = 0.0f;
				float or_, og, ob;
				if (sht->multi.rgba && sht->multi.w > 0 && sht->multi.h > 0)
				{
					int mx = (x * sht->multi.w) / tw;
					int my = (y * sht->multi.h) / th;
					size_t mo = ((size_t)my * (size_t)sht->multi.w + (size_t)mx) * 4u;
					if (local_copy.is_xbox_multi)
					{
						spec = (float)sht->multi.rgba[mo + 0] / 255.0f;
						si_m = (float)sht->multi.rgba[mo + 1] / 255.0f;
						cc   = (float)sht->multi.rgba[mo + 2] / 255.0f;
					}
					else
					{
						spec = (float)sht->multi.rgba[mo + 2] / 255.0f;
						si_m = (float)sht->multi.rgba[mo + 1] / 255.0f;
						cc   = (float)sht->multi.rgba[mo + 3] / 255.0f;
					}
				}
				if (sht->mat == M3D_MAT_TEETH)
				{
					or_ = dr; og = dg; ob = db;
				}
				else if (sht->mat == M3D_MAT_VISOR)
				{
					float dmix = 0.35f + 0.65f * ((dr + dg + db) * 0.3333f);
					or_ = dmix * vis_rgb[0] + spec * 0.28f;
					og = dmix * vis_rgb[1] + spec * 0.26f;
					ob = dmix * vis_rgb[2] + spec * 0.24f;
				}
				else
				{
					or_ = dr * (1.0f + cc * (tint[0] * 1.18f - 1.0f)) + spec * 0.14f + si_m * vis_rgb[0] * 0.85f;
					og  = dg * (1.0f + cc * (tint[1] * 1.18f - 1.0f)) + spec * 0.14f + si_m * vis_rgb[1] * 0.85f;
					ob  = db * (1.0f + cc * (tint[2] * 1.18f - 1.0f)) + spec * 0.14f + si_m * vis_rgb[2] * 0.85f;
				}
				tb[o + 0] = (unsigned char)(clamp01(or_) * 255.0f + 0.5f);
				tb[o + 1] = (unsigned char)(clamp01(og) * 255.0f + 0.5f);
				tb[o + 2] = (unsigned char)(clamp01(ob) * 255.0f + 0.5f);
				tb[o + 3] = 255u;
			}
		}
		baked[si] = tb;
		bw[si] = tw;
		bh[si] = th;
	}

	{
		float yaw = (float)yaw_i * 0.0174532925f;
		float pitch = -0.08f;
		float cy = cosf(yaw), sy = sinf(yaw);
		float cp = cosf(pitch), sp = sinf(pitch);
		float model_h = local_copy.max_z - local_copy.min_z;
		float cam_d = 2.6f;
		float scale;
		float z_bot = local_copy.min_z - local_copy.cz;
		float vy_bot = -z_bot * cp;
		float vz_bot = -z_bot * sp;
		float persp_bot = cam_d / ((cam_d - vz_bot > 0.25f) ? (cam_d - vz_bot) : 0.25f);
		float foot_y = (float)(H - 36);
		float cx = (float)W * 0.5f;
		float cy_scr;

		if (model_h < 0.25f) model_h = 0.70f;
		scale = ((float)(H - 72) * 0.96f) / model_h;
		if (scale * (local_copy.radius * 1.38f) > (float)(W - 24) * 0.56f)
			scale = ((float)(W - 24) * 0.56f) / (local_copy.radius * 1.38f);
		cy_scr = foot_y - (vy_bot * scale * persp_bot);

		for (i = 0; i < local_copy.vert_count; i++)
		{
			const struct m3d_vert *v = &local_copy.verts[i];
			float vx = v->x - local_copy.cx;
			float vy = v->y - local_copy.cy;
			float vz = v->z - local_copy.cz;
			float x1 = vx * cy - vy * sy;
			float y1 = vx * sy + vy * cy;
			float vx0 = -y1;
			float vy0 = -vz;
			float vz0 = x1;
			float vyc = vy0 * cp - vz0 * sp;
			float vzc = vy0 * sp + vz0 * cp;
			float denom = cam_d - vzc;
			float iw, persp;
			float nx1 = v->nx * cy - v->ny * sy;
			float ny1 = v->nx * sy + v->ny * cy;
			if (denom < 0.25f) denom = 0.25f;
			iw = 1.0f / denom;
			persp = cam_d * iw;
			pv[i].sx = cx + vx0 * scale * persp;
			pv[i].sy = cy_scr + vyc * scale * persp;
			pv[i].vz = vzc;
			pv[i].iw = iw;
			pv[i].cnx = -ny1;
			pv[i].cny = (-v->nz) * cp - nx1 * sp;
			pv[i].cnz = (-v->nz) * sp + nx1 * cp;
			pv[i].u = v->u;
			pv[i].v = v->v;
		}

		for (i = 0; i < local_copy.tri_count; i++)
		{
			const struct m3d_tri *t = &local_copy.tris[i];
			const struct m3d_proj_vert *p0 = &pv[t->v0];
			const struct m3d_proj_vert *p1 = &pv[t->v1];
			const struct m3d_proj_vert *p2 = &pv[t->v2];
			float x0 = p0->sx, y0 = p0->sy;
			float x1 = p1->sx, y1 = p1->sy;
			float x2 = p2->sx, y2 = p2->sy;
			float area2 = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
			float inv_area, min_xf, max_xf, min_yf, max_yf;
			int min_x, max_x, min_y, max_y, py, px;
			int sh = (int)t->shader_idx;
			const unsigned char *trgb = (sh >= 0 && sh < M3D_MAX_SHADERS) ? baked[sh] : NULL;
			int tw = (sh >= 0 && sh < M3D_MAX_SHADERS) ? bw[sh] : 0;
			int th = (sh >= 0 && sh < M3D_MAX_SHADERS) ? bh[sh] : 0;
			int has_tex = (trgb && tw > 0 && th > 0) ? 1 : 0;
			int is_vis = (t->mat == M3D_MAT_VISOR) ? 1 : 0;
			float br = 1.0f, bg = 1.0f, bb = 1.0f;
			SDL_FColor c0, c1, c2;
			float iw0 = p0->iw, iw1 = p1->iw, iw2 = p2->iw;
			float uw0 = p0->u * iw0, uw1 = p1->u * iw1, uw2 = p2->u * iw2;
			float vw0 = p0->v * iw0, vw1 = p1->v * iw1, vw2 = p2->v * iw2;
			float e0_dx = y1 - y2, e1_dx = y2 - y0, e2_dx = y0 - y1;

			if (area2 >= -0.001f) continue;
			inv_area = 1.0f / area2;
			min_xf = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
			max_xf = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
			min_yf = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
			max_yf = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
			min_x = (int)floorf(min_xf); if (min_x < 0) min_x = 0;
			max_x = (int)ceilf(max_xf);  if (max_x >= W) max_x = W - 1;
			min_y = (int)floorf(min_yf); if (min_y < 0) min_y = 0;
			max_y = (int)ceilf(max_yf);  if (max_y >= H) max_y = H - 1;
			if (min_x > max_x || min_y > max_y) continue;
			if (!has_tex)
			{
				if (t->mat == M3D_MAT_VISOR) { br = vis_rgb[0]; bg = vis_rgb[1]; bb = vis_rgb[2]; }
				else if (t->mat == M3D_MAT_SECONDARY) { br = sec_rgb[0]; bg = sec_rgb[1]; bb = sec_rgb[2]; }
				else if (t->mat == M3D_MAT_TEETH) { br = 0.88f; bg = 0.86f; bb = 0.78f; }
				else { br = pri_rgb[0]; bg = pri_rgb[1]; bb = pri_rgb[2]; }
			}
			shade_vertex(p0, br, bg, bb, is_vis, has_tex, &c0);
			shade_vertex(p1, br, bg, bb, is_vis, has_tex, &c1);
			shade_vertex(p2, br, bg, bb, is_vis, has_tex, &c2);

			for (py = min_y; py <= max_y; py++)
			{
				float sy_p = (float)py + 0.5f;
				float sx_s = (float)min_x + 0.5f;
				float e0 = (x2 - x1) * (sy_p - y1) - (y2 - y1) * (sx_s - x1);
				float e1 = (x0 - x2) * (sy_p - y2) - (y0 - y2) * (sx_s - x2);
				float e2 = (x1 - x0) * (sy_p - y0) - (y1 - y0) * (sx_s - x0);
				size_t ro = (size_t)py * (size_t)W;
				for (px = min_x; px <= max_x; px++)
				{
					if (e0 <= 0.0f && e1 <= 0.0f && e2 <= 0.0f)
					{
						float w0 = e0 * inv_area;
						float w1 = e1 * inv_area;
						float w2 = 1.0f - w0 - w1;
						float iw = w0 * iw0 + w1 * iw1 + w2 * iw2;
						size_t idx = ro + (size_t)px;
						if (iw > depth[idx])
						{
							float lr = w0 * c0.r + w1 * c1.r + w2 * c2.r;
							float lg = w0 * c0.g + w1 * c1.g + w2 * c2.g;
							float lb = w0 * c0.b + w1 * c1.b + w2 * c2.b;
							float or_ = lr, og = lg, ob = lb;
							size_t po = idx * 4u;
							depth[idx] = iw;
							if (has_tex)
							{
								float inv_iw = 1.0f / iw;
								float tu = (w0 * uw0 + w1 * uw1 + w2 * uw2) * inv_iw;
								float tv = (w0 * vw0 + w1 * vw1 + w2 * vw2) * inv_iw;
								float tr, tg, tb;
								sample_tex_bilinear(trgb, tw, th, tu, tv, &tr, &tg, &tb);
								or_ = tr * lr;
								og = tg * lg;
								ob = tb * lb;
							}
							rgba[po + 0] = (unsigned char)(clamp01(or_) * 255.0f + 0.5f);
							rgba[po + 1] = (unsigned char)(clamp01(og) * 255.0f + 0.5f);
							rgba[po + 2] = (unsigned char)(clamp01(ob) * 255.0f + 0.5f);
							rgba[po + 3] = 255u;
						}
					}
					e0 += e0_dx; e1 += e1_dx; e2 += e2_dx;
				}
			}
		}
	}

	if (m3d_write_rgba_png(full, rgba, W, H))
	{
		m3d_cleanup_old_previews(armor_dir, fname);
		snprintf(out_path, out_cap, "%s", full);
		m3d_norm_slashes(out_path);
		ok = 1;
	}

	for (si = 0; si < M3D_MAX_SHADERS; si++)
		free(baked[si]);
	free(pv);
	free(depth);
	free(rgba);
	return ok;
}
