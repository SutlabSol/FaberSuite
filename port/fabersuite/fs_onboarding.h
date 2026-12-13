#ifndef FS_ONBOARDING_H
#define FS_ONBOARDING_H

#include "fs_art.h"
#include "fs_config.h"
#include "fs_downloads.h"
#include "fs_editions.h"
#include "fs_faberlive.h"
#include "fs_setup.h"

#ifdef __cplusplus
extern "C" {
#endif

enum fs_onb_action
{
	FS_ONB_ACT_NONE = 0,
	FS_ONB_ACT_AUTODETECT = 1,
	FS_ONB_ACT_IMPORT_XBOX = 2,
	FS_ONB_ACT_IMPORT_STUBBS_ISO = 3,
	FS_ONB_ACT_QUEUE_ED = 4,
	FS_ONB_ACT_OPEN_SPARTAN = 5,
	FS_ONB_ACT_FINISH = 6,
	FS_ONB_ACT_TOAST = 7,
	FS_ONB_ACT_QUEUE_RECOMMENDED = 8,
	FS_ONB_ACT_INLINE_LOGIN = 9,
	FS_ONB_ACT_INLINE_CODE_LOGIN = 10
};

struct fs_onboarding_state
{
	int open;
	int step; /* 0=Maps, 1=Editions, 2=Spartan */
	int selected_eds[FS_EDITION_COUNT];
	char gamertag_draft[40];
	int input_focused;
	char scan_status[160];
	int auth_mode;  /* 0=Offline Callsign, 1=User/Pass Sign In, 2=6-Digit Code */
	int auth_focus; /* 0=none, 1=gamertag, 2=user, 3=pass, 4=code */
	char user_draft[40];
	char pass_draft[64];
	char code_draft[12];
};

void fs_onboarding_init(struct fs_onboarding_state *onb, const char *initial_tag);
int fs_onboarding_should_auto_open(const struct fs_config *cfg, const struct fs_edition_runtime rt[FS_EDITION_COUNT]);

void fs_onboarding_render(
	struct fs_art_ctx *art,
	const struct fs_onboarding_state *onb,
	const struct fs_setup_state *setup,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_downloads_state *dl,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my);

int fs_onboarding_handle_click(
	struct fs_onboarding_state *onb,
	float mx, float my,
	float x, float y, float w, float h,
	int *out_ed_idx,
	char *out_toast,
	size_t toast_sz);

int fs_onboarding_handle_text(struct fs_onboarding_state *onb, const char *text);
int fs_onboarding_handle_backspace(struct fs_onboarding_state *onb);
int fs_onboarding_handle_tab(struct fs_onboarding_state *onb);

#ifdef __cplusplus
}
#endif

#endif /* FS_ONBOARDING_H */
