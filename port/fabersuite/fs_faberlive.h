#ifndef FS_FABERLIVE_H
#define FS_FABERLIVE_H

#include <stddef.h>
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_ROOM_COUNT 9
#define FS_MAX_FRIENDS 32
#define FS_MAX_CHAT_MSGS 64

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
	int online_count;
	int friend_count;
	struct fs_friend_entry friends[FS_MAX_FRIENDS];
	int online_player_count;
	struct fs_friend_entry online_players[FS_MAX_FRIENDS];
	int message_count;
	struct fs_chat_entry messages[FS_MAX_CHAT_MSGS];
	long last_msg_id;
	char status_banner[160];

	int guide_open;
	int chat_dirty;

	void *worker_lock;     /* CRITICAL_SECTION* */
	void *worker_event;    /* HANDLE */
	void *worker_thread;   /* HANDLE */
	volatile long stop_flag;
	volatile long req_poll;
	volatile long req_heartbeat;
	volatile long req_send_chat;
	char pending_chat_room[32];
	char pending_chat_text[200];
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
void fs_faberlive_send_chat(struct fs_faberlive_state *st, int room_idx, const char *text);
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
