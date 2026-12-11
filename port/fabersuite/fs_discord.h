#ifndef FS_DISCORD_H
#define FS_DISCORD_H

#ifdef __cplusplus
extern "C" {
#endif

struct fs_discord_ctx
{
	int initialized;
	int enabled;
	int connected;
	char details[128];
	char state_text[128];
	int party_size;
	int party_max;
	int dirty;
	void *lock;
	void *ev;
	void *thread;
	volatile long stop_flag;
};

int fs_discord_init(struct fs_discord_ctx *d, int enabled);
void fs_discord_shutdown(struct fs_discord_ctx *d);
void fs_discord_set_enabled(struct fs_discord_ctx *d, int enabled);
void fs_discord_set_activity(struct fs_discord_ctx *d, const char *details, const char *state_text, int party_size, int party_max);

#ifdef __cplusplus
}
#endif

#endif /* FS_DISCORD_H */
