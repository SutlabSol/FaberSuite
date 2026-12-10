#include "cseries.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_group.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.h"
#include "stubbs_faber_cosmetics.h"
#include "stubbs_hud_art.h"
#include <string.h>

struct stubbs_faber_cosmetics_cfg
{
	int valid;
	int fg;
	int bg;
	int sec;
	int c1;
	int c2;
	int c3;
	int np;
	unsigned long stamp;
};

int stubbs_cosmetics_io_poll(struct stubbs_faber_cosmetics_cfg *out_cfg);
int stubbs_cosmetics_io_load_nameplate(int np_id, unsigned long *out_argb, int w, int h);
int stubbs_cosmetics_io_build_emblem(int fg, int bg, int sec, int c1, int c2, int c3, unsigned long *out_argb64);

static struct bitmap_data *s_sf_np_bmp = NULL;
static struct bitmap_data *s_sf_em_bmp = NULL;
static unsigned long s_sf_stamp = 0xFFFFFFFFUL;
static int s_sf_has_np = 0;
static int s_sf_has_em = 0;

static void sf_ensure_bitmaps(void)
{
	struct stubbs_faber_cosmetics_cfg cfg;

	memset(&cfg, 0, sizeof(cfg));
	if (!stubbs_cosmetics_io_poll(&cfg))
		return;
	if (s_sf_stamp == cfg.stamp)
		return;
	s_sf_stamp = cfg.stamp;

	if (!s_sf_np_bmp)
		s_sf_np_bmp = bitmap_2d_new(512, 128, 0, 11);
	if (s_sf_np_bmp && s_sf_np_bmp->base_address)
	{
		s_sf_has_np = stubbs_cosmetics_io_load_nameplate(cfg.np, (unsigned long *)s_sf_np_bmp->base_address, 512, 128);
		if (s_sf_has_np)
			bitmap_rebuild(s_sf_np_bmp);
	}

	if (!s_sf_em_bmp)
		s_sf_em_bmp = bitmap_2d_new(64, 64, 0, 11);
	if (s_sf_em_bmp && s_sf_em_bmp->base_address)
	{
		s_sf_has_em = stubbs_cosmetics_io_build_emblem(cfg.fg, cfg.bg, cfg.sec, cfg.c1, cfg.c2, cfg.c3,
			(unsigned long *)s_sf_em_bmp->base_address);
		if (s_sf_has_em)
			bitmap_rebuild(s_sf_em_bmp);
	}
}

static void sf_draw_bmp_quad(struct bitmap_data *bmp, float x0, float y0, float x1, float y1, unsigned long color_argb)
{
	struct rasterizer_dynamic_screen_geometry_parameters params;
	struct dynamic_screen_vertex verts[4];
	int i;

	if (!bmp || x1 <= x0 || y1 <= y0)
		return;
	memset(&params, 0, sizeof(params));
	params.map[0] = bmp;
	params.map_texture_scale[0].i = params.map_texture_scale[0].j = 1.0f;
	params.map_scale[0].i = params.map_scale[0].j = 1.0f;
	params.framebuffer_blend_function = 0;
	for (i = 0; i < 4; i++)
	{
		int right = ((i + 1) & 2) != 0;
		int bottom = i > 1;
		verts[i].position.x = right ? x1 : x0;
		verts[i].position.y = bottom ? y1 : y0;
		verts[i].texture_coordinates.x = right ? 1.0f : 0.0f;
		verts[i].texture_coordinates.y = bottom ? 1.0f : 0.0f;
		verts[i].color = color_argb;
	}
	rasterizer_psuedo_dynamic_screen_quad_draw(&params, verts);
}

void stubbs_faber_scoreboard_draw_row(
	short x0, short y0, short x1, short y1,
	short emblem_x, short emblem_y, short emblem_size,
	float alpha)
{
	unsigned long a_np, a_em;

	if (alpha <= 0.01f)
		return;
	if (alpha > 1.0f) alpha = 1.0f;
	sf_ensure_bitmaps();

	a_np = (unsigned long)(alpha * 168.0f + 0.5f);
	if (a_np > 255UL) a_np = 255UL;
	a_em = (unsigned long)(alpha * 255.0f + 0.5f);
	if (a_em > 255UL) a_em = 255UL;

	if (s_sf_has_np && s_sf_np_bmp)
	{
		unsigned long a_sc = (unsigned long)(alpha * 92.0f + 0.5f);
		if (a_sc > 255UL) a_sc = 255UL;
		sf_draw_bmp_quad(s_sf_np_bmp, (float)x0, (float)y0, (float)x1, (float)y1, (a_np << 24) | 0x00FFFFFFUL);
		stubbs_hud_art_draw_rect((float)x0, (float)y0, (float)x1, (float)y1, (a_sc << 24) | 0x00060E18UL);
	}
	if (s_sf_has_em && s_sf_em_bmp && emblem_size > 0)
	{
		sf_draw_bmp_quad(s_sf_em_bmp,
			(float)emblem_x, (float)emblem_y,
			(float)(emblem_x + emblem_size), (float)(emblem_y + emblem_size),
			(a_em << 24) | 0x00FFFFFFUL);
	}
}
