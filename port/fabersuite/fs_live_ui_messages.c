#include "fs_live_ui_internal.h"
#include "fs_voice.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void build_preview_inbox(struct fs_dm_entry out[4], int *out_n)
{
	memset(out, 0, sizeof(struct fs_dm_entry) * 4);
	out[0].id = 9001;
	snprintf(out[0].from_id, sizeof(out[0].from_id), "DEMO01");
	snprintf(out[0].from_name, sizeof(out[0].from_name), "Chief_117");
	out[0].is_voice = 1;
	out[0].duration_ms = 6400;
	snprintf(out[0].body, sizeof(out[0].body), "Grab the Banshee, meet at Red Base!");
	out[0].read_at = 0;

	out[1].id = 9002;
	snprintf(out[1].from_id, sizeof(out[1].from_id), "DEMO02");
	snprintf(out[1].from_name, sizeof(out[1].from_name), "Cortana_AI");
	out[1].is_voice = 0;
	snprintf(out[1].body, sizeof(out[1].body), "Custom Blood Gulch CTF starts in 5 minutes.");
	out[1].read_at = 0;

	out[2].id = 9003;
	snprintf(out[2].from_id, sizeof(out[2].from_id), "DEMO03");
	snprintf(out[2].from_name, sizeof(out[2].from_name), "Arbiter_04");
	out[2].is_voice = 1;
	out[2].duration_ms = 11200;
	snprintf(out[2].body, sizeof(out[2].body), "GG on Sidewinder! Rematch tonight?");
	out[2].read_at = 1;

	*out_n = 3;
}

static void build_preview_recent(struct fs_recent_player out[3], int *out_n)
{
	memset(out, 0, sizeof(struct fs_recent_player) * 3);
	snprintf(out[0].peer_id, sizeof(out[0].peer_id), "REC001");
	snprintf(out[0].peer_name, sizeof(out[0].peer_name), "NobleSix");
	snprintf(out[0].game_id, sizeof(out[0].game_id), "faberce");
	snprintf(out[0].map_mode, sizeof(out[0].map_mode), "Blood Gulch - CTF");

	snprintf(out[1].peer_id, sizeof(out[1].peer_id), "REC002");
	snprintf(out[1].peer_name, sizeof(out[1].peer_name), "SgtJohnson");
	snprintf(out[1].game_id, sizeof(out[1].game_id), "spv3");
	snprintf(out[1].map_mode, sizeof(out[1].map_mode), "Silent Cartographer");

	snprintf(out[2].peer_id, sizeof(out[2].peer_id), "REC003");
	snprintf(out[2].peer_name, sizeof(out[2].peer_name), "ForgeMaker");
	snprintf(out[2].game_id, sizeof(out[2].game_id), "openforge");
	snprintf(out[2].map_mode, sizeof(out[2].map_mode), "Sandtrap Rebuilt");

	*out_n = 3;
}

static void build_preview_blocks(struct fs_block_entry out[2], int *out_n)
{
	memset(out, 0, sizeof(struct fs_block_entry) * 2);
	snprintf(out[0].target_id, sizeof(out[0].target_id), "BLK001");
	snprintf(out[0].target_name, sizeof(out[0].target_name), "NoisyGrunt");
	out[0].muted_only = 1;
	out[0].mute_voice = 1;
	out[0].mute_chat = 0;
	out[0].blocked = 0;

	snprintf(out[1].target_id, sizeof(out[1].target_id), "BLK002");
	snprintf(out[1].target_name, sizeof(out[1].target_name), "SpammerBot");
	out[1].muted_only = 0;
	out[1].mute_voice = 1;
	out[1].mute_chat = 1;
	out[1].blocked = 1;

	*out_n = 2;
}

static void draw_waveform_bars(
	struct fs_art_ctx *art,
	float x, float y, float w, float h,
	const float bars[FS_VOICE_WAVE_BARS],
	float progress,
	int recording,
	unsigned char r, unsigned char g, unsigned char b)
{
	int i;
	float gap = 2.0f;
	float bw = (w - gap * (float)(FS_VOICE_WAVE_BARS - 1)) / (float)FS_VOICE_WAVE_BARS;
	if (bw < 2.0f) bw = 2.0f;
	for (i = 0; i < FS_VOICE_WAVE_BARS; i++)
	{
		float frac = (float)i / (float)FS_VOICE_WAVE_BARS;
		float amp = bars ? bars[i] : 0.0f;
		float bh;
		unsigned char cr = r, cg = g, cb = b, ca = 230;
		if (amp < 0.08f) amp = 0.08f;
		if (amp > 1.0f) amp = 1.0f;
		bh = floorf(amp * h);
		if (bh < 3.0f) bh = 3.0f;
		if (!recording && progress > 0.0f && frac > progress)
		{
			cr = 120; cg = 140; cb = 165; ca = 120;
		}
		fs_art_draw_rounded_box(art,
			x + (float)i * (bw + gap),
			y + (h - bh) * 0.5f,
			bw, bh, 1.5f, cr, cg, cb, ca);
	}
}

void fs_live_ui_render_messages(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float gap = floorf(12.0f * s);
	float lw = floorf((L->cw - gap) * 0.54f);
	float rx = L->cx + lw + gap;
	float rw = L->cw - lw - gap;
	float pad = floorf(14.0f * s);
	struct fs_dm_entry prev_dms[4];
	const struct fs_dm_entry *dms = live->dm_inbox;
	int dm_n = live->dm_inbox_count;
	long play_id = 0;
	int play_pos = 0, play_dur = 0;
	int rec_state = 0, rec_dur_ms = 0;
	float rec_bars[FS_VOICE_WAVE_BARS];
	int i;
	char hdr[96], line[320];

	memset(rec_bars, 0, sizeof(rec_bars));
	if (dm_n == 0 && ui->preview_messages)
	{
		build_preview_inbox(prev_dms, &dm_n);
		dms = prev_dms;
	}
	if (ui->voice_ref)
	{
		fs_voice_get_play_state(ui->voice_ref, &play_id, &play_pos, &play_dur);
		rec_state = fs_voice_rec_get_state(ui->voice_ref, &rec_dur_ms, rec_bars);
	}
	if (ui->preview_messages && rec_state == 0)
	{
		for (i = 0; i < FS_VOICE_WAVE_BARS; i++)
			rec_bars[i] = 0.20f + 0.65f * fabsf(sinf((float)i * 0.48f + 0.7f));
	}

	/* Left: Inbox (Text + Voice Messages) */
	fs_art_draw_glass_panel(art, L->cx, top_y, lw, body_h, 11.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, 56, 189, 248, 175, 0);
	snprintf(hdr, sizeof(hdr), "INBOX (%d)  |  %d UNREAD", dm_n,
		(ui->preview_messages && live->dm_inbox_count == 0) ? 2 : live->dm_unread_count);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + pad, top_y + 12.0f * s, lu_px(14.5f, s), 56, 189, 248, 255, lw - 126.0f * s);
	fs_art_pill_button(art, L->cx + lw - pad - 96.0f * s, top_y + 8.0f * s, 96.0f * s, 26.0f * s, "READ ALL",
		lu_pt_in(mx, my, L->cx + lw - pad - 96.0f * s, top_y + 8.0f * s, 96.0f * s, 26.0f * s), 0, 52, 211, 153, lu_px(11.0f, s));

	if (dm_n == 0)
	{
		lu_draw_text_wrapped_2(art, FS_FONT_REGULAR,
			"No direct or voice messages yet. Pick a friend and send a note or 15s voice clip.",
			L->cx + pad, top_y + 48.0f * s, lu_px(14.0f, s), T->mut_r, T->mut_g, T->mut_b, lw - pad * 2.0f, 20.0f * s, NULL);
	}
	else
	{
		float row_h = floorf(78.0f * s);
		float rgap = floorf(8.0f * s);
		float y0 = top_y + floorf(42.0f * s);
		int max_r = (int)((body_h - floorf(52.0f * s)) / (row_h + rgap));
		int start = ui->dm_scroll;
		if (max_r < 1) max_r = 1;
		if (start > dm_n - max_r) start = dm_n - max_r;
		if (start < 0) start = 0;

		for (i = 0; i < max_r && (start + i) < dm_n; i++)
		{
			const struct fs_dm_entry *dm = &dms[start + i];
			float ry = y0 + (float)i * (row_h + rgap);
			float rw_in = lw - pad * 2.0f - 10.0f * s;
			int is_unread = (dm->read_at == 0);
			int is_playing = (play_id == dm->id && dm->id > 0);
			float bx = L->cx + pad;
			float btn_y = ry + row_h - floorf(29.0f * s);

			fs_art_draw_glass_panel(art, bx, ry, rw_in, row_h, 9.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 236,
				is_unread ? 52 : T->border_r,
				is_unread ? 211 : T->border_g,
				is_unread ? 153 : T->border_b,
				is_unread ? 235 : 145, 0);

			if (is_unread)
			{
				fs_art_draw_rounded_box(art, bx + 10.0f * s, ry + 14.0f * s,
					8.0f * s, 8.0f * s, 4.0f * s, 52, 211, 153, 255);
			}
			fs_art_draw_text(art, FS_FONT_BOLD, dm->from_name[0] ? dm->from_name : dm->from_id,
				bx + (is_unread ? 24.0f : 12.0f) * s, ry + 8.0f * s, lu_px(14.5f, s),
				T->txt_r, T->txt_g, T->txt_b, 255, rw_in - 140.0f * s);

			if (dm->is_voice)
			{
				char vbadge[32];
				snprintf(vbadge, sizeof(vbadge), "VOICE %ds", (dm->duration_ms + 500) / 1000);
				fs_art_draw_pill(art, bx + rw_in - 96.0f * s, ry + 7.0f * s, 86.0f * s, 21.0f * s, vbadge,
					12, 46, 72, 235, 56, 189, 248, 220, 186, 230, 255, 1, lu_px(10.5f, s));
			}

			fs_art_draw_text(art, FS_FONT_REGULAR, dm->body[0] ? dm->body : (dm->is_voice ? "(Voice clip)" : ""),
				bx + 12.0f * s, ry + 28.0f * s, lu_px(12.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw_in - 24.0f * s);

			if (dm->is_voice)
			{
				float prog = (is_playing && play_dur > 0) ? lu_clampf((float)play_pos / (float)play_dur, 0.0f, 1.0f) : 0.0f;
				float bar_w = rw_in - 310.0f * s;
				if (bar_w < 24.0f * s) bar_w = 24.0f * s;
				fs_art_pill_button(art, bx + 10.0f * s, btn_y, 64.0f * s, 23.0f * s, is_playing ? "STOP" : "PLAY",
					lu_pt_in(mx, my, bx + 10.0f * s, btn_y, 64.0f * s, 23.0f * s),
					is_playing, 56, 189, 248, lu_px(10.5f, s));
				/* Mini playback progress track */
				fs_art_draw_rounded_box(art, bx + 80.0f * s, btn_y + 9.0f * s,
					bar_w, 5.0f * s, 2.5f, 40, 56, 78, 220);
				if (prog > 0.0f)
				{
					fs_art_draw_rounded_box(art, bx + 80.0f * s, btn_y + 9.0f * s,
						bar_w * prog, 5.0f * s, 2.5f, 52, 211, 153, 255);
				}
			}

			fs_art_pill_button(art, bx + rw_in - 208.0f * s, btn_y, 56.0f * s, 23.0f * s, "REPLY",
				lu_pt_in(mx, my, bx + rw_in - 208.0f * s, btn_y, 56.0f * s, 23.0f * s),
				0, 52, 211, 153, lu_px(10.0f, s));
			fs_art_pill_button(art, bx + rw_in - 148.0f * s, btn_y, 44.0f * s, 23.0f * s, "BLK",
				lu_pt_in(mx, my, bx + rw_in - 148.0f * s, btn_y, 44.0f * s, 23.0f * s),
				0, 239, 68, 68, lu_px(10.0f, s));
			fs_art_pill_button(art, bx + rw_in - 100.0f * s, btn_y, 44.0f * s, 23.0f * s, "RPT",
				lu_pt_in(mx, my, bx + rw_in - 100.0f * s, btn_y, 44.0f * s, 23.0f * s),
				0, 245, 166, 35, lu_px(10.0f, s));
			fs_art_pill_button(art, bx + rw_in - 52.0f * s, btn_y, 44.0f * s, 23.0f * s, "DEL",
				lu_pt_in(mx, my, bx + rw_in - 52.0f * s, btn_y, 44.0f * s, 23.0f * s),
				0, 148, 163, 184, lu_px(10.0f, s));
		}
		lu_draw_scrollbar(art, L->cx + lw - 10.0f * s, y0, body_h - floorf(52.0f * s), s,
			start, max_r, dm_n, 56, 189, 248);
	}

	/* Right Top: Text DM Composer */
	{
		float comp_h = floorf((body_h - gap) * 0.44f);
		float rec_y = top_y + comp_h + gap;
		float rec_h = body_h - comp_h - gap;
		char to_lbl[64];
		float in_h = floorf(54.0f * s);
		float in_y = top_y + floorf(42.0f * s);
		float send_y = top_y + comp_h - floorf(42.0f * s);

		fs_art_draw_glass_panel(art, rx, top_y, rw, comp_h, 11.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 238, 52, 211, 153, 175, 0);
		snprintf(to_lbl, sizeof(to_lbl), "TO: %s",
			ui->dm_target_name[0] ? ui->dm_target_name : (dm_n > 0 ? dms[0].from_name : "Select a friend (MSG)"));
		fs_art_draw_text(art, FS_FONT_BOLD, to_lbl, rx + pad, top_y + 12.0f * s, lu_px(13.5f, s), 52, 211, 153, 255, rw - pad * 2.0f);

		fs_art_draw_glass_panel(art, rx + pad, in_y, rw - pad * 2.0f, in_h, 8.0f * s,
			T->surf_r, T->surf_g, T->surf_b, 246,
			ui->dm_input_focus ? 52 : T->border_r,
			ui->dm_input_focus ? 211 : T->border_g,
			ui->dm_input_focus ? 153 : T->border_b, 220, ui->dm_input_focus);
		lu_draw_text_wrapped_2(art, FS_FONT_REGULAR,
			ui->dm_input[0] ? ui->dm_input : "Type a direct message (max 280 chars)...",
			rx + pad + 10.0f * s, in_y + 9.0f * s, lu_px(13.0f, s),
			ui->dm_input[0] ? T->txt_r : T->mut_r,
			ui->dm_input[0] ? T->txt_g : T->mut_g,
			ui->dm_input[0] ? T->txt_b : T->mut_b,
			rw - pad * 2.0f - 20.0f * s, floorf(18.0f * s), NULL);

		fs_art_button(art, rx + pad, send_y, rw - pad * 2.0f, floorf(30.0f * s), "SEND MESSAGE",
			lu_pt_in(mx, my, rx + pad, send_y, rw - pad * 2.0f, floorf(30.0f * s)),
			1, 52, 211, 153, lu_px(12.0f, s));

		/* Right Bottom: 15-Second Voice Message Recorder */
		{
			const char *rec_hdr = (rec_state == 1) ? "RECORDING VOICE..." : (rec_state == 2 ? "VOICE CLIP READY" : "VOICE MESSAGE (15s MAX)");
			char timer_buf[32];
			float wave_y = rec_y + floorf(42.0f * s);
			float wave_h = floorf(54.0f * s);
			float bw_gap = floorf(8.0f * s);
			float bw = floorf((rw - pad * 2.0f - bw_gap) * 0.5f);
			float by1 = rec_y + rec_h - floorf(74.0f * s);
			float by2 = rec_y + rec_h - floorf(38.0f * s);

			fs_art_draw_glass_panel(art, rx, rec_y, rw, rec_h, 11.0f * s,
				T->panel_r, T->panel_g, T->panel_b, 238,
				rec_state == 1 ? 239 : 245,
				rec_state == 1 ? 68 : 166,
				rec_state == 1 ? 68 : 35, 195, rec_state == 1);
			fs_art_draw_text(art, FS_FONT_BOLD, rec_hdr, rx + pad, rec_y + 12.0f * s, lu_px(13.5f, s),
				rec_state == 1 ? 248 : 245, rec_state == 1 ? 113 : 166, rec_state == 1 ? 113 : 35, 255, rw - 92.0f * s);
			snprintf(timer_buf, sizeof(timer_buf), "%.1fs / 15s", (float)(ui->preview_messages && rec_dur_ms == 0 ? 6400 : rec_dur_ms) / 1000.0f);
			fs_art_draw_text_right(art, FS_FONT_BOLD, timer_buf, rx + rw - pad, rec_y + 14.0f * s,
				lu_px(11.5f, s), T->txt_r, T->txt_g, T->txt_b, 235, 86.0f * s);

			fs_art_draw_rounded_box(art, rx + pad, wave_y, rw - pad * 2.0f, wave_h, 8.0f * s, 10, 18, 30, 225);
			draw_waveform_bars(art, rx + pad + 10.0f * s, wave_y + 8.0f * s,
				rw - pad * 2.0f - 20.0f * s, wave_h - 16.0f * s,
				rec_bars, rec_state == 2 ? 1.0f : 0.0f, rec_state == 1,
				rec_state == 1 ? 239 : 56, rec_state == 1 ? 68 : 189, rec_state == 1 ? 68 : 248);

			fs_art_button(art, rx + pad, by1, bw, floorf(28.0f * s), rec_state == 1 ? "STOP REC" : "RECORD",
				lu_pt_in(mx, my, rx + pad, by1, bw, floorf(28.0f * s)),
				rec_state == 1, rec_state == 1 ? 239 : 245, rec_state == 1 ? 68 : 166, rec_state == 1 ? 68 : 35, lu_px(11.5f, s));
			fs_art_pill_button(art, rx + pad + bw + bw_gap, by1, bw, floorf(28.0f * s), "PREVIEW",
				lu_pt_in(mx, my, rx + pad + bw + bw_gap, by1, bw, floorf(28.0f * s)),
				0, 56, 189, 248, lu_px(11.5f, s));

			fs_art_pill_button(art, rx + pad, by2, bw, floorf(28.0f * s), "CLEAR",
				lu_pt_in(mx, my, rx + pad, by2, bw, floorf(28.0f * s)),
				0, 148, 163, 184, lu_px(11.5f, s));
			fs_art_button(art, rx + pad + bw + bw_gap, by2, bw, floorf(28.0f * s), "SEND VOICE",
				lu_pt_in(mx, my, rx + pad + bw + bw_gap, by2, bw, floorf(28.0f * s)),
				rec_state == 2, 52, 211, 153, lu_px(11.5f, s));
		}
	}
	(void)line;
}

int fs_live_ui_click_messages(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my,
	char *out_toast,
	size_t toast_sz)
{
	float s = L->s;
	float gap = floorf(12.0f * s);
	float lw = floorf((L->cw - gap) * 0.54f);
	float rx = L->cx + lw + gap;
	float rw = L->cw - lw - gap;
	float pad = floorf(14.0f * s);
	float comp_h = floorf((body_h - gap) * 0.44f);
	float rec_y = top_y + comp_h + gap;
	float rec_h = body_h - comp_h - gap;
	float in_h = floorf(54.0f * s);
	float in_y = top_y + floorf(42.0f * s);
	float send_y = top_y + comp_h - floorf(42.0f * s);
	float bw_gap = floorf(8.0f * s);
	float bw = floorf((rw - pad * 2.0f - bw_gap) * 0.5f);
	float by1 = rec_y + rec_h - floorf(74.0f * s);
	float by2 = rec_y + rec_h - floorf(38.0f * s);
	struct fs_dm_entry prev_dms[4];
	const struct fs_dm_entry *dms = live->dm_inbox;
	int dm_n = live->dm_inbox_count;
	int i;

	if (dm_n == 0 && ui->preview_messages)
	{
		build_preview_inbox(prev_dms, &dm_n);
		dms = prev_dms;
	}

	if (lu_pt_in(mx, my, rx + pad, in_y, rw - pad * 2.0f, in_h))
	{
		ui->dm_input_focus = 1;
		ui->friend_input_focus = 0;
		return FS_LIVE_ACT_NONE;
	}
	ui->dm_input_focus = 0;

	if (lu_pt_in(mx, my, L->cx + lw - pad - 96.0f * s, top_y + 8.0f * s, 96.0f * s, 26.0f * s))
	{
		fs_faberlive_dm_mark_read(live, 0, 1);
		if (out_toast) snprintf(out_toast, toast_sz, "Marked all messages read.");
		return FS_LIVE_ACT_TOAST;
	}

	/* Inbox row buttons */
	if (dm_n > 0)
	{
		float row_h = floorf(78.0f * s);
		float rgap = floorf(8.0f * s);
		float y0 = top_y + floorf(42.0f * s);
		int max_r = (int)((body_h - floorf(52.0f * s)) / (row_h + rgap));
		int start = ui->dm_scroll;
		if (max_r < 1) max_r = 1;
		if (start > dm_n - max_r) start = dm_n - max_r;
		if (start < 0) start = 0;

		for (i = 0; i < max_r && (start + i) < dm_n; i++)
		{
			const struct fs_dm_entry *dm = &dms[start + i];
			float ry = y0 + (float)i * (row_h + rgap);
			float rw_in = lw - pad * 2.0f - 10.0f * s;
			float bx = L->cx + pad;
			float btn_y = ry + row_h - floorf(29.0f * s);

			if (dm->is_voice && lu_pt_in(mx, my, bx + 10.0f * s, btn_y, 64.0f * s, 23.0f * s))
			{
				long play_id = 0;
				if (ui->voice_ref) fs_voice_get_play_state(ui->voice_ref, &play_id, NULL, NULL);
				if (ui->voice_ref && play_id == dm->id)
				{
					fs_voice_stop_play(ui->voice_ref);
					if (out_toast) snprintf(out_toast, toast_sz, "Stopped voice playback.");
				}
				else if (!ui->preview_messages)
				{
					fs_faberlive_fetch_dm_audio(live, dm->id);
					fs_faberlive_dm_mark_read(live, dm->id, 0);
					if (out_toast) snprintf(out_toast, toast_sz, "Playing voice message from %s...", dm->from_name);
				}
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in(mx, my, bx + rw_in - 208.0f * s, btn_y, 56.0f * s, 23.0f * s))
			{
				snprintf(ui->dm_target_id, sizeof(ui->dm_target_id), "%s", dm->from_id);
				snprintf(ui->dm_target_name, sizeof(ui->dm_target_name), "%s", dm->from_name);
				ui->dm_input_focus = 1;
				if (!ui->preview_messages) fs_faberlive_dm_mark_read(live, dm->id, 0);
				return FS_LIVE_ACT_NONE;
			}
			if (lu_pt_in(mx, my, bx + rw_in - 148.0f * s, btn_y, 44.0f * s, 23.0f * s))
			{
				if (!ui->preview_messages) fs_faberlive_set_safety(live, dm->from_id, dm->from_name, 1, 1, 1);
				if (out_toast) snprintf(out_toast, toast_sz, "Blocked %s.", dm->from_name);
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in(mx, my, bx + rw_in - 100.0f * s, btn_y, 44.0f * s, 23.0f * s))
			{
				char ref_buf[32];
				snprintf(ref_buf, sizeof(ref_buf), "%ld", dm->id);
				fs_live_ui_open_report(ui, dm->from_id, dm->from_name, dm->is_voice ? "voice" : "dm", ref_buf);
				return FS_LIVE_ACT_NONE;
			}
			if (lu_pt_in(mx, my, bx + rw_in - 52.0f * s, btn_y, 44.0f * s, 23.0f * s))
			{
				if (!ui->preview_messages) fs_faberlive_dm_delete(live, dm->id);
				if (out_toast) snprintf(out_toast, toast_sz, "Deleted message.");
				return FS_LIVE_ACT_TOAST;
			}
		}
	}

	/* Send text DM */
	if (lu_pt_in(mx, my, rx + pad, send_y, rw - pad * 2.0f, floorf(30.0f * s)))
	{
		const char *to = ui->dm_target_id[0] ? ui->dm_target_id : (live->friend_count > 0 ? live->friends[0].player_id : "");
		if (!to[0])
		{
			if (out_toast) snprintf(out_toast, toast_sz, "Select a friend first (MSG button).");
			return FS_LIVE_ACT_TOAST;
		}
		if (!ui->dm_input[0])
		{
			if (out_toast) snprintf(out_toast, toast_sz, "Type a message first.");
			return FS_LIVE_ACT_TOAST;
		}
		fs_faberlive_send_dm_text(live, to, ui->dm_input);
		ui->dm_input[0] = '\0';
		ui->dm_cursor = 0;
		if (out_toast) snprintf(out_toast, toast_sz, "Sending message to %s...", ui->dm_target_name[0] ? ui->dm_target_name : to);
		return FS_LIVE_ACT_TOAST;
	}

	/* Voice Recorder buttons */
	if (ui->voice_ref)
	{
		int rec_state = fs_voice_rec_get_state(ui->voice_ref, NULL, NULL);
		if (lu_pt_in(mx, my, rx + pad, by1, bw, floorf(28.0f * s)))
		{
			if (rec_state == 1)
			{
				fs_voice_rec_stop(ui->voice_ref);
				if (out_toast) snprintf(out_toast, toast_sz, "Voice clip encoded! Preview or Send.");
			}
			else if (fs_voice_rec_start(ui->voice_ref))
			{
				if (out_toast) snprintf(out_toast, toast_sz, "Recording voice message (15s max)...");
			}
			else
			{
				if (out_toast) snprintf(out_toast, toast_sz, "No microphone detected.");
			}
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, rx + pad + bw + bw_gap, by1, bw, floorf(28.0f * s)))
		{
			if (fs_voice_rec_preview(ui->voice_ref))
			{
				if (out_toast) snprintf(out_toast, toast_sz, "Previewing voice clip...");
			}
			else
			{
				if (out_toast) snprintf(out_toast, toast_sz, "Record a clip first.");
			}
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, rx + pad, by2, bw, floorf(28.0f * s)))
		{
			fs_voice_rec_cancel(ui->voice_ref);
			if (out_toast) snprintf(out_toast, toast_sz, "Cleared voice clip.");
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, rx + pad + bw + bw_gap, by2, bw, floorf(28.0f * s)))
		{
			const char *to = ui->dm_target_id[0] ? ui->dm_target_id : (live->friend_count > 0 ? live->friends[0].player_id : "");
			unsigned char *ogg = NULL;
			size_t ogg_len = 0;
			int dur_ms = 0;
			if (!to[0])
			{
				if (out_toast) snprintf(out_toast, toast_sz, "Select a friend first (MSG button).");
				return FS_LIVE_ACT_TOAST;
			}
			if (fs_voice_rec_take_ogg(ui->voice_ref, &ogg, &ogg_len, &dur_ms))
			{
				if (fs_faberlive_send_dm_voice(live, to, ogg, ogg_len, dur_ms, ui->dm_input))
				{
					ui->dm_input[0] = '\0';
					ui->dm_cursor = 0;
					if (out_toast) snprintf(out_toast, toast_sz, "Sending voice clip (%d KB)...", (int)((ogg_len + 1023) / 1024));
				}
				else
				{
					if (out_toast) snprintf(out_toast, toast_sz, "Voice clip too large to send.");
				}
				free(ogg);
			}
			else
			{
				if (out_toast) snprintf(out_toast, toast_sz, "Record a voice clip first.");
			}
			return FS_LIVE_ACT_TOAST;
		}
	}
	return FS_LIVE_ACT_NONE;
}

void fs_live_ui_render_recent_blocked(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float gap = floorf(14.0f * s);
	float half_w = floorf((L->cw - gap) * 0.5f);
	float pad = floorf(14.0f * s);
	struct fs_recent_player prev_rec[3];
	struct fs_block_entry prev_blk[2];
	const struct fs_recent_player *recs = live->recent_players;
	const struct fs_block_entry *blks = live->blocks;
	int rec_n = live->recent_count;
	int blk_n = live->block_count;
	int i;
	char hdr[96], line[160];

	if (rec_n == 0 && ui->preview_recent)
	{
		build_preview_recent(prev_rec, &rec_n);
		recs = prev_rec;
	}
	if (blk_n == 0 && ui->preview_recent)
	{
		build_preview_blocks(prev_blk, &blk_n);
		blks = prev_blk;
	}

	/* Left: Recent Players */
	fs_art_draw_glass_panel(art, L->cx, top_y, half_w, body_h, 11.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, 245, 166, 35, 175, 0);
	snprintf(hdr, sizeof(hdr), "RECENT PLAYERS (%d)", rec_n);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + pad, top_y + 12.0f * s, lu_px(14.5f, s), 245, 166, 35, 255, half_w - pad * 2.0f);
	if (rec_n == 0)
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "Spartans you meet online appear here automatically.",
			L->cx + pad, top_y + 46.0f * s, lu_px(13.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, half_w - pad * 2.0f);
	}
	else
	{
		float row_h = floorf(62.0f * s);
		float rgap = floorf(7.0f * s);
		float y0 = top_y + floorf(42.0f * s);
		int max_r = (int)((body_h - floorf(52.0f * s)) / (row_h + rgap));
		int start = ui->recent_scroll;
		if (max_r < 1) max_r = 1;
		if (start > rec_n - max_r) start = rec_n - max_r;
		if (start < 0) start = 0;

		for (i = 0; i < max_r && (start + i) < rec_n; i++)
		{
			const struct fs_recent_player *rp = &recs[start + i];
			float ry = y0 + (float)i * (row_h + rgap);
			float rw_in = half_w - pad * 2.0f - 8.0f * s;
			float bx = L->cx + pad;
			float btn_y = ry + row_h - floorf(26.0f * s);
			float bw = floorf((rw_in - 28.0f * s) / 5.0f);
			fs_art_draw_rounded_box(art, bx, ry, rw_in, row_h, 8.0f * s, T->surf_r, T->surf_g, T->surf_b, 232);
			fs_art_draw_rounded_outline(art, bx, ry, rw_in, row_h, 8.0f * s, T->border_r, T->border_g, T->border_b, 155);
			fs_art_draw_text(art, FS_FONT_BOLD, rp->peer_name[0] ? rp->peer_name : rp->peer_id,
				bx + 10.0f * s, ry + 7.0f * s, lu_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw_in - 120.0f * s);
			snprintf(line, sizeof(line), "[%s] %s", rp->game_id[0] ? rp->game_id : "faberce", rp->map_mode);
			fs_art_draw_text_right(art, FS_FONT_REGULAR, line, bx + rw_in - 10.0f * s, ry + 9.0f * s,
				lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 240, rw_in * 0.56f);

			fs_art_pill_button(art, bx + 6.0f * s, btn_y, bw, 21.0f * s, "+ADD",
				lu_pt_in(mx, my, bx + 6.0f * s, btn_y, bw, 21.0f * s), 0, 52, 211, 153, lu_px(9.5f, s));
			fs_art_pill_button(art, bx + 10.0f * s + bw, btn_y, bw, 21.0f * s, "MSG",
				lu_pt_in(mx, my, bx + 10.0f * s + bw, btn_y, bw, 21.0f * s), 0, 56, 189, 248, lu_px(9.5f, s));
			fs_art_pill_button(art, bx + 14.0f * s + bw * 2.0f, btn_y, bw, 21.0f * s, "V-MUTE",
				lu_pt_in(mx, my, bx + 14.0f * s + bw * 2.0f, btn_y, bw, 21.0f * s), 0, 245, 166, 35, lu_px(9.5f, s));
			fs_art_pill_button(art, bx + 18.0f * s + bw * 3.0f, btn_y, bw, 21.0f * s, "BLOCK",
				lu_pt_in(mx, my, bx + 18.0f * s + bw * 3.0f, btn_y, bw, 21.0f * s), 0, 239, 68, 68, lu_px(9.5f, s));
			fs_art_pill_button(art, bx + 22.0f * s + bw * 4.0f, btn_y, bw, 21.0f * s, "RPT",
				lu_pt_in(mx, my, bx + 22.0f * s + bw * 4.0f, btn_y, bw, 21.0f * s), 0, 248, 113, 113, lu_px(9.5f, s));
		}
		lu_draw_scrollbar(art, L->cx + half_w - 10.0f * s, y0, body_h - floorf(52.0f * s), s,
			start, max_r, rec_n, 245, 166, 35);
	}

	/* Right: Blocked & Muted List */
	{
		static const char *const k_bf_lbl[4] = { "ALL", "VOICE", "CHAT", "BLK" };
		float rx = L->cx + half_w + gap;
		float fgap = floorf(4.0f * s);
		float fw = floorf(48.0f * s);
		int filt_idx[FS_MAX_BLOCKS];
		int filt_n = 0;
		fs_art_draw_glass_panel(art, rx, top_y, half_w, body_h, 11.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 238, 239, 68, 68, 170, 0);
		snprintf(hdr, sizeof(hdr), "SAFETY (%d)", blk_n);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, rx + pad, top_y + 12.0f * s, lu_px(14.0f, s), 248, 113, 113, 255, half_w - 230.0f * s);
		for (i = 0; i < 4; i++)
		{
			float fx = rx + half_w - pad - (float)(4 - i) * fw - (float)(3 - i) * fgap;
			fs_art_pill_button(art, fx, top_y + 9.0f * s, fw, 22.0f * s, k_bf_lbl[i],
				lu_pt_in(mx, my, fx, top_y + 9.0f * s, fw, 22.0f * s), ui->blocked_filter == i,
				i == 1 ? 245 : (i == 2 ? 167 : 239), i == 1 ? 166 : (i == 2 ? 139 : 68), i == 1 ? 35 : (i == 2 ? 250 : 68), lu_px(9.5f, s));
		}
		for (i = 0; i < blk_n && filt_n < FS_MAX_BLOCKS; i++)
		{
			const struct fs_block_entry *be = &blks[i];
			int vm = (be->blocked || be->mute_voice);
			int cm = (be->blocked || be->mute_chat);
			if (ui->blocked_filter == 1 && !vm) continue;
			if (ui->blocked_filter == 2 && !cm) continue;
			if (ui->blocked_filter == 3 && !be->blocked) continue;
			filt_idx[filt_n++] = i;
		}
		if (filt_n == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, "No players match this filter.",
				rx + pad, top_y + 46.0f * s, lu_px(13.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, half_w - pad * 2.0f);
		}
		else
		{
			float row_h = floorf(54.0f * s);
			float rgap = floorf(7.0f * s);
			float y0 = top_y + floorf(42.0f * s);
			int max_r = (int)((body_h - floorf(52.0f * s)) / (row_h + rgap));
			int start = ui->blocked_scroll;
			if (max_r < 1) max_r = 1;
			if (start > filt_n - max_r) start = filt_n - max_r;
			if (start < 0) start = 0;

			for (i = 0; i < max_r && (start + i) < filt_n; i++)
			{
				const struct fs_block_entry *be = &blks[filt_idx[start + i]];
				int vm = be->blocked ? 1 : be->mute_voice;
				int cm = be->blocked ? 1 : be->mute_chat;
				const char *sub_txt = be->blocked ? "Blocked (Hidden + Masked)"
					: ((vm && cm) ? "Voice + Chat Muted" : (vm ? "Voice Muted" : (cm ? "Chat Muted" : "Muted")));
				float ry = y0 + (float)i * (row_h + rgap);
				float rw_in = half_w - pad * 2.0f - 8.0f * s;
				float bx = rx + pad;
				float b_clr = bx + rw_in - 50.0f * s;
				float b_c = b_clr - 38.0f * s;
				float b_v = b_c - 38.0f * s;
				fs_art_draw_rounded_box(art, bx, ry, rw_in, row_h, 8.0f * s, T->surf_r, T->surf_g, T->surf_b, 232);
				fs_art_draw_rounded_outline(art, bx, ry, rw_in, row_h, 8.0f * s,
					be->blocked ? 239 : 245, be->blocked ? 68 : 166, be->blocked ? 68 : 35, 175);
				fs_art_draw_text(art, FS_FONT_BOLD, be->target_name[0] ? be->target_name : be->target_id,
					bx + 12.0f * s, ry + 8.0f * s, lu_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw_in - 142.0f * s);
				fs_art_draw_text(art, FS_FONT_REGULAR, sub_txt,
					bx + 12.0f * s, ry + 29.0f * s, lu_px(10.5f, s),
					be->blocked ? 248 : 245, be->blocked ? 113 : 166, be->blocked ? 113 : 35, 240, rw_in - 142.0f * s);
				fs_art_pill_button(art, b_v, ry + 14.0f * s, 32.0f * s, 26.0f * s, "V",
					lu_pt_in(mx, my, b_v, ry + 14.0f * s, 32.0f * s, 26.0f * s), vm, 245, 166, 35, lu_px(10.0f, s));
				fs_art_pill_button(art, b_c, ry + 14.0f * s, 32.0f * s, 26.0f * s, "C",
					lu_pt_in(mx, my, b_c, ry + 14.0f * s, 32.0f * s, 26.0f * s), cm, 167, 139, 250, lu_px(10.0f, s));
				fs_art_pill_button(art, b_clr, ry + 14.0f * s, 44.0f * s, 26.0f * s, be->blocked ? "CLR" : "BLK",
					lu_pt_in(mx, my, b_clr, ry + 14.0f * s, 44.0f * s, 26.0f * s), be->blocked, be->blocked ? 52 : 239, be->blocked ? 211 : 68, be->blocked ? 153 : 68, lu_px(9.5f, s));
			}
			lu_draw_scrollbar(art, rx + half_w - 10.0f * s, y0, body_h - floorf(52.0f * s), s,
				start, max_r, filt_n, 239, 68, 68);
		}
	}
}

int fs_live_ui_click_recent_blocked(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float top_y, float body_h,
	float mx, float my,
	char *out_toast,
	size_t toast_sz)
{
	float s = L->s;
	float gap = floorf(14.0f * s);
	float half_w = floorf((L->cw - gap) * 0.5f);
	float pad = floorf(14.0f * s);
	struct fs_recent_player prev_rec[3];
	struct fs_block_entry prev_blk[2];
	const struct fs_recent_player *recs = live->recent_players;
	const struct fs_block_entry *blks = live->blocks;
	int rec_n = live->recent_count;
	int blk_n = live->block_count;
	int i;

	if (rec_n == 0 && ui->preview_recent)
	{
		build_preview_recent(prev_rec, &rec_n);
		recs = prev_rec;
	}
	if (blk_n == 0 && ui->preview_recent)
	{
		build_preview_blocks(prev_blk, &blk_n);
		blks = prev_blk;
	}

	if (rec_n > 0)
	{
		float row_h = floorf(62.0f * s);
		float rgap = floorf(7.0f * s);
		float y0 = top_y + floorf(42.0f * s);
		int max_r = (int)((body_h - floorf(52.0f * s)) / (row_h + rgap));
		int start = ui->recent_scroll;
		if (max_r < 1) max_r = 1;
		if (start > rec_n - max_r) start = rec_n - max_r;
		if (start < 0) start = 0;

		for (i = 0; i < max_r && (start + i) < rec_n; i++)
		{
			const struct fs_recent_player *rp = &recs[start + i];
			float ry = y0 + (float)i * (row_h + rgap);
			float rw_in = half_w - pad * 2.0f - 8.0f * s;
			float bx = L->cx + pad;
			float btn_y = ry + row_h - floorf(26.0f * s);
			float bw = floorf((rw_in - 28.0f * s) / 5.0f);

			if (lu_pt_in(mx, my, bx + 6.0f * s, btn_y, bw, 21.0f * s))
			{
				fs_faberlive_friend_add(live, rp->peer_id);
				if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", rp->peer_name);
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in(mx, my, bx + 10.0f * s + bw, btn_y, bw, 21.0f * s))
			{
				snprintf(ui->dm_target_id, sizeof(ui->dm_target_id), "%s", rp->peer_id);
				snprintf(ui->dm_target_name, sizeof(ui->dm_target_name), "%s", rp->peer_name);
				ui->friends_subtab = 1;
				ui->dm_input_focus = 1;
				return FS_LIVE_ACT_NONE;
			}
			if (lu_pt_in(mx, my, bx + 14.0f * s + bw * 2.0f, btn_y, bw, 21.0f * s))
			{
				fs_faberlive_set_safety(live, rp->peer_id, rp->peer_name, 1, 0, 0);
				if (out_toast) snprintf(out_toast, toast_sz, "Voice-muted %s.", rp->peer_name);
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in(mx, my, bx + 18.0f * s + bw * 3.0f, btn_y, bw, 21.0f * s))
			{
				fs_faberlive_set_safety(live, rp->peer_id, rp->peer_name, 1, 1, 1);
				if (out_toast) snprintf(out_toast, toast_sz, "Blocked %s.", rp->peer_name);
				return FS_LIVE_ACT_TOAST;
			}
			if (lu_pt_in(mx, my, bx + 22.0f * s + bw * 4.0f, btn_y, bw, 21.0f * s))
			{
				fs_live_ui_open_report(ui, rp->peer_id, rp->peer_name, "profile", "");
				return FS_LIVE_ACT_NONE;
			}
		}
	}

	{
		float rx = L->cx + half_w + gap;
		float fgap = floorf(4.0f * s);
		float fw = floorf(48.0f * s);
		int filt_idx[FS_MAX_BLOCKS];
		int filt_n = 0;

		for (i = 0; i < 4; i++)
		{
			float fx = rx + half_w - pad - (float)(4 - i) * fw - (float)(3 - i) * fgap;
			if (lu_pt_in(mx, my, fx, top_y + 9.0f * s, fw, 22.0f * s))
			{
				ui->blocked_filter = i;
				ui->blocked_scroll = 0;
				return FS_LIVE_ACT_NONE;
			}
		}
		for (i = 0; i < blk_n && filt_n < FS_MAX_BLOCKS; i++)
		{
			const struct fs_block_entry *be = &blks[i];
			int vm = (be->blocked || be->mute_voice);
			int cm = (be->blocked || be->mute_chat);
			if (ui->blocked_filter == 1 && !vm) continue;
			if (ui->blocked_filter == 2 && !cm) continue;
			if (ui->blocked_filter == 3 && !be->blocked) continue;
			filt_idx[filt_n++] = i;
		}
		if (filt_n > 0)
		{
			float row_h = floorf(54.0f * s);
			float rgap = floorf(7.0f * s);
			float y0 = top_y + floorf(42.0f * s);
			int max_r = (int)((body_h - floorf(52.0f * s)) / (row_h + rgap));
			int start = ui->blocked_scroll;
			if (max_r < 1) max_r = 1;
			if (start > filt_n - max_r) start = filt_n - max_r;
			if (start < 0) start = 0;

			for (i = 0; i < max_r && (start + i) < filt_n; i++)
			{
				const struct fs_block_entry *be = &blks[filt_idx[start + i]];
				int vm = be->blocked ? 1 : be->mute_voice;
				int cm = be->blocked ? 1 : be->mute_chat;
				float ry = y0 + (float)i * (row_h + rgap);
				float rw_in = half_w - pad * 2.0f - 8.0f * s;
				float bx = rx + pad;
				float b_clr = bx + rw_in - 50.0f * s;
				float b_c = b_clr - 38.0f * s;
				float b_v = b_c - 38.0f * s;
				if (lu_pt_in(mx, my, b_v, ry + 14.0f * s, 32.0f * s, 26.0f * s))
				{
					if (!ui->preview_recent) fs_faberlive_set_safety(live, be->target_id, be->target_name, !vm, cm, 0);
					if (out_toast) snprintf(out_toast, toast_sz, !vm ? "Voice-muted %s." : "Voice-unmuted %s.", be->target_name);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, b_c, ry + 14.0f * s, 32.0f * s, 26.0f * s))
				{
					if (!ui->preview_recent) fs_faberlive_set_safety(live, be->target_id, be->target_name, vm, !cm, 0);
					if (out_toast) snprintf(out_toast, toast_sz, !cm ? "Chat-muted %s." : "Chat-unmuted %s.", be->target_name);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, b_clr, ry + 14.0f * s, 44.0f * s, 26.0f * s))
				{
					if (!ui->preview_recent)
					{
						if (be->blocked)
							fs_faberlive_set_safety(live, be->target_id, be->target_name, 0, 0, 0);
						else
							fs_faberlive_set_safety(live, be->target_id, be->target_name, 1, 1, 1);
					}
					if (out_toast) snprintf(out_toast, toast_sz, be->blocked ? "Cleared safety entry for %s." : "Blocked %s.", be->target_name);
					return FS_LIVE_ACT_TOAST;
				}
			}
		}
	}
	return FS_LIVE_ACT_NONE;
}
