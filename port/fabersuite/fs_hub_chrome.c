#include "fs_hub_chrome.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static const struct fs_hub_panel_desc k_hub_panels[FS_HUB_PANEL_COUNT] = {
	{ "01", "COMMUNITY", "COM", "Events, Quick Play, Lobbies & Weekly Challenges", 74, 192, 255 },
	{ "02", "PLAY",      "PLY", "Installed Halo Editions & Custom Shortcuts",      56, 189, 248 },
	{ "03", "LOBBIES",   "LBY", "Custom Games Browser, LFG & Global Comms",        52, 211, 153 },
	{ "04", "WORKSHOP",  "WRK", "SharedForge .ofpack Kits & F10 File Share",       79, 209, 197 },
	{ "05", "SPARTAN",   "SPT", "Dossier, Emblems, Nameplates, Friends & Stats",  245, 184,  61 },
	{ "06", "FIRETEAM",  "FTM", "Squad Roster, Ready Checks, Invites & Party Comms", 52, 211, 153 }
};

const struct fs_hub_panel_desc *fs_hub_panel_get(int panel_idx)
{
	if (panel_idx < 0) panel_idx = 0;
	if (panel_idx >= FS_HUB_PANEL_COUNT) panel_idx = FS_HUB_PANEL_COUNT - 1;
	return &k_hub_panels[panel_idx];
}

float fs_clampf_val(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static int g_big_picture_scale = 0;

void fs_hub_set_big_picture_scale(int enabled)
{
	g_big_picture_scale = enabled ? 1 : 0;
}

int fs_hub_is_big_picture_scale(void)
{
	return g_big_picture_scale;
}

float fs_compute_ui_scale(float w, float h)
{
	float sx = w / 1280.0f;
	float sy = h / 720.0f;
	float s = fs_clampf_val(sx < sy ? sx : sy, 0.88f, 2.10f);
	if (g_big_picture_scale)
		s = fs_clampf_val(s * 1.18f, 1.02f, 2.35f);
	return s;
}

int fs_sc_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	int fl = g_big_picture_scale ? 14 : 12;
	return v < fl ? fl : v;
}

static float fs_chrome_smoothstep01(float t)
{
	if (t <= 0.0f) return 0.0f;
	if (t >= 1.0f) return 1.0f;
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float fs_blade_curve_x(float t, float bow, int is_right)
{
	float c;
	if (t < 0.0f) t = 0.0f;
	if (t > 1.0f) t = 1.0f;
	c = sinf(3.14159265f * t) * bow;
	/* Right blades bow outward to the left (-c); left blades bow outward to the right (+c) */
	return is_right ? -c : c;
}

float fs_blade_tab_ear(float t)
{
	/* Wide quintic-eased upper-middle tab ear like Xbox 360 Blades 1888 */
	if (t <= 0.09f || t >= 0.51f) return 0.0f;
	if (t < 0.18f) return fs_chrome_smoothstep01((t - 0.09f) / 0.09f);
	if (t <= 0.41f) return 1.0f;
	return fs_chrome_smoothstep01((0.51f - t) / 0.10f);
}

void fs_compute_chrome_metrics_raw(
	int active_drawer,
	float drawer_t,
	float w,
	float h,
	int hub_panel,
	struct fs_chrome_metrics *M)
{
	float s = fs_compute_ui_scale(w, h);
	float btn_y, btn_h, gap, total_right_w, cur_x;
	float px, py, pw, ph, spine_w, left_w, right_w, hdr_h;
	int i, left_n, right_n;

	if (hub_panel < 0) hub_panel = 0;
	if (hub_panel >= FS_HUB_PANEL_COUNT) hub_panel = FS_HUB_PANEL_COUNT - 1;

	memset(M, 0, sizeof(*M));
	M->s = s;
	M->top_h = floorf(56.0f * s);
	M->bot_h = floorf(38.0f * s);
	M->body_w = w;
	M->body_h = h - M->top_h - M->bot_h;

	btn_h = floorf(30.0f * s);
	btn_y = floorf((M->top_h - btn_h) * 0.5f);
	gap = floorf(6.0f * s);

	M->btn_search.w = (w >= 1140.0f) ? floorf(138.0f * s) : floorf(88.0f * s);
	M->btn_search.h = btn_h;
	M->btn_dl.w = floorf(70.0f * s);        M->btn_dl.h = btn_h;
	M->btn_audio.w = floorf(108.0f * s);    M->btn_audio.h = btn_h;
	M->btn_settings.w = floorf(84.0f * s);  M->btn_settings.h = btn_h;
	M->btn_fireteam.w = floorf(100.0f * s); M->btn_fireteam.h = btn_h;
	M->id_card.w = floorf(214.0f * s);      M->id_card.h = floorf(38.0f * s);

	total_right_w = M->id_card.w + M->btn_search.w + M->btn_dl.w + M->btn_audio.w + M->btn_settings.w + M->btn_fireteam.w + gap * 5.0f + floorf(68.0f * s);
	cur_x = w - floorf(14.0f * s) - total_right_w;
	if (cur_x < floorf(270.0f * s))
	{
		gap = floorf(5.0f * s);
		M->id_card.w = floorf(198.0f * s);
		M->btn_search.w = floorf(92.0f * s);
		M->btn_audio.w = floorf(104.0f * s);
		total_right_w = M->id_card.w + M->btn_search.w + M->btn_dl.w + M->btn_audio.w + M->btn_settings.w + M->btn_fireteam.w + gap * 5.0f + floorf(64.0f * s);
		cur_x = w - floorf(14.0f * s) - total_right_w;
	}
	if (cur_x < floorf(256.0f * s))
	{
		M->id_card.w = floorf(164.0f * s);
		M->btn_search.w = floorf(76.0f * s);
		M->btn_audio.w = floorf(94.0f * s);
		total_right_w = M->id_card.w + M->btn_search.w + M->btn_dl.w + M->btn_audio.w + M->btn_settings.w + M->btn_fireteam.w + gap * 5.0f + floorf(64.0f * s);
		cur_x = w - floorf(14.0f * s) - total_right_w;
	}

	M->id_card.x = cur_x; M->id_card.y = floorf((M->top_h - M->id_card.h) * 0.5f);
	cur_x += M->id_card.w + gap;
	M->btn_search.x = cur_x; M->btn_search.y = btn_y;
	cur_x += M->btn_search.w + gap;
	M->btn_dl.x = cur_x; M->btn_dl.y = btn_y;
	cur_x += M->btn_dl.w + gap;
	M->btn_audio.x = cur_x; M->btn_audio.y = btn_y;
	cur_x += M->btn_audio.w + gap;
	M->btn_settings.x = cur_x; M->btn_settings.y = btn_y;
	cur_x += M->btn_settings.w + gap;
	M->btn_fireteam.x = cur_x; M->btn_fireteam.y = btn_y;

	M->btn_guide = M->btn_settings;
	{
		float th_w = floorf(220.0f * s);
		float cr_w = floorf(192.0f * s);
		float bg_w = floorf(122.0f * s);
		M->btn_bot_credits.w = cr_w;
		M->btn_bot_credits.h = M->bot_h - floorf(12.0f * s);
		M->btn_bot_credits.y = h - M->bot_h + floorf(6.0f * s);
		M->btn_bot_credits.x = w - th_w - floorf(14.0f * s) - cr_w - floorf(8.0f * s);
		M->btn_credits = M->btn_bot_credits;
		M->btn_bot_bug.w = bg_w;
		M->btn_bot_bug.h = M->btn_bot_credits.h;
		M->btn_bot_bug.y = M->btn_bot_credits.y;
		M->btn_bot_bug.x = M->btn_bot_credits.x - bg_w - floorf(8.0f * s);
	}
	M->btn_ver_pill.x = floorf(206.0f * s);
	M->btn_ver_pill.y = floorf(14.0f * s);
	M->btn_ver_pill.w = floorf(68.0f * s);
	M->btn_ver_pill.h = floorf(20.0f * s);

	px = 0.0f;
	py = M->top_h;
	ph = M->body_h;
	pw = w;

	{
		float dw = (active_drawer == 2) ? floorf(900.0f * s) : floorf(740.0f * s);
		if (dw > w - floorf(36.0f * s)) dw = w - floorf(36.0f * s);
		M->drawer_rect.w = dw;
		M->drawer_rect.h = ph - floorf(16.0f * s);
		M->drawer_rect.y = py + floorf(8.0f * s);
		M->drawer_rect.x = w - dw * (drawer_t > 0.001f ? drawer_t : 1.0f) - floorf(14.0f * s);
	}

	spine_w = floorf(38.0f * s);
	left_n = hub_panel;
	right_n = (FS_HUB_PANEL_COUNT - 1) - hub_panel;
	left_w = (float)left_n * spine_w;
	right_w = (float)right_n * spine_w;

	for (i = 0; i < hub_panel; i++)
	{
		M->hub_spine[i].x = px + (float)i * spine_w;
		M->hub_spine[i].y = py;
		M->hub_spine[i].w = spine_w;
		M->hub_spine[i].h = ph;
	}
	for (i = hub_panel + 1; i < FS_HUB_PANEL_COUNT; i++)
	{
		int ord = i - (hub_panel + 1);
		float rx0 = px + pw - right_w;
		M->hub_spine[i].x = rx0 + (float)ord * spine_w;
		M->hub_spine[i].y = py;
		M->hub_spine[i].w = spine_w;
		M->hub_spine[i].h = ph;
	}

	M->hub_active.x = px + left_w;
	M->hub_active.y = py;
	M->hub_active.w = pw - left_w - right_w;
	M->hub_active.h = ph;
	M->hub_spine[hub_panel] = M->hub_active;

	hdr_h = floorf(48.0f * s);
	M->hub_content.x = M->hub_active.x + floorf(30.0f * s);
	M->hub_content.y = M->hub_active.y + hdr_h + floorf(8.0f * s);
	M->hub_content.w = M->hub_active.w - floorf(60.0f * s);
	M->hub_content.h = M->hub_active.h - hdr_h - floorf(20.0f * s);

	M->credits_modal.x = floorf(72.0f * s);
	M->credits_modal.y = M->top_h + floorf(18.0f * s);
	M->credits_modal.w = w - floorf(144.0f * s);
	M->credits_modal.h = M->body_h - floorf(36.0f * s);

	M->live_modal.x = floorf(24.0f * s);
	M->live_modal.y = M->top_h + floorf(10.0f * s);
	M->live_modal.w = w - floorf(48.0f * s);
	M->live_modal.h = M->body_h - floorf(20.0f * s);

	M->guide_modal.x = floorf(42.0f * s);
	M->guide_modal.y = M->top_h + floorf(12.0f * s);
	M->guide_modal.w = w - floorf(84.0f * s);
	M->guide_modal.h = M->body_h - floorf(24.0f * s);

	M->guide_hdr.x = M->guide_modal.x;
	M->guide_hdr.y = M->guide_modal.y;
	M->guide_hdr.w = M->guide_modal.w;
	M->guide_hdr.h = floorf(46.0f * s);

	M->guide_content.x = M->guide_modal.x + floorf(8.0f * s);
	M->guide_content.y = M->guide_modal.y + M->guide_hdr.h + floorf(4.0f * s);
	M->guide_content.w = M->guide_modal.w - floorf(16.0f * s);
	M->guide_content.h = M->guide_modal.h - M->guide_hdr.h - floorf(12.0f * s);

	{
		float bh = floorf(30.0f * s);
		float by = M->guide_hdr.y + floorf((M->guide_hdr.h - bh) * 0.5f);
		float pgap = floorf(8.0f * s);
		float rx = M->guide_hdr.x + M->guide_hdr.w - floorf(14.0f * s);
		M->btn_guide_close.w = floorf(138.0f * s);  M->btn_guide_close.h = bh;  M->btn_guide_close.y = by;
		M->btn_guide_ext.w = floorf(116.0f * s);    M->btn_guide_ext.h = bh;    M->btn_guide_ext.y = by;
		M->btn_guide_reload.w = floorf(84.0f * s);  M->btn_guide_reload.h = bh; M->btn_guide_reload.y = by;
		M->btn_guide_back.w = floorf(78.0f * s);    M->btn_guide_back.h = bh;   M->btn_guide_back.y = by;
		rx -= M->btn_guide_close.w;  M->btn_guide_close.x = rx;  rx -= pgap;
		rx -= M->btn_guide_ext.w;    M->btn_guide_ext.x = rx;    rx -= pgap;
		rx -= M->btn_guide_reload.w; M->btn_guide_reload.x = rx; rx -= pgap;
		rx -= M->btn_guide_back.w;   M->btn_guide_back.x = rx;
	}
}

void fs_compute_chrome_metrics(float w, float h, int hub_panel, struct fs_chrome_metrics *M)
{
	fs_compute_chrome_metrics_raw(0, 0.0f, w, h, hub_panel, M);
}

int fs_hit_test_hub_blade_spine(const struct fs_chrome_metrics *M, int hub_panel, float win_w, float mx, float my)
{
	float s, bow, ear_w, t, ear;
	int i;
	if (!M || M->body_h < 40.0f || my < M->top_h || my >= M->top_h + M->body_h)
		return -1;
	s = M->s;
	bow = floorf(18.0f * s);
	ear_w = floorf(9.0f * s);
	t = (my - M->top_h) / M->body_h;
	ear = fs_blade_tab_ear(t) * ear_w;

	/* Left blades (outermost -> innermost, visual top layer first) */
	{
		float cx_l = fs_blade_curve_x(t, bow, 0);
		for (i = 0; i < hub_panel; i++)
		{
			float lead_rx = M->hub_spine[i].x + M->hub_spine[i].w + cx_l + ear;
			float left_min = (i == 0) ? 0.0f : (M->hub_spine[i - 1].x + M->hub_spine[i - 1].w + cx_l + ear);
			if (mx >= left_min && mx < lead_rx)
				return i;
		}
	}

	/* Right blades (outermost -> innermost, visual top layer first) */
	{
		float cx_r = fs_blade_curve_x(t, bow, 1);
		for (i = FS_HUB_PANEL_COUNT - 1; i > hub_panel; i--)
		{
			float lead_lx = M->hub_spine[i].x + cx_r - ear;
			float right_max = (i == FS_HUB_PANEL_COUNT - 1) ? win_w : (M->hub_spine[i + 1].x + cx_r - ear);
			if (i == FS_HUB_PANEL_COUNT - 1)
			{
				if (mx >= lead_lx && mx <= right_max)
					return i;
			}
			else if (mx >= lead_lx && mx < right_max)
			{
				return i;
			}
		}
	}
	return -1;
}

void fs_format_local_clock_hhmm(char *out, size_t cap)
{
	time_t now = time(NULL);
	struct tm *lt = localtime(&now);
	if (lt)
		snprintf(out, cap, "%02d:%02d", lt->tm_hour, lt->tm_min);
	else
		snprintf(out, cap, "12:00");
}
