#ifndef FS_HUB_CHROME_H
#define FS_HUB_CHROME_H

#include <stddef.h>

#ifdef FS_HUB_CHROME_TEST_ONLY
typedef struct fs_frect_compat
{
	float x;
	float y;
	float w;
	float h;
} fs_chrome_rect;
#else
#include <SDL3/SDL.h>
typedef SDL_FRect fs_chrome_rect;
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum fs_hub_panel_id
{
	FS_PANEL_COMMUNITY = 0,
	FS_PANEL_PLAY = 1,
	FS_PANEL_LOBBIES = 2,
	FS_PANEL_WORKSHOP = 3,
	FS_PANEL_SPARTAN = 4,
	FS_PANEL_FIRETEAM = 5,
	FS_HUB_PANEL_COUNT = 6
};

struct fs_hub_panel_desc
{
	const char *num;
	const char *title;
	const char *tag3;
	const char *sub;
	unsigned char r, g, b;
};

struct fs_chrome_metrics
{
	float s;
	float top_h;
	float bot_h;
	float body_w;
	float body_h;
	fs_chrome_rect id_card;
	fs_chrome_rect btn_search, btn_dl, btn_audio, btn_settings, btn_fireteam;
	fs_chrome_rect btn_guide, btn_credits, btn_ver_pill, btn_bot_credits, btn_bot_bug;
	fs_chrome_rect fireteam_rail, drawer_rect;
	fs_chrome_rect credits_modal, live_modal;
	fs_chrome_rect guide_modal, guide_hdr, guide_content;
	fs_chrome_rect btn_guide_back, btn_guide_reload, btn_guide_ext, btn_guide_close;
	fs_chrome_rect hub_spine[FS_HUB_PANEL_COUNT];
	fs_chrome_rect hub_active;
	fs_chrome_rect hub_content;
};

const struct fs_hub_panel_desc *fs_hub_panel_get(int panel_idx);
float fs_clampf_val(float v, float lo, float hi);
void fs_hub_set_big_picture_scale(int enabled);
int fs_hub_is_big_picture_scale(void);
float fs_compute_ui_scale(float w, float h);
int fs_sc_px(float base, float s);
float fs_blade_curve_x(float t, float bow, int is_right);
float fs_blade_tab_ear(float t);
void fs_compute_chrome_metrics_raw(
	int active_drawer,
	float drawer_t,
	float w,
	float h,
	int hub_panel,
	struct fs_chrome_metrics *M);
void fs_compute_chrome_metrics(float w, float h, int hub_panel, struct fs_chrome_metrics *M);
int fs_hit_test_hub_blade_spine(const struct fs_chrome_metrics *M, int hub_panel, float win_w, float mx, float my);
void fs_format_local_clock_hhmm(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_HUB_CHROME_H */
