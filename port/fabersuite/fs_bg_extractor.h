#ifndef FS_BG_EXTRACTOR_H
#define FS_BG_EXTRACTOR_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct fs_bg_item
{
	char id[32];
	char label[64];
	char path[256];
};

/*
 * BYOD Local Background Scanner (read-only on user installs, caches only in %LOCALAPPDATA%\FaberOnline\cache\backgrounds\).
 * Never commits, modifies, or redistributes any retail game media.
 */
int fs_bg_scan_local(const char *suite_root, const char *mcc_root_override,
	struct fs_bg_item *out_items, int max_items);

int fs_bg_get_cache_dir(char *out, size_t cap);
int fs_bg_get_user_dir(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_BG_EXTRACTOR_H */
