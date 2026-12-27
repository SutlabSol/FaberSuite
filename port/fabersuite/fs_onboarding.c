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
	snprintf(onb->scan_status, sizeof(onb->scan_status),
		"Click AUTO-DETECT MAPS to scan Steam MCC / Halo CE / GAME MAPS automatically.");
}

static const int k_onb_editions[6] = {
	FS_ED_FABERCE,
	FS_ED_OPENFORGE,
	FS_ED_FABERH3,
	FS_ED_FABERODST,
	FS_ED_OPENCE,
	FS_ED_CONTENT_EVOLVED
};

int fs_onboarding_should_auto_open(const struct fs_config *cfg, const struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	int i, any_ready = 0;
	if (!cfg || cfg->first_run_done) return 0;
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (fs_edition_is_wip(i)) continue;
		if (rt && rt[i].exe_present && rt[i].data_ready) { any_ready = 1; break; }
	}
	return any_ready ? 0 : 1;
}

static int onb_ed_dl_state(const struct fs_downloads_state *dl, int ed_idx, int *out_pct)
{
	int j;
	if (out_pct) *out_pct = -1;
	if (!dl) return 0;
	if (dl->active && dl->current.kind == FS_DL_EDITION && dl->current.edition_idx == ed_idx)
	{
		if (out_pct && dl->fraction >= 0.0f)
			*out_pct = (int)floorf(dl->fraction * 100.0f + 0.5f);
		return 1; /* active */
	}
	for (j = 0; j < dl->queue_count; j++)
	{
		if (dl->queue[j].kind == FS_DL_EDITION && dl->queue[j].edition_idx == ed_idx)
			return 2; /* queued */
	}
	return 0;
}

void fs_onboarding_render(
	struct fs_art_ctx *art,
	const struct fs_onboarding_state *onb,
	const struct fs_setup_state *setup,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_downloads_state *dl,
	const struct fs_faberlive_state *live,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = w / 720.0f;
	float sc = s < 0.8f ? 0.8f : (s > 1.15f ? 1.15f : s);
	static const char *const k_steps[3] = { "1. LOCATE HALO MAPS", "2. CHOOSE EDITIONS", "3. SPARTAN IDENTITY" };
	float tw = floorf((w - 56.0f * sc) / 3.0f);
	float by = y + h - 52.0f * sc;
	int i;
	char line[192];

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
		int total_maps = setup ? (setup->xbox_maps_count + setup->custom_maps_count + setup->spv3_maps_count + setup->stubbs_maps_count) : 0;
		snprintf(line, sizeof(line), "Detected Maps: %d Halo Xbox/PC  |  %d Custom  |  %d SPV3  |  %d Stubbs",
			setup ? setup->xbox_maps_count : 0, setup ? setup->custom_maps_count : 0,
			setup ? setup->spv3_maps_count : 0, setup ? setup->stubbs_maps_count : 0);
		fs_art_draw_text(art, FS_FONT_BOLD, line, x + 20.0f * sc, y + 96.0f * sc, onb_px(12.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 40.0f * sc);

		fs_art_draw_glass_panel(art, x + 20.0f * sc, y + 124.0f * sc, w - 40.0f * sc, 38.0f * sc, 8.0f * sc,
			T->panel_r, T->panel_g, T->panel_b, 232,
			total_maps > 0 ? 52 : T->pri_r, total_maps > 0 ? 211 : T->pri_g, total_maps > 0 ? 153 : T->pri_b, 190, 0);
		fs_art_draw_text(art, FS_FONT_REGULAR,
			onb->scan_status[0] ? onb->scan_status : "Express scan checks GAME MAPS, Halo Custom Edition, and Steam MCC.",
			x + 32.0f * sc, y + 135.0f * sc, onb_px(11.0f, sc),
			total_maps > 0 ? 52 : T->sec_r, total_maps > 0 ? 211 : T->sec_g, total_maps > 0 ? 153 : T->sec_b, 255, w - 64.0f * sc);

		fs_art_draw_text(art, FS_FONT_REGULAR,
			"Point FaberOnline at an existing Halo CE, Steam MCC Halo 1, or Stubbs .ISO folder - or skip to configure later in Settings.",
			x + 20.0f * sc, y + 174.0f * sc, onb_px(10.5f, sc), T->mut_r, T->mut_g, T->mut_b, 255, w - 40.0f * sc);

		fs_art_button(art, x + 20.0f * sc, y + 204.0f * sc, 210.0f * sc, 38.0f * sc, "AUTO-DETECT MAPS",
			onb_pt_in(mx, my, x + 20.0f * sc, y + 204.0f * sc, 210.0f * sc, 38.0f * sc), 1, 34, 197, 94, onb_px(11.0f, sc));
		fs_art_button(art, x + 240.0f * sc, y + 204.0f * sc, 216.0f * sc, 38.0f * sc, "IMPORT MAPS FOLDER",
			onb_pt_in(mx, my, x + 240.0f * sc, y + 204.0f * sc, 216.0f * sc, 38.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, onb_px(11.0f, sc));
		fs_art_button(art, x + 466.0f * sc, y + 204.0f * sc, 214.0f * sc, 38.0f * sc, "IMPORT STUBBS .ISO",
			onb_pt_in(mx, my, x + 466.0f * sc, y + 204.0f * sc, 214.0f * sc, 38.0f * sc), 0, 245, 166, 35, onb_px(11.0f, sc));
	}
	else if (onb->step == 1)
	{
		float cw = floorf((w - 52.0f * sc) / 2.0f), ch = floorf(56.0f * sc);
		fs_art_draw_text(art, FS_FONT_BOLD, "Queue downloads in the background without leaving setup:",
			x + 20.0f * sc, y + 95.0f * sc, onb_px(11.5f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 280.0f * sc);
		fs_art_pill_button(art, x + w - 248.0f * sc, y + 90.0f * sc, 228.0f * sc, 26.0f * sc, "QUEUE RECOMMENDED",
			onb_pt_in(mx, my, x + w - 248.0f * sc, y + 90.0f * sc, 228.0f * sc, 26.0f * sc), 1, 56, 189, 248, onb_px(10.0f, sc));

		for (i = 0; i < 6; i++)
		{
			int ed_idx = k_onb_editions[i];
			const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
			int col = i % 2, row = i / 2;
			float ex = x + 20.0f * sc + (float)col * (cw + 12.0f * sc);
			float ey = y + 124.0f * sc + (float)row * (ch + 8.0f * sc);
			int inst = (rt && rt[ed_idx].exe_present);
			int pct = -1;
			int dls = inst ? 0 : onb_ed_dl_state(dl, ed_idx, &pct);
			char status_txt[48], btn_txt[24];
			unsigned char br = 34, bg_c = 197, bb = 94;

			if (inst)
			{
				snprintf(status_txt, sizeof(status_txt), "Installed");
				snprintf(btn_txt, sizeof(btn_txt), "READY");
			}
			else if (dls == 1)
			{
				if (pct >= 0) snprintf(status_txt, sizeof(status_txt), "Downloading %d%%", pct);
				else snprintf(status_txt, sizeof(status_txt), "Downloading...");
				snprintf(btn_txt, sizeof(btn_txt), pct >= 0 ? "DL %d%%" : "DL...", pct);
				br = 245; bg_c = 166; bb = 35;
			}
			else if (dls == 2)
			{
				snprintf(status_txt, sizeof(status_txt), "Queued in Downloads");
				snprintf(btn_txt, sizeof(btn_txt), "QUEUED");
				br = 56; bg_c = 189; bb = 248;
			}
			else
			{
				snprintf(status_txt, sizeof(status_txt), "Click GET to queue");
				snprintf(btn_txt, sizeof(btn_txt), "GET");
			}

			fs_art_draw_glass_panel(art, ex, ey, cw, ch, 8.0f * sc, T->panel_r, T->panel_g, T->panel_b, 234,
				inst ? 52 : (dls ? 245 : T->border_r), inst ? 211 : (dls ? 166 : T->border_g), inst ? 153 : (dls ? 35 : T->border_b), 190, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, ed ? ed->title : "Edition", ex + 12.0f * sc, ey + 9.0f * sc, onb_px(12.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, cw - 110.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR, status_txt, ex + 12.0f * sc, ey + 28.0f * sc, onb_px(10.0f, sc),
				inst ? 52 : (dls ? 250 : T->mut_r), inst ? 211 : (dls ? 204 : T->mut_g), inst ? 153 : (dls ? 21 : T->mut_b), 255, cw - 110.0f * sc);
			fs_art_pill_button(art, ex + cw - 92.0f * sc, ey + 14.0f * sc, 80.0f * sc, 26.0f * sc, btn_txt,
				onb_pt_in(mx, my, ex + cw - 92.0f * sc, ey + 14.0f * sc, 80.0f * sc, 26.0f * sc), (!inst && dls == 0), br, bg_c, bb, onb_px(9.5f, sc));
		}
	}
	else
	{
		if (live && live->account_signed_in)
		{
			fs_art_draw_glass_panel(art, x + 20.0f * sc, y + 102.0f * sc, w - 40.0f * sc, 118.0f * sc, 10.0f * sc,
				T->panel_r, T->panel_g, T->panel_b, 240, 52, 211, 153, 225, 0);
			snprintf(line, sizeof(line), "HALOSTATS.CC LINKED: %s (@%s)",
				live->gamertag[0] ? live->gamertag : "Spartan",
				live->account_username[0] ? live->account_username : "spartan");
			fs_art_draw_text(art, FS_FONT_BOLD, line, x + 36.0f * sc, y + 120.0f * sc, onb_px(14.5f, sc), 52, 211, 153, 255, w - 72.0f * sc);
			fs_art_draw_text(art, FS_FONT_REGULAR,
				"Your Service Record, Seasons, Nameplates, Emblems, Visors & Skins sync automatically across all editions.",
				x + 36.0f * sc, y + 150.0f * sc, onb_px(11.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, w - 72.0f * sc);
			fs_art_button(art, x + 36.0f * sc, y + 174.0f * sc, 200.0f * sc, 32.0f * sc, "OPEN FULL LOCKER",
				onb_pt_in(mx, my, x + 36.0f * sc, y + 174.0f * sc, 200.0f * sc, 32.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, onb_px(10.5f, sc));
		}
		else
		{
			static const char *const k_modes[3] = { "OFFLINE CALLSIGN", "SIGN IN (USER / PASS)", "6-DIGIT DEVICE CODE" };
			float mw = floorf((w - 56.0f * sc) / 3.0f);
			for (i = 0; i < 3; i++)
			{
				float m_x = x + 20.0f * sc + (float)i * (mw + 8.0f * sc);
				fs_art_pill_button(art, m_x, y + 96.0f * sc, mw, 26.0f * sc, k_modes[i],
					onb_pt_in(mx, my, m_x, y + 96.0f * sc, mw, 26.0f * sc), onb->auth_mode == i, T->sec_r, T->sec_g, T->sec_b, onb_px(9.8f, sc));
			}

			if (onb->auth_mode == 0)
			{
				int f1 = (onb->auth_focus == 1 || onb->input_focused);
				fs_art_draw_text(art, FS_FONT_BOLD, "OFFLINE SPARTAN CALLSIGN (OPTIONAL CLOUD ACCOUNT):",
					x + 20.0f * sc, y + 136.0f * sc, onb_px(11.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, w - 40.0f * sc);
				fs_art_draw_glass_panel(art, x + 20.0f * sc, y + 162.0f * sc, 360.0f * sc, 36.0f * sc, 8.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 245, f1 ? 52 : T->border_r, f1 ? 211 : T->border_g, f1 ? 153 : T->border_b, 220, f1);
				fs_art_draw_text(art, FS_FONT_BOLD, onb->gamertag_draft[0] ? onb->gamertag_draft : "Enter Gamertag...",
					x + 32.0f * sc, y + 171.0f * sc, onb_px(13.0f, sc), T->txt_r, T->txt_g, T->txt_b, 255, 336.0f * sc);
				fs_art_button(art, x + 392.0f * sc, y + 162.0f * sc, 210.0f * sc, 36.0f * sc, "OPEN FULL LOCKER",
					onb_pt_in(mx, my, x + 392.0f * sc, y + 162.0f * sc, 210.0f * sc, 36.0f * sc), 0, T->pri_r, T->pri_g, T->pri_b, onb_px(10.5f, sc));
			}
			else if (onb->auth_mode == 1)
			{
				int f_u = (onb->auth_focus == 2), f_p = (onb->auth_focus == 3);
				char masked[68];
				size_t plen = strlen(onb->pass_draft), k;
				for (k = 0; k < plen && k + 1 < sizeof(masked); k++) masked[k] = '*';
				masked[k] = '\0';

				fs_art_draw_text(art, FS_FONT_BOLD, "HALOSTATS USERNAME:", x + 20.0f * sc, y + 134.0f * sc, onb_px(10.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, 240.0f * sc);
				fs_art_draw_text(art, FS_FONT_BOLD, "PASSWORD:", x + 276.0f * sc, y + 134.0f * sc, onb_px(10.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, 240.0f * sc);

				fs_art_draw_glass_panel(art, x + 20.0f * sc, y + 154.0f * sc, 244.0f * sc, 34.0f * sc, 7.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 245, f_u ? 52 : T->border_r, f_u ? 211 : T->border_g, f_u ? 153 : T->border_b, 220, f_u);
				fs_art_draw_text(art, FS_FONT_BOLD, onb->user_draft[0] ? onb->user_draft : "(username)",
					x + 30.0f * sc, y + 162.0f * sc, onb_px(12.0f, sc), onb->user_draft[0] ? T->txt_r : T->mut_r, onb->user_draft[0] ? T->txt_g : T->mut_g, onb->user_draft[0] ? T->txt_b : T->mut_b, 255, 224.0f * sc);

				fs_art_draw_glass_panel(art, x + 276.0f * sc, y + 154.0f * sc, 244.0f * sc, 34.0f * sc, 7.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 245, f_p ? 52 : T->border_r, f_p ? 211 : T->border_g, f_p ? 153 : T->border_b, 220, f_p);
				fs_art_draw_text(art, FS_FONT_BOLD, masked[0] ? masked : "(password)",
					x + 286.0f * sc, y + 162.0f * sc, onb_px(12.0f, sc), masked[0] ? T->txt_r : T->mut_r, masked[0] ? T->txt_g : T->mut_g, masked[0] ? T->txt_b : T->mut_b, 255, 224.0f * sc);

				fs_art_button(art, x + 532.0f * sc, y + 154.0f * sc, 152.0f * sc, 34.0f * sc, "SIGN IN NOW",
					onb_pt_in(mx, my, x + 532.0f * sc, y + 154.0f * sc, 152.0f * sc, 34.0f * sc), 1, 34, 197, 94, onb_px(10.5f, sc));
				if (live && live->auth_feedback[0])
					fs_art_draw_text(art, FS_FONT_REGULAR, live->auth_feedback, x + 20.0f * sc, y + 198.0f * sc, onb_px(10.5f, sc), T->pri_r, T->pri_g, T->pri_b, 255, w - 40.0f * sc);
			}
			else
			{
				int f_c = (onb->auth_focus == 4);
				fs_art_draw_text(art, FS_FONT_BOLD, "ENTER 6-DIGIT DEVICE LINK CODE FROM HALOSTATS.CC OR EXISTING PC:",
					x + 20.0f * sc, y + 134.0f * sc, onb_px(10.5f, sc), T->sec_r, T->sec_g, T->sec_b, 255, w - 40.0f * sc);
				fs_art_draw_glass_panel(art, x + 20.0f * sc, y + 158.0f * sc, 210.0f * sc, 36.0f * sc, 7.0f * sc,
					T->surf_r, T->surf_g, T->surf_b, 245, f_c ? 52 : T->border_r, f_c ? 211 : T->border_g, f_c ? 153 : T->border_b, 220, f_c);
				fs_art_draw_text(art, FS_FONT_BOLD, onb->code_draft[0] ? onb->code_draft : "000000",
					x + 34.0f * sc, y + 167.0f * sc, onb_px(14.0f, sc), onb->code_draft[0] ? T->txt_r : T->mut_r, onb->code_draft[0] ? T->txt_g : T->mut_g, onb->code_draft[0] ? T->txt_b : T->mut_b, 255, 180.0f * sc);
				fs_art_button(art, x + 244.0f * sc, y + 158.0f * sc, 196.0f * sc, 36.0f * sc, "LINK WITH CODE",
					onb_pt_in(mx, my, x + 244.0f * sc, y + 158.0f * sc, 196.0f * sc, 36.0f * sc), 1, 56, 189, 248, onb_px(10.5f, sc));
				if (live && live->auth_feedback[0])
					fs_art_draw_text(art, FS_FONT_REGULAR, live->auth_feedback, x + 20.0f * sc, y + 204.0f * sc, onb_px(10.5f, sc), T->pri_r, T->pri_g, T->pri_b, 255, w - 40.0f * sc);
			}
		}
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
			onb->auth_focus = 0;
			onb->input_focused = 0;
			return FS_ONB_ACT_NONE;
		}
	}

	if (onb->step == 0)
	{
		if (onb_pt_in(mx, my, x + 20.0f * sc, y + 204.0f * sc, 210.0f * sc, 38.0f * sc))
			return FS_ONB_ACT_AUTODETECT;
		if (onb_pt_in(mx, my, x + 240.0f * sc, y + 204.0f * sc, 216.0f * sc, 38.0f * sc))
			return FS_ONB_ACT_IMPORT_XBOX;
		if (onb_pt_in(mx, my, x + 466.0f * sc, y + 204.0f * sc, 214.0f * sc, 38.0f * sc))
			return FS_ONB_ACT_IMPORT_STUBBS_ISO;
	}
	else if (onb->step == 1)
	{
		float cw = floorf((w - 52.0f * sc) / 2.0f), ch = floorf(56.0f * sc);
		if (onb_pt_in(mx, my, x + w - 248.0f * sc, y + 90.0f * sc, 228.0f * sc, 26.0f * sc))
			return FS_ONB_ACT_QUEUE_RECOMMENDED;
		for (i = 0; i < 6; i++)
		{
			int col = i % 2, row = i / 2;
			float ex = x + 20.0f * sc + (float)col * (cw + 12.0f * sc);
			float ey = y + 124.0f * sc + (float)row * (ch + 8.0f * sc);
			if (onb_pt_in(mx, my, ex + cw - 92.0f * sc, ey + 14.0f * sc, 80.0f * sc, 26.0f * sc))
			{
				if (out_ed_idx) *out_ed_idx = k_onb_editions[i];
				return FS_ONB_ACT_QUEUE_ED;
			}
		}
	}
	else
	{
		float mw = floorf((w - 56.0f * sc) / 3.0f);
		if (onb_pt_in(mx, my, x + 36.0f * sc, y + 174.0f * sc, 200.0f * sc, 32.0f * sc))
			return FS_ONB_ACT_OPEN_SPARTAN;
		for (i = 0; i < 3; i++)
		{
			float m_x = x + 20.0f * sc + (float)i * (mw + 8.0f * sc);
			if (onb_pt_in(mx, my, m_x, y + 96.0f * sc, mw, 26.0f * sc))
			{
				onb->auth_mode = i;
				onb->auth_focus = (i == 0) ? 1 : (i == 1 ? 2 : 4);
				onb->input_focused = (onb->auth_focus > 0);
				return FS_ONB_ACT_NONE;
			}
		}
		if (onb->auth_mode == 0)
		{
			if (onb_pt_in(mx, my, x + 20.0f * sc, y + 162.0f * sc, 360.0f * sc, 36.0f * sc))
			{
				onb->auth_focus = 1;
				onb->input_focused = 1;
				return FS_ONB_ACT_NONE;
			}
			if (onb_pt_in(mx, my, x + 392.0f * sc, y + 162.0f * sc, 210.0f * sc, 36.0f * sc))
				return FS_ONB_ACT_OPEN_SPARTAN;
		}
		else if (onb->auth_mode == 1)
		{
			if (onb_pt_in(mx, my, x + 20.0f * sc, y + 154.0f * sc, 244.0f * sc, 34.0f * sc))
			{
				onb->auth_focus = 2;
				onb->input_focused = 1;
				return FS_ONB_ACT_NONE;
			}
			if (onb_pt_in(mx, my, x + 276.0f * sc, y + 154.0f * sc, 244.0f * sc, 34.0f * sc))
			{
				onb->auth_focus = 3;
				onb->input_focused = 1;
				return FS_ONB_ACT_NONE;
			}
			if (onb_pt_in(mx, my, x + 532.0f * sc, y + 154.0f * sc, 152.0f * sc, 34.0f * sc))
				return FS_ONB_ACT_INLINE_LOGIN;
		}
		else
		{
			if (onb_pt_in(mx, my, x + 20.0f * sc, y + 158.0f * sc, 210.0f * sc, 36.0f * sc))
			{
				onb->auth_focus = 4;
				onb->input_focused = 1;
				return FS_ONB_ACT_NONE;
			}
			if (onb_pt_in(mx, my, x + 244.0f * sc, y + 158.0f * sc, 196.0f * sc, 36.0f * sc))
				return FS_ONB_ACT_INLINE_CODE_LOGIN;
		}
	}

	if (onb->step > 0 && onb_pt_in(mx, my, x + 20.0f * sc, by, 110.0f * sc, 34.0f * sc))
	{
		onb->step--;
		onb->auth_focus = 0;
		onb->input_focused = 0;
		return FS_ONB_ACT_NONE;
	}
	if (onb_pt_in(mx, my, x + w - 196.0f * sc, by, 176.0f * sc, 34.0f * sc))
	{
		if (onb->step < 2)
		{
			onb->step++;
			onb->auth_focus = 0;
			onb->input_focused = 0;
			return FS_ONB_ACT_NONE;
		}
		if (out_toast) snprintf(out_toast, toast_sz, "FaberOnline setup complete.");
		return FS_ONB_ACT_FINISH;
	}
	onb->auth_focus = 0;
	onb->input_focused = 0;
	return FS_ONB_ACT_NONE;
}

int fs_onboarding_handle_text(struct fs_onboarding_state *onb, const char *text)
{
	char *dst = NULL;
	size_t max_len = 0, len;
	int focus;
	if (!onb || !text || !text[0]) return 0;
	focus = onb->auth_focus ? onb->auth_focus : (onb->input_focused ? 1 : 0);
	if (focus == 1) { dst = onb->gamertag_draft; max_len = 24; }
	else if (focus == 2) { dst = onb->user_draft; max_len = sizeof(onb->user_draft) - 1; }
	else if (focus == 3) { dst = onb->pass_draft; max_len = sizeof(onb->pass_draft) - 1; }
	else if (focus == 4) { dst = onb->code_draft; max_len = 6; }
	else return 0;

	len = strlen(dst);
	while (*text && len < max_len)
	{
		unsigned char c = (unsigned char)*text++;
		if (focus == 4)
		{
			if (c >= '0' && c <= '9') dst[len++] = (char)c;
		}
		else if (c >= 32 && c < 127)
		{
			dst[len++] = (char)c;
		}
	}
	dst[len] = '\0';
	return 1;
}

int fs_onboarding_handle_backspace(struct fs_onboarding_state *onb)
{
	char *dst = NULL;
	size_t len;
	int focus;
	if (!onb) return 0;
	focus = onb->auth_focus ? onb->auth_focus : (onb->input_focused ? 1 : 0);
	if (focus == 1) dst = onb->gamertag_draft;
	else if (focus == 2) dst = onb->user_draft;
	else if (focus == 3) dst = onb->pass_draft;
	else if (focus == 4) dst = onb->code_draft;
	else return 0;
	len = strlen(dst);
	if (len > 0) dst[len - 1] = '\0';
	return 1;
}

int fs_onboarding_handle_tab(struct fs_onboarding_state *onb)
{
	if (!onb || !onb->open || onb->step != 2 || onb->auth_mode != 1)
		return 0;
	onb->auth_focus = (onb->auth_focus == 2) ? 3 : 2;
	onb->input_focused = 1;
	return 1;
}
