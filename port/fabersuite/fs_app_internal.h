#ifndef FS_APP_INTERNAL_H
#define FS_APP_INTERNAL_H

#include "fs_version.h"
#include "fs_config.h"
#include "fs_editions.h"
#include "fs_credits.h"
#include "fs_credits_generated.h"
#include "fs_bug_report.h"
#include "fs_faberlive.h"
#include "fs_cloud_saves.h"
#include "fs_cosmetics.h"
#include "fs_model3d.h"
#include "fs_live_ui.h"
#include "fs_art.h"
#include "fs_custom_games.h"
#include "fs_importers.h"
#include "fs_migrator.h"
#include "fs_overlay_theme.h"
#include "fs_pack_workshop.h"
#include "fs_theme_workshop.h"
#include "fs_downloads.h"
#include "fs_setup.h"
#include "fs_updater.h"
#include "fs_audio.h"
#include "fs_discord.h"
#include "fs_social_v4.h"
#include "fs_fileshare.h"
#include "fs_onboarding.h"
#include "fs_loadouts.h"
#include "fs_palette.h"
#include "fs_map_vault.h"
#include "fs_theme_studio.h"
#include "fs_welcome.h"
#include "fs_intro.h"
#include "fs_hub_chrome.h"
#include "fs_voice.h"
#include "fs_platform.h"
#include "fs_game_asset_cache.h"
#include "fs_backend_api.h"
#include "rmlui_bridge/fs_rml_bridge.h"
#include "shared_forge_packs.h"

#include <SDL3/SDL.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

enum fs_active_screen
{
	FS_SCREEN_MAIN = 0,
	FS_SCREEN_CREDITS = 2,
	FS_SCREEN_LIVE = 3,
	FS_SCREEN_WELCOME = 4,
	FS_SCREEN_BUG_REPORT = 5
};

struct fs_play_row
{
	int kind; /* 0=builtin edition, 1=custom game, 2=more editions toggle */
	int idx;  /* ed_idx, cg_idx, or hidden_count */
};

enum fs_x360_toast_kind
{
	FS_X360_TOAST_FRIEND_REQ = 0,
	FS_X360_TOAST_FRIEND_ONLINE = 1,
	FS_X360_TOAST_VOICE_MSG = 2,
	FS_X360_TOAST_GAME_INVITE = 3,
	FS_X360_TOAST_ACHIEVEMENT = 4
};

struct fs_x360_toast
{
	int kind;
	char title[64];
	char subtitle[96];
	char actor_id[32];
	char join_game[24];
	char join_addr[240];
	long ref_id;
	int has_emblem;
	int emblem_fg, emblem_bg, emblem_toggle, emblem_c1, emblem_c2, emblem_c3;
};

struct fs_app
{
	SDL_Window *window;
	SDL_Renderer *renderer;
	int win_w;
	int win_h;
	float mx;
	float my;

	char suite_root[600];
	char toml_path[600];
	struct fs_config cfg;
	struct fs_edition_runtime rt[FS_EDITION_COUNT];

	int vis_indices[FS_EDITION_COUNT];
	int vis_count;
	int hub_panel;         /* enum fs_hub_panel_id */
	int prev_hub_panel;    /* previous panel for cross-screen blade glide */
	int selected_list_idx; /* Index into built-in/custom/extra rows */
	int list_scroll;
	int play_build_menu_open; /* Split PLAY dropdown popover for FaberH3/FaberODST */
	int play_build_menu_ed;

	int screen;

	struct fs_faberlive_state live;
	struct fs_cosmetics_ctx cosmetics;
	struct fs_live_ui_state live_ui;
	struct fs_art_ctx art;
	struct fs_setup_state setup;
	struct fs_downloads_state downloads;
	struct fs_credits_state credits;
	struct fs_bug_report_state bug_report;
	struct fs_overlay_theme_mgr ov_themes;
	struct fs_custom_games_mgr custom_games;
	struct fs_pack_workshop_state packs;
	struct fs_theme_workshop_state theme_ws;
	struct fs_audio_ctx audio;
	struct fs_voice_ctx voice;
	struct fs_discord_ctx discord;
	struct fs_social_v4_state social_v4;
	struct fs_fileshare_state fileshare;
	struct fs_onboarding_state onboarding;
	struct fs_loadout_mgr loadouts;
	struct fs_palette_state palette;
	struct fs_map_vault_state map_vault;
	struct fs_theme_studio_state theme_studio;
	int active_drawer;     /* 0=none, 1=downloads, 2=settings */
	int workshop_subtab;   /* 0=packs, 1=fileshare, 2=community themes, 3=submit theme, 4=live studio */
	int play_subtab;       /* 0=overview, 1=map vault, 2=mod loadouts */
	int no_fireteam_flag;
	int dump_headless;
	int preview_palette;
	int preview_invite;
	int preview_gamepad;
	int preview_talking;
	int preview_messages;
	int preview_recent;
	int preview_bloop;
	int big_picture_mode;
	int use_legacy_ui;
	int v6_sr_modal_game;
	int v6_ach_modal_open;
	int v6_ach_filter;
	int v6_spartan_subtab;
	int v6_season_cat;
	int v6_community_subtab;
	int v6_leaderboard_scope;
	int v6_lobby_game_filter;
	int v6_liked_post_mask;
	int v6_theater_modal_open;
	int v6_theater_preview_idx;
	int v6_game_assets_scanned;
	int v6_armor_game;
	int v6_armor_yaw_deg;
	int v6_live_menu_ambience;
	int cursor_hidden_gp;
	int gamepad_active;
	unsigned long last_gp_axis_ms;
	int pre_session_xp;
	int pre_session_cr;
	int pre_session_matches;
	int pre_session_medals;
	unsigned long pre_session_start_ms;
	char last_launched_map[64];
	unsigned long blade_anim_ms;
	unsigned long drawer_anim_ms;
	unsigned long rail_anim_ms;
	float blade_anim_t;
	float drawer_anim_t;
	float rail_anim_t;
	SDL_Texture *blade_old_tex;
	SDL_Texture *blade_new_tex;
	int blade_rt_w;
	int blade_rt_h;
	int blade_old_captured;
	int last_cos_signed_in;
	int last_cos_np;
	int last_account_signed_in;
	int welcome_remember_pending;
	int welcome_auto_pending;
	struct fs_welcome_state welcome;
	struct fs_intro_state intro;
	int init_stage_done;

	/* Add / Edit Custom .EXE Modal */
	int cg_modal_open;
	int cg_edit_idx; /* -1 = add new, >= 0 = editing existing */
	int cg_focus;    /* 0=none, 1=name, 2=desc, 3=exe, 4=args, 5=solid_hex */
	struct fs_custom_game cg_draft;

	int preview_guide;
	int preview_setup_progress;
	int preview_overlay_ed;

	SDL_Gamepad *gamepads[4];
	int gamepad_count;
	int prev_gp_guide;
	int prev_gp_back_ls;

	int overlay_mode;
	int overlay_visible;
	int overlay_ed_idx;
	int attach_only_mode;
	int attach_quit_requested;
	int hub_guide_open;
	struct fs_game_session session;
	int saved_hub_x, saved_hub_y, saved_hub_w, saved_hub_h;
	int saved_hub_pos_valid;
	int saved_hub_maximized;
	int saved_hub_fullscreen;
	int ov_style_applied;
#ifdef _WIN32
	WINDOWPLACEMENT saved_hub_wp;
	int saved_hub_wp_valid;
#endif
	int prev_global_alt_f1;
	int prev_global_shift_tab;
	unsigned long last_overlay_toggle_ms;
#ifdef _WIN32
	HANDLE ev_overlay_toggle;
	HANDLE ev_overlay_guide;
	HANDLE ev_overlay_service_record;
	HANDLE ev_overlay_emblem;
	HANDLE ev_legacy_toggle;
	HANDLE ev_legacy_guide;
	HANDLE attach_mutex;
	HANDLE ev_attach_toggle;
	HANDLE ev_attach_guide;
	unsigned long overlay_host_pid;
	HWND ov_dim_hwnd;
	int ov_mon_x, ov_mon_y, ov_mon_w, ov_mon_h;
	int ov_last_sub_open;
	int ov_resync_frames;
#endif

	char toast[192];
	unsigned long toast_until_ms;

	char fr_seen_ids[FS_MAX_REQUESTS][24];
	int fr_seen_count;
	int fr_seen_seeded;
	char online_seen_ids[FS_MAX_FRIENDS][24];
	int online_seen_count;
	int online_seen_seeded;
	long last_seen_dm_id;
	long last_seen_inv_id;
	int last_seen_ach_count;
	int x360_seeded;
	struct fs_x360_toast x360_queue[6];
	int x360_q_count;
	int x360_active;
	unsigned long x360_start_ms;
	unsigned long last_voice_sync_ms;
	char last_voice_party_id[48];
	char last_voice_key_hex[68];
	int last_voice_mem_count;
};

/* Shared fs_main.c helpers */
int fs_pt_in(float mx, float my, float x, float y, float w, float h);
void fs_show_toast(struct fs_app *app, const char *msg);
unsigned long fs_now_ms(void);
void fs_rebuild_visible_list(struct fs_app *app);
void fs_switch_hub_panel(struct fs_app *app, int new_panel);
void fs_toggle_drawer(struct fs_app *app, int drawer_id);
void fs_guide_open_or_sync(struct fs_app *app, int do_open);
void fs_guide_close(struct fs_app *app);
void fs_launch_join_target(struct fs_app *app, const char *game_slug, const char *join_addr);
void launch_edition_by_id_with_join(struct fs_app *app, int ed_id, const char *join_addr);
void fs_set_big_picture_mode(struct fs_app *app, int enabled, int save_cfg);
void fs_compute_chrome_metrics_ex(const struct fs_app *app, float w, float h, int hub_panel, struct fs_chrome_metrics *M);

/* fs_overlay_host.c */
void sync_lite_dll_to_localappdata(const char *suite_root);
void fs_post_update_cleanup(const char *suite_root);
#ifdef _WIN32
HWND fs_get_app_hwnd(SDL_Window *win);
void fs_force_foreground_hwnd(HWND target);
void overlay_update_curved_rgn(struct fs_app *app);
void overlay_expand_for_webview(struct fs_app *app);
#endif
void overlay_capture_hub_window_state(struct fs_app *app);
void overlay_apply_window_style(struct fs_app *app, int enable_overlay);
void overlay_show(struct fs_app *app, int open_guide);
void overlay_hide(struct fs_app *app);
void overlay_exit_to_hub(struct fs_app *app, int exited_ok, const char *err);
void overlay_poll_hotkeys_and_events(struct fs_app *app);

/* fs_hub_modals.c */
void render_cg_modal(struct fs_app *app, float w, float h, float s);
void cg_handle_text_input(struct fs_app *app, const char *text);
void cg_handle_backspace(struct fs_app *app);
int handle_cg_modal_click(struct fs_app *app, float w, float h, float s, float mx, float my);
void render_credits_modal(struct fs_app *app, float x, float y, float w, float h, float s);
void render_bug_report_modal(struct fs_app *app, float x, float y, float w, float h, float s);
int handle_bug_report_modal_click(struct fs_app *app, float x, float y, float w, float h, float s, float mx, float my);
void render_guide_modal_chrome(struct fs_app *app, const struct fs_theme_palette *T,
	const struct fs_chrome_metrics *M, float w);
void fs_x360_toast_push(struct fs_app *app, const struct fs_x360_toast *t);
void poll_friend_request_popup(struct fs_app *app);
void render_friend_request_popup(
	struct fs_app *app,
	const struct fs_theme_palette *T,
	float w, float h, float s, float bot_h);
int handle_friend_request_popup_click(
	struct fs_app *app,
	float w, float h, float s, float bot_h,
	float mx, float my);
void render_talking_hud_pill(
	struct fs_app *app,
	float w, float h, float s,
	int in_overlay);
void render_hub_quick_guide(struct fs_app *app, float w, float h, float s);
int handle_hub_quick_guide_click(struct fs_app *app, float w, float h, float s, float mx, float my);

#endif /* FS_APP_INTERNAL_H */
