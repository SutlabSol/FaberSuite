#include "fs_onboarding.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int onb_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int onb_px(float pt, float s)
{
	int v = (int)floorf(pt * s + 0.5f);
	return v < 8 ? 8 : v;
}

void fs_onboarding_init(struct fs_onboarding_state *onb, const char *initial_tag)
{
	int i;
	if (!onb) return;
	memset(onb, 0, sizeof(*onb));
	for (i = 0; i < FS_EDITION_COUNT; i++)
		onb->selected_eds[i] = (i == FS_ED_FABERCE || i == FS_ED_OPENFORGE) ? 1 : 0;
	snprintf(onb->gamertag_draft, sizeof(onb->gamertag_draft), "%s",
		(initial_tag && initial_tag[0]) ? initial_tag : "Spartan");
}

int fs_onboarding_should_auto_open(const struct fs_config *cfg, const struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	int i, any_ready = 0;
	if (!cfg || cfg->first_run_done) return 0;
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (rt && rt[i].exe_present && rt[i].data_ready) { any_ready = 1; break; }
	}
	return any_ready ? 0 : 1;
}

void fs_onboarding_render(
	struct fs_art_ctx *art,
	const struct fs_onboarding_state *onb,
	const struct fs_setup_state *setup,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 720.0f;
	float sc = s < 0.8f ? 0.8f : (s > 1.15f ? 1.15f : s);
	static const char *const k_steps[3] = { "1. LOCATE HALO MAPS", "2. CHOOSE EDITIONS", "3. SPARTAN CALLSIGN" };
	float tw = floorf((w - 56.0f * sc) / 3.0f);
	float by = y + h - 52.0f * sc;
	int i;
	char line[160];

	fs_art_draw_glass_panel(art, x, y, w, h, 14.0f * sc,
		T->chrome_r, T->chrome_g, T->chrome_b, 248, T->pri_r, T->pri_g, T->pri_b, 225, 1);
	fs_art_draw_ce_brackets(art, x + 6.0f * sc, y + 6.0f * sc, w - 12.0f * sc, h - 12.0f * sc, 18.0f * sc, 2.0f * sc, T->sec_r, T->sec_g, T->sec_b, 180);

	fs_art_draw_text(art, FS_FONT_HALO, "FABERONLINE // QUICK SETUP WIZARD",
		x + 20.0f * sc, y + 14.0f * sc, onb_px(18.0f, sc), T->pri_r, T->pri_g, T->pri_b, 255, w - 140.0f * sc);
	fs_art_pill_button(art, x + w - 110.0f * sc, y + 13.0f * sc, 90.0f * sc, 26.0f * sc, "SKIP",
		onb_pt_in(mx, my, x + w - 110.0f * sc, y + 13.0f * sc, 90.0f * sc, 26.0f * sc), 0, T->mut_r, T->mut_g, T->mut_b, onb_px(10.0f, sc));

	for (i = 0; i < 3; i++)
	{
		float sx = x + 20.0f * sc + (float)i * (tw + 8.0f * sc);
		fs_art_pill_button(art, sx, y + 52.0f * sc, tw, 28.0f * sc, k_steps[i],
			onb_pt_in(mx, my, sx, y + 52.0f * sc, tw, 28.0f * sc), onb->step == i, T->pri_r, T->pri_g, T->pri_b, onb_px(10.5f, sc));
	}

	if (onb->step == 0)
	{
		snprintf(line, sizeof(line), "Detected Maps: %d Halo Xbox/PC  |  %d Custom  |  %d SPV3  |  %d Stubbs",
			setup ? setup->xbox_maps_count : 0, setup ? setup->custom_maps_count : 0,
			setup ? setup->spv3_maps_count : 0, setup ? setup->stubbs_maps_count : 0);
		fs_art_draw_text(art, FS_FONT_BOLD, line, x + 20.0f * sc, y + 98.0f * sc, onb_px(12.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 40.0f * sc);
		fs_art_draw_text(art, FS_FONT_REGULAR,
			"Point FaberOnline at an existing Halo CE, Steam MCC Halo 1, or Stubbs .ISO folder - or skip to configure later in Settings.",
			x + 20.0f * sc, y + 124.0f * sc, onb_px(11.0f, sc), T->mut_r, T->mut_g, T->mut_b, 255, w - 40.0f * sc);

		fs_art_button(art, x + 20.0f * sc, y + 162.0f * sc, 210.0f * sc, 36.0f * sc, "AUTO-DETECT MAPS",
			onb_pt_in(mx, my, x + 20.0f * sc, y + 162.0f * sc, 210.0f * sc, 36.0f * sc), 1, 34, 197, 94, onb_px(11.0f, sc));
		fs_art_button(art, x + 240.0f * sc, y + 162.0f * sc, 216.0f * sc, 36.0f * sc, "IMPORT MAPS FOLDER",
			onb_pt_in(mx, my, x + 240.0f * sc, y + 162.0f * sc, 216.0f * sc, 36.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, onb_px(11.0f, sc));
		fs_art_button(art, x + 466.0f * sc, y + 162.0f * sc, 214.0f * sc, 36.0f * sc, "IMPORT STUBBS .ISO",
			onb_pt_in(mx, my, x + 466.0f * sc, y + 162.0f * sc, 214.0f * sc, 36.0f * sc), 0, 245, 166, 35, onb_px(11.0f, sc));
	}
	else if (onb->step == 1)
	{
		float cw = floorf((w - 52.0f * sc) / 2.0f), ch = floorf(56.0f * sc);
		fs_art_draw_text(art, FS_FONT_BOLD, "Click an edition to queue its install or download right now:",
			x + 20.0f * sc, y + 96.0f * sc, onb_px(12.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 40.0f * sc);
		for (i = 0; i < FS_EDITION_COUNT && i < 6; i++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(i);
			int col = i % 2, row = i / 2;
			float ex = x + 20.0f * sc + (float)col * (cw + 12.0f * sc);
			float ey = y + 124.0f * sc + (float)row * (ch + 8.0f * sc);
			int inst = (rt && rt[i].exe_present);
			fs_art_draw_glass_panel(art, ex, ey, cw, ch, 8.0f * sc, T->panel_r, T->panel_g, T->panel_b, 234,
				inst ? 52 : T->border_r, inst ? 211 : T->border_g, inst ? 153 : T->border_b, 190, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, ed ? ed->title : "Edition", ex + 12.0f * sc, ey + 9.0f * sc, onb_px(12.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, cw - 110.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR, inst ? "Installed" : "Click to Queue", ex + 12.0f * sc, ey + 28.0f * sc, onb_px(10.0f, sc),
				inst ? 52 : T->mut_r, inst ? 211 : T->mut_g, inst ? 153 : T->mut_b, 255, cw - 110.0f * sc);
			fs_art_pill_button(art, ex + cw - 92.0f * sc, ey + 14.0f * sc, 80.0f * sc, 26.0f * sc, inst ? "READY" : "GET",
				onb_pt_in(mx, my, ex + cw - 92.0f * sc, ey + 14.0f * sc, 80.0f * sc, 26.0f * sc), !inst, 34, 197, 94, onb_px(10.0f, sc));
		}
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_BOLD, "CHOOSE YOUR SPARTAN CALLSIGN (OR SIGN IN WITH HALOSTATS.CC):",
			x + 20.0f * sc, y + 102.0f * sc, onb_px(12.0f, sc), T->sec_r, T->sec_g, T->sec_b, 255, w - 40.0f * sc);
		fs_art_draw_glass_panel(art, x + 20.0f * sc, y + 132.0f * sc, 360.0f * sc, 36.0f * sc, 8.0f * sc,
			T->surf_r, T->surf_g, T->surf_b, 245, onb->input_focused ? 52 : T->border_r, onb->input_focused ? 211 : T->border_g, onb->input_focused ? 153 : T->border_b, 220, onb->input_focused);
		fs_art_draw_text(art, FS_FONT_BOLD, onb->gamertag_draft[0] ? onb->gamertag_draft : "Enter Gamertag...",
			x + 32.0f * sc, y + 141.0f * sc, onb_px(13.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, 336.0f * sc);
		fs_art_button(art, x + 392.0f * sc, y + 132.0f * sc, 220.0f * sc, 36.0f * sc, "SIGN IN / LINK IN SPARTAN",
			onb_pt_in(mx, my, x + 392.0f * sc, y + 132.0f * sc, 220.0f * sc, 36.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, onb_px(10.5f, sc));
	}

	if (onb->step > 0)
		fs_art_pill_button(art, x + 20.0f * sc, by, 110.0f * sc, 34.0f * sc, "< BACK",
			onb_pt_in(mx, my, x + 20.0f * sc, by, 110.0f * sc, 34.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, onb_px(11.0f, sc));
	fs_art_button(art, x + w - 196.0f * sc, by, 176.0f * sc, 34.0f * sc,
		onb->step < 2 ? "NEXT STEP ->" : "ENTER FABERONLINE",
		onb_pt_in(mx, my, x + w - 196.0f * sc, by, 176.0f * sc, 34.0f * sc), 1, 34, 197, 94, onb_px(11.5f, sc));
}

int fs_onboarding_handle_click(
	struct fs_onboarding_state *onb,
	float mx, float my,
	float x, float y, float w, float h,
	int *out_ed_idx,
	char *out_toast,
	size_t toast_sz)
{
	float s = w / 720.0f;
	float sc = s < 0.8f ? 0.8f : (s > 1.15f ? 1.15f : s);
	float tw = floorf((w - 56.0f * sc) / 3.0f);
	float by = y + h - 52.0f * sc;
	int i;

	if (!onb) return FS_ONB_ACT_NONE;
	if (out_ed_idx) *out_ed_idx = -1;

	if (onb_pt_in(mx, my, x + w - 110.0f * sc, y + 13.0f * sc, 90.0f * sc, 26.0f * sc))
		return FS_ONB_ACT_FINISH;

	for (i = 0; i < 3; i++)
	{
		float sx = x + 20.0f * sc + (float)i * (tw + 8.0f * sc);
		if (onb_pt_in(mx, my, sx, y + 52.0f * sc, tw, 28.0f * sc))
		{
			onb->step = i;
			return FS_ONB_ACT_NONE;
		}
	}

	if (onb->step == 0)
	{
		if (onb_pt_in(mx, my, x + 20.0f * sc, y + 162.0f * sc, 210.0f * sc, 36.0f * sc))
			return FS_ONB_ACT_AUTODETECT;
		if (onb_pt_in(mx, my, x + 240.0f * sc, y + 162.0f * sc, 216.0f * sc, 36.0f * sc))
			return FS_ONB_ACT_IMPORT_XBOX;
		if (onb_pt_in(mx, my, x + 466.0f * sc, y + 162.0f * sc, 214.0f * sc, 36.0f * sc))
			return FS_ONB_ACT_IMPORT_STUBBS_ISO;
	}
	else if (onb->step == 1)
	{
		float cw = floorf((w - 52.0f * sc) / 2.0f), ch = floorf(56.0f * sc);
		for (i = 0; i < FS_EDITION_COUNT && i < 6; i++)
		{
			int col = i % 2, row = i / 2;
			float ex = x + 20.0f * sc + (float)col * (cw + 12.0f * sc);
			float ey = y + 124.0f * sc + (float)row * (ch + 8.0f * sc);
			if (onb_pt_in(mx, my, ex + cw - 92.0f * sc, ey + 14.0f * sc, 80.0f * sc, 26.0f * sc))
			{
				if (out_ed_idx) *out_ed_idx = i;
				return FS_ONB_ACT_QUEUE_ED;
			}
		}
	}
	else
	{
		if (onb_pt_in(mx, my, x + 20.0f * sc, y + 132.0f * sc, 360.0f * sc, 36.0f * sc))
		{
			onb->input_focused = 1;
			return FS_ONB_ACT_NONE;
		}
		if (onb_pt_in(mx, my, x + 392.0f * sc, y + 132.0f * sc, 220.0f * sc, 36.0f * sc))
			return FS_ONB_ACT_OPEN_SPARTAN;
	}

	if (onb->step > 0 && onb_pt_in(mx, my, x + 20.0f * sc, by, 110.0f * sc, 34.0f * sc))
	{
		onb->step--;
		return FS_ONB_ACT_NONE;
	}
	if (onb_pt_in(mx, my, x + w - 196.0f * sc, by, 176.0f * sc, 34.0f * sc))
	{
		if (onb->step < 2) { onb->step++; return FS_ONB_ACT_NONE; }
		if (out_toast) snprintf(out_toast, toast_sz, "FaberOnline setup complete.");
		return FS_ONB_ACT_FINISH;
	}
	return FS_ONB_ACT_NONE;
}

int fs_onboarding_handle_text(struct fs_onboarding_state *onb, const char *text)
{
	size_t len;
	if (!onb || !onb->input_focused || !text || !text[0]) return 0;
	len = strlen(onb->gamertag_draft);
	while (*text && len + 1 < 24)
	{
		unsigned char c = (unsigned char)*text++;
		if (c >= 32 && c < 127) onb->gamertag_draft[len++] = (char)c;
	}
	onb->gamertag_draft[len] = '\0';
	return 1;
}

int fs_onboarding_handle_backspace(struct fs_onboarding_state *onb)
{
	size_t len;
	if (!onb || !onb->input_focused) return 0;
	len = strlen(onb->gamertag_draft);
	if (len > 0) onb->gamertag_draft[len - 1] = '\0';
	return 1;
}
