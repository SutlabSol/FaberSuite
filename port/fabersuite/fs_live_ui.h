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

enum fs_live_ui_action
{
	FS_LIVE_ACT_NONE = 0,
	FS_LIVE_ACT_CLOSE = 1,
	FS_LIVE_ACT_OPEN_GUIDE = 2,
	FS_LIVE_ACT_OPEN_SETUP = 3,
	FS_LIVE_ACT_LAUNCH_EDITION = 4,
	FS_LIVE_ACT_TOAST = 5,
	FS_LIVE_ACT_THEME_CHANGED = 6
};

struct fs_live_ui_state
{
	int active_tab;
	int hub_embed_mode;     /* 0=full overlay/modal, 1=Hub FaberLive (Pro/Frn/Sta/Cht), 2=Hub Customize */

	/* FaberCE Cosmetics Studio state */
	int custom_subtab;      /* 0=Emblem, 1=Nameplate, 2=Armor & Clan, 3=Seasons */
	int emblem_filter;      /* 0=All, 1=Halo 3, 2=Halo 4 */
	int emblem_page;
	int emblem_color_slot;  /* 0=Primary, 1=Secondary, 2=Background */
	int np_pack_tab;        /* 0=Base Game (84), 1..N=Installed Packs */
	int np_filter;          /* Base: 0=All,1=Core,2=Weapons,3=Flags; Pack: 0=All,1=Library,2=Terminals,3=Owned */
	int np_page;
	int np_preview_id;      /* -1=equipped, else previewing np_id >= 0 */
	int season_tier_filter; /* 0=All, 1..5=Tier 1..5 */
	int season_page;
	int armor_color_slot;   /* 0=Primary, 1=Secondary, 2=Visor */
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

	/* Friends, Chat & Themes state */
	int friend_input_focus;
	char friend_input[64];
	int friend_cursor;
	int friends_scroll;
	int online_scroll;
	char chat_input[180];
	int chat_cursor;
	int chat_scroll;
	int themes_scroll;

	/* In-Game Guide Overlay context */
	int overlay_active;
	int overlay_ed_idx;
	int overlay_is_external;
	char overlay_game_title[64];
};

void fs_live_ui_init(struct fs_live_ui_state *ui);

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

#ifdef __cplusplus
}
#endif

#endif /* FS_LIVE_UI_H */
