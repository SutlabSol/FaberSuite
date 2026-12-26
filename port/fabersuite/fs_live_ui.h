#ifndef FS_LIVE_UI_H
#define FS_LIVE_UI_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_cosmetics.h"
#include "fs_editions.h"
#include "fs_faberlive.h"
#include "fs_overlay_theme.h"
#include "fs_pack_workshop.h"
#include "fs_setup.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FS_LIVE_TAB_COUNT 8

enum fs_live_tab
{
	FS_LIVE_TAB_PROFILE   = 0,
	FS_LIVE_TAB_CUSTOMIZE = 1,
	FS_LIVE_TAB_FRIENDS   = 2,
	FS_LIVE_TAB_GAMES     = 3,
	FS_LIVE_TAB_STATS     = 4,
	FS_LIVE_TAB_CHAT      = 5,
	FS_LIVE_TAB_PACKS     = 6,
	FS_LIVE_TAB_THEMES    = 7
};

struct fs_voice_ctx;

enum fs_live_ui_action
{
	FS_LIVE_ACT_NONE = 0,
	FS_LIVE_ACT_CLOSE = 1,
	FS_LIVE_ACT_OPEN_GUIDE = 2,
	FS_LIVE_ACT_OPEN_SETUP = 3,
	FS_LIVE_ACT_LAUNCH_EDITION = 4,
	FS_LIVE_ACT_TOAST = 5,
	FS_LIVE_ACT_THEME_CHANGED = 6,
	FS_LIVE_ACT_JOIN_FRIEND = 7
};

struct fs_live_ui_state
{
	int active_tab;
	int hub_embed_mode;     /* 0=full overlay/modal, 1=Hub FaberLive (Pro/Frn/Sta/Cht), 2=Hub Customize */

	/* FaberCE Cosmetics Studio state */
	int custom_subtab;      /* 0=Emblem, 1=Nameplate & Clan, 2=Seasons, 3=Biped & Armor */
	int emblem_filter;      /* 0=All (196), 1=Classic (24), 2=Framed (140), 3=Season 2 (32) */
	int emblem_page;
	int emblem_color_slot;  /* 0=Primary, 1=Secondary, 2=Background */
	int fg_preview_id;      /* -1=equipped, else previewing locked S2 emblem */
	int np_pack_tab;        /* 0=Base Game (84), 1..N=Installed Packs */
	int np_filter;          /* Base: 0=All..3=Flags/Ev; Pack: S1(All/Lib/Term/Owned), S2(All/Fronts/Factions/Mythic) */
	int np_page;
	int np_preview_id;      /* -1=equipped, else previewing np_id >= 0 */
	int season_cat_tab;     /* 0=S1 Plates, 1=S2 Plates, 2=S2 Emblems, 3=Visors, 4=Armor FX, 5=Wpn Skins, 6=Armor Skins */
	int season_tier_filter; /* 0=All, 1..5=Tier 1..5 */
	int season_page;
	int visor_preview_id;   /* -1=equipped, else previewing locked visor style */
	int fx_preview_id;      /* -1=equipped, else previewing locked armor FX */
	int wskin_preview_id;   /* -1=equipped, else previewing locked weapon skin */
	int askin_preview_id;   /* -1=equipped, else previewing locked armor skin */
	int armor_color_slot;   /* 0=Primary, 1=Secondary, 2=Visor */
	int armor_game_tab;     /* 0=Halo CE, 1=Halo 2, 2=Halo 3, 3=ODST, 4=Reach */
	int stats_game_tab;     /* 0=All, 1..5=per-game */
	int editing_clan;
	char clan_input[8];
	int clan_cursor;

	/* Profile Gamertag + HaloStats.cc Account Sign-In inputs */
	int editing_tag;
	char tag_input[40];
	int tag_cursor;
	int auth_focus;         /* 0=none, 1=user, 2=pass, 3=profile, 4=6-digit code */
	int auth_register_mode; /* 0=sign in, 1=create account */
	int auth_code_mode;     /* 0=user/pass, 1=6-digit hardware code / password reset */
	char auth_user_input[40];
	int auth_user_cursor;
	char auth_pass_input[64];
	int auth_pass_cursor;
	char auth_prof_input[40];
	int auth_prof_cursor;
	char auth_code_input[12];
	int auth_code_cursor;

	/* Friends, Messages, Recent, Blocked, Motto, Chat & Themes state */
	int friends_subtab;     /* 0=Friends & Online, 1=Messages & Voice, 2=Recent & Blocked */
	int friend_input_focus;
	char friend_input[64];
	int friend_cursor;
	int friends_scroll;
	int online_scroll;
	char dm_target_id[24];
	char dm_target_name[40];
	char dm_input[280];
	int dm_cursor;
	int dm_input_focus;
	int dm_scroll;
	int recent_scroll;
	int blocked_scroll;
	int blocked_filter;     /* 0=All, 1=Voice Muted, 2=Chat Muted, 3=Blocked */
	int chat_peek_muted;    /* 0=hide muted messages, 1=show faded */
	int friends_safety_idx; /* -1=none, else expanded row index */
	int report_open;
	char report_target_id[24];
	char report_target_name[40];
	char report_surface[20];
	char report_context_ref[64];
	int report_category;    /* 0..5 */
	char report_notes[204];
	int report_notes_cursor;
	int report_also_block;  /* default 1 */
	int editing_motto;
	char motto_input[68];
	int motto_cursor;
	char pending_join_addr[240];
	char pending_join_game[32];
	struct fs_voice_ctx *voice_ref;
	int preview_messages;
	int preview_recent;
	char chat_input[180];
	int chat_cursor;
	int chat_scroll;
	int chat_pinned_bottom;
	int chat_unread[FS_ROOM_COUNT];
	long chat_last_seen_id[FS_ROOM_COUNT];
	int chat_selected_player;
	int themes_scroll;

	/* In-Game Guide Overlay context (100% uniform curved Halo CE Guide Blade) */
	int overlay_active;
	int overlay_ed_idx;
	int overlay_is_external;
	char overlay_game_title[64];
	int guide_sub_open;     /* 0=compact curved Guide Blade only, 1=expanded secondary sub-blade */
	int guide_sel_row;      /* 0..5 uniform rows */
	int guide_focus_zone;   /* 0=primary Guide Blade rows, 1=open sub-blade */
	int stats_game_sel;     /* 0=OVERALL, 1=FABERCE, 2=OPENFORGE, 3=H2, 4=H3, 5=ODST, 6=REACH */
	float guide_sub_anim_t; /* 0..1 smooth extension of secondary sub-blade */
	unsigned long guide_sub_anim_ms;
	int sub_focus_idx;
	int sub_focus_col;
	char quick_chat_input[160];
	int quick_chat_cursor;
	int quick_chat_focus;
};

enum fs_guide_nav_cmd
{
	FS_NAV_UP = 0,
	FS_NAV_DOWN = 1,
	FS_NAV_LEFT = 2,
	FS_NAV_RIGHT = 3,
	FS_NAV_ACCEPT = 4,
	FS_NAV_BACK = 5,
	FS_NAV_LB = 6,
	FS_NAV_RB = 7,
	FS_NAV_Y_HUB = 8,
	FS_NAV_X_WEB = 9
};

enum fs_live_guide_act
{
	FS_GUIDE_ACT_NONE = 0,
	FS_GUIDE_ACT_RESUME = 1,
	FS_GUIDE_ACT_RETURN_HUB = 2,
	FS_GUIDE_ACT_WEB_GUIDE = 3,
	FS_GUIDE_ACT_TOGGLE_MUTE = 4,
	FS_GUIDE_ACT_CYCLE_THEME = 5,
	FS_GUIDE_ACT_SUB_TOGGLED = 6,
	FS_GUIDE_ACT_TOAST = 7,
	FS_GUIDE_ACT_THEME_CHANGED = 8,
	FS_GUIDE_ACT_JOIN_FRIEND = 9
};

void fs_live_ui_init(struct fs_live_ui_state *ui);
void fs_live_ui_tick(struct fs_live_ui_state *ui, const struct fs_faberlive_state *live);
int fs_live_ui_handle_guide_nav(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	struct fs_config *cfg,
	const char *toml_path,
	int cmd,
	char *out_toast,
	size_t toast_sz);

void fs_live_ui_render(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	float x, float y, float w, float h,
	float mx, float my);

int fs_live_ui_handle_click(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	struct fs_config *cfg,
	const char *toml_path,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	float mx, float my,
	float x, float y, float w, float h,
	int *out_edition_idx,
	char *out_toast,
	size_t toast_sz);

int fs_live_ui_text_active(const struct fs_live_ui_state *ui, const struct fs_pack_workshop_state *packs);
void fs_live_ui_handle_text_input(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs, const char *text);
void fs_live_ui_handle_backspace(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs);
void fs_live_ui_handle_tab(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs);
void fs_live_ui_handle_paste(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs, const char *clip);
void fs_live_ui_handle_wheel(struct fs_live_ui_state *ui, struct fs_pack_workshop_state *packs, int wheel_y);
int fs_live_ui_handle_return(struct fs_live_ui_state *ui, struct fs_faberlive_state *live);

/* Uniform curved Halo CE [Alt+F1] Guide Blade API */
void fs_live_ui_compute_guide_geom(
	float win_w, float win_h, int sub_open,
	float *out_s, float *out_guide_w,
	float *out_sub_seam_x, float *out_sub_right_x,
	float *out_bump_cy, float *out_bump_r, float *out_bow);
int fs_live_ui_guide_row_to_tab(int row);
void fs_live_ui_guide_select_row(struct fs_live_ui_state *ui, int row, int toggle_close);
void fs_live_ui_render_guide_overlay(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	float mon_w, float mon_h,
	int is_preview,
	int ui_muted,
	float mx, float my);
int fs_live_ui_handle_guide_overlay_click(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_pack_workshop_state *packs,
	struct fs_config *cfg,
	const char *toml_path,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	float mx, float my,
	float mon_w, float mon_h,
	int *out_edition_idx,
	char *out_toast,
	size_t toast_sz);

#ifdef __cplusplus
}
#endif

#endif /* FS_LIVE_UI_H */
