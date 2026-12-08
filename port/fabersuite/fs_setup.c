#include "fs_setup.h"
#include "fs_importers.h"
#include "fs_updater.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static int count_maps_in_dir(const char *dir)
{
	int count = 0;
#ifdef _WIN32
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	snprintf(pat, sizeof(pat), "%s\\*.map", dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) count++;
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	snprintf(pat, sizeof(pat), "%s\\*.yelo", dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) count++;
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
#else
	(void)dir;
#endif
	return count;
}

static void resolve_maps_dir(const char *suite_root, const struct fs_config *cfg, char *out, size_t cap)
{
	const char *m = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS";
	if ((m[0] && m[1] == ':') || m[0] == '\\' || m[0] == '/')
		snprintf(out, cap, "%s", m);
	else
		snprintf(out, cap, "%s\\%s", suite_root, m);
}

void fs_setup_refresh_counts(struct fs_setup_state *st, const char *suite_root, const struct fs_config *cfg)
{
	char maps_root[600], sub[600];
	if (!st) return;
	resolve_maps_dir(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(sub, sizeof(sub), "%s\\maps", maps_root);
	st->xbox_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\custom_maps", maps_root);
	st->custom_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\mcc_maps", maps_root);
	st->mcc_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\stubbs_maps", maps_root);
	st->stubbs_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\yelo_maps", maps_root);
	st->yelo_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\spv3_maps", maps_root);
	st->spv3_maps_count = count_maps_in_dir(sub);
	st->map_counts_valid = 1;
}

static int pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

struct fs_setup_layout
{
	float s;
	float pad;
	float inner_w;
	float col_w;
	float left_x;
	float right_x;
	float theme_y;
	float theme_h;
	float sec1_y;
	float sec1_h;
	float sec2_y;
	float sec2_h;
	float bx, bw, bw_full, bh1, bh3, by1, by2, by3;
	float tx, ty, toggle_row_h;
	float row_base_y, row_step, row_h, btn_w, btn_h;
};

static int su_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 9 ? 9 : v;
}

static void compute_setup_layout(float x, float y, float w, float h, struct fs_setup_layout *L)
{
	float sx = w / 1168.0f;
	float sy = h / 590.0f;
	float s = sx < sy ? sx : sy;
	if (s < 0.85f) s = 0.85f;
	if (s > 1.85f) s = 1.85f;

	L->s = s;
	L->pad = 20.0f * s;
	L->inner_w = w - L->pad * 2.0f;
	L->col_w = (L->inner_w - 16.0f * s) * 0.5f;
	L->left_x = x + L->pad;
	L->right_x = L->left_x + L->col_w + 16.0f * s;
	L->theme_y = y + 50.0f * s;
	L->theme_h = 36.0f * s;
	L->sec1_y = L->theme_y + L->theme_h + 10.0f * s;
	L->sec1_h = h * 0.40f;
	if (L->sec1_h < 224.0f * s) L->sec1_h = 224.0f * s;
	L->sec2_y = L->sec1_y + L->sec1_h + 12.0f * s;
	L->sec2_h = h - (L->sec2_y - y) - 46.0f * s;

	L->bx = L->left_x + 14.0f * s;
	L->bw_full = L->col_w - 28.0f * s;
	L->bw = (L->bw_full - 10.0f * s) * 0.5f;
	L->bh1 = 31.0f * s;
	L->bh3 = 30.0f * s;
	L->by1 = L->sec1_y + 98.0f * s;
	L->by2 = L->by1 + 37.0f * s;
	L->by3 = L->by2 + 37.0f * s;

	L->tx = L->right_x + 14.0f * s;
	L->ty = L->sec1_y + 40.0f * s;
	L->toggle_row_h = (L->sec1_h - 46.0f * s) / 6.0f;

	L->row_base_y = L->sec2_y + 38.0f * s;
	L->row_step = (L->sec2_h - 44.0f * s) / 3.0f;
	L->row_h = L->row_step - 8.0f * s;
	if (L->row_h < 40.0f * s) L->row_h = 40.0f * s;
	L->btn_w = 110.0f * s;
	L->btn_h = 29.0f * s;
}

int fs_setup_handle_click(
	struct fs_setup_state *st,
	float mx, float my,
	float x, float y, float w, float h,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	struct fs_setup_layout L;
	int i;

	if (!st || !cfg) return 0;
	compute_setup_layout(x, y, w, h, &L);

	/* Theme Strip: 5 Launcher Themes */
	{
		float lbl_w = 152.0f * L.s;
		float gap = 8.0f * L.s;
		float pw = (L.inner_w - lbl_w - 20.0f * L.s - (float)(FS_THEME_COUNT - 1) * gap) / (float)FS_THEME_COUNT;
		float py = L.theme_y + 4.0f * L.s;
		float ph = L.theme_h - 8.0f * L.s;
		for (i = 0; i < FS_THEME_COUNT; i++)
		{
			float px = L.left_x + lbl_w + (float)i * (pw + gap);
			if (pt_in(mx, my, px, py, pw, ph))
			{
				cfg->theme = i;
				fs_config_save(cfg, toml_path);
				snprintf(st->status_msg, sizeof(st->status_msg), "Launcher theme set to %s.", fs_theme_display_name(i));
				st->status_ok = 1;
				return 1;
			}
		}
	}

	/* Left Section 1: Shared GAME MAPS/ & Importers */
	{
		char picked[600];

		if (pt_in(mx, my, L.bx, L.by1, L.bw, L.bh1))
		{
			if (fs_pick_folder_dialog("Select Halo Xbox maps Folder (containing ui.map or maps\\ui.map)", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_xbox_maps_folder(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by1, L.bw, L.bh1))
		{
			if (fs_pick_file_dialog("Xbox ISO (*.iso)\0*.iso\0All Files (*.*)\0*.*\0", "Select Halo: Combat Evolved Xbox .ISO", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_xbox_iso(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, L.bx, L.by2, L.bw, L.bh1))
		{
			if (fs_pick_file_dialog("SPV3 Archive / Installer (*.zip;*.7z)\0*.zip;*.7z\0All Files (*.*)\0*.*\0", "Select SPV3 Archive", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_spv3(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by2, L.bw, L.bh1))
		{
			if (fs_pick_folder_dialog("Select Stubbs PC Game Folder", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_stubbs_folder(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, L.bx, L.by3, L.bw_full, L.bh3))
		{
			int moved = 0, skipped = 0;
			st->status_ok = fs_migrate_legacy_maps_to_root(suite_root, cfg, &moved, &skipped, st->status_msg, sizeof(st->status_msg));
			fs_setup_refresh_counts(st, suite_root, cfg);
			fs_editions_refresh_status(suite_root, cfg, rt);
			return 1;
		}
	}

	/* Right Section 2: Launchpad Card Visibility Toggles */
	{
		int row_idx = 0;
		for (i = FS_ED_OPENFORGE; i < FS_EDITION_COUNT; i++)
		{
			float ry = L.ty + (float)row_idx * L.toggle_row_h;
			if (pt_in(mx, my, L.tx, ry, L.col_w - 28.0f * L.s, L.toggle_row_h - 3.0f * L.s))
			{
				int cur = fs_edition_is_visible(i, cfg);
				fs_edition_set_visible(i, cfg, !cur);
				fs_config_save(cfg, toml_path);
				fs_editions_refresh_status(suite_root, cfg, rt);
				snprintf(st->status_msg, sizeof(st->status_msg), "%s card %s on Launchpad.",
					fs_editions_get(i)->title, !cur ? "shown" : "hidden");
				st->status_ok = 1;
				return 1;
			}
			row_idx++;
		}
	}

	/* Bottom Section 3: External Clients Manager */
	for (i = 0; i < 3; i++)
	{
		int ed_idx = FS_ED_OPENCE + i;
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		float row_y = L.row_base_y + (float)i * L.row_step;
		float btn_y = row_y + (L.row_h - L.btn_h) * 0.5f;
		float gap = 8.0f * L.s;
		float b1 = x + w - L.pad - 16.0f * L.s - L.btn_w * 4.0f - gap * 3.0f;
		float b2 = b1 + L.btn_w + gap;
		float b3 = b2 + L.btn_w + gap;
		float b4 = b3 + L.btn_w + gap;
		char picked[600];

		if (pt_in(mx, my, b1, btn_y, L.btn_w, L.btn_h))
		{
			if (fs_pick_file_dialog("Release Archive (*.zip)\0*.zip\0All Files (*.*)\0*.*\0", "Select External Release .ZIP", picked, sizeof(picked)))
			{
				char err[200] = "";
				st->status_ok = fs_zip_validate_and_install_edition(ed_idx, picked, suite_root, "local-zip", err, sizeof(err));
				if (st->status_ok)
				{
					fs_edition_set_visible(ed_idx, cfg, 1);
					fs_config_save(cfg, toml_path);
					snprintf(st->status_msg, sizeof(st->status_msg), "Installed %s cleanly from ZIP.", ed->title);
				}
				else
				{
					snprintf(st->status_msg, sizeof(st->status_msg), "%s install failed: %s", ed->title, err);
				}
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, b2, btn_y, L.btn_w, L.btn_h))
		{
			st->status_ok = fs_updater_check_and_install_edition(ed_idx, suite_root, 1, &rt[ed_idx], st->status_msg, sizeof(st->status_msg));
			if (st->status_ok)
			{
				fs_edition_set_visible(ed_idx, cfg, 1);
				fs_config_save(cfg, toml_path);
			}
			fs_editions_refresh_status(suite_root, cfg, rt);
			return 1;
		}
		if (pt_in(mx, my, b3, btn_y, L.btn_w, L.btn_h))
		{
			st->status_ok = fs_updater_check_and_install_edition(ed_idx, suite_root, 0, &rt[ed_idx], st->status_msg, sizeof(st->status_msg));
			fs_editions_refresh_status(suite_root, cfg, rt);
			return 1;
		}
		if (rt[ed_idx].installed && pt_in(mx, my, b4, btn_y, L.btn_w, L.btn_h))
		{
			fs_edition_uninstall_external(ed_idx, suite_root);
			fs_editions_refresh_status(suite_root, cfg, rt);
			snprintf(st->status_msg, sizeof(st->status_msg), "Uninstalled %s (saves & GAME MAPS/ preserved).", ed->title);
			st->status_ok = 1;
			return 1;
		}
	}

	return 0;
}

void fs_setup_render(
	struct fs_art_ctx *art,
	struct fs_setup_state *st,
	float x, float y, float w, float h,
	float mx, float my,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	struct fs_setup_layout L;
	char maps_root[600], line[256];
	int i;

	if (!st->map_counts_valid)
		fs_setup_refresh_counts(st, suite_root, cfg);
	compute_setup_layout(x, y, w, h, &L);

	/* Glass Modal frame */
	fs_art_draw_glass_panel(art, x, y, w, h, 14.0f * L.s, T->chrome_r, T->chrome_g, T->chrome_b, 246, T->pri_r, T->pri_g, T->pri_b, 200, 1);
	fs_art_draw_ce_brackets(art, x + 6.0f * L.s, y + 6.0f * L.s, w - 12.0f * L.s, h - 12.0f * L.s, 18.0f * L.s, 2.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 180);
	fs_art_draw_text(art, FS_FONT_HALO, "CONTENT SETUP & APPEARANCE",
		x + L.pad, y + 12.0f * L.s, su_px(22.0f, L.s), T->pri_r, T->pri_g, T->pri_b, 255, w - 200.0f * L.s);
	fs_art_pill_button(art, x + w - L.pad - 116.0f * L.s, y + 13.0f * L.s, 116.0f * L.s, 28.0f * L.s, "CLOSE [ESC]",
		pt_in(mx, my, x + w - L.pad - 116.0f * L.s, y + 13.0f * L.s, 116.0f * L.s, 28.0f * L.s), 0, T->pri_r, T->pri_g, T->pri_b, su_px(11.0f, L.s));

	/* 5-Theme Switcher Strip */
	{
		float lbl_w = 152.0f * L.s;
		float gap = 8.0f * L.s;
		float pw = (L.inner_w - lbl_w - 20.0f * L.s - (float)(FS_THEME_COUNT - 1) * gap) / (float)FS_THEME_COUNT;
		float py = L.theme_y + 4.0f * L.s;
		float ph = L.theme_h - 8.0f * L.s;
		fs_art_draw_glass_panel(art, L.left_x, L.theme_y, L.inner_w, L.theme_h, 9.0f * L.s,
			T->panel_r, T->panel_g, T->panel_b, 235, T->border_r, T->border_g, T->border_b, 190, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "LAUNCHER THEME:",
			L.left_x + 12.0f * L.s, L.theme_y + 10.0f * L.s, su_px(12.0f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, lbl_w - 16.0f * L.s);
		for (i = 0; i < FS_THEME_COUNT; i++)
		{
			const struct fs_theme_palette *tp = fs_art_theme_palette_by_id(i);
			float px = L.left_x + lbl_w + (float)i * (pw + gap);
			fs_art_pill_button(art, px, py, pw, ph, tp->name,
				pt_in(mx, my, px, py, pw, ph), cfg->theme == i,
				tp->pri_r, tp->pri_g, tp->pri_b, su_px(10.5f, L.s));
		}
	}

	/* Section 1: Shared GAME MAPS/ & Importers */
	resolve_maps_dir(suite_root, cfg, maps_root, sizeof(maps_root));
	fs_art_draw_glass_panel(art, L.left_x, L.sec1_y, L.col_w, L.sec1_h, 10.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SHARED GAME MAPS\\ DIRECTORY & IMPORTERS",
		L.left_x + 14.0f * L.s, L.sec1_y + 10.0f * L.s, su_px(13.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.col_w - 28.0f * L.s);
	snprintf(line, sizeof(line), "Root: %s", maps_root);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L.left_x + 14.0f * L.s, L.sec1_y + 32.0f * L.s, su_px(12.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, L.col_w - 28.0f * L.s);
	snprintf(line, sizeof(line), "maps/: %d   |   custom_maps/: %d   |   mcc_maps/: %d",
		st->xbox_maps_count, st->custom_maps_count, st->mcc_maps_count);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L.left_x + 14.0f * L.s, L.sec1_y + 53.0f * L.s, su_px(12.0f, L.s), T->pri_r, T->pri_g, T->pri_b, 255, L.col_w - 28.0f * L.s);
	snprintf(line, sizeof(line), "stubbs_maps/: %d   |   yelo_maps/: %d   |   spv3_maps/: %d",
		st->stubbs_maps_count, st->yelo_maps_count, st->spv3_maps_count);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L.left_x + 14.0f * L.s, L.sec1_y + 73.0f * L.s, su_px(12.0f, L.s), 52, 211, 153, 255, L.col_w - 28.0f * L.s);

	fs_art_button(art, L.bx, L.by1, L.bw, L.bh1, "IMPORT MAPS FOLDER",
		pt_in(mx, my, L.bx, L.by1, L.bw, L.bh1), 0, T->pri_r, T->pri_g, T->pri_b, su_px(11.5f, L.s));
	fs_art_button(art, L.bx + L.bw + 10.0f * L.s, L.by1, L.bw, L.bh1, "IMPORT XBOX .ISO",
		pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by1, L.bw, L.bh1), 0, 34, 197, 94, su_px(11.5f, L.s));
	fs_art_button(art, L.bx, L.by2, L.bw, L.bh1, "IMPORT HALO SPV3",
		pt_in(mx, my, L.bx, L.by2, L.bw, L.bh1), 0, 167, 139, 250, su_px(11.5f, L.s));
	fs_art_button(art, L.bx + L.bw + 10.0f * L.s, L.by2, L.bw, L.bh1, "IMPORT STUBBS PC",
		pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by2, L.bw, L.bh1), 0, 20, 184, 166, su_px(11.5f, L.s));
	fs_art_button(art, L.bx, L.by3, L.bw_full, L.bh3, "MIGRATE LEGACY MAPS (AUTO MOVE MAPS/ -> GAME MAPS/)",
		pt_in(mx, my, L.bx, L.by3, L.bw_full, L.bh3), 0, T->sec_r, T->sec_g, T->sec_b, su_px(11.0f, L.s));

	/* Section 2: Launchpad Visibility Toggles */
	fs_art_draw_glass_panel(art, L.right_x, L.sec1_y, L.col_w, L.sec1_h, 10.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "LAUNCHPAD CARD VISIBILITY (FABERSUITE.TOML)",
		L.right_x + 14.0f * L.s, L.sec1_y + 10.0f * L.s, su_px(13.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.col_w - 28.0f * L.s);
	{
		int row_idx = 0;
		for (i = FS_ED_OPENFORGE; i < FS_EDITION_COUNT; i++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(i);
			int vis = fs_edition_is_visible(i, cfg);
			float ry = L.ty + (float)row_idx * L.toggle_row_h;
			float rh = L.toggle_row_h - 3.0f * L.s;
			int hov = pt_in(mx, my, L.tx, ry, L.col_w - 28.0f * L.s, rh);
			unsigned char ar, ag, ab;
			float tg_h = 17.0f * L.s;
			fs_art_edition_accent(i, &ar, &ag, &ab);
			fs_art_draw_rounded_box(art, L.tx, ry, L.col_w - 28.0f * L.s, rh, 6.0f * L.s,
				hov ? T->surf_r : T->chrome_r, hov ? T->surf_g : T->chrome_g, hov ? T->surf_b : T->chrome_b, 224);
			fs_art_draw_toggle(art, L.tx + 6.0f * L.s, ry + (rh - tg_h) * 0.5f, 32.0f * L.s, tg_h, vis, hov, ar, ag, ab);
			fs_art_draw_text(art, FS_FONT_REGULAR, ed->title,
				L.tx + 46.0f * L.s, ry + (rh - 14.0f * L.s) * 0.5f - 1.0f, su_px(12.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.col_w - 150.0f * L.s);
			fs_art_draw_text(art, FS_FONT_BOLD, vis ? "SHOWN" : "HIDDEN",
				L.right_x + L.col_w - 78.0f * L.s, ry + (rh - 12.0f * L.s) * 0.5f - 1.0f, su_px(11.0f, L.s),
				vis ? 52 : T->mut_r, vis ? 211 : T->mut_g, vis ? 153 : T->mut_b, 255, 64.0f * L.s);
			row_idx++;
		}
	}

	/* Section 3: External Clients Manager */
	fs_art_draw_glass_panel(art, L.left_x, L.sec2_y, L.inner_w, L.sec2_h, 10.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "EXTERNAL COMMUNITY CLIENTS (SHARED GAME MAPS/ - ZERO FABERLIVE STAT / ACHIEVEMENT SCORING)",
		L.left_x + 14.0f * L.s, L.sec2_y + 10.0f * L.s, su_px(12.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.inner_w - 28.0f * L.s);

	for (i = 0; i < 3; i++)
	{
		int ed_idx = FS_ED_OPENCE + i;
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &rt[ed_idx];
		float row_y = L.row_base_y + (float)i * L.row_step;
		float row_w = L.inner_w - 28.0f * L.s;
		float btn_y = row_y + (L.row_h - L.btn_h) * 0.5f;
		float gap = 8.0f * L.s;
		float b1 = L.left_x + 14.0f * L.s + row_w - 16.0f * L.s - L.btn_w * 4.0f - gap * 3.0f;
		float b2 = b1 + L.btn_w + gap;
		float b3 = b2 + L.btn_w + gap;
		float b4 = b3 + L.btn_w + gap;
		unsigned char ar, ag, ab;
		char meta[192];

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_glass_panel(art, L.left_x + 14.0f * L.s, row_y, row_w, L.row_h, 10.0f * L.s,
			T->surf_r, T->surf_g, T->surf_b, 235, ar, ag, ab, 155, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, ed->title,
			L.left_x + 28.0f * L.s, row_y + 6.0f * L.s, su_px(14.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, 220.0f * L.s);
		fs_art_draw_pill(art, L.left_x + 245.0f * L.s, row_y + 6.0f * L.s, 106.0f * L.s, 20.0f * L.s,
			r->installed ? "READY" : "NOT INSTALLED",
			T->chrome_r, T->chrome_g, T->chrome_b, 230,
			r->installed ? 34 : 110, r->installed ? 197 : 128, r->installed ? 94 : 150, 210,
			r->installed ? 52 : T->mut_r, r->installed ? 211 : T->mut_g, r->installed ? 153 : T->mut_b, 1, su_px(10.0f, L.s));
		snprintf(meta, sizeof(meta), "Installed: %s  |  Repo: %s",
			r->installed_version[0] ? r->installed_version : "none",
			ed->github_repo ? ed->github_repo : "");
		fs_art_draw_text(art, FS_FONT_REGULAR, meta,
			L.left_x + 28.0f * L.s, row_y + L.row_h * 0.54f, su_px(11.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, b1 - L.left_x - 36.0f * L.s);

		fs_art_button(art, b1, btn_y, L.btn_w, L.btn_h, "IMPORT .ZIP", pt_in(mx, my, b1, btn_y, L.btn_w, L.btn_h), 0, ar, ag, ab, su_px(11.0f, L.s));
		fs_art_button(art, b2, btn_y, L.btn_w, L.btn_h, "DOWNLOAD", pt_in(mx, my, b2, btn_y, L.btn_w, L.btn_h), 0, T->pri_r, T->pri_g, T->pri_b, su_px(11.0f, L.s));
		fs_art_button(art, b3, btn_y, L.btn_w, L.btn_h, "CHECK UPDATE", pt_in(mx, my, b3, btn_y, L.btn_w, L.btn_h), 0, T->sec_r, T->sec_g, T->sec_b, su_px(11.0f, L.s));
		if (r->installed)
			fs_art_button(art, b4, btn_y, L.btn_w, L.btn_h, "UNINSTALL", pt_in(mx, my, b4, btn_y, L.btn_w, L.btn_h), 0, 239, 68, 68, su_px(11.0f, L.s));
	}

	/* Status banner */
	fs_art_draw_glass_panel(art, L.left_x, y + h - 38.0f * L.s, L.inner_w, 28.0f * L.s, 8.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 240,
		st->status_ok ? 52 : T->sec_r, st->status_ok ? 211 : T->sec_g, st->status_ok ? 153 : T->sec_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		st->status_msg[0] ? st->status_msg : "Use IMPORT MAPS FOLDER or IMPORT XBOX .ISO above to populate GAME MAPS\\maps\\ui.map.",
		L.left_x + 12.0f * L.s, y + h - 31.0f * L.s, su_px(12.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.inner_w - 24.0f * L.s);
}
