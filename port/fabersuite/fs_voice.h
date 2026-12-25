#ifndef FS_VOICE_H
#define FS_VOICE_H

#include <stddef.h>

#ifndef FS_VOICE_PACKET_TEST_ONLY
#include "fs_config.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define FS_VOICE_MAX_MEMBERS 8
#define FS_VOICE_MAX_DEVICES 16
#define FS_VOICE_WAVE_BARS   32
#define FS_VOICE_HDR_BYTES   12
#define FS_VOICE_NONCE_BYTES 24
#define FS_VOICE_MAC_BYTES   16
#define FS_VOICE_MAX_OPUS    255

enum fs_voice_pkt_type
{
	FS_VOICE_PKT_PING  = 1,
	FS_VOICE_PKT_AUDIO = 2,
	FS_VOICE_PKT_RELAY = 3
};

/* Pure-C Monocypher AEAD voice packet codec (unit-testable with -DFS_VOICE_PACKET_TEST_ONLY).
 * Returns total packet bytes (> 0) on pack, or Opus payload length (>= 0) on unpack (-1 on failure). */
int fs_voice_pack_packet(
	const unsigned char key[32],
	unsigned char type,
	unsigned char sender_slot,
	unsigned char target_slot,
	unsigned short seq,
	unsigned int ts_ms,
	const unsigned char *opus_data,
	int opus_len,
	unsigned char *out_buf,
	int out_cap);

int fs_voice_unpack_packet(
	const unsigned char key[32],
	const unsigned char *pkt,
	int pkt_len,
	unsigned char *out_type,
	unsigned char *out_sender,
	unsigned char *out_target,
	unsigned short *out_seq,
	unsigned int *out_ts_ms,
	unsigned char *out_opus,
	int opus_cap);

#ifndef FS_VOICE_PACKET_TEST_ONLY

struct fs_voice_peer_desc
{
	char player_id[24];
	char gamertag[40];
	char voice_ep[64];
	char voice_lan_ep[64];
	int remote_muted;
};

struct fs_voice_ctx
{
	int initialized;
	int headless;

	/* Microphone device list */
	char mic_names[FS_VOICE_MAX_DEVICES][128];
	unsigned int mic_ids[FS_VOICE_MAX_DEVICES];
	int mic_count;

	/* Runtime flags */
	int mic_muted;
	int mic_test;
	float input_level;
	int ptt_active;
	int channel_mode; /* 0=Party Chat, 1=Game Chat */
	int party_enabled;
	int game_running;
	int push_to_talk;
	int ptt_vk;
	float vad_threshold;
	float master_volume;
	char active_mic_name[128];

	/* 15-second voice message recorder */
	int rec_state; /* 0=idle, 1=recording, 2=ready */
	int rec_samples;
	float *rec_pcm;
	float rec_bars[FS_VOICE_WAVE_BARS];
	unsigned char *rec_ogg;
	size_t rec_ogg_len;
	int rec_duration_ms;

	/* Voice message playback */
	long play_msg_id;
	int play_total_samples;
	int play_consumed_samples;
	int play_duration_ms;
	void *play_stream; /* SDL_AudioStream* */

	/* Party Voice state */
	int party_active;
	int party_connected;
	char party_id[48];
	char self_pid[24];
	char leader_pid[24];
	int self_slot;
	int leader_slot;
	int member_count;
	unsigned char party_key[32];
	int has_party_key;
	struct fs_voice_peer_desc members[FS_VOICE_MAX_MEMBERS];
	int member_local_muted[FS_VOICE_MAX_MEMBERS];
	float member_volume[FS_VOICE_MAX_MEMBERS];
	float member_level[FS_VOICE_MAX_MEMBERS];
	int member_speaking[FS_VOICE_MAX_MEMBERS];
	unsigned long member_last_heard_ms[FS_VOICE_MAX_MEMBERS];

	/* STUN & LAN endpoint discovery */
	char my_stun_ep[64];
	char my_lan_ep[64];
	int endpoint_dirty;
	int preview_talking;

	/* Thread / SDL internals */
	void *lock;       /* CRITICAL_SECTION* */
	void *mic_stream; /* SDL_AudioStream* */
	void *out_stream; /* SDL_AudioStream* (party output) */
	void *thread;     /* HANDLE */
	volatile long stop_flag;
	char status_text[96];
};

int fs_voice_init(struct fs_voice_ctx *v, int headless);
void fs_voice_shutdown(struct fs_voice_ctx *v);
void fs_voice_refresh_mics(struct fs_voice_ctx *v);
void fs_voice_apply_config(struct fs_voice_ctx *v, const struct fs_config *cfg);
void fs_voice_set_mic_muted(struct fs_voice_ctx *v, int muted);
void fs_voice_set_mic_test(struct fs_voice_ctx *v, int enabled);
float fs_voice_get_input_level(const struct fs_voice_ctx *v);

/* 15s Voice Message Recorder */
int fs_voice_rec_start(struct fs_voice_ctx *v);
void fs_voice_rec_stop(struct fs_voice_ctx *v);
void fs_voice_rec_cancel(struct fs_voice_ctx *v);
int fs_voice_rec_get_state(const struct fs_voice_ctx *v, int *out_dur_ms, float out_bars[FS_VOICE_WAVE_BARS]);
int fs_voice_rec_take_ogg(struct fs_voice_ctx *v, unsigned char **out_ogg, size_t *out_len, int *out_dur_ms);
int fs_voice_rec_preview(struct fs_voice_ctx *v);

/* Voice Message Playback */
int fs_voice_play_ogg(struct fs_voice_ctx *v, long msg_id, const unsigned char *ogg, size_t ogg_len);
void fs_voice_stop_play(struct fs_voice_ctx *v);
int fs_voice_get_play_state(struct fs_voice_ctx *v, long *out_msg_id, int *out_pos_ms, int *out_dur_ms);

/* Party Voice */
void fs_voice_sync_party(
	struct fs_voice_ctx *v,
	const char *party_id,
	const char *self_pid,
	const char *leader_pid,
	const char *voice_key_hex,
	const struct fs_voice_peer_desc *members,
	int member_count,
	const struct fs_config *cfg,
	int game_running);
void fs_voice_set_member_muted(struct fs_voice_ctx *v, const char *player_id, int muted);
void fs_voice_adjust_member_volume(struct fs_voice_ctx *v, const char *player_id, float delta);
float fs_voice_get_member_volume(const struct fs_voice_ctx *v, const char *player_id);
int fs_voice_is_member_local_muted(const struct fs_voice_ctx *v, const char *player_id);
int fs_voice_get_member_speaking(const struct fs_voice_ctx *v, int slot, float *out_level);
int fs_voice_get_member_speaking_by_id(const struct fs_voice_ctx *v, const char *player_id, float *out_level);
int fs_voice_get_active_talkers(
	const struct fs_voice_ctx *v,
	char out_names[FS_VOICE_MAX_MEMBERS][40],
	float out_levels[FS_VOICE_MAX_MEMBERS],
	int max_n);
int fs_voice_consume_endpoint_update(struct fs_voice_ctx *v, char out_stun[64], char out_lan[64], int *out_muted);

/* Main-thread periodic pump (mic recorder + playback progress + preview talkers) */
void fs_voice_tick(struct fs_voice_ctx *v);

#endif /* FS_VOICE_PACKET_TEST_ONLY */

#ifdef __cplusplus
}
#endif

#endif /* FS_VOICE_H */
