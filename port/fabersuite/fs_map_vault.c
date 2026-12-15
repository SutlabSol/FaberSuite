#include "fs_map_vault.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static int mv_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int mv_px(float pt, float s)
{
	int v = (int)floorf(pt * s + 0.5f);
	return v < 9 ? 9 : v;
}

static unsigned int mv_read_le32(const unsigned char *p)
{
	return ((unsigned int)p[0]) |
		((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) |
		((unsigned int)p[3] << 24);
}

static unsigned int mv_read_le16(const unsigned char *p)
{
	return ((unsigned int)p[0]) | ((unsigned int)p[1] << 8);
}

static void mv_copy_clean_ascii(const unsigned char *src, size_t max_in, char *dst, size_t dst_sz)
{
	size_t i = 0, o = 0;
	if (!dst || dst_sz == 0) return;
	for (i = 0; i < max_in && o + 1 < dst_sz; i++)
	{
		unsigned char c = src[i];
		if (c == 0) break;
		if (c >= 32 && c < 127)
			dst[o++] = (char)c;
	}
	dst[o] = '\0';
}

static void mv_stem_from_filename(const char *file_name, char *dst, size_t dst_sz)
{
	const char *dot;
	size_t len;
	if (!file_name || !dst || dst_sz == 0) return;
	dot = strrchr(file_name, '.');
	len = dot ? (size_t)(dot - file_name) : strlen(file_name);
	if (len + 1 > dst_sz) len = dst_sz - 1;
	memcpy(dst, file_name, len);
	dst[len] = '\0';
}

static int mv_is_resource_map(const char *file_name)
{
	if (!file_name || !file_name[0]) return 1;
	if (_stricmp(file_name, "ui.map") == 0) return 1;
	if (_stricmp(file_name, "bitmaps.map") == 0) return 1;
	if (_stricmp(file_name, "sounds.map") == 0) return 1;
	if (_stricmp(file_name, "loc.map") == 0) return 1;
	return 0;
}

static int mv_cmp_entries(const void *pa, const void *pb)
{
	const struct fs_map_entry *a = (const struct fs_map_entry *)pa;
	const struct fs_map_entry *b = (const struct fs_map_entry *)pb;
	if (a->favorite != b->favorite)
		return b->favorite - a->favorite;
	if (a->scenario_type != b->scenario_type)
		return b->scenario_type - a->scenario_type;
	return _stricmp(a->scenario_name, b->scenario_name);
}

static void mv_load_favorites_file(struct fs_map_vault_state *mv, char favs[][96], int *fav_cnt, int max_favs)
{
	char path[640], line[128];
	FILE *f;
	*fav_cnt = 0;
	if (!mv || !mv->suite_root[0]) return;
	snprintf(path, sizeof(path), "%s\\Suite\\map_favorites.txt", mv->suite_root);
	f = fopen(path, "r");
	if (!f) return;
	while (*fav_cnt < max_favs && fgets(line, sizeof(line), f))
	{
		size_t n = strlen(line);
		while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ' || line[n - 1] == '\t'))
			line[--n] = '\0';
		if (n > 0)
		{
			snprintf(favs[*fav_cnt], 96, "%s", line);
			(*fav_cnt)++;
		}
	}
	fclose(f);
}

void fs_map_vault_save_favorites(const struct fs_map_vault_state *mv)
{
	char dir[640], path[640];
	FILE *f;
	int i;
	if (!mv || !mv->suite_root[0]) return;
	snprintf(dir, sizeof(dir), "%s\\Suite", mv->suite_root);
#ifdef _WIN32
	CreateDirectoryA(dir, NULL);
#endif
	snprintf(path, sizeof(path), "%s\\Suite\\map_favorites.txt", mv->suite_root);
	f = fopen(path, "w");
	if (!f) return;
	for (i = 0; i < mv->count; i++)
	{
		if (mv->items[i].favorite && mv->items[i].file_name[0])
			fprintf(f, "%s\n", mv->items[i].file_name);
	}
	fclose(f);
}

int fs_map_vault_parse_header(const char *full_path, const char *file_name, const char *folder_tag, struct fs_map_entry *out)
{
	unsigned char hdr[2048];
	FILE *f;
	size_t nread;
	unsigned int sig, ver, scen_type;
	uint64_t fsize = 0ULL;

	if (!full_path || !file_name || !out) return 0;
	if (mv_is_resource_map(file_name)) return 0;

	f = fopen(full_path, "rb");
	if (!f) return 0;
	if (fseek(f, 0, SEEK_END) == 0)
	{
		long lsz = ftell(f);
		if (lsz > 0) fsize = (uint64_t)lsz;
		fseek(f, 0, SEEK_SET);
	}
	if (fsize < 2048ULL)
	{
		fclose(f);
		return 0;
	}
	nread = fread(hdr, 1, sizeof(hdr), f);
	fclose(f);
	if (nread < sizeof(hdr)) return 0;

	sig = mv_read_le32(hdr + 0x00);
	if (sig != 0x68656164u && sig != 0x64616568u)
		return 0;

	ver = mv_read_le32(hdr + 0x04);
	if (ver != 5u && ver != 6u && ver != 7u && ver != 13u && ver != 609u)
		return 0;

	scen_type = mv_read_le16(hdr + 0x60);
	if (scen_type == 2u) /* UI map */
		return 0;
	if (scen_type > 1u)
		scen_type = 1u;

	memset(out, 0, sizeof(*out));
	snprintf(out->file_name, sizeof(out->file_name), "%s", file_name);
	snprintf(out->folder_tag, sizeof(out->folder_tag), "%s", (folder_tag && folder_tag[0]) ? folder_tag : "maps");
	snprintf(out->full_path, sizeof(out->full_path), "%s", full_path);
	mv_copy_clean_ascii(hdr + 0x20, 32, out->scenario_name, sizeof(out->scenario_name));
	if (!out->scenario_name[0])
		mv_stem_from_filename(file_name, out->scenario_name, sizeof(out->scenario_name));
	mv_copy_clean_ascii(hdr + 0x40, 32, out->build_str, sizeof(out->build_str));
	out->version = ver;
	out->scenario_type = (int)scen_type;
	out->is_custom_edition = (ver == 609u) ? 1 : 0;
	out->file_size_bytes = fsize;
	return 1;
}

int fs_map_vault_scan_dir(struct fs_map_vault_state *mv, const char *dir_path, const char *folder_tag)
{
	int added = 0;
#ifdef _WIN32
	static const char *const k_exts[2] = { "*.map", "*.yelo" };
	int ei;
	if (!mv || !dir_path || !dir_path[0]) return 0;
	for (ei = 0; ei < 2; ei++)
	{
		char pattern[680];
		WIN32_FIND_DATAA fd;
		HANDLE hFind;
		snprintf(pattern, sizeof(pattern), "%s\\%s", dir_path, k_exts[ei]);
		hFind = FindFirstFileA(pattern, &fd);
		if (hFind == INVALID_HANDLE_VALUE) continue;
		do
		{
			char full[700];
			struct fs_map_entry ent;
			int k, dup = 0;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
			if (mv->count >= FS_MAP_VAULT_MAX) break;
			snprintf(full, sizeof(full), "%s\\%s", dir_path, fd.cFileName);
			if (fs_map_vault_parse_header(full, fd.cFileName, folder_tag, &ent))
			{
				for (k = 0; k < mv->count; k++)
				{
					if (_stricmp(mv->items[k].file_name, ent.file_name) == 0 &&
						_stricmp(mv->items[k].folder_tag, ent.folder_tag) == 0)
					{
						dup = 1;
						break;
					}
				}
				if (!dup)
				{
					mv->items[mv->count++] = ent;
					added++;
				}
			}
		}
		while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}
#else
	(void)mv; (void)dir_path; (void)folder_tag;
#endif
	return added;
}

static void mv_resolve_maps_root(const char *suite_root, const struct fs_config *cfg, char *out, size_t out_sz)
{
	const char *raw = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS";
	const char *base = (suite_root && suite_root[0]) ? suite_root : ".";
	if ((raw[0] && raw[1] == ':') || raw[0] == '\\' || raw[0] == '/')
		snprintf(out, out_sz, "%s", raw);
	else
		snprintf(out, out_sz, "%s\\%s", base, raw);
}

void fs_map_vault_init(struct fs_map_vault_state *mv, const char *suite_root)
{
	if (!mv) return;
	memset(mv, 0, sizeof(*mv));
	if (suite_root && suite_root[0])
		snprintf(mv->suite_root, sizeof(mv->suite_root), "%s", suite_root);
}

void fs_map_vault_scan(struct fs_map_vault_state *mv, const char *suite_root, const struct fs_config *cfg)
{
	static const char *const k_dirs[6] = { "maps", "custom_maps", "mcc_maps", "yelo_maps", "spv34_maps", "spv3_maps" };
	char favs[64][96];
	int fav_cnt = 0;
	int i, j;

	if (!mv) return;
	if (suite_root && suite_root[0])
		snprintf(mv->suite_root, sizeof(mv->suite_root), "%s", suite_root);
	if (cfg || !mv->maps_root[0])
		mv_resolve_maps_root(mv->suite_root, cfg, mv->maps_root, sizeof(mv->maps_root));
	mv->count = 0;
	mv->page = 0;
	mv->scanned = 1;

	mv_load_favorites_file(mv, favs, &fav_cnt, 64);

	for (i = 0; i < 6; i++)
	{
		char sub[680];
		snprintf(sub, sizeof(sub), "%s\\%s", mv->maps_root, k_dirs[i]);
		fs_map_vault_scan_dir(mv, sub, k_dirs[i]);
	}

	for (i = 0; i < mv->count; i++)
	{
		for (j = 0; j < fav_cnt; j++)
		{
			if (_stricmp(mv->items[i].file_name, favs[j]) == 0)
			{
				mv->items[i].favorite = 1;
				break;
			}
		}
	}

	if (mv->count > 1)
		qsort(mv->items, (size_t)mv->count, sizeof(mv->items[0]), mv_cmp_entries);
}

void fs_map_vault_seed_preview(struct fs_map_vault_state *mv)
{
	static const struct {
		const char *file;
		const char *scen;
		const char *folder;
		unsigned int ver;
		int type;
		int fav;
		uint64_t sz;
	} k_seed[6] = {
		{ "bloodgulch.map",  "bloodgulch",  "maps",        7u,   1, 1, 15204352ULL },
		{ "sidewinder.map",  "sidewinder",  "maps",        7u,   1, 1, 16842752ULL },
		{ "hangemhigh.map",  "hangemhigh",  "maps",        609u, 1, 0, 12124160ULL },
		{ "timberland.map",  "timberland",  "custom_maps", 609u, 1, 0, 21495808ULL },
		{ "deathisland.map", "deathisland", "custom_maps", 609u, 1, 0, 34209792ULL },
		{ "b30.map",         "b30",         "maps",        7u,   0, 0, 28835840ULL }
	};
	int i;
	if (!mv || mv->count > 0) return;
	for (i = 0; i < 6; i++)
	{
		struct fs_map_entry *e = &mv->items[mv->count++];
		memset(e, 0, sizeof(*e));
		snprintf(e->file_name, sizeof(e->file_name), "%s", k_seed[i].file);
		snprintf(e->scenario_name, sizeof(e->scenario_name), "%s", k_seed[i].scen);
		snprintf(e->folder_tag, sizeof(e->folder_tag), "%s", k_seed[i].folder);
		snprintf(e->build_str, sizeof(e->build_str), "01.00.10.0621");
		e->version = k_seed[i].ver;
		e->scenario_type = k_seed[i].type;
		e->is_custom_edition = (k_seed[i].ver == 609u) ? 1 : 0;
		e->favorite = k_seed[i].fav;
		e->file_size_bytes = k_seed[i].sz;
	}
	mv->scanned = 1;
}

static int mv_matches_filter(const struct fs_map_entry *e, int mode)
{
	if (!e) return 0;
	if (mode == 1) return e->scenario_type == 1;
	if (mode == 2) return e->scenario_type == 0;
	if (mode == 3) return e->is_custom_edition != 0;
	if (mode == 4) return e->favorite != 0;
	return 1;
}

static int mv_collect_filtered(const struct fs_map_vault_state *mv, int *out_idx, int max_out)
{
	int i, n = 0;
	for (i = 0; i < mv->count && n < max_out; i++)
	{
		if (mv_matches_filter(&mv->items[i], mv->filter_mode))
			out_idx[n++] = i;
	}
	return n;
}

void fs_map_vault_render(
	struct fs_art_ctx *art,
	const struct fs_map_vault_state *mv,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 720.0f;
	static const char *const k_filters[5] = { "ALL", "MULTIPLAYER", "CAMPAIGN", "CUSTOM ED", "FAVORITES" };
	static const float k_fw[5] = { 62.0f, 108.0f, 94.0f, 96.0f, 92.0f };
	float fx, fh = floorf(26.0f * (s < 0.8f ? 0.8f : s));
	float grid_y, grid_h, gap, cw, ch;
	int f_idx[FS_MAP_VAULT_MAX], f_cnt, total_pages, cur_page, start, i;
	char pbuf[40];

	if (s < 0.78f) s = 0.78f;
	if (s > 1.15f) s = 1.15f;
	if (!mv) return;

	fs_art_draw_ce_panel(art, x, y, w, h, 12.0f * s, 238, 1, 1);

	fx = x + 12.0f * s;
	for (i = 0; i < 5; i++)
	{
		float fw = floorf(k_fw[i] * s);
		fs_art_pill_button(art, fx, y + 10.0f * s, fw, fh, k_filters[i],
			mv_pt_in(mx, my, fx, y + 10.0f * s, fw, fh), mv->filter_mode == i,
			i == 4 ? 245 : T->pri_r, i == 4 ? 184 : T->pri_g, i == 4 ? 61 : T->pri_b, mv_px(9.2f, s));
		fx += fw + 5.0f * s;
	}

	f_cnt = mv_collect_filtered(mv, f_idx, FS_MAP_VAULT_MAX);
	total_pages = (f_cnt + 5) / 6;
	if (total_pages < 1) total_pages = 1;
	cur_page = mv->page;
	if (cur_page < 0) cur_page = 0;
	if (cur_page >= total_pages) cur_page = total_pages - 1;

	fs_art_pill_button(art, x + w - 230.0f * s, y + 10.0f * s, 72.0f * s, fh, "RESCAN",
		mv_pt_in(mx, my, x + w - 230.0f * s, y + 10.0f * s, 72.0f * s, fh), 0, 52, 211, 153, mv_px(9.0f, s));
	fs_art_pill_button(art, x + w - 152.0f * s, y + 10.0f * s, 40.0f * s, fh, "<",
		mv_pt_in(mx, my, x + w - 152.0f * s, y + 10.0f * s, 40.0f * s, fh), 0, T->sec_r, T->sec_g, T->sec_b, mv_px(10.0f, s));
	snprintf(pbuf, sizeof(pbuf), "%d/%d", cur_page + 1, total_pages);
	fs_art_draw_pill(art, x + w - 108.0f * s, y + 10.0f * s, 50.0f * s, fh, pbuf,
		T->chrome_r, T->chrome_g, T->chrome_b, 220, T->border_r, T->border_g, T->border_b, 175, T->txt_r, T->txt_g, T->txt_b, 1, mv_px(9.5f, s));
	fs_art_pill_button(art, x + w - 54.0f * s, y + 10.0f * s, 40.0f * s, fh, ">",
		mv_pt_in(mx, my, x + w - 54.0f * s, y + 10.0f * s, 40.0f * s, fh), 0, T->sec_r, T->sec_g, T->sec_b, mv_px(10.0f, s));

	grid_y = y + 44.0f * s;
	grid_h = h - 56.0f * s;
	gap = floorf(10.0f * s);
	cw = floorf((w - 24.0f * s - gap * 2.0f) / 3.0f);
	ch = floorf((grid_h - gap) * 0.5f);

	if (f_cnt == 0)
	{
		fs_art_draw_text(art, FS_FONT_HALO, "NO .MAP FILES FOUND IN THIS FILTER",
			x + 22.0f * s, grid_y + 24.0f * s, mv_px(15.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, w - 44.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, "Import Halo maps via [SETTINGS] -> Shared GAME MAPS\\ Importers, or click RESCAN.",
			x + 22.0f * s, grid_y + 52.0f * s, mv_px(11.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, w - 44.0f * s);
		return;
	}

	start = cur_page * 6;
	for (i = 0; i < 6 && (start + i) < f_cnt; i++)
	{
		const struct fs_map_entry *e = &mv->items[f_idx[start + i]];
		int col = i % 3;
		int row = i / 3;
		float cx = x + 12.0f * s + (float)col * (cw + gap);
		float cy = grid_y + (float)row * (ch + gap);
		int hov = mv_pt_in(mx, my, cx, cy, cw, ch);
		unsigned char ar = e->is_custom_edition ? 79 : (e->scenario_type == 1 ? 56 : 245);
		unsigned char ag = e->is_custom_edition ? 209 : (e->scenario_type == 1 ? 189 : 166);
		unsigned char ab = e->is_custom_edition ? 197 : (e->scenario_type == 1 ? 248 : 35);
		float mb = (float)e->file_size_bytes / (1024.0f * 1024.0f);
		char meta[80];
		float bw = floorf((cw - 28.0f * s) * 0.5f);

		fs_art_draw_glass_panel(art, cx, cy, cw, ch, 10.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236,
			hov ? ar : T->border_r, hov ? ag : T->border_g, hov ? ab : T->border_b,
			hov ? 245 : 180, hov);
		fs_art_draw_rounded_box(art, cx + 2.0f, cy + 2.0f, cw - 4.0f, floorf(32.0f * s), 8.0f * s,
			ar, ag, ab, 40);
		fs_art_draw_visor_bar(art, cx + 10.0f * s, cy + 4.0f * s, cw - 20.0f * s, 2.0f * s, ar, ag, ab, 210);

		fs_art_draw_pill(art, cx + 10.0f * s, cy + 9.0f * s, 54.0f * s, 19.0f * s,
			e->scenario_type == 0 ? "CO-OP" : "MP", T->chrome_r, T->chrome_g, T->chrome_b, 230, ar, ag, ab, 200, ar, ag, ab, 1, mv_px(8.5f, s));
		fs_art_draw_pill(art, cx + 68.0f * s, cy + 9.0f * s, 46.0f * s, 19.0f * s,
			e->is_custom_edition ? "CE" : (e->version == 5u ? "XBOX" : "PC"),
			T->chrome_r, T->chrome_g, T->chrome_b, 230, T->border_r, T->border_g, T->border_b, 180, T->sec_r, T->sec_g, T->sec_b, 1, mv_px(8.5f, s));

		fs_art_pill_button(art, cx + cw - 42.0f * s, cy + 8.0f * s, 32.0f * s, 20.0f * s, e->favorite ? "*" : "+",
			mv_pt_in(mx, my, cx + cw - 42.0f * s, cy + 8.0f * s, 32.0f * s, 20.0f * s),
			e->favorite, 245, 184, 61, mv_px(10.5f, s));

		fs_art_draw_text(art, FS_FONT_HALO, e->scenario_name,
			cx + 12.0f * s, cy + 40.0f * s, mv_px(15.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 24.0f * s);
		snprintf(meta, sizeof(meta), "%s  |  v%u  |  %.1f MB", e->folder_tag, e->version, mb);
		fs_art_draw_text(art, FS_FONT_REGULAR, meta,
			cx + 12.0f * s, cy + 64.0f * s, mv_px(10.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, cw - 24.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, e->file_name,
			cx + 12.0f * s, cy + 82.0f * s, mv_px(9.5f, s), T->sec_r, T->sec_g, T->sec_b, 225, cw - 24.0f * s);

		fs_art_button(art, cx + 10.0f * s, cy + ch - 36.0f * s, bw, 27.0f * s, "LAUNCH",
			mv_pt_in(mx, my, cx + 10.0f * s, cy + ch - 36.0f * s, bw, 27.0f * s), 1, 34, 197, 94, mv_px(9.8f, s));
		fs_art_pill_button(art, cx + 18.0f * s + bw, cy + ch - 36.0f * s, bw, 27.0f * s, "FORGE",
			mv_pt_in(mx, my, cx + 18.0f * s + bw, cy + ch - 36.0f * s, bw, 27.0f * s), 0, 79, 209, 197, mv_px(9.8f, s));
	}
}

int fs_map_vault_handle_click(
	struct fs_map_vault_state *mv,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_map_name,
	size_t map_name_sz,
	char *out_toast,
	size_t toast_sz)
{
	float s = w / 720.0f;
	static const float k_fw[5] = { 62.0f, 108.0f, 94.0f, 96.0f, 92.0f };
	float fx, fh;
	float grid_y, grid_h, gap, cw, ch;
	int f_idx[FS_MAP_VAULT_MAX], f_cnt, total_pages, cur_page, start, i;

	if (s < 0.78f) s = 0.78f;
	if (s > 1.15f) s = 1.15f;
	if (!mv) return FS_MV_ACT_NONE;
	fh = floorf(26.0f * (s < 0.8f ? 0.8f : s));
	if (out_map_name && map_name_sz) out_map_name[0] = '\0';
	if (out_toast && toast_sz) out_toast[0] = '\0';

	fx = x + 12.0f * s;
	for (i = 0; i < 5; i++)
	{
		float fw = floorf(k_fw[i] * s);
		if (mv_pt_in(mx, my, fx, y + 10.0f * s, fw, fh))
		{
			mv->filter_mode = i;
			mv->page = 0;
			return FS_MV_ACT_NONE;
		}
		fx += fw + 5.0f * s;
	}

	f_cnt = mv_collect_filtered(mv, f_idx, FS_MAP_VAULT_MAX);
	total_pages = (f_cnt + 5) / 6;
	if (total_pages < 1) total_pages = 1;
	cur_page = mv->page;
	if (cur_page < 0) cur_page = 0;
	if (cur_page >= total_pages) cur_page = total_pages - 1;

	if (mv_pt_in(mx, my, x + w - 230.0f * s, y + 10.0f * s, 72.0f * s, fh))
	{
		fs_map_vault_scan(mv, mv->suite_root, NULL);
		if (out_toast && toast_sz)
			snprintf(out_toast, toast_sz, "Scanned GAME MAPS\\: found %d playable maps.", mv->count);
		return FS_MV_ACT_TOAST;
	}
	if (mv_pt_in(mx, my, x + w - 152.0f * s, y + 10.0f * s, 40.0f * s, fh))
	{
		if (mv->page > 0) mv->page--;
		return FS_MV_ACT_NONE;
	}
	if (mv_pt_in(mx, my, x + w - 54.0f * s, y + 10.0f * s, 40.0f * s, fh))
	{
		if (mv->page + 1 < total_pages) mv->page++;
		return FS_MV_ACT_NONE;
	}

	grid_y = y + 44.0f * s;
	grid_h = h - 56.0f * s;
	gap = floorf(10.0f * s);
	cw = floorf((w - 24.0f * s - gap * 2.0f) / 3.0f);
	ch = floorf((grid_h - gap) * 0.5f);
	start = cur_page * 6;

	for (i = 0; i < 6 && (start + i) < f_cnt; i++)
	{
		int real_idx = f_idx[start + i];
		struct fs_map_entry *e = &mv->items[real_idx];
		int col = i % 3;
		int row = i / 3;
		float cx = x + 12.0f * s + (float)col * (cw + gap);
		float cy = grid_y + (float)row * (ch + gap);
		float bw = floorf((cw - 28.0f * s) * 0.5f);

		if (mv_pt_in(mx, my, cx + cw - 42.0f * s, cy + 8.0f * s, 32.0f * s, 20.0f * s))
		{
			e->favorite ^= 1;
			fs_map_vault_save_favorites(mv);
			if (out_toast && toast_sz)
				snprintf(out_toast, toast_sz, "%s %s favorite.", e->favorite ? "Pinned" : "Unpinned", e->scenario_name);
			return FS_MV_ACT_TOAST;
		}
		if (mv_pt_in(mx, my, cx + 10.0f * s, cy + ch - 36.0f * s, bw, 27.0f * s))
		{
			mv->selected_idx = real_idx;
			if (out_map_name && map_name_sz)
				snprintf(out_map_name, map_name_sz, "%s", e->scenario_name);
			return FS_MV_ACT_LAUNCH_MAP;
		}
		if (mv_pt_in(mx, my, cx + 18.0f * s + bw, cy + ch - 36.0f * s, bw, 27.0f * s))
		{
			mv->selected_idx = real_idx;
			if (out_map_name && map_name_sz)
				snprintf(out_map_name, map_name_sz, "%s", e->scenario_name);
			return FS_MV_ACT_OPEN_FORGE;
		}
	}

	return FS_MV_ACT_NONE;
}
