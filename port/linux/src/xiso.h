/*
XISO.H

The maps folder out of an Xbox disc image (xiso.c).
*/

#ifndef __HALO_LINUX_XISO_H
#define __HALO_LINUX_XISO_H

/* called as the copy goes: the file being copied, and the bytes copied of
all the files' */
typedef void (*xiso_progress_proc)(void *context, const char *file, unsigned long long done,
	unsigned long long total);

/* copies the image's maps folder to <destination>/maps; returns nonzero on
success, or 0 with the reason (for the player) in error. Called from any
thread */
int xiso_extract_maps(const char *image_path, const char *destination, xiso_progress_proc progress, void *context,
	char *error, int error_size);
int xiso_extract_maps_ex(const char *image_path, const char *destination, xiso_progress_proc progress, void *context,
	volatile long *cancel_flag, char *error, int error_size);
/* the loading screen's picture (default.xbe's) written to <destination>/maps/loading.tga when the maps folder has
none: maps extracted before the extraction wrote it, whose loading screen's light then swept over black; nonzero if
it was written. Nothing else of the image is read */
int xiso_write_missing_loading_picture(const char *image_path, const char *destination);

/* read-only probe of an Xbox / Xbox 360 disc image: identifies default.xbe
or default.xex, counts .map files inside maps/, and gives a title hint
("halo_ce", "halo2_xbox", "halo3_xbox360", "halo3_odst_xbox360",
"halo_reach_xbox360", or "xbox_title") */
int xiso_probe_disc(const char *image_path, char *out_title_hint, size_t hint_size,
	char *out_exe_name, size_t exe_size, int *out_map_count,
	char *error, int error_size);

/* extracts an Xbox / Xbox 360 title disc into <destination>:
root exe_name (e.g. "default.xbe" or "default.xex"), recursive maps/
(including maps/fonts/ and maps/info/ when include_fonts is nonzero), and
optional bink/ folder (when include_bink is nonzero). Atomic via
<destination>.partial where possible. */
int xiso_extract_title_disc_ex(const char *image_path, const char *destination,
	const char *exe_name, int include_bink, int include_fonts,
	xiso_progress_proc progress, void *context, volatile long *cancel_flag,
	char *error, int error_size);

#endif
