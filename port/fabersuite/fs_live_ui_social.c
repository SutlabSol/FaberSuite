#include "fs_live_ui_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int is_sender_chat_muted(const struct fs_faberlive_state *live, const char *sender_name)
{
	int i;
	if (!live || !sender_name || !sender_name[0]) return 0;
	for (i = 0; i < live->block_count && i < FS_MAX_BLOCKS; i++)
	{
		if ((live->blocks[i].blocked || live->blocks[i].mute_chat) &&
			((live->blocks[i].target_name[0] && _stricmp(live->blocks[i].target_name, sender_name) == 0) ||
			 _stricmp(live->blocks[i].target_id, sender_name) == 0))
			return 1;
	}
	return 0;
}

void lu_compute_chat_room_pills(const struct fs_live_layout *L, SDL_FRect out_rc[FS_ROOM_COUNT])
{
	float s = L->s;
	float gap = floorf(5.0f * s);
	float avail = L->cw - gap * (float)(FS_ROOM_COUNT - 1);
	int weights[FS_ROOM_COUNT], wsum = 0, i;
	float x = L->cx;
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const char *lbl = fs_faberlive_room_get(i)->short_label;
		weights[i] = (int)strlen(lbl ? lbl : "room") + 4;
		wsum += weights[i];
	}
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		float rw = (i == FS_ROOM_COUNT - 1)
			? (L->cx + L->cw - x)
			: floorf(avail * (float)weights[i] / (float)wsum);
		out_rc[i] = (SDL_FRect){ x, L->cy, rw, floorf(34.0f * s) };
		x += rw + gap;
	}
}

int fs_live_ui_chat_unread_total(const struct fs_live_ui_state *ui)
{
	int i, sum = 0;
	if (!ui) return 0;
	for (i = 0; i < FS_ROOM_COUNT; i++)
		sum += ui->chat_unread[i];
	return sum;
}

static int estimate_msg_lines(
	struct fs_art_ctx *art,
	int px_size,
	float max_w,
	const struct fs_chat_entry *msg)
{
	char sender_prefix[56];
	float pw, avail;
	int lines = 0;
	const char *p;
	if (!msg || !msg->body[0]) return 1;
	snprintf(sender_prefix, sizeof(sender_prefix), "%s: ", msg->sender_name[0] ? msg->sender_name : "Spartan");
	pw = (float)fs_art_measure_text(art, FS_FONT_BOLD, px_size, sender_prefix);
	avail = max_w - pw;
	if (avail < 60.0f) avail = max_w;
	if ((float)fs_art_measure_text(art, FS_FONT_REGULAR, px_size, msg->body) <= avail)
		return 1;
	p = msg->body;
	lines = 1;
	while (*p && lines < 4)
	{
		float cur_w = (lines == 1 && avail < max_w) ? avail : (max_w - 10.0f);
		char buf[220];
		size_t len = strlen(p), fit;
		if (len >= sizeof(buf)) len = sizeof(buf) - 1;
		memcpy(buf, p, len);
		buf[len] = '\0';
		if ((float)fs_art_measure_text(art, FS_FONT_REGULAR, px_size, buf) <= cur_w)
			break;
		fit = len;
		while (fit > 6)
		{
			size_t cand = fit - 1;
			buf[cand] = '\0';
			if ((float)fs_art_measure_text(art, FS_FONT_REGULAR, px_size, buf) <= cur_w)
			{
				size_t ws = cand;
				while (ws > 4 && buf[ws - 1] != ' ') ws--;
				fit = (ws > 4) ? ws : cand;
				break;
			}
			fit = cand;
		}
		p += fit;
		while (*p == ' ') p++;
		if (*p) lines++;
	}
	return lines;
}

void fs_live_ui_render_friends(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float stab_h = floorf(32.0f * s);
	float stab_gap = floorf(8.0f * s);
	float stab_w = floorf((L->cw - stab_gap * 2.0f) / 3.0f);
	float body_y = L->cy + stab_h + floorf(10.0f * s);
	float body_h = L->ch - stab_h - floorf(10.0f * s);
	float add_h = floorf(40.0f * s);
	float add_btn_w = floorf(142.0f * s);
	float req_h = (live->request_count > 0) ? floorf(52.0f * s) : 0.0f;
	float top_off = add_h + (req_h > 0.0f ? req_h + floorf(8.0f * s) : 0.0f) + floorf(10.0f * s);
	float half_w = floorf((L->cw - floorf(14.0f * s)) * 0.5f);
	float col_y = body_y + top_off;
	float col_h = body_h - top_off;
	int gp_active = (ui->overlay_active && ui->guide_sub_open && ui->guide_focus_zone == 1) ? 1 : 0;
	int i;
	char hdr[96], line[180], msg_lbl[40];
	int unr = (ui->preview_messages && live->dm_inbox_count == 0) ? 2 : live->dm_unread_count;

	/* 3-Subtab Bar: Friends & Online | Messages (N) | Recent & Blocked */
	if (unr > 0) snprintf(msg_lbl, sizeof(msg_lbl), "MESSAGES (%d)", unr);
	else snprintf(msg_lbl, sizeof(msg_lbl), "MESSAGES & VOICE");
	fs_art_pill_button(art, L->cx, L->cy, stab_w, stab_h, "FRIENDS & ONLINE",
		lu_pt_in(mx, my, L->cx, L->cy, stab_w, stab_h), ui->friends_subtab == 0, 34, 197, 94, lu_px(11.5f, s));
	fs_art_pill_button(art, L->cx + stab_w + stab_gap, L->cy, stab_w, stab_h, msg_lbl,
		lu_pt_in(mx, my, L->cx + stab_w + stab_gap, L->cy, stab_w, stab_h), ui->friends_subtab == 1, 56, 189, 248, lu_px(11.5f, s));
	fs_art_pill_button(art, L->cx + (stab_w + stab_gap) * 2.0f, L->cy, L->cw - (stab_w + stab_gap) * 2.0f, stab_h, "RECENT & BLOCKED",
		lu_pt_in(mx, my, L->cx + (stab_w + stab_gap) * 2.0f, L->cy, L->cw - (stab_w + stab_gap) * 2.0f, stab_h), ui->friends_subtab == 2, 245, 166, 35, lu_px(11.5f, s));

	if (ui->friends_subtab == 1)
	{
		fs_live_ui_render_messages(art, ui, live, L, body_y, body_h, mx, my);
		return;
	}
	if (ui->friends_subtab == 2)
	{
		fs_live_ui_render_recent_blocked(art, ui, live, L, body_y, body_h, mx, my);
		return;
	}

	fs_art_draw_glass_panel(art, L->cx, body_y, L->cw - add_btn_w - 10.0f * s, add_h, 10.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 242,
		ui->friend_input_focus ? 34 : T->border_r, ui->friend_input_focus ? 197 : T->border_g,
		ui->friend_input_focus ? 94 : T->border_b, 220, ui->friend_input_focus);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		ui->friend_input[0] ? ui->friend_input : "Enter Friend Code (FBR-XXXX) or Gamertag to add friend...",
		L->cx + floorf(14.0f * s), body_y + floorf(10.0f * s), lu_px(13.5f, s),
		ui->friend_input[0] ? T->txt_r : T->mut_r, ui->friend_input[0] ? T->txt_g : T->mut_g,
		ui->friend_input[0] ? T->txt_b : T->mut_b, 255, L->cw - add_btn_w - floorf(38.0f * s));
	fs_art_button(art, L->cx + L->cw - add_btn_w, body_y, add_btn_w, add_h, "ADD FRIEND",
		lu_pt_in(mx, my, L->cx + L->cw - add_btn_w, body_y, add_btn_w, add_h), 1, 34, 197, 94, lu_px(12.5f, s));

	if (live->request_count > 0)
	{
		float ry = body_y + add_h + floorf(8.0f * s);
		const struct fs_friend_request *rq = &live->requests[0];
		fs_art_draw_glass_panel(art, L->cx, ry, L->cw, req_h, 10.0f * s, T->surf_r, T->surf_g, T->surf_b, 236, 34, 197, 94, 210, 0);
		snprintf(line, sizeof(line), "FRIEND REQUEST (%d): %s  [%s]", live->request_count, rq->gamertag, rq->friend_code);
		fs_art_draw_text(art, FS_FONT_BOLD, line, L->cx + 14.0f * s, ry + 15.0f * s, lu_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 255, L->cw - 246.0f * s);
		fs_art_button(art, L->cx + L->cw - 216.0f * s, ry + 10.0f * s, 98.0f * s, 30.0f * s, "ACCEPT",
			lu_pt_in(mx, my, L->cx + L->cw - 216.0f * s, ry + 10.0f * s, 98.0f * s, 30.0f * s), 1, 34, 197, 94, lu_px(12.0f, s));
		fs_art_pill_button(art, L->cx + L->cw - 110.0f * s, ry + 10.0f * s, 96.0f * s, 30.0f * s, "DECLINE",
			lu_pt_in(mx, my, L->cx + L->cw - 110.0f * s, ry + 10.0f * s, 96.0f * s, 30.0f * s), 0, 239, 68, 68, lu_px(12.0f, s));
	}

	/* Left: Friends List */
	fs_art_draw_glass_panel(art, L->cx, col_y, half_w, col_h, 12.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 236,
		(gp_active && ui->sub_focus_col == 0) ? 56 : 34,
		(gp_active && ui->sub_focus_col == 0) ? 189 : 197,
		(gp_active && ui->sub_focus_col == 0) ? 248 : 94,
		(gp_active && ui->sub_focus_col == 0) ? 235 : 165, 0);
	snprintf(hdr, sizeof(hdr), "MY FRIENDS (%d)", live->friend_count);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 16.0f * s, col_y + 12.0f * s, lu_px(14.5f, s), 34, 197, 94, 255, half_w - 32.0f * s);
	if (live->friend_count == 0)
	{
		snprintf(line, sizeof(line), "Your Friend Code: %s  -  Share it or add a Spartan above.", live->friend_code);
		lu_draw_text_wrapped_2(art, FS_FONT_REGULAR, line, L->cx + 16.0f * s, col_y + 46.0f * s,
			lu_px(13.5f, s), T->mut_r, T->mut_g, T->mut_b, half_w - 32.0f * s, floorf(20.0f * s), NULL);
	}
	else
	{
		int max_r = (int)((col_h - 48.0f * s) / (60.0f * s));
		int start = ui->friends_scroll;
		if (max_r < 1) max_r = 1;
		if (start > live->friend_count - max_r) start = live->friend_count - max_r;
		if (start < 0) start = 0;
		for (i = 0; i < max_r && (start + i) < live->friend_count; i++)
		{
			int fidx = start + i;
			const struct fs_friend_entry *fe = &live->friends[fidx];
			float ry = col_y + 42.0f * s + (float)i * (60.0f * s);
			float rw = half_w - 34.0f * s;
			int foc = (gp_active && ui->sub_focus_col == 0 && ui->sub_focus_idx == fidx);
			int can_join = (fe->online && fe->joinable && fe->join_address[0]);
			float bx_right = L->cx + 14.0f * s + rw - 8.0f * s;
			float text_reserve = can_join ? 198.0f : 142.0f;
			int saf_open = (ui->friends_safety_idx == fidx);

			fs_art_draw_glass_panel(art, L->cx + 14.0f * s, ry, rw, 52.0f * s, 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 232,
				foc ? 56 : (fe->online ? 34 : T->border_r),
				foc ? 189 : (fe->online ? 197 : T->border_g),
				foc ? 248 : (fe->online ? 94 : T->border_b),
				foc ? 255 : 170, foc);
			fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag[0] ? fe->gamertag : fe->player_id,
				L->cx + 26.0f * s, ry + 7.0f * s, lu_px(14.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - text_reserve * s);
			if (fe->motto[0])
				snprintf(line, sizeof(line), "\"%s\"", fe->motto);
			else
				snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : (fe->online ? "fabersuite" : "offline"), fe->activity);
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				L->cx + 26.0f * s, ry + 27.0f * s, lu_px(12.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - text_reserve * s);

			if (saf_open)
			{
				int vm = fs_faberlive_is_voice_muted(live, fe->player_id);
				int cm = fs_faberlive_is_chat_muted(live, fe->player_id);
				float sx = L->cx + 18.0f * s;
				float sw = floorf((rw - 46.0f * s) * 0.25f);
				fs_art_draw_rounded_box(art, L->cx + 15.0f * s, ry + 2.0f * s, rw - 2.0f * s, 48.0f * s, 7.0f * s, 10, 18, 30, 242);
				fs_art_pill_button(art, sx, ry + 13.0f * s, sw, 26.0f * s, vm ? "V:OFF" : "V-MUTE",
					lu_pt_in(mx, my, sx, ry + 13.0f * s, sw, 26.0f * s), vm, 245, 166, 35, lu_px(9.5f, s));
				fs_art_pill_button(art, sx + sw + 4.0f * s, ry + 13.0f * s, sw, 26.0f * s, cm ? "C:OFF" : "C-MUTE",
					lu_pt_in(mx, my, sx + sw + 4.0f * s, ry + 13.0f * s, sw, 26.0f * s), cm, 167, 139, 250, lu_px(9.5f, s));
				fs_art_pill_button(art, sx + (sw + 4.0f * s) * 2.0f, ry + 13.0f * s, sw, 26.0f * s, "BLOCK",
					lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 2.0f, ry + 13.0f * s, sw, 26.0f * s), 0, 239, 68, 68, lu_px(9.5f, s));
				fs_art_pill_button(art, sx + (sw + 4.0f * s) * 3.0f, ry + 13.0f * s, sw - 22.0f * s, 26.0f * s, "RPT",
					lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 3.0f, ry + 13.0f * s, sw - 22.0f * s, 26.0f * s), 0, 248, 113, 113, lu_px(9.5f, s));
				fs_art_pill_button(art, L->cx + 14.0f * s + rw - 28.0f * s, ry + 13.0f * s, 22.0f * s, 26.0f * s, "X",
					lu_pt_in(mx, my, L->cx + 14.0f * s + rw - 28.0f * s, ry + 13.0f * s, 22.0f * s, 26.0f * s), 0, 148, 163, 184, lu_px(9.5f, s));
			}
			else
			{
				bx_right -= 24.0f * s;
				fs_art_pill_button(art, bx_right, ry + 13.0f * s, 24.0f * s, 26.0f * s, "...",
					lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 24.0f * s, 26.0f * s), 0, 148, 163, 184, lu_px(10.0f, s));
				bx_right -= 50.0f * s;
				fs_art_pill_button(art, bx_right, ry + 13.0f * s, 46.0f * s, 26.0f * s, "MSG",
					lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 46.0f * s, 26.0f * s), 0, 56, 189, 248, lu_px(10.5f, s));
				bx_right -= 48.0f * s;
				fs_art_pill_button(art, bx_right, ry + 13.0f * s, 44.0f * s, 26.0f * s, "INV",
					lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 44.0f * s, 26.0f * s), 0, 245, 166, 35, lu_px(10.5f, s));
				if (can_join)
				{
					bx_right -= 52.0f * s;
					fs_art_pill_button(art, bx_right, ry + 13.0f * s, 48.0f * s, 26.0f * s, "JOIN",
						lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 48.0f * s, 26.0f * s), 1, 34, 197, 94, lu_px(10.5f, s));
				}
			}
		}
		lu_draw_scrollbar(art, L->cx + half_w - floorf(12.0f * s), col_y + 42.0f * s, col_h - 54.0f * s, s,
			start, max_r, live->friend_count, 34, 197, 94);
	}

	/* Right: Online Spartans Roster (excludes yourself) */
	{
		int other_idx[FS_MAX_FRIENDS];
		int other_n = lu_collect_other_online(live, other_idx);
		float rx = L->cx + half_w + floorf(14.0f * s);
		int max_r = (int)((col_h - 48.0f * s) / (58.0f * s));
		if (max_r < 1) max_r = 1;
		fs_art_draw_glass_panel(art, rx, col_y, half_w, col_h, 12.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236,
			(gp_active && ui->sub_focus_col == 1) ? 56 : T->pri_r,
			(gp_active && ui->sub_focus_col == 1) ? 189 : T->pri_g,
			(gp_active && ui->sub_focus_col == 1) ? 248 : T->pri_b,
			(gp_active && ui->sub_focus_col == 1) ? 235 : 165, 0);
		snprintf(hdr, sizeof(hdr), "ONLINE SPARTANS (%d)", other_n);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, rx + 16.0f * s, col_y + 12.0f * s, lu_px(15.5f, s), T->pri_r, T->pri_g, T->pri_b, 255, half_w - 32.0f * s);
		if (other_n == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, "No other Spartans online right now.",
				rx + 16.0f * s, col_y + 46.0f * s, lu_px(14.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, half_w - 32.0f * s);
		}
		else
		{
			int start = ui->online_scroll;
			if (start > other_n - max_r) start = other_n - max_r;
			if (start < 0) start = 0;
			for (i = 0; i < max_r && (start + i) < other_n; i++)
			{
				int oidx = start + i;
				const struct fs_friend_entry *fe = &live->online_players[other_idx[oidx]];
				int is_fr = lu_is_existing_friend(live, fe);
				int foc = (gp_active && ui->sub_focus_col == 1 && ui->sub_focus_idx == oidx);
				int saf_open = (ui->friends_safety_idx == (1000 + oidx));
				float ry = col_y + 42.0f * s + (float)i * (58.0f * s);
				float rw = half_w - 34.0f * s;
				fs_art_draw_glass_panel(art, rx + 14.0f * s, ry, rw, 50.0f * s, 8.0f * s,
					T->surf_r, T->surf_g, T->surf_b, 232,
					foc ? 56 : T->pri_r, foc ? 189 : T->pri_g, foc ? 248 : T->pri_b,
					foc ? 255 : 145, foc);
				if (saf_open)
				{
					int vm = fs_faberlive_is_voice_muted(live, fe->player_id);
					int cm = fs_faberlive_is_chat_muted(live, fe->player_id);
					float sx = rx + 18.0f * s;
					float sw = floorf((rw - 46.0f * s) * 0.25f);
					fs_art_draw_rounded_box(art, rx + 15.0f * s, ry + 2.0f * s, rw - 2.0f * s, 46.0f * s, 7.0f * s, 10, 18, 30, 242);
					fs_art_pill_button(art, sx, ry + 12.0f * s, sw, 26.0f * s, vm ? "V:OFF" : "V-MUTE",
						lu_pt_in(mx, my, sx, ry + 12.0f * s, sw, 26.0f * s), vm, 245, 166, 35, lu_px(9.5f, s));
					fs_art_pill_button(art, sx + sw + 4.0f * s, ry + 12.0f * s, sw, 26.0f * s, cm ? "C:OFF" : "C-MUTE",
						lu_pt_in(mx, my, sx + sw + 4.0f * s, ry + 12.0f * s, sw, 26.0f * s), cm, 167, 139, 250, lu_px(9.5f, s));
					fs_art_pill_button(art, sx + (sw + 4.0f * s) * 2.0f, ry + 12.0f * s, sw, 26.0f * s, "BLOCK",
						lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 2.0f, ry + 12.0f * s, sw, 26.0f * s), 0, 239, 68, 68, lu_px(9.5f, s));
					fs_art_pill_button(art, sx + (sw + 4.0f * s) * 3.0f, ry + 12.0f * s, sw - 22.0f * s, 26.0f * s, "RPT",
						lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 3.0f, ry + 12.0f * s, sw - 22.0f * s, 26.0f * s), 0, 248, 113, 113, lu_px(9.5f, s));
					fs_art_pill_button(art, rx + 14.0f * s + rw - 28.0f * s, ry + 12.0f * s, 22.0f * s, 26.0f * s, "X",
						lu_pt_in(mx, my, rx + 14.0f * s + rw - 28.0f * s, ry + 12.0f * s, 22.0f * s, 26.0f * s), 0, 148, 163, 184, lu_px(9.5f, s));
				}
				else
				{
					fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag[0] ? fe->gamertag : fe->player_id,
						rx + 26.0f * s, ry + 7.0f * s, lu_px(15.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, rw - 134.0f * s);
					snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : "faberce", fe->activity);
					fs_art_draw_text(art, FS_FONT_REGULAR, line,
						rx + 26.0f * s, ry + 27.0f * s, lu_px(13.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, rw - 134.0f * s);
					fs_art_pill_button(art, rx + 14.0f * s + rw - 30.0f * s, ry + 11.0f * s, 24.0f * s, 28.0f * s, "...",
						lu_pt_in(mx, my, rx + 14.0f * s + rw - 30.0f * s, ry + 11.0f * s, 24.0f * s, 28.0f * s), 0, 148, 163, 184, lu_px(10.0f, s));
					if (is_fr)
					{
						fs_art_draw_pill(art, rx + 14.0f * s + rw - 108.0f * s, ry + 11.0f * s, 72.0f * s, 28.0f * s, "FRIEND",
							T->chrome_r, T->chrome_g, T->chrome_b, 210, T->border_r, T->border_g, T->border_b, 170,
							T->mut_r, T->mut_g, T->mut_b, 1, lu_px(11.5f, s));
					}
					else
					{
						fs_art_pill_button(art, rx + 14.0f * s + rw - 108.0f * s, ry + 11.0f * s, 72.0f * s, 28.0f * s, "+ ADD",
							lu_pt_in(mx, my, rx + 14.0f * s + rw - 108.0f * s, ry + 11.0f * s, 72.0f * s, 28.0f * s), 0, 34, 197, 94, lu_px(11.5f, s));
					}
				}
			}
			lu_draw_scrollbar(art, rx + half_w - floorf(12.0f * s), col_y + 42.0f * s, col_h - 54.0f * s, s,
				start, max_r, other_n, T->pri_r, T->pri_g, T->pri_b);
		}
	}
}

void fs_live_ui_render_chat(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	float s = L->s;
	float room_h = floorf(34.0f * s);
	float left_w = floorf(L->cw * 0.71f);
	float right_x = L->cx + left_w + floorf(14.0f * s);
	float right_w = L->cw - left_w - floorf(14.0f * s);
	float chat_y = L->cy + room_h + floorf(12.0f * s);
	float input_h = floorf(42.0f * s);
	float log_h = L->ch - room_h - floorf(12.0f * s) - input_h - floorf(10.0f * s);
	float input_y = chat_y + log_h + floorf(10.0f * s);
	float send_w = floorf(108.0f * s);
	SDL_FRect room_rc[FS_ROOM_COUNT];
	int i;
	char hdr[112], line[260];

	lu_compute_chat_room_pills(L, room_rc);
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(i);
		char rlbl[48];
		if (ui->chat_unread[i] > 0 && i != live->selected_room)
			snprintf(rlbl, sizeof(rlbl), "%s (%d)", rm->short_label, ui->chat_unread[i]);
		else
			snprintf(rlbl, sizeof(rlbl), "%s", rm->short_label);
		fs_art_pill_button(art, room_rc[i].x, room_rc[i].y, room_rc[i].w, room_rc[i].h, rlbl,
			lu_pt_in_rc(mx, my, &room_rc[i]), i == live->selected_room,
			(ui->chat_unread[i] > 0 && i != live->selected_room) ? 52 : 167,
			(ui->chat_unread[i] > 0 && i != live->selected_room) ? 211 : 139,
			(ui->chat_unread[i] > 0 && i != live->selected_room) ? 153 : 250,
			lu_px(12.0f, s));
	}

	/* Left: Room Chat Log */
	fs_art_draw_glass_panel(art, L->cx, chat_y, left_w, log_h, 11.0f * s,
		T->panel_r, T->panel_g, T->panel_b, 238, 167, 139, 250, 175, 0);
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(live->selected_room);
		int msg_px = lu_px(15.5f, s);
		float line_step = floorf(23.0f * s);
		float y_top = chat_y + floorf(42.0f * s);
		float y_lim = chat_y + log_h - floorf(16.0f * s);
		float body_max_w = left_w - floorf(44.0f * s);
		int start = 0;
		int vis_lines = (int)((y_lim - y_top) / line_step);
		if (vis_lines < 1) vis_lines = 1;

		snprintf(hdr, sizeof(hdr), "ROOM %s   |   %d online", rm->label, live->online_count);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 16.0f * s, chat_y + 12.0f * s, lu_px(15.0f, s), 167, 139, 250, 255, left_w - 134.0f * s);
		fs_art_pill_button(art, L->cx + left_w - 112.0f * s, chat_y + 9.0f * s, 98.0f * s, 24.0f * s,
			ui->chat_peek_muted ? "HIDE MUTED" : "PEEK MUTED",
			lu_pt_in(mx, my, L->cx + left_w - 112.0f * s, chat_y + 9.0f * s, 98.0f * s, 24.0f * s),
			ui->chat_peek_muted, 245, 166, 35, lu_px(10.0f, s));

		if (live->message_count == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, "No messages in this room yet. Type below and press Enter to send!",
				L->cx + 16.0f * s, chat_y + 46.0f * s, lu_px(16.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, body_max_w);
		}
		else
		{
			int used_total = 0;
			int vis_msgs = 0;
			float y_cur;

			/* Determine start index: pinned-to-bottom walks backward from latest message */
			if (ui->chat_pinned_bottom)
			{
				int k = live->message_count - 1;
				while (k >= 0)
				{
					int ln = estimate_msg_lines(art, msg_px, body_max_w, &live->messages[k]);
					if (used_total > 0 && (used_total + ln) > vis_lines)
						break;
					used_total += ln;
					start = k;
					k--;
				}
			}
			else
			{
				start = ui->chat_scroll;
				if (start < 0) start = 0;
				if (start >= live->message_count) start = live->message_count - 1;
			}

			y_cur = y_top;
			for (i = start; i < live->message_count && y_cur + line_step <= y_lim; i++)
			{
				const struct fs_chat_entry *me = &live->messages[i];
				int is_muted_msg = is_sender_chat_muted(live, me->sender_name);
				char prefix[56];
				float pw, bx;
				int used = 1;
				if (is_muted_msg && !ui->chat_peek_muted)
					continue;
				snprintf(prefix, sizeof(prefix), "%s: ", me->sender_name[0] ? me->sender_name : "Spartan");
				pw = (float)fs_art_measure_text(art, FS_FONT_BOLD, msg_px, prefix);
				fs_art_draw_text(art, FS_FONT_BOLD, prefix, L->cx + 16.0f * s, y_cur, msg_px,
					is_muted_msg ? 148 : 167, is_muted_msg ? 163 : 139, is_muted_msg ? 184 : 250, is_muted_msg ? 150 : 255, body_max_w);
				bx = L->cx + 16.0f * s + pw;
				if (is_muted_msg)
				{
					fs_art_draw_text(art, FS_FONT_REGULAR, "[Muted — click PEEK MUTED to hide]", bx, y_cur, msg_px,
						T->mut_r, T->mut_g, T->mut_b, 160, body_max_w - pw);
					used = 1;
				}
				else if (pw < body_max_w - 60.0f)
				{
					lu_draw_text_wrapped_n(art, FS_FONT_REGULAR, me->body, bx, y_cur, msg_px,
						T->txt_r, T->txt_g, T->txt_b, body_max_w - pw, line_step, 4, &used);
				}
				else
				{
					lu_draw_text_wrapped_n(art, FS_FONT_REGULAR, me->body, L->cx + 26.0f * s, y_cur + line_step, msg_px,
						T->txt_r, T->txt_g, T->txt_b, body_max_w - 10.0f, line_step, 3, &used);
					used += 1;
				}
				y_cur += (float)used * line_step + 4.0f * s;
				vis_msgs++;
			}

			lu_draw_scrollbar(art, L->cx + left_w - floorf(12.0f * s), y_top, y_lim - y_top, s,
				start, vis_msgs > 0 ? vis_msgs : 1, live->message_count, 167, 139, 250);

			if (!ui->chat_pinned_bottom && start + vis_msgs < live->message_count)
			{
				float jw = floorf(96.0f * s), jh = floorf(26.0f * s);
				float jx = L->cx + left_w - jw - floorf(20.0f * s);
				float jy = chat_y + log_h - jh - floorf(10.0f * s);
				fs_art_pill_button(art, jx, jy, jw, jh, "v LATEST",
					lu_pt_in(mx, my, jx, jy, jw, jh), 1, 167, 139, 250, lu_px(11.0f, s));
			}
		}
	}

	/* Chat Input & SEND */
	fs_art_draw_glass_panel(art, L->cx, input_y, left_w - send_w - 8.0f * s, input_h, 9.0f * s,
		T->surf_r, T->surf_g, T->surf_b, 246, 167, 139, 250, 195, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		ui->chat_input[0] ? ui->chat_input : "Type message into active room (Enter to send)...",
		L->cx + 14.0f * s, input_y + 11.0f * s, lu_px(15.5f, s),
		ui->chat_input[0] ? T->txt_r : T->mut_r, ui->chat_input[0] ? T->txt_g : T->mut_g,
		ui->chat_input[0] ? T->txt_b : T->mut_b, 255, left_w - send_w - 32.0f * s);
	fs_art_button(art, L->cx + left_w - send_w, input_y, send_w, input_h, "SEND",
		lu_pt_in(mx, my, L->cx + left_w - send_w, input_y, send_w, input_h), 1, 167, 139, 250, lu_px(13.5f, s));

	/* Right: Channel Roster + Selected Player Action Card */
	{
		float panel_h = L->ch - room_h - floorf(12.0f * s);
		float card_h = (ui->chat_selected_player >= 0 && ui->chat_selected_player < live->online_player_count) ? floorf(134.0f * s) : 0.0f;
		float roster_lim = chat_y + panel_h - card_h - floorf(14.0f * s);
		fs_art_draw_glass_panel(art, right_x, chat_y, right_w, panel_h, 11.0f * s,
			T->panel_r, T->panel_g, T->panel_b, 236, T->pri_r, T->pri_g, T->pri_b, 160, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "SPARTANS IN CHANNEL", right_x + 14.0f * s, chat_y + 12.0f * s, lu_px(14.0f, s), T->pri_r, T->pri_g, T->pri_b, 255, right_w - 28.0f * s);
		if (live->online_player_count == 0)
		{
			snprintf(line, sizeof(line), "%s (You)", live->gamertag[0] ? live->gamertag : "Spartan");
			fs_art_draw_text(art, FS_FONT_REGULAR, line, right_x + 14.0f * s, chat_y + 44.0f * s, lu_px(14.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, right_w - 28.0f * s);
		}
		else
		{
			int max_r = (int)((roster_lim - (chat_y + 40.0f * s)) / floorf(28.0f * s));
			int shown;
			if (max_r < 1) max_r = 1;
			shown = live->online_player_count < max_r ? live->online_player_count : max_r;
			for (i = 0; i < shown; i++)
			{
				const struct fs_friend_entry *fe = &live->online_players[i];
				int is_self = fs_faberlive_is_self_id(live, fe->player_id, fe->friend_code, fe->gamertag);
				float ry = chat_y + 40.0f * s + (float)i * floorf(28.0f * s);
				int hov = (!is_self && lu_pt_in(mx, my, right_x + 8.0f * s, ry, right_w - 16.0f * s, floorf(25.0f * s)));
				int sel = (!is_self && ui->chat_selected_player == i);
				if (hov || sel)
				{
					fs_art_draw_rounded_box(art, right_x + 8.0f * s, ry, right_w - 16.0f * s, floorf(25.0f * s), 5.0f * s,
						sel ? 167 : 255, sel ? 139 : 255, sel ? 250 : 255, sel ? 70 : 22);
				}
				snprintf(line, sizeof(line), "[%s] %s%s", fe->active_game[0] ? fe->active_game : "faberce", fe->gamertag, is_self ? " (You)" : "");
				fs_art_draw_text(art, (sel || is_self) ? FS_FONT_BOLD : FS_FONT_REGULAR, line,
					right_x + 14.0f * s, ry + 3.0f * s, lu_px(13.5f, s),
					is_self ? T->pri_r : T->txt_r, is_self ? T->pri_g : T->txt_g, is_self ? T->pri_b : T->txt_b, 255, right_w - 28.0f * s);
			}
		}
		if (card_h > 0.0f)
		{
			const struct fs_friend_entry *fe = &live->online_players[ui->chat_selected_player];
			int is_fr = lu_is_existing_friend(live, fe);
			int vm = fs_faberlive_is_voice_muted(live, fe->player_id);
			int cm = fs_faberlive_is_chat_muted(live, fe->player_id);
			int bl = fs_faberlive_is_blocked(live, fe->player_id);
			float cy = chat_y + panel_h - card_h - floorf(8.0f * s);
			float cx = right_x + floorf(8.0f * s);
			float cw = right_w - floorf(16.0f * s);
			float bh = floorf(26.0f * s);
			float by2 = cy + card_h - bh - floorf(8.0f * s);
			float by1 = by2 - bh - floorf(6.0f * s);
			float bw = floorf((cw - floorf(22.0f * s)) * 0.5f);
			float bw4 = floorf((cw - floorf(28.0f * s)) * 0.25f);
			fs_art_draw_glass_panel(art, cx, cy, cw, card_h, 8.0f * s,
				T->surf_r, T->surf_g, T->surf_b, 245, 167, 139, 250, 210, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag, cx + 10.0f * s, cy + 10.0f * s, lu_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 36.0f * s);
			fs_art_draw_text(art, FS_FONT_REGULAR, fe->active_game[0] ? fe->active_game : "faberce",
				cx + 10.0f * s, cy + 30.0f * s, lu_px(11.0f, s), T->mut_r, T->mut_g, T->mut_b, 255, cw - 20.0f * s);
			fs_art_pill_button(art, cx + cw - floorf(26.0f * s), cy + 6.0f * s, floorf(20.0f * s), floorf(20.0f * s), "X",
				lu_pt_in(mx, my, cx + cw - floorf(26.0f * s), cy + 6.0f * s, floorf(20.0f * s), floorf(20.0f * s)), 0, 239, 68, 68, lu_px(10.0f, s));
			if (is_fr)
			{
				fs_art_draw_pill(art, cx + 8.0f * s, by1, bw, bh, "FRIEND",
					T->chrome_r, T->chrome_g, T->chrome_b, 210, T->border_r, T->border_g, T->border_b, 170,
					T->mut_r, T->mut_g, T->mut_b, 1, lu_px(10.5f, s));
			}
			else
			{
				fs_art_pill_button(art, cx + 8.0f * s, by1, bw, bh, "+ ADD",
					lu_pt_in(mx, my, cx + 8.0f * s, by1, bw, bh), 0, 34, 197, 94, lu_px(10.5f, s));
			}
			fs_art_pill_button(art, cx + 14.0f * s + bw, by1, bw, bh, "@MENTION",
				lu_pt_in(mx, my, cx + 14.0f * s + bw, by1, bw, bh), 0, 167, 139, 250, lu_px(10.5f, s));

			fs_art_pill_button(art, cx + 8.0f * s, by2, bw4, bh, vm ? "V:OFF" : "V-MUTE",
				lu_pt_in(mx, my, cx + 8.0f * s, by2, bw4, bh), vm, 245, 166, 35, lu_px(9.0f, s));
			fs_art_pill_button(art, cx + 12.0f * s + bw4, by2, bw4, bh, cm ? "C:OFF" : "C-MUTE",
				lu_pt_in(mx, my, cx + 12.0f * s + bw4, by2, bw4, bh), cm, 167, 139, 250, lu_px(9.0f, s));
			fs_art_pill_button(art, cx + 16.0f * s + bw4 * 2.0f, by2, bw4, bh, bl ? "UNBLK" : "BLOCK",
				lu_pt_in(mx, my, cx + 16.0f * s + bw4 * 2.0f, by2, bw4, bh), bl, 239, 68, 68, lu_px(9.0f, s));
			fs_art_pill_button(art, cx + 20.0f * s + bw4 * 3.0f, by2, bw4, bh, "REPORT",
				lu_pt_in(mx, my, cx + 20.0f * s + bw4 * 3.0f, by2, bw4, bh), 0, 248, 113, 113, lu_px(9.0f, s));
		}
	}
}

int fs_live_ui_click_friends(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my,
	char *out_toast,
	size_t toast_sz)
{
	int i;
	float s = L->s;
	float stab_h = floorf(32.0f * s);
	float stab_gap = floorf(8.0f * s);
	float stab_w = floorf((L->cw - stab_gap * 2.0f) / 3.0f);
	float body_y = L->cy + stab_h + floorf(10.0f * s);
	float body_h = L->ch - stab_h - floorf(10.0f * s);
	float add_h = floorf(40.0f * s), add_btn_w = floorf(142.0f * s);
	float req_h = (live->request_count > 0) ? floorf(52.0f * s) : 0.0f;
	float top_off = add_h + (req_h > 0.0f ? req_h + floorf(8.0f * s) : 0.0f) + floorf(10.0f * s);
	float half_w = floorf((L->cw - floorf(14.0f * s)) * 0.5f);
	float col_y = body_y + top_off, col_h = body_h - top_off;

	/* 3-Subtab clicks */
	if (lu_pt_in(mx, my, L->cx, L->cy, stab_w, stab_h))
	{
		ui->friends_subtab = 0;
		ui->dm_input_focus = 0;
		return FS_LIVE_ACT_NONE;
	}
	if (lu_pt_in(mx, my, L->cx + stab_w + stab_gap, L->cy, stab_w, stab_h))
	{
		ui->friends_subtab = 1;
		ui->friend_input_focus = 0;
		fs_faberlive_messages_poll_async(live);
		return FS_LIVE_ACT_NONE;
	}
	if (lu_pt_in(mx, my, L->cx + (stab_w + stab_gap) * 2.0f, L->cy, L->cw - (stab_w + stab_gap) * 2.0f, stab_h))
	{
		ui->friends_subtab = 2;
		ui->friend_input_focus = 0;
		ui->dm_input_focus = 0;
		fs_faberlive_messages_poll_async(live);
		return FS_LIVE_ACT_NONE;
	}

	if (ui->friends_subtab == 1)
		return fs_live_ui_click_messages(ui, live, L, body_y, body_h, mx, my, out_toast, toast_sz);
	if (ui->friends_subtab == 2)
		return fs_live_ui_click_recent_blocked(ui, live, L, body_y, body_h, mx, my, out_toast, toast_sz);

	if (lu_pt_in(mx, my, L->cx, body_y, L->cw - add_btn_w - 10.0f * s, add_h))
	{
		ui->friend_input_focus = 1;
		return FS_LIVE_ACT_NONE;
	}
	ui->friend_input_focus = 0;
	if (lu_pt_in(mx, my, L->cx + L->cw - add_btn_w, body_y, add_btn_w, add_h) && ui->friend_input[0])
	{
		if (fs_faberlive_is_self_id(live, ui->friend_input, ui->friend_input, ui->friend_input))
		{
			if (out_toast) snprintf(out_toast, toast_sz, "You cannot add yourself as a friend.");
		}
		else
		{
			fs_faberlive_friend_add(live, ui->friend_input);
			if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", ui->friend_input);
		}
		ui->friend_input[0] = '\0';
		ui->friend_cursor = 0;
		return FS_LIVE_ACT_TOAST;
	}
	if (live->request_count > 0)
	{
		float ry = body_y + add_h + floorf(8.0f * s);
		if (lu_pt_in(mx, my, L->cx + L->cw - 216.0f * s, ry + 10.0f * s, 98.0f * s, 30.0f * s))
		{
			fs_faberlive_friend_respond(live, live->requests[0].player_id, 1);
			if (out_toast) snprintf(out_toast, toast_sz, "Accepted friend request from %s.", live->requests[0].gamertag);
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, L->cx + L->cw - 110.0f * s, ry + 10.0f * s, 96.0f * s, 30.0f * s))
		{
			fs_faberlive_friend_respond(live, live->requests[0].player_id, 0);
			if (out_toast) snprintf(out_toast, toast_sz, "Declined friend request.");
			return FS_LIVE_ACT_TOAST;
		}
	}
	{
		int max_r = (int)((col_h - 48.0f * s) / (60.0f * s));
		int start = ui->friends_scroll;
		if (max_r < 1) max_r = 1;
		if (start > live->friend_count - max_r) start = live->friend_count - max_r;
		if (start < 0) start = 0;
		for (i = 0; i < max_r && (start + i) < live->friend_count; i++)
		{
			int fidx = start + i;
			const struct fs_friend_entry *fe = &live->friends[fidx];
			float ry = col_y + 42.0f * s + (float)i * (60.0f * s);
			float rw = half_w - 34.0f * s;
			int can_join = (fe->online && fe->joinable && fe->join_address[0]);
			float bx_right = L->cx + 14.0f * s + rw - 8.0f * s;

			if (ui->friends_safety_idx == fidx)
			{
				float sx = L->cx + 18.0f * s;
				float sw = floorf((rw - 46.0f * s) * 0.25f);
				int vm = fs_faberlive_is_voice_muted(live, fe->player_id);
				int cm = fs_faberlive_is_chat_muted(live, fe->player_id);
				if (lu_pt_in(mx, my, L->cx + 14.0f * s + rw - 28.0f * s, ry + 13.0f * s, 22.0f * s, 26.0f * s))
				{
					ui->friends_safety_idx = -1;
					return FS_LIVE_ACT_NONE;
				}
				if (lu_pt_in(mx, my, sx, ry + 13.0f * s, sw, 26.0f * s))
				{
					fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, !vm, cm, fs_faberlive_is_blocked(live, fe->player_id));
					if (out_toast) snprintf(out_toast, toast_sz, !vm ? "Voice-muted %s." : "Voice-unmuted %s.", fe->gamertag);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, sx + sw + 4.0f * s, ry + 13.0f * s, sw, 26.0f * s))
				{
					fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, vm, !cm, fs_faberlive_is_blocked(live, fe->player_id));
					if (out_toast) snprintf(out_toast, toast_sz, !cm ? "Chat-muted %s." : "Chat-unmuted %s.", fe->gamertag);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 2.0f, ry + 13.0f * s, sw, 26.0f * s))
				{
					fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, 1, 1, 1);
					ui->friends_safety_idx = -1;
					if (out_toast) snprintf(out_toast, toast_sz, "Blocked %s (unfriended & masked).", fe->gamertag);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 3.0f, ry + 13.0f * s, sw - 22.0f * s, 26.0f * s))
				{
					ui->friends_safety_idx = -1;
					fs_live_ui_open_report(ui, fe->player_id, fe->gamertag, "profile", "");
					return FS_LIVE_ACT_NONE;
				}
				continue;
			}

			bx_right -= 24.0f * s;
			if (lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 24.0f * s, 26.0f * s))
			{
				ui->friends_safety_idx = fidx;
				return FS_LIVE_ACT_NONE;
			}
			bx_right -= 50.0f * s;
			if (lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 46.0f * s, 26.0f * s))
			{
				snprintf(ui->dm_target_id, sizeof(ui->dm_target_id), "%s", fe->player_id);
				snprintf(ui->dm_target_name, sizeof(ui->dm_target_name), "%s", fe->gamertag[0] ? fe->gamertag : fe->player_id);
				ui->friends_subtab = 1;
				ui->dm_input_focus = 1;
				fs_faberlive_messages_poll_async(live);
				return FS_LIVE_ACT_NONE;
			}
			bx_right -= 48.0f * s;
			if (lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 44.0f * s, 26.0f * s))
			{
				fs_faberlive_send_invite(live, fe->player_id,
					live->active_game[0] ? live->active_game : "faberce",
					live->game_detail[0] ? live->game_detail : "FaberOnline Session",
					"");
				if (out_toast) snprintf(out_toast, toast_sz, "Invited %s to your session.", fe->gamertag);
				return FS_LIVE_ACT_TOAST;
			}
			if (can_join)
			{
				bx_right -= 52.0f * s;
				if (lu_pt_in(mx, my, bx_right, ry + 13.0f * s, 48.0f * s, 26.0f * s))
				{
					snprintf(ui->pending_join_addr, sizeof(ui->pending_join_addr), "%s", fe->join_address);
					snprintf(ui->pending_join_game, sizeof(ui->pending_join_game), "%s", fe->active_game[0] ? fe->active_game : "faberce");
					if (out_toast) snprintf(out_toast, toast_sz, "Joining %s's session...", fe->gamertag);
					return FS_LIVE_ACT_JOIN_FRIEND;
				}
			}
		}
	}
	{
		int other_idx[FS_MAX_FRIENDS];
		int other_n = lu_collect_other_online(live, other_idx);
		float rx = L->cx + half_w + floorf(14.0f * s);
		int max_r = (int)((col_h - 48.0f * s) / (58.0f * s));
		int start = ui->online_scroll;
		if (max_r < 1) max_r = 1;
		if (start > other_n - max_r) start = other_n - max_r;
		if (start < 0) start = 0;
		for (i = 0; i < max_r && (start + i) < other_n; i++)
		{
			int oidx = start + i;
			const struct fs_friend_entry *fe = &live->online_players[other_idx[oidx]];
			float ry = col_y + 42.0f * s + (float)i * (58.0f * s);
			float rw = half_w - 34.0f * s;
			if (ui->friends_safety_idx == (1000 + oidx))
			{
				float sx = rx + 18.0f * s;
				float sw = floorf((rw - 46.0f * s) * 0.25f);
				int vm = fs_faberlive_is_voice_muted(live, fe->player_id);
				int cm = fs_faberlive_is_chat_muted(live, fe->player_id);
				if (lu_pt_in(mx, my, rx + 14.0f * s + rw - 28.0f * s, ry + 12.0f * s, 22.0f * s, 26.0f * s))
				{
					ui->friends_safety_idx = -1;
					return FS_LIVE_ACT_NONE;
				}
				if (lu_pt_in(mx, my, sx, ry + 12.0f * s, sw, 26.0f * s))
				{
					fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, !vm, cm, fs_faberlive_is_blocked(live, fe->player_id));
					if (out_toast) snprintf(out_toast, toast_sz, !vm ? "Voice-muted %s." : "Voice-unmuted %s.", fe->gamertag);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, sx + sw + 4.0f * s, ry + 12.0f * s, sw, 26.0f * s))
				{
					fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, vm, !cm, fs_faberlive_is_blocked(live, fe->player_id));
					if (out_toast) snprintf(out_toast, toast_sz, !cm ? "Chat-muted %s." : "Chat-unmuted %s.", fe->gamertag);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 2.0f, ry + 12.0f * s, sw, 26.0f * s))
				{
					fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, 1, 1, 1);
					ui->friends_safety_idx = -1;
					if (out_toast) snprintf(out_toast, toast_sz, "Blocked %s (masked & hidden).", fe->gamertag);
					return FS_LIVE_ACT_TOAST;
				}
				if (lu_pt_in(mx, my, sx + (sw + 4.0f * s) * 3.0f, ry + 12.0f * s, sw - 22.0f * s, 26.0f * s))
				{
					ui->friends_safety_idx = -1;
					fs_live_ui_open_report(ui, fe->player_id, fe->gamertag, "profile", "");
					return FS_LIVE_ACT_NONE;
				}
				continue;
			}
			if (lu_pt_in(mx, my, rx + 14.0f * s + rw - 30.0f * s, ry + 11.0f * s, 24.0f * s, 28.0f * s))
			{
				ui->friends_safety_idx = 1000 + oidx;
				return FS_LIVE_ACT_NONE;
			}
			if (!lu_is_existing_friend(live, fe) &&
				lu_pt_in(mx, my, rx + 14.0f * s + rw - 108.0f * s, ry + 11.0f * s, 72.0f * s, 28.0f * s))
			{
				fs_faberlive_friend_add(live, fe->player_id);
				if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", fe->gamertag);
				return FS_LIVE_ACT_TOAST;
			}
		}
	}
	return FS_LIVE_ACT_NONE;
}

int fs_live_ui_click_chat(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_live_layout *L,
	float mx, float my,
	char *out_toast,
	size_t toast_sz)
{
	int i;
	float s = L->s, room_h = floorf(34.0f * s);
	float left_w = floorf(L->cw * 0.71f);
	float right_x = L->cx + left_w + floorf(14.0f * s);
	float right_w = L->cw - left_w - floorf(14.0f * s);
	float chat_y = L->cy + room_h + floorf(12.0f * s);
	float input_h = floorf(42.0f * s);
	float log_h = L->ch - room_h - floorf(12.0f * s) - input_h - floorf(10.0f * s);
	float input_y = chat_y + log_h + floorf(10.0f * s);
	float send_w = floorf(108.0f * s);
	float panel_h = L->ch - room_h - floorf(12.0f * s);
	SDL_FRect room_rc[FS_ROOM_COUNT];

	lu_compute_chat_room_pills(L, room_rc);
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		if (lu_pt_in_rc(mx, my, &room_rc[i]))
		{
			live->selected_room = i;
			ui->chat_scroll = 0;
			ui->chat_pinned_bottom = 1;
			ui->chat_unread[i] = 0;
			fs_faberlive_poll_async(live);
			return FS_LIVE_ACT_NONE;
		}
	}
	if (lu_pt_in(mx, my, L->cx + left_w - 112.0f * s, chat_y + 9.0f * s, 98.0f * s, 24.0f * s))
	{
		ui->chat_peek_muted = ui->chat_peek_muted ? 0 : 1;
		return FS_LIVE_ACT_NONE;
	}
	if (!ui->chat_pinned_bottom)
	{
		float jw = floorf(96.0f * s), jh = floorf(26.0f * s);
		float jx = L->cx + left_w - jw - floorf(20.0f * s);
		float jy = chat_y + log_h - jh - floorf(10.0f * s);
		if (lu_pt_in(mx, my, jx, jy, jw, jh))
		{
			ui->chat_pinned_bottom = 1;
			return FS_LIVE_ACT_NONE;
		}
	}
	if (lu_pt_in(mx, my, L->cx + left_w - send_w, input_y, send_w, input_h) && ui->chat_input[0])
	{
		fs_faberlive_send_chat(live, live->selected_room, ui->chat_input);
		ui->chat_input[0] = '\0';
		ui->chat_cursor = 0;
		ui->chat_pinned_bottom = 1;
		return FS_LIVE_ACT_NONE;
	}

	/* Roster player selection & action card */
	if (ui->chat_selected_player >= 0 && ui->chat_selected_player < live->online_player_count)
	{
		const struct fs_friend_entry *fe = &live->online_players[ui->chat_selected_player];
		float card_h = floorf(134.0f * s);
		float cy = chat_y + panel_h - card_h - floorf(8.0f * s);
		float cx = right_x + floorf(8.0f * s);
		float cw = right_w - floorf(16.0f * s);
		float bh = floorf(26.0f * s);
		float by2 = cy + card_h - bh - floorf(8.0f * s);
		float by1 = by2 - bh - floorf(6.0f * s);
		float bw = floorf((cw - floorf(22.0f * s)) * 0.5f);
		float bw4 = floorf((cw - floorf(28.0f * s)) * 0.25f);
		if (lu_pt_in(mx, my, cx + cw - floorf(26.0f * s), cy + 6.0f * s, floorf(20.0f * s), floorf(20.0f * s)))
		{
			ui->chat_selected_player = -1;
			return FS_LIVE_ACT_NONE;
		}
		if (!lu_is_existing_friend(live, fe) && lu_pt_in(mx, my, cx + 8.0f * s, by1, bw, bh))
		{
			if (!fs_faberlive_is_self_id(live, fe->player_id, fe->friend_code, fe->gamertag))
			{
				fs_faberlive_friend_add(live, fe->player_id);
				if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", fe->gamertag);
				return FS_LIVE_ACT_TOAST;
			}
			return FS_LIVE_ACT_NONE;
		}
		if (lu_pt_in(mx, my, cx + 14.0f * s + bw, by1, bw, bh))
		{
			char mention[56];
			size_t cur_len = strlen(ui->chat_input);
			snprintf(mention, sizeof(mention), "@%s ", fe->gamertag[0] ? fe->gamertag : fe->player_id);
			if (cur_len + strlen(mention) + 1 < sizeof(ui->chat_input))
			{
				strcat(ui->chat_input, mention);
				ui->chat_cursor = (int)strlen(ui->chat_input);
			}
			return FS_LIVE_ACT_NONE;
		}
		if (lu_pt_in(mx, my, cx + 8.0f * s, by2, bw4, bh))
		{
			int vm = fs_faberlive_is_voice_muted(live, fe->player_id);
			fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, !vm, fs_faberlive_is_chat_muted(live, fe->player_id), fs_faberlive_is_blocked(live, fe->player_id));
			if (out_toast) snprintf(out_toast, toast_sz, !vm ? "Voice-muted %s." : "Voice-unmuted %s.", fe->gamertag);
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, cx + 12.0f * s + bw4, by2, bw4, bh))
		{
			int cm = fs_faberlive_is_chat_muted(live, fe->player_id);
			fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, fs_faberlive_is_voice_muted(live, fe->player_id), !cm, fs_faberlive_is_blocked(live, fe->player_id));
			if (out_toast) snprintf(out_toast, toast_sz, !cm ? "Chat-muted %s." : "Chat-unmuted %s.", fe->gamertag);
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, cx + 16.0f * s + bw4 * 2.0f, by2, bw4, bh))
		{
			int bl = fs_faberlive_is_blocked(live, fe->player_id);
			fs_faberlive_set_safety(live, fe->player_id, fe->gamertag, !bl, !bl, !bl);
			if (out_toast) snprintf(out_toast, toast_sz, !bl ? "Blocked %s." : "Unblocked %s.", fe->gamertag);
			return FS_LIVE_ACT_TOAST;
		}
		if (lu_pt_in(mx, my, cx + 20.0f * s + bw4 * 3.0f, by2, bw4, bh))
		{
			fs_live_ui_open_report(ui, fe->player_id, fe->gamertag, "chat", "");
			return FS_LIVE_ACT_NONE;
		}
	}
	{
		float card_h = (ui->chat_selected_player >= 0 && ui->chat_selected_player < live->online_player_count) ? floorf(134.0f * s) : 0.0f;
		float roster_lim = chat_y + panel_h - card_h - floorf(14.0f * s);
		int max_r = (int)((roster_lim - (chat_y + 40.0f * s)) / floorf(28.0f * s));
		int shown;
		if (max_r < 1) max_r = 1;
		shown = live->online_player_count < max_r ? live->online_player_count : max_r;
		for (i = 0; i < shown; i++)
		{
			const struct fs_friend_entry *fe = &live->online_players[i];
			float ry = chat_y + 40.0f * s + (float)i * floorf(28.0f * s);
			if (!fs_faberlive_is_self_id(live, fe->player_id, fe->friend_code, fe->gamertag) &&
				lu_pt_in(mx, my, right_x + 8.0f * s, ry, right_w - 16.0f * s, floorf(25.0f * s)))
			{
				ui->chat_selected_player = i;
				return FS_LIVE_ACT_NONE;
			}
		}
	}
	return FS_LIVE_ACT_NONE;
}
