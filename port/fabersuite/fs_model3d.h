#ifndef FS_MODEL3D_H
#define FS_MODEL3D_H

#include "fs_art.h"

#ifdef __cplusplus
extern "C" {
#endif

void fs_model3d_set_data_root(const char *maps_root);
void fs_model3d_add_fallback_root(const char *dir);
void fs_model3d_preload(void);
void fs_model3d_retry(void);
void fs_model3d_wait_idle(unsigned long timeout_ms);
void fs_model3d_shutdown(void);

/* Returns 1 if the 3D viewport (or loading card) was rendered, 0 if unavailable (caller falls back to 2D). */
int fs_model3d_render(
	struct fs_art_ctx *art,
	float rx, float ry, float rw, float rh, float s,
	int is_elite, int preset,
	int primary_idx, int secondary_idx, int visor_idx, int visor_style, int armor_skin, int armor_fx,
	float mx, float my,
	const struct fs_theme_palette *T);

/* Returns 1 if the cursor was inside the last rendered 3D viewport and zoom changed. */
int fs_model3d_handle_wheel(float mx, float my, int wheel_y);
void fs_model3d_reset_view(void);

/* Returns loader state for the requested slot: 0=idle, 1=loading, 2=ready, 3=unavailable. */
int fs_model3d_get_state(int is_elite, int preset);

/* Renders the real cached 3D Spartan/Elite model to a 300x400 studio PNG in
 * %LOCALAPPDATA%\FaberOnline\cache\game_assets\<game_slug>\armor\m3d_*.png
 * (keeps at most 1 rolling preview PNG per game slug, normalizes '\' -> '/').
 * Returns 1 on success, 0 if model is unavailable or still loading. */
int fs_model3d_render_preview_png(
	const char *game_slug,
	int is_elite, int preset,
	unsigned char pr, unsigned char pg, unsigned char pb,
	unsigned char sr, unsigned char sg, unsigned char sb,
	unsigned char vr, unsigned char vg, unsigned char vb,
	int visor_style, int armor_skin,
	float yaw_deg,
	char *out_path, size_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_MODEL3D_H */
