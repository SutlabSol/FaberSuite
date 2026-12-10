#ifndef FS_MIGRATOR_H
#define FS_MIGRATOR_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_HUB_LAYOUT_VERSION 3
#define FS_APP_LAYOUT_VERSION 2

/* Non-destructively merges legacy folder layouts when upgrading across schemas:
 * - Atomic MoveFileExA (cross-volume copy+verify+delete fallback)
 * - Differing collisions backed up as <file>.pre_v<ver>.bak (never overwritten)
 * - Writes append-only migration_v<ver>.log
 * - Never touches external GAME MAPS/ directory. */
int fs_migrator_run_app_dir(
	const char *app_dir,
	const char *slug,
	int target_schema,
	char *log_summary,
	size_t cap);

int fs_migrator_run_hub_root(
	const char *hub_root,
	char *log_summary,
	size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_MIGRATOR_H */
