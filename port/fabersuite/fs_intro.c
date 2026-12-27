#include "fs_intro.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS_INTRO_DURATION_S   5.0f
#define FS_INTRO_FADEOUT_S    0.42f
#define FS_INTRO_REF_W        1920.0f
#define FS_INTRO_REF_H        1080.0f
#define FS_INTRO_FLOOR_V      0.675f
#define FS_INTRO_PI           3.14159265359f
#define FS_INTRO_TWO_PI       6.28318530718f

/* Exact v5 raytraced morph atlas & lockup constants from tools/generate_monolith_intro_assets.py */
#define FS_MORPH_T0           0.65f
#define FS_MORPH_T1           2.26f
#define FS_MORPH_COLS         5
#define FS_MORPH_ROWS         5
#define FS_MORPH_FRAMES       25
#define FS_EMBLEM_SPHERE_FRAC 0.285714f   /* (0.64 / 1.12) * 0.5 */
#define FS_EMBLEM_RING_RATIO  1.3515625f  /* 0.865 / 0.64 */
#define FS_EMBLEM_RING_ROLL   -0.418879f  /* -24 deg around Z */
#define FS_EMBLEM_RING_PITCH  -1.151917f  /* -66 deg around X */
#define FS_WM_VIS_U0          0.193750f
#define FS_WM_VIS_U1          0.806250f
#define FS_WM_VIS_VC          0.467187f

#define FS_RIB_SEGS           92

struct fs_intro_tf
{
	float dx, dy, dw, dh;
	float floor_y;
};

struct fs_vec3
{
	float x, y, z;
};

struct fs_mat3
{
	float m[9];
};

struct fs_rib_strip_run
{
	float x[FS_RIB_SEGS + 1], y[FS_RIB_SEGS + 1];
	float nx[FS_RIB_SEGS + 1], ny[FS_RIB_SEGS + 1];
	float w[FS_RIB_SEGS + 1], a[FS_RIB_SEGS + 1], df[FS_RIB_SEGS + 1];
	int count;
	int is_silver;
	float z_avg;
};

struct fs_rib_batch
{
	struct fs_rib_strip_run runs[24];
	int count;
};

static float clampf_01(float v)
{
	if (v < 0.0f) return 0.0f;
	if (v > 1.0f) return 1.0f;
	return v;
}

static float clampf_r(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static float lerpf(float a, float b, float t)
{
	return a + (b - a) * t;
}

static float inv_lerpf(float a, float b, float v)
{
	if (b - a <= 1e-6f) return v >= b ? 1.0f : 0.0f;
	return clampf_01((v - a) / (b - a));
}

static float ease_out_cubic(float x)
{
	float u = 1.0f - clampf_01(x);
	return 1.0f - u * u * u;
}

static float ease_in_out_cubic(float x)
{
	float u = clampf_01(x);
	if (u < 0.5f) return 4.0f * u * u * u;
	{
		float k = -2.0f * u + 2.0f;
		return 1.0f - (k * k * k) * 0.5f;
	}
}

static float ease_out_expo(float x)
{
	float u = clampf_01(x);
	if (u >= 1.0f) return 1.0f;
	return 1.0f - powf(2.0f, -10.0f * u);
}

static float ease_out_back(float x)
{
	float u = clampf_01(x);
	float c1 = 1.45f;
	float c3 = c1 + 1.0f;
	float m = u - 1.0f;
	return 1.0f + c3 * m * m * m + c1 * m * m;
}

static struct fs_mat3 mat3_rot_x(float a)
{
	struct fs_mat3 r;
	float c = cosf(a), s = sinf(a);
	r.m[0] = 1.0f; r.m[1] = 0.0f; r.m[2] = 0.0f;
	r.m[3] = 0.0f; r.m[4] = c;    r.m[5] = -s;
	r.m[6] = 0.0f; r.m[7] = s;    r.m[8] = c;
	return r;
}

static struct fs_mat3 mat3_rot_y(float a)
{
	struct fs_mat3 r;
	float c = cosf(a), s = sinf(a);
	r.m[0] = c;    r.m[1] = 0.0f; r.m[2] = s;
	r.m[3] = 0.0f; r.m[4] = 1.0f; r.m[5] = 0.0f;
	r.m[6] = -s;   r.m[7] = 0.0f; r.m[8] = c;
	return r;
}

static struct fs_mat3 mat3_rot_z(float a)
{
	struct fs_mat3 r;
	float c = cosf(a), s = sinf(a);
	r.m[0] = c;    r.m[1] = -s;   r.m[2] = 0.0f;
	r.m[3] = s;    r.m[4] = c;    r.m[5] = 0.0f;
	r.m[6] = 0.0f; r.m[7] = 0.0f; r.m[8] = 1.0f;
	return r;
}

static struct fs_mat3 mat3_mul(struct fs_mat3 a, struct fs_mat3 b)
{
	struct fs_mat3 o;
	int r, c;
	for (r = 0; r < 3; r++)
	{
		for (c = 0; c < 3; c++)
		{
			o.m[r * 3 + c] =
				a.m[r * 3 + 0] * b.m[0 * 3 + c] +
				a.m[r * 3 + 1] * b.m[1 * 3 + c] +
				a.m[r * 3 + 2] * b.m[2 * 3 + c];
		}
	}
	return o;
}

static struct fs_vec3 mat3_xf(const struct fs_mat3 *m, struct fs_vec3 v)
{
	struct fs_vec3 o;
	o.x = m->m[0] * v.x + m->m[1] * v.y + m->m[2] * v.z;
	o.y = m->m[3] * v.x + m->m[4] * v.y + m->m[5] * v.z;
	o.z = m->m[6] * v.x + m->m[7] * v.y + m->m[8] * v.z;
	return o;
}

static SDL_Texture *load_intro_tex(
	SDL_Renderer *ren, const char *suite_root, const char *filename,
	SDL_BlendMode blend, int *out_w, int *out_h)
{
	char paths[2][640];
	unsigned char *rgba = NULL;
	int w = 0, h = 0, i;
	SDL_Texture *tex;

	snprintf(paths[0], sizeof(paths[0]), "%s\\Suite\\HubAssets\\art\\%s", suite_root, filename);
	snprintf(paths[1], sizeof(paths[1]), "%s\\port\\fabersuite\\art\\%s", suite_root, filename);

	for (i = 0; i < 2; i++)
	{
		rgba = fs_art_load_image_rgba(paths[i], &w, &h);
		if (rgba && w > 0 && h > 0)
			break;
		if (rgba) { free(rgba); rgba = NULL; }
	}
	if (!rgba || w <= 0 || h <= 0)
		return NULL;

	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, rgba, w * 4);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
		SDL_SetTextureBlendMode(tex, blend);
		if (out_w) *out_w = w;
		if (out_h) *out_h = h;
	}
	free(rgba);
	return tex;
}

static SDL_Texture *build_radial_glow_tex(SDL_Renderer *ren)
{
	const int S = 128;
	unsigned char *pix = (unsigned char *)malloc((size_t)S * (size_t)S * 4);
	SDL_Texture *tex;
	int x, y;
	float c = (float)(S - 1) * 0.5f;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float dx = (float)x - c;
			float dy = (float)y - c;
			float d = sqrtf(dx * dx + dy * dy) / c;
			float a = d >= 1.0f ? 0.0f : (1.0f - d) * (1.0f - d);
			int idx = (y * S + x) * 4;
			pix[idx + 0] = 255;
			pix[idx + 1] = 255;
			pix[idx + 2] = 255;
			pix[idx + 3] = (unsigned char)(a * 255.0f);
		}
	}
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, S, S);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, S * 4);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_ADD);
	}
	free(pix);
	return tex;
}

static SDL_Texture *build_ground_shadow_tex(SDL_Renderer *ren)
{
	const int S = 128;
	unsigned char *pix = (unsigned char *)malloc((size_t)S * (size_t)S * 4);
	SDL_Texture *tex;
	int x, y;
	float c = (float)(S - 1) * 0.5f;
	if (!pix) return NULL;
	for (y = 0; y < S; y++)
	{
		for (x = 0; x < S; x++)
		{
			float dx = ((float)x - c) / c;
			float dy = ((float)y - c) / c;
			float d2 = dx * dx + dy * dy;
			float a = (d2 >= 1.0f) ? 0.0f : (expf(-d2 * 3.1f) - expf(-3.1f)) / (1.0f - expf(-3.1f));
			int idx = (y * S + x) * 4;
			if (a < 0.0f) a = 0.0f;
			pix[idx + 0] = 23;
			pix[idx + 1] = 33;
			pix[idx + 2] = 46;
			pix[idx + 3] = (unsigned char)(a * 255.0f);
		}
	}
	tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, S, S);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, S * 4);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
	}
	free(pix);
	return tex;
}

int fs_intro_init(struct fs_intro_state *st, SDL_Renderer *ren, const char *suite_root)
{
	if (!st || !ren || !suite_root || !suite_root[0])
		return 0;
	memset(st, 0, sizeof(*st));
	st->renderer = ren;

	st->bg_tex = load_intro_tex(ren, suite_root, "intro_studio_bg.jpg", SDL_BLENDMODE_BLEND, &st->bg_w, &st->bg_h);
	st->sphere_tex = load_intro_tex(ren, suite_root, "intro_sphere_pure.png", SDL_BLENDMODE_BLEND, NULL, NULL);
	st->morph_atlas_tex = load_intro_tex(ren, suite_root, "intro_morph_atlas.png", SDL_BLENDMODE_BLEND, &st->atlas_w, &st->atlas_h);
	st->emblem_tex = load_intro_tex(ren, suite_root, "intro_emblem.png", SDL_BLENDMODE_BLEND, &st->emblem_w, &st->emblem_h);
	st->wordmark_tex = load_intro_tex(ren, suite_root, "intro_wordmark.png", SDL_BLENDMODE_BLEND, &st->wm_w, &st->wm_h);
	st->glow_tex = build_radial_glow_tex(ren);
	st->shadow_tex = build_ground_shadow_tex(ren);

	if (!st->bg_tex || !st->sphere_tex || !st->morph_atlas_tex ||
		!st->emblem_tex || !st->wordmark_tex ||
		!st->glow_tex || !st->shadow_tex)
	{
		fs_intro_shutdown(st);
		return 0;
	}

	st->active = 1;
	st->last_tick_ms = (unsigned long)SDL_GetTicks();
	snprintf(st->status_text, sizeof(st->status_text), "INITIALIZING FABERONLINE...");
	return 1;
}

void fs_intro_shutdown(struct fs_intro_state *st)
{
	if (!st) return;
	if (st->bg_tex) { SDL_DestroyTexture(st->bg_tex); st->bg_tex = NULL; }
	if (st->sphere_tex) { SDL_DestroyTexture(st->sphere_tex); st->sphere_tex = NULL; }
	if (st->morph_atlas_tex) { SDL_DestroyTexture(st->morph_atlas_tex); st->morph_atlas_tex = NULL; }
	if (st->emblem_tex) { SDL_DestroyTexture(st->emblem_tex); st->emblem_tex = NULL; }
	if (st->wordmark_tex) { SDL_DestroyTexture(st->wordmark_tex); st->wordmark_tex = NULL; }
	if (st->glow_tex) { SDL_DestroyTexture(st->glow_tex); st->glow_tex = NULL; }
	if (st->shadow_tex) { SDL_DestroyTexture(st->shadow_tex); st->shadow_tex = NULL; }
	st->active = 0;
	st->exiting = 0;
}

void fs_intro_set_progress(struct fs_intro_state *st, int stage, const char *msg, int done)
{
	if (!st) return;
	st->bg_load_stage = stage;
	st->bg_load_done = done ? 1 : 0;
	if (msg && msg[0])
		snprintf(st->status_text, sizeof(st->status_text), "%s", msg);
}

void fs_intro_request_skip(struct fs_intro_state *st)
{
	if (!st || !st->active) return;
	st->skip_requested = 1;
}

int fs_intro_tick(struct fs_intro_state *st, unsigned long now_ms)
{
	float dt;
	if (!st || !st->active) return 0;
	if (st->preview_mode) return 1;

	if (st->last_tick_ms == 0) st->last_tick_ms = now_ms;
	dt = (float)(now_ms - st->last_tick_ms) * 0.001f;
	st->last_tick_ms = now_ms;
	if (dt < 0.0f) dt = 0.0f;
	if (dt > 0.05f) dt = 0.05f;

	if (!st->exiting)
	{
		st->elapsed_s += dt;
		if ((st->elapsed_s >= FS_INTRO_DURATION_S || st->skip_requested) && st->bg_load_done)
		{
			st->exiting = 1;
			st->fade_out_t = 0.0f;
		}
	}
	else
	{
		st->fade_out_t += dt / FS_INTRO_FADEOUT_S;
		if (st->fade_out_t >= 1.0f)
		{
			st->fade_out_t = 1.0f;
			st->active = 0;
		}
	}
	return st->active;
}

static void draw_glow(
	SDL_Renderer *ren, SDL_Texture *glow_tex,
	float cx, float cy, float rx, float ry,
	float r, float g, float b, float a)
{
	SDL_FRect dst;
	if (!glow_tex || a <= 0.004f || rx <= 0.5f || ry <= 0.5f) return;
	SDL_SetTextureColorMod(glow_tex,
		(Uint8)clampf_r(r * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(g * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(b * 255.0f, 0.0f, 255.0f));
	SDL_SetTextureAlphaMod(glow_tex, (Uint8)clampf_r(a * 255.0f, 0.0f, 255.0f));
	dst.x = cx - rx;
	dst.y = cy - ry;
	dst.w = rx * 2.0f;
	dst.h = ry * 2.0f;
	SDL_RenderTexture(ren, glow_tex, NULL, &dst);
}

static void draw_tinted_ellipse(
	SDL_Renderer *ren, SDL_Texture *shadow_tex,
	float cx, float cy, float rx, float ry,
	float r, float g, float b, float a)
{
	SDL_FRect dst;
	if (!shadow_tex || a <= 0.004f || rx <= 0.5f || ry <= 0.5f) return;
	SDL_SetTextureColorMod(shadow_tex,
		(Uint8)clampf_r(r * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(g * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(b * 255.0f, 0.0f, 255.0f));
	SDL_SetTextureAlphaMod(shadow_tex, (Uint8)clampf_r(a * 255.0f, 0.0f, 255.0f));
	dst.x = cx - rx;
	dst.y = cy - ry;
	dst.w = rx * 2.0f;
	dst.h = ry * 2.0f;
	SDL_RenderTexture(ren, shadow_tex, NULL, &dst);
	SDL_SetTextureColorMod(shadow_tex, 255, 255, 255);
}

static void draw_fill_blend(
	SDL_Renderer *ren, SDL_BlendMode mode,
	float x, float y, float w, float h,
	float r, float g, float b, float a)
{
	SDL_FRect rc;
	if (a <= 0.003f || w <= 0.0f || h <= 0.0f) return;
	SDL_SetRenderDrawBlendMode(ren, mode);
	SDL_SetRenderDrawColor(ren,
		(Uint8)clampf_r(r * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(g * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(b * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(a * 255.0f, 0.0f, 255.0f));
	rc.x = x; rc.y = y; rc.w = w; rc.h = h;
	SDL_RenderFillRect(ren, &rc);
}

static void compute_bg_tf(float win_w, float win_h, float t, struct fs_intro_tf *tf)
{
	float push = ease_out_cubic(inv_lerpf(0.0f, 2.8f, t));
	float breath = (t > 2.8f) ? sinf((t - 2.8f) * 0.55f) * 0.004f : 0.0f;
	float scale_cam = lerpf(1.06f, 1.005f, push) + breath;
	float aspect_bg = FS_INTRO_REF_W / FS_INTRO_REF_H;
	float aspect_win = (win_h > 1.0f) ? (win_w / win_h) : aspect_bg;
	float base_w, base_h;
	if (aspect_win >= aspect_bg)
	{
		base_w = win_w;
		base_h = win_w / aspect_bg;
	}
	else
	{
		base_h = win_h;
		base_w = win_h * aspect_bg;
	}
	tf->dw = base_w * scale_cam;
	tf->dh = base_h * scale_cam;
	tf->dx = (win_w - tf->dw) * 0.5f;
	tf->dy = (win_h - tf->dh) * 0.5f;
	tf->floor_y = tf->dy + tf->dh * FS_INTRO_FLOOR_V;
}

static void draw_ellipse_ring(
	SDL_Renderer *ren, SDL_BlendMode blend,
	float cx, float cy, float rx, float ry,
	float thick, int segs,
	float r, float g, float b, float a)
{
	SDL_Vertex verts[130];
	int indices[128 * 6];
	int i, idx_c = 0;
	SDL_FColor col_in, col_out;
	if (a <= 0.004f || segs < 8 || rx <= 1.0f || ry <= 1.0f) return;
	if (segs > 64) segs = 64;

	col_in.r = r; col_in.g = g; col_in.b = b; col_in.a = clampf_01(a);
	col_out.r = r; col_out.g = g; col_out.b = b; col_out.a = 0.0f;

	for (i = 0; i <= segs; i++)
	{
		float ang = ((float)i / (float)segs) * FS_INTRO_TWO_PI;
		float ca = cosf(ang), sa = sinf(ang);
		float irx = rx - thick * 0.5f, iry = ry - thick * 0.5f;
		float orx = rx + thick * 0.5f, ory = ry + thick * 0.5f;
		if (irx < 0.0f) irx = 0.0f;
		if (iry < 0.0f) iry = 0.0f;

		verts[i * 2 + 0].position.x = cx + orx * ca;
		verts[i * 2 + 0].position.y = cy + ory * sa;
		verts[i * 2 + 0].color = col_in;
		verts[i * 2 + 0].tex_coord.x = 0.0f; verts[i * 2 + 0].tex_coord.y = 0.0f;

		verts[i * 2 + 1].position.x = cx + irx * ca;
		verts[i * 2 + 1].position.y = cy + iry * sa;
		verts[i * 2 + 1].color = col_out;
		verts[i * 2 + 1].tex_coord.x = 0.0f; verts[i * 2 + 1].tex_coord.y = 0.0f;
	}
	for (i = 0; i < segs; i++)
	{
		int a0 = i * 2, a1 = i * 2 + 1, b0 = (i + 1) * 2, b1 = (i + 1) * 2 + 1;
		indices[idx_c++] = a0; indices[idx_c++] = b0; indices[idx_c++] = a1;
		indices[idx_c++] = a1; indices[idx_c++] = b0; indices[idx_c++] = b1;
	}
	SDL_SetRenderDrawBlendMode(ren, blend);
	SDL_RenderGeometry(ren, NULL, verts, (segs + 1) * 2, indices, idx_c);
}

static void draw_soft_floor_ring(
	SDL_Renderer *ren, SDL_BlendMode blend,
	float cx, float cy, float rx, float ry,
	float half_thick, int segs,
	float r, float g, float b, float a)
{
	draw_ellipse_ring(ren, blend, cx, cy, rx, ry, half_thick, segs, r, g, b, a);
	draw_ellipse_ring(ren, blend, cx, cy, rx + half_thick * 0.5f, ry + half_thick * 0.5f, -half_thick, segs, r, g, b, a * 0.72f);
}

static int cmp_rib_run(const void *pa, const void *pb)
{
	const struct fs_rib_strip_run *a = (const struct fs_rib_strip_run *)pa;
	const struct fs_rib_strip_run *b = (const struct fs_rib_strip_run *)pb;
	if (a->z_avg < b->z_avg) return -1;
	if (a->z_avg > b->z_avg) return 1;
	return 0;
}

static void build_x360_ribbons(
	struct fs_rib_batch *batch,
	float cx, float cy, float sphere_r,
	float t, float alpha_mul, int pass_front)
{
	struct rib_cfg
	{
		int is_silver;
		float r0, r_end, roll0, pitch0, yaw_rate, ph0, spd, arc_len, hel0, w_frac, a_base;
	};
	static const struct rib_cfg k_ribs[3] = {
		{ 0, 2.15f, FS_EMBLEM_RING_RATIO,  0.82f, -0.78f,  0.55f, 0.00f, 4.40f, 4.30f,  0.42f, 0.225f, 0.96f },
		{ 0, 1.90f, FS_EMBLEM_RING_RATIO, -0.98f, -1.16f, -0.45f, 3.14159265f, 3.90f, 3.75f, -0.36f, 0.165f, 0.90f },
		{ 1, 2.28f, 1.62f,                 0.34f, -0.48f,  0.65f, 2.10f, 3.50f, 3.50f,  0.26f, 0.155f, 0.88f }
	};
	const float cam_z = 3.55f;
	float conv = ease_in_out_cubic(inv_lerpf(1.05f, 2.26f, t));
	float sil_fade = 1.0f - ease_in_out_cubic(inv_lerpf(1.75f, 2.30f, t));
	float fade_in = ease_out_cubic(inv_lerpf(0.05f, 0.42f, t));
	float fade_out = 1.0f - ease_out_cubic(inv_lerpf(2.14f, 2.48f, t));
	float life = fade_in * fade_out * alpha_mul;
	float spin_boost = ease_in_out_cubic(inv_lerpf(0.80f, 2.26f, t)) * 1.6f;
	int s_idx;

	batch->count = 0;
	if (life <= 0.008f) return;

	for (s_idx = 0; s_idx < 3; s_idx++)
	{
		const struct rib_cfg *rc = &k_ribs[s_idx];
		float a_stream = life * rc->a_base * (rc->is_silver ? sil_fade : 1.0f);
		float roll, pitch, yaw, r_mul, hel_amp, head_ang;
		struct fs_mat3 rmat;
		float px[FS_RIB_SEGS + 1], py[FS_RIB_SEGS + 1], pz[FS_RIB_SEGS + 1];
		float vnx[FS_RIB_SEGS + 1], vny[FS_RIB_SEGS + 1];
		float pw[FS_RIB_SEGS + 1], pa[FS_RIB_SEGS + 1], pdf[FS_RIB_SEGS + 1];
		int i, run_start;

		if (a_stream <= 0.015f) continue;

		roll = lerpf(rc->roll0, FS_EMBLEM_RING_ROLL, conv);
		pitch = lerpf(rc->pitch0, FS_EMBLEM_RING_PITCH, conv);
		yaw = rc->yaw_rate * t * (1.0f - conv);
		r_mul = lerpf(rc->r0, rc->r_end, conv);
		hel_amp = rc->hel0 * (1.0f - conv);
		head_ang = rc->ph0 + t * rc->spd + spin_boost;
		rmat = mat3_mul(mat3_rot_z(roll), mat3_mul(mat3_rot_x(pitch), mat3_rot_y(yaw)));

		for (i = 0; i <= FS_RIB_SEGS; i++)
		{
			float u = (float)i / (float)FS_RIB_SEGS;
			float ang = head_ang - (1.0f - u) * rc->arc_len;
			float rr = r_mul * (1.0f + 0.12f * (1.0f - u) * (1.0f - conv));
			struct fs_vec3 lv, wv;
			float persp, taper;
			lv.x = cosf(ang) * rr;
			lv.y = sinf(ang) * rr;
			lv.z = sinf(ang * 1.15f + (float)s_idx * 1.8f) * hel_amp;
			wv = mat3_xf(&rmat, lv);
			persp = cam_z / ((cam_z - wv.z > 0.90f) ? (cam_z - wv.z) : 0.90f);
			px[i] = cx + wv.x * sphere_r * persp;
			py[i] = cy - wv.y * sphere_r * persp;
			pz[i] = wv.z;
			taper = sinf(powf(u, 0.72f) * FS_INTRO_PI);
			pw[i] = sphere_r * rc->w_frac * persp * (0.04f + 0.96f * taper);
			pdf[i] = clampf_01((wv.z / ((r_mul > 1.0f) ? r_mul : 1.0f) + 1.0f) * 0.5f);
			pa[i] = a_stream * (0.08f + 0.92f * powf(u, 0.50f));
		}

		/* Smooth shared vertex normals eliminate EVERY segment seam/tick! */
		for (i = 0; i <= FS_RIB_SEGS; i++)
		{
			int i0 = (i > 0) ? (i - 1) : 0;
			int i1 = (i < FS_RIB_SEGS) ? (i + 1) : FS_RIB_SEGS;
			float tx = px[i1] - px[i0];
			float ty = py[i1] - py[i0];
			float tl = sqrtf(tx * tx + ty * ty);
			if (tl < 1e-4f) { vnx[i] = 0.0f; vny[i] = 1.0f; }
			else { vnx[i] = -ty / tl; vny[i] = tx / tl; }
		}

		/* Split ribbon into contiguous front (z >= 0) or back (z < 0) triangle-strip runs */
		run_start = -1;
		for (i = 0; i <= FS_RIB_SEGS; i++)
		{
			int match = pass_front ? (pz[i] >= 0.0f) : (pz[i] < 0.0f);
			if (match && run_start < 0)
				run_start = i;
			if ((!match || i == FS_RIB_SEGS) && run_start >= 0)
			{
				int run_end = match ? i : (i - 1);
				/* Extend by 1 vertex when possible so front/back seam overlaps cleanly */
				int s0 = (run_start > 0) ? (run_start - 1) : run_start;
				int s1 = (!match && run_end < FS_RIB_SEGS) ? (run_end + 1) : run_end;
				if (s1 > s0 && batch->count < 24)
				{
					struct fs_rib_strip_run *sr = &batch->runs[batch->count++];
					float z_sum = 0.0f;
					int k, n = 0;
					sr->is_silver = rc->is_silver;
					for (k = s0; k <= s1; k++)
					{
						sr->x[n] = px[k]; sr->y[n] = py[k];
						sr->nx[n] = vnx[k]; sr->ny[n] = vny[k];
						sr->w[n] = pw[k]; sr->a[n] = pa[k]; sr->df[n] = pdf[k];
						z_sum += pz[k];
						n++;
					}
					sr->count = n;
					sr->z_avg = z_sum / (float)n;
				}
				run_start = -1;
			}
		}
	}
}

static void draw_ribbon_band_strip(
	SDL_Renderer *ren, const struct fs_rib_strip_run *sr,
	float lo_mul, float hi_mul,
	float r0, float g0, float b0,
	float dr, float dg, float db,
	float a_mul)
{
	SDL_Vertex verts[(FS_RIB_SEGS + 1) * 2];
	int idxs[FS_RIB_SEGS * 6];
	int i, ni = 0;

	if (sr->count < 2) return;
	for (i = 0; i < sr->count; i++)
	{
		float d = sr->df[i];
		float r = clampf_01(r0 + dr * d);
		float g = clampf_01(g0 + dg * d);
		float b = clampf_01(b0 + db * d);
		float a = clampf_01(sr->a[i] * a_mul);
		float lo = sr->w[i] * lo_mul;
		float hi = sr->w[i] * hi_mul;

		verts[i * 2 + 0].position.x = sr->x[i] + sr->nx[i] * lo;
		verts[i * 2 + 0].position.y = sr->y[i] + sr->ny[i] * lo;
		verts[i * 2 + 0].color.r = r; verts[i * 2 + 0].color.g = g; verts[i * 2 + 0].color.b = b; verts[i * 2 + 0].color.a = a;
		verts[i * 2 + 0].tex_coord.x = 0.0f; verts[i * 2 + 0].tex_coord.y = 0.0f;

		verts[i * 2 + 1].position.x = sr->x[i] + sr->nx[i] * hi;
		verts[i * 2 + 1].position.y = sr->y[i] + sr->ny[i] * hi;
		verts[i * 2 + 1].color.r = r; verts[i * 2 + 1].color.g = g; verts[i * 2 + 1].color.b = b; verts[i * 2 + 1].color.a = a;
		verts[i * 2 + 1].tex_coord.x = 0.0f; verts[i * 2 + 1].tex_coord.y = 0.0f;
	}
	for (i = 0; i < sr->count - 1; i++)
	{
		int v0 = i * 2, v1 = i * 2 + 1, v2 = (i + 1) * 2, v3 = (i + 1) * 2 + 1;
		idxs[ni++] = v0; idxs[ni++] = v2; idxs[ni++] = v1;
		idxs[ni++] = v1; idxs[ni++] = v2; idxs[ni++] = v3;
	}
	SDL_RenderGeometry(ren, NULL, verts, sr->count * 2, idxs, ni);
}

static void flush_rib_batch(SDL_Renderer *ren, struct fs_rib_batch *batch)
{
	int i;
	if (batch->count <= 0) return;
	qsort(batch->runs, (size_t)batch->count, sizeof(batch->runs[0]), cmp_rib_run);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

	for (i = 0; i < batch->count; i++)
	{
		const struct fs_rib_strip_run *sr = &batch->runs[i];
		if (!sr->is_silver)
		{
			/* Seamless 5-band glossy Xbox 360 emerald acrylic ribbon */
			draw_ribbon_band_strip(ren, sr, -1.06f, 1.06f, 0.055f, 0.447f, 0.180f, 0.0f, 0.0f, 0.0f, 0.44f);
			draw_ribbon_band_strip(ren, sr, -0.92f, 0.92f, 0.039f, 0.376f, 0.149f, 0.0f, 0.0f, 0.0f, 0.92f);
			draw_ribbon_band_strip(ren, sr, -0.78f, 0.78f, 0.071f, 0.596f, 0.227f, 0.102f, 0.251f, 0.149f, 1.00f);
			draw_ribbon_band_strip(ren, sr, -0.44f, 0.54f, 0.306f, 0.886f, 0.384f, 0.180f, 0.102f, 0.165f, 0.92f);
			draw_ribbon_band_strip(ren, sr,  0.14f, 0.48f, 0.910f, 1.000f, 0.933f, 0.0f, 0.0f, 0.0f, 0.74f);
		}
		else
		{
			/* Seamless 5-band brushed pearl-silver studio ribbon */
			draw_ribbon_band_strip(ren, sr, -1.06f, 1.06f, 0.376f, 0.439f, 0.502f, 0.0f, 0.0f, 0.0f, 0.38f);
			draw_ribbon_band_strip(ren, sr, -0.92f, 0.92f, 0.306f, 0.369f, 0.439f, 0.0f, 0.0f, 0.0f, 0.86f);
			draw_ribbon_band_strip(ren, sr, -0.78f, 0.78f, 0.557f, 0.612f, 0.675f, 0.235f, 0.227f, 0.212f, 1.00f);
			draw_ribbon_band_strip(ren, sr, -0.44f, 0.54f, 0.808f, 0.855f, 0.902f, 0.149f, 0.118f, 0.086f, 0.94f);
			draw_ribbon_band_strip(ren, sr,  0.14f, 0.48f, 0.988f, 0.996f, 1.000f, 0.0f, 0.0f, 0.0f, 0.82f);
		}
	}
}

static void draw_reflected_tex_sub(
	SDL_Renderer *ren, SDL_Texture *tex,
	float dst_x, float dst_y, float dst_w, float dst_h,
	float src_u0, float src_u1, float src_v0, float src_v1,
	float floor_y, float top_alpha)
{
	SDL_Vertex v[4];
	int idx[6] = { 0, 1, 2, 2, 1, 3 };
	float ref_top = floor_y + (floor_y - (dst_y + dst_h)) * 0.34f;
	float ref_bot = ref_top + dst_h * 0.50f;
	if (!tex || top_alpha <= 0.005f || dst_w <= 1.0f || dst_h <= 1.0f) return;

	v[0].position.x = dst_x;         v[0].position.y = ref_top;
	v[0].tex_coord.x = src_u0;       v[0].tex_coord.y = src_v1;
	v[0].color.r = 1.0f; v[0].color.g = 1.0f; v[0].color.b = 1.0f; v[0].color.a = clampf_01(top_alpha);

	v[1].position.x = dst_x + dst_w; v[1].position.y = ref_top;
	v[1].tex_coord.x = src_u1;       v[1].tex_coord.y = src_v1;
	v[1].color = v[0].color;

	v[2].position.x = dst_x;         v[2].position.y = ref_bot;
	v[2].tex_coord.x = src_u0;       v[2].tex_coord.y = src_v0;
	v[2].color.r = 1.0f; v[2].color.g = 1.0f; v[2].color.b = 1.0f; v[2].color.a = 0.0f;

	v[3].position.x = dst_x + dst_w; v[3].position.y = ref_bot;
	v[3].tex_coord.x = src_u1;       v[3].tex_coord.y = src_v0;
	v[3].color = v[2].color;

	SDL_SetTextureColorMod(tex, 255, 255, 255);
	SDL_SetTextureAlphaMod(tex, 255);
	SDL_RenderGeometry(ren, tex, v, 4, idx, 6);
}

static void get_atlas_cell_rect(const struct fs_intro_state *st, int idx, SDL_FRect *out_src,
	float *u0, float *u1, float *v0, float *v1)
{
	int col, row;
	float cw, ch;
	if (idx < 0) idx = 0;
	if (idx >= FS_MORPH_FRAMES) idx = FS_MORPH_FRAMES - 1;
	col = idx % FS_MORPH_COLS;
	row = idx / FS_MORPH_COLS;
	cw = (float)st->atlas_w / (float)FS_MORPH_COLS;
	ch = (float)st->atlas_h / (float)FS_MORPH_ROWS;
	if (out_src)
	{
		out_src->x = (float)col * cw;
		out_src->y = (float)row * ch;
		out_src->w = cw;
		out_src->h = ch;
	}
	if (u0) *u0 = (float)col / (float)FS_MORPH_COLS;
	if (u1) *u1 = (float)(col + 1) / (float)FS_MORPH_COLS;
	if (v0) *v0 = (float)row / (float)FS_MORPH_ROWS;
	if (v1) *v1 = (float)(row + 1) / (float)FS_MORPH_ROWS;
}

static void draw_hero_medallion(
	struct fs_intro_state *st, float t, float ix, float iy, float isz,
	float hero_alpha, int reflected, float floor_y, float ref_top_alpha)
{
	SDL_Renderer *ren = st->renderer;
	float dx = ix - isz * 0.5f;
	float dy = iy - isz * 0.5f;
	SDL_FRect dst;
	dst.x = dx; dst.y = dy; dst.w = isz; dst.h = isz;

	if (t < FS_MORPH_T0)
	{
		if (reflected)
			draw_reflected_tex_sub(ren, st->sphere_tex, dx, dy, isz, isz, 0.0f, 1.0f, 0.0f, 1.0f, floor_y, ref_top_alpha);
		else
		{
			SDL_SetTextureColorMod(st->sphere_tex, 255, 255, 255);
			SDL_SetTextureAlphaMod(st->sphere_tex, (Uint8)clampf_r(hero_alpha * 255.0f, 0.0f, 255.0f));
			SDL_RenderTexture(ren, st->sphere_tex, NULL, &dst);
		}
	}
	else if (t < FS_MORPH_T1)
	{
		float f_pos = ((t - FS_MORPH_T0) / (FS_MORPH_T1 - FS_MORPH_T0)) * (float)(FS_MORPH_FRAMES - 1);
		int k0 = (int)floorf(f_pos);
		int k1 = (k0 < FS_MORPH_FRAMES - 1) ? (k0 + 1) : (FS_MORPH_FRAMES - 1);
		float frac = f_pos - (float)k0;
		SDL_FRect s0, s1;
		float u0, u1, v0, v1;

		if (reflected)
		{
			get_atlas_cell_rect(st, k0, NULL, &u0, &u1, &v0, &v1);
			draw_reflected_tex_sub(ren, st->morph_atlas_tex, dx, dy, isz, isz, u0, u1, v0, v1, floor_y, ref_top_alpha);
		}
		else
		{
			get_atlas_cell_rect(st, k0, &s0, NULL, NULL, NULL, NULL);
			SDL_SetTextureColorMod(st->morph_atlas_tex, 255, 255, 255);
			SDL_SetTextureAlphaMod(st->morph_atlas_tex, (Uint8)clampf_r(hero_alpha * 255.0f, 0.0f, 255.0f));
			SDL_RenderTexture(ren, st->morph_atlas_tex, &s0, &dst);
			if (frac > 0.02f && k1 != k0)
			{
				get_atlas_cell_rect(st, k1, &s1, NULL, NULL, NULL, NULL);
				SDL_SetTextureAlphaMod(st->morph_atlas_tex, (Uint8)clampf_r(hero_alpha * frac * 255.0f, 0.0f, 255.0f));
				SDL_RenderTexture(ren, st->morph_atlas_tex, &s1, &dst);
			}
		}
	}
	else
	{
		if (reflected)
			draw_reflected_tex_sub(ren, st->emblem_tex, dx, dy, isz, isz, 0.0f, 1.0f, 0.0f, 1.0f, floor_y, ref_top_alpha);
		else
		{
			SDL_SetTextureColorMod(st->emblem_tex, 255, 255, 255);
			SDL_SetTextureAlphaMod(st->emblem_tex, (Uint8)clampf_r(hero_alpha * 255.0f, 0.0f, 255.0f));
			SDL_RenderTexture(ren, st->emblem_tex, NULL, &dst);
		}
	}
}

static void draw_loading_bar(
	struct fs_intro_state *st, struct fs_art_ctx *art,
	float win_w, float win_h, float sc, float t, float alpha_mul)
{
	float u_time = clampf_01(t / FS_INTRO_DURATION_S);
	float u_prog = st->bg_load_done ? u_time : (u_time * 0.85f);
	float bar_a = ease_out_cubic(inv_lerpf(0.22f, 0.82f, t)) * alpha_mul;
	float pad = 54.0f * sc;
	float bar_y = win_h - 24.0f * sc;
	float bar_h = clampf_r(3.5f * sc, 2.0f, 4.5f);
	float fill_w = (win_w - pad * 2.0f) * u_prog;
	char pct_buf[24];
	const char *msg = st->status_text;
	int px_sz = (int)clampf_r(17.0f * sc, 12.0f, 19.0f);

	if (bar_a <= 0.01f) return;
	if (!msg || !msg[0] || (st->bg_load_done && t >= FS_INTRO_DURATION_S * 0.90f))
		msg = "READY  //  PRESS ANY KEY TO CONTINUE";
	snprintf(pct_buf, sizeof(pct_buf), "%d%%", (int)(u_prog * 100.0f + 0.5f));

	fs_art_draw_vgrad(art, 0.0f, win_h - 86.0f * sc, win_w, 86.0f * sc,
		214, 224, 234, 0, (Uint8)(172.0f * bar_a));
	fs_art_draw_text(art, FS_FONT_REGULAR, msg, pad, win_h - 49.0f * sc, px_sz,
		42, 54, 66, (Uint8)(228.0f * bar_a), win_w - pad * 2.0f - 88.0f * sc);
	fs_art_draw_text_right(art, FS_FONT_BOLD, pct_buf, win_w - pad, win_h - 49.0f * sc, px_sz,
		18, 148, 64, (Uint8)(245.0f * bar_a), 90.0f * sc);

	draw_fill_blend(st->renderer, SDL_BLENDMODE_BLEND, pad, bar_y, win_w - pad * 2.0f, bar_h,
		0.69f, 0.74f, 0.79f, 0.55f * bar_a);
	if (fill_w > 1.0f)
	{
		fs_art_draw_hgrad(art, pad, bar_y, fill_w, bar_h,
			22, 163, 74, (Uint8)(255.0f * bar_a),
			74, 222, 128, (Uint8)(255.0f * bar_a));
		draw_glow(st->renderer, st->glow_tex, pad + fill_w, bar_y + bar_h * 0.5f,
			24.0f * sc, 7.0f * sc, 0.25f, 0.90f, 0.45f, 0.55f * bar_a);
	}
}

void fs_intro_render(struct fs_intro_state *st, struct fs_art_ctx *art, float win_w, float win_h)
{
	SDL_Renderer *ren;
	float t, sc, alpha_mul;
	float hero_cx, hero_cy, emblem_center_sz, emblem_final_sz, emblem_vis_w, lockup_gap;
	float wm_draw_w, wm_draw_h, wm_vis_w, total_vis_w, left_edge, emblem_final_x;
	float grow, glide, float_y, ix, iy, isz, hero_pres, sphere_r;
	struct fs_intro_tf tf;
	struct fs_rib_batch *batch = NULL;

	if (!st || !st->active || !st->renderer || !art) return;
	ren = st->renderer;
	t = st->preview_mode ? st->preview_time_s : st->elapsed_s;
	sc = (win_w / FS_INTRO_REF_W < win_h / FS_INTRO_REF_H) ? (win_w / FS_INTRO_REF_W) : (win_h / FS_INTRO_REF_H);
	alpha_mul = st->exiting ? (1.0f - ease_out_cubic(st->fade_out_t)) : 1.0f;
	if (alpha_mul <= 0.004f) return;

	compute_bg_tf(win_w, win_h, t, &tf);

	hero_cx = win_w * 0.5f;
	hero_cy = win_h * 0.435f;
	emblem_center_sz = 472.0f * sc;
	emblem_final_sz = 374.0f * sc;
	emblem_vis_w = 276.0f * sc;
	lockup_gap = 40.0f * sc;
	wm_draw_w = 1120.0f * sc;
	wm_draw_h = wm_draw_w * ((float)st->wm_h / (float)st->wm_w);
	wm_vis_w = wm_draw_w * (FS_WM_VIS_U1 - FS_WM_VIS_U0);
	total_vis_w = emblem_vis_w + lockup_gap + wm_vis_w;
	left_edge = (win_w - total_vis_w) * 0.5f;
	emblem_final_x = left_edge + emblem_vis_w * 0.5f;

	grow = ease_out_back(inv_lerpf(0.10f, 0.96f, t));
	glide = ease_in_out_cubic(inv_lerpf(2.56f, 3.18f, t));
	float_y = (t > 3.42f) ? (sinf((t - 3.42f) * 1.45f) * 4.5f * sc) : 0.0f;
	ix = lerpf(hero_cx, emblem_final_x, glide);
	iy = lerpf(hero_cy, win_h * 0.440f + float_y, glide);
	isz = lerpf(emblem_center_sz, emblem_final_sz, glide) * lerpf(0.28f, 1.0f, clampf_r(grow, 0.0f, 1.07f));
	hero_pres = ease_out_cubic(inv_lerpf(0.10f, 0.72f, t)) * alpha_mul;
	sphere_r = isz * FS_EMBLEM_SPHERE_FRAC;

	/* 1. Bright pearl-white & cool brushed-silver cyclorama studio backdrop */
	if (st->exiting)
	{
		draw_fill_blend(ren, SDL_BLENDMODE_BLEND, 0.0f, 0.0f, win_w, win_h, 0.93f, 0.95f, 0.965f, alpha_mul);
	}
	else
	{
		SDL_SetRenderDrawColor(ren, 220, 228, 236, 255);
		SDL_RenderClear(ren);
	}
	{
		float studio_up = ease_out_cubic(inv_lerpf(0.0f, 0.42f, t));
		float sh_u = inv_lerpf(0.14f, 2.05f, t);
		SDL_FRect dst;
		dst.x = tf.dx; dst.y = tf.dy; dst.w = tf.dw; dst.h = tf.dh;
		SDL_SetTextureAlphaMod(st->bg_tex, (Uint8)clampf_r(studio_up * alpha_mul * 255.0f, 0.0f, 255.0f));
		SDL_RenderTexture(ren, st->bg_tex, NULL, &dst);
		if (sh_u > 0.0f && sh_u < 1.0f)
		{
			float sx = lerpf(win_w * 0.12f, win_w * 0.88f, sh_u);
			draw_glow(ren, st->glow_tex, sx, win_h * 0.25f,
				340.0f * sc, 210.0f * sc, 1.0f, 1.0f, 1.0f,
				sinf(sh_u * FS_INTRO_PI) * 0.24f * alpha_mul);
		}
	}

	/* 2. Ground contact shadow, subtle emerald floor caustic & triple concentric ignition ripples */
	{
		float sh_scale = isz / emblem_center_sz;
		float c_life = inv_lerpf(0.25f, 0.78f, t) * (1.0f - ease_out_cubic(inv_lerpf(2.35f, 2.95f, t))) * alpha_mul;
		static const float k_rip_delay[3] = { 0.00f, 0.10f, 0.20f };
		static const float k_rip_rgb[3][3] = {
			{ 0.11f, 0.76f, 0.31f },
			{ 0.50f, 0.60f, 0.70f },
			{ 0.99f, 1.00f, 1.00f }
		};
		static const float k_rip_a[3] = { 0.44f, 0.30f, 0.56f };
		int ri;

		draw_tinted_ellipse(ren, st->shadow_tex, ix, tf.floor_y + 18.0f * sc,
			182.0f * sc * sh_scale, 26.0f * sc * sh_scale, 1.0f, 1.0f, 1.0f, 0.24f * hero_pres);
		if (c_life > 0.01f)
		{
			draw_tinted_ellipse(ren, st->shadow_tex, hero_cx, tf.floor_y + 16.0f * sc,
				212.0f * sc, 32.0f * sc, 0.14f, 0.84f, 0.36f, 0.16f * c_life);
		}
		for (ri = 0; ri < 3; ri++)
		{
			float rt = t - (2.28f + k_rip_delay[ri]);
			if (rt > 0.0f && rt < 1.25f)
			{
				float ru = rt / 1.25f;
				float rx = (110.0f + ease_out_expo(ru) * 760.0f) * sc;
				float ry = rx * 0.205f;
				float thick = ((1.0f - ru) * 18.0f + 4.5f) * sc;
				SDL_BlendMode bm = (ri == 2) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND;
				draw_soft_floor_ring(ren, bm,
					hero_cx, tf.floor_y + 14.0f * sc, rx, ry, thick, 56,
					k_rip_rgb[ri][0], k_rip_rgb[ri][1], k_rip_rgb[ri][2],
					(1.0f - ru) * (1.0f - ru) * k_rip_a[ri] * alpha_mul);
			}
		}
	}

	/* 3. Glossy studio floor mirror reflection below floor_y */
	{
		SDL_Rect rclip;
		rclip.x = 0;
		rclip.y = (int)tf.floor_y;
		rclip.w = (int)win_w;
		rclip.h = (int)(win_h - tf.floor_y) + 2;
		if (rclip.h > 0 && hero_pres > 0.01f)
		{
			SDL_SetRenderClipRect(ren, &rclip);
			draw_hero_medallion(st, t, ix, iy, isz, hero_pres, 1, tf.floor_y, hero_pres * 0.21f);
			SDL_SetRenderClipRect(ren, NULL);
		}
	}

	/* 4. Back pass of the 3 bold wide 2005 Xbox 360 sculptural ribbons -> Hero sphere/morph/emblem -> Front pass */
	if (t < 2.50f)
	{
		batch = (struct fs_rib_batch *)malloc(sizeof(*batch));
		if (batch)
		{
			build_x360_ribbons(batch, ix, iy, sphere_r, t, alpha_mul, 0);
			flush_rib_batch(ren, batch);
		}
	}

	if (hero_pres > 0.01f)
	{
		draw_hero_medallion(st, t, ix, iy, isz, hero_pres, 0, tf.floor_y, 0.0f);

		/* Single sleek luminous highlight gliding smoothly along the locked emerald orbital ring */
		if (t >= FS_MORPH_T1)
		{
			struct fs_mat3 ring_rot = mat3_mul(mat3_rot_z(FS_EMBLEM_RING_ROLL), mat3_rot_x(FS_EMBLEM_RING_PITCH));
			float r_ring = isz * FS_EMBLEM_SPHERE_FRAC * FS_EMBLEM_RING_RATIO;
			float base_a = t * 2.15f;
			int k;
			for (k = 0; k < 10; k++)
			{
				float ang = base_a - (float)k * 0.085f;
				struct fs_vec3 lp, wp;
				float front, ka, kr;
				lp.x = cosf(ang) * r_ring;
				lp.y = sinf(ang) * r_ring;
				lp.z = 0.0f;
				wp = mat3_xf(&ring_rot, lp);
				if (wp.z < -0.10f * r_ring) continue;
				front = clampf_01((wp.z / r_ring) * 1.4f + 0.25f);
				ka = (1.0f - (float)k / 10.0f) * 0.58f * front * hero_pres;
				kr = ((1.0f - (float)k / 12.0f) * 17.0f + 4.0f) * sc;
				draw_glow(ren, st->glow_tex, ix + wp.x, iy - wp.y, kr, kr,
					0.65f, 1.0f, 0.72f, ka);
			}
		}
	}

	if (batch)
	{
		build_x360_ribbons(batch, ix, iy, sphere_r, t, alpha_mul, 1);
		flush_rib_batch(ren, batch);
		free(batch);
		batch = NULL;
	}

	/* 5. Clean non-overlapping horizontal FABERONLINE reveal + studio floor reflection */
	{
		float wm_in = ease_out_cubic(inv_lerpf(2.96f, 3.58f, t));
		if (wm_in > 0.01f)
		{
			float wm_wipe = ease_out_cubic(inv_lerpf(2.96f, 3.66f, t));
			float wx = left_edge + emblem_vis_w + lockup_gap + (1.0f - wm_in) * 18.0f * sc;
			float wy = win_h * 0.440f + float_y - wm_draw_h * FS_WM_VIS_VC;
			float min_wx = ix + emblem_vis_w * 0.56f;
			float clip_skip = (min_wx > wx) ? (min_wx - wx) : 0.0f;
			float vis_u_span = FS_WM_VIS_U1 - FS_WM_VIS_U0;
			float vis_draw_w = wm_vis_w * wm_wipe;
			float rem_w = vis_draw_w - clip_skip;
			float wa = wm_in * alpha_mul;

			if (rem_w > 1.0f)
			{
				float src_u0 = FS_WM_VIS_U0 + (clip_skip / wm_vis_w) * vis_u_span;
				float src_u1 = FS_WM_VIS_U0 + wm_wipe * vis_u_span;
				float draw_wx = wx + clip_skip;
				SDL_FRect wsrc, wdst;
				SDL_Rect rclip;
				float gu;

				rclip.x = 0;
				rclip.y = (int)tf.floor_y;
				rclip.w = (int)win_w;
				rclip.h = (int)(win_h - tf.floor_y) + 2;
				if (rclip.h > 0)
				{
					SDL_SetRenderClipRect(ren, &rclip);
					draw_reflected_tex_sub(ren, st->wordmark_tex,
						draw_wx, wy, rem_w, wm_draw_h,
						src_u0, src_u1, 0.0f, 1.0f, tf.floor_y, wa * 0.20f);
					SDL_SetRenderClipRect(ren, NULL);
				}

				wsrc.x = src_u0 * (float)st->wm_w;
				wsrc.y = 0.0f;
				wsrc.w = (src_u1 - src_u0) * (float)st->wm_w;
				wsrc.h = (float)st->wm_h;
				wdst.x = draw_wx;
				wdst.y = wy;
				wdst.w = rem_w;
				wdst.h = wm_draw_h;
				SDL_SetTextureColorMod(st->wordmark_tex, 255, 255, 255);
				SDL_SetTextureAlphaMod(st->wordmark_tex, (Uint8)clampf_r(wa * 255.0f, 0.0f, 255.0f));
				SDL_RenderTexture(ren, st->wordmark_tex, &wsrc, &wdst);

				gu = inv_lerpf(3.52f, 4.20f, t);
				if (gu > 0.0f && gu < 1.0f)
				{
					float gx = wx + wm_vis_w * gu;
					draw_glow(ren, st->glow_tex, gx, win_h * 0.440f + float_y,
						70.0f * sc, 54.0f * sc, 0.90f, 1.0f, 0.92f,
						sinf(gu * FS_INTRO_PI) * 0.34f * wa);
				}
			}
		}
	}

	/* 6. Restrained studio optical ignition bloom at t = 2.28s */
	{
		float dt_f = (t - 2.28f) / 0.12f;
		float flash = expf(-dt_f * dt_f) * 0.24f * alpha_mul;
		if (flash > 0.008f)
		{
			draw_glow(ren, st->glow_tex, hero_cx, hero_cy,
				240.0f * sc, 240.0f * sc, 0.78f, 1.0f, 0.84f, flash * 0.60f);
			draw_fill_blend(ren, SDL_BLENDMODE_ADD,
				hero_cx - 440.0f * sc, hero_cy - 1.5f * sc, 880.0f * sc, 3.0f * sc,
				0.92f, 1.0f, 0.94f, flash * 0.56f);
		}
	}

	/* 7. Minimal light-studio bottom loading bar */
	draw_loading_bar(st, art, win_w, win_h, sc, t, alpha_mul);
}
