#ifndef FS_FABERLIVE_H
#define FS_FABERLIVE_H

#include <stddef.h>
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_ROOM_COUNT 6
#define FS_MAX_FRIENDS 32
#define FS_MAX_REQUESTS 16
#define FS_MAX_CHAT_MSGS 64
#define FS_MAX_INVITES 8
#define FS_MAX_DMS 48
#define FS_MAX_BLOCKS 64
#define FS_MAX_RECENT 32
#define FS_HUB_GAME_COUNT 5

struct fs_hub_game_armor
{
	char species[16];
	char variant[24];
	char helmet[24];
	char attachment[24];
	char chest[24];
	char left_shoulder[24];
	char right_shoulder[24];
	char character[24];
	char helmet_toggle[8];
	char visor[16];
	char visr_color[24];
	char effect[28];
	char voice[20];
	char primary_hex[12];
	char secondary_hex[12];
	char trim_hex[12];
};

struct fs_hub_game_record
{
	char game_id[16];
	int gamerscore;
	int ach_unlocked;
	int ach_total;
	int online_count;
	int lobby_count;
	struct fs_hub_game_armor armor;
};

struct fs_suite_hubs_state
{
	int loaded;
	int busy;
	int combined_gamerscore;
	int vidmasters_done;
	int recon_unlocked;
	char global_service_tag[8];
	struct fs_hub_game_record games[FS_HUB_GAME_COUNT];
	char status_msg[128];
	int status_ok;
};

enum fs_presence_mode
{
	FS_PRES_ONLINE = 0,
	FS_PRES_AWAY = 1,
	FS_PRES_OFFLINE = 2
};

struct fs_chat_room_desc
{
	const char *slug;
	const char *label;
	const char *short_label;
	const char *badge;
};

struct fs_faberce_cosmetics
{
	int fg;                /* 0..195 */
	int bg;                /* 0..15 */
	int secondary_layer;   /* 0 or 1 */
	int primary_color;     /* 0..17 */
	int secondary_color;   /* 0..17 */
	int background_color;  /* 0..17 */
	int nameplate;         /* 0..511 */
	int nameplate_enabled; /* 0 or 1 */
	int nameplate_corner;  /* 0=top_right, 1=top_left, 2=bottom_left, 3=bottom_right */
	int country_idx;       /* 0..23 */
	char clan_tag[8];
	int armor_species;     /* 0=Spartan, 1=Elite */
	int elite_preset;      /* 0..4 */
	int spartan_preset;    /* 0..4 */
	int armor_primary;     /* 0..17 */
	int armor_secondary;   /* 0..17 */
	int armor_visor;       /* 0..17 */
	int visor_style;       /* 0..15 */
	int armor_fx;          /* 0..15 */
	int weapon_skin;       /* 0..15 */
	int armor_skin;        /* 0..15 */
	int visor_enabled;     /* 0 or 1 */
	int armor_fx_enabled;  /* 0 or 1 */
	int weapon_skins_enabled; /* 0 or 1 */
	int armor_skins_enabled;  /* 0 or 1 */
	int armor_regions[8];  /* 0..15 */
	long long cosmetics_rev;
	int remote_updated;
	int dirty_local;
	int has_file;
};

struct fs_friend_entry
{
	char player_id[24];
	char gamertag[40];
	char friend_code[24];
	char activity[96];
	char active_game[32];
	char game_detail[64];
	char status[16];
	char motto[68];
	char join_address[240];
	char installed_games[128];
	int has_emblem;
	int emblem_fg;
	int emblem_bg;
	int emblem_toggle;
	int emblem_c1;
	int emblem_c2;
	int emblem_c3;
	int joinable;
	int online;
};

struct fs_dm_entry
{
	long id;
	char from_id[24];
	char from_name[40];
	char to_id[24];
	int is_voice;
	char body[280];
	int duration_ms;
	long read_at;
	long created_at;
};

struct fs_block_entry
{
	char target_id[24];
	char target_name[40];
	int muted_only;
	int mute_voice;
	int mute_chat;
	int blocked;
	long created_at;
};

struct fs_recent_player
{
	char peer_id[24];
	char peer_name[40];
	char game_id[24];
	char map_mode[64];
	long last_met_ts;
};

struct fs_friend_request
{
	char player_id[24];
	char gamertag[40];
	char friend_code[24];
	int has_emblem;
	int emblem_fg;
	int emblem_bg;
	int emblem_toggle;
	int emblem_c1;
	int emblem_c2;
	int emblem_c3;
};

struct fs_game_stat_summary
{
	char game_id[24];
	int gamerscore;
	int matches;
	int achievements_unlocked;
	int career_xp;
};

struct fs_profile_stats
{
	int loaded;
	int combined_gamerscore;
	int career_xp;
	int mcc_tour;
	int mcc_rank;
	int career_level;
	int total_matches;
	int total_assists;
	int best_spree;
	int ranked_wins;
	int ranked_losses;
	int ranked_points;
	int total_medals;
	int achievements_unlocked;
	unsigned long achievements_lo;
	unsigned long achievements_hi;
	long total_seconds;
	int weapon_kills[10];
	struct fs_game_stat_summary games[4]; /* faberce, openforge, spv3, stubbs */
};

struct fs_chat_entry
{
	long id;
	int channel;
	char room[32];
	char sender_name[40];
	char body[200];
	long ts;
};

struct fs_invite_entry
{
	long id;
	char from_id[32];
	char from_name[48];
	char game_id[24];
	char map_mode[64];
	char join_address[128];
	int dismissed;
};

struct fs_seasons_state
{
	int loaded;
	int credits_balance;
	int lifetime_earned;
	int lifetime_spent;
	int unlocked_count;
	unsigned char unlocked_mask[64];        /* bitmask for nameplate IDs 0..511 */
	unsigned char unlocked_emblem_mask[32]; /* bitmask for emblem FG IDs 0..255 */
	unsigned int unlocked_visor_mask;       /* bitmask for visor style IDs 0..31 */
	unsigned int unlocked_fx_mask;          /* bitmask for armor FX IDs 0..31 */
	unsigned int unlocked_wskin_mask;       /* bitmask for weapon skin IDs 0..31 */
	unsigned int unlocked_askin_mask;       /* bitmask for armor skin IDs 0..31 */
	int unlocked_emblems_count;
	int unlocked_visors_count;
	int unlocked_fx_count;
	int unlocked_wskin_count;
	int unlocked_askin_count;
	char owner_id[48];
	char receipt_sig[96];
	char status_msg[128];
	int status_ok;
	int busy;
};

struct fs_faberlive_state
{
	char suite_root[600];
	char api_base_url[256];
	char player_id[24];
	char stats_key[40];
	char friend_code[24];
	char gamertag[40];
	char ed25519_pubkey[80];
	char active_game[32];
	char game_detail[64];
	int is_external;

	int selected_room;
	int presence_mode;
	int online_count;
	int friend_count;
	struct fs_friend_entry friends[FS_MAX_FRIENDS];
	int request_count;
	struct fs_friend_request requests[FS_MAX_REQUESTS];
	int poll_seq;
	int online_player_count;
	struct fs_friend_entry online_players[FS_MAX_FRIENDS];
	int message_count;
	struct fs_chat_entry messages[FS_MAX_CHAT_MSGS];
	int invite_count;
	struct fs_invite_entry invites[FS_MAX_INVITES];
	long last_msg_id;
	char motto[68];
	int dm_unread_count;
	int dm_inbox_count;
	struct fs_dm_entry dm_inbox[FS_MAX_DMS];
	int dm_sent_count;
	struct fs_dm_entry dm_sent[24];
	int block_count;
	struct fs_block_entry blocks[FS_MAX_BLOCKS];
	int recent_count;
	struct fs_recent_player recent_players[FS_MAX_RECENT];
	int dm_loaded;
	int dm_poll_seq;
	char dm_status_msg[128];
	int dm_status_ok;
	long pending_audio_msg_id;
	int pending_audio_duration_ms;
	unsigned char *pending_audio_ogg;
	size_t pending_audio_len;
	int pending_audio_ready;
	char status_banner[160];
	struct fs_profile_stats stats;

	/* HaloStats.cc Account Sign-In & Multi-Device Identity */
	int account_signed_in;
	char session_token[96];
	char account_user_id[32];
	char account_username[40];
	char account_profile_name[40];
	char account_primary_device_id[24];
	int linked_device_count;
	int this_pc_linked;
	char active_link_code[12];
	char generated_device_code[12];
	char auth_feedback[160];
	int auth_feedback_ok;
	int auth_busy;

	/* HaloStats.cc Account Cloud Saves Sync State */
	int cloud_sync_busy;
	int cloud_sync_ok;
	int cloud_synced_scopes;
	long cloud_last_sync_ts;
	char cloud_status_msg[160];

	/* FaberCE-only Emblem, Nameplate & Armor Customization */
	struct fs_faberce_cosmetics cosmetics;
	struct fs_seasons_state seasons;
	struct fs_suite_hubs_state hubs;

	/* Signed BlamLive ticket cache (never logged) */
	char blam_live_ticket[512];
	long blam_live_ticket_exp;

	int guide_open;
	int chat_dirty;
	int suppress_auto_heartbeat;
	char installed_games_csv[128];

	void *worker_lock;     /* CRITICAL_SECTION* */
	void *worker_event;    /* HANDLE */
	void *worker_thread;   /* HANDLE */
	volatile long stop_flag;
	volatile long req_poll;
	volatile long req_heartbeat;
	volatile long req_send_chat;
	volatile long req_profile_stats;
	volatile long req_friend_add;
	volatile long req_friend_resp;
	volatile long req_auth_login;
	volatile long req_auth_register;
	volatile long req_auth_link_pc;
	volatile long req_auth_verify;
	volatile long req_auth_gen_code;
	volatile long req_auth_reset_pw;
	volatile long req_auth_code_login;
	volatile long req_seasons_sync;
	volatile long req_season_unlock;
	volatile long req_hubs_sync;
	volatile long req_hubs_save_global;
	volatile long req_hubs_save_armor;
	int pending_armor_game_idx;
	volatile long req_cloud_sync;
	volatile long req_cloud_push_mask;
	volatile long req_profile_rename;
	volatile long req_invite_ack;
	volatile long req_messages_poll;
	volatile long req_dm_send_text;
	volatile long req_dm_send_voice;
	volatile long req_dm_fetch_audio;
	volatile long req_dm_mark_read;
	volatile long req_dm_delete;
	volatile long req_set_block;
	volatile long req_report_submit;
	volatile long req_set_motto;
	volatile long req_invite_send;
	volatile long req_record_recent;
	long pending_ack_invite_id;
	char pending_dm_to_id[24];
	char pending_dm_body[280];
	unsigned char *pending_dm_voice_ogg;
	size_t pending_dm_voice_len;
	int pending_dm_voice_ms;
	long pending_fetch_msg_id;
	long pending_mark_read_id;
	int pending_mark_read_all;
	long pending_delete_msg_id;
	char pending_block_id[24];
	char pending_block_name[40];
	int pending_block_mode; /* 0=block, 1=mute_only, 2=unblock, 3=safety_set */
	int pending_mute_voice;
	int pending_mute_chat;
	int pending_blocked;
	char pending_rep_target_id[24];
	char pending_rep_target_name[40];
	char pending_rep_category[28];
	char pending_rep_surface[20];
	char pending_rep_context[64];
	char pending_rep_notes[204];
	int pending_rep_also_block;
	char pending_motto[68];
	char pending_inv_to_id[24];
	char pending_inv_game_id[24];
	char pending_inv_map_mode[64];
	char pending_inv_join_addr[240];
	struct fs_recent_player pending_recent[8];
	int pending_recent_count;
	unsigned long last_messages_poll_ms;
	unsigned long last_recent_push_ms;
	int pending_unlock_np_id;
	int pending_unlock_kind; /* 0=nameplate, 1=emblem, 2=visor, 3=armor_fx, 4=weapon_skin, 5=armor_skin */
	char pending_rename_tag[40];
	char pending_chat_room[32];
	char pending_chat_text[200];
	char pending_friend_target[64];
	char pending_resp_from[32];
	int pending_resp_accept;
	char pending_auth_user[40];
	char pending_auth_pass[64];
	char pending_auth_prof[40];
	char pending_reset_code[12];
	unsigned long last_poll_ms;
	unsigned long last_heartbeat_ms;
};

const struct fs_chat_room_desc *fs_faberlive_room_get(int index);
int fs_faberlive_init(struct fs_faberlive_state *st, const char *suite_root, const char *api_base_url);
void fs_faberlive_shutdown(struct fs_faberlive_state *st);

const char *fs_faberlive_active_profile_id(const struct fs_faberlive_state *st);
int fs_faberlive_derive_pc_hardware_identity(char *out_player_id, size_t id_sz, char *out_stats_key, size_t key_sz);
int fs_faberlive_restore_pc_hardware_identity(struct fs_faberlive_state *st);
void fs_faberlive_auth_login(struct fs_faberlive_state *st, const char *username, const char *password);
void fs_faberlive_auth_register(struct fs_faberlive_state *st, const char *username, const char *profile_name, const char *password);
void fs_faberlive_auth_generate_device_code(struct fs_faberlive_state *st);
void fs_faberlive_auth_reset_password_by_code(struct fs_faberlive_state *st, const char *username, const char *code, const char *new_password);
void fs_faberlive_auth_login_by_code(struct fs_faberlive_state *st, const char *code);
void fs_faberlive_auth_link_this_pc(struct fs_faberlive_state *st);
void fs_faberlive_auth_sign_out(struct fs_faberlive_state *st);
void fs_faberlive_activate_saved_session(
	struct fs_faberlive_state *st,
	const char *token,
	const char *user_id,
	const char *username,
	const char *profile_name,
	const char *primary_device_id,
	int linked_count,
	int this_pc_linked);
void fs_faberlive_cosmetics_set_defaults(struct fs_faberce_cosmetics *c);
int fs_faberlive_cosmetics_load(const char *suite_root, struct fs_faberce_cosmetics *c);
int fs_faberlive_cosmetics_save(struct fs_faberlive_state *st);
int fs_faberlive_np_is_unlocked(const struct fs_faberlive_state *st, int np_id);
int fs_faberlive_base_np_unlocked(
	const struct fs_faberlive_state *st,
	int np_id,
	char *out_req,
	size_t req_sz,
	int *out_cur,
	int *out_target);
int fs_faberlive_emblem_bg_unlocked(
	const struct fs_faberlive_state *st,
	int bg_id,
	char *out_req,
	size_t req_sz);
int fs_faberlive_count_base_np_unlocked(const struct fs_faberlive_state *st);
int fs_faberlive_emblem_fg_is_unlocked(const struct fs_faberlive_state *st, int fg_id);
int fs_faberlive_visor_is_unlocked(const struct fs_faberlive_state *st, int visor_id);
int fs_faberlive_armor_fx_is_unlocked(const struct fs_faberlive_state *st, int fx_id);
int fs_faberlive_weapon_skin_is_unlocked(const struct fs_faberlive_state *st, int skin_id);
int fs_faberlive_armor_skin_is_unlocked(const struct fs_faberlive_state *st, int skin_id);
void fs_faberlive_seasons_set_unlocked(struct fs_seasons_state *se, int np_id, int unlocked);
void fs_faberlive_seasons_set_emblem_unlocked(struct fs_seasons_state *se, int fg_id, int unlocked);
void fs_faberlive_seasons_set_visor_unlocked(struct fs_seasons_state *se, int visor_id, int unlocked);
void fs_faberlive_seasons_set_fx_unlocked(struct fs_seasons_state *se, int fx_id, int unlocked);
void fs_faberlive_seasons_set_wskin_unlocked(struct fs_seasons_state *se, int skin_id, int unlocked);
void fs_faberlive_seasons_set_askin_unlocked(struct fs_seasons_state *se, int skin_id, int unlocked);
int fs_faberlive_seasons_load_cache(const char *suite_root, struct fs_seasons_state *se);
int fs_faberlive_seasons_save_cache(const char *suite_root, const struct fs_seasons_state *se);
void fs_faberlive_seasons_sync_async(struct fs_faberlive_state *st);
void fs_faberlive_season_unlock_async(struct fs_faberlive_state *st, int np_id);
void fs_faberlive_season_unlock_item_async(struct fs_faberlive_state *st, int kind, int item_id);
const char *fs_faberlive_hub_game_id(int idx);
const char *fs_faberlive_hub_game_label(int idx);
void fs_faberlive_hubs_set_defaults(struct fs_suite_hubs_state *h);
int fs_faberlive_hubs_load_local(const char *suite_root, struct fs_suite_hubs_state *h);
int fs_faberlive_hubs_save_local(const char *suite_root, const struct fs_suite_hubs_state *h);
void fs_faberlive_hubs_sync_async(struct fs_faberlive_state *st);
void fs_faberlive_hubs_save_global_async(struct fs_faberlive_state *st);
void fs_faberlive_hubs_save_armor_async(struct fs_faberlive_state *st, int game_idx);
void fs_faberlive_cloud_sync_async(struct fs_faberlive_state *st);
void fs_faberlive_cloud_push_scope_async(struct fs_faberlive_state *st, int scope_idx);
void fs_faberlive_cloud_wait_idle(struct fs_faberlive_state *st, unsigned long timeout_ms);

void fs_faberlive_set_presence(
	struct fs_faberlive_state *st,
	const char *active_game,
	const char *detail,
	int is_external);

void fs_faberlive_poll_async(struct fs_faberlive_state *st);
void fs_faberlive_ack_invite_async(struct fs_faberlive_state *st, long invite_id);
void fs_faberlive_messages_poll_async(struct fs_faberlive_state *st);
void fs_faberlive_send_dm_text(struct fs_faberlive_state *st, const char *to_id, const char *body);
int fs_faberlive_send_dm_voice(struct fs_faberlive_state *st, const char *to_id, const unsigned char *ogg_data, size_t ogg_len, int duration_ms, const char *caption);
void fs_faberlive_fetch_dm_audio(struct fs_faberlive_state *st, long msg_id);
int fs_faberlive_consume_pending_audio(struct fs_faberlive_state *st, long *out_msg_id, unsigned char **out_ogg, size_t *out_len, int *out_duration_ms);
void fs_faberlive_dm_mark_read(struct fs_faberlive_state *st, long msg_id, int mark_all);
void fs_faberlive_dm_delete(struct fs_faberlive_state *st, long msg_id);
void fs_faberlive_set_block(struct fs_faberlive_state *st, const char *target_id, const char *target_name, int mode);
void fs_faberlive_set_safety(struct fs_faberlive_state *st, const char *target_id, const char *target_name, int mute_voice, int mute_chat, int blocked);
void fs_faberlive_submit_report(struct fs_faberlive_state *st, const char *target_id, const char *target_name, const char *category, const char *surface, const char *context_ref, const char *notes, int also_block);
int fs_faberlive_submit_bug_report(
	struct fs_faberlive_state *st,
	const char *product,
	const char *category,
	const char *severity,
	const char *title,
	const char *description,
	const char *repro_steps,
	const char *client_version,
	const char *platform_json,
	const char *log_excerpt,
	char *out_msg,
	size_t out_msg_cap);
void fs_faberlive_set_motto(struct fs_faberlive_state *st, const char *motto);
void fs_faberlive_send_invite(struct fs_faberlive_state *st, const char *to_id, const char *game_id, const char *map_mode, const char *join_address);
void fs_faberlive_record_recent(struct fs_faberlive_state *st, const char *peer_id, const char *peer_name, const char *game_id, const char *map_mode);
int fs_faberlive_is_blocked(const struct fs_faberlive_state *st, const char *target_id);
int fs_faberlive_is_muted(const struct fs_faberlive_state *st, const char *target_id);
int fs_faberlive_is_voice_muted(const struct fs_faberlive_state *st, const char *target_id);
int fs_faberlive_is_chat_muted(const struct fs_faberlive_state *st, const char *target_id);
void fs_faberlive_refresh_stats_async(struct fs_faberlive_state *st);
void fs_faberlive_send_chat(struct fs_faberlive_state *st, int room_idx, const char *text);
void fs_faberlive_set_gamertag(struct fs_faberlive_state *st, const char *gamertag);
void fs_faberlive_set_status_mode(struct fs_faberlive_state *st, int mode);
void fs_faberlive_friend_add(struct fs_faberlive_state *st, const char *target);
void fs_faberlive_friend_respond(struct fs_faberlive_state *st, const char *from_id, int accept);
int fs_faberlive_is_self_id(
	const struct fs_faberlive_state *st,
	const char *player_id,
	const char *friend_code,
	const char *gamertag);
int fs_faberlive_other_online_count(const struct fs_faberlive_state *st);
int fs_faberlive_mint_blam_live_ticket(
	struct fs_faberlive_state *st,
	char *out_ticket,
	size_t out_cap);
void fs_faberlive_tick(struct fs_faberlive_state *st);

/* Embedded WebView2 [F1] Guide Blade */
int fs_faberlive_guide_open(struct fs_faberlive_state *st, SDL_Window *win, int x, int y, int w, int h);
void fs_faberlive_guide_resize(int x, int y, int w, int h, int visible);
void fs_faberlive_guide_close(struct fs_faberlive_state *st);
int fs_faberlive_guide_is_open(void);
void fs_faberlive_guide_go_back(void);
void fs_faberlive_guide_reload(void);
int fs_faberlive_guide_is_loading(void);
void fs_faberlive_guide_open_external(const struct fs_faberlive_state *st);

#ifdef __cplusplus
}
#endif

#endif /* FS_FABERLIVE_H */
