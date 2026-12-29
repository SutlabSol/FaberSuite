#ifndef FS_BACKEND_API_H
#define FS_BACKEND_API_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct fs_app;

#define FS_UI_MAX_GAMES 9
#define FS_UI_MAX_RIBBON 5
#define FS_UI_MAX_FRIENDS 16
#define FS_UI_MAX_LOBBIES 16
#define FS_UI_MAX_ACTIVITY 6
#define FS_UI_MAX_ACH_ICONS 8
#define FS_UI_MAX_THEMES 7
#define FS_UI_MAX_DETECTED_BGS 12
#define FS_UI_MAX_GAME_ACHS 24
#define FS_UI_MAX_LEADERBOARD 10
#define FS_UI_MAX_SEASON_ITEMS 16
#define FS_UI_MAX_COMMUNITY_POSTS 8
#define FS_UI_MAX_WORKSHOP_ITEMS 10
#define FS_UI_MAX_CLIPS 16
#define FS_UI_MAX_ARMOR_SLOTS 12

enum fs_rml_view_mode
{
	FS_RML_MODE_DESKTOP = 0,
	FS_RML_MODE_BIG_PICTURE = 1,
	FS_RML_MODE_OVERLAY = 2
};

enum fs_ui_nav_tab
{
	FS_UI_TAB_PLAY = 0,
	FS_UI_TAB_LOBBIES = 1,
	FS_UI_TAB_LEADERBOARD = 2,
	FS_UI_TAB_SPARTAN = 3,
	FS_UI_TAB_COMMUNITY = 4,
	FS_UI_TAB_FIRETEAM = 5
};

enum fs_ui_cmd_type
{
	FS_UI_CMD_NONE = 0,
	FS_UI_CMD_NAV_TAB,
	FS_UI_CMD_SELECT_GAME,
	FS_UI_CMD_LAUNCH_GAME,
	FS_UI_CMD_SET_PLAY_VARIANT,
	FS_UI_CMD_SET_MODE_BIG_PICTURE,
	FS_UI_CMD_SET_THEME,
	FS_UI_CMD_CYCLE_THEME,
	FS_UI_CMD_TOGGLE_LIVE_MENU,
	FS_UI_CMD_SET_AUTO_MATCH_THEME,
	FS_UI_CMD_SET_BG_MODE,
	FS_UI_CMD_SET_BG_PATH,
	FS_UI_CMD_OPEN_SETTINGS,
	FS_UI_CMD_CLOSE_SETTINGS,
	FS_UI_CMD_OPEN_SERVICE_RECORD,
	FS_UI_CMD_CLOSE_SERVICE_RECORD,
	FS_UI_CMD_OPEN_ACHIEVEMENTS,
	FS_UI_CMD_CLOSE_ACHIEVEMENTS,
	FS_UI_CMD_SET_ACH_FILTER,
	FS_UI_CMD_SET_SPARTAN_SUBTAB,
	FS_UI_CMD_SET_SEASON_CAT,
	FS_UI_CMD_UNLOCK_SEASON_ITEM,
	FS_UI_CMD_SET_COMMUNITY_SUBTAB,
	FS_UI_CMD_LIKE_POST,
	FS_UI_CMD_OPEN_WORKSHOP_ITEM,
	FS_UI_CMD_SET_LEADERBOARD_SCOPE,
	FS_UI_CMD_SET_LOBBY_FILTER,
	FS_UI_CMD_REFRESH_LOBBIES,
	FS_UI_CMD_JOIN_LOBBY,
	FS_UI_CMD_JOIN_FRIEND,
	FS_UI_CMD_INVITE_FRIEND,
	FS_UI_CMD_MSG_FRIEND,
	FS_UI_CMD_OVERLAY_TAB,
	FS_UI_CMD_OVERLAY_RESUME,
	FS_UI_CMD_OVERLAY_RETURN_HUB,
	FS_UI_CMD_VOICE_TOGGLE_MUTE,
	FS_UI_CMD_VOICE_TOGGLE_DEAFEN,
	FS_UI_CMD_TOGGLE_UI_SOUND,
	FS_UI_CMD_TOGGLE_POPULATION_SHARE,
	FS_UI_CMD_SET_PRESENCE,
	FS_UI_CMD_COPY_DIAGNOSTICS,
	FS_UI_CMD_TOGGLE_FAVORITE,
	FS_UI_CMD_OPEN_MAPS,
	FS_UI_CMD_OPEN_THEATER,
	FS_UI_CMD_OPEN_INSTALL_SETUP,
	FS_UI_CMD_INSTALL_GAME,
	FS_UI_CMD_RESCAN_GAME_ASSETS,
	FS_UI_CMD_OPEN_THEATER_PANEL,
	FS_UI_CMD_CLOSE_THEATER_PANEL,
	FS_UI_CMD_PREVIEW_CLIP,
	FS_UI_CMD_LAUNCH_THEATER_APP,
	FS_UI_CMD_SET_COSMETIC_OPT,
	FS_UI_CMD_SET_ARMOR_GAME,
	FS_UI_CMD_STEP_GAME_ARMOR,
	FS_UI_CMD_LINK_GAME_FILES,
	FS_UI_CMD_ROTATE_ARMOR_MODEL,
	FS_UI_CMD_OPEN_ADD_GAME,
	FS_UI_CMD_QUIT_APP
};

struct fs_ui_command
{
	int type;
	int int_arg;
	char str_arg[256];
};

struct fs_legacy_badge
{
	char game_id[16];      /* ce, h2, h3, odst, reach */
	char short_label[12];  /* CE, H2, H3, ODST, REACH */
	char rank_label[32];   /* e.g. "Captain", "Skill 38", "Brigadier G2" */
	char emblem_path[160];
};

struct fs_game_rank_info
{
	char game_id[16];
	char rank_slug[32];
	char rank_title[40];
	char short_rank[24];
	char next_rank_title[40];
	char emblem_path[160];
	char primary_stat[64];
	char secondary_stat[64];
	char progress_label[48];
	float progress;        /* 0.0 .. 1.0 */
	int numeric_level;
	int skill_high;
	int exp_or_cr;
	float kd_ratio;
	int wins;
	int matches_played;
	int ach_unlocked;
	int ach_total;
	int gamerscore;
	float playtime_hours;
	char last_played[24];
};

struct fs_ui_ach_icon
{
	char icon_path[160];
	char title[64];
	int unlocked;
};

struct fs_ui_game_entry
{
	char slug[24];
	char title[48];
	char short_title[24];
	char theme_slug[32];
	char hero_path[192];
	char poster_path[192];
	char play_variant_a[24];
	char play_variant_b[24];
	char play_variant_c[24];
	int play_variant_is_b;
	int play_variant_idx;
	int has_variant_toggle;
	int has_variant_c;
	int lobby_count;
	int online_count;
	int favorite;
	int has_rank;
	int installed;
	char install_status[48];
	int edition_id;
	char latest_ach_title[64];
	char latest_ach_desc[96];
	struct fs_game_rank_info rank;
	struct fs_ui_ach_icon unlocked_icons[FS_UI_MAX_ACH_ICONS];
	struct fs_ui_ach_icon locked_icons[FS_UI_MAX_ACH_ICONS];
	int unlocked_icon_count;
	int locked_icon_count;
	int unlocked_overflow;
	int locked_overflow;
};

struct fs_ui_friend_entry
{
	char player_id[24];
	char gamertag[40];
	char activity[64];
	char game_slug[24];
	char avatar_path[160];
	int online;
	int joinable;
	int playing_selected;
};

struct fs_ui_lobby_entry
{
	char lobby_id[48];
	char map_name[48];
	char mode_name[48];
	char game_slug[24];
	char host_name[40];
	int players_cur;
	int players_max;
	int ping_ms;
	char join_token[192];
};

struct fs_ui_activity_entry
{
	char when_label[24];
	char summary[96];
	char icon_path[160];
};

struct fs_ui_chat_entry
{
	char sender[40];
	char body[180];
};

struct fs_ui_party_entry
{
	char gamertag[40];
	char status[32];
	char avatar_path[160];
	int muted;
};

struct fs_ui_theme_option
{
	char slug[32];
	char label[32];
	int is_light;
	int is_halo_theme;
};

struct fs_ui_bg_option
{
	char id[32];
	char label[64];
	char path[256];
};

struct fs_ui_ach_detail
{
	char key[40];
	char title[64];
	char desc[160];
	char icon_path[160];
	int gamerscore;
	int unlocked;
	char unlocked_label[32];
};

struct fs_ui_leaderboard_row
{
	int rank_pos;
	char gamertag[40];
	char service_tag[8];
	char rank_title[40];
	char emblem_path[160];
	char metric_primary[48];
	char metric_secondary[48];
	int is_self;
};

struct fs_ui_season_item
{
	int item_id;
	int kind; /* 0=Nameplate, 1=Emblem, 2=Visor, 3=Armor FX */
	char name[48];
	char category[24];
	char requirement[80];
	int cost;
	int unlocked;
	int equipped;
};

struct fs_ui_community_post
{
	int post_id;
	char author[40];
	char game_label[24];
	char title[64];
	char caption[140];
	char media_path[192];
	int likes;
	int liked;
	char when_label[24];
};

struct fs_ui_workshop_item
{
	int item_id;
	char title[64];
	char author[40];
	char game_label[24];
	char category[24];
	char summary[128];
	int installed;
};

struct fs_ui_clip_entry
{
	char clip_id[48];
	char title[64];
	char game_slug[24];
	char map_name[48];
	char mode_name[48];
	char when_label[24];
	char file_path[256];
	char thumb_path[192];
	int is_local;
	char duration_label[24];
};

struct fs_ui_armor_slot
{
	char key[24];
	char label[32];
	char value[40];
};

struct fs_ui_snapshot
{
	int view_mode;
	int active_tab;
	int selected_game_idx;
	int overlay_tab;
	int overlay_game_idx;
	int settings_open;
	int settings_tab;          /* 0=Appearance, 1=Audio, 2=Account, 3=Paths, 4=About */
	int service_record_game;   /* -1 closed, 0..4 game idx */
	int ach_modal_open;
	int ach_filter;            /* 0=All, 1=Unlocked, 2=Locked */
	int spartan_subtab;        /* 0=Profile & Service Records, 1=Season & Armory Unlocks */
	int season_cat;            /* 0=All, 1=Nameplates, 2=Emblems, 3=Visors, 4=Armor FX */
	int community_subtab;      /* 0=Feed & Media, 1=Workshop */
	int leaderboard_scope;     /* 0=Overall SR, 1=CE, 2=H2, 3=H3, 4=ODST, 5=Reach */
	int lobby_game_filter;     /* 0=All, 1=CE, 2=H2, 3=H3, 4=ODST, 5=Reach */
	int big_picture_mode;
	int auto_match_game_theme;
	int live_population_share;

	/* Identity & Unified Rank */
	char gamertag[40];
	char service_tag[8];
	char presence_text[24];
	int online;
	char avatar_path[160];
	int unified_sr;
	char unified_sr_title[32];
	int unified_xp;
	int unified_xp_next;
	float unified_xp_pct;
	int credits;
	int combined_gamerscore;
	int vidmasters_done;
	int recon_unlocked;
	struct fs_legacy_badge legacy_ribbon[FS_UI_MAX_RIBBON];

	/* Games & Active Selection */
	int game_count;
	struct fs_ui_game_entry games[FS_UI_MAX_GAMES];

	/* Social, Lobbies & Activity */
	int friend_count;
	int friends_online_count;
	struct fs_ui_friend_entry friends[FS_UI_MAX_FRIENDS];
	int game_friend_count;
	struct fs_ui_friend_entry game_friends[FS_UI_MAX_FRIENDS];
	int theater_modal_open;
	int theater_preview_idx;
	int clip_count;
	struct fs_ui_clip_entry clips[FS_UI_MAX_CLIPS];
	char armor_preview_path[192];
	char nameplate_path[192];
	char nameplate_label[64];
	int armor_game;
	int armor_game_installed;
	int armor_game_files_linked;
	int armor_model_state;
	char armor_model_status[96];
	char armor_game_title[32];
	int armor_slot_count;
	struct fs_ui_armor_slot armor_slots[FS_UI_MAX_ARMOR_SLOTS];
	int cos_fg;
	int cos_bg;
	int cos_sec;
	int cos_c1;
	int cos_c2;
	int cos_c3;
	int cos_armor_species;
	int cos_spartan_preset;
	int cos_elite_preset;
	int cos_armor_pri;
	int cos_armor_sec;
	int cos_armor_visor;
	int cos_visor_style;
	char cos_fg_label[48];
	char cos_bg_label[48];
	char cos_c1_label[32];
	char cos_c2_label[32];
	char cos_c3_label[32];
	char cos_preset_label[32];
	char cos_visor_label[32];
	char cos_armor_pri_label[32];
	char cos_armor_sec_label[32];
	char cos_armor_visor_label[32];
	int lobby_count;
	struct fs_ui_lobby_entry lobbies[FS_UI_MAX_LOBBIES];
	int activity_count;
	struct fs_ui_activity_entry activity[FS_UI_MAX_ACTIVITY];
	int chat_count;
	struct fs_ui_chat_entry chats[6];
	int party_count;
	struct fs_ui_party_entry party[6];
	int ui_sound_enabled;
	int presence_mode;

	/* Voice */
	int voice_connected;
	int voice_muted;
	int voice_deafened;
	char voice_status[32];

	/* Theme & Background */
	char active_theme[32];
	char active_theme_label[32];
	char active_theme_icon[160];
	int live_menu_available;
	int live_menu_active;
	char live_menu_icon[160];
	char bg_mode[16];          /* "builtin", "game", "custom" */
	char active_bg_path[256];
	char clock_str[16];
	int theme_count;
	struct fs_ui_theme_option themes[FS_UI_MAX_THEMES];
	int detected_bg_count;
	struct fs_ui_bg_option detected_bgs[FS_UI_MAX_DETECTED_BGS];

	/* About-only technical metadata (NEVER rendered on main UI screens) */
	char about_version[24];
	char about_build[48];
	char about_renderer[48];
	char about_lite_status[48];
	char about_ui_engine[48];
	char about_credits[192];
	char maps_dir_display[256];
	char mcc_root_display[256];

	/* Toast notification */
	char toast[160];

	/* Per-game achievements detail (filtered strictly to selected game) */
	int selected_ach_count;
	int selected_ach_unlocked_count;
	int selected_ach_locked_count;
	int selected_ach_gs;
	struct fs_ui_ach_detail selected_achs[FS_UI_MAX_GAME_ACHS];

	/* Dedicated tabs data */
	int leaderboard_count;
	struct fs_ui_leaderboard_row leaderboard[FS_UI_MAX_LEADERBOARD];

	int season_item_count;
	int season_unlocked_total;
	struct fs_ui_season_item season_items[FS_UI_MAX_SEASON_ITEMS];

	int community_post_count;
	struct fs_ui_community_post community_posts[FS_UI_MAX_COMMUNITY_POSTS];

	int workshop_item_count;
	struct fs_ui_workshop_item workshop_items[FS_UI_MAX_WORKSHOP_ITEMS];
};

/* Deterministic native per-game rank calculators (mirror halostats.cc _lib/ranks.js) */
void fs_rank_compute_ce(int xp, int wins, struct fs_game_rank_info *out);
void fs_rank_compute_h2(int skill, int highest_skill, struct fs_game_rank_info *out);
void fs_rank_compute_h3(int skill, int exp, struct fs_game_rank_info *out);
void fs_rank_compute_odst(int ff_high_score, int vidmasters, struct fs_game_rank_info *out);
void fs_rank_compute_reach(int cr_total, struct fs_game_rank_info *out);
void fs_rank_compute_unified(int total_xp, int total_ach, int *out_sr, char *out_title, size_t title_cap,
	int *out_cur_xp, int *out_next_xp, int *out_credits);

const char *fs_ui_theme_display_label(const char *slug);
const char *fs_ui_theme_for_game_slug(const char *game_slug);
int fs_ui_is_valid_theme_slug(const char *slug);

void fs_backend_build_snapshot(struct fs_app *app, struct fs_ui_snapshot *out);
void fs_backend_execute_command(struct fs_app *app, const struct fs_ui_command *cmd);

#ifdef __cplusplus
}
#endif

#endif /* FS_BACKEND_API_H */
