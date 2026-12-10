#ifndef STUBBS_ISO_H
#define STUBBS_ISO_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*stubbs_iso_progress_proc)(
	void *context,
	const char *stage,
	const char *file,
	int files_done,
	int files_total,
	unsigned long long bytes_done,
	unsigned long long bytes_total);

struct stubbs_iso_probe_info
{
	int valid;
	int from_cab;
	int map_count;
	unsigned long long total_bytes;
	int has_ui_map;
	char map_names[32][64];
	unsigned long long map_sizes[32];
};

/* Scans a Stubbs the Zombie PC ISO9660/Joliet disc image (either spanned Microsoft CAB
 * Data1.cab/Data11.cab archives or loose .map files) and reports discovered v5 maps. */
int stubbs_iso_probe(
	const char *iso_path,
	struct stubbs_iso_probe_info *out_info,
	char *error,
	int error_size);

/* Extracts all verified Halo v5 Stubbs .map files from iso_path directly into
 * destination_dir (e.g. GAME MAPS\stubbs_maps\) using atomic .part staging.
 * Returns nonzero on success, 0 on error or cancellation. */
int stubbs_iso_extract_maps(
	const char *iso_path,
	const char *destination_dir,
	stubbs_iso_progress_proc progress,
	void *context,
	volatile long *cancel_flag,
	char *error,
	int error_size);

#ifdef __cplusplus
}
#endif

#endif /* STUBBS_ISO_H */
