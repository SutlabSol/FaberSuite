#ifndef FS_WELCOME_H
#define FS_WELCOME_H

#include "fs_art.h"
#include "fs_cosmetics.h"
#include "fs_faberlive.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_SAVED_ACCOUNTS_MAX 8

enum fs_welcome_action
{
	FS_WEL_ACT_NONE = 0,
	FS_WEL_ACT_SIGNIN_SAVED = 1,
	FS_WEL_ACT_REMOVE_SAVED = 2,
	FS_WEL_ACT_TOGGLE_AUTO = 3,
	FS_WEL_ACT_SUBMIT_LOGIN = 4,
	FS_WEL_ACT_SUBMIT_CREATE = 5,
	FS_WEL_ACT_SUBMIT_CODE = 6,
	FS_WEL_ACT_CONTINUE_OFFLINE = 7,
	FS_WEL_ACT_CYCLE_THEME = 8,
	FS_WEL_ACT_TOAST = 9
};

struct fs_saved_account
{
	char user_id[48];
	char username[48];
	char profile_name[48];
	char primary_device_id[48];
	char token[256];
	int linked_count;
	int this_pc_linked;
	int gamerscore;
	int credits;
	int emblem_fg;
	int emblem_bg;
	int emblem_sec_layer;
	int emblem_pri_col;
	int emblem_sec_col;
	int emblem_bg_col;
	unsigned long last_seen_epoch;
	int auto_signin;
};

struct fs_welcome_state
{
	struct fs_saved_account accounts[FS_SAVED_ACCOUNTS_MAX];
	int account_count;
	int selected_idx;

	int auth_tab;     /* 0=Sign In, 1=Create Account, 2=6-Digit Code */
	int focus_field;  /* 0=none, 1=user, 2=pass, 3=gamertag, 4=code */
	char user_draft[48];
	char pass_draft[64];
	char tag_draft[40];
	char code_draft[16];
	int remember_checked;
	int auto_checked;
	int awaiting_auth_enter;

	char suite_root[600];
};

void fs_welcome_init(struct fs_welcome_state *w, const char *suite_root);
void fs_welcome_accounts_load(struct fs_welcome_state *w);
void fs_welcome_accounts_save(const struct fs_welcome_state *w);
void fs_welcome_upsert_from_live(struct fs_welcome_state *w, const struct fs_faberlive_state *live, int set_auto_signin);
int fs_welcome_set_auto_signin(struct fs_welcome_state *w, int idx);
int fs_welcome_remove_account(struct fs_welcome_state *w, int idx);
int fs_welcome_find_auto_signin(const struct fs_welcome_state *w);
void fs_welcome_seed_preview(struct fs_welcome_state *w);

void fs_welcome_render(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos,
	const struct fs_welcome_state *w,
	const struct fs_faberlive_state *live,
	float x, float y, float bw, float bh,
	float mx, float my, float s);

int fs_welcome_handle_click(
	struct fs_welcome_state *w,
	float mx, float my,
	float x, float y, float bw, float bh,
	float s,
	int *out_idx,
	char *out_toast,
	size_t toast_sz);

int fs_welcome_handle_text(struct fs_welcome_state *w, const char *text);
int fs_welcome_handle_backspace(struct fs_welcome_state *w);
int fs_welcome_handle_tab(struct fs_welcome_state *w, int reverse);
int fs_welcome_handle_enter(struct fs_welcome_state *w, int *out_idx);

#ifdef __cplusplus
}
#endif

#endif /* FS_WELCOME_H */
