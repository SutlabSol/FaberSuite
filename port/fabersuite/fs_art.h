#ifndef FS_ART_H
#define FS_ART_H

#include <SDL3/SDL.h>
#include "fs_editions.h"

#ifdef __cplusplus
extern "C" {
#endif

enum fs_font_id
{
	FS_FONT_REGULAR = 0,
	FS_FONT_BOLD = 1
};

#define FS_TEXT_CACHE_CAP 384

struct fs_text_cache_entry
{
	unsigned long long hash;
	int px_size;
	int font_id;
	SDL_Texture *tex;
	int w;
	int h;
	unsigned long last_used;
	char text[160];
};

struct fs_art_ctx
{
	SDL_Renderer *renderer;
	unsigned char *font_buf[2];
	size_t font_sz[2];
	void *font_info[2]; /* stbtt_fontinfo* */
	int font_ready[2];

	SDL_Texture *bg_tex;
	SDL_Texture *card_art[FS_EDITION_COUNT];
	SDL_Texture *round_fill_tex;
	SDL_Texture *round_stroke_tex;
	SDL_Texture *round_shadow_tex;
	int com_initialized;

	struct fs_text_cache_entry text_cache[FS_TEXT_CACHE_CAP];
	unsigned long frame_tick;
};

int fs_art_init(struct fs_art_ctx *art, SDL_Renderer *renderer, const char *suite_root);
void fs_art_shutdown(struct fs_art_ctx *art);
void fs_art_begin_frame(struct fs_art_ctx *art);

int fs_art_measure_text(struct fs_art_ctx *art, int font_id, int px_size, const char *text);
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

#ifdef __cplusplus
}
#endif

#endif /* FS_ART_H */
