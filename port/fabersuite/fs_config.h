#ifndef FS_CONFIG_H
#define FS_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#define FS_THEME_COUNT 5

enum fs_theme_id
{
	FS_THEME_HALO_CE = 0,
	FS_THEME_FORERUNNER = 1,
	FS_THEME_UNSC = 2,
	FS_THEME_COVENANT = 3,
	FS_THEME_CARTOGRAPHER = 4
};

struct fs_config
{
	char hub_theme[64];       /* Folder name inside Suite/OverlayThemes/ (Desktop Hub default: Xbox_360_Classic) */
	char overlay_theme[64];   /* Folder name inside Suite/OverlayThemes/ (In-Game Overlay default: Halo_CE_Classic) */
	int show_openforge;       /* default 1 */
	int show_spv3;            /* default 1 */
	int show_stubbs;          /* default 1 */
	int show_mantlecs;        /* default 1 */
	char mantlecs_channel[16];/* "stable" or "beta" */
	int show_faberh2;         /* default 1 */
	int show_faberh3;         /* default 1 */
	int show_faberodst;       /* default 1 */
	int show_faberhr;         /* default 1 */
	int show_fabertheater;    /* default 1 */
	int theater_auto_record;  /* default 1 */
	char h2_content_source[16];   /* "auto", "mcc", or "xbox" */
	char h3_content_source[16];   /* "auto", "mcc", or "xbox" */
	char odst_content_source[16]; /* "auto", "mcc", or "xbox" */
	char hr_content_source[16];   /* "auto", "mcc", or "xbox" */
	char ce_play_variant[16];     /* "faberce", "xbox", or "openforge" */
	char h2_play_variant[16];     /* "faberh2" or "xbox" */
	char h3_play_variant[16];     /* "faberh3" or "xbox360" */
	char h3_x360_res[16];         /* "640p" or "hd" */
	int h3_clean_beta;            /* default 0: opt-in FaberH3-Clean BETA */
	char odst_play_variant[16];   /* "faberodst" or "xbox360" */
	char odst_x360_res[16];       /* "640p" or "hd" */
	int odst_clean_beta;          /* default 0: opt-in FaberODST-Clean BETA */
	char hr_play_variant[16];     /* "xbox360" (faberhr decomp WIP) */
	char mcc_root_override[512];  /* optional explicit MCC install root */
	char workshop_dir_override[512]; /* optional explicit Steam Workshop (976730) / mods folder */
	char faber_relay_addr[128];   /* optional CGNAT relay host:port */
	char blam_live_url[256];      /* optional FaberBlamLive base URL */
	int auto_check_updates;   /* default 1 */
	char update_channel[16];  /* "stable" (default) or "testing" */
	int show_presence;        /* default 1 */
	int ui_sound_enabled;     /* default 1 */
	int ui_sound_muted;       /* default 0 */
	int ui_sound_volume;      /* 0..100, default 65 */
	int smooth_motion;        /* default 1 */
	int skip_startup_intro;   /* default 1: open animation disabled until redesigned */
	int discord_rpc;          /* default 1 */
	int fireteam_rail_open;   /* default 1 */
	int first_run_done;       /* default 0 */
	int show_custom_visors;   /* default 1 */
	int show_armor_fx;        /* default 1 */
	int show_weapon_skins;    /* default 1 */
	int show_armor_skins;     /* default 1 */
	int voice_party_enabled;  /* default 1 */
	char voice_mic_device[128]; /* "" = Default Microphone */
	int voice_push_to_talk;   /* default 1 */
	char voice_ptt_key[16];   /* default "V" */
	int voice_vad_threshold;  /* 0..100, default 25 */
	int voice_volume;         /* 0..100, default 85 */
	int voice_channel_mode;   /* 0=Party Chat, 1=Game Chat */
	int voice_hud_pill;       /* default 1 */
	int live_population_share; /* default 1: share anonymous ~2 deg region dot on Live Population Map */
	int x360_bloop_toasts;    /* default 1 */
	int big_picture_mode;     /* default 0 */
	char ui_theme[32];        /* v6 RmlUi theme slug: classic_blades_dark, classic_blades_light, halo_ce, halo_2, halo_3, odst, reach */
	int ui_auto_match_game_theme; /* default 0 */
	char ui_bg_mode[16];      /* "builtin", "game", "custom" */
	char ui_bg_custom_path[512];
	char maps_dir[512];
	char shared_forge_dir[512];
	char api_base_url[256];
	char linked_exe_path[11][512]; /* Linked standalone .exe paths by fs_edition_id */
};

void fs_config_set_defaults(struct fs_config *cfg);
int fs_config_load(struct fs_config *cfg, const char *toml_path);
int fs_config_save(const struct fs_config *cfg, const char *toml_path);
const char *fs_theme_legacy_to_folder(const char *s);
const char *fs_theme_to_string(int theme);
const char *fs_theme_display_name(int theme);
const char *fs_theme_short_name(int theme);
int fs_theme_from_string(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* FS_CONFIG_H */
