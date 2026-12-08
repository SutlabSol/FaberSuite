#include "fs_credits.h"
#include "fs_credits_generated.h"

#include <string.h>

void fs_credits_init(struct fs_credits_state *st)
{
	if (!st)
		return;
	memset(st, 0, sizeof(*st));
}

int fs_credits_tab_count(void)
{
	return FS_CREDIT_TAB_COUNT;
}

const char *fs_credits_tab_title(int tab_idx)
{
	if (tab_idx < 0 || tab_idx >= FS_CREDIT_TAB_COUNT)
		return "";
	return k_fs_credit_tabs[tab_idx].title;
}

int fs_credits_entry_count(int tab_idx)
{
	if (tab_idx < 0 || tab_idx >= FS_CREDIT_TAB_COUNT)
		return 0;
	return k_fs_credit_tabs[tab_idx].entry_count;
}

const struct fs_credit_entry *fs_credits_entry_get(int tab_idx, int row_idx)
{
	if (tab_idx < 0 || tab_idx >= FS_CREDIT_TAB_COUNT)
		return NULL;
	if (row_idx < 0 || row_idx >= k_fs_credit_tabs[tab_idx].entry_count)
		return NULL;
	return &k_fs_credit_tabs[tab_idx].entries[row_idx];
}
