#ifndef FS_FABERLIVE_H
#define FS_FABERLIVE_H

#include <stddef.h>
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_ROOM_COUNT 9
#define FS_MAX_FRIENDS 32
#define FS_MAX_REQUESTS 16
#define FS_MAX_CHAT_MSGS 64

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
	const char *badge;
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
	int online;
};

struct fs_friend_request
{
	char player_id[24];
	char gamertag[40];
	char friend_code[24];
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
	int total_matches;
	int total_assists;
	int best_spree;
	int ranked_wins;
	int ranked_losses;
	int ranked_points;
	int total_medals;
	int achievements_unlocked;
	long total_seconds;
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
	int online_player_count;
	struct fs_friend_entry online_players[FS_MAX_FRIENDS];
	int message_count;
	struct fs_chat_entry messages[FS_MAX_CHAT_MSGS];
	long last_msg_id;
	char status_banner[160];
	struct fs_profile_stats stats;

	int guide_open;
	int chat_dirty;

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
	char pending_chat_room[32];
	char pending_chat_text[200];
	char pending_friend_target[64];
	char pending_resp_from[32];
	int pending_resp_accept;
	unsigned long last_poll_ms;
	unsigned long last_heartbeat_ms;
};

const struct fs_chat_room_desc *fs_faberlive_room_get(int index);
int fs_faberlive_init(struct fs_faberlive_state *st, const char *suite_root, const char *api_base_url);
void fs_faberlive_shutdown(struct fs_faberlive_state *st);

void fs_faberlive_set_presence(
	struct fs_faberlive_state *st,
	const char *active_game,
	const char *detail,
	int is_external);

void fs_faberlive_poll_async(struct fs_faberlive_state *st);
void fs_faberlive_refresh_stats_async(struct fs_faberlive_state *st);
void fs_faberlive_send_chat(struct fs_faberlive_state *st, int room_idx, const char *text);
void fs_faberlive_set_gamertag(struct fs_faberlive_state *st, const char *gamertag);
void fs_faberlive_set_status_mode(struct fs_faberlive_state *st, int mode);
void fs_faberlive_friend_add(struct fs_faberlive_state *st, const char *target);
void fs_faberlive_friend_respond(struct fs_faberlive_state *st, const char *from_id, int accept);
void fs_faberlive_tick(struct fs_faberlive_state *st);

/* Embedded WebView2 [F1] Guide Blade */
int fs_faberlive_guide_open(struct fs_faberlive_state *st, SDL_Window *win, int x, int y, int w, int h);
void fs_faberlive_guide_resize(int x, int y, int w, int h, int visible);
void fs_faberlive_guide_close(struct fs_faberlive_state *st);
int fs_faberlive_guide_is_open(void);

#ifdef __cplusplus
}
#endif

#endif /* FS_FABERLIVE_H */
