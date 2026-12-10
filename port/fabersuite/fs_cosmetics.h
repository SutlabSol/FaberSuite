#ifndef FS_COSMETICS_H
#define FS_COSMETICS_H

#include <SDL3/SDL.h>
#include "fs_faberlive.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FS_EMBLEM_FG_COUNT 164
#define FS_EMBLEM_BG_COUNT 16
#define FS_HALO_COLOR_COUNT 18
#define FS_NAMEPLATE_STOCK_COUNT 84
#define FS_NAMEPLATE_COUNT 84
#define FS_NAMEPLATE_MAX_ID 511
#define FS_COUNTRY_COUNT 24

#define FS_MAX_COSMETIC_PACKS 16
#define FS_MAX_PACK_NAMEPLATES 512

#define FS_EM_CACHE_CAP 64
#define FS_NP_CACHE_CAP 32

struct fs_cosmetic_pack
{
	char pack_id[48];
	char pack_name[64];
	int season_num;
	char season_title[96];
	int first_item;
	int item_count;
};

struct fs_pack_nameplate
{
	int id;
	int pack_idx;
	int tier;
	int cost_cr;
	char slug[64];
	char name[64];
	char category[32];
	char file_path[600];
};

struct fs_em_cache_slot
{
	unsigned long long key;
	SDL_Texture *tex;
	unsigned long last_used;
};

struct fs_np_cache_slot
{
	int id;
	SDL_Texture *tex;
	unsigned long last_used;
	int is_synthetic;
};

struct fs_cosmetics_ctx
{
	SDL_Renderer *renderer;
	char suite_root[600];
	char api_base_url[256];
	int allow_remote_fetch;
	unsigned char *fg_atlas;
	int fg_w;
	int fg_h;
	unsigned char *bg_atlas;
	int bg_w;
	int bg_h;
	unsigned long frame_tick;
	struct fs_em_cache_slot em_cache[FS_EM_CACHE_CAP];
	struct fs_np_cache_slot np_cache[FS_NP_CACHE_CAP];
	unsigned char np_dl_state[FS_NAMEPLATE_MAX_ID + 1]; /* 0=idle, 1=queued, 2=ready, 3=failed */
	int dl_queue[64];
	int dl_q_head;
	int dl_q_tail;
	volatile long np_ready_gen;
	volatile long dl_stop;
	void *dl_thread;
	void *dl_ev;
	void *dl_lock;
};

int fs_cosmetics_init(struct fs_cosmetics_ctx *ctx, SDL_Renderer *renderer, const char *suite_root);
void fs_cosmetics_set_api_url(struct fs_cosmetics_ctx *ctx, const char *api_base_url, int allow_remote_fetch);
void fs_cosmetics_shutdown(struct fs_cosmetics_ctx *ctx);
void fs_cosmetics_begin_frame(struct fs_cosmetics_ctx *ctx);

int fs_cosmetics_resolve_cache_dir(char *out_dir, size_t cap);
void fs_cosmetics_request_remote_np(struct fs_cosmetics_ctx *ctx, const char *api_base_url, int np_id, int signed_in);
void fs_cosmetics_ensure_emblem_atlases(struct fs_cosmetics_ctx *ctx, const char *api_base_url, int signed_in);

int fs_cosmetics_scan_packs(const char *suite_root);
int fs_cosmetics_pack_count(void);
const struct fs_cosmetic_pack *fs_cosmetics_pack_get(int pack_idx);
int fs_cosmetics_pack_np_count(void);
const struct fs_pack_nameplate *fs_cosmetics_pack_np_get(int idx);
const struct fs_pack_nameplate *fs_cosmetics_find_pack_np(int np_id);

void fs_cosmetics_draw_emblem(
	struct fs_cosmetics_ctx *ctx,
	int fg, int bg, int sec,
	int c1, int c2, int c3,
	float x, float y, float size,
	unsigned char alpha);

void fs_cosmetics_draw_nameplate(
	struct fs_cosmetics_ctx *ctx,
	int np_id,
	float x, float y, float w, float h,
	unsigned char alpha);

void fs_cosmetics_color_rgb(int color_idx, unsigned char *r, unsigned char *g, unsigned char *b);
const char *fs_cosmetics_color_name(int color_idx);
const char *fs_cosmetics_fg_name(int fg);
const char *fs_cosmetics_bg_name(int bg);
const char *fs_cosmetics_nameplate_name(int np_id);
const char *fs_cosmetics_country_name(int country_idx);
const char *fs_cosmetics_corner_name(int corner_idx);
const char *fs_cosmetics_spartan_preset_name(int preset_idx);
const char *fs_cosmetics_elite_preset_name(int preset_idx);
const char *fs_cosmetics_armor_slot_name(int species, int slot_idx);
void fs_cosmetics_apply_spartan_preset(struct fs_faberce_cosmetics *c, int preset);
void fs_cosmetics_apply_elite_preset(struct fs_faberce_cosmetics *c, int preset);

#ifdef __cplusplus
}
#endif

#endif /* FS_COSMETICS_H */
