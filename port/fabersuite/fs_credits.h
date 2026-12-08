#ifndef FS_CREDITS_H
#define FS_CREDITS_H

#ifdef __cplusplus
extern "C" {
#endif

struct fs_credit_entry;

struct fs_credits_state
{
	int tab;
	int scroll;
	int selected;
	char notice[128];
};

void fs_credits_init(struct fs_credits_state *st);
int fs_credits_tab_count(void);
const char *fs_credits_tab_title(int tab_idx);
int fs_credits_entry_count(int tab_idx);
const struct fs_credit_entry *fs_credits_entry_get(int tab_idx, int row_idx);

#ifdef __cplusplus
}
#endif

#endif /* FS_CREDITS_H */
