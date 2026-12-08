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
	const char *m = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "MAPS";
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
	snprintf(sub, sizeof(sub), "%s\\spv3_maps", maps_root);
	st->spv3_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\stubbs_maps", maps_root);
	st->stubbs_maps_count = count_maps_in_dir(sub);
	st->map_counts_valid = 1;
}

static int pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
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
	float pad = 18.0f;
	float inner_w = w - pad * 2.0f;
	float col_w = (inner_w - 16.0f) * 0.5f;
	float left_x = x + pad;
	float right_x = left_x + col_w + 16.0f;
	float sec1_y = y + 54.0f;
	float sec1_h = 198.0f;
	float sec2_y = sec1_y + sec1_h + 14.0f;
	int i;

	(void)h;
	if (!st || !cfg) return 0;

	/* Left Section 1: Shared MAPS/ & Importers */
	{
		float bx = left_x + 14.0f;
		float bw = (col_w - 38.0f) * 0.5f;
		float by1 = sec1_y + 92.0f;
		float by2 = by1 + 42.0f;
		char picked[600];

		if (pt_in(mx, my, bx, by1, bw, 34.0f))
		{
			int moved = 0, skipped = 0;
			st->status_ok = fs_migrate_legacy_maps_to_root(suite_root, cfg, &moved, &skipped, st->status_msg, sizeof(st->status_msg));
			fs_setup_refresh_counts(st, suite_root, cfg);
			fs_editions_refresh_status(suite_root, cfg, rt);
			return 1;
		}
		if (pt_in(mx, my, bx + bw + 10.0f, by1, bw, 34.0f))
		{
			if (fs_pick_file_dialog("Xbox ISO (*.iso)\0*.iso\0All Files (*.*)\0*.*\0", "Select Halo: Combat Evolved Xbox .ISO", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_xbox_iso(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, bx, by2, bw, 34.0f))
		{
			if (fs_pick_file_dialog("SPV3 Archive / Installer (*.zip;*.7z)\0*.zip;*.7z\0All Files (*.*)\0*.*\0", "Select SPV3 Archive", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_spv3(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
		if (pt_in(mx, my, bx + bw + 10.0f, by2, bw, 34.0f))
		{
			if (fs_pick_folder_dialog("Select Stubbs PC Game Folder", picked, sizeof(picked)))
			{
				st->status_ok = fs_import_stubbs_folder(picked, suite_root, cfg, st->status_msg, sizeof(st->status_msg));
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
			}
			return 1;
		}
	}

	/* Right Section 2: Launchpad Card Visibility Toggles */
	{
		float tx = right_x + 14.0f;
		float ty = sec1_y + 42.0f;
		float row_h = 24.0f;
		int row_idx = 0;
		for (i = FS_ED_OPENFORGE; i < FS_EDITION_COUNT; i++)
		{
			float ry = ty + (float)row_idx * row_h;
			if (pt_in(mx, my, tx, ry, col_w - 28.0f, row_h - 2.0f))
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
		float row_y = sec2_y + 46.0f + (float)i * 58.0f;
		float btn_y = row_y + 10.0f;
		float btn_w = 108.0f;
		float b1 = x + w - pad - 16.0f - btn_w * 4.0f - 24.0f;
		float b2 = b1 + btn_w + 8.0f;
		float b3 = b2 + btn_w + 8.0f;
		float b4 = b3 + btn_w + 8.0f;
		char picked[600];

		if (pt_in(mx, my, b1, btn_y, btn_w, 32.0f))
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
		if (pt_in(mx, my, b2, btn_y, btn_w, 32.0f))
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
		if (pt_in(mx, my, b3, btn_y, btn_w, 32.0f))
		{
			st->status_ok = fs_updater_check_and_install_edition(ed_idx, suite_root, 0, &rt[ed_idx], st->status_msg, sizeof(st->status_msg));
			fs_editions_refresh_status(suite_root, cfg, rt);
			return 1;
		}
		if (rt[ed_idx].installed && pt_in(mx, my, b4, btn_y, btn_w, 32.0f))
		{
			fs_edition_uninstall_external(ed_idx, suite_root);
			fs_editions_refresh_status(suite_root, cfg, rt);
			snprintf(st->status_msg, sizeof(st->status_msg), "Uninstalled %s (saves & MAPS/ preserved).", ed->title);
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
	float pad = 18.0f;
	float inner_w = w - pad * 2.0f;
	float col_w = (inner_w - 16.0f) * 0.5f;
	float left_x = x + pad;
	float right_x = left_x + col_w + 16.0f;
	float sec1_y = y + 54.0f;
	float sec1_h = 198.0f;
	float sec2_y = sec1_y + sec1_h + 14.0f;
	float sec2_h = h - (sec2_y - y) - 52.0f;
	char maps_root[600], line[256];
	int i;

	if (!st->map_counts_valid)
		fs_setup_refresh_counts(st, suite_root, cfg);

	/* Modal frame */
	fs_art_draw_panel(art->renderer, x, y, w, h, 9, 13, 22, 245, 56, 189, 248, 175, 1);
	fs_art_draw_text(art, FS_FONT_BOLD, "CONTENT SETUP & EXTERNAL CLIENTS", x + pad, y + 14.0f, 20, 240, 246, 255, 255, w - 180.0f);
	fs_art_draw_text(art, FS_FONT_REGULAR, "ESC / BACK TO LAUNCHPAD", x + w - 188.0f, y + 18.0f, 12, 148, 163, 184, 255, 170.0f);

	/* Section 1: Shared MAPS/ & Importers */
	resolve_maps_dir(suite_root, cfg, maps_root, sizeof(maps_root));
	fs_art_draw_panel(art->renderer, left_x, sec1_y, col_w, sec1_h, 14, 20, 32, 235, 45, 62, 88, 200, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SHARED MAPS\\ DIRECTORY & IMPORTERS", left_x + 14.0f, sec1_y + 10.0f, 14, 245, 166, 35, 255, col_w - 28.0f);
	snprintf(line, sizeof(line), "Root: %s", maps_root);
	fs_art_draw_text(art, FS_FONT_REGULAR, line, left_x + 14.0f, sec1_y + 34.0f, 13, 203, 213, 225, 255, col_w - 28.0f);
	snprintf(line, sizeof(line), "Xbox/CE: %d maps   |   SPV3: %d maps   |   Stubbs: %d maps",
		st->xbox_maps_count, st->spv3_maps_count, st->stubbs_maps_count);
	fs_art_draw_text(art, FS_FONT_REGULAR, line, left_x + 14.0f, sec1_y + 58.0f, 13, 56, 189, 248, 255, col_w - 28.0f);

	{
		float bx = left_x + 14.0f;
		float bw = (col_w - 38.0f) * 0.5f;
		float by1 = sec1_y + 92.0f;
		float by2 = by1 + 42.0f;
		fs_art_button(art, bx, by1, bw, 34.0f, "MIGRATE LEGACY MAPS", pt_in(mx, my, bx, by1, bw, 34.0f), 0, 56, 189, 248, 12);
		fs_art_button(art, bx + bw + 10.0f, by1, bw, 34.0f, "IMPORT XBOX .ISO", pt_in(mx, my, bx + bw + 10.0f, by1, bw, 34.0f), 0, 34, 197, 94, 12);
		fs_art_button(art, bx, by2, bw, 34.0f, "IMPORT HALO SPV3", pt_in(mx, my, bx, by2, bw, 34.0f), 0, 167, 139, 250, 12);
		fs_art_button(art, bx + bw + 10.0f, by2, bw, 34.0f, "IMPORT STUBBS PC", pt_in(mx, my, bx + bw + 10.0f, by2, bw, 34.0f), 0, 20, 184, 166, 12);
	}

	/* Section 2: Launchpad Visibility Toggles */
	fs_art_draw_panel(art->renderer, right_x, sec1_y, col_w, sec1_h, 14, 20, 32, 235, 45, 62, 88, 200, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "LAUNCHPAD CARD VISIBILITY (FABERSUITE.TOML)", right_x + 14.0f, sec1_y + 10.0f, 14, 245, 166, 35, 255, col_w - 28.0f);
	{
		float tx = right_x + 14.0f;
		float ty = sec1_y + 42.0f;
		float row_h = 24.0f;
		int row_idx = 0;
		for (i = FS_ED_OPENFORGE; i < FS_EDITION_COUNT; i++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(i);
			int vis = fs_edition_is_visible(i, cfg);
			float ry = ty + (float)row_idx * row_h;
			int hov = pt_in(mx, my, tx, ry, col_w - 28.0f, row_h - 2.0f);
			unsigned char ar, ag, ab;
			fs_art_edition_accent(i, &ar, &ag, &ab);
			fs_art_fill_rect(art->renderer, tx, ry, col_w - 28.0f, row_h - 3.0f, hov ? 26 : 18, hov ? 36 : 25, hov ? 52 : 38, 220);
			fs_art_draw_panel(art->renderer, tx + 6.0f, ry + 3.0f, 15.0f, 15.0f,
				vis ? ar : 15, vis ? ag : 20, vis ? ab : 30, 255, ar, ag, ab, 220, 0);
			fs_art_draw_text(art, FS_FONT_REGULAR, ed->title, tx + 30.0f, ry + 2.0f, 13, 235, 242, 250, 255, col_w - 130.0f);
			fs_art_draw_text(art, FS_FONT_BOLD, vis ? "SHOWN" : "HIDDEN", right_x + col_w - 78.0f, ry + 2.0f, 12,
				vis ? 52 : 120, vis ? 211 : 132, vis ? 153 : 148, 255, 64.0f);
			row_idx++;
		}
	}

	/* Section 3: External Clients Manager */
	fs_art_draw_panel(art->renderer, left_x, sec2_y, inner_w, sec2_h, 14, 20, 32, 235, 45, 62, 88, 200, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "EXTERNAL COMMUNITY CLIENTS (SHARED MAPS/ - ZERO FABERLIVE STAT / ACHIEVEMENT SCORING)",
		left_x + 14.0f, sec2_y + 12.0f, 13, 245, 166, 35, 255, inner_w - 28.0f);

	for (i = 0; i < 3; i++)
	{
		int ed_idx = FS_ED_OPENCE + i;
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &rt[ed_idx];
		float row_y = sec2_y + 46.0f + (float)i * 58.0f;
		float row_w = inner_w - 28.0f;
		float btn_y = row_y + 10.0f;
		float btn_w = 108.0f;
		float b1 = left_x + 14.0f + row_w - 16.0f - btn_w * 4.0f - 24.0f;
		float b2 = b1 + btn_w + 8.0f;
		float b3 = b2 + btn_w + 8.0f;
		float b4 = b3 + btn_w + 8.0f;
		unsigned char ar, ag, ab;
		char meta[192];

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_panel(art->renderer, left_x + 14.0f, row_y, row_w, 52.0f, 18, 25, 38, 235, ar, ag, ab, 140, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, ed->title, left_x + 28.0f, row_y + 6.0f, 15, 240, 246, 255, 255, 280.0f);
		snprintf(meta, sizeof(meta), "%s  |  Installed: %s  |  Repo: %s",
			r->installed ? "READY" : "NOT INSTALLED",
			r->installed_version[0] ? r->installed_version : "none",
			ed->github_repo ? ed->github_repo : "");
		fs_art_draw_text(art, FS_FONT_REGULAR, meta, left_x + 28.0f, row_y + 27.0f, 12, 165, 180, 200, 255, b1 - left_x - 36.0f);

		fs_art_button(art, b1, btn_y, btn_w, 32.0f, "IMPORT .ZIP", pt_in(mx, my, b1, btn_y, btn_w, 32.0f), 0, ar, ag, ab, 12);
		fs_art_button(art, b2, btn_y, btn_w, 32.0f, "DOWNLOAD", pt_in(mx, my, b2, btn_y, btn_w, 32.0f), 0, 56, 189, 248, 12);
		fs_art_button(art, b3, btn_y, btn_w, 32.0f, "CHECK UPDATE", pt_in(mx, my, b3, btn_y, btn_w, 32.0f), 0, 245, 166, 35, 12);
		if (r->installed)
			fs_art_button(art, b4, btn_y, btn_w, 32.0f, "UNINSTALL", pt_in(mx, my, b4, btn_y, btn_w, 32.0f), 0, 239, 68, 68, 12);
	}

	/* Status banner */
	fs_art_draw_panel(art->renderer, left_x, y + h - 42.0f, inner_w, 28.0f, 12, 18, 28, 240,
		st->status_ok ? 52 : 245, st->status_ok ? 211 : 158, st->status_ok ? 153 : 11, 180, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		st->status_msg[0] ? st->status_msg : "Select an importer, visibility toggle, or External Client action above.",
		left_x + 12.0f, y + h - 35.0f, 13, 226, 234, 244, 255, inner_w - 24.0f);
}
