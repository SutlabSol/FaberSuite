#ifndef STUBBS_COSMETICS_IO_H
#define STUBBS_COSMETICS_IO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct stubbs_faber_cosmetics_cfg
{
	int valid;
	int fg;
	int bg;
	int sec;
	int c1;
	int c2;
	int c3;
	int np;
	unsigned long stamp;
};

/* Polls HALO_FABER_COSMETICS_FILE (rate-limited) and writes latest emblem/nameplate IDs.
 * Returns 1 if changed or valid. */
int stubbs_cosmetics_io_poll(struct stubbs_faber_cosmetics_cfg *out_cfg);

/* Loads nameplate np_XX.fnp from HALO_FABER_COSMETICS_DIR (or Faber_data/cosmetics fallback)
 * and writes A8R8G8B8 pixels (512x128) into out_argb. Returns 1 on success. */
int stubbs_cosmetics_io_load_nameplate(int np_id, uint32_t *out_argb, int w, int h);

/* Builds 64x64 A8R8G8B8 emblem image from emblems_fg_atlas.png + emblems_bg_atlas.png.
 * Returns 1 on success. */
int stubbs_cosmetics_io_build_emblem(
	int fg, int bg, int sec, int c1, int c2, int c3,
	uint32_t *out_argb64);

#ifdef __cplusplus
}
#endif

#endif /* STUBBS_COSMETICS_IO_H */
