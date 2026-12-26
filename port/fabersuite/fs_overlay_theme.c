#include "fs_overlay_theme.h"
#include "fs_updater.h"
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
		snprintf(want, sizeof(want), "Xbox_360_Classic");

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

	/* Keep Xbox_360_Classic first, Halo_CE_Classic second if present */
	for (i = 0; i < mgr->count; i++)
	{
		if (_stricmp(mgr->items[i].folder, "Xbox_360_Classic") == 0 && i != 0)
		{
			struct fs_overlay_theme_entry tmp = mgr->items[0];
			mgr->items[0] = mgr->items[i];
			mgr->items[i] = tmp;
			mgr->items[0].palette.name = mgr->items[0].name;
			mgr->items[0].palette.short_name = mgr->items[0].short_name;
			mgr->items[i].palette.name = mgr->items[i].name;
			mgr->items[i].palette.short_name = mgr->items[i].short_name;
			break;
		}
	}
	for (i = 1; i < mgr->count; i++)
	{
		if (_stricmp(mgr->items[i].folder, "Halo_CE_Classic") == 0 && i != 1)
		{
			struct fs_overlay_theme_entry tmp = mgr->items[1];
			mgr->items[1] = mgr->items[i];
			mgr->items[i] = tmp;
			mgr->items[1].palette.name = mgr->items[1].name;
			mgr->items[1].palette.short_name = mgr->items[1].short_name;
			mgr->items[i].palette.name = mgr->items[i].name;
			mgr->items[i].palette.short_name = mgr->items[i].short_name;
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

#define FS_MAX_THEME_EXPORT_BYTES (15ULL * 1024ULL * 1024ULL)
#define FS_MAX_THEME_EXPORT_FILES 128

struct fs_zip_exp_item
{
	char disk_path[600];
	char arc_name[256];
	uint32_t crc32;
	uint32_t size;
	uint32_t lfh_offset;
};

static uint32_t ov_crc32_bytes(const uint8_t *data, size_t len)
{
	uint32_t crc = 0xFFFFFFFFu;
	size_t i;
	int b;
	for (i = 0; i < len; i++)
	{
		crc ^= (uint32_t)data[i];
		for (b = 0; b < 8; b++)
			crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
	}
	return crc ^ 0xFFFFFFFFu;
}

static void ov_w16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void ov_w32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)((v >> 8) & 0xFFu);
	p[2] = (uint8_t)((v >> 16) & 0xFFu);
	p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static int ov_ext_allowed(const char *name)
{
	static const char *const k_exts[] = { ".toml", ".png", ".ttf", ".otf", ".txt", ".md", NULL };
	const char *dot = name ? strrchr(name, '.') : NULL;
	int i;
	if (!dot) return 0;
	for (i = 0; k_exts[i]; i++)
	{
		if (_stricmp(dot, k_exts[i]) == 0)
			return 1;
	}
	return 0;
}

static int ov_collect_theme_files(
	const char *base_dir,
	const char *rel_prefix,
	int depth,
	struct fs_zip_exp_item *items,
	int *io_count,
	uint64_t *io_total_bytes,
	int *io_has_toml,
	char *out_err,
	size_t err_cap)
{
#ifdef _WIN32
	char pat[640];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	if (depth > 3) return 1;
	if (rel_prefix && rel_prefix[0])
		snprintf(pat, sizeof(pat), "%s\\%s\\*", base_dir, rel_prefix);
	else
		snprintf(pat, sizeof(pat), "%s\\*", base_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return 1;
	do
	{
		char next_rel[256];
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		if (rel_prefix && rel_prefix[0])
			snprintf(next_rel, sizeof(next_rel), "%s/%s", rel_prefix, fd.cFileName);
		else
			snprintf(next_rel, sizeof(next_rel), "%s", fd.cFileName);

		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			char win_rel[256];
			size_t k;
			snprintf(win_rel, sizeof(win_rel), "%s", next_rel);
			for (k = 0; win_rel[k]; k++)
			{
				if (win_rel[k] == '/') win_rel[k] = '\\';
			}
			if (!ov_collect_theme_files(base_dir, win_rel, depth + 1, items, io_count, io_total_bytes, io_has_toml, out_err, err_cap))
			{
				FindClose(h);
				return 0;
			}
		}
		else if (ov_ext_allowed(fd.cFileName))
		{
			uint64_t fsz = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
			struct fs_zip_exp_item *it;
			size_t k;
			if (*io_count >= FS_MAX_THEME_EXPORT_FILES)
			{
				if (out_err) snprintf(out_err, err_cap, "Too many files in theme directory (max %d)", FS_MAX_THEME_EXPORT_FILES);
				FindClose(h);
				return 0;
			}
			if (fsz > FS_MAX_THEME_EXPORT_BYTES || (*io_total_bytes + fsz) > FS_MAX_THEME_EXPORT_BYTES)
			{
				if (out_err) snprintf(out_err, err_cap, "Theme contents exceed 15 MB size limit");
				FindClose(h);
				return 0;
			}
			it = &items[*io_count];
			memset(it, 0, sizeof(*it));
			if (rel_prefix && rel_prefix[0])
				snprintf(it->disk_path, sizeof(it->disk_path), "%s\\%s\\%s", base_dir, rel_prefix, fd.cFileName);
			else
				snprintf(it->disk_path, sizeof(it->disk_path), "%s\\%s", base_dir, fd.cFileName);
			snprintf(it->arc_name, sizeof(it->arc_name), "%s", next_rel);
			for (k = 0; it->arc_name[k]; k++)
			{
				if (it->arc_name[k] == '\\') it->arc_name[k] = '/';
			}
			it->size = (uint32_t)fsz;
			*io_total_bytes += fsz;
			if (_stricmp(it->arc_name, "theme.toml") == 0)
				*io_has_toml = 1;
			(*io_count)++;
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return 1;
#else
	(void)base_dir; (void)rel_prefix; (void)depth; (void)items; (void)io_count;
	(void)io_total_bytes; (void)io_has_toml;
	if (out_err) snprintf(out_err, err_cap, "Theme export is supported on Windows");
	return 0;
#endif
}

int fs_overlay_theme_export_zip(
	const char *theme_dir,
	const char *out_zip_path,
	char *out_sha256,
	size_t sha_cap,
	uint64_t *out_size_bytes,
	char *out_err,
	size_t err_cap)
{
	struct fs_zip_exp_item *items;
	int count = 0, has_toml = 0, i;
	uint64_t total_raw = 0ULL;
	FILE *zf;
	long cd_start_l, cd_end_l;
	uint32_t cd_start, cd_size;
	long zsz_l;
	uint8_t eocd[22];

	if (out_err && err_cap) out_err[0] = '\0';
	if (out_sha256 && sha_cap) out_sha256[0] = '\0';
	if (out_size_bytes) *out_size_bytes = 0ULL;

	if (!theme_dir || !theme_dir[0] || !out_zip_path || !out_zip_path[0])
	{
		if (out_err) snprintf(out_err, err_cap, "Invalid theme directory or destination ZIP path");
		return 0;
	}

	items = (struct fs_zip_exp_item *)calloc(FS_MAX_THEME_EXPORT_FILES, sizeof(*items));
	if (!items)
	{
		if (out_err) snprintf(out_err, err_cap, "Out of memory");
		return 0;
	}

	if (!ov_collect_theme_files(theme_dir, "", 0, items, &count, &total_raw, &has_toml, out_err, err_cap))
	{
		free(items);
		return 0;
	}
	if (!has_toml || count == 0)
	{
		free(items);
		if (out_err) snprintf(out_err, err_cap, "Theme directory must contain theme.toml");
		return 0;
	}

	remove(out_zip_path);
	zf = fopen(out_zip_path, "wb");
	if (!zf)
	{
		free(items);
		if (out_err) snprintf(out_err, err_cap, "Cannot create output ZIP file");
		return 0;
	}

	for (i = 0; i < count; i++)
	{
		FILE *sf;
		uint8_t *buf = NULL;
		uint8_t lfh[30];
		uint16_t nlen = (uint16_t)strlen(items[i].arc_name);
		long off_l = ftell(zf);

		items[i].lfh_offset = (off_l >= 0) ? (uint32_t)off_l : 0u;
		if (items[i].size > 0u)
		{
			buf = (uint8_t *)malloc(items[i].size);
			if (!buf)
			{
				fclose(zf);
				remove(out_zip_path);
				free(items);
				if (out_err) snprintf(out_err, err_cap, "Out of memory reading theme file");
				return 0;
			}
			sf = fopen(items[i].disk_path, "rb");
			if (!sf || fread(buf, 1, items[i].size, sf) != items[i].size)
			{
				if (sf) fclose(sf);
				free(buf);
				fclose(zf);
				remove(out_zip_path);
				free(items);
				if (out_err) snprintf(out_err, err_cap, "Failed reading theme file: %s", items[i].arc_name);
				return 0;
			}
			fclose(sf);
			items[i].crc32 = ov_crc32_bytes(buf, items[i].size);
		}
		else
		{
			items[i].crc32 = 0u;
		}

		memset(lfh, 0, sizeof(lfh));
		ov_w32(lfh + 0, 0x04034B50u);
		ov_w16(lfh + 4, 20u);
		ov_w16(lfh + 6, 0u);
		ov_w16(lfh + 8, 0u); /* stored */
		ov_w16(lfh + 10, 0u);
		ov_w16(lfh + 12, 0x5421u);
		ov_w32(lfh + 14, items[i].crc32);
		ov_w32(lfh + 18, items[i].size);
		ov_w32(lfh + 22, items[i].size);
		ov_w16(lfh + 26, nlen);
		ov_w16(lfh + 28, 0u);

		if (fwrite(lfh, 1, sizeof(lfh), zf) != sizeof(lfh) ||
			fwrite(items[i].arc_name, 1, nlen, zf) != nlen ||
			(items[i].size > 0u && fwrite(buf, 1, items[i].size, zf) != items[i].size))
		{
			free(buf);
			fclose(zf);
			remove(out_zip_path);
			free(items);
			if (out_err) snprintf(out_err, err_cap, "Disk write error packaging ZIP");
			return 0;
		}
		free(buf);
	}

	cd_start_l = ftell(zf);
	cd_start = (cd_start_l >= 0) ? (uint32_t)cd_start_l : 0u;
	for (i = 0; i < count; i++)
	{
		uint8_t cdh[46];
		uint16_t nlen = (uint16_t)strlen(items[i].arc_name);
		memset(cdh, 0, sizeof(cdh));
		ov_w32(cdh + 0, 0x02014B50u);
		ov_w16(cdh + 4, 20u);
		ov_w16(cdh + 6, 20u);
		ov_w16(cdh + 8, 0u);
		ov_w16(cdh + 10, 0u);
		ov_w16(cdh + 12, 0u);
		ov_w16(cdh + 14, 0x5421u);
		ov_w32(cdh + 16, items[i].crc32);
		ov_w32(cdh + 20, items[i].size);
		ov_w32(cdh + 24, items[i].size);
		ov_w16(cdh + 28, nlen);
		ov_w16(cdh + 30, 0u);
		ov_w16(cdh + 32, 0u);
		ov_w16(cdh + 34, 0u);
		ov_w16(cdh + 36, 0u);
		ov_w32(cdh + 38, 0u);
		ov_w32(cdh + 42, items[i].lfh_offset);

		if (fwrite(cdh, 1, sizeof(cdh), zf) != sizeof(cdh) ||
			fwrite(items[i].arc_name, 1, nlen, zf) != nlen)
		{
			fclose(zf);
			remove(out_zip_path);
			free(items);
			if (out_err) snprintf(out_err, err_cap, "Disk write error finalizing central directory");
			return 0;
		}
	}
	cd_end_l = ftell(zf);
	cd_size = (cd_end_l >= cd_start_l) ? (uint32_t)(cd_end_l - cd_start_l) : 0u;

	memset(eocd, 0, sizeof(eocd));
	ov_w32(eocd + 0, 0x06054B50u);
	ov_w16(eocd + 4, 0u);
	ov_w16(eocd + 6, 0u);
	ov_w16(eocd + 8, (uint16_t)count);
	ov_w16(eocd + 10, (uint16_t)count);
	ov_w32(eocd + 12, cd_size);
	ov_w32(eocd + 16, cd_start);
	ov_w16(eocd + 20, 0u);
	fwrite(eocd, 1, sizeof(eocd), zf);
	fflush(zf);
	fseek(zf, 0, SEEK_END);
	zsz_l = ftell(zf);
	fclose(zf);
	free(items);

	if (zsz_l <= 0 || (uint64_t)zsz_l > FS_MAX_THEME_EXPORT_BYTES)
	{
		remove(out_zip_path);
		if (out_err) snprintf(out_err, err_cap, "Packaged ZIP exceeds strict 15 MB cap");
		return 0;
	}
	if (out_size_bytes) *out_size_bytes = (uint64_t)zsz_l;
	if (!fs_updater_verify_file_sha256(out_zip_path, NULL, out_sha256, sha_cap))
	{
		if (out_err) snprintf(out_err, err_cap, "Failed computing SHA-256 of exported ZIP");
		return 0;
	}
	return 1;
}

/* ---------- FaberCE UI Theme Packs (<= 128 MB, streaming ZIP, auto-bundled custom ui.map) */

#define FS_MAX_FABERCE_EXPORT_FILES 512

static uint32_t ov_crc32_update(uint32_t crc, const uint8_t *data, size_t len)
{
	size_t i;
	int b;
	for (i = 0; i < len; i++)
	{
		crc ^= (uint32_t)data[i];
		for (b = 0; b < 8; b++)
			crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
	}
	return crc;
}

static int fce_ext_allowed(const char *name)
{
	static const char *const k_exts[] = {
		".toml", ".xml", ".json", ".png", ".ttf", ".otf", ".txt", ".md", ".map", NULL
	};
	const char *dot = name ? strrchr(name, '.') : NULL;
	int i;
	if (!dot) return 0;
	for (i = 0; k_exts[i]; i++)
	{
		if (_stricmp(dot, k_exts[i]) == 0)
			return 1;
	}
	return 0;
}

static int fce_safe_id(const char *id)
{
	size_t i;
	if (!id || strlen(id) < 1u || strlen(id) > 60u) return 0;
	if (_stricmp(id, "default") == 0) return 0;
	for (i = 0; id[i]; i++)
	{
		unsigned char c = (unsigned char)id[i];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			return 0;
	}
	return 1;
}

static int fce_file_exists_local(const char *path)
{
	FILE *f = (path && path[0]) ? fopen(path, "rb") : NULL;
	if (!f) return 0;
	fclose(f);
	return 1;
}

static int fce_read_toml_ui_map(const char *toml_path, char *out_spec, size_t cap)
{
	FILE *f;
	char line[512];
	if (out_spec && cap) out_spec[0] = '\0';
	if (!toml_path || !toml_path[0]) return 0;
	f = fopen(toml_path, "rb");
	if (!f) return 0;
	while (fgets(line, (int)sizeof(line), f))
	{
		char *p = line;
		while (*p == ' ' || *p == '\t') p++;
		if (*p == '[') break;
		if (*p == '#') continue;
		if (strncmp(p, "ui_map", 6) == 0)
		{
			char *eq = p + 6;
			char *q1, *q2;
			while (*eq == ' ' || *eq == '\t') eq++;
			if (*eq != '=') continue;
			eq++;
			while (*eq == ' ' || *eq == '\t') eq++;
			if (*eq == '"' || *eq == '\'')
			{
				char quote = *eq++;
				q1 = eq;
				q2 = strchr(q1, quote);
				if (q2 && q2 > q1 && out_spec && cap)
				{
					size_t n = (size_t)(q2 - q1);
					if (n >= cap) n = cap - 1;
					memcpy(out_spec, q1, n);
					out_spec[n] = '\0';
					fclose(f);
					return 1;
				}
			}
		}
	}
	fclose(f);
	return 0;
}

static int fce_spec_safe(const char *spec)
{
	const char *p;
	if (!spec || !spec[0]) return 0;
	if (spec[0] == '/' || spec[0] == '\\' || strchr(spec, ':') != NULL) return 0;
	for (p = spec; *p; p++)
	{
		if (p[0] == '.' && p[1] == '.' && (p == spec || p[-1] == '/' || p[-1] == '\\'))
			return 0;
	}
	return 1;
}

static int fce_collect_theme_files(
	const char *base_dir,
	const char *rel_prefix,
	int depth,
	struct fs_zip_exp_item *items,
	int *io_count,
	uint64_t *io_total_bytes,
	int *io_has_toml,
	char *out_err,
	size_t err_cap)
{
#ifdef _WIN32
	char pat[640];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	if (depth > 4) return 1;
	if (rel_prefix && rel_prefix[0])
		snprintf(pat, sizeof(pat), "%s\\%s\\*", base_dir, rel_prefix);
	else
		snprintf(pat, sizeof(pat), "%s\\*", base_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return 1;
	do
	{
		char next_rel[256];
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		if (depth == 0 && _stricmp(fd.cFileName, "backup_last_good") == 0)
			continue;
		if (rel_prefix && rel_prefix[0])
			snprintf(next_rel, sizeof(next_rel), "%s/%s", rel_prefix, fd.cFileName);
		else
			snprintf(next_rel, sizeof(next_rel), "%s", fd.cFileName);
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			char win_rel[256];
			size_t k;
			snprintf(win_rel, sizeof(win_rel), "%s", next_rel);
			for (k = 0; win_rel[k]; k++)
				if (win_rel[k] == '/') win_rel[k] = '\\';
			if (!fce_collect_theme_files(base_dir, win_rel, depth + 1, items, io_count, io_total_bytes, io_has_toml, out_err, err_cap))
			{
				FindClose(h);
				return 0;
			}
		}
		else if (fce_ext_allowed(fd.cFileName))
		{
			uint64_t fsz = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
			struct fs_zip_exp_item *it;
			size_t k;
			if (*io_count >= FS_MAX_FABERCE_EXPORT_FILES)
			{
				if (out_err) snprintf(out_err, err_cap, "Too many files in FaberCE theme (max %d)", FS_MAX_FABERCE_EXPORT_FILES);
				FindClose(h);
				return 0;
			}
			if (fsz > FS_MAX_FABERCE_THEME_ZIP_BYTES || (*io_total_bytes + fsz) > FS_MAX_FABERCE_THEME_ZIP_BYTES)
			{
				if (out_err) snprintf(out_err, err_cap, "FaberCE theme contents exceed 128 MB limit");
				FindClose(h);
				return 0;
			}
			it = &items[*io_count];
			memset(it, 0, sizeof(*it));
			if (rel_prefix && rel_prefix[0])
				snprintf(it->disk_path, sizeof(it->disk_path), "%s\\%s\\%s", base_dir, rel_prefix, fd.cFileName);
			else
				snprintf(it->disk_path, sizeof(it->disk_path), "%s\\%s", base_dir, fd.cFileName);
			snprintf(it->arc_name, sizeof(it->arc_name), "%s", next_rel);
			for (k = 0; it->arc_name[k]; k++)
				if (it->arc_name[k] == '\\') it->arc_name[k] = '/';
			it->size = (uint32_t)fsz;
			*io_total_bytes += fsz;
			if (_stricmp(it->arc_name, "theme.toml") == 0)
				*io_has_toml = 1;
			(*io_count)++;
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return 1;
#else
	(void)base_dir; (void)rel_prefix; (void)depth; (void)items; (void)io_count;
	(void)io_total_bytes; (void)io_has_toml;
	if (out_err) snprintf(out_err, err_cap, "FaberCE theme export is supported on Windows");
	return 0;
#endif
}

static char *fce_rewrite_toml_ui_map(const char *toml_path, const char *new_spec, uint32_t *out_len)
{
	FILE *f;
	long sz;
	char *src, *dst;
	size_t dcap, dlen = 0;
	int in_sec = 0, wrote = 0;
	char *line;

	*out_len = 0u;
	f = fopen(toml_path, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (sz < 0 || sz > 1024 * 1024) { fclose(f); return NULL; }
	src = (char *)malloc((size_t)sz + 1u);
	dcap = (size_t)sz + 256u;
	dst = (char *)malloc(dcap);
	if (!src || !dst) { free(src); free(dst); fclose(f); return NULL; }
	if (sz > 0 && fread(src, 1, (size_t)sz, f) != (size_t)sz)
	{
		free(src); free(dst); fclose(f); return NULL;
	}
	fclose(f);
	src[sz] = '\0';

	line = src;
	while (*line)
	{
		char *nl = strchr(line, '\n');
		size_t llen = nl ? (size_t)(nl - line + 1) : strlen(line);
		char *ws = line;
		while (*ws == ' ' || *ws == '\t') ws++;
		if (!in_sec && *ws == '[')
		{
			if (!wrote && new_spec && new_spec[0])
			{
				int n = snprintf(dst + dlen, dcap - dlen, "ui_map = \"%s\"\n", new_spec);
				if (n > 0 && dlen + (size_t)n < dcap) dlen += (size_t)n;
				wrote = 1;
			}
			in_sec = 1;
		}
		if (!in_sec && strncmp(ws, "ui_map", 6) == 0 && (ws[6] == ' ' || ws[6] == '\t' || ws[6] == '='))
		{
			if (!wrote && new_spec && new_spec[0])
			{
				int n = snprintf(dst + dlen, dcap - dlen, "ui_map = \"%s\"\n", new_spec);
				if (n > 0 && dlen + (size_t)n < dcap) dlen += (size_t)n;
				wrote = 1;
			}
		}
		else if (dlen + llen < dcap)
		{
			memcpy(dst + dlen, line, llen);
			dlen += llen;
		}
		line = nl ? (nl + 1) : (line + llen);
	}
	if (!wrote && new_spec && new_spec[0])
	{
		int n;
		if (dlen > 0 && dst[dlen - 1] != '\n' && dlen + 1 < dcap) dst[dlen++] = '\n';
		n = snprintf(dst + dlen, dcap - dlen, "ui_map = \"%s\"\n", new_spec);
		if (n > 0 && dlen + (size_t)n < dcap) dlen += (size_t)n;
	}
	free(src);
	*out_len = (uint32_t)dlen;
	return dst;
}

int fs_faberce_theme_export_zip(
	const char *suite_root,
	const char *theme_dir,
	const char *out_zip_path,
	char *out_ui_map_name,
	size_t ui_map_cap,
	char *out_sha256,
	size_t sha_cap,
	uint64_t *out_size_bytes,
	char *out_err,
	size_t err_cap)
{
	struct fs_zip_exp_item *items;
	int count = 0, has_toml = 0, i;
	uint64_t total_raw = 0ULL;
	char toml_path[640], ui_spec[256] = "", norm_spec[128] = "";
	char *override_toml = NULL;
	uint32_t override_toml_len = 0u;
	FILE *zf;
	uint8_t *io_buf;
	long cd_start_l, cd_end_l, zsz_l;
	uint32_t cd_start, cd_size;
	uint8_t eocd[22];

	if (out_err && err_cap) out_err[0] = '\0';
	if (out_ui_map_name && ui_map_cap) out_ui_map_name[0] = '\0';
	if (out_sha256 && sha_cap) out_sha256[0] = '\0';
	if (out_size_bytes) *out_size_bytes = 0ULL;

	if (!theme_dir || !theme_dir[0] || !out_zip_path || !out_zip_path[0])
	{
		if (out_err) snprintf(out_err, err_cap, "Invalid FaberCE theme folder or output ZIP path");
		return 0;
	}

	items = (struct fs_zip_exp_item *)calloc(FS_MAX_FABERCE_EXPORT_FILES, sizeof(*items));
	if (!items)
	{
		if (out_err) snprintf(out_err, err_cap, "Out of memory");
		return 0;
	}

	if (!fce_collect_theme_files(theme_dir, "", 0, items, &count, &total_raw, &has_toml, out_err, err_cap))
	{
		free(items);
		return 0;
	}
	if (!has_toml || count == 0)
	{
		free(items);
		if (out_err) snprintf(out_err, err_cap, "FaberCE theme folder must contain theme.toml");
		return 0;
	}

	/* Auto-bundle linked non-stock custom UI .map if not already inside theme_dir/maps/. */
	snprintf(toml_path, sizeof(toml_path), "%s\\theme.toml", theme_dir);
	if (fce_read_toml_ui_map(toml_path, ui_spec, sizeof(ui_spec)) && fce_spec_safe(ui_spec))
	{
		char clean[256], stripped[256], leaf[160];
		size_t k, slen;
		int is_stock_ui;
		const char *slash;

		snprintf(clean, sizeof(clean), "%s", ui_spec);
		for (k = 0; clean[k]; k++)
			if (clean[k] == '\\') clean[k] = '/';
		if (_strnicmp(clean, "custom_maps/", 12) == 0)
			snprintf(stripped, sizeof(stripped), "%s", clean + 12);
		else if (_strnicmp(clean, "maps/", 5) == 0)
			snprintf(stripped, sizeof(stripped), "%s", clean + 5);
		else
			snprintf(stripped, sizeof(stripped), "%s", clean);

		slash = strrchr(stripped, '/');
		snprintf(leaf, sizeof(leaf), "%s", slash ? (slash + 1) : stripped);
		slen = strlen(leaf);
		if (slen <= 4 || _stricmp(leaf + slen - 4, ".map") != 0)
			snprintf(leaf + slen, sizeof(leaf) - slen, ".map");
		is_stock_ui = (_stricmp(leaf, "ui.map") == 0 && _strnicmp(clean, "custom_maps/", 12) != 0);

		if (!is_stock_ui && fce_spec_safe(leaf))
		{
			char arc_map[256];
			int already = 0;
			snprintf(arc_map, sizeof(arc_map), "maps/%s", leaf);
			for (i = 0; i < count; i++)
			{
				if (_stricmp(items[i].arc_name, arc_map) == 0)
				{
					already = 1;
					break;
				}
			}
			if (already)
			{
				snprintf(norm_spec, sizeof(norm_spec), "%s", arc_map);
			}
			else if (suite_root && suite_root[0] && count < FS_MAX_FABERCE_EXPORT_FILES)
			{
				char cands[4][640];
				int c;
				snprintf(cands[0], sizeof(cands[0]), "%s\\External\\FaberCE\\custom_maps\\%s", suite_root, leaf);
				snprintf(cands[1], sizeof(cands[1]), "%s\\External\\FaberCE\\maps\\%s", suite_root, leaf);
				snprintf(cands[2], sizeof(cands[2]), "%s\\GAME MAPS\\custom_maps\\%s", suite_root, leaf);
				snprintf(cands[3], sizeof(cands[3]), "%s\\GAME MAPS\\maps\\%s", suite_root, leaf);
				for (c = 0; c < 4; c++)
				{
					FILE *mf = fopen(cands[c], "rb");
					if (mf)
					{
						long long msz;
						_fseeki64(mf, 0, SEEK_END);
						msz = _ftelli64(mf);
						fclose(mf);
						if (msz > 0 && (uint64_t)msz + total_raw <= FS_MAX_FABERCE_THEME_ZIP_BYTES)
						{
							struct fs_zip_exp_item *it = &items[count++];
							memset(it, 0, sizeof(*it));
							snprintf(it->disk_path, sizeof(it->disk_path), "%s", cands[c]);
							snprintf(it->arc_name, sizeof(it->arc_name), "%s", arc_map);
							it->size = (uint32_t)msz;
							total_raw += (uint64_t)msz;
							snprintf(norm_spec, sizeof(norm_spec), "%s", arc_map);
						}
						break;
					}
				}
			}
			if (norm_spec[0])
			{
				if (out_ui_map_name && ui_map_cap)
					snprintf(out_ui_map_name, ui_map_cap, "%s", norm_spec);
				if (_stricmp(ui_spec, norm_spec) != 0)
					override_toml = fce_rewrite_toml_ui_map(toml_path, norm_spec, &override_toml_len);
			}
		}
	}

	io_buf = (uint8_t *)malloc(65536u);
	if (!io_buf)
	{
		free(override_toml);
		free(items);
		if (out_err) snprintf(out_err, err_cap, "Out of memory");
		return 0;
	}

	remove(out_zip_path);
	zf = fopen(out_zip_path, "wb");
	if (!zf)
	{
		free(io_buf);
		free(override_toml);
		free(items);
		if (out_err) snprintf(out_err, err_cap, "Cannot create output ZIP file");
		return 0;
	}

	for (i = 0; i < count; i++)
	{
		uint8_t lfh[30];
		uint16_t nlen = (uint16_t)strlen(items[i].arc_name);
		long off_l = ftell(zf);
		int use_override = (override_toml && _stricmp(items[i].arc_name, "theme.toml") == 0);
		uint32_t fsize = use_override ? override_toml_len : items[i].size;
		uint32_t crc = 0xFFFFFFFFu;

		items[i].lfh_offset = (off_l >= 0) ? (uint32_t)off_l : 0u;
		items[i].size = fsize;

		if (use_override)
		{
			crc = ov_crc32_update(crc, (const uint8_t *)override_toml, fsize) ^ 0xFFFFFFFFu;
		}
		else if (fsize > 0u)
		{
			FILE *sf = fopen(items[i].disk_path, "rb");
			size_t nr;
			if (!sf)
			{
				fclose(zf); remove(out_zip_path); free(io_buf); free(override_toml); free(items);
				if (out_err) snprintf(out_err, err_cap, "Failed opening file: %s", items[i].arc_name);
				return 0;
			}
			while ((nr = fread(io_buf, 1, 65536u, sf)) > 0)
				crc = ov_crc32_update(crc, io_buf, nr);
			fclose(sf);
			crc ^= 0xFFFFFFFFu;
		}
		else
		{
			crc = 0u;
		}
		items[i].crc32 = crc;

		memset(lfh, 0, sizeof(lfh));
		ov_w32(lfh + 0, 0x04034B50u);
		ov_w16(lfh + 4, 20u);
		ov_w16(lfh + 12, 0x5421u);
		ov_w32(lfh + 14, crc);
		ov_w32(lfh + 18, fsize);
		ov_w32(lfh + 22, fsize);
		ov_w16(lfh + 26, nlen);
		if (fwrite(lfh, 1, sizeof(lfh), zf) != sizeof(lfh) ||
			fwrite(items[i].arc_name, 1, nlen, zf) != nlen)
		{
			fclose(zf); remove(out_zip_path); free(io_buf); free(override_toml); free(items);
			if (out_err) snprintf(out_err, err_cap, "Disk write error writing ZIP header");
			return 0;
		}

		if (use_override)
		{
			if (fsize > 0u && fwrite(override_toml, 1, fsize, zf) != fsize)
			{
				fclose(zf); remove(out_zip_path); free(io_buf); free(override_toml); free(items);
				if (out_err) snprintf(out_err, err_cap, "Disk write error writing theme.toml");
				return 0;
			}
		}
		else if (fsize > 0u)
		{
			FILE *sf = fopen(items[i].disk_path, "rb");
			size_t nr;
			if (!sf)
			{
				fclose(zf); remove(out_zip_path); free(io_buf); free(override_toml); free(items);
				return 0;
			}
			while ((nr = fread(io_buf, 1, 65536u, sf)) > 0)
			{
				if (fwrite(io_buf, 1, nr, zf) != nr)
				{
					fclose(sf); fclose(zf); remove(out_zip_path); free(io_buf); free(override_toml); free(items);
					if (out_err) snprintf(out_err, err_cap, "Disk write error streaming ZIP payload");
					return 0;
				}
			}
			fclose(sf);
		}
	}

	cd_start_l = ftell(zf);
	cd_start = (cd_start_l >= 0) ? (uint32_t)cd_start_l : 0u;
	for (i = 0; i < count; i++)
	{
		uint8_t cdh[46];
		uint16_t nlen = (uint16_t)strlen(items[i].arc_name);
		memset(cdh, 0, sizeof(cdh));
		ov_w32(cdh + 0, 0x02014B50u);
		ov_w16(cdh + 4, 20u);
		ov_w16(cdh + 6, 20u);
		ov_w16(cdh + 14, 0x5421u);
		ov_w32(cdh + 16, items[i].crc32);
		ov_w32(cdh + 20, items[i].size);
		ov_w32(cdh + 24, items[i].size);
		ov_w16(cdh + 28, nlen);
		ov_w32(cdh + 42, items[i].lfh_offset);
		if (fwrite(cdh, 1, sizeof(cdh), zf) != sizeof(cdh) ||
			fwrite(items[i].arc_name, 1, nlen, zf) != nlen)
		{
			fclose(zf); remove(out_zip_path); free(io_buf); free(override_toml); free(items);
			if (out_err) snprintf(out_err, err_cap, "Disk write error finalizing central directory");
			return 0;
		}
	}
	cd_end_l = ftell(zf);
	cd_size = (cd_end_l >= cd_start_l) ? (uint32_t)(cd_end_l - cd_start_l) : 0u;
	memset(eocd, 0, sizeof(eocd));
	ov_w32(eocd + 0, 0x06054B50u);
	ov_w16(eocd + 8, (uint16_t)count);
	ov_w16(eocd + 10, (uint16_t)count);
	ov_w32(eocd + 12, cd_size);
	ov_w32(eocd + 16, cd_start);
	fwrite(eocd, 1, sizeof(eocd), zf);
	fflush(zf);
	fseek(zf, 0, SEEK_END);
	zsz_l = ftell(zf);
	fclose(zf);
	free(io_buf);
	free(override_toml);
	free(items);

	if (zsz_l <= 0 || (uint64_t)zsz_l > FS_MAX_FABERCE_THEME_ZIP_BYTES)
	{
		remove(out_zip_path);
		if (out_err) snprintf(out_err, err_cap, "Packaged FaberCE ZIP exceeds 128 MB cap");
		return 0;
	}
	if (out_size_bytes) *out_size_bytes = (uint64_t)zsz_l;
	if (!fs_updater_verify_file_sha256(out_zip_path, NULL, out_sha256, sha_cap))
	{
		if (out_err) snprintf(out_err, err_cap, "Failed computing SHA-256 of exported ZIP");
		return 0;
	}
	return 1;
}

int fs_faberce_theme_is_installed(const char *suite_root, const char *theme_id)
{
	char path[640];
	if (!suite_root || !suite_root[0] || !fce_safe_id(theme_id))
		return 0;
	snprintf(path, sizeof(path), "%s\\External\\FaberCE\\Faber_data\\themes\\%s\\theme.toml", suite_root, theme_id);
	return fce_file_exists_local(path);
}

int fs_faberce_read_active_theme(const char *suite_root, char *out_id, size_t cap)
{
	char cfg_path[640], line[512];
	FILE *f;
	if (out_id && cap) out_id[0] = '\0';
	if (!suite_root || !suite_root[0]) return 0;
	snprintf(cfg_path, sizeof(cfg_path), "%s\\External\\FaberCE\\config.toml", suite_root);
	f = fopen(cfg_path, "rb");
	if (!f) return 0;
	while (fgets(line, (int)sizeof(line), f))
	{
		char *p = line;
		while (*p == ' ' || *p == '\t') p++;
		if (strncmp(p, "ui_theme", 8) == 0 && (p[8] == ' ' || p[8] == '\t' || p[8] == '='))
		{
			char *eq = strchr(p, '=');
			char *q1, *q2;
			if (!eq) continue;
			eq++;
			while (*eq == ' ' || *eq == '\t') eq++;
			if (*eq == '"' || *eq == '\'')
			{
				char q = *eq++;
				q1 = eq;
				q2 = strchr(q1, q);
				if (q2 && q2 > q1 && out_id && cap)
				{
					size_t n = (size_t)(q2 - q1);
					if (n >= cap) n = cap - 1;
					memcpy(out_id, q1, n);
					out_id[n] = '\0';
					fclose(f);
					return 1;
				}
			}
		}
	}
	fclose(f);
	return 0;
}

int fs_faberce_apply_ui_theme(const char *suite_root, const char *theme_id, char *out_msg, size_t msg_cap)
{
	char cfg_path[640], trig_path[640], themes_dir[640];
	FILE *f;
	long sz = 0;
	char *src = NULL, *dst = NULL;
	size_t dcap, dlen = 0;
	int in_display = 0, replaced = 0;

	if (out_msg && msg_cap) out_msg[0] = '\0';
	if (!suite_root || !suite_root[0] || !fce_safe_id(theme_id))
	{
		if (out_msg) snprintf(out_msg, msg_cap, "Invalid FaberCE UI theme ID.");
		return 0;
	}
	if (!fs_faberce_theme_is_installed(suite_root, theme_id))
	{
		if (out_msg) snprintf(out_msg, msg_cap, "FaberCE UI theme '%s' is not installed.", theme_id);
		return 0;
	}

	snprintf(cfg_path, sizeof(cfg_path), "%s\\External\\FaberCE\\config.toml", suite_root);
	snprintf(themes_dir, sizeof(themes_dir), "%s\\External\\FaberCE\\Faber_data\\themes", suite_root);
	snprintf(trig_path, sizeof(trig_path), "%s\\.reload_trigger", themes_dir);

	f = fopen(cfg_path, "rb");
	if (f)
	{
		fseek(f, 0, SEEK_END);
		sz = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (sz > 0 && sz < 2 * 1024 * 1024)
		{
			src = (char *)malloc((size_t)sz + 1u);
			if (src)
			{
				if (fread(src, 1, (size_t)sz, f) != (size_t)sz) { free(src); src = NULL; }
				else src[sz] = '\0';
			}
		}
		fclose(f);
	}

	dcap = (src ? strlen(src) : 0u) + 256u;
	dst = (char *)malloc(dcap);
	if (!dst) { free(src); return 0; }
	if (src)
	{
		char *line = src;
		while (*line)
		{
			char *nl = strchr(line, '\n');
			size_t llen = nl ? (size_t)(nl - line + 1) : strlen(line);
			char *ws = line;
			while (*ws == ' ' || *ws == '\t') ws++;
			if (*ws == '[')
			{
				if (in_display && !replaced)
				{
					int n = snprintf(dst + dlen, dcap - dlen, "ui_theme = \"%s\"\n", theme_id);
					if (n > 0 && dlen + (size_t)n < dcap) dlen += (size_t)n;
					replaced = 1;
				}
				in_display = (_strnicmp(ws, "[display]", 9) == 0);
			}
			if (in_display && strncmp(ws, "ui_theme", 8) == 0 && (ws[8] == ' ' || ws[8] == '\t' || ws[8] == '='))
			{
				if (!replaced)
				{
					int n = snprintf(dst + dlen, dcap - dlen, "ui_theme = \"%s\"\n", theme_id);
					if (n > 0 && dlen + (size_t)n < dcap) dlen += (size_t)n;
					replaced = 1;
				}
			}
			else if (dlen + llen < dcap)
			{
				memcpy(dst + dlen, line, llen);
				dlen += llen;
			}
			line = nl ? (nl + 1) : (line + llen);
		}
	}
	if (!replaced)
	{
		int n;
		if (dlen > 0 && dst[dlen - 1] != '\n' && dlen + 1 < dcap) dst[dlen++] = '\n';
		n = in_display
			? snprintf(dst + dlen, dcap - dlen, "ui_theme = \"%s\"\n", theme_id)
			: snprintf(dst + dlen, dcap - dlen, "\n[display]\nui_theme = \"%s\"\n", theme_id);
		if (n > 0 && dlen + (size_t)n < dcap) dlen += (size_t)n;
	}
	free(src);

	f = fopen(cfg_path, "wb");
	if (!f || (dlen > 0 && fwrite(dst, 1, dlen, f) != dlen))
	{
		if (f) fclose(f);
		free(dst);
		if (out_msg) snprintf(out_msg, msg_cap, "Failed updating FaberCE config.toml.");
		return 0;
	}
	fclose(f);
	free(dst);

	f = fopen(trig_path, "wb");
	if (f)
	{
		fprintf(f, "%lu\n", (unsigned long)GetTickCount());
		fclose(f);
	}
	if (out_msg)
		snprintf(out_msg, msg_cap, "Applied FaberCE UI Theme '%s' (+ linked ui.map)!", theme_id);
	return 1;
}
