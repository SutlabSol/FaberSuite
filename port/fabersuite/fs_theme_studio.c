#include "fs_theme_studio.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static int ts_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int ts_px(float pt, float s)
{
	int v = (int)floorf(pt * s + 0.5f);
	return v < 9 ? 9 : v;
}

static int ts_is_stock_folder(const char *f)
{
	if (!f || !f[0]) return 1;
	if (_stricmp(f, "Halo_CE_Classic") == 0) return 1;
	if (_stricmp(f, "Forerunner_Abyss") == 0) return 1;
	if (_stricmp(f, "Forerunner_Silver") == 0) return 1;
	if (_stricmp(f, "UNSC_Autumn") == 0) return 1;
	if (_stricmp(f, "UNSC_Tactical") == 0) return 1;
	if (_stricmp(f, "Covenant_Plasma") == 0) return 1;
	if (_stricmp(f, "Silent_Cartographer") == 0) return 1;
	if (_stricmp(f, "Cartographer_Gold") == 0) return 1;
	return 0;
}

static void ts_write_toml_str(FILE *f, const char *s)
{
	const unsigned char *p = (const unsigned char *)(s ? s : "");
	fputc('"', f);
	while (*p)
	{
		unsigned char c = *p++;
		if (c == '\\') fputs("\\\\", f);
		else if (c == '"') fputs("\\\"", f);
		else if (c == '\n') fputs("\\n", f);
		else if (c == '\r') fputs("\\r", f);
		else if (c == '\t') fputs("\\t", f);
		else fputc(c, f);
	}
	fputc('"', f);
}

struct ts_halo_swatch
{
	const char *name;
	unsigned char r, g, b;
};

static const struct ts_halo_swatch k_halo_swatches[12] = {
	{ "Halo Blue",     74, 192, 255 },
	{ "Cortana Cyan",  79, 209, 197 },
	{ "Visor Gold",   245, 184,  61 },
	{ "UNSC Emerald",  52, 211, 153 },
	{ "Covenant",     167, 139, 250 },
	{ "Crimson",      239,  68,  68 },
	{ "Deep Void",      8,  18,  34 },
	{ "Obsidian",      12,  26,  48 },
	{ "Glass Panel",   15,  34,  64 },
	{ "Slate Steel",   42,  66,  98 },
	{ "Pure Ice",     235, 246, 255 },
	{ "Amber",        245, 166,  35 }
};

static void ts_get_slot_rgb(const struct fs_theme_palette *p, int slot, unsigned char *r, unsigned char *g, unsigned char *b)
{
	switch (slot)
	{
	case 0: *r = p->bg_r; *g = p->bg_g; *b = p->bg_b; break;
	case 1: *r = p->chrome_r; *g = p->chrome_g; *b = p->chrome_b; break;
	case 2: *r = p->panel_r; *g = p->panel_g; *b = p->panel_b; break;
	case 3: *r = p->pri_r; *g = p->pri_g; *b = p->pri_b; break;
	case 4: *r = p->sec_r; *g = p->sec_g; *b = p->sec_b; break;
	default: *r = p->txt_r; *g = p->txt_g; *b = p->txt_b; break;
	}
}

static void ts_set_slot_rgb(struct fs_theme_palette *p, int slot, unsigned char r, unsigned char g, unsigned char b)
{
	switch (slot)
	{
	case 0:
		p->bg_r = r; p->bg_g = g; p->bg_b = b;
		break;
	case 1:
		p->chrome_r = r; p->chrome_g = g; p->chrome_b = b;
		break;
	case 2:
		p->panel_r = r; p->panel_g = g; p->panel_b = b;
		p->surf_r = (unsigned char)(r + 12 > 255 ? 255 : r + 12);
		p->surf_g = (unsigned char)(g + 16 > 255 ? 255 : g + 16);
		p->surf_b = (unsigned char)(b + 20 > 255 ? 255 : b + 20);
		break;
	case 3:
		p->pri_r = r; p->pri_g = g; p->pri_b = b;
		p->border_r = r; p->border_g = g; p->border_b = b;
		break;
	case 4:
		p->sec_r = r; p->sec_g = g; p->sec_b = b;
		break;
	default:
		p->txt_r = r; p->txt_g = g; p->txt_b = b;
		break;
	}
}

static int ts_save_draft_toml(
	const struct fs_theme_studio_state *st,
	const char *themes_dir,
	char *out_dir,
	size_t out_dir_sz,
	char *err,
	size_t err_sz)
{
	char dir[640], path[680];
	FILE *f;
	const struct fs_overlay_theme_entry *d;
	const struct fs_theme_palette *p;
	const char *folder;

	if (!st || !themes_dir || !themes_dir[0])
	{
		if (err && err_sz) snprintf(err, err_sz, "OverlayThemes directory not initialized.");
		return 0;
	}
	folder = st->export_folder[0] ? st->export_folder : "Custom_Studio_Theme";
	d = &st->draft;
	p = &d->palette;
	snprintf(dir, sizeof(dir), "%s\\%s", themes_dir, folder);
#ifdef _WIN32
	CreateDirectoryA(themes_dir, NULL);
	CreateDirectoryA(dir, NULL);
#endif
	if (out_dir && out_dir_sz) snprintf(out_dir, out_dir_sz, "%s", dir);
	snprintf(path, sizeof(path), "%s\\theme.toml", dir);
	f = fopen(path, "wb");
	if (!f)
	{
		if (err && err_sz) snprintf(err, err_sz, "Unable to write %s", path);
		return 0;
	}

	fprintf(f, "schema_version = 1\n\n");
	fprintf(f, "[meta]\n");
	fprintf(f, "name = "); ts_write_toml_str(f, d->name[0] ? d->name : "Custom Studio Theme"); fprintf(f, "\n");
	fprintf(f, "short_name = "); ts_write_toml_str(f, d->short_name[0] ? d->short_name : "CUSTOM"); fprintf(f, "\n");
	fprintf(f, "author = "); ts_write_toml_str(f, d->author[0] ? d->author : "FaberOnline User"); fprintf(f, "\n");
	fprintf(f, "version = "); ts_write_toml_str(f, d->version[0] ? d->version : "1.0.0"); fprintf(f, "\n");
	fprintf(f, "description = "); ts_write_toml_str(f, d->description[0] ? d->description : "Crafted in FaberOnline Live Theme Studio."); fprintf(f, "\n\n");

	fprintf(f, "[layout]\n");
	fprintf(f, "corner_radius = %.1f\n", d->corner_radius);
	fprintf(f, "panel_padding = %.1f\n", d->panel_padding > 0.0f ? d->panel_padding : 16.0f);
	fprintf(f, "tab_height = %.1f\n", d->tab_height > 0.0f ? d->tab_height : 30.0f);
	fprintf(f, "overlay_alpha = %u\n", (unsigned int)d->overlay_alpha);
	fprintf(f, "scanline_alpha = %u\n", (unsigned int)d->scanline_alpha);
	fprintf(f, "use_9slice_bitmaps = %d\n\n", d->use_9slice_bitmaps ? 1 : 0);

	fprintf(f, "[palette]\n");
	fprintf(f, "bg = \"#%02X%02X%02X\"\n", p->bg_r, p->bg_g, p->bg_b);
	fprintf(f, "chrome = \"#%02X%02X%02X\"\n", p->chrome_r, p->chrome_g, p->chrome_b);
	fprintf(f, "panel = \"#%02X%02X%02X\"\n", p->panel_r, p->panel_g, p->panel_b);
	fprintf(f, "surface = \"#%02X%02X%02X\"\n", p->surf_r, p->surf_g, p->surf_b);
	fprintf(f, "border = \"#%02X%02X%02X\"\n", p->border_r, p->border_g, p->border_b);
	fprintf(f, "primary = \"#%02X%02X%02X\"\n", p->pri_r, p->pri_g, p->pri_b);
	fprintf(f, "secondary = \"#%02X%02X%02X\"\n", p->sec_r, p->sec_g, p->sec_b);
	fprintf(f, "text = \"#%02X%02X%02X\"\n", p->txt_r, p->txt_g, p->txt_b);
	fprintf(f, "muted = \"#%02X%02X%02X\"\n", p->mut_r, p->mut_g, p->mut_b);
	fprintf(f, "accent_ok = \"#%02X%02X%02X\"\n", d->accent_ok.r, d->accent_ok.g, d->accent_ok.b);
	fprintf(f, "accent_warn = \"#%02X%02X%02X\"\n", d->accent_warn.r, d->accent_warn.g, d->accent_warn.b);
	fprintf(f, "accent_err = \"#%02X%02X%02X\"\n\n", d->accent_err.r, d->accent_err.g, d->accent_err.b);

	fprintf(f, "[strings]\n");
	fprintf(f, "title = "); ts_write_toml_str(f, d->strings.title[0] ? d->strings.title : "FABERLIVE OVERLAY"); fprintf(f, "\n");
	fprintf(f, "tab_profile = "); ts_write_toml_str(f, d->strings.tab_profile[0] ? d->strings.tab_profile : "PROFILE"); fprintf(f, "\n");
	fprintf(f, "tab_customize = "); ts_write_toml_str(f, d->strings.tab_customize[0] ? d->strings.tab_customize : "CUSTOMIZE"); fprintf(f, "\n");
	fprintf(f, "tab_friends = "); ts_write_toml_str(f, d->strings.tab_friends[0] ? d->strings.tab_friends : "FRIENDS"); fprintf(f, "\n");
	fprintf(f, "tab_packs = "); ts_write_toml_str(f, d->strings.tab_packs[0] ? d->strings.tab_packs : "ASSET PACKS"); fprintf(f, "\n");
	fprintf(f, "tab_stats = "); ts_write_toml_str(f, d->strings.tab_stats[0] ? d->strings.tab_stats : "STATS"); fprintf(f, "\n");
	fprintf(f, "tab_chat = "); ts_write_toml_str(f, d->strings.tab_chat[0] ? d->strings.tab_chat : "CHAT"); fprintf(f, "\n");
	fprintf(f, "tab_themes = "); ts_write_toml_str(f, d->strings.tab_themes[0] ? d->strings.tab_themes : "THEMES"); fprintf(f, "\n");
	fprintf(f, "close_btn = "); ts_write_toml_str(f, d->strings.close_btn[0] ? d->strings.close_btn : "CLOSE"); fprintf(f, "\n");
	fprintf(f, "guide_btn = "); ts_write_toml_str(f, d->strings.guide_btn[0] ? d->strings.guide_btn : "WEB GUIDE [F1]"); fprintf(f, "\n");

	fclose(f);
	return 1;
}

void fs_theme_studio_sync_from_active(struct fs_theme_studio_state *st, const struct fs_overlay_theme_mgr *ov_themes)
{
	const struct fs_overlay_theme_entry *act;
	if (!st) return;
	act = ov_themes ? fs_overlay_theme_active(ov_themes) : NULL;
	if (act)
	{
		st->draft = *act;
		if (ts_is_stock_folder(act->folder))
		{
			snprintf(st->export_folder, sizeof(st->export_folder), "Custom_Studio_Theme");
			snprintf(st->draft.name, sizeof(st->draft.name), "%s Studio", act->name);
			snprintf(st->draft.short_name, sizeof(st->draft.short_name), "CUSTOM");
		}
		else
		{
			snprintf(st->export_folder, sizeof(st->export_folder), "%s", act->folder);
		}
	}
	else
	{
		memset(&st->draft, 0, sizeof(st->draft));
		snprintf(st->export_folder, sizeof(st->export_folder), "Custom_Studio_Theme");
		snprintf(st->draft.name, sizeof(st->draft.name), "Custom Studio Theme");
		snprintf(st->draft.short_name, sizeof(st->draft.short_name), "CUSTOM");
		snprintf(st->draft.author, sizeof(st->draft.author), "FaberOnline User");
		snprintf(st->draft.version, sizeof(st->draft.version), "1.0.0");
		st->draft.schema_version = 1;
		st->draft.corner_radius = 12.0f;
		st->draft.panel_padding = 16.0f;
		st->draft.tab_height = 30.0f;
		st->draft.overlay_alpha = 238;
		st->draft.scanline_alpha = 18;
		st->draft.use_9slice_bitmaps = 1;
		st->draft.palette = *fs_art_theme_palette_by_id(FS_THEME_HALO_CE);
		st->draft.accent_ok = (struct fs_ov_rgba){ 34, 197, 94, 255 };
		st->draft.accent_warn = (struct fs_ov_rgba){ 245, 166, 35, 255 };
		st->draft.accent_err = (struct fs_ov_rgba){ 239, 68, 68, 255 };
		snprintf(st->draft.strings.title, sizeof(st->draft.strings.title), "FABERLIVE OVERLAY");
	}
	st->draft.palette.name = st->draft.name;
	st->draft.palette.short_name = st->draft.short_name;
	st->initialized = 1;
}

void fs_theme_studio_init(struct fs_theme_studio_state *st, const struct fs_overlay_theme_mgr *ov_themes)
{
	if (!st) return;
	memset(st, 0, sizeof(*st));
	st->selected_color_slot = 3; /* primary accent by default */
	fs_theme_studio_sync_from_active(st, ov_themes);
}

static void ts_draw_slider_row(
	struct fs_art_ctx *art,
	const struct fs_theme_palette *T,
	float x, float y, float w,
	const char *label, const char *val_str,
	float t01, float s, float mx, float my)
{
	float tr_y = y + 20.0f * s;
	float tr_h = 12.0f * s;
	int hov = ts_pt_in(mx, my, x, tr_y - 4.0f * s, w, tr_h + 8.0f * s);
	if (t01 < 0.0f) t01 = 0.0f;
	if (t01 > 1.0f) t01 = 1.0f;
	fs_art_draw_text(art, FS_FONT_BOLD, label, x, y, ts_px(10.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, w - 80.0f * s);
	fs_art_draw_text(art, FS_FONT_BOLD, val_str, x + w - 72.0f * s, y, ts_px(10.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, 72.0f * s);
	fs_art_draw_rounded_box(art, x, tr_y, w, tr_h, 6.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 240);
	fs_art_draw_rounded_outline(art, x, tr_y, w, tr_h, 6.0f * s, hov ? T->pri_r : T->border_r, hov ? T->pri_g : T->border_g, hov ? T->pri_b : T->border_b, 210);
	if (t01 > 0.02f)
		fs_art_draw_rounded_box(art, x + 2.0f * s, tr_y + 2.0f * s, (w - 4.0f * s) * t01, tr_h - 4.0f * s, 4.0f * s, T->pri_r, T->pri_g, T->pri_b, 225);
	fs_art_draw_rounded_box(art, x + (w - 10.0f * s) * t01, tr_y - 2.0f * s, 10.0f * s, tr_h + 4.0f * s, 4.0f * s, 255, 255, 255, 240);
}

void fs_theme_studio_render(
	struct fs_art_ctx *art,
	const struct fs_theme_studio_state *st,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 720.0f;
	float lw, rx, rw;
	static const char *const k_slot_names[6] = { "BG", "CHROME", "PANEL", "PRIMARY", "SECOND", "TEXT" };
	int i;

	if (s < 0.78f) s = 0.78f;
	if (s > 1.15f) s = 1.15f;
	if (!st) return;

	lw = floorf((w - 12.0f * s) * 0.46f);
	rx = x + lw + 12.0f * s;
	rw = w - lw - 12.0f * s;

	/* Left Editor Controls Panel */
	fs_art_draw_ce_panel(art, x, y, lw, h, 12.0f * s, 240, 1, 1);
	fs_art_draw_text(art, FS_FONT_HALO, "LIVE THEME STUDIO",
		x + 14.0f * s, y + 13.0f * s, ts_px(13.5f, s), T->pri_r, T->pri_g, T->pri_b, 255, lw - 134.0f * s);
	fs_art_pill_button(art, x + lw - 114.0f * s, y + 10.0f * s, 102.0f * s, 24.0f * s, "LOAD ACTIVE",
		ts_pt_in(mx, my, x + lw - 114.0f * s, y + 10.0f * s, 102.0f * s, 24.0f * s), 0, T->sec_r, T->sec_g, T->sec_b, ts_px(9.0f, s));

	{
		char fbadge[96];
		snprintf(fbadge, sizeof(fbadge), "FOLDER: Suite\\OverlayThemes\\%s\\", st->export_folder);
		fs_art_draw_text(art, FS_FONT_REGULAR, fbadge,
			x + 14.0f * s, y + 38.0f * s, ts_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, lw - 28.0f * s);
	}

	/* 6 Editable Palette Slot Swatches */
	{
		float sw_y = y + 60.0f * s;
		float sw_w = floorf((lw - 28.0f * s - 10.0f * s) / 3.0f);
		float sw_h = 34.0f * s;
		for (i = 0; i < 6; i++)
		{
			int col = i % 3, row = i / 3;
			float sx = x + 14.0f * s + (float)col * (sw_w + 5.0f * s);
			float sy = sw_y + (float)row * (sw_h + 5.0f * s);
			unsigned char r, g, b;
			int sel = (st->selected_color_slot == i);
			int hov = ts_pt_in(mx, my, sx, sy, sw_w, sw_h);
			char hex[16];
			ts_get_slot_rgb(&st->draft.palette, i, &r, &g, &b);
			fs_art_draw_glass_panel(art, sx, sy, sw_w, sw_h, 7.0f * s,
				T->panel_r, T->panel_g, T->panel_b, 236,
				sel ? 245 : (hov ? T->pri_r : T->border_r),
				sel ? 184 : (hov ? T->pri_g : T->border_g),
				sel ? 61  : (hov ? T->pri_b : T->border_b), sel ? 255 : 175, sel);
			fs_art_draw_rounded_box(art, sx + 5.0f * s, sy + 6.0f * s, 20.0f * s, sw_h - 12.0f * s, 4.0f * s, r, g, b, 255);
			fs_art_draw_rounded_outline(art, sx + 5.0f * s, sy + 6.0f * s, 20.0f * s, sw_h - 12.0f * s, 4.0f * s, 255, 255, 255, 110);
			fs_art_draw_text(art, FS_FONT_BOLD, k_slot_names[i], sx + 30.0f * s, sy + 5.0f * s, ts_px(8.8f, s), T->txt_r, T->txt_g, T->txt_b, 255, sw_w - 34.0f * s);
			snprintf(hex, sizeof(hex), "#%02X%02X%02X", r, g, b);
			fs_art_draw_text(art, FS_FONT_REGULAR, hex, sx + 30.0f * s, sy + 18.0f * s, ts_px(8.0f, s), T->mut_r, T->mut_g, T->mut_b, 240, sw_w - 34.0f * s);
		}
	}

	/* 12-Color Halo Tactical Palette Strip */
	{
		float py = y + 148.0f * s;
		float pw = floorf((lw - 28.0f * s - 5.0f * 4.0f * s) / 6.0f);
		float ph = 24.0f * s;
		fs_art_draw_text(art, FS_FONT_BOLD, "PICK COLOR FOR SELECTED SLOT:",
			x + 14.0f * s, y + 134.0f * s, ts_px(9.2f, s), T->sec_r, T->sec_g, T->sec_b, 255, lw - 28.0f * s);
		for (i = 0; i < 12; i++)
		{
			int col = i % 6, row = i / 6;
			float sx = x + 14.0f * s + (float)col * (pw + 4.0f * s);
			float sy = py + (float)row * (ph + 4.0f * s);
			int hov = ts_pt_in(mx, my, sx, sy, pw, ph);
			fs_art_draw_rounded_box(art, sx, sy, pw, ph, 5.0f * s, k_halo_swatches[i].r, k_halo_swatches[i].g, k_halo_swatches[i].b, 255);
			fs_art_draw_rounded_outline(art, sx, sy, pw, ph, 5.0f * s, 255, 255, 255, hov ? 245 : 95);
		}
	}

	/* Layout Sliders */
	{
		float sly = y + 210.0f * s;
		char v1[24], v2[24], v3[24];
		snprintf(v1, sizeof(v1), "%.0f px", st->draft.corner_radius);
		snprintf(v2, sizeof(v2), "%u%%", (unsigned int)((st->draft.overlay_alpha * 100U) / 255U));
		snprintf(v3, sizeof(v3), "%u", (unsigned int)st->draft.scanline_alpha);
		ts_draw_slider_row(art, T, x + 14.0f * s, sly, lw - 28.0f * s, "CORNER RADIUS", v1, st->draft.corner_radius / 24.0f, s, mx, my);
		ts_draw_slider_row(art, T, x + 14.0f * s, sly + 44.0f * s, lw - 28.0f * s, "OVERLAY OPACITY", v2, (float)(st->draft.overlay_alpha - 120) / 135.0f, s, mx, my);
		ts_draw_slider_row(art, T, x + 14.0f * s, sly + 88.0f * s, lw - 28.0f * s, "SCANLINE INTENSITY", v3, (float)st->draft.scanline_alpha / 48.0f, s, mx, my);

		fs_art_pill_button(art, x + 14.0f * s, sly + 134.0f * s, lw - 28.0f * s, 26.0f * s,
			st->draft.use_9slice_bitmaps ? "9-SLICE BITMAP FRAMES: ENABLED" : "9-SLICE BITMAP FRAMES: GLASS ONLY",
			ts_pt_in(mx, my, x + 14.0f * s, sly + 134.0f * s, lw - 28.0f * s, 26.0f * s),
			st->draft.use_9slice_bitmaps, 56, 189, 248, ts_px(9.5f, s));
	}

	if (st->status_msg[0])
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, st->status_msg,
			x + 14.0f * s, y + h - 72.0f * s, ts_px(9.2f, s),
			st->status_ok ? 52 : 245, st->status_ok ? 211 : 166, st->status_ok ? 153 : 35, 255, lw - 28.0f * s);
	}

	{
		float bw = floorf((lw - 34.0f * s) * 0.5f);
		float by = y + h - 46.0f * s;
		fs_art_button(art, x + 14.0f * s, by, bw, 34.0f * s, "SAVE & APPLY",
			ts_pt_in(mx, my, x + 14.0f * s, by, bw, 34.0f * s), 1, 34, 197, 94, ts_px(10.5f, s));
		fs_art_pill_button(art, x + 20.0f * s + bw, by, bw, 34.0f * s, "EXPORT .ZIP",
			ts_pt_in(mx, my, x + 20.0f * s + bw, by, bw, 34.0f * s), 0, 79, 209, 197, ts_px(10.5f, s));
	}

	/* Right Live WYSIWYG [Alt+F1] In-Game Overlay Preview */
	{
		const struct fs_theme_palette *DP = &st->draft.palette;
		float rad = st->draft.corner_radius * 0.85f * s;
		float ov_x = rx + 18.0f * s, ov_y = y + 48.0f * s, ov_w = rw - 36.0f * s, ov_h = h - 76.0f * s;
		unsigned char oa = st->draft.overlay_alpha;
		unsigned char pa = (unsigned char)(oa > 14 ? oa - 14 : oa);
		float tx = ov_x + 14.0f * s;

		fs_art_draw_glass_panel(art, rx, y, rw, h, 12.0f * s, 4, 10, 20, 240, T->border_r, T->border_g, T->border_b, 190, 0);
		if (art->card_art[0])
			fs_art_draw_cover_texture(art, art->card_art[0], rx + 2.0f, y + 2.0f, rw - 4.0f, h - 4.0f, 11.0f * s, 255, 255, 255, 72);
		fs_art_draw_text(art, FS_FONT_BOLD, "LIVE [Alt+F1] IN-GAME OVERLAY PREVIEW",
			rx + 16.0f * s, y + 14.0f * s, ts_px(11.0f, s), T->sec_r, T->sec_g, T->sec_b, 255, rw - 32.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, "Simulated game viewport translucency & live theme.toml rendering",
			rx + 16.0f * s, y + 30.0f * s, ts_px(9.2f, s), T->mut_r, T->mut_g, T->mut_b, 235, rw - 32.0f * s);

		/* Overlay Frame using Draft Colors, Radius & Alpha */
		fs_art_draw_rounded_box(art, ov_x, ov_y, ov_w, ov_h, rad, DP->bg_r, DP->bg_g, DP->bg_b, oa);
		if (st->draft.scanline_alpha > 0)
			fs_art_draw_rounded_scanlines(art, ov_x + 1.5f, ov_y + 1.5f, ov_w - 3.0f, ov_h - 3.0f,
				rad > 1.5f ? rad - 1.5f : rad, 3.0f, (unsigned char)(st->draft.scanline_alpha * 5));
		fs_art_draw_rounded_outline(art, ov_x, ov_y, ov_w, ov_h, rad, DP->pri_r, DP->pri_g, DP->pri_b, 235);
		fs_art_draw_ce_brackets(art, ov_x + 5.0f * s, ov_y + 5.0f * s, ov_w - 10.0f * s, ov_h - 10.0f * s, 14.0f * s, 2.0f * s, DP->sec_r, DP->sec_g, DP->sec_b, 210);

		/* Overlay Header Bar */
		fs_art_draw_rounded_box(art, ov_x + 8.0f * s, ov_y + 8.0f * s, ov_w - 16.0f * s, 34.0f * s, rad * 0.6f, DP->chrome_r, DP->chrome_g, DP->chrome_b, oa);
		fs_art_draw_text(art, FS_FONT_HALO, st->draft.strings.title[0] ? st->draft.strings.title : "FABERLIVE OVERLAY",
			ov_x + 18.0f * s, ov_y + 16.0f * s, ts_px(13.0f, s), DP->txt_r, DP->txt_g, DP->txt_b, 255, ov_w - 160.0f * s);
		fs_art_draw_pill(art, ov_x + ov_w - 94.0f * s, ov_y + 13.0f * s, 76.0f * s, 22.0f * s, "CLOSE [ESC]",
			DP->panel_r, DP->panel_g, DP->panel_b, pa, DP->pri_r, DP->pri_g, DP->pri_b, 210, DP->sec_r, DP->sec_g, DP->sec_b, 1, ts_px(8.5f, s));

		/* Overlay Tab Strip */
		{
			static const char *const k_ov_tabs[5] = { "PROFILE", "CUSTOMIZE", "FRIENDS", "PACKS", "THEMES" };
			float tw = floorf((ov_w - 28.0f * s - 20.0f * s) / 5.0f);
			for (i = 0; i < 5; i++)
			{
				float bx = tx + (float)i * (tw + 5.0f * s);
				fs_art_draw_pill(art, bx, ov_y + 50.0f * s, tw, 24.0f * s, k_ov_tabs[i],
					i == 0 ? DP->pri_r : DP->chrome_r, i == 0 ? DP->pri_g : DP->chrome_g, i == 0 ? DP->pri_b : DP->chrome_b,
					i == 0 ? 235 : pa,
					DP->pri_r, DP->pri_g, DP->pri_b, i == 0 ? 255 : 150,
					i == 0 ? 10 : DP->txt_r, i == 0 ? 18 : DP->txt_g, i == 0 ? 32 : DP->txt_b, 1, ts_px(8.5f, s));
			}
		}

		/* Overlay Sample Spartan Nameplate Card */
		{
			float cy = ov_y + 84.0f * s, ch = 82.0f * s;
			fs_art_draw_rounded_box(art, tx, cy, ov_w - 28.0f * s, ch, rad * 0.7f, DP->panel_r, DP->panel_g, DP->panel_b, pa);
			fs_art_draw_rounded_outline(art, tx, cy, ov_w - 28.0f * s, ch, rad * 0.7f, DP->sec_r, DP->sec_g, DP->sec_b, 195);
			fs_art_draw_rounded_box(art, tx + 10.0f * s, cy + 12.0f * s, 54.0f * s, 54.0f * s, rad * 0.5f, DP->pri_r, DP->pri_g, DP->pri_b, 190);
			fs_art_draw_text(art, FS_FONT_HALO, "Spartan-117", tx + 74.0f * s, cy + 16.0f * s, ts_px(15.0f, s), DP->txt_r, DP->txt_g, DP->txt_b, 255, ov_w - 120.0f * s);
			fs_art_draw_text(art, FS_FONT_REGULAR, "Playing Blood Gulch  |  Tour 2 Rank 18", tx + 74.0f * s, cy + 40.0f * s, ts_px(10.0f, s), DP->sec_r, DP->sec_g, DP->sec_b, 255, ov_w - 120.0f * s);
			fs_art_draw_visor_bar(art, tx + 74.0f * s, cy + 60.0f * s, (ov_w - 124.0f * s) * 0.68f, 6.0f * s, DP->pri_r, DP->pri_g, DP->pri_b, 235);
		}

		/* Overlay Sample Roster Rows */
		{
			float fy = ov_y + 176.0f * s;
			const char *k_fr[3] = { "Chief_117  |  FaberCE (Blood Gulch)", "NobleSix  |  OpenForge (Hang Em High)", "Cortana_AI  |  SPV3.4 (Truth & Rec)" };
			for (i = 0; i < 3; i++)
			{
				float ry = fy + (float)i * 36.0f * s;
				if (ry + 30.0f * s > ov_y + ov_h - 32.0f * s) break;
				fs_art_draw_rounded_box(art, tx, ry, ov_w - 28.0f * s, 30.0f * s, rad * 0.5f, DP->surf_r, DP->surf_g, DP->surf_b, pa);
				fs_art_draw_rounded_box(art, tx + 8.0f * s, ry + 10.0f * s, 10.0f * s, 10.0f * s, 5.0f * s, 52, 211, 153, 255);
				fs_art_draw_text(art, FS_FONT_REGULAR, k_fr[i], tx + 26.0f * s, ry + 8.0f * s, ts_px(9.8f, s), DP->txt_r, DP->txt_g, DP->txt_b, 250, ov_w - 64.0f * s);
			}
		}

		/* Overlay Footer */
		fs_art_draw_text(art, FS_FONT_REGULAR, st->draft.name[0] ? st->draft.name : "Custom Studio Theme",
			ov_x + 14.0f * s, ov_y + ov_h - 24.0f * s, ts_px(9.2f, s), DP->sec_r, DP->sec_g, DP->sec_b, 240, ov_w - 28.0f * s);
	}
}

int fs_theme_studio_handle_click(
	struct fs_theme_studio_state *st,
	struct fs_overlay_theme_mgr *ov_themes,
	struct fs_config *cfg,
	const char *toml_path,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz)
{
	float s = w / 720.0f;
	float lw, sly;
	int i;

	if (s < 0.78f) s = 0.78f;
	if (s > 1.15f) s = 1.15f;
	if (!st) return FS_TS_ACT_NONE;
	if (out_toast && toast_sz) out_toast[0] = '\0';
	lw = floorf((w - 12.0f * s) * 0.46f);

	if (ts_pt_in(mx, my, x + lw - 114.0f * s, y + 10.0f * s, 102.0f * s, 24.0f * s))
	{
		fs_theme_studio_sync_from_active(st, ov_themes);
		snprintf(st->status_msg, sizeof(st->status_msg), "Reloaded values from active overlay theme.");
		st->status_ok = 1;
		return FS_TS_ACT_NONE;
	}

	/* 6 Slot Swatches */
	{
		float sw_y = y + 60.0f * s;
		float sw_w = floorf((lw - 28.0f * s - 10.0f * s) / 3.0f);
		float sw_h = 34.0f * s;
		for (i = 0; i < 6; i++)
		{
			int col = i % 3, row = i / 3;
			float sx = x + 14.0f * s + (float)col * (sw_w + 5.0f * s);
			float sy = sw_y + (float)row * (sw_h + 5.0f * s);
			if (ts_pt_in(mx, my, sx, sy, sw_w, sw_h))
			{
				st->selected_color_slot = i;
				return FS_TS_ACT_NONE;
			}
		}
	}

	/* 12-Color Halo Swatch Grid */
	{
		float py = y + 148.0f * s;
		float pw = floorf((lw - 28.0f * s - 5.0f * 4.0f * s) / 6.0f);
		float ph = 24.0f * s;
		for (i = 0; i < 12; i++)
		{
			int col = i % 6, row = i / 6;
			float sx = x + 14.0f * s + (float)col * (pw + 4.0f * s);
			float sy = py + (float)row * (ph + 4.0f * s);
			if (ts_pt_in(mx, my, sx, sy, pw, ph))
			{
				ts_set_slot_rgb(&st->draft.palette, st->selected_color_slot,
					k_halo_swatches[i].r, k_halo_swatches[i].g, k_halo_swatches[i].b);
				snprintf(st->status_msg, sizeof(st->status_msg), "Applied %s to slot.", k_halo_swatches[i].name);
				st->status_ok = 1;
				return FS_TS_ACT_NONE;
			}
		}
	}

	/* Sliders & 9-slice Toggle */
	sly = y + 210.0f * s;
	if (ts_pt_in(mx, my, x + 14.0f * s, sly + 14.0f * s, lw - 28.0f * s, 24.0f * s))
	{
		float t = (mx - (x + 14.0f * s)) / (lw - 28.0f * s);
		if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
		st->draft.corner_radius = floorf(t * 24.0f + 0.5f);
		return FS_TS_ACT_NONE;
	}
	if (ts_pt_in(mx, my, x + 14.0f * s, sly + 58.0f * s, lw - 28.0f * s, 24.0f * s))
	{
		float t = (mx - (x + 14.0f * s)) / (lw - 28.0f * s);
		int oa;
		if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
		oa = 120 + (int)floorf(t * 135.0f + 0.5f);
		if (oa > 255) oa = 255;
		st->draft.overlay_alpha = (unsigned char)oa;
		return FS_TS_ACT_NONE;
	}
	if (ts_pt_in(mx, my, x + 14.0f * s, sly + 102.0f * s, lw - 28.0f * s, 24.0f * s))
	{
		float t = (mx - (x + 14.0f * s)) / (lw - 28.0f * s);
		int sa;
		if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
		sa = (int)floorf(t * 48.0f + 0.5f);
		if (sa > 48) sa = 48;
		st->draft.scanline_alpha = (unsigned char)sa;
		return FS_TS_ACT_NONE;
	}
	if (ts_pt_in(mx, my, x + 14.0f * s, sly + 134.0f * s, lw - 28.0f * s, 26.0f * s))
	{
		st->draft.use_9slice_bitmaps ^= 1;
		return FS_TS_ACT_NONE;
	}

	/* Save & Apply / Export .ZIP */
	{
		float bw = floorf((lw - 34.0f * s) * 0.5f);
		float by = y + h - 46.0f * s;
		if (ts_pt_in(mx, my, x + 14.0f * s, by, bw, 34.0f * s))
		{
			char dir[640], err[192] = "";
			if (!ov_themes) return FS_TS_ACT_NONE;
			if (!ts_save_draft_toml(st, ov_themes->themes_dir, dir, sizeof(dir), err, sizeof(err)))
			{
				snprintf(st->status_msg, sizeof(st->status_msg), "%s", err[0] ? err : "Save failed.");
				st->status_ok = 0;
				return FS_TS_ACT_TOAST;
			}
			fs_overlay_theme_rescan(ov_themes, st->export_folder);
			fs_overlay_theme_select_by_folder(ov_themes, st->export_folder);
			if (cfg)
			{
				snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "%s", st->export_folder);
				if (toml_path && toml_path[0])
					fs_config_save(cfg, toml_path);
			}
			snprintf(st->status_msg, sizeof(st->status_msg), "Saved & applied %s!", st->export_folder);
			st->status_ok = 1;
			if (out_toast && toast_sz)
				snprintf(out_toast, toast_sz, "Saved & applied Overlay Theme: %s", st->export_folder);
			return FS_TS_ACT_SAVED_APPLIED;
		}
		if (ts_pt_in(mx, my, x + 20.0f * s + bw, by, bw, 34.0f * s))
		{
			char dir[640], out_zip[680], err[192] = "";
			if (!ov_themes) return FS_TS_ACT_NONE;
			if (!ts_save_draft_toml(st, ov_themes->themes_dir, dir, sizeof(dir), err, sizeof(err)))
			{
				snprintf(st->status_msg, sizeof(st->status_msg), "%s", err);
				st->status_ok = 0;
				return FS_TS_ACT_TOAST;
			}
			snprintf(out_zip, sizeof(out_zip), "%s\\%s.zip", ov_themes->themes_dir, st->export_folder);
			if (!fs_overlay_theme_export_zip(dir, out_zip, st->last_sha256, sizeof(st->last_sha256), &st->last_zip_size, err, sizeof(err)))
			{
				snprintf(st->status_msg, sizeof(st->status_msg), "%s", err[0] ? err : "ZIP export failed.");
				st->status_ok = 0;
				if (out_toast && toast_sz) snprintf(out_toast, toast_sz, "%s", st->status_msg);
				return FS_TS_ACT_TOAST;
			}
			snprintf(st->last_zip_path, sizeof(st->last_zip_path), "%s", out_zip);
			snprintf(st->status_msg, sizeof(st->status_msg), "Exported .ZIP (%llu B | %.12s...)",
				(unsigned long long)st->last_zip_size, st->last_sha256);
			st->status_ok = 1;
			if (out_toast && toast_sz)
				snprintf(out_toast, toast_sz, "Exported %s.zip (%llu B) — ready for SUBMIT THEME!",
					st->export_folder, (unsigned long long)st->last_zip_size);
			return FS_TS_ACT_EXPORTED_ZIP;
		}
	}

	return FS_TS_ACT_NONE;
}
