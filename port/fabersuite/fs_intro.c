#include "fs_intro.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS_INTRO_DURATION_S 5.6f
#define FS_INTRO_FADEOUT_S  0.35f
#define FS_INTRO_REF_W      1920.0f
#define FS_INTRO_REF_H      1080.0f
#define FS_INTRO_FLOOR_V    0.752f
#define FS_INTRO_PI         3.14159265359f
#define FS_INTRO_TWO_PI     6.28318530718f

struct fs_intro_tf
{
	float dx, dy, dw, dh;
	float floor_y;
};

struct fs_orb_pos
{
	float x, y;
	float depth;
	float scale;
};

struct fs_tier_cfg
{
	float t_start, t_end;
	float u_l0, u_l1, u_r0, u_r1;
	float rise_px, clamp_px;
	int split_clamp;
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

static float ease_in_cubic(float x)
{
	float u = clampf_01(x);
	return u * u * u;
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
	const float c1 = 1.70158f;
	const float c3 = c1 + 1.0f;
	float m = u - 1.0f;
	return 1.0f + c3 * m * m * m + c1 * m * m;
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
			float d = sqrtf(((float)x - c) * ((float)x - c) + ((float)y - c) * ((float)y - c)) / c;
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

int fs_intro_init(struct fs_intro_state *st, SDL_Renderer *ren, const char *suite_root)
{
	int i;
	static const char *const k_orb_files[4] = {
		"intro_orb_cyan.png",
		"intro_orb_sapphire.png",
		"intro_orb_teal.png",
		"intro_orb_gold.png"
	};

	if (!st || !ren || !suite_root || !suite_root[0])
		return 0;
	memset(st, 0, sizeof(*st));
	st->renderer = ren;

	st->bg_tex = load_intro_tex(ren, suite_root, "intro_monolith_bg.jpg", SDL_BLENDMODE_BLEND, &st->bg_w, &st->bg_h);
	st->icon_tex = load_intro_tex(ren, suite_root, "intro_icon.png", SDL_BLENDMODE_BLEND, &st->icon_w, &st->icon_h);
	st->wordmark_tex = load_intro_tex(ren, suite_root, "intro_wordmark.png", SDL_BLENDMODE_BLEND, &st->wm_w, &st->wm_h);
	for (i = 0; i < 4; i++)
		st->orb_tex[i] = load_intro_tex(ren, suite_root, k_orb_files[i], SDL_BLENDMODE_ADD, NULL, NULL);
	st->glow_tex = build_radial_glow_tex(ren);

	if (!st->bg_tex || !st->icon_tex || !st->wordmark_tex || !st->glow_tex)
	{
		fs_intro_shutdown(st);
		return 0;
	}

	st->active = 1;
	st->last_tick_ms = (unsigned long)SDL_GetTicks();
	snprintf(st->status_text, sizeof(st->status_text), "CONSTRUCTING MONOLITH ENVIRONMENT...");
	return 1;
}

void fs_intro_shutdown(struct fs_intro_state *st)
{
	int i;
	if (!st) return;
	if (st->bg_tex) { SDL_DestroyTexture(st->bg_tex); st->bg_tex = NULL; }
	if (st->icon_tex) { SDL_DestroyTexture(st->icon_tex); st->icon_tex = NULL; }
	if (st->wordmark_tex) { SDL_DestroyTexture(st->wordmark_tex); st->wordmark_tex = NULL; }
	for (i = 0; i < 4; i++)
	{
		if (st->orb_tex[i]) { SDL_DestroyTexture(st->orb_tex[i]); st->orb_tex[i] = NULL; }
	}
	if (st->glow_tex) { SDL_DestroyTexture(st->glow_tex); st->glow_tex = NULL; }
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

static void draw_glow(SDL_Renderer *ren, SDL_Texture *glow_tex, float cx, float cy, float rx, float ry,
	float r, float g, float b, float a)
{
	SDL_FRect dst;
	if (!glow_tex || a <= 0.004f || rx <= 0.5f || ry <= 0.5f) return;
	SDL_SetTextureColorMod(glow_tex, (Uint8)clampf_r(r * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(g * 255.0f, 0.0f, 255.0f), (Uint8)clampf_r(b * 255.0f, 0.0f, 255.0f));
	SDL_SetTextureAlphaMod(glow_tex, (Uint8)clampf_r(a * 255.0f, 0.0f, 255.0f));
	dst.x = cx - rx;
	dst.y = cy - ry;
	dst.w = rx * 2.0f;
	dst.h = ry * 2.0f;
	SDL_RenderTexture(ren, glow_tex, NULL, &dst);
}

static void draw_fill_blend(SDL_Renderer *ren, SDL_BlendMode mode, float x, float y, float w, float h,
	float r, float g, float b, float a)
{
	SDL_FRect rc;
	if (a <= 0.003f || w <= 0.0f || h <= 0.0f) return;
	SDL_SetRenderDrawBlendMode(ren, mode);
	SDL_SetRenderDrawColor(ren, (Uint8)clampf_r(r * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(g * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(b * 255.0f, 0.0f, 255.0f),
		(Uint8)clampf_r(a * 255.0f, 0.0f, 255.0f));
	rc.x = x; rc.y = y; rc.w = w; rc.h = h;
	SDL_RenderFillRect(ren, &rc);
}

static void compute_bg_tf(float win_w, float win_h, float t, struct fs_intro_tf *tf)
{
	float push = ease_in_out_cubic(inv_lerpf(0.0f, 3.3f, t));
	float breath = (t > 3.3f) ? sinf(t * 0.55f) * 0.006f : 0.0f;
	float scale_cam = 1.02f + push * 0.08f + breath;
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
	tf->dy = (win_h - tf->dh) * 0.5f - push * 12.0f * (win_h / FS_INTRO_REF_H);
	tf->floor_y = tf->dy + tf->dh * FS_INTRO_FLOOR_V;
}

static void draw_bg_slice(
	struct fs_intro_state *st, const struct fs_intro_tf *tf,
	float u0, float u1, float v0, float v1,
	float off_x, float off_y, float alpha)
{
	SDL_FRect src, dst;
	if (!st->bg_tex || alpha <= 0.005f) return;
	src.x = (float)st->bg_w * u0;
	src.y = (float)st->bg_h * v0;
	src.w = (float)st->bg_w * (u1 - u0);
	src.h = (float)st->bg_h * (v1 - v0);
	dst.x = tf->dx + tf->dw * u0 + off_x;
	dst.y = tf->dy + tf->dh * v0 + off_y;
	dst.w = tf->dw * (u1 - u0);
	dst.h = tf->dh * (v1 - v0);
	SDL_SetTextureAlphaMod(st->bg_tex, (Uint8)clampf_r(alpha * 255.0f, 0.0f, 255.0f));
	SDL_RenderTexture(st->renderer, st->bg_tex, &src, &dst);
}

static void draw_tier(
	struct fs_intro_state *st, const struct fs_intro_tf *tf,
	float t, float sc, float alpha_mul, const struct fs_tier_cfg *cfg)
{
	float prog = inv_lerpf(cfg->t_start, cfg->t_end, t);
	float e, wire_a, sweep_u, scan_y;
	int side;
	SDL_Renderer *ren = st->renderer;
	if (prog <= 0.001f) return;

	e = ease_out_cubic(prog);
	wire_a = (sinf(clampf_01(prog * 1.15f) * FS_INTRO_PI) * 0.72f + (prog < 0.25f ? prog * 2.0f : 0.0f)) * alpha_mul;
	sweep_u = ease_in_out_cubic(inv_lerpf(0.16f, 0.92f, prog));
	scan_y = lerpf(tf->floor_y, 0.0f, sweep_u);

	for (side = 0; side < 2; side++)
	{
		float u0 = (side == 0) ? cfg->u_l0 : cfg->u_r0;
		float u1 = (side == 0) ? cfg->u_l1 : cfg->u_r1;
		float dir = (side == 0) ? -1.0f : 1.0f;
		float col_x = tf->dx + tf->dw * u0;
		float col_w = tf->dw * (u1 - u0);
		float slide_x = dir * cfg->clamp_px * sc * (1.0f - e);

		if (wire_a > 0.02f)
		{
			float bp_h = tf->floor_y * ease_out_expo(inv_lerpf(0.0f, 0.42f, prog));
			float bp_y = tf->floor_y - bp_h;
			float cut = (col_w * 0.22f < 48.0f * sc) ? (col_w * 0.22f) : (48.0f * sc);
			SDL_FPoint pts[7];
			int rib;
			pts[0].x = col_x + slide_x + cut;         pts[0].y = bp_y;
			pts[1].x = col_x + slide_x + col_w - cut; pts[1].y = bp_y;
			pts[2].x = col_x + slide_x + col_w;       pts[2].y = bp_y + cut;
			pts[3].x = col_x + slide_x + col_w;       pts[3].y = tf->floor_y;
			pts[4].x = col_x + slide_x;               pts[4].y = tf->floor_y;
			pts[5].x = col_x + slide_x;               pts[5].y = bp_y + cut;
			pts[6] = pts[0];
			SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
			SDL_SetRenderDrawColor(ren, 56, 217, 255, (Uint8)clampf_r(wire_a * 0.58f * 255.0f, 0.0f, 255.0f));
			SDL_RenderLines(ren, pts, 7);

			SDL_SetRenderDrawColor(ren, 166, 242, 255, (Uint8)clampf_r(wire_a * 0.26f * 255.0f, 0.0f, 255.0f));
			for (rib = 1; rib <= 5; rib++)
			{
				float ry = bp_y + (bp_h * (float)rib) / 6.0f;
				SDL_RenderLine(ren, col_x + slide_x + 8.0f * sc, ry, col_x + slide_x + col_w - 8.0f * sc, ry);
			}
		}

		if (sweep_u > 0.01f)
		{
			float slice_a = clampf_01(prog * 1.38f) * alpha_mul;
			if (cfg->split_clamp)
			{
				float v_split = 0.39f;
				float off_bot = cfg->rise_px * sc * (1.0f - e);
				float off_top = -cfg->rise_px * 0.92f * sc * (1.0f - e);
				float seam_y = tf->dy + tf->dh * v_split;
				float lock_flash = expf(-powf((prog - 0.88f) / 0.10f, 2.0f)) * alpha_mul;
				draw_bg_slice(st, tf, u0, u1, v_split, 0.755f, slide_x, off_bot, slice_a);
				draw_bg_slice(st, tf, u0, u1, 0.0f, v_split, slide_x, off_top, slice_a);
				if (lock_flash > 0.02f)
				{
					draw_fill_blend(ren, SDL_BLENDMODE_ADD, col_x - 24.0f * sc, seam_y - 12.0f * sc, col_w + 48.0f * sc, 24.0f * sc, 0.22f, 0.85f, 1.0f, lock_flash * 0.55f);
					draw_fill_blend(ren, SDL_BLENDMODE_ADD, col_x - 8.0f * sc, seam_y - 3.0f * sc, col_w + 16.0f * sc, 6.0f * sc, 0.70f, 0.96f, 1.0f, lock_flash * 0.85f);
				}
			}
			else
			{
				SDL_Rect clip;
				float off_y = cfg->rise_px * sc * (1.0f - e);
				clip.x = (int)(col_x + slide_x - 4.0f * sc);
				clip.y = (int)scan_y;
				clip.w = (int)(col_w + 8.0f * sc);
				clip.h = (int)(tf->floor_y - scan_y + 6.0f * sc);
				if (clip.w > 0 && clip.h > 0)
				{
					SDL_SetRenderClipRect(ren, &clip);
					draw_bg_slice(st, tf, u0, u1, 0.0f, 0.755f, slide_x, off_y, slice_a);
					SDL_SetRenderClipRect(ren, NULL);
				}
			}

			if (prog > 0.12f && prog < 0.96f)
			{
				float la = sinf(inv_lerpf(0.12f, 0.96f, prog) * FS_INTRO_PI) * alpha_mul;
				int sp;
				draw_glow(ren, st->glow_tex, col_x + slide_x + col_w * 0.5f, scan_y,
					col_w * 0.62f, 24.0f * sc, 0.22f, 0.85f, 1.0f, la * 0.72f);
				draw_fill_blend(ren, SDL_BLENDMODE_ADD, col_x + slide_x, scan_y - 1.5f * sc,
					col_w, 3.0f * sc, 0.95f, 0.99f, 1.0f, la * 0.92f);
				for (sp = 0; sp < 8; sp++)
				{
					float hu = fmodf((float)(sp * 37 + (side ? 19 : 7)) * 0.113f, 1.0f);
					float px = col_x + slide_x + hu * col_w;
					float py = scan_y - fmodf(t * (45.0f + (float)sp * 11.0f) + hu * 60.0f, 58.0f) * sc;
					draw_glow(ren, st->glow_tex, px, py, 3.4f * sc, 3.4f * sc, 0.65f, 0.95f, 1.0f, la * 0.72f);
				}
			}

			{
				float f_glow = expf(-powf((prog - 0.72f) / 0.25f, 2.0f)) * 0.34f * alpha_mul;
				if (f_glow > 0.01f)
					draw_glow(ren, st->glow_tex, col_x + col_w * 0.5f, tf->floor_y + 22.0f * sc,
						col_w * 0.9f, 70.0f * sc, 0.22f, 0.85f, 1.0f, f_glow);
			}
		}
	}
}

static void draw_ellipse_ring(
	SDL_Renderer *ren, float cx, float cy, float rx, float ry,
	float rot_rad, float thick, int segs,
	float r, float g, float b, float a)
{
	SDL_Vertex verts[98];
	int indices[96 * 6];
	int i, idx_c = 0;
	float cos_r = cosf(rot_rad), sin_r = sinf(rot_rad);
	SDL_FColor col;
	if (a <= 0.004f || segs < 8) return;
	if (segs > 48) segs = 48;
	col.r = r; col.g = g; col.b = b; col.a = clampf_01(a);

	for (i = 0; i <= segs; i++)
	{
		float ang = ((float)i / (float)segs) * FS_INTRO_TWO_PI;
		float ca = cosf(ang), sa = sinf(ang);
		float ox = (rx + thick * 0.5f) * ca, oy = (ry + thick * 0.5f) * sa;
		float ix = (rx - thick * 0.5f) * ca, iy = (ry - thick * 0.5f) * sa;
		if (ix * ca < 0.0f) { ix = 0.0f; iy = 0.0f; }

		verts[i * 2 + 0].position.x = cx + ox * cos_r - oy * sin_r;
		verts[i * 2 + 0].position.y = cy + ox * sin_r + oy * cos_r;
		verts[i * 2 + 0].color = col;
		verts[i * 2 + 0].tex_coord.x = 0.0f; verts[i * 2 + 0].tex_coord.y = 0.0f;

		verts[i * 2 + 1].position.x = cx + ix * cos_r - iy * sin_r;
		verts[i * 2 + 1].position.y = cy + ix * sin_r + iy * cos_r;
		verts[i * 2 + 1].color = col;
		verts[i * 2 + 1].tex_coord.x = 0.0f; verts[i * 2 + 1].tex_coord.y = 0.0f;
	}
	for (i = 0; i < segs; i++)
	{
		int a0 = i * 2, a1 = i * 2 + 1, b0 = (i + 1) * 2, b1 = (i + 1) * 2 + 1;
		indices[idx_c++] = a0; indices[idx_c++] = b0; indices[idx_c++] = a1;
		indices[idx_c++] = a1; indices[idx_c++] = b0; indices[idx_c++] = b1;
	}
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_ADD);
	SDL_RenderGeometry(ren, NULL, verts, (segs + 1) * 2, indices, idx_c);
}

static struct fs_orb_pos eval_orb_pos(int idx, float t, float win_w, float win_h, float sc)
{
	struct fs_orb_pos p;
	float widen = ease_out_cubic(inv_lerpf(0.05f, 0.90f, t));
	float tighten = 1.0f - ease_in_out_cubic(inv_lerpf(1.65f, 2.75f, t));
	float surge = ease_in_cubic(inv_lerpf(2.44f, 2.90f, t));
	float tilt_match = ease_in_out_cubic(inv_lerpf(1.45f, 2.55f, t));
	float tilt_ang = lerpf(0.08f, -0.44f, tilt_match);
	float cos_t = cosf(tilt_ang), sin_t = sinf(tilt_ang);
	float ang = t * (2.45f + surge * 7.2f) + (float)idx * (FS_INTRO_PI * 0.5f);
	float rad = lerpf(22.0f, 410.0f * lerpf(0.45f, 1.0f, widen), tighten) * (1.0f + surge * 2.1f) * sc;
	float lx = cosf(ang) * rad;
	float ly = sinf(ang) * rad * 0.34f;
	float depth = sinf(ang);

	p.x = win_w * 0.5f + lx * cos_t - ly * sin_t;
	p.y = win_h * 0.45f + lx * sin_t + ly * cos_t;
	p.depth = depth;
	p.scale = lerpf(0.76f, 1.24f, (depth + 1.0f) * 0.5f) * (1.0f + surge * 1.45f);
	return p;
}

static void draw_orb_ribbon(
	SDL_Renderer *ren, int idx, float t, float win_w, float win_h, float sc,
	float r, float g, float b, float life, float width_mul, float alpha_mul)
{
	const int STEPS = 20;
	SDL_Vertex verts[42];
	int indices[20 * 6];
	int i, idx_c = 0;

	for (i = 0; i <= STEPS; i++)
	{
		float u = (float)i / (float)STEPS; /* 0 tail -> 1 head */
		float tk = t - (1.0f - u) * 0.34f;
		float tk_next = tk + 0.015f;
		struct fs_orb_pos p0, p1;
		float tx, ty, len, nx, ny, hw, a;
		if (tk < 0.0f) tk = 0.0f;
		p0 = eval_orb_pos(idx, tk, win_w, win_h, sc);
		p1 = eval_orb_pos(idx, tk_next, win_w, win_h, sc);
		tx = p1.x - p0.x;
		ty = p1.y - p0.y;
		len = sqrtf(tx * tx + ty * ty);
		if (len < 0.001f) { nx = 0.0f; ny = 1.0f; }
		else { nx = -ty / len; ny = tx / len; }
		hw = (u * 9.0f * width_mul) * p0.scale * sc;
		a = clampf_01(u * u * alpha_mul * life);

		verts[i * 2 + 0].position.x = p0.x + nx * hw;
		verts[i * 2 + 0].position.y = p0.y + ny * hw;
		verts[i * 2 + 0].color.r = r; verts[i * 2 + 0].color.g = g; verts[i * 2 + 0].color.b = b; verts[i * 2 + 0].color.a = a;
		verts[i * 2 + 0].tex_coord.x = 0.0f; verts[i * 2 + 0].tex_coord.y = 0.0f;

		verts[i * 2 + 1].position.x = p0.x - nx * hw;
		verts[i * 2 + 1].position.y = p0.y - ny * hw;
		verts[i * 2 + 1].color.r = r; verts[i * 2 + 1].color.g = g; verts[i * 2 + 1].color.b = b; verts[i * 2 + 1].color.a = a;
		verts[i * 2 + 1].tex_coord.x = 0.0f; verts[i * 2 + 1].tex_coord.y = 0.0f;
	}
	for (i = 0; i < STEPS; i++)
	{
		int a0 = i * 2, a1 = i * 2 + 1, b0 = (i + 1) * 2, b1 = (i + 1) * 2 + 1;
		indices[idx_c++] = a0; indices[idx_c++] = b0; indices[idx_c++] = a1;
		indices[idx_c++] = a1; indices[idx_c++] = b0; indices[idx_c++] = b1;
	}
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_ADD);
	SDL_RenderGeometry(ren, NULL, verts, (STEPS + 1) * 2, indices, idx_c);
}

static void draw_reflected_tex(
	SDL_Renderer *ren, SDL_Texture *tex,
	float dst_x, float dst_y, float dst_w, float dst_h,
	float src_u0, float src_u1, float floor_y, float top_alpha)
{
	SDL_Vertex v[4];
	int idx[6] = { 0, 1, 2, 2, 1, 3 };
	float ref_top = floor_y + (floor_y - (dst_y + dst_h)) * 0.56f;
	float ref_bot = ref_top + dst_h * 0.56f;
	if (!tex || top_alpha <= 0.005f || dst_w <= 1.0f || dst_h <= 1.0f) return;

	v[0].position.x = dst_x;         v[0].position.y = ref_top;
	v[0].tex_coord.x = src_u0;       v[0].tex_coord.y = 1.0f;
	v[0].color.r = 1.0f; v[0].color.g = 1.0f; v[0].color.b = 1.0f; v[0].color.a = clampf_01(top_alpha);

	v[1].position.x = dst_x + dst_w; v[1].position.y = ref_top;
	v[1].tex_coord.x = src_u1;       v[1].tex_coord.y = 1.0f;
	v[1].color = v[0].color;

	v[2].position.x = dst_x;         v[2].position.y = ref_bot;
	v[2].tex_coord.x = src_u0;       v[2].tex_coord.y = 0.0f;
	v[2].color.r = 1.0f; v[2].color.g = 1.0f; v[2].color.b = 1.0f; v[2].color.a = 0.0f;

	v[3].position.x = dst_x + dst_w; v[3].position.y = ref_bot;
	v[3].tex_coord.x = src_u1;       v[3].tex_coord.y = 0.0f;
	v[3].color = v[2].color;

	SDL_SetTextureAlphaMod(tex, 255);
	SDL_RenderGeometry(ren, tex, v, 4, idx, 6);
}

static void draw_loading_bar(
	struct fs_intro_state *st, struct fs_art_ctx *art,
	float win_w, float win_h, float sc, float t, float alpha_mul)
{
	float u_time = clampf_01(t / FS_INTRO_DURATION_S);
	float u_prog = st->bg_load_done ? u_time : (u_time * 0.85f);
	float bar_a = ease_out_cubic(inv_lerpf(0.25f, 0.90f, t)) * alpha_mul;
	float pad = 46.0f * sc;
	float bar_y = win_h - 16.0f * sc;
	float bar_h = clampf_r(3.0f * sc, 2.0f, 4.0f);
	float fill_w = (win_w - pad * 2.0f) * u_prog;
	char pct_buf[24];
	const char *msg = st->status_text;
	int px_sz = (int)clampf_r(15.0f * sc, 10.0f, 18.0f);

	if (bar_a <= 0.01f) return;
	if (!msg || !msg[0] || (st->bg_load_done && t >= FS_INTRO_DURATION_S * 0.96f))
		msg = "READY  //  PRESS ANY KEY TO CONTINUE";
	snprintf(pct_buf, sizeof(pct_buf), "%d%%", (int)(u_prog * 100.0f + 0.5f));

	fs_art_draw_vgrad(art, 0.0f, win_h - 78.0f * sc, win_w, 78.0f * sc, 2, 6, 14, 0, (Uint8)(205.0f * bar_a));
	fs_art_draw_text(art, FS_FONT_REGULAR, msg, pad, win_h - 42.0f * sc, px_sz,
		190, 228, 248, (Uint8)(220.0f * bar_a), win_w - pad * 2.0f - 80.0f * sc);
	fs_art_draw_text_right(art, FS_FONT_BOLD, pct_buf, win_w - pad, win_h - 42.0f * sc, px_sz,
		56, 217, 255, (Uint8)(240.0f * bar_a), 90.0f * sc);

	draw_fill_blend(st->renderer, SDL_BLENDMODE_BLEND, pad, bar_y, win_w - pad * 2.0f, bar_h,
		0.58f, 0.77f, 0.91f, 0.18f * bar_a);
	if (fill_w > 1.0f)
	{
		fs_art_draw_hgrad(art, pad, bar_y, fill_w, bar_h,
			2, 132, 199, (Uint8)(255.0f * bar_a),
			166, 242, 255, (Uint8)(255.0f * bar_a));
		draw_glow(st->renderer, st->glow_tex, pad + fill_w, bar_y + bar_h * 0.5f,
			28.0f * sc, 8.0f * sc, 0.22f, 0.85f, 1.0f, 0.82f * bar_a);
	}
}

void fs_intro_render(struct fs_intro_state *st, struct fs_art_ctx *art, float win_w, float win_h)
{
	SDL_Renderer *ren;
	float t, sc, alpha_mul, full_mix;
	struct fs_intro_tf tf;
	static const struct fs_tier_cfg k_tiers[3] = {
		{ 0.30f, 1.45f, 0.275f, 0.388f, 0.612f, 0.725f, 110.0f, 18.0f, 0 },
		{ 0.78f, 1.95f, 0.158f, 0.285f, 0.715f, 0.842f, 150.0f, 30.0f, 0 },
		{ 1.22f, 2.45f, 0.000f, 0.172f, 0.828f, 1.000f, 130.0f, 26.0f, 1 }
	};
	static const float k_orb_rgb[4][3] = {
		{ 0.22f, 0.85f, 1.00f },
		{ 0.09f, 0.42f, 0.88f },
		{ 0.18f, 0.89f, 0.70f },
		{ 0.98f, 0.75f, 0.14f }
	};
	static const float k_pulse_t[4] = { 0.55f, 1.05f, 1.55f, 2.02f };
	int i;

	if (!st || !st->active || !st->renderer || !art) return;
	ren = st->renderer;
	t = st->preview_mode ? st->preview_time_s : st->elapsed_s;
	sc = (win_w / FS_INTRO_REF_W < win_h / FS_INTRO_REF_H) ? (win_w / FS_INTRO_REF_W) : (win_h / FS_INTRO_REF_H);
	alpha_mul = st->exiting ? (1.0f - ease_out_cubic(st->fade_out_t)) : 1.0f;
	if (alpha_mul <= 0.004f) return;

	compute_bg_tf(win_w, win_h, t, &tf);

	/* 1. Midnight void backdrop (blended during exit fade so Hub shows cleanly underneath) */
	if (st->exiting)
	{
		draw_fill_blend(ren, SDL_BLENDMODE_BLEND, 0.0f, 0.0f, win_w, win_h, 0.004f, 0.016f, 0.039f, alpha_mul);
	}
	else
	{
		SDL_SetRenderDrawColor(ren, 1, 4, 10, 255);
		SDL_RenderClear(ren);
	}

	/* 2. Self-constructing Forerunner Cathedral */
	full_mix = ease_in_out_cubic(inv_lerpf(2.38f, 2.86f, t));
	if (full_mix < 0.999f)
	{
		float fl_u = ease_out_cubic(inv_lerpf(0.05f, 1.12f, t));
		if (fl_u > 0.01f)
		{
			float half_w = win_w * 0.52f * fl_u;
			SDL_Rect fclip;
			float grid_a, hor_a;
			fclip.x = (int)(win_w * 0.5f - half_w);
			fclip.y = (int)(tf.floor_y - 2.0f * sc);
			fclip.w = (int)(half_w * 2.0f);
			fclip.h = (int)(win_h - tf.floor_y + 6.0f * sc);
			if (fclip.w > 0 && fclip.h > 0)
			{
				SDL_FRect fdst;
				fdst.x = tf.dx; fdst.y = tf.dy; fdst.w = tf.dw; fdst.h = tf.dh;
				SDL_SetRenderClipRect(ren, &fclip);
				SDL_SetTextureAlphaMod(st->bg_tex, (Uint8)(255.0f * alpha_mul));
				SDL_RenderTexture(ren, st->bg_tex, NULL, &fdst);
				SDL_SetRenderClipRect(ren, NULL);
			}
			grid_a = (1.0f - ease_in_out_cubic(inv_lerpf(1.6f, 2.6f, t))) * 0.34f * fl_u * alpha_mul;
			if (grid_a > 0.01f)
			{
				int gx;
				SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
				SDL_SetRenderDrawColor(ren, 56, 217, 255, (Uint8)(grid_a * 255.0f));
				for (gx = -6; gx <= 6; gx++)
					SDL_RenderLine(ren, win_w * 0.5f + (float)gx * 48.0f * sc, tf.floor_y,
						win_w * 0.5f + (float)gx * 310.0f * sc, win_h);
			}
			hor_a = sinf(inv_lerpf(0.05f, 1.35f, t) * FS_INTRO_PI) * alpha_mul;
			if (hor_a > 0.01f)
				draw_fill_blend(ren, SDL_BLENDMODE_ADD, win_w * 0.5f - half_w, tf.floor_y - 1.5f * sc,
					half_w * 2.0f, 3.0f * sc, 0.22f, 0.85f, 1.0f, hor_a * 0.78f);
		}

		{
			/* Soft central atmospheric glow + earlier mist fade eliminates hard black cutout between inner pillars */
			float mist_u = ease_out_cubic(inv_lerpf(0.25f, 2.35f, t));
			draw_glow(ren, st->glow_tex, win_w * 0.5f, win_h * 0.48f,
				win_w * 0.48f, win_h * 0.56f, 0.08f, 0.34f, 0.58f, 0.38f * alpha_mul * (0.35f + 0.65f * mist_u));
			if (mist_u > 0.01f)
			{
				SDL_Rect mclip;
				mclip.x = (int)(win_w * 0.28f);
				mclip.y = 0;
				mclip.w = (int)(win_w * 0.44f);
				mclip.h = (int)(tf.floor_y + 6.0f * sc);
				if (mclip.w > 0 && mclip.h > 0)
				{
					SDL_SetRenderClipRect(ren, &mclip);
					draw_bg_slice(st, &tf, 0.28f, 0.72f, 0.0f, 0.76f, 0.0f, 0.0f, mist_u * 0.85f * alpha_mul);
					SDL_SetRenderClipRect(ren, NULL);
				}
			}
		}

		for (i = 0; i < 3; i++)
			draw_tier(st, &tf, t, sc, alpha_mul, &k_tiers[i]);
	}

	if (full_mix > 0.005f)
	{
		SDL_FRect dst;
		dst.x = tf.dx; dst.y = tf.dy; dst.w = tf.dw; dst.h = tf.dh;
		SDL_SetTextureAlphaMod(st->bg_tex, (Uint8)(full_mix * alpha_mul * 255.0f));
		SDL_RenderTexture(ren, st->bg_tex, NULL, &dst);
	}

	/* Soft atmospheric edge vignettes for crisp foreground contrast */
	fs_art_draw_vgrad(art, 0.0f, 0.0f, win_w, win_h * 0.26f, 1, 4, 10, (Uint8)(140.0f * alpha_mul), 0);
	fs_art_draw_vgrad(art, 0.0f, win_h * 0.74f, win_w, win_h * 0.26f, 1, 4, 10, 0, (Uint8)(145.0f * alpha_mul));
	fs_art_draw_hgrad(art, 0.0f, 0.0f, win_w * 0.14f, win_h, 1, 4, 10, (Uint8)(120.0f * alpha_mul), 1, 4, 10, 0);
	fs_art_draw_hgrad(art, win_w * 0.86f, 0.0f, win_w * 0.14f, win_h, 1, 4, 10, 0, 1, 4, 10, (Uint8)(120.0f * alpha_mul));

	/* Subtle hard-light construction ripples pulsed by the orbs */
	for (i = 0; i < 4; i++)
	{
		float rt = t - k_pulse_t[i];
		if (rt > 0.0f && rt < 1.15f)
		{
			float u = rt / 1.15f;
			float rr = (120.0f + ease_out_expo(u) * 860.0f) * sc;
			draw_ellipse_ring(ren, win_w * 0.5f, win_h * 0.46f, rr, rr * 0.34f,
				-0.22f, ((1.0f - u) * 3.5f + 0.8f) * sc, 42,
				0.22f, 0.85f, 1.0f, (1.0f - u) * 0.24f * alpha_mul);
		}
	}

	/* Floating bokeh dust motes */
	for (i = 0; i < 44; i++)
	{
		float seed = (float)i * 0.713f;
		float bx = fmodf(seed * 437.3f, win_w);
		float spd = (14.0f + fmodf(seed * 29.0f, 32.0f)) * sc;
		float by = fmodf(fmodf(seed * 311.7f, win_h) - t * spd + win_h * 8.0f, win_h);
		float px = bx + sinf(t * 0.65f + seed * 3.1f) * 14.0f * sc;
		float sz = (2.8f + fmodf(seed * 7.0f, 6.2f)) * sc;
		float ba = (0.14f + 0.32f * (0.5f + 0.5f * sinf(t * 1.4f + seed * 5.0f))) * alpha_mul;
		if (i % 5 == 0)
			draw_glow(ren, st->glow_tex, px, by, sz, sz, 0.98f, 0.75f, 0.14f, ba * 0.78f);
		else
			draw_glow(ren, st->glow_tex, px, by, sz, sz, 0.65f, 0.95f, 1.0f, ba * 0.72f);
	}

	/* 3. 4 Crystal Plasma Orbs + Silky Tapered Ribbons spinning continuously */
	{
		float orb_life = inv_lerpf(0.05f, 0.45f, t) * (1.0f - ease_in_cubic(inv_lerpf(2.74f, 2.96f, t))) * alpha_mul;
		if (orb_life > 0.01f)
		{
			struct fs_orb_pos pos[4];
			int order[4] = { 0, 1, 2, 3 };
			int a, b;
			for (i = 0; i < 4; i++) pos[i] = eval_orb_pos(i, t, win_w, win_h, sc);
			for (a = 0; a < 4; a++)
			{
				for (b = a + 1; b < 4; b++)
				{
					if (pos[order[b]].depth < pos[order[a]].depth)
					{
						int tmp = order[a]; order[a] = order[b]; order[b] = tmp;
					}
				}
			}
			for (a = 0; a < 4; a++)
			{
				int oi = order[a];
				float sprite_sz = 152.0f * pos[oi].scale * sc * orb_life;
				float oa = clampf_01(orb_life * lerpf(0.74f, 1.0f, (pos[oi].depth + 1.0f) * 0.5f));
				draw_orb_ribbon(ren, oi, t, win_w, win_h, sc,
					k_orb_rgb[oi][0], k_orb_rgb[oi][1], k_orb_rgb[oi][2], orb_life, 1.0f, 0.52f);
				draw_orb_ribbon(ren, oi, t, win_w, win_h, sc,
					1.0f, 1.0f, 1.0f, orb_life, 0.28f, 0.36f);
				if (st->orb_tex[oi])
				{
					SDL_FRect dst;
					dst.x = pos[oi].x - sprite_sz * 0.5f;
					dst.y = pos[oi].y - sprite_sz * 0.5f;
					dst.w = sprite_sz;
					dst.h = sprite_sz;
					SDL_SetTextureAlphaMod(st->orb_tex[oi], (Uint8)(oa * 255.0f));
					SDL_RenderTexture(ren, st->orb_tex[oi], NULL, &dst);
				}
			}
		}
	}

	/* 4. Optical Shockwave Ring + Anamorphic Flash at vortex surge (2.86s) */
	{
		float shock_t = t - 2.86f;
		float flash;
		if (shock_t > 0.0f && shock_t < 1.25f)
		{
			float su = shock_t / 1.25f;
			float rr = (80.0f + ease_out_expo(su) * 980.0f) * sc;
			draw_ellipse_ring(ren, win_w * 0.5f, win_h * 0.45f, rr, rr, 0.0f,
				((1.0f - su) * 9.0f + 1.5f) * sc, 48, 0.65f, 0.95f, 1.0f, (1.0f - su) * 0.60f * alpha_mul);
		}
		flash = expf(-powf((t - 2.86f) / 0.14f, 2.0f)) * 0.85f * alpha_mul;
		if (flash > 0.01f)
		{
			draw_glow(ren, st->glow_tex, win_w * 0.5f, win_h * 0.45f,
				win_w * 0.66f, win_h * 0.62f, 0.72f, 0.96f, 1.0f, flash * 0.85f);
			draw_fill_blend(ren, SDL_BLENDMODE_ADD, 0.0f, win_h * 0.45f - 10.0f * sc, win_w, 20.0f * sc,
				0.22f, 0.85f, 1.0f, flash * 0.85f);
			draw_fill_blend(ren, SDL_BLENDMODE_ADD, win_w * 0.18f, win_h * 0.45f - 2.0f * sc, win_w * 0.64f, 4.0f * sc,
				1.0f, 1.0f, 1.0f, flash * 0.88f);
		}
	}

	/* 5. Recentered [Hex-Shield Icon + Elevated FABER / Right-Aligned 75% LIVE] + Wet-Floor Reflection */
	{
		float icon_a = ease_out_cubic(inv_lerpf(2.88f, 3.36f, t)) * alpha_mul;
		if (icon_a > 0.01f)
		{
			float glide = ease_in_out_cubic(inv_lerpf(3.52f, 4.24f, t));
			float settle = ease_out_back(inv_lerpf(2.88f, 3.55f, t));
			float float_y = (t > 4.24f) ? (sinf((t - 4.24f) * 1.4f) * 5.0f * sc) : 0.0f;

			/* Exact visual dimensions derived from intro_wordmark.png bbox (203..1077 of 1280) */
			float icon_final_sz = 436.0f * sc;
			float icon_vis_w = 348.0f * sc;
			float lockup_gap = 40.0f * sc;
			float wm_draw_w = 900.0f * sc;
			float wm_draw_h = wm_draw_w * ((float)st->wm_h / (float)st->wm_w);
			float wm_vis_u0 = 203.0f / 1280.0f;
			float wm_vis_u1 = 1077.0f / 1280.0f;
			float wm_vis_w = wm_draw_w * (wm_vis_u1 - wm_vis_u0);
			float total_vis_w = icon_vis_w + lockup_gap + wm_vis_w;
			float left_edge = (win_w - total_vis_w) * 0.5f;
			float icon_final_x = left_edge + icon_vis_w * 0.5f;
			float wm_vis_x = left_edge + icon_vis_w + lockup_gap;
			float wm_dst_x = wm_vis_x - wm_draw_w * wm_vis_u0;
			float lockup_cy = win_h * 0.445f + float_y;
			float wm_dst_y = lockup_cy - wm_draw_h * 0.44f;

			float icon_sz = lerpf(496.0f * sc, icon_final_sz, glide) * lerpf(1.15f, 1.0f, clampf_01(settle));
			float ix = lerpf(win_w * 0.5f, icon_final_x, glide);
			float iy = lerpf(win_h * 0.45f, lockup_cy, glide);
			float wm_a = ease_out_cubic(inv_lerpf(3.72f, 4.28f, t)) * alpha_mul;
			float wm_wipe = inv_lerpf(3.72f, 4.48f, t);

			/* Wet-floor mirror reflection below FLOOR_Y */
			{
				SDL_Rect rclip;
				rclip.x = 0;
				rclip.y = (int)tf.floor_y;
				rclip.w = (int)win_w;
				rclip.h = (int)(win_h - tf.floor_y) + 2;
				if (rclip.h > 0)
				{
					SDL_SetRenderClipRect(ren, &rclip);
					draw_reflected_tex(ren, st->icon_tex, ix - icon_sz * 0.5f, iy - icon_sz * 0.5f,
						icon_sz, icon_sz, 0.0f, 1.0f, tf.floor_y, icon_a * 0.24f);
					if (wm_a > 0.01f && wm_wipe > 0.01f)
					{
						float wu = ease_out_cubic(wm_wipe);
						float sub_u1 = wm_vis_u0 + (wm_vis_u1 - wm_vis_u0) * wu;
						draw_reflected_tex(ren, st->wordmark_tex,
							wm_vis_x, wm_dst_y, wm_vis_w * wu, wm_draw_h,
							wm_vis_u0, sub_u1, tf.floor_y, wm_a * 0.24f);
					}
					SDL_SetRenderClipRect(ren, NULL);
				}
				draw_glow(ren, st->glow_tex, win_w * 0.5f, tf.floor_y + 10.0f * sc,
					420.0f * sc, 56.0f * sc, 0.22f, 0.85f, 1.0f, 0.16f * wm_a);
			}

			/* Soft cyan halo behind real Hex-Shield icon */
			draw_glow(ren, st->glow_tex, ix, iy,
				icon_sz * 0.68f, icon_sz * 0.68f, 0.22f, 0.85f, 1.0f,
				(0.28f + 0.06f * sinf(t * 2.2f)) * icon_a);

			{
				SDL_FRect idst;
				idst.x = ix - icon_sz * 0.5f;
				idst.y = iy - icon_sz * 0.5f;
				idst.w = icon_sz;
				idst.h = icon_sz;
				SDL_SetTextureAlphaMod(st->icon_tex, (Uint8)(icon_a * 255.0f));
				SDL_RenderTexture(ren, st->icon_tex, NULL, &idst);
			}

			/* Live cyan plasma comet orbiting the icon's -25° tilted ring */
			{
				float cos_r = cosf(-0.44f), sin_r = sinf(-0.44f);
				float rx = icon_sz * 0.405f, ry = icon_sz * 0.145f;
				float base_a = t * 2.15f;
				int k;
				for (k = 0; k < 14; k++)
				{
					float ang = base_a - (float)k * 0.078f;
					float lx = cosf(ang) * rx, ly = sinf(ang) * ry;
					float px = ix + lx * cos_r - ly * sin_r;
					float py = (iy + icon_sz * 0.006f) + lx * sin_r + ly * cos_r;
					float front = (sinf(ang) > 0.0f) ? 1.0f : 0.28f;
					float ka = (1.0f - (float)k / 14.0f) * 0.82f * front * icon_a;
					float kr = ((1.0f - (float)k / 16.0f) * (icon_sz * 0.044f) + 2.0f * sc) * 1.4f;
					draw_glow(ren, st->glow_tex, px, py, kr, kr, 0.35f, 0.90f, 1.0f, ka);
				}
			}

			/* Stacked FABER / LIVE wordmark wiping in cleanly */
			if (wm_a > 0.01f && wm_wipe > 0.01f)
			{
				float wu = ease_out_cubic(wm_wipe);
				SDL_FRect wsrc, wdst;
				float glint_u;
				wsrc.x = (float)st->wm_w * wm_vis_u0;
				wsrc.y = 0.0f;
				wsrc.w = (float)st->wm_w * (wm_vis_u1 - wm_vis_u0) * wu;
				wsrc.h = (float)st->wm_h;
				wdst.x = wm_dst_x + wm_draw_w * wm_vis_u0;
				wdst.y = wm_dst_y;
				wdst.w = wm_vis_w * wu;
				wdst.h = wm_draw_h;
				SDL_SetTextureAlphaMod(st->wordmark_tex, (Uint8)(wm_a * 255.0f));
				SDL_RenderTexture(ren, st->wordmark_tex, &wsrc, &wdst);

				glint_u = inv_lerpf(4.28f, 5.10f, t);
				if (glint_u > 0.0f && glint_u < 1.0f)
				{
					float gx = wm_vis_x + wm_vis_w * glint_u;
					draw_glow(ren, st->glow_tex, gx, lockup_cy - 30.0f * sc,
						90.0f * sc, 110.0f * sc, 0.80f, 0.97f, 1.0f,
						sinf(glint_u * FS_INTRO_PI) * 0.34f * wm_a);
				}
			}
		}
	}

	/* 6. Bottom background-loading telemetry hairline */
	draw_loading_bar(st, art, win_w, win_h, sc, t, alpha_mul);
}
