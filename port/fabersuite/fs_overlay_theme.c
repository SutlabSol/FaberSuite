#include "fs_overlay_theme.h"
#include "stb_truetype.h"
#include "tomlc17.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

static const char *const k_bmp_keys[FS_OV_BMP_COUNT] = {
	"bitmaps.panel_bg",
	"bitmaps.panel_header",
	"bitmaps.tab_idle",
	"bitmaps.tab_active",
	"bitmaps.button_idle",
	"bitmaps.button_hover",
	"bitmaps.button_active",
	"bitmaps.card_bg",
	"bitmaps.input_bg",
	"bitmaps.divider"
};

static const char *const k_block_keys[FS_OV_BLK_COUNT] = {
	"blocks.header_title",
	"blocks.header_status",
	"blocks.tab_bar",
	"blocks.profile_card",
	"blocks.friends_list",
	"blocks.chat_log",
	"blocks.packs_list",
	"blocks.customize_panel",
	"blocks.theme_picker",
	"blocks.footer_bar"
};

static int hex_val(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
	if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
	return -1;
}

static int parse_hex_color(const char *s, unsigned char *r, unsigned char *g, unsigned char *b, unsigned char *a)
{
	size_t n;
	int v[8], i;
	if (!s || !s[0]) return 0;
	if (s[0] == '#') s++;
	n = strlen(s);
	if (n != 6 && n != 8) return 0;
	for (i = 0; i < (int)n; i++)
	{
		v[i] = hex_val(s[i]);
		if (v[i] < 0) return 0;
	}
	*r = (unsigned char)((v[0] << 4) | v[1]);
	*g = (unsigned char)((v[2] << 4) | v[3]);
	*b = (unsigned char)((v[4] << 4) | v[5]);
	if (a) *a = (n == 8) ? (unsigned char)((v[6] << 4) | v[7]) : 255;
	return 1;
}

static void init_entry_defaults(struct fs_overlay_theme_entry *e, const char *folder, const char *dir_path)
{
	memset(e, 0, sizeof(*e));
	snprintf(e->folder, sizeof(e->folder), "%s", folder ? folder : "Halo_CE_Classic");
	snprintf(e->dir_path, sizeof(e->dir_path), "%s", dir_path ? dir_path : ".");
	snprintf(e->name, sizeof(e->name), "%s", e->folder);
	snprintf(e->short_name, sizeof(e->short_name), "%s", e->folder);
	snprintf(e->author, sizeof(e->author), "Custom");
	snprintf(e->version, sizeof(e->version), "1.0.0");
	snprintf(e->description, sizeof(e->description), "Custom overlay theme");
	e->schema_version = 1;
	e->corner_radius = 12.0f;
	e->panel_padding = 16.0f;
	e->tab_height = 30.0f;
	e->overlay_alpha = 238;
	e->scanline_alpha = 18;
	e->use_9slice_bitmaps = 1;

	e->palette = *fs_art_theme_palette_by_id(FS_THEME_HALO_CE);
	e->palette.name = e->name;
	e->palette.short_name = e->short_name;
	e->accent_ok = (struct fs_ov_rgba){ 34, 197, 94, 255 };
	e->accent_warn = (struct fs_ov_rgba){ 245, 166, 35, 255 };
	e->accent_err = (struct fs_ov_rgba){ 239, 68, 68, 255 };

	snprintf(e->strings.title, sizeof(e->strings.title), "FABERLIVE OVERLAY");
	snprintf(e->strings.tab_profile, sizeof(e->strings.tab_profile), "PROFILE");
	snprintf(e->strings.tab_customize, sizeof(e->strings.tab_customize), "CUSTOMIZE");
	snprintf(e->strings.tab_friends, sizeof(e->strings.tab_friends), "FRIENDS");
	snprintf(e->strings.tab_packs, sizeof(e->strings.tab_packs), "ASSET PACKS");
	snprintf(e->strings.tab_stats, sizeof(e->strings.tab_stats), "STATS");
	snprintf(e->strings.tab_chat, sizeof(e->strings.tab_chat), "CHAT");
	snprintf(e->strings.tab_themes, sizeof(e->strings.tab_themes), "THEMES");
	snprintf(e->strings.close_btn, sizeof(e->strings.close_btn), "CLOSE");
	snprintf(e->strings.guide_btn, sizeof(e->strings.guide_btn), "WEB GUIDE [F1]");
}

static void toml_read_str(toml_datum_t top, const char *key, char *out, size_t cap)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_STRING && d.u.s)
		snprintf(out, cap, "%s", d.u.s);
}

static void toml_read_num(toml_datum_t top, const char *key, float *out)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_FP64) *out = (float)d.u.fp64;
	else if (d.type == TOML_INT64) *out = (float)d.u.int64;
}

static void toml_read_int(toml_datum_t top, const char *key, int *out)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_INT64) *out = (int)d.u.int64;
	else if (d.type == TOML_BOOLEAN) *out = d.u.boolean ? 1 : 0;
}

static void toml_read_rgb(toml_datum_t top, const char *key, unsigned char *r, unsigned char *g, unsigned char *b, unsigned char *a_opt)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_STRING && d.u.s)
		parse_hex_color(d.u.s, r, g, b, a_opt);
}

static int sanitize_rel_path(const char *rel)
{
	if (!rel || !rel[0]) return 0;
	if (strstr(rel, "..") != NULL) return 0;
	if (rel[0] == '/' || rel[0] == '\\' || (rel[1] == ':')) return 0;
	return 1;
}

static int parse_theme_toml(struct fs_overlay_theme_entry *e, struct fs_ov_bitmap_asset *bmp_out_opt)
{
	char toml_path[640];
	FILE *f;
	long sz;
	char *buf;
	toml_result_t res;
	int i;

	snprintf(toml_path, sizeof(toml_path), "%s\\theme.toml", e->dir_path);
	f = fopen(toml_path, "rb");
	if (!f) return 0;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (sz <= 0 || sz > 512 * 1024L) { fclose(f); return 0; }
	buf = (char *)malloc((size_t)sz + 1u);
	if (!buf) { fclose(f); return 0; }
	if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return 0; }
	fclose(f);
	buf[sz] = '\0';

	res = toml_parse(buf, (int)sz);
	free(buf);
	if (!res.ok) { toml_free(res); return 0; }

	toml_read_int(res.toptab, "schema_version", &e->schema_version);
	toml_read_str(res.toptab, "meta.name", e->name, sizeof(e->name));
	toml_read_str(res.toptab, "meta.short_name", e->short_name, sizeof(e->short_name));
	toml_read_str(res.toptab, "meta.author", e->author, sizeof(e->author));
	toml_read_str(res.toptab, "meta.version", e->version, sizeof(e->version));
	toml_read_str(res.toptab, "meta.description", e->description, sizeof(e->description));

	toml_read_num(res.toptab, "layout.corner_radius", &e->corner_radius);
	toml_read_num(res.toptab, "layout.panel_padding", &e->panel_padding);
	toml_read_num(res.toptab, "layout.tab_height", &e->tab_height);
	{
		int oa = (int)e->overlay_alpha, sa = (int)e->scanline_alpha;
		toml_read_int(res.toptab, "layout.overlay_alpha", &oa);
		toml_read_int(res.toptab, "layout.scanline_alpha", &sa);
		if (oa < 120) oa = 120; if (oa > 255) oa = 255;
		if (sa < 0) sa = 0; if (sa > 48) sa = 48;
		e->overlay_alpha = (unsigned char)oa;
		e->scanline_alpha = (unsigned char)sa;
		e->palette.scan_alpha = e->scanline_alpha;
	}
	toml_read_int(res.toptab, "layout.use_9slice_bitmaps", &e->use_9slice_bitmaps);

	toml_read_str(res.toptab, "fonts.regular", e->font_rel[FS_FONT_REGULAR], sizeof(e->font_rel[0]));
	toml_read_str(res.toptab, "fonts.bold", e->font_rel[FS_FONT_BOLD], sizeof(e->font_rel[1]));
	toml_read_str(res.toptab, "fonts.title", e->font_rel[FS_FONT_HALO], sizeof(e->font_rel[2]));

	toml_read_rgb(res.toptab, "palette.bg", &e->palette.bg_r, &e->palette.bg_g, &e->palette.bg_b, NULL);
	toml_read_rgb(res.toptab, "palette.chrome", &e->palette.chrome_r, &e->palette.chrome_g, &e->palette.chrome_b, NULL);
	toml_read_rgb(res.toptab, "palette.panel", &e->palette.panel_r, &e->palette.panel_g, &e->palette.panel_b, NULL);
	toml_read_rgb(res.toptab, "palette.surface", &e->palette.surf_r, &e->palette.surf_g, &e->palette.surf_b, NULL);
	toml_read_rgb(res.toptab, "palette.border", &e->palette.border_r, &e->palette.border_g, &e->palette.border_b, NULL);
	toml_read_rgb(res.toptab, "palette.primary", &e->palette.pri_r, &e->palette.pri_g, &e->palette.pri_b, NULL);
	toml_read_rgb(res.toptab, "palette.secondary", &e->palette.sec_r, &e->palette.sec_g, &e->palette.sec_b, NULL);
	toml_read_rgb(res.toptab, "palette.text", &e->palette.txt_r, &e->palette.txt_g, &e->palette.txt_b, NULL);
	toml_read_rgb(res.toptab, "palette.muted", &e->palette.mut_r, &e->palette.mut_g, &e->palette.mut_b, NULL);
	toml_read_rgb(res.toptab, "palette.accent_ok", &e->accent_ok.r, &e->accent_ok.g, &e->accent_ok.b, &e->accent_ok.a);
	toml_read_rgb(res.toptab, "palette.accent_warn", &e->accent_warn.r, &e->accent_warn.g, &e->accent_warn.b, &e->accent_warn.a);
	toml_read_rgb(res.toptab, "palette.accent_err", &e->accent_err.r, &e->accent_err.g, &e->accent_err.b, &e->accent_err.a);

	if (bmp_out_opt)
	{
		for (i = 0; i < FS_OV_BMP_COUNT; i++)
		{
			char kbuf[96];
			snprintf(kbuf, sizeof(kbuf), "%s.file", k_bmp_keys[i]);
			toml_read_str(res.toptab, kbuf, bmp_out_opt[i].rel_path, sizeof(bmp_out_opt[i].rel_path));
			bmp_out_opt[i].left = 18.0f;
			bmp_out_opt[i].right = 18.0f;
			bmp_out_opt[i].top = 18.0f;
			bmp_out_opt[i].bottom = 18.0f;
			snprintf(kbuf, sizeof(kbuf), "%s.left", k_bmp_keys[i]);
			toml_read_num(res.toptab, kbuf, &bmp_out_opt[i].left);
			snprintf(kbuf, sizeof(kbuf), "%s.right", k_bmp_keys[i]);
			toml_read_num(res.toptab, kbuf, &bmp_out_opt[i].right);
			snprintf(kbuf, sizeof(kbuf), "%s.top", k_bmp_keys[i]);
			toml_read_num(res.toptab, kbuf, &bmp_out_opt[i].top);
			snprintf(kbuf, sizeof(kbuf), "%s.bottom", k_bmp_keys[i]);
			toml_read_num(res.toptab, kbuf, &bmp_out_opt[i].bottom);
		}
	}

	for (i = 0; i < FS_OV_BLK_COUNT; i++)
	{
		char kbuf[96], fstr[32] = "";
		struct fs_ov_block_style *blk = &e->blocks[i];
		snprintf(kbuf, sizeof(kbuf), "%s.font", k_block_keys[i]);
		toml_read_str(res.toptab, kbuf, fstr, sizeof(fstr));
		if (fstr[0])
		{
			blk->has_font = 1;
			if (_stricmp(fstr, "title") == 0 || _stricmp(fstr, "halo") == 0) blk->font_id = FS_FONT_HALO;
			else if (_stricmp(fstr, "bold") == 0) blk->font_id = FS_FONT_BOLD;
			else blk->font_id = FS_FONT_REGULAR;
		}
		snprintf(kbuf, sizeof(kbuf), "%s.font_size", k_block_keys[i]);
		{
			int fsz = 0;
			toml_read_int(res.toptab, kbuf, &fsz);
			if (fsz >= 8 && fsz <= 48) { blk->has_font_size = 1; blk->font_size = fsz; }
		}
		snprintf(kbuf, sizeof(kbuf), "%s.color", k_block_keys[i]);
		{
			toml_datum_t dc = toml_seek(res.toptab, kbuf);
			if (dc.type == TOML_STRING && parse_hex_color(dc.u.s, &blk->color.r, &blk->color.g, &blk->color.b, &blk->color.a))
				blk->has_color = 1;
		}
		snprintf(kbuf, sizeof(kbuf), "%s.bg_color", k_block_keys[i]);
		{
			toml_datum_t dc = toml_seek(res.toptab, kbuf);
			if (dc.type == TOML_STRING && parse_hex_color(dc.u.s, &blk->bg_color.r, &blk->bg_color.g, &blk->bg_color.b, &blk->bg_color.a))
				blk->has_bg = 1;
		}
		snprintf(kbuf, sizeof(kbuf), "%s.border_color", k_block_keys[i]);
		{
			toml_datum_t dc = toml_seek(res.toptab, kbuf);
			if (dc.type == TOML_STRING && parse_hex_color(dc.u.s, &blk->border_color.r, &blk->border_color.g, &blk->border_color.b, &blk->border_color.a))
				blk->has_border = 1;
		}
		snprintf(kbuf, sizeof(kbuf), "%s.radius", k_block_keys[i]);
		{
			float r = -1.0f;
			toml_read_num(res.toptab, kbuf, &r);
			if (r >= 0.0f && r <= 32.0f) { blk->has_radius = 1; blk->radius = r; }
		}
	}

	toml_read_str(res.toptab, "strings.title", e->strings.title, sizeof(e->strings.title));
	toml_read_str(res.toptab, "strings.tab_profile", e->strings.tab_profile, sizeof(e->strings.tab_profile));
	toml_read_str(res.toptab, "strings.tab_customize", e->strings.tab_customize, sizeof(e->strings.tab_customize));
	toml_read_str(res.toptab, "strings.tab_friends", e->strings.tab_friends, sizeof(e->strings.tab_friends));
	toml_read_str(res.toptab, "strings.tab_packs", e->strings.tab_packs, sizeof(e->strings.tab_packs));
	toml_read_str(res.toptab, "strings.tab_stats", e->strings.tab_stats, sizeof(e->strings.tab_stats));
	toml_read_str(res.toptab, "strings.tab_chat", e->strings.tab_chat, sizeof(e->strings.tab_chat));
	toml_read_str(res.toptab, "strings.tab_themes", e->strings.tab_themes, sizeof(e->strings.tab_themes));
	toml_read_str(res.toptab, "strings.close_btn", e->strings.close_btn, sizeof(e->strings.close_btn));
	toml_read_str(res.toptab, "strings.guide_btn", e->strings.guide_btn, sizeof(e->strings.guide_btn));

	toml_free(res);
	return 1;
}

static void free_active_resources(struct fs_overlay_theme_mgr *mgr)
{
	int i;
	for (i = 0; i < FS_OV_BMP_COUNT; i++)
	{
		if (mgr->active_bmps[i].tex)
			SDL_DestroyTexture(mgr->active_bmps[i].tex);
		memset(&mgr->active_bmps[i], 0, sizeof(mgr->active_bmps[i]));
	}
	for (i = 0; i < 3; i++)
	{
		if (mgr->active_font_info[i]) free(mgr->active_font_info[i]);
		if (mgr->active_font_buf[i]) free(mgr->active_font_buf[i]);
		mgr->active_font_info[i] = NULL;
		mgr->active_font_buf[i] = NULL;
		mgr->active_font_sz[i] = 0;
		mgr->active_font_ready[i] = 0;
	}
}

static void load_active_resources(struct fs_overlay_theme_mgr *mgr)
{
	struct fs_overlay_theme_entry parsed;
	struct fs_ov_bitmap_asset specs[FS_OV_BMP_COUNT];
	const struct fs_overlay_theme_entry *cur;
	int i;

	free_active_resources(mgr);
	cur = fs_overlay_theme_active(mgr);
	if (!cur || !mgr->renderer) return;

	memset(specs, 0, sizeof(specs));
	init_entry_defaults(&parsed, cur->folder, cur->dir_path);
	parse_theme_toml(&parsed, specs);

	for (i = 0; i < FS_OV_BMP_COUNT; i++)
	{
		char full[720];
		unsigned char *rgba;
		int w = 0, h = 0;
		SDL_Texture *tex;
		if (!specs[i].rel_path[0] || !sanitize_rel_path(specs[i].rel_path))
			continue;
		snprintf(full, sizeof(full), "%s\\%s", cur->dir_path, specs[i].rel_path);
		rgba = fs_art_load_image_rgba(full, &w, &h);
		if (!rgba || w <= 0 || h <= 0)
		{
			free(rgba);
			continue;
		}
		tex = SDL_CreateTexture(mgr->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
		if (tex)
		{
			SDL_UpdateTexture(tex, NULL, rgba, w * 4);
			SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
			SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
			mgr->active_bmps[i] = specs[i];
			mgr->active_bmps[i].loaded = 1;
			mgr->active_bmps[i].tex = tex;
			mgr->active_bmps[i].w = w;
			mgr->active_bmps[i].h = h;
		}
		free(rgba);
	}

	for (i = 0; i < 3; i++)
	{
		char full[720];
		FILE *f;
		long sz;
		unsigned char *buf;
		stbtt_fontinfo *fi;
		if (!cur->font_rel[i][0] || !sanitize_rel_path(cur->font_rel[i]))
			continue;
		snprintf(full, sizeof(full), "%s\\%s", cur->dir_path, cur->font_rel[i]);
		f = fopen(full, "rb");
		if (!f) continue;
		fseek(f, 0, SEEK_END);
		sz = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (sz <= 0 || sz > 16 * 1024 * 1024L) { fclose(f); continue; }
		buf = (unsigned char *)malloc((size_t)sz);
		if (!buf) { fclose(f); continue; }
		if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); continue; }
		fclose(f);
		fi = (stbtt_fontinfo *)calloc(1, sizeof(stbtt_fontinfo));
		if (fi && stbtt_InitFont(fi, buf, stbtt_GetFontOffsetForIndex(buf, 0)))
		{
			mgr->active_font_buf[i] = buf;
			mgr->active_font_sz[i] = (size_t)sz;
			mgr->active_font_info[i] = fi;
			mgr->active_font_ready[i] = 1;
		}
		else
		{
			free(fi);
			free(buf);
		}
	}
}

static void add_builtin_fallback_if_empty(struct fs_overlay_theme_mgr *mgr)
{
	if (mgr->count > 0) return;
	init_entry_defaults(&mgr->items[0], "Halo_CE_Classic", mgr->themes_dir);
	snprintf(mgr->items[0].name, sizeof(mgr->items[0].name), "HALO CE CLASSIC");
	snprintf(mgr->items[0].short_name, sizeof(mgr->items[0].short_name), "HALO CE");
	snprintf(mgr->items[0].author, sizeof(mgr->items[0].author), "FaberSuite");
	mgr->count = 1;
}

int fs_overlay_theme_rescan(struct fs_overlay_theme_mgr *mgr, const char *preferred_folder)
{
#ifdef _WIN32
	char pat[640], sub[640], toml[680];
	WIN32_FIND_DATAA fd;
	HANDLE h;
#endif
	char want[64];
	int i;

	if (!mgr) return 0;
	if (preferred_folder && preferred_folder[0])
		snprintf(want, sizeof(want), "%s", preferred_folder);
	else if (mgr->active_idx >= 0 && mgr->active_idx < mgr->count)
		snprintf(want, sizeof(want), "%s", mgr->items[mgr->active_idx].folder);
	else
		snprintf(want, sizeof(want), "Halo_CE_Classic");

	mgr->count = 0;
	mgr->active_idx = 0;

#ifdef _WIN32
	CreateDirectoryA(mgr->themes_dir, NULL);
	snprintf(pat, sizeof(pat), "%s\\*", mgr->themes_dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
				fd.cFileName[0] != '.' && fd.cFileName[0] != '\0' &&
				mgr->count < FS_OVERLAY_THEME_MAX)
			{
				snprintf(sub, sizeof(sub), "%s\\%s", mgr->themes_dir, fd.cFileName);
				snprintf(toml, sizeof(toml), "%s\\theme.toml", sub);
				if (GetFileAttributesA(toml) != INVALID_FILE_ATTRIBUTES)
				{
					struct fs_overlay_theme_entry *e = &mgr->items[mgr->count];
					init_entry_defaults(e, fd.cFileName, sub);
					if (parse_theme_toml(e, NULL))
						mgr->count++;
				}
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
#endif

	add_builtin_fallback_if_empty(mgr);

	/* Keep Halo_CE_Classic first if present, then sort remaining alphabetically */
	for (i = 0; i < mgr->count; i++)
	{
		if (_stricmp(mgr->items[i].folder, "Halo_CE_Classic") == 0 && i != 0)
		{
			struct fs_overlay_theme_entry tmp = mgr->items[0];
			mgr->items[0] = mgr->items[i];
			mgr->items[i] = tmp;
			break;
		}
	}

	fs_overlay_theme_select_by_folder(mgr, want);
	return mgr->count;
}

void fs_overlay_theme_init(struct fs_overlay_theme_mgr *mgr, SDL_Renderer *renderer, const char *suite_root)
{
	if (!mgr) return;
	memset(mgr, 0, sizeof(*mgr));
	mgr->renderer = renderer;
	snprintf(mgr->suite_root, sizeof(mgr->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(mgr->themes_dir, sizeof(mgr->themes_dir), "%s\\Suite\\OverlayThemes", mgr->suite_root);
#ifdef _WIN32
	if (GetFileAttributesA(mgr->themes_dir) == INVALID_FILE_ATTRIBUTES)
	{
		char dev_dir[600];
		snprintf(dev_dir, sizeof(dev_dir), "%s\\..\\..\\port\\fabersuite\\overlay_themes", mgr->suite_root);
		if (GetFileAttributesA(dev_dir) != INVALID_FILE_ATTRIBUTES)
			snprintf(mgr->themes_dir, sizeof(mgr->themes_dir), "%s", dev_dir);
	}
#endif
	fs_overlay_theme_rescan(mgr, "Halo_CE_Classic");
}

void fs_overlay_theme_shutdown(struct fs_overlay_theme_mgr *mgr)
{
	if (!mgr) return;
	free_active_resources(mgr);
	memset(mgr, 0, sizeof(*mgr));
}

int fs_overlay_theme_select_index(struct fs_overlay_theme_mgr *mgr, int index)
{
	if (!mgr || mgr->count <= 0) return 0;
	if (index < 0 || index >= mgr->count) index = 0;
	mgr->active_idx = index;
	load_active_resources(mgr);
	return 1;
}

int fs_overlay_theme_select_by_folder(struct fs_overlay_theme_mgr *mgr, const char *folder_name)
{
	int i;
	if (!mgr || mgr->count <= 0) return 0;
	if (folder_name && folder_name[0])
	{
		for (i = 0; i < mgr->count; i++)
		{
			if (_stricmp(mgr->items[i].folder, folder_name) == 0)
				return fs_overlay_theme_select_index(mgr, i);
		}
	}
	return fs_overlay_theme_select_index(mgr, 0);
}

int fs_overlay_theme_cycle_next(struct fs_overlay_theme_mgr *mgr)
{
	if (!mgr || mgr->count <= 0) return 0;
	return fs_overlay_theme_select_index(mgr, (mgr->active_idx + 1) % mgr->count);
}

const struct fs_overlay_theme_entry *fs_overlay_theme_active(const struct fs_overlay_theme_mgr *mgr)
{
	if (!mgr || mgr->count <= 0) return NULL;
	if (mgr->active_idx < 0 || mgr->active_idx >= mgr->count)
		return &mgr->items[0];
	return &mgr->items[mgr->active_idx];
}

const struct fs_overlay_theme_entry *fs_overlay_theme_get(const struct fs_overlay_theme_mgr *mgr, int index)
{
	if (!mgr || index < 0 || index >= mgr->count) return NULL;
	return &mgr->items[index];
}

void fs_overlay_theme_open_folder(const struct fs_overlay_theme_mgr *mgr)
{
#ifdef _WIN32
	if (!mgr || !mgr->themes_dir[0]) return;
	CreateDirectoryA(mgr->themes_dir, NULL);
	ShellExecuteA(NULL, "open", mgr->themes_dir, NULL, NULL, SW_SHOWNORMAL);
#else
	(void)mgr;
#endif
}

void fs_overlay_theme_draw_9slice(
	const struct fs_overlay_theme_mgr *mgr,
	struct fs_art_ctx *art,
	int bmp_slot,
	float x, float y, float w, float h,
	float fallback_rad,
	unsigned char fb_bg_r, unsigned char fb_bg_g, unsigned char fb_bg_b, unsigned char fb_bg_a,
	unsigned char fb_br_r, unsigned char fb_br_g, unsigned char fb_br_b, unsigned char fb_br_a,
	int glow)
{
	const struct fs_overlay_theme_entry *cur = fs_overlay_theme_active(mgr);
	if (cur && cur->use_9slice_bitmaps && art && art->renderer &&
		bmp_slot >= 0 && bmp_slot < FS_OV_BMP_COUNT &&
		mgr->active_bmps[bmp_slot].loaded && mgr->active_bmps[bmp_slot].tex)
	{
		const struct fs_ov_bitmap_asset *b = &mgr->active_bmps[bmp_slot];
		SDL_FRect dst = { x, y, w, h };
		SDL_SetTextureAlphaMod(b->tex, fb_bg_a);
		if (SDL_RenderTexture9Grid(art->renderer, b->tex, NULL,
			b->left, b->right, b->top, b->bottom, 1.0f, &dst))
		{
			if (glow && fb_br_a > 0)
				fs_art_draw_rounded_outline(art, x, y, w, h, fallback_rad, fb_br_r, fb_br_g, fb_br_b, fb_br_a);
			return;
		}
	}
	if (art)
		fs_art_draw_glass_panel(art, x, y, w, h, fallback_rad, fb_bg_r, fb_bg_g, fb_bg_b, fb_bg_a, fb_br_r, fb_br_g, fb_br_b, fb_br_a, glow);
}
