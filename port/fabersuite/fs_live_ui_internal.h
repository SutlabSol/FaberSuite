#ifndef FS_LIVE_UI_INTERNAL_H
#define FS_LIVE_UI_INTERNAL_H

#include "fs_live_ui.h"

struct fs_live_tab_desc
{
	const char *name;
	const char *tag3;
	const char *sub;
	unsigned char r;
	unsigned char g;
	unsigned char b;
};

struct fs_live_layout
{
	float s;
	float tab_w;
	float gap;
	float active_x;
	float active_y;
	float active_w;
	float active_h;
	float top_h;
	float cx;
	float cy;
	float cw;
	float ch;
	int hub_embed_mode;
	SDL_FRect spine[FS_LIVE_TAB_COUNT];
	SDL_FRect top_tab[FS_LIVE_TAB_COUNT];
	SDL_FRect btn_cr;
	SDL_FRect btn_sync;
	SDL_FRect btn_guide;
	SDL_FRect btn_close;
};

struct profile_boxes
{
	float left_w, right_x, right_w;
	float hero_h, auth_y, auth_h;
	float em_sz, em_x, em_y, info_x, info_w, bar_y;
	SDL_FRect btn_edit_tag;
	SDL_FRect pres_btn[3];
	SDL_FRect btn_copy_code, btn_copy_key, btn_open_cust;
	SDL_FRect btn_restore_hw;
	SDL_FRect tog_signin, tog_create, tog_code;
	SDL_FRect in_user, in_pass, in_prof, in_code, btn_auth_submit, btn_link_pc, btn_sync_saves, btn_sign_out;
	SDL_FRect c_in_user, c_in_code, c_in_pass, btn_gen_code, btn_copy_dev_code, btn_code_login, btn_code_reset;
	SDL_FRect btn_jump_games, btn_full_prof;
};

/* Shared helpers in fs_live_ui.c / fs_main.c */
extern unsigned long fs_now_ms(void);
int lu_pt_in(float mx, float my, float x, float y, float w, float h);
int lu_pt_in_rc(float mx, float my, const SDL_FRect *rc);
int lu_px(float base, float s);
float lu_clampf(float v, float lo, float hi);
int lu_collect_other_online(const struct fs_faberlive_state *live, int out_idx[FS_MAX_FRIENDS]);
int lu_is_existing_friend(const struct fs_faberlive_state *live, const struct fs_friend_entry *fe);
void lu_draw_live_panel(
	const struct fs_live_ui_state *ui,
	const struct fs_overlay_theme_mgr *ov_themes,
	struct fs_art_ctx *art,
	int bmp_slot,
	float x, float y, float w, float h, float rad,
	unsigned char bg_r, unsigned char bg_g, unsigned char bg_b, unsigned char bg_a,
	unsigned char br_r, unsigned char br_g, unsigned char br_b, unsigned char br_a,
	int glow);
void lu_draw_text_wrapped_2(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float x, float y,
	int px_size,
	unsigned char r, unsigned char g, unsigned char b,
	float max_w,
	float line_h,
	int *out_lines);
void lu_draw_text_wrapped_n(
	struct fs_art_ctx *art,
	int font_id,
	const char *text,
	float x, float y,
	int px_size,
	unsigned char r, unsigned char g, unsigned char b,
	float max_w,
	float line_h,
	int max_lines,
	int *out_lines);
void lu_draw_scrollbar(
	struct fs_art_ctx *art,
	float x, float y, float h, float s,
	int scroll_idx, int visible_cnt, int total_cnt,
	unsigned char r, unsigned char g, unsigned char b);
void lu_compute_layout(float x, float y, float w, float h, int active, int hub_embed_mode, struct fs_live_layout *L);

/* fs_live_ui_customize.c */
void fs_live_ui_render_customize(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my);
int fs_live_ui_click_customize(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my,
	char *out_toast,
	size_t toast_sz);

/* fs_live_ui_social.c */
void lu_compute_chat_room_pills(const struct fs_live_layout *L, SDL_FRect out_rc[FS_ROOM_COUNT]);
int fs_live_ui_chat_unread_total(const struct fs_live_ui_state *ui);
void fs_live_ui_render_friends(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my);
int fs_live_ui_click_friends(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my,
	char *out_toast,
	size_t toast_sz);
void fs_live_ui_render_chat(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my);
int fs_live_ui_click_chat(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my,
	char *out_toast,
	size_t toast_sz);

/* fs_live_ui_messages.c */
void fs_live_ui_render_messages(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my);
int fs_live_ui_click_messages(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my,
	char *out_toast,
	size_t toast_sz);
void fs_live_ui_render_recent_blocked(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my);
int fs_live_ui_click_recent_blocked(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my,
	char *out_toast,
	size_t toast_sz);

void fs_live_ui_open_report(
	struct fs_live_ui_state *ui,
	const char *target_id,
	const char *target_name,
	const char *surface,
	const char *context_ref);
void fs_live_ui_render_report_modal(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	float x, float y, float w, float h, float s,
	float mx, float my);
int fs_live_ui_click_report_modal(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	float x, float y, float w, float h, float s,
	float mx, float my,
	char *out_toast,
	size_t toast_sz);

#endif /* FS_LIVE_UI_INTERNAL_H */
