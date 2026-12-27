#ifndef FS_ART_H
#define FS_ART_H

#include <SDL3/SDL.h>
#include "fs_editions.h"
#include "fs_config.h"

#ifdef __cplusplus
extern "C" {
#endif

enum fs_font_id
{
	FS_FONT_REGULAR = 0,
	FS_FONT_BOLD = 1,
	FS_FONT_HALO = 2
};

struct fs_theme_palette
{
	const char *name;
	const char *short_name;
	unsigned char bg_r, bg_g, bg_b;             /* window clear & atmospheric wash */
	unsigned char chrome_r, chrome_g, chrome_b; /* top/bottom bar & main modal dark glass */
	unsigned char panel_r, panel_g, panel_b;    /* sub-panel / card scrim dark glass */
	unsigned char surf_r, surf_g, surf_b;       /* nested row / input surface */
	unsigned char border_r, border_g, border_b; /* idle border */
	unsigned char pri_r, pri_g, pri_b;          /* primary accent (Halo CE ice blue, etc.) */
	unsigned char sec_r, sec_g, sec_b;          /* secondary accent (pale cyan / visor gold) */
	unsigned char txt_r, txt_g, txt_b;          /* primary text */
	unsigned char mut_r, mut_g, mut_b;          /* muted/subtitle text */
	unsigned char scan_alpha;                   /* subtle hologram scanline intensity (10..22) */
	unsigned char wash_top_a, wash_bot_a;       /* backdrop atmospheric vignette/tint */
};

#define FS_TEXT_CACHE_CAP 512

struct fs_text_cache_entry
{
	unsigned long long hash;
	int px_size;
	int font_id;
	SDL_Texture *tex;
	int w;
	int h;
	unsigned long last_used;
	char text[256];
};

struct fs_art_ctx
{
	SDL_Renderer *renderer;
	unsigned char *font_buf[3];
	size_t font_sz[3];
	void *font_info[3]; /* stbtt_fontinfo* */
	int font_ready[3];
	void *base_font_info[3];
	int base_font_ready[3];

	int theme_id;
	struct fs_theme_palette theme;

	SDL_Texture *bg_tex;
	SDL_Texture *card_art[FS_EDITION_COUNT];
	SDL_Texture *mantlecs_icon;
	SDL_Texture *preset_tex[6];
	SDL_Texture *round_fill_tex;
	SDL_Texture *round_stroke_tex;
	SDL_Texture *round_shadow_tex;
	SDL_Texture *brushed_tex;
	int com_initialized;

	struct fs_text_cache_entry text_cache[FS_TEXT_CACHE_CAP];
	unsigned long frame_tick;
};

int fs_art_init(struct fs_art_ctx *art, SDL_Renderer *renderer, const char *suite_root);
void fs_art_set_theme(struct fs_art_ctx *art, int theme_id);
void fs_art_apply_custom_palette(struct fs_art_ctx *art, const struct fs_theme_palette *pal);
void fs_art_clear_text_cache(struct fs_art_ctx *art);
void fs_art_override_fonts(struct fs_art_ctx *art, void *const info[3], const int ready[3]);
void fs_art_restore_fonts(struct fs_art_ctx *art);
const struct fs_theme_palette *fs_art_get_theme(const struct fs_art_ctx *art);
const struct fs_theme_palette *fs_art_theme_palette_by_id(int theme_id);
void fs_art_shutdown(struct fs_art_ctx *art);
void fs_art_begin_frame(struct fs_art_ctx *art);

int fs_art_measure_text(struct fs_art_ctx *art, int font_id, int px_size, const char *text);
unsigned char *fs_art_load_image_rgba(const char *path, int *out_w, int *out_h);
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
	float max_w);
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
	float max_w);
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
	float max_h);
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
	float max_h);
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
	int emboss);

void fs_art_fill_rect(SDL_Renderer *ren, float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void fs_art_draw_rect(SDL_Renderer *ren, float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void fs_art_draw_panel(
	SDL_Renderer *ren,
	float x, float y, float w, float h,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow);
void fs_art_draw_rounded_box(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void fs_art_draw_rounded_outline(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void fs_art_draw_shadow(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float spread, float radius, unsigned char alpha);
void fs_art_draw_vgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_top, unsigned char a_bot);
int fs_art_rgb_is_bright(unsigned char r, unsigned char g, unsigned char b);
void fs_art_draw_vgrad2(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1);
void fs_art_draw_hgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1);
void fs_art_draw_rounded_vgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1);
void fs_art_draw_rounded_hgrad(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char r0, unsigned char g0, unsigned char b0, unsigned char a0,
	unsigned char r1, unsigned char g1, unsigned char b1, unsigned char a1);
void fs_art_draw_rounded_top_gloss(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius, float frac,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_top, unsigned char a_bot);
void fs_art_draw_rounded_bottom_vignette(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius, float frac,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_top, unsigned char a_bot);
void fs_art_draw_rounded_top_texture(
	struct fs_art_ctx *art,
	SDL_Texture *tex,
	float x, float y, float w, float h, float radius,
	unsigned char mod_r, unsigned char mod_g, unsigned char mod_b, unsigned char alpha);
void fs_art_draw_radial_glow(
	struct fs_art_ctx *art,
	float cx, float cy, float rx, float ry,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char a_center);
void fs_art_draw_xbox_dot(
	struct fs_art_ctx *art,
	float cx, float cy, float radius,
	const char *letter,
	unsigned char r, unsigned char g, unsigned char b);
void fs_art_draw_blade_chrome_spine(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float rad,
	int is_right, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *num, const char *title, float s);
float fs_art_blade_curve_x(float t, float bow, int is_right);
float fs_art_blade_tab_ear(float t);
float fs_art_guide_spine_x(float base_x, float y, float h, float bow, float bump_cy, float bump_r);
void fs_art_draw_brushed_overlay(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char alpha);
void fs_art_draw_curved_blade_spine(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int is_right, int depth_ord, int is_edge_flush, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *num, const char *title, float s);
void fs_art_draw_curved_blade_spine_ex(
	struct fs_art_ctx *art,
	float lead_base_x, float y, float w, float h,
	float curve_dir, int depth_ord, int is_edge_flush, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *title, float s);
void fs_art_draw_curved_page_wipe(
	struct fs_art_ctx *art,
	SDL_Texture *page_tex,
	float tex_w, float tex_h,
	float top_y, float body_h,
	float lead_x, float end_lead_x,
	float clip_l, float clip_r,
	int going_right, float at,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	const char *title, float s);
void fs_art_draw_curved_bezel_bar(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int is_top, int is_classic, float s);
void fs_art_draw_blades_focus_card(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float rad,
	int ce_style,
	unsigned char glow_r, unsigned char glow_g, unsigned char glow_b,
	int hovered);
void fs_art_draw_ring_of_light(
	struct fs_art_ctx *art,
	float cx, float cy, float radius,
	unsigned char r, unsigned char g, unsigned char b,
	int active_quads);
void fs_art_draw_curved_guide_shell(
	struct fs_art_ctx *art,
	float guide_w, float h,
	float bow, float bump_cy, float bump_r,
	int ce_style,
	unsigned char ring_r, unsigned char ring_g, unsigned char ring_b,
	float s);
void fs_art_draw_curved_subblade_shell(
	struct fs_art_ctx *art,
	float seam_x, float right_x, float top_y, float bot_y,
	float bow, int ce_style,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	float s);
void fs_art_draw_scanlines(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	float step, unsigned char alpha_scale);
void fs_art_draw_rounded_scanlines(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	float step, unsigned char alpha_scale);
void fs_art_draw_ce_brackets(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	float arm, float thick,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void fs_art_draw_visor_bar(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void fs_art_draw_ring_emblem(
	struct fs_art_ctx *art,
	float cx, float cy, float radius,
	unsigned char r, unsigned char g, unsigned char b,
	unsigned char sec_r, unsigned char sec_g, unsigned char sec_b);
void fs_art_draw_cover_texture(
	struct fs_art_ctx *art,
	SDL_Texture *tex,
	float x, float y, float w, float h, float radius,
	unsigned char mod_r, unsigned char mod_g, unsigned char mod_b, unsigned char alpha);
void fs_art_draw_glass_panel(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow);
void fs_art_draw_ce_panel(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	unsigned char bg_a, int glow, int scanlines);
void fs_art_draw_ce_focus_pill(
	struct fs_art_ctx *art,
	float x, float y, float w, float h, float radius,
	int active, int hovered,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b);
void fs_art_draw_pill(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const char *label,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	unsigned char txt_r, unsigned char txt_g, unsigned char txt_b,
	int bold, int px_size);
void fs_art_draw_toggle(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int checked, int hovered,
	unsigned char ar, unsigned char ag, unsigned char ab);
void fs_art_edition_accent(int edition_idx, unsigned char *r, unsigned char *g, unsigned char *b);
int fs_art_button(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const char *label,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size);
int fs_art_pill_button(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const char *label,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size);
int fs_art_split_button_half(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	int is_right_half,
	const char *label,
	int chevron_dir,
	int hovered,
	int active,
	unsigned char acc_r, unsigned char acc_g, unsigned char acc_b,
	int px_size);

#ifdef __cplusplus
}
#endif

#endif /* FS_ART_H */
