#include "fs_live_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

struct blade_desc
{
	const char *name;
	const char *tag3;
	const char *sub;
	unsigned char r;
	unsigned char g;
	unsigned char b;
};

static const struct blade_desc k_blades[FS_LIVE_BLADE_COUNT] = {
	{ "PROFILE", "PRO", "Spartan Identity, Ed25519 Key & 4,000G Card",       56, 189, 248 },
	{ "FRIENDS", "FRN", "Friends List, Requests & Online Spartans",       34, 197,  94 },
	{ "GAMES",   "GAM", "Unified Edition Library & Per-Game Scoring",    245, 166,  35 },
	{ "STATS",   "STA", "Service Record KPIs & 4-Game Progress",          96, 165, 250 },
	{ "CHAT",    "CHT", "Multi-Room Comms (#Global & Edition Rooms)",    167, 139, 250 }
};

struct blade_layout
{
	float s;
	float tab_w;
	float gap;
	float active_x;
	float active_y;
	float active_w;
	float active_h;
	float top_h;
	float cx;
	float cy;
	float cw;
	float ch;
	SDL_FRect spine[FS_LIVE_BLADE_COUNT];
	SDL_FRect top_tab[FS_LIVE_BLADE_COUNT];
	SDL_FRect btn_sync;
	SDL_FRect btn_guide;
	SDL_FRect btn_close;
};

static int pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static int lu_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 9 ? 9 : v;
}

static float clampf_lu(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static void compute_blade_layout(float x, float y, float w, float h, int active, struct blade_layout *L)
{
	float sx = w / 1200.0f;
	float sy = h / 600.0f;
	float s = clampf_lu(sx < sy ? sx : sy, 0.85f, 1.85f);
	int left_n, right_n, i;
	float left_w, right_w;
	float pad, tx, avail_tabs, tw;

	if (active < 0) active = 0;
	if (active >= FS_LIVE_BLADE_COUNT) active = FS_LIVE_BLADE_COUNT - 1;

	memset(L, 0, sizeof(*L));
	L->s = s;
	L->tab_w = floorf(56.0f * s);
	L->gap = floorf(6.0f * s);

	left_n = active;
	right_n = (FS_LIVE_BLADE_COUNT - 1) - active;
	left_w = (float)left_n * (L->tab_w + L->gap);
	right_w = (float)right_n * (L->tab_w + L->gap);

	for (i = 0; i < active; i++)
	{
		float step = (float)(active - i) * floorf(8.0f * s);
		L->spine[i].x = x + (float)i * (L->tab_w + L->gap);
		L->spine[i].y = y + step;
		L->spine[i].w = L->tab_w;
		L->spine[i].h = h - step * 2.0f;
	}
	for (i = active + 1; i < FS_LIVE_BLADE_COUNT; i++)
	{
		int r_ord = i - (active + 1);
		float step = (float)(i - active) * floorf(8.0f * s);
		float r_start = x + w - right_w + L->gap;
		L->spine[i].x = r_start + (float)r_ord * (L->tab_w + L->gap);
		L->spine[i].y = y + step;
		L->spine[i].w = L->tab_w;
		L->spine[i].h = h - step * 2.0f;
	}

	L->active_x = x + left_w;
	L->active_y = y;
	L->active_w = w - left_w - right_w;
	L->active_h = h;
	L->spine[active].x = L->active_x;
	L->spine[active].y = L->active_y;
	L->spine[active].w = L->active_w;
	L->spine[active].h = L->active_h;

	L->top_h = floorf(92.0f * s);
	pad = floorf(22.0f * s);
	L->cx = L->active_x + pad;
	L->cy = L->active_y + L->top_h + floorf(12.0f * s);
	L->cw = L->active_w - pad * 2.0f;
	L->ch = L->active_h - L->top_h - floorf(30.0f * s);

	L->btn_close.w = floorf(104.0f * s);
	L->btn_close.h = floorf(30.0f * s);
	L->btn_close.x = L->active_x + L->active_w - pad - L->btn_close.w;
	L->btn_close.y = L->active_y + floorf(14.0f * s);

	L->btn_guide.w = floorf(126.0f * s);
	L->btn_guide.h = floorf(30.0f * s);
	L->btn_guide.x = L->btn_close.x - floorf(8.0f * s) - L->btn_guide.w;
	L->btn_guide.y = L->btn_close.y;

	L->btn_sync.w = floorf(86.0f * s);
	L->btn_sync.h = floorf(30.0f * s);
	L->btn_sync.x = L->btn_guide.x - floorf(8.0f * s) - L->btn_sync.w;
	L->btn_sync.y = L->btn_close.y;

	avail_tabs = L->active_w - pad * 2.0f;
	tw = floorf((avail_tabs - (float)(FS_LIVE_BLADE_COUNT - 1) * floorf(8.0f * s)) / (float)FS_LIVE_BLADE_COUNT);
	tx = L->cx;
	for (i = 0; i < FS_LIVE_BLADE_COUNT; i++)
	{
		L->top_tab[i].x = tx;
		L->top_tab[i].y = L->active_y + floorf(52.0f * s);
		L->top_tab[i].w = tw;
		L->top_tab[i].h = floorf(30.0f * s);
		tx += tw + floorf(8.0f * s);
	}
}

void fs_live_ui_init(struct fs_live_ui_state *ui)
{
	if (!ui) return;
	memset(ui, 0, sizeof(*ui));
	ui->active_blade = FS_LIVE_BLADE_PROFILE;
}

static void render_profile_blade(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct blade_layout *L,
	float mx, float my)
{
	float s = L->s;
	float left_w = floorf(L->cw * 0.55f);
	float right_x = L->cx + left_w + floorf(16.0f * s);
	float right_w = L->cw - left_w - floorf(16.0f * s);
	float hero_h = floorf(236.0f * s);
	float key_y = L->cy + hero_h + floorf(14.0f * s);
	float key_h = L->ch - hero_h - floorf(14.0f * s);
	float em_sz = floorf(92.0f * s);
	float em_x = L->cx + floorf(18.0f * s);
	float em_y = L->cy + floorf(18.0f * s);
	float info_x = em_x + em_sz + floorf(18.0f * s);
	float info_w = left_w - em_sz - floorf(54.0f * s);
	int total_gs = live->stats.combined_gamerscore;
	char line[256];
	int i;

	/* Gamercard Hero Panel */
	fs_art_draw_glass_panel(art, L->cx, L->cy, left_w, hero_h, 12.0f * s, 13, 20, 35, 240, 56, 189, 248, 210, 1);

	/* Layered Xbox 360 Spartan Emblem Tile */
	fs_art_draw_glass_panel(art, em_x, em_y, em_sz, em_sz, 14.0f * s, 16, 36, 62, 255, 56, 189, 248, 240, 1);
	fs_art_draw_rounded_box(art, em_x + 14.0f * s, em_y + 14.0f * s, em_sz - 28.0f * s, em_sz - 28.0f * s,
		10.0f * s, 30, 80, 128, 220);
	fs_art_draw_text(art, FS_FONT_BOLD, "S", em_x + floorf(32.0f * s), em_y + floorf(20.0f * s),
		lu_px(42.0f, s), 245, 166, 35, 255, em_sz);

	/* Gamertag / Editor */
	if (ui->editing_tag)
	{
		fs_art_draw_glass_panel(art, info_x, em_y, info_w - 86.0f * s, 34.0f * s, 8.0f * s, 18, 28, 46, 250, 245, 166, 35, 230, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, ui->tag_input[0] ? ui->tag_input : "Enter Gamertag...",
			info_x + 10.0f * s, em_y + 7.0f * s, lu_px(16.0f, s), 255, 255, 255, 255, info_w - 102.0f * s);
		fs_art_button(art, info_x + info_w - 78.0f * s, em_y, 78.0f * s, 34.0f * s, "SAVE",
			pt_in(mx, my, info_x + info_w - 78.0f * s, em_y, 78.0f * s, 34.0f * s), 1, 34, 197, 94, lu_px(12.0f, s));
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_BOLD, live->gamertag[0] ? live->gamertag : "Spartan",
			info_x, em_y + 2.0f * s, lu_px(24.0f, s), 248, 251, 255, 255, info_w - 92.0f * s);
		fs_art_pill_button(art, info_x + info_w - 84.0f * s, em_y + 2.0f * s, 84.0f * s, 26.0f * s, "EDIT TAG",
			pt_in(mx, my, info_x + info_w - 84.0f * s, em_y + 2.0f * s, 84.0f * s, 26.0f * s), 0, 56, 189, 248, lu_px(11.0f, s));
	}

	snprintf(line, sizeof(line), "%s   |   MCC Tour %d  Rank %d   |   %s",
		live->friend_code[0] ? live->friend_code : "FBR-0000",
		live->stats.mcc_tour > 0 ? live->stats.mcc_tour : 1,
		live->stats.mcc_rank > 0 ? live->stats.mcc_rank : 1,
		live->game_detail[0] ? live->game_detail : "In FaberSuite Hub");
	fs_art_draw_text(art, FS_FONT_REGULAR, line, info_x, em_y + 38.0f * s, lu_px(13.0f, s), 178, 194, 218, 255, info_w);

	/* Presence Status Pills: ONLINE / AWAY / OFFLINE */
	{
		static const char *const k_pres[3] = { "ONLINE", "AWAY", "OFFLINE" };
		static const unsigned char pr_c[3][3] = { {34, 197, 94}, {245, 166, 35}, {148, 163, 184} };
		float pw = floorf(84.0f * s), py = em_y + 66.0f * s;
		for (i = 0; i < 3; i++)
		{
			float px = info_x + (float)i * (pw + 8.0f * s);
			fs_art_pill_button(art, px, py, pw, 26.0f * s, k_pres[i],
				pt_in(mx, my, px, py, pw, 26.0f * s), live->presence_mode == i,
				pr_c[i][0], pr_c[i][1], pr_c[i][2], lu_px(11.0f, s));
		}
	}

	/* 4,000G Gamerscore Meter */
	{
		float bar_x = em_x;
		float bar_y = em_y + em_sz + floorf(22.0f * s);
		float bar_w = left_w - floorf(36.0f * s);
		float pct = (float)total_gs / 4000.0f;
		if (pct < 0.0f) pct = 0.0f;
		if (pct > 1.0f) pct = 1.0f;
		snprintf(line, sizeof(line), "SUITE GAMERSCORE: %d / 4,000 G", total_gs);
		fs_art_draw_text(art, FS_FONT_BOLD, line, bar_x, bar_y, lu_px(15.0f, s), 245, 166, 35, 255, bar_w * 0.72f);
		snprintf(line, sizeof(line), "%d Achievements", live->stats.achievements_unlocked);
		fs_art_draw_text(art, FS_FONT_REGULAR, line, bar_x + bar_w - floorf(140.0f * s), bar_y + 2.0f * s,
			lu_px(12.0f, s), 160, 178, 204, 255, floorf(140.0f * s));
		fs_art_draw_rounded_box(art, bar_x, bar_y + 24.0f * s, bar_w, 12.0f * s, 6.0f * s, 20, 30, 48, 240);
		if (total_gs > 0)
		{
			float fill_w = bar_w * pct;
			if (fill_w < 12.0f * s) fill_w = 12.0f * s;
			fs_art_draw_rounded_box(art, bar_x, bar_y + 24.0f * s, fill_w, 12.0f * s, 6.0f * s, 245, 166, 35, 255);
		}
		fs_art_pill_button(art, bar_x, bar_y + 50.0f * s, 146.0f * s, 30.0f * s, "COPY FRIEND CODE",
			pt_in(mx, my, bar_x, bar_y + 50.0f * s, 146.0f * s, 30.0f * s), 0, 56, 189, 248, lu_px(11.0f, s));
		fs_art_pill_button(art, bar_x + 156.0f * s, bar_y + 50.0f * s, 152.0f * s, 30.0f * s, "COPY ED25519 KEY",
			pt_in(mx, my, bar_x + 156.0f * s, bar_y + 50.0f * s, 152.0f * s, 30.0f * s), 0, 34, 197, 94, lu_px(11.0f, s));
	}

	/* Lower Left: Ed25519 Identity & Security Card */
	fs_art_draw_glass_panel(art, L->cx, key_y, left_w, key_h, 12.0f * s, 12, 18, 32, 232, 48, 66, 94, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "ED25519 HARDWARE PROFILE IDENTITY",
		L->cx + floorf(18.0f * s), key_y + floorf(14.0f * s), lu_px(14.0f, s), 56, 189, 248, 255, left_w - floorf(36.0f * s));
	snprintf(line, sizeof(line), "Player ID: %s   |   Status: %s", live->player_id, live->status_banner);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L->cx + floorf(18.0f * s), key_y + floorf(42.0f * s), lu_px(13.0f, s), 220, 230, 244, 255, left_w - floorf(36.0f * s));
	snprintf(line, sizeof(line), "Public Key: %s", live->ed25519_pubkey[0] ? live->ed25519_pubkey : "(local preview)");
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L->cx + floorf(18.0f * s), key_y + floorf(66.0f * s), lu_px(12.0f, s), 148, 163, 184, 255, left_w - floorf(36.0f * s));
	fs_art_draw_text(art, FS_FONT_REGULAR, "Note: External clients & Original Xbox show Presence Only (0G / zero stats).",
		L->cx + floorf(18.0f * s), key_y + key_h - floorf(30.0f * s), lu_px(12.0f, s), 245, 166, 35, 255, left_w - floorf(36.0f * s));

	/* Right Column: 4-Game Gamerscore Breakdown + Quick Actions */
	fs_art_draw_glass_panel(art, right_x, L->cy, right_w, L->ch, 12.0f * s, 12, 18, 32, 236, 48, 66, 94, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "FIRST-PARTY SUITE GAMERSCORE (4 x 1,000 G)",
		right_x + floorf(18.0f * s), L->cy + floorf(14.0f * s), lu_px(14.0f, s), 245, 166, 35, 255, right_w - floorf(36.0f * s));
	{
		static const char *const k_gnames[4] = { "FaberCE", "OpenForge Studio", "Halo SPV3", "Stubbs the Zombie" };
		static const char *const k_gsub[4] = { "Multiplayer Forge & Firefight", "Map Studio & Campaigns", "SPV3 Campaign (Net v14)", "Confluence Engine (Net v12)" };
		static const unsigned char g_c[4][3] = { {56, 189, 248}, {245, 166, 35}, {167, 139, 250}, {34, 197, 94} };
		float row_y = L->cy + floorf(48.0f * s);
		float row_h = floorf(74.0f * s);
		for (i = 0; i < 4; i++)
		{
			int gs = live->stats.games[i].gamerscore;
			float gp = (float)gs / 1000.0f;
			float bx = right_x + floorf(18.0f * s), bw = right_w - floorf(36.0f * s);
			if (gp < 0.0f) gp = 0.0f;
			if (gp > 1.0f) gp = 1.0f;
			fs_art_draw_glass_panel(art, bx, row_y, bw, row_h - 8.0f * s, 9.0f * s, 16, 24, 40, 232, g_c[i][0], g_c[i][1], g_c[i][2], 140, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, k_gnames[i], bx + 12.0f * s, row_y + 8.0f * s, lu_px(14.0f, s), 244, 248, 255, 255, bw - 110.0f * s);
			snprintf(line, sizeof(line), "%d / 1,000 G", gs);
			fs_art_draw_text(art, FS_FONT_BOLD, line, bx + bw - 98.0f * s, row_y + 8.0f * s, lu_px(13.0f, s), g_c[i][0], g_c[i][1], g_c[i][2], 255, 88.0f * s);
			fs_art_draw_text(art, FS_FONT_REGULAR, k_gsub[i], bx + 12.0f * s, row_y + 28.0f * s, lu_px(11.0f, s), 160, 178, 204, 255, bw - 24.0f * s);
			fs_art_draw_rounded_box(art, bx + 12.0f * s, row_y + 48.0f * s, bw - 24.0f * s, 7.0f * s, 3.5f * s, 22, 34, 54, 240);
			if (gs > 0)
				fs_art_draw_rounded_box(art, bx + 12.0f * s, row_y + 48.0f * s, (bw - 24.0f * s) * gp, 7.0f * s, 3.5f * s, g_c[i][0], g_c[i][1], g_c[i][2], 255);
			row_y += row_h;
		}
	}
	{
		float qy = L->cy + L->ch - floorf(52.0f * s);
		float qw = (right_w - floorf(46.0f * s)) * 0.5f;
		fs_art_button(art, right_x + floorf(18.0f * s), qy, qw, floorf(36.0f * s), "JUMP TO GAMES",
			pt_in(mx, my, right_x + floorf(18.0f * s), qy, qw, floorf(36.0f * s)), 1, 245, 166, 35, lu_px(12.0f, s));
		fs_art_button(art, right_x + floorf(28.0f * s) + qw, qy, qw, floorf(36.0f * s), "FULL PROFILE [F1]",
			pt_in(mx, my, right_x + floorf(28.0f * s) + qw, qy, qw, floorf(36.0f * s)), 0, 56, 189, 248, lu_px(12.0f, s));
	}
}

static void render_friends_blade(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct blade_layout *L,
	float mx, float my)
{
	float s = L->s;
	float add_h = floorf(44.0f * s);
	float add_btn_w = floorf(138.0f * s);
	float req_h = (live->request_count > 0) ? floorf(56.0f * s) : 0.0f;
	float top_off = add_h + (req_h > 0.0f ? req_h + floorf(10.0f * s) : 0.0f) + floorf(12.0f * s);
	float half_w = floorf((L->cw - floorf(14.0f * s)) * 0.5f);
	float col_y = L->cy + top_off;
	float col_h = L->ch - top_off;
	int i;
	char hdr[96], line[160];

	/* Add Friend Input Bar */
	fs_art_draw_glass_panel(art, L->cx, L->cy, L->cw - add_btn_w - 10.0f * s, add_h, 10.0f * s,
		15, 22, 36, 242, ui->friend_input_focus ? 34 : 52, ui->friend_input_focus ? 197 : 74, ui->friend_input_focus ? 94 : 108, 220, ui->friend_input_focus);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		ui->friend_input[0] ? ui->friend_input : "Click here & enter Friend Code (FBR-XXXX) or Gamertag to add friend...",
		L->cx + floorf(14.0f * s), L->cy + floorf(13.0f * s), lu_px(13.0f, s),
		ui->friend_input[0] ? 245 : 136, ui->friend_input[0] ? 249 : 154, ui->friend_input[0] ? 255 : 178, 255,
		L->cw - add_btn_w - floorf(38.0f * s));
	fs_art_button(art, L->cx + L->cw - add_btn_w, L->cy, add_btn_w, add_h, "ADD FRIEND",
		pt_in(mx, my, L->cx + L->cw - add_btn_w, L->cy, add_btn_w, add_h), 1, 34, 197, 94, lu_px(12.0f, s));

	/* Incoming Requests Bar (if any) */
	if (live->request_count > 0)
	{
		float ry = L->cy + add_h + floorf(10.0f * s);
		const struct fs_friend_request *rq = &live->requests[0];
		fs_art_draw_glass_panel(art, L->cx, ry, L->cw, req_h, 10.0f * s, 20, 32, 26, 236, 34, 197, 94, 210, 0);
		snprintf(line, sizeof(line), "FRIEND REQUEST (%d): %s  [%s]", live->request_count, rq->gamertag, rq->friend_code);
		fs_art_draw_text(art, FS_FONT_BOLD, line, L->cx + 14.0f * s, ry + 18.0f * s, lu_px(13.0f, s), 232, 248, 238, 255, L->cw - 240.0f * s);
		fs_art_button(art, L->cx + L->cw - 210.0f * s, ry + 11.0f * s, 96.0f * s, 32.0f * s, "ACCEPT",
			pt_in(mx, my, L->cx + L->cw - 210.0f * s, ry + 11.0f * s, 96.0f * s, 32.0f * s), 1, 34, 197, 94, lu_px(11.0f, s));
		fs_art_pill_button(art, L->cx + L->cw - 106.0f * s, ry + 11.0f * s, 92.0f * s, 32.0f * s, "DECLINE",
			pt_in(mx, my, L->cx + L->cw - 106.0f * s, ry + 11.0f * s, 92.0f * s, 32.0f * s), 0, 239, 68, 68, lu_px(11.0f, s));
	}

	/* Left: Friends List */
	fs_art_draw_glass_panel(art, L->cx, col_y, half_w, col_h, 12.0f * s, 12, 18, 32, 236, 34, 197, 94, 165, 0);
	snprintf(hdr, sizeof(hdr), "MY FRIENDS (%d)", live->friend_count);
	fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 16.0f * s, col_y + 12.0f * s, lu_px(14.0f, s), 34, 197, 94, 255, half_w - 32.0f * s);
	if (live->friend_count == 0)
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "No friends linked yet. Share your code or add someone above!",
			L->cx + 16.0f * s, col_y + 48.0f * s, lu_px(13.0f, s), 148, 163, 184, 255, half_w - 32.0f * s);
	}
	else
	{
		int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
		if (max_r > live->friend_count) max_r = live->friend_count;
		for (i = 0; i < max_r; i++)
		{
			const struct fs_friend_entry *fe = &live->friends[i];
			float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
			float rw = half_w - 28.0f * s;
			fs_art_draw_glass_panel(art, L->cx + 14.0f * s, ry, rw, 46.0f * s, 8.0f * s, 16, 24, 40, 232,
				fe->online ? 34 : 52, fe->online ? 197 : 68, fe->online ? 94 : 96, 170, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag[0] ? fe->gamertag : fe->player_id,
				L->cx + 26.0f * s, ry + 7.0f * s, lu_px(13.0f, s), 244, 248, 255, 255, rw - 110.0f * s);
			snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : (fe->online ? "fabersuite" : "offline"), fe->activity);
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				L->cx + 26.0f * s, ry + 25.0f * s, lu_px(11.0f, s), 156, 174, 198, 255, rw - 110.0f * s);
			fs_art_pill_button(art, L->cx + 14.0f * s + rw - 84.0f * s, ry + 10.0f * s, 74.0f * s, 26.0f * s, "CHAT",
				pt_in(mx, my, L->cx + 14.0f * s + rw - 84.0f * s, ry + 10.0f * s, 74.0f * s, 26.0f * s), 0, 167, 139, 250, lu_px(11.0f, s));
		}
	}

	/* Right: Online Spartans Roster */
	{
		float rx = L->cx + half_w + floorf(14.0f * s);
		int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
		fs_art_draw_glass_panel(art, rx, col_y, half_w, col_h, 12.0f * s, 12, 18, 32, 236, 56, 189, 248, 165, 0);
		snprintf(hdr, sizeof(hdr), "ONLINE SPARTANS (%d)", live->online_count);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, rx + 16.0f * s, col_y + 12.0f * s, lu_px(14.0f, s), 56, 189, 248, 255, half_w - 32.0f * s);
		if (live->online_player_count == 0)
		{
			snprintf(line, sizeof(line), "%s  [FABERSUITE]  %s", live->gamertag, live->game_detail);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, rx + 16.0f * s, col_y + 48.0f * s, lu_px(13.0f, s), 220, 232, 246, 255, half_w - 32.0f * s);
		}
		else
		{
			if (max_r > live->online_player_count) max_r = live->online_player_count;
			for (i = 0; i < max_r; i++)
			{
				const struct fs_friend_entry *fe = &live->online_players[i];
				float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
				float rw = half_w - 28.0f * s;
				fs_art_draw_glass_panel(art, rx + 14.0f * s, ry, rw, 46.0f * s, 8.0f * s, 16, 24, 40, 232, 56, 189, 248, 145, 0);
				fs_art_draw_text(art, FS_FONT_BOLD, fe->gamertag[0] ? fe->gamertag : fe->player_id,
					rx + 26.0f * s, ry + 7.0f * s, lu_px(13.0f, s), 244, 248, 255, 255, rw - 92.0f * s);
				snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : "faberce", fe->activity);
				fs_art_draw_text(art, FS_FONT_REGULAR, line,
					rx + 26.0f * s, ry + 25.0f * s, lu_px(11.0f, s), 156, 174, 198, 255, rw - 92.0f * s);
				fs_art_pill_button(art, rx + 14.0f * s + rw - 66.0f * s, ry + 10.0f * s, 56.0f * s, 26.0f * s, "+ ADD",
					pt_in(mx, my, rx + 14.0f * s + rw - 66.0f * s, ry + 10.0f * s, 56.0f * s, 26.0f * s), 0, 34, 197, 94, lu_px(11.0f, s));
			}
		}
	}
}

static void render_games_blade(
	struct fs_art_ctx *art,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	const struct blade_layout *L,
	float mx, float my)
{
	float s = L->s;
	float gap = floorf(12.0f * s);
	float foot_h = floorf(34.0f * s);
	float grid_h = L->ch - foot_h - floorf(10.0f * s);
	float cw = floorf((L->cw - gap * 3.0f) / 4.0f);
	float ch = floorf((grid_h - gap) * 0.5f);
	int i;
	char foot[256];

	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		const struct fs_edition_desc *ed = fs_editions_get(i);
		const struct fs_edition_runtime *r = &rt[i];
		int col = i % 4, row = i / 4;
		float gx = L->cx + (float)col * (cw + gap);
		float gy = L->cy + (float)row * (ch + gap);
		unsigned char ar, ag, ab;
		int hov = pt_in(mx, my, gx, gy, cw, ch);
		int can_play = (r->exe_present && r->data_ready);
		const char *score_lbl = ed->is_external ? "External (Display Only)"
			: (i == FS_ED_XBOX ? "Display Only (0 G)" : "1,000 G Scored");

		fs_art_edition_accent(i, &ar, &ag, &ab);
		fs_art_draw_glass_panel(art, gx, gy, cw, ch, 11.0f * s, 12, 18, 30, 240,
			hov ? ar : 52, hov ? ag : 72, hov ? ab : 102, hov ? 235 : 185, hov);
		if (art->card_art[i])
			fs_art_draw_cover_texture(art, art->card_art[i], gx + 2.0f, gy + 2.0f, cw - 4.0f, ch * 0.52f, 9.0f * s, 255, 255, 255, 240);
		fs_art_draw_vgrad(art, gx + 2.0f, gy + ch * 0.25f, cw - 4.0f, ch * 0.35f, 10, 15, 26, 20, 245);

		fs_art_draw_pill(art, gx + 10.0f * s, gy + 10.0f * s, floorf(108.0f * s), floorf(20.0f * s),
			r->status_label, 12, 18, 30, 232,
			can_play ? 34 : 245, can_play ? 197 : 166, can_play ? 94 : 35, 210,
			can_play ? 134 : 253, can_play ? 239 : 224, can_play ? 172 : 120, 1, lu_px(9.5f, s));

		fs_art_draw_text(art, FS_FONT_BOLD, ed->title,
			gx + 12.0f * s, gy + ch * 0.54f, lu_px(15.0f, s), 248, 251, 255, 255, cw - 24.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, score_lbl,
			gx + 12.0f * s, gy + ch * 0.54f + 22.0f * s, lu_px(11.0f, s), ar, ag, ab, 255, cw - 24.0f * s);
		fs_art_button(art, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s),
			can_play ? "PLAY NOW" : "CONTENT SETUP",
			pt_in(mx, my, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s)),
			can_play, can_play ? 34 : ar, can_play ? 197 : ag, can_play ? 94 : ab, lu_px(11.0f, s));
	}

	snprintf(foot, sizeof(foot),
		"GAME MAPS INVENTORY:   maps: %d   |   custom_maps: %d   |   mcc_maps: %d   |   yelo_maps: %d   |   spv3_maps: %d   |   stubbs_maps: %d",
		setup->xbox_maps_count, setup->custom_maps_count, setup->mcc_maps_count,
		setup->yelo_maps_count, setup->spv3_maps_count, setup->stubbs_maps_count);
	fs_art_draw_glass_panel(art, L->cx, L->cy + L->ch - foot_h, L->cw, foot_h, 9.0f * s, 12, 18, 32, 232, 56, 189, 248, 140, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR, foot,
		L->cx + 14.0f * s, L->cy + L->ch - foot_h + floorf(9.0f * s), lu_px(11.5f, s), 186, 202, 224, 255, L->cw - 28.0f * s);
}

static void render_stats_blade(
	struct fs_art_ctx *art,
	const struct fs_faberlive_state *live,
	const struct blade_layout *L,
	float mx, float my)
{
	float s = L->s;
	float gap = floorf(12.0f * s);
	float cw = floorf((L->cw - gap * 2.0f) / 3.0f);
	float kh = floorf(108.0f * s);
	float mid_y = L->cy + kh * 2.0f + gap + floorf(14.0f * s);
	float bot_h = floorf(42.0f * s);
	float mid_h = L->ch - (kh * 2.0f + gap + floorf(14.0f * s)) - bot_h - floorf(12.0f * s);
	char vals[6][48], subs[6][64];
	static const char *const k_labels[6] = {
		"COMBINED GAMERSCORE", "CAREER PROGRESSION", "MATCHES & TIME",
		"ACHIEVEMENTS", "MEDALS & BEST SPREE", "RANKED RECORD"
	};
	static const unsigned char kc[6][3] = {
		{245, 166, 35}, {56, 189, 248}, {96, 165, 250},
		{34, 197, 94}, {167, 139, 250}, {56, 189, 248}
	};
	int i;

	snprintf(vals[0], sizeof(vals[0]), "%d / 4,000 G", live->stats.combined_gamerscore);
	snprintf(subs[0], sizeof(subs[0]), "4 First-Party Titles (1,000 G each)");

	snprintf(vals[1], sizeof(vals[1]), "%d XP", live->stats.career_xp);
	snprintf(subs[1], sizeof(subs[1]), "MCC Tour %d  |  Rank %d",
		live->stats.mcc_tour > 0 ? live->stats.mcc_tour : 1, live->stats.mcc_rank > 0 ? live->stats.mcc_rank : 1);

	snprintf(vals[2], sizeof(vals[2]), "%d Matches", live->stats.total_matches);
	snprintf(subs[2], sizeof(subs[2]), "%.1f Hours Logged  |  %d Assists",
		(double)live->stats.total_seconds / 3600.0, live->stats.total_assists);

	snprintf(vals[3], sizeof(vals[3]), "%d Unlocked", live->stats.achievements_unlocked);
	snprintf(subs[3], sizeof(subs[3]), "Positive-Progression Suite System");

	snprintf(vals[4], sizeof(vals[4]), "%d Medals", live->stats.total_medals);
	snprintf(subs[4], sizeof(subs[4]), "Best Killing Spree: %d", live->stats.best_spree);

	snprintf(vals[5], sizeof(vals[5]), "%dW - %dL", live->stats.ranked_wins, live->stats.ranked_losses);
	snprintf(subs[5], sizeof(subs[5]), "Ranked Skill Points: %d", live->stats.ranked_points);

	for (i = 0; i < 6; i++)
	{
		int col = i % 3, row = i / 3;
		float kx = L->cx + (float)col * (cw + gap);
		float ky = L->cy + (float)row * (kh + gap);
		fs_art_draw_glass_panel(art, kx, ky, cw, kh, 11.0f * s, 12, 18, 32, 238, kc[i][0], kc[i][1], kc[i][2], 175, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, k_labels[i], kx + 16.0f * s, ky + 12.0f * s, lu_px(11.5f, s), kc[i][0], kc[i][1], kc[i][2], 255, cw - 32.0f * s);
		fs_art_draw_text(art, FS_FONT_BOLD, vals[i], kx + 16.0f * s, ky + 36.0f * s, lu_px(24.0f, s), 248, 251, 255, 255, cw - 32.0f * s);
		fs_art_draw_text(art, FS_FONT_REGULAR, subs[i], kx + 16.0f * s, ky + 74.0f * s, lu_px(12.0f, s), 162, 178, 202, 255, cw - 32.0f * s);
	}

	fs_art_draw_glass_panel(art, L->cx, mid_y, L->cw, mid_h, 12.0f * s, 12, 18, 32, 236, 96, 165, 250, 170, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "PER-TITLE GAMERSCORE BREAKDOWN",
		L->cx + 16.0f * s, mid_y + 12.0f * s, lu_px(13.0f, s), 96, 165, 250, 255, L->cw - 32.0f * s);
	{
		static const char *const k_gn[4] = { "FABERCE", "OPENFORGE", "HALO SPV3", "STUBBS" };
		float bw = (L->cw - 32.0f * s - gap * 3.0f) / 4.0f;
		float by = mid_y + 42.0f * s;
		float bh = mid_h - 54.0f * s;
		for (i = 0; i < 4; i++)
		{
			float bx = L->cx + 16.0f * s + (float)i * (bw + gap);
			char gtxt[40];
			float pct = (float)live->stats.games[i].gamerscore / 1000.0f;
			if (pct < 0.0f) pct = 0.0f;
			if (pct > 1.0f) pct = 1.0f;
			snprintf(gtxt, sizeof(gtxt), "%d / 1,000 G", live->stats.games[i].gamerscore);
			fs_art_draw_glass_panel(art, bx, by, bw, bh, 9.0f * s, 16, 24, 40, 232, 52, 72, 104, 185, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, k_gn[i], bx + 12.0f * s, by + 10.0f * s, lu_px(13.0f, s), 244, 248, 255, 255, bw - 24.0f * s);
			fs_art_draw_text(art, FS_FONT_BOLD, gtxt, bx + 12.0f * s, by + 32.0f * s, lu_px(15.0f, s), 245, 166, 35, 255, bw - 24.0f * s);
			fs_art_draw_rounded_box(art, bx + 12.0f * s, by + bh - 18.0f * s, bw - 24.0f * s, 8.0f * s, 4.0f * s, 22, 34, 54, 240);
			if (live->stats.games[i].gamerscore > 0)
				fs_art_draw_rounded_box(art, bx + 12.0f * s, by + bh - 18.0f * s, (bw - 24.0f * s) * pct, 8.0f * s, 4.0f * s, 56, 189, 248, 255);
		}
	}

	{
		float ay = L->cy + L->ch - bot_h + floorf(4.0f * s);
		fs_art_button(art, L->cx, ay, floorf(190.0f * s), floorf(36.0f * s), "REFRESH LIVE STATS",
			pt_in(mx, my, L->cx, ay, floorf(190.0f * s), floorf(36.0f * s)), 1, 96, 165, 250, lu_px(12.0f, s));
		fs_art_button(art, L->cx + floorf(202.0f * s), ay, floorf(240.0f * s), floorf(36.0f * s), "OPEN HALOSTATS.CC LEADERBOARD [F1]",
			pt_in(mx, my, L->cx + floorf(202.0f * s), ay, floorf(240.0f * s), floorf(36.0f * s)), 0, 245, 166, 35, lu_px(11.5f, s));
	}
}

static void render_chat_blade(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct blade_layout *L,
	float mx, float my)
{
	float s = L->s;
	float room_h = floorf(32.0f * s);
	float left_w = floorf(L->cw * 0.71f);
	float right_x = L->cx + left_w + floorf(14.0f * s);
	float right_w = L->cw - left_w - floorf(14.0f * s);
	float chat_y = L->cy + room_h + floorf(12.0f * s);
	float input_h = floorf(38.0f * s);
	float log_h = L->ch - room_h - floorf(12.0f * s) - input_h - floorf(10.0f * s);
	float input_y = chat_y + log_h + floorf(10.0f * s);
	float send_w = floorf(104.0f * s);
	float rw = floorf((L->cw - (float)(FS_ROOM_COUNT - 1) * floorf(6.0f * s)) / (float)FS_ROOM_COUNT);
	int i;
	char hdr[96], line[260];

	/* 9 Multi-Room Pill Tabs across top */
	for (i = 0; i < FS_ROOM_COUNT; i++)
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(i);
		float rx = L->cx + (float)i * (rw + floorf(6.0f * s));
		fs_art_pill_button(art, rx, L->cy, rw, room_h, rm->label,
			pt_in(mx, my, rx, L->cy, rw, room_h), i == live->selected_room, 167, 139, 250, lu_px(10.5f, s));
	}

	/* Left: Room Chat Log */
	fs_art_draw_glass_panel(art, L->cx, chat_y, left_w, log_h, 11.0f * s, 12, 18, 32, 238, 167, 139, 250, 175, 0);
	{
		const struct fs_chat_room_desc *rm = fs_faberlive_room_get(live->selected_room);
		float line_step = floorf(23.0f * s);
		int max_rows = (int)((log_h - floorf(48.0f * s)) / line_step);
		int start = (max_rows > 0 && live->message_count > max_rows) ? live->message_count - max_rows : 0;
		float y_off = floorf(38.0f * s);
		snprintf(hdr, sizeof(hdr), "ROOM %s   |   %d online", rm->label, live->online_count);
		fs_art_draw_text(art, FS_FONT_BOLD, hdr, L->cx + 16.0f * s, chat_y + 12.0f * s, lu_px(13.0f, s), 167, 139, 250, 255, left_w - 32.0f * s);
		if (live->message_count == 0)
			fs_art_draw_text(art, FS_FONT_REGULAR, "No messages in this room yet. Type below and press Enter to send!",
				L->cx + 16.0f * s, chat_y + 44.0f * s, lu_px(13.0f, s), 148, 163, 184, 255, left_w - 32.0f * s);
		for (i = start; i < live->message_count; i++)
		{
			snprintf(line, sizeof(line), "%s: %s", live->messages[i].sender_name, live->messages[i].body);
			fs_art_draw_text(art, FS_FONT_REGULAR, line, L->cx + 16.0f * s, chat_y + y_off, lu_px(13.0f, s), 232, 238, 248, 255, left_w - 32.0f * s);
			y_off += line_step;
		}
	}

	/* Chat Input & SEND */
	fs_art_draw_glass_panel(art, L->cx, input_y, left_w - send_w - 8.0f * s, input_h, 9.0f * s, 16, 24, 40, 246, 167, 139, 250, 195, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		ui->chat_input[0] ? ui->chat_input : "Type message into active room (Enter to send)...",
		L->cx + 14.0f * s, input_y + 10.0f * s, lu_px(13.0f, s),
		ui->chat_input[0] ? 245 : 132, ui->chat_input[0] ? 249 : 148, ui->chat_input[0] ? 255 : 172, 255,
		left_w - send_w - 32.0f * s);
	fs_art_button(art, L->cx + left_w - send_w, input_y, send_w, input_h, "SEND",
		pt_in(mx, my, L->cx + left_w - send_w, input_y, send_w, input_h), 1, 167, 139, 250, lu_px(12.0f, s));

	/* Right: Room Online Roster */
	fs_art_draw_glass_panel(art, right_x, chat_y, right_w, L->ch - room_h - floorf(12.0f * s), 11.0f * s, 12, 18, 32, 236, 56, 189, 248, 160, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SPARTANS IN CHANNEL", right_x + 14.0f * s, chat_y + 12.0f * s, lu_px(13.0f, s), 56, 189, 248, 255, right_w - 28.0f * s);
	if (live->online_player_count == 0)
	{
		snprintf(line, sizeof(line), "%s  [FABERSUITE]", live->gamertag);
		fs_art_draw_text(art, FS_FONT_REGULAR, line, right_x + 14.0f * s, chat_y + 42.0f * s, lu_px(12.0f, s), 220, 232, 246, 255, right_w - 28.0f * s);
	}
	else
	{
		int shown = live->online_player_count > 12 ? 12 : live->online_player_count;
		for (i = 0; i < shown; i++)
		{
			const struct fs_friend_entry *fe = &live->online_players[i];
			snprintf(line, sizeof(line), "[%s] %s", fe->active_game[0] ? fe->active_game : "faberce", fe->gamertag);
			fs_art_draw_text(art, FS_FONT_REGULAR, line,
				right_x + 14.0f * s, chat_y + 42.0f * s + (float)i * floorf(24.0f * s), lu_px(12.0f, s), 224, 234, 248, 255, right_w - 28.0f * s);
		}
	}
}

void fs_live_ui_render(
	struct fs_art_ctx *art,
	const struct fs_live_ui_state *ui,
	const struct fs_faberlive_state *live,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_setup_state *setup,
	float x, float y, float w, float h,
	float mx, float my)
{
	struct blade_layout L;
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	int i;
	const struct blade_desc *act;
	(void)cfg;

	if (!art || !ui || !live) return;
	compute_blade_layout(x, y, w, h, ui->active_blade, &L);
	act = &k_blades[ui->active_blade];

	/* 1. Render Stacked Side Blades (classic Xbox 360 layered side tabs) */
	for (i = 0; i < FS_LIVE_BLADE_COUNT; i++)
	{
		const SDL_FRect *rc = &L.spine[i];
		const struct blade_desc *bd = &k_blades[i];
		int hov;
		char num_str[4];
		if (i == ui->active_blade) continue;
		hov = pt_in(mx, my, rc->x, rc->y, rc->w, rc->h);
		fs_art_draw_glass_panel(art, rc->x, rc->y, rc->w, rc->h, 12.0f * L.s,
			T->chrome_r, T->chrome_g, T->chrome_b, hov ? 244 : 228,
			bd->r, bd->g, bd->b, hov ? 235 : 160, hov);
		fs_art_draw_rounded_box(art, rc->x + floorf(4.0f * L.s), rc->y + floorf(14.0f * L.s),
			floorf(4.0f * L.s), rc->h - floorf(28.0f * L.s), 2.0f * L.s, bd->r, bd->g, bd->b, 230);
		snprintf(num_str, sizeof(num_str), "%d", i + 1);
		fs_art_draw_text(art, FS_FONT_HALO, num_str,
			rc->x + floorf(19.0f * L.s), rc->y + floorf(18.0f * L.s), lu_px(15.0f, L.s), bd->r, bd->g, bd->b, 255, rc->w - 16.0f * L.s);
		fs_art_draw_text(art, FS_FONT_BOLD, bd->tag3,
			rc->x + floorf(12.0f * L.s), rc->y + rc->h * 0.5f - floorf(8.0f * L.s), lu_px(13.0f, L.s),
			hov ? 255 : T->txt_r, hov ? 255 : T->txt_g, hov ? 255 : T->txt_b, 255, rc->w - 12.0f * L.s);
	}

	/* 2. Active Central Blade Frame */
	fs_art_draw_glass_panel(art, L.active_x, L.active_y, L.active_w, L.active_h, 14.0f * L.s,
		T->chrome_r, T->chrome_g, T->chrome_b, 246, act->r, act->g, act->b, 225, 1);
	fs_art_draw_scanlines(art, L.active_x + 4.0f, L.active_y + 4.0f, L.active_w - 8.0f, L.top_h, 3.0f, 150);
	fs_art_draw_ce_brackets(art, L.active_x + 6.0f * L.s, L.active_y + 6.0f * L.s, L.active_w - 12.0f * L.s, L.active_h - 12.0f * L.s,
		18.0f * L.s, 2.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 175);

	/* Active Blade Header */
	{
		char title[96];
		int title_px = lu_px(16.0f, L.s);
		float title_w, sub_x, sub_max;
		snprintf(title, sizeof(title), "FABERLIVE // %s", act->name);
		title_w = (float)fs_art_measure_text(art, FS_FONT_HALO, title_px, title);
		if (title_w > L.active_w * 0.48f) title_w = L.active_w * 0.48f;
		fs_art_draw_text(art, FS_FONT_HALO, title,
			L.cx, L.active_y + floorf(14.0f * L.s), title_px, act->r, act->g, act->b, 255, title_w + floorf(8.0f * L.s));
		sub_x = L.cx + floorf(title_w) + floorf(16.0f * L.s);
		sub_max = L.btn_sync.x - floorf(14.0f * L.s) - sub_x;
		if (sub_max > 40.0f * L.s)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, act->sub,
				sub_x, L.active_y + floorf(18.0f * L.s), lu_px(11.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, sub_max);
		}

		fs_art_pill_button(art, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h, "SYNC",
			pt_in(mx, my, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h), 0, act->r, act->g, act->b, lu_px(11.0f, L.s));
		fs_art_pill_button(art, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h, "WEB GUIDE [F1]",
			pt_in(mx, my, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h), 0, T->sec_r, T->sec_g, T->sec_b, lu_px(11.0f, L.s));
		fs_art_pill_button(art, L.btn_close.x, L.btn_close.y, L.btn_close.w, L.btn_close.h, "CLOSE [ESC]",
			pt_in(mx, my, L.btn_close.x, L.btn_close.y, L.btn_close.w, L.btn_close.h), 0, 239, 68, 68, lu_px(11.0f, L.s));
	}

	/* 3. Horizontal Blade Switcher Tabs */
	for (i = 0; i < FS_LIVE_BLADE_COUNT; i++)
	{
		const struct blade_desc *bd = &k_blades[i];
		const SDL_FRect *tr = &L.top_tab[i];
		fs_art_pill_button(art, tr->x, tr->y, tr->w, tr->h, bd->name,
			pt_in(mx, my, tr->x, tr->y, tr->w, tr->h), i == ui->active_blade, bd->r, bd->g, bd->b, lu_px(12.0f, L.s));
	}
	fs_art_fill_rect(art->renderer, L.cx, L.active_y + L.top_h - 1.0f, L.cw, 1.5f, act->r, act->g, act->b, 145);

	/* 4. Blade Body */
	if (ui->active_blade == FS_LIVE_BLADE_PROFILE)
		render_profile_blade(art, ui, live, &L, mx, my);
	else if (ui->active_blade == FS_LIVE_BLADE_FRIENDS)
		render_friends_blade(art, ui, live, &L, mx, my);
	else if (ui->active_blade == FS_LIVE_BLADE_GAMES)
		render_games_blade(art, rt, setup, &L, mx, my);
	else if (ui->active_blade == FS_LIVE_BLADE_STATS)
		render_stats_blade(art, live, &L, mx, my);
	else
		render_chat_blade(art, ui, live, &L, mx, my);
}

int fs_live_ui_handle_click(
	struct fs_live_ui_state *ui,
	struct fs_faberlive_state *live,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	float mx, float my,
	float x, float y, float w, float h,
	int *out_edition_idx,
	char *out_toast,
	size_t toast_sz)
{
	struct blade_layout L;
	int i;
	(void)cfg;

	if (out_edition_idx) *out_edition_idx = -1;
	if (out_toast && toast_sz) out_toast[0] = '\0';
	if (!ui || !live) return FS_LIVE_ACT_NONE;

	compute_blade_layout(x, y, w, h, ui->active_blade, &L);

	if (pt_in(mx, my, L.btn_close.x, L.btn_close.y, L.btn_close.w, L.btn_close.h))
		return FS_LIVE_ACT_CLOSE;
	if (pt_in(mx, my, L.btn_guide.x, L.btn_guide.y, L.btn_guide.w, L.btn_guide.h))
		return FS_LIVE_ACT_OPEN_GUIDE;
	if (pt_in(mx, my, L.btn_sync.x, L.btn_sync.y, L.btn_sync.w, L.btn_sync.h))
	{
		fs_faberlive_poll_async(live);
		fs_faberlive_refresh_stats_async(live);
		if (out_toast) snprintf(out_toast, toast_sz, "Syncing FaberLive profile & roster...");
		return FS_LIVE_ACT_TOAST;
	}

	/* Top blade tabs OR stacked side blades */
	for (i = 0; i < FS_LIVE_BLADE_COUNT; i++)
	{
		if (pt_in(mx, my, L.top_tab[i].x, L.top_tab[i].y, L.top_tab[i].w, L.top_tab[i].h) ||
			(i != ui->active_blade && pt_in(mx, my, L.spine[i].x, L.spine[i].y, L.spine[i].w, L.spine[i].h)))
		{
			ui->active_blade = i;
			ui->editing_tag = 0;
			ui->friend_input_focus = 0;
			return FS_LIVE_ACT_NONE;
		}
	}

	if (ui->active_blade == FS_LIVE_BLADE_PROFILE)
	{
		float s = L.s;
		float left_w = floorf(L.cw * 0.55f);
		float right_x = L.cx + left_w + floorf(16.0f * s);
		float right_w = L.cw - left_w - floorf(16.0f * s);
		float em_sz = floorf(92.0f * s), em_x = L.cx + floorf(18.0f * s), em_y = L.cy + floorf(18.0f * s);
		float info_x = em_x + em_sz + floorf(18.0f * s), info_w = left_w - em_sz - floorf(54.0f * s);
		float bar_y = em_y + em_sz + floorf(22.0f * s);
		float pw = floorf(84.0f * s), py = em_y + 66.0f * s;
		float qy = L.cy + L.ch - floorf(52.0f * s), qw = (right_w - floorf(46.0f * s)) * 0.5f;

		if (ui->editing_tag)
		{
			if (pt_in(mx, my, info_x + info_w - 78.0f * s, em_y, 78.0f * s, 34.0f * s))
			{
				ui->editing_tag = 0;
				if (ui->tag_input[0])
				{
					fs_faberlive_set_gamertag(live, ui->tag_input);
					if (out_toast) snprintf(out_toast, toast_sz, "Updated Gamertag to %s.", ui->tag_input);
					return FS_LIVE_ACT_TOAST;
				}
				return FS_LIVE_ACT_NONE;
			}
		}
		else if (pt_in(mx, my, info_x + info_w - 84.0f * s, em_y + 2.0f * s, 84.0f * s, 26.0f * s))
		{
			ui->editing_tag = 1;
			snprintf(ui->tag_input, sizeof(ui->tag_input), "%s", live->gamertag);
			ui->tag_cursor = (int)strlen(ui->tag_input);
			return FS_LIVE_ACT_NONE;
		}

		for (i = 0; i < 3; i++)
		{
			if (pt_in(mx, my, info_x + (float)i * (pw + 8.0f * s), py, pw, 26.0f * s))
			{
				fs_faberlive_set_status_mode(live, i);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (pt_in(mx, my, em_x, bar_y + 50.0f * s, 146.0f * s, 30.0f * s))
		{
			SDL_SetClipboardText(live->friend_code);
			if (out_toast) snprintf(out_toast, toast_sz, "Copied Friend Code: %s", live->friend_code);
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in(mx, my, em_x + 156.0f * s, bar_y + 50.0f * s, 152.0f * s, 30.0f * s))
		{
			SDL_SetClipboardText(live->ed25519_pubkey);
			if (out_toast) snprintf(out_toast, toast_sz, "Copied Ed25519 public key.");
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in(mx, my, right_x + floorf(18.0f * s), qy, qw, floorf(36.0f * s)))
		{
			ui->active_blade = FS_LIVE_BLADE_GAMES;
			return FS_LIVE_ACT_NONE;
		}
		if (pt_in(mx, my, right_x + floorf(28.0f * s) + qw, qy, qw, floorf(36.0f * s)))
			return FS_LIVE_ACT_OPEN_GUIDE;
	}
	else if (ui->active_blade == FS_LIVE_BLADE_FRIENDS)
	{
		float s = L.s;
		float add_h = floorf(44.0f * s), add_btn_w = floorf(138.0f * s);
		float req_h = (live->request_count > 0) ? floorf(56.0f * s) : 0.0f;
		float top_off = add_h + (req_h > 0.0f ? req_h + floorf(10.0f * s) : 0.0f) + floorf(12.0f * s);
		float half_w = floorf((L.cw - floorf(14.0f * s)) * 0.5f);
		float col_y = L.cy + top_off, col_h = L.ch - top_off;

		if (pt_in(mx, my, L.cx, L.cy, L.cw - add_btn_w - 10.0f * s, add_h))
		{
			ui->friend_input_focus = 1;
			return FS_LIVE_ACT_NONE;
		}
		ui->friend_input_focus = 0;
		if (pt_in(mx, my, L.cx + L.cw - add_btn_w, L.cy, add_btn_w, add_h) && ui->friend_input[0])
		{
			fs_faberlive_friend_add(live, ui->friend_input);
			if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", ui->friend_input);
			ui->friend_input[0] = '\0';
			ui->friend_cursor = 0;
			return FS_LIVE_ACT_TOAST;
		}
		if (live->request_count > 0)
		{
			float ry = L.cy + add_h + floorf(10.0f * s);
			if (pt_in(mx, my, L.cx + L.cw - 210.0f * s, ry + 11.0f * s, 96.0f * s, 32.0f * s))
			{
				fs_faberlive_friend_respond(live, live->requests[0].player_id, 1);
				if (out_toast) snprintf(out_toast, toast_sz, "Accepted friend request from %s.", live->requests[0].gamertag);
				return FS_LIVE_ACT_TOAST;
			}
			if (pt_in(mx, my, L.cx + L.cw - 106.0f * s, ry + 11.0f * s, 92.0f * s, 32.0f * s))
			{
				fs_faberlive_friend_respond(live, live->requests[0].player_id, 0);
				if (out_toast) snprintf(out_toast, toast_sz, "Declined friend request.");
				return FS_LIVE_ACT_TOAST;
			}
		}
		/* Friend row CHAT button */
		{
			int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
			if (max_r > live->friend_count) max_r = live->friend_count;
			for (i = 0; i < max_r; i++)
			{
				float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
				float rw = half_w - 28.0f * s;
				if (pt_in(mx, my, L.cx + 14.0f * s + rw - 84.0f * s, ry + 10.0f * s, 74.0f * s, 26.0f * s))
				{
					ui->active_blade = FS_LIVE_BLADE_CHAT;
					return FS_LIVE_ACT_NONE;
				}
			}
		}
		/* Online Spartans + ADD button */
		{
			float rx = L.cx + half_w + floorf(14.0f * s);
			int max_r = (int)((col_h - 48.0f * s) / (54.0f * s));
			if (max_r > live->online_player_count) max_r = live->online_player_count;
			for (i = 0; i < max_r; i++)
			{
				float ry = col_y + 42.0f * s + (float)i * (54.0f * s);
				float rw = half_w - 28.0f * s;
				if (pt_in(mx, my, rx + 14.0f * s + rw - 66.0f * s, ry + 10.0f * s, 56.0f * s, 26.0f * s))
				{
					fs_faberlive_friend_add(live, live->online_players[i].player_id);
					if (out_toast) snprintf(out_toast, toast_sz, "Sent friend request to %s.", live->online_players[i].gamertag);
					return FS_LIVE_ACT_TOAST;
				}
			}
		}
	}
	else if (ui->active_blade == FS_LIVE_BLADE_GAMES)
	{
		float s = L.s;
		float gap = floorf(12.0f * s), foot_h = floorf(34.0f * s);
		float grid_h = L.ch - foot_h - floorf(10.0f * s);
		float cw = floorf((L.cw - gap * 3.0f) / 4.0f);
		float ch = floorf((grid_h - gap) * 0.5f);
		for (i = 0; i < FS_EDITION_COUNT; i++)
		{
			int col = i % 4, row = i / 4;
			float gx = L.cx + (float)col * (cw + gap);
			float gy = L.cy + (float)row * (ch + gap);
			if (pt_in(mx, my, gx + 12.0f * s, gy + ch - floorf(38.0f * s), cw - 24.0f * s, floorf(28.0f * s)))
			{
				if (rt[i].exe_present && rt[i].data_ready)
				{
					if (out_edition_idx) *out_edition_idx = i;
					return FS_LIVE_ACT_LAUNCH_EDITION;
				}
				return FS_LIVE_ACT_OPEN_SETUP;
			}
		}
	}
	else if (ui->active_blade == FS_LIVE_BLADE_STATS)
	{
		float s = L.s, bot_h = floorf(42.0f * s);
		float ay = L.cy + L.ch - bot_h + floorf(4.0f * s);
		if (pt_in(mx, my, L.cx, ay, floorf(190.0f * s), floorf(36.0f * s)))
		{
			fs_faberlive_refresh_stats_async(live);
			if (out_toast) snprintf(out_toast, toast_sz, "Refreshing service record stats...");
			return FS_LIVE_ACT_TOAST;
		}
		if (pt_in(mx, my, L.cx + floorf(202.0f * s), ay, floorf(240.0f * s), floorf(36.0f * s)))
			return FS_LIVE_ACT_OPEN_GUIDE;
	}
	else if (ui->active_blade == FS_LIVE_BLADE_CHAT)
	{
		float s = L.s, room_h = floorf(32.0f * s);
		float left_w = floorf(L.cw * 0.71f);
		float chat_y = L.cy + room_h + floorf(12.0f * s);
		float input_h = floorf(38.0f * s);
		float log_h = L.ch - room_h - floorf(12.0f * s) - input_h - floorf(10.0f * s);
		float input_y = chat_y + log_h + floorf(10.0f * s);
		float send_w = floorf(104.0f * s);
		float rw = floorf((L.cw - (float)(FS_ROOM_COUNT - 1) * floorf(6.0f * s)) / (float)FS_ROOM_COUNT);
		for (i = 0; i < FS_ROOM_COUNT; i++)
		{
			float rx = L.cx + (float)i * (rw + floorf(6.0f * s));
			if (pt_in(mx, my, rx, L.cy, rw, room_h))
			{
				live->selected_room = i;
				fs_faberlive_poll_async(live);
				return FS_LIVE_ACT_NONE;
			}
		}
		if (pt_in(mx, my, L.cx + left_w - send_w, input_y, send_w, input_h) && ui->chat_input[0])
		{
			fs_faberlive_send_chat(live, live->selected_room, ui->chat_input);
			ui->chat_input[0] = '\0';
			ui->chat_cursor = 0;
			return FS_LIVE_ACT_NONE;
		}
	}

	return FS_LIVE_ACT_NONE;
}

int fs_live_ui_text_active(const struct fs_live_ui_state *ui)
{
	if (!ui) return 0;
	if (ui->active_blade == FS_LIVE_BLADE_PROFILE && ui->editing_tag) return 1;
	if (ui->active_blade == FS_LIVE_BLADE_FRIENDS && ui->friend_input_focus) return 1;
	if (ui->active_blade == FS_LIVE_BLADE_CHAT) return 1;
	return 0;
}

void fs_live_ui_handle_text_input(struct fs_live_ui_state *ui, const char *text)
{
	const char *t = text;
	if (!ui || !t) return;
	if (ui->active_blade == FS_LIVE_BLADE_PROFILE && ui->editing_tag)
	{
		while (*t && ui->tag_cursor + 1 < (int)sizeof(ui->tag_input))
			ui->tag_input[ui->tag_cursor++] = *t++;
		ui->tag_input[ui->tag_cursor] = '\0';
	}
	else if (ui->active_blade == FS_LIVE_BLADE_FRIENDS && ui->friend_input_focus)
	{
		while (*t && ui->friend_cursor + 1 < (int)sizeof(ui->friend_input))
			ui->friend_input[ui->friend_cursor++] = *t++;
		ui->friend_input[ui->friend_cursor] = '\0';
	}
	else if (ui->active_blade == FS_LIVE_BLADE_CHAT)
	{
		while (*t && ui->chat_cursor + 1 < (int)sizeof(ui->chat_input))
			ui->chat_input[ui->chat_cursor++] = *t++;
		ui->chat_input[ui->chat_cursor] = '\0';
	}
}

void fs_live_ui_handle_backspace(struct fs_live_ui_state *ui)
{
	if (!ui) return;
	if (ui->active_blade == FS_LIVE_BLADE_PROFILE && ui->editing_tag && ui->tag_cursor > 0)
		ui->tag_input[--ui->tag_cursor] = '\0';
	else if (ui->active_blade == FS_LIVE_BLADE_FRIENDS && ui->friend_input_focus && ui->friend_cursor > 0)
		ui->friend_input[--ui->friend_cursor] = '\0';
	else if (ui->active_blade == FS_LIVE_BLADE_CHAT && ui->chat_cursor > 0)
		ui->chat_input[--ui->chat_cursor] = '\0';
}

int fs_live_ui_handle_return(struct fs_live_ui_state *ui, struct fs_faberlive_state *live)
{
	if (!ui || !live) return 0;
	if (ui->active_blade == FS_LIVE_BLADE_PROFILE && ui->editing_tag)
	{
		ui->editing_tag = 0;
		if (ui->tag_input[0]) fs_faberlive_set_gamertag(live, ui->tag_input);
		return 1;
	}
	if (ui->active_blade == FS_LIVE_BLADE_FRIENDS && ui->friend_input_focus && ui->friend_input[0])
	{
		fs_faberlive_friend_add(live, ui->friend_input);
		ui->friend_input[0] = '\0';
		ui->friend_cursor = 0;
		ui->friend_input_focus = 0;
		return 1;
	}
	if (ui->active_blade == FS_LIVE_BLADE_CHAT && ui->chat_input[0])
	{
		fs_faberlive_send_chat(live, live->selected_room, ui->chat_input);
		ui->chat_input[0] = '\0';
		ui->chat_cursor = 0;
		return 1;
	}
	return 0;
}
