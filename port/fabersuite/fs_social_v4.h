#ifndef FS_SOCIAL_V4_H
#define FS_SOCIAL_V4_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_cosmetics.h"
#include "fs_editions.h"
#include "fs_faberlive.h"
#include "fs_pack_workshop.h"
#include "fs_downloads.h"

struct fs_voice_ctx;

#ifdef __cplusplus
extern "C" {
#endif

#define FS_MAX_LOBBIES 32
#define FS_MAX_LFG 16
#define FS_MAX_PARTY 8
#define FS_MAX_CHALLENGES 8

struct fs_lobby_entry
{
	char lobby_id[64];
	char host_player_id[24];
	char host_gamertag[40];
	char edition[24];
	char title[76];
	char map_name[44];
	char gametype[32];
	int players;
	int max_players;
	char region[24];
	char required_packs[8][48];
	int required_pack_count;
	char connect_token[240];
	char nat_mode[16];
	char lobby_code[120];
	int mythic_dlc;
	int ping_ms;
};

struct fs_lfg_entry
{
	char beacon_id[48];
	char player_id[24];
	char gamertag[40];
	char edition[24];
	char message[112];
	int slots_needed;
};

struct fs_party_member
{
	char player_id[24];
	char gamertag[40];
	int nameplate;
	int emblem_fg;
	int emblem_bg;
	int ready;
	char voice_ep[64];
	char voice_lan_ep[64];
	int voice_muted;
};

struct fs_challenge_entry
{
	char id[40];
	char title[64];
	char edition[32];
	int current;
	int target;
	int reward_cr;
	int claimed;
	int is_seasonal;
};

enum fs_v4_action_kind
{
	FS_V4_ACT_NONE = 0,
	FS_V4_ACT_OPEN_BLADE = 1,
	FS_V4_ACT_PLAY_EDITION = 2,
	FS_V4_ACT_JOIN_LOBBY = 3,
	FS_V4_ACT_HOST_LOBBY = 4,
	FS_V4_ACT_OPEN_FILESHARE = 5,
	FS_V4_ACT_PLAY_FEATURED_PACK = 6,
	FS_V4_ACT_LAUNCH_FIRETEAM = 7,
	FS_V4_ACT_TOAST = 8,
	FS_V4_ACT_OPEN_SEASONS = 9,
	FS_V4_ACT_CANCEL_AUTO_JOIN = 10,
	FS_V4_ACT_TOGGLE_FIRETEAM = 11
};

struct fs_v4_action
{
	int kind;
	int int_arg;
	char slug[32];
	char str_arg[240];
	char str_arg2[160];
};

struct fs_social_v4_state
{
	char api_base_url[256];
	int preview_mode;

	int lobby_filter_idx; /* 0=All, 1=FaberCE, 2=OpenForge, 3=SPV3, 4=OpenCE */
	int lobby_count;
	struct fs_lobby_entry lobbies[FS_MAX_LOBBIES];

	int lfg_count;
	struct fs_lfg_entry lfg[FS_MAX_LFG];

	char party_id[48];
	char party_leader_id[24];
	char party_target_edition[24];
	int party_launch_nonce;
	int last_seen_launch_nonce;
	int launch_nonce_initialized;
	char party_join_token[240];
	char party_voice_key_hex[68];
	char party_required_packs[8][48];
	int party_required_pack_count;
	int party_member_count;
	struct fs_party_member party_members[FS_MAX_PARTY];

	int challenge_count;
	struct fs_challenge_entry challenges[FS_MAX_CHALLENGES];
	int chal_filter_mode; /* 0=Weekly, 1=S2/S3 Seasonal */

	char event_title[64];
	char event_desc[140];
	int event_active;

	struct fs_match_recap
	{
		int valid;
		int dismissed;
		int edition_idx;
		char edition_title[48];
		char map_name[48];
		int duration_min;
		int xp_delta;
		int cr_delta;
		int matches_delta;
		int medals_delta;
	} recap;

	char chat_draft[160];
	int chat_focused;
	char lfg_draft[110];
	int lfg_modal_open;
	char host_title[64];
	char host_map[40];
	char host_mode[28];
	char host_connect_token[128];
	int host_ed_idx;
	int host_map_idx;
	int host_mode_idx;
	int host_include_packs;
	int host_active;
	int host_modal_open;

	char rail_chat_draft[160];
	int rail_chat_focused;

	char pending_join_slug[32];
	char pending_join_token[240];
	char pending_join_packs[8][48];
	int pending_join_pack_count;
	int pending_join_total;
	int deferred_join_pending;
	struct fs_lobby_entry deferred_join_lobby;
	int pending_launch_ready;

	void *lock;
	void *ev;
	void *thread;
	volatile long stop_flag;
	volatile long req_refresh;
	volatile long req_claim_idx;
	volatile long req_post_kind; /* 1=lfg, 2=host, 3=party_create, 4=party_ready, 5=party_leave, 6=party_launch, 7=party_join, 8=host_close, 9=set_edition, 10=kick, 11=voice_signal */
	char post_p1[64];
	char post_p2[128];
	char post_p3[64];
	char post_p4[240];
	unsigned long last_poll_ms;
	char status_msg[160];
	struct fs_voice_ctx *voice_ref;
	struct fs_config *cfg_ref;
	char toml_path[600];
};

/* Shared signed HTTP helper reused by fs_fileshare.c */
int fs_v4_http_req(
	const char *api_base_url,
	const struct fs_faberlive_state *live,
	const char *method,
	const char *path,
	const char *body,
	char *out_buf,
	size_t out_cap);

int fs_v4_json_find_str(const char *src, const char *end, const char *key, char *out, size_t cap);
int fs_v4_json_find_int(const char *src, const char *end, const char *key, int *out_val);

void fs_social_v4_init(struct fs_social_v4_state *v4, const char *api_base_url, int preview_mode);
void fs_social_v4_shutdown(struct fs_social_v4_state *v4);
void fs_social_v4_seed_preview(struct fs_social_v4_state *v4);
void fs_social_v4_tick(struct fs_social_v4_state *v4, struct fs_faberlive_state *live);
void fs_social_v4_voice_signal_async(
	struct fs_social_v4_state *v4,
	const char *stun_ep,
	const char *lan_ep,
	int muted);

void fs_social_v4_render_community(
	struct fs_art_ctx *art,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	int f10_local_count,
	SDL_Texture *f10_thumb,
	float x, float y, float w, float h,
	float mx, float my);

int fs_social_v4_click_community(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act);

void fs_social_v4_render_lobbies(
	struct fs_art_ctx *art,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	float x, float y, float w, float h,
	float mx, float my);

int fs_social_v4_click_lobbies(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	const struct fs_pack_workshop_state *packs,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act);

void fs_social_v4_render_fireteam_rail(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my);

int fs_social_v4_click_fireteam_rail(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act);

void fs_social_v4_render_fireteam_blade(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my);

int fs_social_v4_click_fireteam_blade(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act);

void fs_social_v4_render_fireteam_dock(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos_ctx,
	struct fs_social_v4_state *v4,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my);

int fs_social_v4_click_fireteam_dock(
	struct fs_social_v4_state *v4,
	struct fs_faberlive_state *live,
	float mx, float my,
	float x, float y, float w, float h,
	struct fs_v4_action *out_act);

int fs_social_v4_handle_text_input(struct fs_social_v4_state *v4, const char *text);
int fs_social_v4_handle_backspace(struct fs_social_v4_state *v4);
int fs_social_v4_handle_return(struct fs_social_v4_state *v4, struct fs_faberlive_state *live);

#ifdef __cplusplus
}
#endif

#endif /* FS_SOCIAL_V4_H */
