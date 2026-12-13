#include "fs_loadouts.h"
#include "shared_forge_packs.h"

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

static int ld_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int ld_px(float pt, float s)
{
	int v = (int)floorf(pt * s + 0.5f);
	return v < 9 ? 9 : v;
}

static void ld_trim(char *s)
{
	size_t n;
	char *p = s;
	if (!s) return;
	while (*p && isspace((unsigned char)*p)) p++;
	if (p != s) memmove(s, p, strlen(p) + 1);
	n = strlen(s);
	while (n > 0 && isspace((unsigned char)s[n - 1]))
		s[--n] = '\0';
}

static void ld_seed_defaults(struct fs_loadout_mgr *mgr)
{
	mgr->count = 0;
	mgr->active_idx = 0;

	memset(&mgr->items[0], 0, sizeof(mgr->items[0]));
	snprintf(mgr->items[0].name, sizeof(mgr->items[0].name), "Pure Vanilla");
	mgr->items[0].kind = FS_LOADOUT_VANILLA;

	memset(&mgr->items[1], 0, sizeof(mgr->items[1]));
	snprintf(mgr->items[1].name, sizeof(mgr->items[1].name), "All Installed Packs");
	mgr->items[1].kind = FS_LOADOUT_ALL;

	memset(&mgr->items[2], 0, sizeof(mgr->items[2]));
	snprintf(mgr->items[2].name, sizeof(mgr->items[2].name), "Forge Sandbox");
	mgr->items[2].kind = FS_LOADOUT_CUSTOM;

	mgr->count = 3;
}

void fs_loadouts_init(struct fs_loadout_mgr *mgr, const char *suite_root)
{
	FILE *f;
	char line[512];
	int cur = -1;

	if (!mgr) return;
	memset(mgr, 0, sizeof(*mgr));
	snprintf(mgr->suite_root, sizeof(mgr->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(mgr->file_path, sizeof(mgr->file_path), "%s\\Suite\\mod_loadouts.toml", mgr->suite_root);

	ld_seed_defaults(mgr);

	f = fopen(mgr->file_path, "r");
	if (!f)
		return;

	cur = -1;
	while (fgets(line, sizeof(line), f))
	{
		char *eq;
		ld_trim(line);
		if (!line[0] || line[0] == '#')
			continue;
		if (strncmp(line, "active_idx", 10) == 0 && (eq = strchr(line, '=')) != NULL)
		{
			mgr->active_idx = atoi(eq + 1);
			continue;
		}
		if (strcmp(line, "[[loadout]]") == 0)
		{
			if (cur < 0)
				mgr->count = 0;
			if (mgr->count < FS_MAX_LOADOUTS)
			{
				cur = mgr->count++;
				memset(&mgr->items[cur], 0, sizeof(mgr->items[cur]));
				mgr->items[cur].kind = FS_LOADOUT_CUSTOM;
			}
			else
			{
				cur = -1;
			}
			continue;
		}
		if (cur >= 0 && (eq = strchr(line, '=')) != NULL)
		{
			char key[64], val[440];
			size_t klen = (size_t)(eq - line);
			if (klen >= sizeof(key)) klen = sizeof(key) - 1;
			memcpy(key, line, klen);
			key[klen] = '\0';
			ld_trim(key);
			snprintf(val, sizeof(val), "%s", eq + 1);
			ld_trim(val);
			if (val[0] == '"' && strlen(val) >= 2)
			{
				size_t vl = strlen(val);
				if (val[vl - 1] == '"') { val[vl - 1] = '\0'; memmove(val, val + 1, vl - 1); }
			}
			if (strcmp(key, "name") == 0)
			{
				snprintf(mgr->items[cur].name, sizeof(mgr->items[cur].name), "%s", val);
			}
			else if (strcmp(key, "kind") == 0)
			{
				mgr->items[cur].kind = atoi(val);
			}
			else if (strcmp(key, "packs") == 0 && val[0])
			{
				char *tok = val;
				mgr->items[cur].pack_count = 0;
				while (tok && *tok && mgr->items[cur].pack_count < FS_LOADOUT_MAX_PACKS)
				{
					char *comma = strchr(tok, ',');
					if (comma) *comma = '\0';
					ld_trim(tok);
					if (tok[0])
					{
						snprintf(mgr->items[cur].pack_ids[mgr->items[cur].pack_count++], 48, "%s", tok);
					}
					tok = comma ? (comma + 1) : NULL;
				}
			}
		}
	}
	fclose(f);

	if (mgr->count <= 0)
		ld_seed_defaults(mgr);
	if (mgr->active_idx < 0 || mgr->active_idx >= mgr->count)
		mgr->active_idx = 0;
}

void fs_loadouts_save(const struct fs_loadout_mgr *mgr)
{
	FILE *f;
	int i, k;
	if (!mgr || !mgr->file_path[0]) return;
#ifdef _WIN32
	{
		char suite_dir[620];
		snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", mgr->suite_root);
		CreateDirectoryA(suite_dir, NULL);
	}
#endif
	f = fopen(mgr->file_path, "w");
	if (!f) return;
	fprintf(f, "# FaberOnline SharedForge Mod Loadout Presets\n");
	fprintf(f, "active_idx = %d\n\n", mgr->active_idx);
	for (i = 0; i < mgr->count; i++)
	{
		const struct fs_mod_loadout *ld = &mgr->items[i];
		fprintf(f, "[[loadout]]\n");
		fprintf(f, "name = \"%s\"\n", ld->name);
		fprintf(f, "kind = %d\n", ld->kind);
		fprintf(f, "packs = \"");
		for (k = 0; k < ld->pack_count; k++)
			fprintf(f, "%s%s", k > 0 ? "," : "", ld->pack_ids[k]);
		fprintf(f, "\"\n\n");
	}
	fclose(f);
}

static int ld_pack_in_list(const struct fs_mod_loadout *ld, const char *pack_id)
{
	int k;
	if (!ld || !pack_id || !pack_id[0]) return 0;
	for (k = 0; k < ld->pack_count; k++)
	{
		if (_stricmp(ld->pack_ids[k], pack_id) == 0)
			return 1;
	}
	return 0;
}

int fs_loadouts_apply(struct fs_loadout_mgr *mgr, int idx, char *out_toast, size_t toast_sz)
{
	const struct fs_mod_loadout *ld;
	int cnt, i, enabled_cnt = 0;

	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!mgr || idx < 0 || idx >= mgr->count) return 0;
	mgr->active_idx = idx;
	ld = &mgr->items[idx];

	shared_forge_packs_scan(1);
	cnt = shared_forge_packs_count();
	for (i = 0; i < cnt; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		int want = 0;
		if (!pi || !pi->active) continue;
		if (ld->kind == FS_LOADOUT_VANILLA)
			want = 0;
		else if (ld->kind == FS_LOADOUT_ALL)
			want = 1;
		else
			want = ld_pack_in_list(ld, pi->id);
		if ((pi->enabled ? 1 : 0) != want)
			shared_forge_packs_toggle_enabled(i);
		if (want)
			enabled_cnt++;
	}
	fs_loadouts_save(mgr);
	if (out_toast && toast_sz > 0)
		snprintf(out_toast, toast_sz, "Applied Loadout: %s (%d pack%s active).",
			ld->name, enabled_cnt, enabled_cnt == 1 ? "" : "s");
	return 1;
}

int fs_loadouts_snapshot_current(struct fs_loadout_mgr *mgr, const char *name_opt, char *out_toast, size_t toast_sz)
{
	struct fs_mod_loadout *ld;
	int cnt, i;
	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!mgr) return 0;
	if (mgr->count >= FS_MAX_LOADOUTS)
	{
		if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Maximum of %d mod loadouts reached.", FS_MAX_LOADOUTS);
		return 0;
	}

	shared_forge_packs_scan(1);
	cnt = shared_forge_packs_count();
	ld = &mgr->items[mgr->count];
	memset(ld, 0, sizeof(*ld));
	ld->kind = FS_LOADOUT_CUSTOM;
	if (name_opt && name_opt[0])
		snprintf(ld->name, sizeof(ld->name), "%s", name_opt);
	else
		snprintf(ld->name, sizeof(ld->name), "Custom Preset #%d", mgr->count - 1);

	for (i = 0; i < cnt && ld->pack_count < FS_LOADOUT_MAX_PACKS; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		if (pi && pi->active && pi->enabled && pi->id[0])
			snprintf(ld->pack_ids[ld->pack_count++], 48, "%s", pi->id);
	}
	mgr->active_idx = mgr->count++;
	fs_loadouts_save(mgr);
	if (out_toast && toast_sz > 0)
		snprintf(out_toast, toast_sz, "Saved preset '%s' (%d active pack%s).",
			ld->name, ld->pack_count, ld->pack_count == 1 ? "" : "s");
	return 1;
}

int fs_loadouts_delete_custom(struct fs_loadout_mgr *mgr, int idx)
{
	int i;
	if (!mgr || idx < 2 || idx >= mgr->count)
		return 0;
	for (i = idx; i + 1 < mgr->count; i++)
		mgr->items[i] = mgr->items[i + 1];
	mgr->count--;
	if (mgr->active_idx >= mgr->count)
		mgr->active_idx = 0;
	fs_loadouts_save(mgr);
	return 1;
}

void fs_loadouts_render_panel(
	struct fs_art_ctx *art,
	const struct fs_loadout_mgr *mgr,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 760.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	float lw = floorf(w * 0.48f), rw = w - lw - floorf(12.0f * sc), rx = x + lw + floorf(12.0f * sc);
	int i, cnt, shown = 0;
	float ry, rh = floorf(46.0f * sc), rgap = floorf(6.0f * sc);
	char line[160];

	if (!art || !mgr) return;
	shared_forge_packs_scan(0);
	cnt = shared_forge_packs_count();

	/* Left: Preset Cards */
	fs_art_draw_glass_panel(art, x, y, lw, h, 11.0f * sc, T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "MOD LOADOUT PRESETS",
		x + 14.0f * sc, y + 12.0f * sc, ld_px(12.5f, sc), T->pri_r, T->pri_g, T->pri_b, 255, lw - 190.0f * sc);
	fs_art_pill_button(art, x + lw - 172.0f * sc, y + 8.0f * sc, 158.0f * sc, 26.0f * sc, "+ SNAPSHOT ACTIVE",
		ld_pt_in(mx, my, x + lw - 172.0f * sc, y + 8.0f * sc, 158.0f * sc, 26.0f * sc), 1, 52, 211, 153, ld_px(9.5f, sc));

	for (i = 0; i < mgr->count && i < 8; i++)
	{
		const struct fs_mod_loadout *ld = &mgr->items[i];
		int is_act = (i == mgr->active_idx);
		int can_del = (i >= 2 && ld->kind == FS_LOADOUT_CUSTOM);
		ry = y + 44.0f * sc + (float)i * (rh + rgap);
		if (ry + rh > y + h - 10.0f * sc) break;
		fs_art_draw_glass_panel(art, x + 12.0f * sc, ry, lw - 24.0f * sc, rh, 8.0f * sc,
			is_act ? T->surf_r : T->chrome_r, is_act ? T->surf_g : T->chrome_g, is_act ? T->surf_b : T->chrome_b, 232,
			is_act ? 52 : T->border_r, is_act ? 211 : T->border_g, is_act ? 153 : T->border_b, is_act ? 235 : 165, is_act);
		fs_art_draw_text(art, FS_FONT_BOLD, ld->name,
			x + 22.0f * sc, ry + 7.0f * sc, ld_px(12.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, lw - 190.0f * sc);
		if (ld->kind == FS_LOADOUT_VANILLA)
			snprintf(line, sizeof(line), "0 SharedForge .ofpacks (Clean Retail / System Link)");
		else if (ld->kind == FS_LOADOUT_ALL)
			snprintf(line, sizeof(line), "Enables all %d installed SharedForge .ofpacks", cnt);
		else
			snprintf(line, sizeof(line), "%d pinned .ofpack kit%s", ld->pack_count, ld->pack_count == 1 ? "" : "s");
		fs_art_draw_text(art, FS_FONT_REGULAR, line,
			x + 22.0f * sc, ry + 25.0f * sc, ld_px(9.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, lw - 190.0f * sc);

		fs_art_pill_button(art, x + lw - (can_del ? 124.0f : 94.0f) * sc, ry + 10.0f * sc, 72.0f * sc, 26.0f * sc,
			is_act ? "ACTIVE" : "APPLY",
			ld_pt_in(mx, my, x + lw - (can_del ? 124.0f : 94.0f) * sc, ry + 10.0f * sc, 72.0f * sc, 26.0f * sc),
			is_act, is_act ? 52 : 56, is_act ? 211 : 189, is_act ? 153 : 248, ld_px(9.5f, sc));
		if (can_del)
		{
			fs_art_pill_button(art, x + lw - 46.0f * sc, ry + 10.0f * sc, 26.0f * sc, 26.0f * sc, "X",
				ld_pt_in(mx, my, x + lw - 46.0f * sc, ry + 10.0f * sc, 26.0f * sc, 26.0f * sc),
				0, 239, 68, 68, ld_px(9.5f, sc));
		}
	}

	/* Right: Installed Packs Toggle Checklist */
	fs_art_draw_glass_panel(art, rx, y, rw, h, 11.0f * sc, T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "ACTIVE SHAREDFORGE .OFPACKS",
		rx + 14.0f * sc, y + 12.0f * sc, ld_px(12.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, rw - 28.0f * sc);
	for (i = 0; i < cnt && shown < 9; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		if (!pi || !pi->active) continue;
		ry = y + 44.0f * sc + (float)shown * 42.0f * sc;
		if (ry + 38.0f * sc > y + h - 10.0f * sc) break;
		fs_art_draw_rounded_box(art, rx + 12.0f * sc, ry, rw - 24.0f * sc, 36.0f * sc, 7.0f * sc, T->surf_r, T->surf_g, T->surf_b, 224);
		fs_art_draw_text(art, FS_FONT_BOLD, pi->name[0] ? pi->name : pi->id,
			rx + 22.0f * sc, ry + 5.0f * sc, ld_px(11.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, rw - 130.0f * sc);
		fs_art_draw_text(art, FS_FONT_REGULAR, pi->id,
			rx + 22.0f * sc, ry + 20.0f * sc, ld_px(9.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - 130.0f * sc);
		fs_art_pill_button(art, rx + rw - 98.0f * sc, ry + 6.0f * sc, 76.0f * sc, 24.0f * sc,
			pi->enabled ? "ENABLED" : "OFF",
			ld_pt_in(mx, my, rx + rw - 98.0f * sc, ry + 6.0f * sc, 76.0f * sc, 24.0f * sc),
			pi->enabled, pi->enabled ? 52 : 100, pi->enabled ? 211 : 116, pi->enabled ? 153 : 139, ld_px(9.0f, sc));
		shown++;
	}
	if (shown == 0)
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "No .ofpack files found in Suite\\SharedForge\\packs\\. Subscribe in 04 WORKSHOP!",
			rx + 14.0f * sc, y + 48.0f * sc, ld_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, rw - 28.0f * sc);
	}
}

int fs_loadouts_handle_click(
	struct fs_loadout_mgr *mgr,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz)
{
	float s = w / 760.0f;
	float sc = s < 0.78f ? 0.78f : (s > 1.15f ? 1.15f : s);
	float lw = floorf(w * 0.48f), rw = w - lw - floorf(12.0f * sc), rx = x + lw + floorf(12.0f * sc);
	int i, cnt, shown = 0;
	float ry, rh = floorf(46.0f * sc), rgap = floorf(6.0f * sc);

	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!mgr) return 0;

	if (ld_pt_in(mx, my, x + lw - 172.0f * sc, y + 8.0f * sc, 158.0f * sc, 26.0f * sc))
	{
		fs_loadouts_snapshot_current(mgr, NULL, out_toast, toast_sz);
		return 1;
	}

	for (i = 0; i < mgr->count && i < 8; i++)
	{
		int can_del = (i >= 2 && mgr->items[i].kind == FS_LOADOUT_CUSTOM);
		ry = y + 44.0f * sc + (float)i * (rh + rgap);
		if (ry + rh > y + h - 10.0f * sc) break;
		if (ld_pt_in(mx, my, x + lw - (can_del ? 124.0f : 94.0f) * sc, ry + 10.0f * sc, 72.0f * sc, 26.0f * sc))
		{
			fs_loadouts_apply(mgr, i, out_toast, toast_sz);
			return 1;
		}
		if (can_del && ld_pt_in(mx, my, x + lw - 46.0f * sc, ry + 10.0f * sc, 26.0f * sc, 26.0f * sc))
		{
			fs_loadouts_delete_custom(mgr, i);
			if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Deleted custom mod loadout.");
			return 1;
		}
	}

	cnt = shared_forge_packs_count();
	for (i = 0; i < cnt && shown < 9; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		if (!pi || !pi->active) continue;
		ry = y + 44.0f * sc + (float)shown * 42.0f * sc;
		if (ry + 38.0f * sc > y + h - 10.0f * sc) break;
		if (ld_pt_in(mx, my, rx + rw - 98.0f * sc, ry + 6.0f * sc, 76.0f * sc, 24.0f * sc))
		{
			shared_forge_packs_toggle_enabled(i);
			if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Toggled pack %s.", pi->id);
			return 1;
		}
		shown++;
	}
	return 0;
}
