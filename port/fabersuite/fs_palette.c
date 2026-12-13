#include "fs_palette.h"
#include "fs_map_vault.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int pal_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int pal_px(float pt, float s)
{
	int v = (int)floorf(pt * s + 0.5f);
	return v < 9 ? 9 : v;
}

static int pal_icase_contains(const char *haystack, const char *needle)
{
	size_t nlen, hlen, i, j;
	if (!needle || !needle[0]) return 1;
	if (!haystack || !haystack[0]) return 0;
	nlen = strlen(needle);
	hlen = strlen(haystack);
	if (nlen > hlen) return 0;
	for (i = 0; i + nlen <= hlen; i++)
	{
		int ok = 1;
		for (j = 0; j < nlen; j++)
		{
			if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j]))
			{
				ok = 0;
				break;
			}
		}
		if (ok) return 1;
	}
	return 0;
}

static void pal_add_item(
	struct fs_palette_state *pal,
	int kind, int idx,
	const char *badge, const char *title, const char *tag,
	unsigned char r, unsigned char g, unsigned char b)
{
	struct fs_palette_item *it;
	if (!pal || pal->count >= FS_PALETTE_MAX_ITEMS) return;
	if (pal->query[0] && !pal_icase_contains(title, pal->query) && !pal_icase_contains(badge, pal->query))
		return;
	it = &pal->items[pal->count++];
	memset(it, 0, sizeof(*it));
	it->kind = kind;
	it->idx = idx;
	snprintf(it->badge, sizeof(it->badge), "%s", badge ? badge : "CMD");
	snprintf(it->title, sizeof(it->title), "%s", title ? title : "");
	snprintf(it->tag, sizeof(it->tag), "%s", tag ? tag : "");
	it->r = r; it->g = g; it->b = b;
}

void fs_palette_open(struct fs_palette_state *pal)
{
	if (!pal) return;
	pal->open = 1;
	pal->query[0] = '\0';
	pal->selected_idx = 0;
}

void fs_palette_close(struct fs_palette_state *pal)
{
	if (!pal) return;
	pal->open = 0;
	pal->query[0] = '\0';
}

void fs_palette_rebuild(
	struct fs_palette_state *pal,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_social_v4_state *v4,
	const struct fs_loadout_mgr *loadouts,
	const struct fs_faberlive_state *live,
	const struct fs_map_vault_state *vault_opt)
{
	int i;
	if (!pal) return;
	pal->count = 0;

	/* 1. Editions */
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		const struct fs_edition_desc *ed = fs_editions_get(i);
		int ready = (rt && rt[i].exe_present && rt[i].data_ready);
		char title[128];
		if (!ed) continue;
		snprintf(title, sizeof(title), "Launch %s  (%s)", ed->title, ed->subtitle);
		pal_add_item(pal, FS_PAL_EDITION, i, "GAME", title, ready ? "ENTER TO BOOT" : "SETUP", 52, 211, 153);
	}

	/* 1b. Game Maps from Vault */
	if (vault_opt && vault_opt->count > 0)
	{
		int added_maps = 0;
		for (i = 0; i < vault_opt->count && added_maps < 16; i++)
		{
			const struct fs_map_entry *me = &vault_opt->items[i];
			char title[128];
			int prev_n = pal->count;
			snprintf(title, sizeof(title), "Play Map: %s  (%s | %s)",
				me->scenario_name, me->scenario_type == 0 ? "Campaign" : "Multiplayer", me->folder_tag);
			pal_add_item(pal, FS_PAL_MAP, i, "MAP", title,
				me->is_custom_edition ? "CE .MAP" : "LAUNCH MAP", 56, 189, 248);
			if (pal->count > prev_n) added_maps++;
		}
	}

	/* 2. Live Lobbies */
	if (v4)
	{
		for (i = 0; i < v4->lobby_count && i < 12; i++)
		{
			const struct fs_lobby_entry *lb = &v4->lobbies[i];
			char title[128];
			snprintf(title, sizeof(title), "Join %s — %s (%d/%d)", lb->title, lb->map_name, lb->players, lb->max_players);
			pal_add_item(pal, FS_PAL_LOBBY, i, "LOBBY", title,
				lb->required_pack_count > 0 ? "AUTO-SYNC" : "JOIN MATCH", 74, 192, 255);
		}
	}

	/* 3. Mod Loadouts */
	if (loadouts)
	{
		for (i = 0; i < loadouts->count; i++)
		{
			char title[128];
			snprintf(title, sizeof(title), "Switch Mod Loadout -> %s", loadouts->items[i].name);
			pal_add_item(pal, FS_PAL_LOADOUT, i, "LOADOUT", title,
				(i == loadouts->active_idx) ? "ACTIVE" : "PRESET", 245, 166, 35);
		}
	}

	/* 4. Online Friends */
	if (live)
	{
		for (i = 0; i < live->friend_count && i < 12; i++)
		{
			const struct fs_friend_entry *fe = &live->friends[i];
			char title[128];
			if (!fe->online) continue;
			snprintf(title, sizeof(title), "Join %s (%s)", fe->gamertag,
				fe->game_detail[0] ? fe->game_detail : (fe->active_game[0] ? fe->active_game : "Online"));
			pal_add_item(pal, FS_PAL_FRIEND, i, "SPARTAN", title, "ONLINE FRIEND", 167, 139, 250);
		}
	}

	/* 5. Hub Quick Commands */
	pal_add_item(pal, FS_PAL_CMD, FS_PAL_CMD_DOWNLOADS, "CMD", "Open Downloads & Self-Updater Drawer", "DRAWER", 56, 189, 248);
	pal_add_item(pal, FS_PAL_CMD, FS_PAL_CMD_HEALTH, "CMD", "Open System Health & Settings Diagnostics", "SETTINGS", 56, 189, 248);
	pal_add_item(pal, FS_PAL_CMD, FS_PAL_CMD_HOST, "CMD", "Host a New Custom Lobby on HaloStats.cc", "03 LOBBIES", 52, 211, 153);
	pal_add_item(pal, FS_PAL_CMD, FS_PAL_CMD_FIRETEAM, "CMD", "Toggle Fireteam Dock / Squad Rail", "[F2]", 52, 211, 153);
	pal_add_item(pal, FS_PAL_CMD, FS_PAL_CMD_THEME, "CMD", "Cycle [Alt+F1] In-Game Overlay Theme", "[T]", 166, 234, 255);

	if (pal->selected_idx >= pal->count)
		pal->selected_idx = pal->count > 0 ? (pal->count - 1) : 0;
	if (pal->selected_idx < 0)
		pal->selected_idx = 0;
}

void fs_palette_handle_text(struct fs_palette_state *pal, const char *text)
{
	size_t len;
	if (!pal || !pal->open || !text) return;
	len = strlen(pal->query);
	while (*text && len + 1 < sizeof(pal->query))
	{
		unsigned char c = (unsigned char)*text++;
		if (c >= 32 && c < 127)
			pal->query[len++] = (char)c;
	}
	pal->query[len] = '\0';
	pal->selected_idx = 0;
}

void fs_palette_handle_backspace(struct fs_palette_state *pal)
{
	size_t len;
	if (!pal || !pal->open) return;
	len = strlen(pal->query);
	if (len > 0)
		pal->query[len - 1] = '\0';
	pal->selected_idx = 0;
}

void fs_palette_move_sel(struct fs_palette_state *pal, int delta)
{
	if (!pal || pal->count <= 0) return;
	pal->selected_idx += delta;
	if (pal->selected_idx < 0) pal->selected_idx = pal->count - 1;
	if (pal->selected_idx >= pal->count) pal->selected_idx = 0;
}

void fs_palette_render(
	struct fs_art_ctx *art,
	const struct fs_palette_state *pal,
	float win_w,
	float win_h,
	float s,
	float mx,
	float my)
{
	const struct fs_theme_palette *T;
	float pw, ph, px, py, box_h, ry, row_h, rgap;
	int vis, start, i;
	char qbuf[128];

	if (!art || !pal || !pal->open) return;
	T = fs_art_get_theme(art);
	pw = floorf(660.0f * s);
	if (pw > win_w - 40.0f * s) pw = win_w - 40.0f * s;
	ph = floorf(386.0f * s);
	px = floorf((win_w - pw) * 0.5f);
	py = floorf((win_h - ph) * 0.45f);
	box_h = floorf(42.0f * s);
	row_h = floorf(42.0f * s);
	rgap = floorf(6.0f * s);

	fs_art_fill_rect(art->renderer, 0.0f, 0.0f, win_w, win_h, 2, 8, 22, 138);
	fs_art_draw_glass_panel(art, px, py, pw, ph, 14.0f * s, T->chrome_r, T->chrome_g, T->chrome_b, 250, T->pri_r, T->pri_g, T->pri_b, 240, 1);
	fs_art_draw_ce_brackets(art, px + 6.0f * s, py + 6.0f * s, pw - 12.0f * s, ph - 12.0f * s, 16.0f * s, 2.0f * s, T->sec_r, T->sec_g, T->sec_b, 210);

	/* Search Input Box */
	fs_art_draw_glass_panel(art, px + 18.0f * s, py + 16.0f * s, pw - 36.0f * s, box_h, 9.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 248, T->pri_r, T->pri_g, T->pri_b, 225, 1);
	snprintf(qbuf, sizeof(qbuf), ">  %s", pal->query[0] ? pal->query : "Search editions, maps, lobbies, friends, loadouts...");
	fs_art_draw_text(art, pal->query[0] ? FS_FONT_BOLD : FS_FONT_REGULAR, qbuf,
		px + 32.0f * s, py + 26.0f * s, pal_px(13.5f, s),
		pal->query[0] ? T->txt_r : T->mut_r, pal->query[0] ? T->txt_g : T->mut_g, pal->query[0] ? T->txt_b : T->mut_b,
		255, pw - 150.0f * s);
	fs_art_pill_button(art, px + pw - 108.0f * s, py + 25.0f * s, 78.0f * s, 24.0f * s, "ESC CLOSE",
		pal_pt_in(mx, my, px + pw - 108.0f * s, py + 25.0f * s, 78.0f * s, 24.0f * s),
		0, T->border_r, T->border_g, T->border_b, pal_px(8.8f, s));

	vis = FS_PALETTE_VIS_ITEMS;
	start = 0;
	if (pal->selected_idx >= vis)
		start = pal->selected_idx - vis + 1;

	for (i = 0; i < vis && (start + i) < pal->count; i++)
	{
		const struct fs_palette_item *it = &pal->items[start + i];
		int sel = ((start + i) == pal->selected_idx);
		int hov = pal_pt_in(mx, my, px + 18.0f * s, py + 70.0f * s + (float)i * (row_h + rgap), pw - 36.0f * s, row_h);
		ry = py + 70.0f * s + (float)i * (row_h + rgap);
		fs_art_draw_glass_panel(art, px + 18.0f * s, ry, pw - 36.0f * s, row_h, 9.0f * s,
			(sel || hov) ? 16 : T->panel_r, (sel || hov) ? 62 : T->panel_g, (sel || hov) ? 118 : T->panel_b, 244,
			(sel || hov) ? it->r : T->border_r, (sel || hov) ? it->g : T->border_g, (sel || hov) ? it->b : T->border_b,
			(sel || hov) ? 245 : 140, sel);
		fs_art_draw_pill(art, px + 26.0f * s, ry + 9.0f * s, 76.0f * s, 24.0f * s, it->badge,
			T->chrome_r, T->chrome_g, T->chrome_b, 235, it->r, it->g, it->b, 220, it->r, it->g, it->b, 1, pal_px(8.8f, s));
		fs_art_draw_text(art, sel ? FS_FONT_BOLD : FS_FONT_REGULAR, it->title,
			px + 112.0f * s, ry + 13.0f * s, pal_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, pw - 264.0f * s);
		fs_art_draw_pill(art, px + pw - 134.0f * s, ry + 9.0f * s, 106.0f * s, 24.0f * s, it->tag,
			T->chrome_r, T->chrome_g, T->chrome_b, 225, it->r, it->g, it->b, 180, it->r, it->g, it->b, 1, pal_px(8.8f, s));
	}
	if (pal->count == 0)
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "No matching editions, maps, lobbies, friends, or commands.",
			px + 26.0f * s, py + 84.0f * s, pal_px(11.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw - 52.0f * s);
	}

	fs_art_draw_text(art, FS_FONT_REGULAR, "Up/Down Navigate   |   Enter Execute   |   [Ctrl+K] / [Y] Toggle Palette",
		px + 20.0f * s, py + ph - 24.0f * s, pal_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, pw - 40.0f * s);
}

int fs_palette_handle_click(
	struct fs_palette_state *pal,
	float mx, float my,
	float win_w, float win_h, float s,
	struct fs_palette_item *out_item)
{
	float pw, ph, px, py, row_h, rgap;
	int vis, start, i;

	if (!pal || !pal->open) return 0;
	pw = floorf(660.0f * s);
	if (pw > win_w - 40.0f * s) pw = win_w - 40.0f * s;
	ph = floorf(386.0f * s);
	px = floorf((win_w - pw) * 0.5f);
	py = floorf((win_h - ph) * 0.45f);
	row_h = floorf(42.0f * s);
	rgap = floorf(6.0f * s);

	if (!pal_pt_in(mx, my, px, py, pw, ph) ||
		pal_pt_in(mx, my, px + pw - 108.0f * s, py + 25.0f * s, 78.0f * s, 24.0f * s))
	{
		fs_palette_close(pal);
		return -1;
	}

	vis = FS_PALETTE_VIS_ITEMS;
	start = 0;
	if (pal->selected_idx >= vis)
		start = pal->selected_idx - vis + 1;

	for (i = 0; i < vis && (start + i) < pal->count; i++)
	{
		float ry = py + 70.0f * s + (float)i * (row_h + rgap);
		if (pal_pt_in(mx, my, px + 18.0f * s, ry, pw - 36.0f * s, row_h))
		{
			pal->selected_idx = start + i;
			if (out_item) *out_item = pal->items[start + i];
			fs_palette_close(pal);
			return 1;
		}
	}
	return 0;
}
