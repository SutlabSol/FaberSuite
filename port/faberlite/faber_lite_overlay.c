/*
 * FABER_LITE_OVERLAY.C
 *
 * Native Halo CE-styled layered Win32 In-Game Lite Overlay inside
 * FaberOnlineLite.dll. Zero external UI dependencies.
 *
 * Activated in standalone branch-offs (FaberCE, OpenForge, future forks)
 * when user presses [Alt+F1], [Shift+Tab], [F1], or clicks Guide/Auth.
 * Remains completely dormant when launched from FaberOnline.exe
 * (HALO_FABERLIVE_OVERLAY=1).
 */

#include "faber_lite_internal.h"

#include <shellapi.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FL_OV_CLASS        "FaberOnlineLiteOverlay"
#define FL_MSG_SHOW        (WM_APP + 1)
#define FL_MSG_HIDE        (WM_APP + 2)
#define FL_MSG_ASYNC_DONE  (WM_APP + 3)
#define FL_MSG_QUIT        (WM_APP + 4)

#define IDC_BTN_WEBGUIDE   101
#define IDC_BTN_RESUME     102
#define IDC_TAB_ACCOUNT    103
#define IDC_TAB_SOCIAL     104
#define IDC_TAB_STATS      105

#define IDC_MODE_SIGNIN    110
#define IDC_MODE_REGISTER  111
#define IDC_MODE_CODE      112

#define IDC_ED_USER        120
#define IDC_ED_PASS        121
#define IDC_ED_PROFILE     122
#define IDC_ED_CODE        123

#define IDC_BTN_SUBMIT     130
#define IDC_BTN_GENCODE    131
#define IDC_BTN_COPYCODE   132
#define IDC_BTN_RESETPW    133
#define IDC_BTN_SIGNOUT    134
#define IDC_BTN_OPEN_WEB   135

#define IDC_ROOM_GLOBAL    140
#define IDC_ROOM_GAME      141
#define IDC_BTN_SOC_REF    142
#define IDC_ED_ROSTER      143
#define IDC_ED_CHAT_LOG    144
#define IDC_ED_CHAT_IN     145
#define IDC_BTN_CHAT_SEND  146

#define IDC_ED_STATS_BOX   150
#define IDC_BTN_STAT_REF   151

enum fl_async_kind
{
	FL_ASYNC_LOGIN = 1,
	FL_ASYNC_REGISTER = 2,
	FL_ASYNC_LOGIN_CODE = 3,
	FL_ASYNC_RESET_PW = 4,
	FL_ASYNC_GEN_CODE = 5,
	FL_ASYNC_SOCIAL = 6,
	FL_ASYNC_CHAT_SEND = 7,
	FL_ASYNC_STATS = 8
};

struct fl_async_result
{
	int kind;
	int ok;
	char status[192];
	char code[16];
	char roster[4096];
	char chat[8192];
	char stats[4096];
};

static HANDLE s_ui_thread = NULL;
static HANDLE s_ready_ev = NULL;
static HWND s_hwnd = NULL;
static HWND s_host_hwnd = NULL;
static volatile long s_visible = 0;
static volatile long s_busy = 0;
static DWORD s_last_toggle_ms = 0;
static int s_prev_alt_f1 = 0;
static int s_prev_stab = 0;

static int s_tab = 0;       /* 0=Account, 1=Social, 2=Stats */
static int s_auth_mode = 0; /* 0=SignIn, 1=Register, 2=6-Digit Code/Reset */
static int s_room_game = 0; /* 0=global, 1=game_id */
static int s_win_w = 880;
static int s_win_h = 680;
static int s_guide_w = 330;

static char s_status_line[192] = "Offline Ready - Games & local profiles run with 0 network stalls.";
static int s_status_err = 0;
static char s_last_code[16] = "";
static char s_roster_txt[4096] = "Loading online players...";
static char s_chat_txt[8192] = "Loading room chat...";
static char s_stats_txt[4096] = "Click REFRESH STATS to query halostats.cc...";

static HFONT s_fnt_title = NULL;
static HFONT s_fnt_bold = NULL;
static HFONT s_fnt_reg = NULL;
static HFONT s_fnt_mono = NULL;
static HBRUSH s_br_bg = NULL;
static HBRUSH s_br_shell = NULL;
static HBRUSH s_br_hdr = NULL;
static HBRUSH s_br_panel = NULL;
static HBRUSH s_br_edit = NULL;

/* Control HWNDs */
static HWND h_tab_acc, h_tab_soc, h_tab_stat;
static HWND h_mode_in, h_mode_reg, h_mode_code;
static HWND h_lbl_1, h_lbl_2, h_lbl_3, h_lbl_4;
static HWND h_ed_user, h_ed_pass, h_ed_prof, h_ed_code;
static HWND h_btn_submit, h_btn_gen, h_btn_copy, h_btn_reset, h_btn_out, h_btn_openweb;
static HWND h_room_glob, h_room_gm, h_btn_soc_ref, h_ed_roster, h_ed_chat, h_ed_chat_in, h_btn_chat_send;
static HWND h_ed_stats, h_btn_stat_ref;

/* Internal helpers. */

struct fl_pid_hwnd_search
{
	DWORD pid;
	HWND best;
	long long best_area;
};

static BOOL CALLBACK fl_enum_host_cb(HWND hwnd, LPARAM lp)
{
	struct fl_pid_hwnd_search *s = (struct fl_pid_hwnd_search *)lp;
	DWORD wpid = 0;
	RECT r;
	if (hwnd == s_hwnd || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != NULL)
		return TRUE;
	GetWindowThreadProcessId(hwnd, &wpid);
	if (wpid == s->pid && GetWindowRect(hwnd, &r))
	{
		long long area = (long long)(r.right - r.left) * (long long)(r.bottom - r.top);
		if (area > s->best_area)
		{
			s->best_area = area;
			s->best = hwnd;
		}
	}
	return TRUE;
}

static HWND fl_find_host_hwnd(void)
{
	struct fl_pid_hwnd_search s;
	s.pid = GetCurrentProcessId();
	s.best = NULL;
	s.best_area = 0;
	EnumWindows(fl_enum_host_cb, (LPARAM)&s);
	return s.best;
}

static const char *fl_active_room_slug(void)
{
	return (s_room_game && g_fl.game_id[0]) ? g_fl.game_id : "global";
}

static void fl_set_status(const char *msg, int is_err)
{
	snprintf(s_status_line, sizeof(s_status_line), "%s", msg ? msg : "");
	s_status_err = is_err ? 1 : 0;
}

static void fl_draw_round_rect(HDC hdc, int x, int y, int w, int h, int r, COLORREF fill, COLORREF border, int bw)
{
	HBRUSH br = CreateSolidBrush(fill);
	HPEN pen = CreatePen(PS_SOLID, bw > 0 ? bw : 1, border);
	HGDIOBJ obr = SelectObject(hdc, br);
	HGDIOBJ open = SelectObject(hdc, pen);
	RoundRect(hdc, x, y, x + w, y + h, r, r);
	SelectObject(hdc, obr);
	SelectObject(hdc, open);
	DeleteObject(br);
	DeleteObject(pen);
}

static void fl_draw_brackets(HDC hdc, int x, int y, int w, int h, int arm, COLORREF col)
{
	HPEN pen = CreatePen(PS_SOLID, 2, col);
	HGDIOBJ open = SelectObject(hdc, pen);
	int r = x + w - 1, b = y + h - 1;
	MoveToEx(hdc, x, y + arm, NULL); LineTo(hdc, x, y); LineTo(hdc, x + arm, y);
	MoveToEx(hdc, r - arm, y, NULL); LineTo(hdc, r, y); LineTo(hdc, r, y + arm);
	MoveToEx(hdc, x, b - arm, NULL); LineTo(hdc, x, b); LineTo(hdc, x + arm, b);
	MoveToEx(hdc, r - arm, b, NULL); LineTo(hdc, r, b); LineTo(hdc, r, b - arm);
	SelectObject(hdc, open);
	DeleteObject(pen);
}

static int fl_guide_curve_x(int base_x, int y, int h, int bow, int bump_cy, int bump_r)
{
	double t = (h > 1) ? ((double)y / (double)h) : 0.0;
	double curve = 0.0, dy, bump = 0.0, span;
	if (t < 0.0) t = 0.0;
	if (t > 1.0) t = 1.0;
	/* Lightweight sin approximation (avoid requiring libm link in DLL) */
	{
		double u = t * 2.0 - 1.0;
		curve = (1.0 - u * u) * (double)bow;
	}
	span = (double)bump_r * 1.55;
	dy = (double)(y - bump_cy);
	if (dy > -span && dy < span)
	{
		double u = dy / span;
		double d = 1.0 - u * u;
		bump = d * d * (double)bump_r * 0.85;
	}
	return base_x + (int)(curve + bump);
}

static void fl_apply_curved_window_rgn(HWND hwnd, int w, int h)
{
	enum { SEGS = 32 };
	POINT pts[SEGS + 3];
	int i, bump_cy = (int)(h * 0.26), bump_r = 22, bow = 16;
	for (i = 0; i <= SEGS; i++)
	{
		int y = (h * i) / SEGS;
		double t = (double)i / (double)SEGS;
		double u = t * 2.0 - 1.0;
		int edge = (w - 22) + (int)((1.0 - u * u) * (double)bow);
		if (y > 46 && y < h - 46)
			edge = fl_guide_curve_x(w - 22, y, h, bow, bump_cy, bump_r);
		pts[i].x = edge;
		pts[i].y = y;
	}
	pts[SEGS + 1].x = 0; pts[SEGS + 1].y = h;
	pts[SEGS + 2].x = 0; pts[SEGS + 2].y = 0;
	SetWindowRgn(hwnd, CreatePolygonRgn(pts, SEGS + 3, WINDING), TRUE);
}

/* Async HTTP worker thread. */

struct fl_async_req
{
	int kind;
	char a[128];
	char b[128];
	char c[128];
	char d[192];
};

static DWORD WINAPI fl_async_worker_proc(LPVOID param)
{
	struct fl_async_req *rq = (struct fl_async_req *)param;
	struct fl_async_result *res = (struct fl_async_result *)calloc(1, sizeof(*res));
	if (res)
	{
		res->kind = rq->kind;
		switch (rq->kind)
		{
		case FL_ASYNC_LOGIN:
			res->ok = fl_core_auth_login(rq->a, rq->b, res->status, sizeof(res->status));
			break;
		case FL_ASYNC_REGISTER:
			res->ok = fl_core_auth_register(rq->a, rq->b, rq->c, res->status, sizeof(res->status));
			break;
		case FL_ASYNC_LOGIN_CODE:
			res->ok = fl_core_auth_login_by_code(rq->a, res->status, sizeof(res->status));
			break;
		case FL_ASYNC_RESET_PW:
			res->ok = fl_core_auth_reset_pw_by_code(rq->a, rq->b, rq->c, res->status, sizeof(res->status));
			break;
		case FL_ASYNC_GEN_CODE:
			res->ok = fl_core_generate_device_code(res->code, sizeof(res->code), res->status, sizeof(res->status));
			if (res->ok)
				snprintf(res->status, sizeof(res->status), "Generated 6-digit device code: %s (valid 10 min).", res->code);
			break;
		case FL_ASYNC_SOCIAL:
			res->ok = fl_core_fetch_social(rq->a, res->roster, sizeof(res->roster), res->chat, sizeof(res->chat),
				res->status, sizeof(res->status));
			if (res->ok)
				snprintf(res->status, sizeof(res->status), "Synced #%s social feed.", rq->a);
			break;
		case FL_ASYNC_CHAT_SEND:
			res->ok = fl_core_send_chat(rq->a, rq->d, res->status, sizeof(res->status));
			if (res->ok)
			{
				fl_core_fetch_social(rq->a, res->roster, sizeof(res->roster), res->chat, sizeof(res->chat), NULL, 0);
				snprintf(res->status, sizeof(res->status), "Sent chat message to #%s.", rq->a);
			}
			break;
		case FL_ASYNC_STATS:
			res->ok = fl_core_fetch_stats(res->stats, sizeof(res->stats), res->status, sizeof(res->status));
			if (res->ok)
				snprintf(res->status, sizeof(res->status), "Loaded Service Record from halostats.cc.");
			break;
		default:
			break;
		}
		if (s_hwnd && IsWindow(s_hwnd))
			PostMessageA(s_hwnd, FL_MSG_ASYNC_DONE, 0, (LPARAM)res);
		else
			free(res);
	}
	InterlockedExchange(&s_busy, 0);
	free(rq);
	return 0;
}

static void fl_launch_async(int kind, const char *a, const char *b, const char *c, const char *d)
{
	struct fl_async_req *rq;
	HANDLE th;
	if (InterlockedCompareExchange(&s_busy, 1, 0) != 0)
	{
		fl_set_status("Network request already in progress...", 0);
		InvalidateRect(s_hwnd, NULL, FALSE);
		return;
	}
	rq = (struct fl_async_req *)calloc(1, sizeof(*rq));
	if (!rq) { InterlockedExchange(&s_busy, 0); return; }
	rq->kind = kind;
	if (a) snprintf(rq->a, sizeof(rq->a), "%s", a);
	if (b) snprintf(rq->b, sizeof(rq->b), "%s", b);
	if (c) snprintf(rq->c, sizeof(rq->c), "%s", c);
	if (d) snprintf(rq->d, sizeof(rq->d), "%s", d);

	th = CreateThread(NULL, 0, fl_async_worker_proc, rq, 0, NULL);
	if (!th)
	{
		InterlockedExchange(&s_busy, 0);
		free(rq);
		return;
	}
	CloseHandle(th);
}

/* Window layout and visibility sync. */

static void fl_sync_control_visibility(void)
{
	int signed_in = g_fl.signed_in ? 1 : 0;
	int t0 = (s_tab == 0), t1 = (s_tab == 1), t2 = (s_tab == 2);
	int m0 = (t0 && !signed_in && s_auth_mode == 0);
	int m1 = (t0 && !signed_in && s_auth_mode == 1);
	int m2 = (t0 && !signed_in && s_auth_mode == 2);

	ShowWindow(h_mode_in, (t0 && !signed_in) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_mode_reg, (t0 && !signed_in) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_mode_code, (t0 && !signed_in) ? SW_SHOW : SW_HIDE);

	ShowWindow(h_lbl_1, (m0 || m1 || m2) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_user, (m0 || m1 || m2) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_lbl_2, (m0 || m1 || m2) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_pass, (m0 || m1 || m2) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_lbl_3, m1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_prof, m1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_lbl_4, (m2 || (t0 && signed_in)) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_code, (m2 || (t0 && signed_in)) ? SW_SHOW : SW_HIDE);

	ShowWindow(h_btn_submit, (m0 || m1 || m2) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_gen, (m2 || (t0 && signed_in)) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_copy, (m2 || (t0 && signed_in)) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_reset, m2 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_out, (t0 && signed_in) ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_openweb, (t0 && signed_in) ? SW_SHOW : SW_HIDE);

	if (m0)
	{
		SetWindowTextA(h_lbl_1, "USERNAME:");
		SetWindowTextA(h_lbl_2, "PASSWORD:");
		SetWindowTextA(h_btn_submit, "SIGN IN & LINK THIS PC");
		MoveWindow(h_lbl_1, 356, 174, 150, 20, TRUE);
		MoveWindow(h_ed_user, 356, 196, 224, 30, TRUE);
		MoveWindow(h_lbl_2, 596, 174, 150, 20, TRUE);
		MoveWindow(h_ed_pass, 596, 196, 224, 30, TRUE);
		MoveWindow(h_btn_submit, 356, 246, 260, 36, TRUE);
	}
	else if (m1)
	{
		SetWindowTextA(h_lbl_1, "NEW USERNAME:");
		SetWindowTextA(h_lbl_3, "PROFILE GAMERTAG:");
		SetWindowTextA(h_lbl_2, "PASSWORD (4+ CHARS):");
		SetWindowTextA(h_btn_submit, "CREATE HALOSTATS ACCOUNT");
		MoveWindow(h_lbl_1, 356, 174, 150, 20, TRUE);
		MoveWindow(h_ed_user, 356, 196, 150, 30, TRUE);
		MoveWindow(h_lbl_3, 518, 174, 150, 20, TRUE);
		MoveWindow(h_ed_prof, 518, 196, 150, 30, TRUE);
		MoveWindow(h_lbl_2, 680, 174, 146, 20, TRUE);
		MoveWindow(h_ed_pass, 680, 196, 146, 30, TRUE);
		MoveWindow(h_btn_submit, 356, 246, 276, 36, TRUE);
	}
	else if (m2)
	{
		SetWindowTextA(h_lbl_4, "6-DIGIT HARDWARE CODE:");
		SetWindowTextA(h_lbl_1, "USERNAME (FOR PW RESET):");
		SetWindowTextA(h_lbl_2, "NEW PASSWORD (FOR RESET):");
		SetWindowTextA(h_btn_submit, "LOGIN WITH 6-DIGIT CODE");
		MoveWindow(h_lbl_4, 356, 170, 200, 20, TRUE);
		MoveWindow(h_ed_code, 356, 192, 160, 30, TRUE);
		MoveWindow(h_btn_gen, 528, 190, 164, 34, TRUE);
		MoveWindow(h_btn_copy, 702, 190, 118, 34, TRUE);
		MoveWindow(h_btn_submit, 356, 236, 236, 34, TRUE);
		MoveWindow(h_lbl_1, 356, 286, 220, 20, TRUE);
		MoveWindow(h_ed_user, 356, 308, 220, 30, TRUE);
		MoveWindow(h_lbl_2, 588, 286, 220, 20, TRUE);
		MoveWindow(h_ed_pass, 588, 308, 220, 30, TRUE);
		MoveWindow(h_btn_reset, 356, 354, 192, 34, TRUE);
	}
	else if (t0 && signed_in)
	{
		SetWindowTextA(h_lbl_4, "LINK / RECOVERY CODE:");
		MoveWindow(h_lbl_4, 356, 262, 200, 20, TRUE);
		MoveWindow(h_ed_code, 356, 286, 164, 32, TRUE);
		MoveWindow(h_btn_gen, 530, 285, 168, 34, TRUE);
		MoveWindow(h_btn_copy, 708, 285, 112, 34, TRUE);
		MoveWindow(h_btn_openweb, 356, 342, 220, 36, TRUE);
		MoveWindow(h_btn_out, 590, 342, 146, 36, TRUE);
	}

	ShowWindow(h_room_glob, t1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_room_gm, t1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_soc_ref, t1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_roster, t1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_chat, t1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_ed_chat_in, t1 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_chat_send, t1 ? SW_SHOW : SW_HIDE);

	ShowWindow(h_ed_stats, t2 ? SW_SHOW : SW_HIDE);
	ShowWindow(h_btn_stat_ref, t2 ? SW_SHOW : SW_HIDE);

	{
		HWND toggles[] = {
			h_tab_acc, h_tab_soc, h_tab_stat,
			h_mode_in, h_mode_reg, h_mode_code,
			h_room_glob, h_room_gm
		};
		int i;
		for (i = 0; i < (int)(sizeof(toggles) / sizeof(toggles[0])); ++i)
		{
			if (toggles[i])
				InvalidateRect(toggles[i], NULL, FALSE);
		}
	}
	RedrawWindow(s_hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

/* Owner-drawn pill buttons and custom painting. */

static void fl_paint_button(const DRAWITEMSTRUCT *dis)
{
	HDC hdc = dis->hDC;
	RECT rc = dis->rcItem;
	int id = (int)dis->CtlID;
	int active = 0;
	int is_toggle = (id == IDC_TAB_ACCOUNT || id == IDC_TAB_SOCIAL || id == IDC_TAB_STATS ||
	                 id == IDC_MODE_SIGNIN || id == IDC_MODE_REGISTER || id == IDC_MODE_CODE ||
	                 id == IDC_ROOM_GLOBAL || id == IDC_ROOM_GAME);
	COLORREF fill = is_toggle ? RGB(10, 24, 46) : RGB(14, 32, 58);
	COLORREF border = is_toggle ? RGB(38, 96, 150) : RGB(56, 189, 248);
	COLORREF txt = is_toggle ? RGB(162, 202, 232) : RGB(224, 242, 254);
	char text[64] = "";

	GetWindowTextA(dis->hwndItem, text, sizeof(text));
	if (id == IDC_TAB_ACCOUNT && s_tab == 0) active = 1;
	else if (id == IDC_TAB_SOCIAL && s_tab == 1) active = 1;
	else if (id == IDC_TAB_STATS && s_tab == 2) active = 1;
	else if (id == IDC_MODE_SIGNIN && s_auth_mode == 0) active = 1;
	else if (id == IDC_MODE_REGISTER && s_auth_mode == 1) active = 1;
	else if (id == IDC_MODE_CODE && s_auth_mode == 2) active = 1;
	else if (id == IDC_ROOM_GLOBAL && s_room_game == 0) active = 1;
	else if (id == IDC_ROOM_GAME && s_room_game == 1) active = 1;

	if (id == IDC_BTN_RESUME || id == IDC_BTN_CHAT_SEND)
	{
		fill = RGB(16, 128, 72);
		border = RGB(52, 211, 153);
		txt = RGB(240, 255, 248);
	}
	else if (id == IDC_BTN_SIGNOUT)
	{
		fill = RGB(120, 28, 36);
		border = RGB(239, 68, 68);
		txt = RGB(255, 232, 235);
	}
	else if (id == IDC_BTN_SUBMIT || id == IDC_BTN_OPEN_WEB)
	{
		fill = RGB(24, 118, 184);
		border = RGB(96, 206, 255);
		txt = RGB(244, 252, 255);
	}
	else if (id == IDC_BTN_GENCODE || id == IDC_BTN_RESETPW)
	{
		fill = RGB(74, 52, 16);
		border = RGB(245, 166, 35);
		txt = RGB(255, 238, 198);
	}
	else if (active)
	{
		fill = RGB(22, 92, 148);
		border = RGB(112, 214, 255);
		txt = RGB(255, 255, 255);
	}

	if (dis->itemState & ODS_SELECTED)
	{
		int r = (int)GetRValue(fill) + 18;
		int g = (int)GetGValue(fill) + 18;
		int b = (int)GetBValue(fill) + 18;
		fill = RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
	}

	{
		HBRUSH br_back = s_br_panel;
		if (id == IDC_BTN_WEBGUIDE || id == IDC_BTN_RESUME)
			br_back = s_br_hdr;
		else if (id == IDC_TAB_ACCOUNT || id == IDC_TAB_SOCIAL || id == IDC_TAB_STATS)
			br_back = s_br_shell;
		FillRect(hdc, &rc, br_back);
	}
	fl_draw_round_rect(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, 12, fill, border, active ? 2 : 1);
	SetBkMode(hdc, TRANSPARENT);
	SetTextColor(hdc, txt);
	SelectObject(hdc, s_fnt_bold);
	DrawTextA(hdc, text, -1, (LPRECT)&rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static void fl_paint_window(HWND hwnd, HDC hdc)
{
	RECT cr, r;
	char buf[256], game_upper[32], clk_str[16];
	size_t i;
	time_t now_t = time(NULL);
	struct tm *lt = localtime(&now_t);
	int spine_x = s_guide_w - 22;
	int bump_cy = (int)(0.26 * (double)s_win_h);
	GetClientRect(hwnd, &cr);
	if (lt) snprintf(clk_str, sizeof(clk_str), "%02d:%02d", lt->tm_hour, lt->tm_min);
	else snprintf(clk_str, sizeof(clk_str), "12:00");

	/* Outer Halo CE Cobalt-Sapphire Curved Guide Blade Shell + Sub-Blade */
	FillRect(hdc, &cr, s_br_bg);
	fl_draw_round_rect(hdc, -6, 0, s_guide_w, cr.bottom, 16, RGB(7, 22, 48), RGB(74, 192, 255), 2);
	/* Primary Curved Metallic Cobalt Spine Accent */
	fl_draw_round_rect(hdc, spine_x, 0, 24, cr.bottom, 12, RGB(18, 48, 86), RGB(124, 214, 255), 2);
	/* 4-Quadrant Glowing Cyan Ring of Light in Upper Spine */
	fl_draw_round_rect(hdc, spine_x - 3, bump_cy - 18, 28, 36, 18, RGB(10, 34, 66), RGB(112, 214, 255), 2);
	fl_draw_round_rect(hdc, spine_x + 3, bump_cy - 12, 16, 24, 12, RGB(18, 62, 108), RGB(166, 234, 255), 2);

	/* Left Primary Guide Blade Top Cap (<GAME> - LITE + HH:MM) */
	fl_draw_round_rect(hdc, 8, 10, spine_x - 16, 44, 10, RGB(10, 30, 60), RGB(64, 164, 235), 1);
	for (i = 0; g_fl.game_id[i] && i + 1 < sizeof(game_upper); i++)
		game_upper[i] = (char)toupper((unsigned char)g_fl.game_id[i]);
	game_upper[i] = '\0';
	snprintf(buf, sizeof(buf), "%s  -  %s", game_upper[0] ? game_upper : "HALO CE",
		g_fl.signed_in ? "LIVE" : "LITE");
	SetBkMode(hdc, TRANSPARENT);
	SelectObject(hdc, s_fnt_bold);
	SetTextColor(hdc, g_fl.signed_in ? RGB(112, 235, 182) : RGB(152, 216, 255));
	SetRect(&r, 18, 14, spine_x - 68, 48);
	DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	SetTextColor(hdc, RGB(240, 250, 255));
	SetRect(&r, spine_x - 66, 14, spine_x - 16, 48);
	DrawTextA(hdc, clk_str, -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	/* Left Primary Guide Blade Focused Frosted Ice-Blue Gamercard */
	fl_draw_round_rect(hdc, 14, 66, spine_x - 28, 70, 10, RGB(206, 234, 252), RGB(144, 222, 255), 2);
	SelectObject(hdc, s_fnt_bold);
	SetTextColor(hdc, RGB(10, 28, 48));
	SetRect(&r, 26, 76, spine_x - 24, 102);
	DrawTextA(hdc, g_fl.gamertag[0] ? g_fl.gamertag : "Spartan", -1, &r, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	SelectObject(hdc, s_fnt_reg);
	SetTextColor(hdc, RGB(28, 62, 92));
	snprintf(buf, sizeof(buf), "%s  -  %s", g_fl.signed_in ? "Online" : "Offline Local", g_fl.player_id);
	SetRect(&r, 26, 104, spine_x - 24, 128);
	DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

	/* Left Primary Guide Blade Frosted Footer Plate */
	fl_draw_round_rect(hdc, 14, cr.bottom - 104, spine_x - 28, 50, 10, RGB(22, 62, 110), RGB(96, 206, 255), 1);
	SelectObject(hdc, s_fnt_title);
	SetTextColor(hdc, RGB(236, 248, 255));
	SetRect(&r, 28, cr.bottom - 98, spine_x - 24, cr.bottom - 70);
	DrawTextA(hdc, "FABERONLINE", -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	SelectObject(hdc, s_fnt_reg);
	SetTextColor(hdc, RGB(154, 222, 255));
	SetRect(&r, 28, cr.bottom - 72, spine_x - 24, cr.bottom - 56);
	DrawTextA(hdc, "HALO CE OVERLAY", -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	/* Right Secondary Sub-Blade Shell */
	fl_draw_round_rect(hdc, s_guide_w + 8, 28, cr.right - s_guide_w - 30, cr.bottom - 74, 14, RGB(8, 22, 44), RGB(74, 192, 255), 2);
	fl_draw_brackets(hdc, s_guide_w + 16, 36, cr.right - s_guide_w - 46, cr.bottom - 90, 14, RGB(125, 211, 252));

	SelectObject(hdc, s_fnt_title);
	SetTextColor(hdc, RGB(236, 248, 255));
	SetRect(&r, s_guide_w + 26, 46, cr.right - 56, 76);
	DrawTextA(hdc, s_tab == 0 ? "ACCOUNT & PROFILE" : (s_tab == 1 ? "FRIENDS & COMMS" : "SERVICE RECORD"),
		-1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	if (s_tab == 0)
	{
		if (g_fl.signed_in)
		{
			fl_draw_round_rect(hdc, 356, 134, cr.right - 404, 114, 10, RGB(13, 33, 62), RGB(52, 211, 153), 1);
			SelectObject(hdc, s_fnt_title);
			SetTextColor(hdc, RGB(240, 252, 255));
			SetRect(&r, 374, 144, cr.right - 410, 174);
			DrawTextA(hdc, g_fl.gamertag[0] ? g_fl.gamertag : "Spartan", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

			SelectObject(hdc, s_fnt_reg);
			SetTextColor(hdc, RGB(125, 211, 252));
			snprintf(buf, sizeof(buf), "@%s  |  HW ID: %s",
				g_fl.username[0] ? g_fl.username : "spartan", g_fl.player_id);
			SetRect(&r, 374, 180, cr.right - 410, 206);
			DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

			SetTextColor(hdc, RGB(148, 210, 184));
			SetRect(&r, 374, 208, cr.right - 410, 234);
			DrawTextA(hdc, "Shared across FaberOnline, FaberCE & OpenForge.", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
		}
		else
		{
			SelectObject(hdc, s_fnt_reg);
			SetTextColor(hdc, RGB(156, 188, 218));
			SetRect(&r, 356, cr.bottom - 104, cr.right - 46, cr.bottom - 58);
			snprintf(buf, sizeof(buf),
				"PC Hardware ID: %s  |  Offline play works without signing in.\r\n"
				"6-digit password reset requires a previously linked PC.",
				g_fl.player_id);
			DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
		}
	}
	else if (s_tab == 1)
	{
		SelectObject(hdc, s_fnt_bold);
		SetTextColor(hdc, RGB(125, 211, 252));
		SetRect(&r, 356, 166, 540, 184);
		DrawTextA(hdc, "ONLINE ROSTER", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
		SetRect(&r, 560, 166, cr.right - 40, 184);
		DrawTextA(hdc, "FABERLIVE CHAT", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
	}

	/* Bottom Status Bar */
	fl_draw_round_rect(hdc, 10, cr.bottom - 38, cr.right - 42, 26, 6, RGB(10, 28, 54), RGB(42, 118, 178), 1);
	SelectObject(hdc, s_fnt_reg);
	SetTextColor(hdc, s_status_err ? RGB(248, 113, 113) : RGB(125, 211, 252));
	SetRect(&r, 20, cr.bottom - 36, cr.right - 250, cr.bottom - 14);
	DrawTextA(hdc, s_status_line, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	SetTextColor(hdc, RGB(182, 212, 236));
	SetRect(&r, cr.right - 246, cr.bottom - 36, cr.right - 48, cr.bottom - 14);
	DrawTextA(hdc, "[Alt+F1] / [ESC] Resume", -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

/* Overlay window procedure and controls. */

static HWND fl_mk_ctrl(HWND parent, const char *cls, const char *txt, DWORD style, int x, int y, int w, int h, int id, HFONT fnt)
{
	HWND c = CreateWindowExA(0, cls, txt, WS_CHILD | WS_TABSTOP | style, x, y, w, h, parent, (HMENU)(INT_PTR)id, NULL, NULL);
	if (c && fnt) SendMessageA(c, WM_SETFONT, (WPARAM)fnt, TRUE);
	return c;
}

static LRESULT CALLBACK fl_overlay_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_CREATE:
		s_fnt_title = CreateFontA(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
		s_fnt_bold = CreateFontA(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
		s_fnt_reg = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
		s_fnt_mono = CreateFontA(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, "Consolas");
		s_br_bg = CreateSolidBrush(RGB(5, 13, 25));
		s_br_shell = CreateSolidBrush(RGB(7, 18, 34));
		s_br_hdr = CreateSolidBrush(RGB(11, 27, 50));
		s_br_panel = CreateSolidBrush(RGB(10, 24, 46));
		s_br_edit = CreateSolidBrush(RGB(7, 17, 32));

		h_tab_soc = fl_mk_ctrl(hwnd, "BUTTON", "Friends & Online", WS_VISIBLE | BS_OWNERDRAW, 16, 154, 276, 38, IDC_TAB_SOCIAL, s_fnt_bold);
		h_tab_stat = fl_mk_ctrl(hwnd, "BUTTON", "Service Record & Stats", WS_VISIBLE | BS_OWNERDRAW, 16, 200, 276, 38, IDC_TAB_STATS, s_fnt_bold);
		h_tab_acc = fl_mk_ctrl(hwnd, "BUTTON", "Account & Profile", WS_VISIBLE | BS_OWNERDRAW, 16, 246, 276, 38, IDC_TAB_ACCOUNT, s_fnt_bold);
		(void)fl_mk_ctrl(hwnd, "BUTTON", "OPEN HALOSTATS.CC", WS_VISIBLE | BS_OWNERDRAW, 16, 304, 276, 36, IDC_BTN_WEBGUIDE, s_fnt_bold);
		(void)fl_mk_ctrl(hwnd, "BUTTON", "RESUME GAME [ESC]", WS_VISIBLE | BS_OWNERDRAW, 16, 350, 276, 36, IDC_BTN_RESUME, s_fnt_bold);

		/* Account Controls inside Right Sub-Blade */
		h_mode_in = fl_mk_ctrl(hwnd, "BUTTON", "SIGN IN", BS_OWNERDRAW, 356, 122, 120, 30, IDC_MODE_SIGNIN, s_fnt_bold);
		h_mode_reg = fl_mk_ctrl(hwnd, "BUTTON", "CREATE ACCOUNT", BS_OWNERDRAW, 486, 122, 148, 30, IDC_MODE_REGISTER, s_fnt_bold);
		h_mode_code = fl_mk_ctrl(hwnd, "BUTTON", "6-DIGIT CODE / RESET", BS_OWNERDRAW, 644, 122, 178, 30, IDC_MODE_CODE, s_fnt_bold);

		h_lbl_1 = fl_mk_ctrl(hwnd, "STATIC", "USERNAME:", 0, 356, 174, 160, 20, 0, s_fnt_bold);
		h_lbl_2 = fl_mk_ctrl(hwnd, "STATIC", "PASSWORD:", 0, 596, 174, 160, 20, 0, s_fnt_bold);
		h_lbl_3 = fl_mk_ctrl(hwnd, "STATIC", "GAMERTAG:", 0, 518, 174, 160, 20, 0, s_fnt_bold);
		h_lbl_4 = fl_mk_ctrl(hwnd, "STATIC", "6-DIGIT CODE:", 0, 356, 262, 190, 20, 0, s_fnt_bold);

		h_ed_user = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | WS_BORDER, 356, 196, 224, 30, IDC_ED_USER, s_fnt_reg);
		h_ed_pass = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | ES_PASSWORD | WS_BORDER, 596, 196, 224, 30, IDC_ED_PASS, s_fnt_reg);
		h_ed_prof = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | WS_BORDER, 518, 196, 150, 30, IDC_ED_PROFILE, s_fnt_reg);
		h_ed_code = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | ES_UPPERCASE | WS_BORDER, 356, 192, 160, 30, IDC_ED_CODE, s_fnt_mono);

		h_btn_submit = fl_mk_ctrl(hwnd, "BUTTON", "SIGN IN & LINK THIS PC", BS_OWNERDRAW, 356, 246, 260, 36, IDC_BTN_SUBMIT, s_fnt_bold);
		h_btn_gen = fl_mk_ctrl(hwnd, "BUTTON", "GEN 6-DIGIT CODE", BS_OWNERDRAW, 530, 285, 168, 34, IDC_BTN_GENCODE, s_fnt_bold);
		h_btn_copy = fl_mk_ctrl(hwnd, "BUTTON", "COPY CODE", BS_OWNERDRAW, 708, 285, 112, 34, IDC_BTN_COPYCODE, s_fnt_bold);
		h_btn_reset = fl_mk_ctrl(hwnd, "BUTTON", "RESET PASSWORD", BS_OWNERDRAW, 356, 354, 192, 34, IDC_BTN_RESETPW, s_fnt_bold);
		h_btn_openweb = fl_mk_ctrl(hwnd, "BUTTON", "OPEN HALOSTATS.CC", BS_OWNERDRAW, 356, 342, 220, 36, IDC_BTN_OPEN_WEB, s_fnt_bold);
		h_btn_out = fl_mk_ctrl(hwnd, "BUTTON", "SIGN OUT", BS_OWNERDRAW, 590, 342, 146, 36, IDC_BTN_SIGNOUT, s_fnt_bold);

		/* Friends & Chat Controls */
		h_room_glob = fl_mk_ctrl(hwnd, "BUTTON", "#GLOBAL", BS_OWNERDRAW, 356, 122, 112, 30, IDC_ROOM_GLOBAL, s_fnt_bold);
		h_room_gm = fl_mk_ctrl(hwnd, "BUTTON", "#GAME ROOM", BS_OWNERDRAW, 476, 122, 134, 30, IDC_ROOM_GAME, s_fnt_bold);
		h_btn_soc_ref = fl_mk_ctrl(hwnd, "BUTTON", "REFRESH FEED", BS_OWNERDRAW, 694, 122, 136, 30, IDC_BTN_SOC_REF, s_fnt_bold);
		h_ed_roster = fl_mk_ctrl(hwnd, "EDIT", s_roster_txt, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
			356, 188, 194, 392, IDC_ED_ROSTER, s_fnt_mono);
		h_ed_chat = fl_mk_ctrl(hwnd, "EDIT", s_chat_txt, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
			560, 188, 270, 346, IDC_ED_CHAT_LOG, s_fnt_mono);
		h_ed_chat_in = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | WS_BORDER, 560, 544, 182, 32, IDC_ED_CHAT_IN, s_fnt_reg);
		h_btn_chat_send = fl_mk_ctrl(hwnd, "BUTTON", "SEND", BS_OWNERDRAW, 750, 543, 80, 34, IDC_BTN_CHAT_SEND, s_fnt_bold);

		/* Service Record Controls */
		h_btn_stat_ref = fl_mk_ctrl(hwnd, "BUTTON", "REFRESH STATS", BS_OWNERDRAW, 694, 122, 136, 30, IDC_BTN_STAT_REF, s_fnt_bold);
		h_ed_stats = fl_mk_ctrl(hwnd, "EDIT", s_stats_txt, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
			356, 166, 474, 414, IDC_ED_STATS_BOX, s_fnt_mono);

		fl_sync_control_visibility();
		return 0;

	case WM_CTLCOLOREDIT:
	case WM_CTLCOLORSTATIC:
	{
		HDC hdc = (HDC)wp;
		HWND ctl = (HWND)lp;
		SetBkColor(hdc, (ctl == h_lbl_1 || ctl == h_lbl_2 || ctl == h_lbl_3 || ctl == h_lbl_4) ? RGB(10, 24, 46) : RGB(7, 17, 32));
		SetTextColor(hdc, (ctl == h_lbl_1 || ctl == h_lbl_2 || ctl == h_lbl_3 || ctl == h_lbl_4) ? RGB(125, 211, 252) : RGB(236, 246, 255));
		return (LRESULT)((ctl == h_lbl_1 || ctl == h_lbl_2 || ctl == h_lbl_3 || ctl == h_lbl_4) ? s_br_panel : s_br_edit);
	}

	case WM_DRAWITEM:
		fl_paint_button((const DRAWITEMSTRUCT *)lp);
		return TRUE;

	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);
		fl_paint_window(hwnd, hdc);
		EndPaint(hwnd, &ps);
		return 0;
	}

	case WM_CLOSE:
		fl_overlay_hide();
		return 0;

	case FL_MSG_SHOW:
	{
		int tab = (int)wp;
		int auth = (int)lp;
		int sx = 0, sy = 0;
		RECT hr;
		if (tab == 0) s_tab = 0;
		else if (tab == 4) s_tab = 1;
		else if (tab >= 1 && tab <= 3) s_tab = 2;
		if (auth >= 0 && auth <= 2) { s_tab = 0; s_auth_mode = auth; }
		fl_core_reload_session();
		if (g_fl.active_code[0])
		{
			snprintf(s_last_code, sizeof(s_last_code), "%s", g_fl.active_code);
			SetWindowTextA(h_ed_code, s_last_code);
		}
		if (s_host_hwnd && IsWindow(s_host_hwnd) && GetWindowRect(s_host_hwnd, &hr))
		{
			sx = hr.left;
			sy = hr.top + ((hr.bottom - hr.top) - s_win_h) / 2;
		}
		else
		{
			RECT wa;
			SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
			sx = wa.left;
			sy = wa.top + ((wa.bottom - wa.top) - s_win_h) / 2;
		}
		if (sx < 0) sx = 0;
		if (sy < 0) sy = 0;
		fl_sync_control_visibility();
		fl_apply_curved_window_rgn(hwnd, s_win_w, s_win_h);
		SetWindowPos(hwnd, HWND_TOPMOST, sx, sy, s_win_w, s_win_h, SWP_SHOWWINDOW);
		SetForegroundWindow(hwnd);
		InterlockedExchange(&s_visible, 1);
		if (s_tab == 1)
			fl_launch_async(FL_ASYNC_SOCIAL, fl_active_room_slug(), NULL, NULL, NULL);
		else if (s_tab == 2)
			fl_launch_async(FL_ASYNC_STATS, NULL, NULL, NULL, NULL);
		return 0;
	}

	case FL_MSG_HIDE:
		ShowWindow(hwnd, SW_HIDE);
		InterlockedExchange(&s_visible, 0);
		if (s_host_hwnd && IsWindow(s_host_hwnd))
			SetForegroundWindow(s_host_hwnd);
		return 0;

	case FL_MSG_ASYNC_DONE:
	{
		struct fl_async_result *res = (struct fl_async_result *)lp;
		if (res)
		{
			fl_set_status(res->status, res->ok ? 0 : 1);
			if (res->kind == FL_ASYNC_GEN_CODE && res->ok && res->code[0])
			{
				snprintf(s_last_code, sizeof(s_last_code), "%s", res->code);
				SetWindowTextA(h_ed_code, s_last_code);
			}
			else if ((res->kind == FL_ASYNC_LOGIN || res->kind == FL_ASYNC_REGISTER ||
					  res->kind == FL_ASYNC_LOGIN_CODE || res->kind == FL_ASYNC_RESET_PW) && res->ok)
			{
				SetWindowTextA(h_ed_pass, "");
				fl_sync_control_visibility();
			}
			else if ((res->kind == FL_ASYNC_SOCIAL || res->kind == FL_ASYNC_CHAT_SEND) && res->ok)
			{
				snprintf(s_roster_txt, sizeof(s_roster_txt), "%s", res->roster);
				snprintf(s_chat_txt, sizeof(s_chat_txt), "%s", res->chat);
				SetWindowTextA(h_ed_roster, s_roster_txt);
				SetWindowTextA(h_ed_chat, s_chat_txt);
				if (res->kind == FL_ASYNC_CHAT_SEND)
					SetWindowTextA(h_ed_chat_in, "");
			}
			else if (res->kind == FL_ASYNC_STATS && res->ok)
			{
				snprintf(s_stats_txt, sizeof(s_stats_txt), "%s", res->stats);
				SetWindowTextA(h_ed_stats, s_stats_txt);
			}
			free(res);
		}
		InvalidateRect(hwnd, NULL, FALSE);
		return 0;
	}

	case FL_MSG_QUIT:
		DestroyWindow(hwnd);
		return 0;

	case WM_COMMAND:
	{
		int id = LOWORD(wp);
		if (HIWORD(wp) != BN_CLICKED)
			return 0;
		if (id == IDC_BTN_RESUME)
		{
			fl_overlay_hide();
		}
		else if (id == IDC_BTN_WEBGUIDE || id == IDC_BTN_OPEN_WEB)
		{
			char url[256];
			snprintf(url, sizeof(url), "https://%s/?player=%s&game=%s",
				FL_HOST_A, g_fl.player_id, g_fl.game_id[0] ? g_fl.game_id : "halo");
			ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
			fl_set_status("Opened halostats.cc in browser.", 0);
			InvalidateRect(hwnd, NULL, FALSE);
		}
		else if (id == IDC_TAB_ACCOUNT || id == IDC_TAB_SOCIAL || id == IDC_TAB_STATS)
		{
			s_tab = (id == IDC_TAB_ACCOUNT) ? 0 : (id == IDC_TAB_SOCIAL ? 1 : 2);
			fl_sync_control_visibility();
			if (s_tab == 1)
				fl_launch_async(FL_ASYNC_SOCIAL, fl_active_room_slug(), NULL, NULL, NULL);
			else if (s_tab == 2)
				fl_launch_async(FL_ASYNC_STATS, NULL, NULL, NULL, NULL);
		}
		else if (id == IDC_MODE_SIGNIN || id == IDC_MODE_REGISTER || id == IDC_MODE_CODE)
		{
			s_auth_mode = (id == IDC_MODE_SIGNIN) ? 0 : (id == IDC_MODE_REGISTER ? 1 : 2);
			fl_sync_control_visibility();
		}
		else if (id == IDC_BTN_SUBMIT)
		{
			char u[96] = "", p[96] = "", pr[96] = "", c[32] = "";
			GetWindowTextA(h_ed_user, u, sizeof(u));
			GetWindowTextA(h_ed_pass, p, sizeof(p));
			GetWindowTextA(h_ed_prof, pr, sizeof(pr));
			GetWindowTextA(h_ed_code, c, sizeof(c));
			if (s_auth_mode == 0)
			{
				fl_set_status("Signing in to halostats.cc...", 0);
				fl_launch_async(FL_ASYNC_LOGIN, u, p, NULL, NULL);
			}
			else if (s_auth_mode == 1)
			{
				fl_set_status("Creating halostats.cc account...", 0);
				fl_launch_async(FL_ASYNC_REGISTER, u, pr, p, NULL);
			}
			else
			{
				fl_set_status("Signing in with 6-digit code...", 0);
				fl_launch_async(FL_ASYNC_LOGIN_CODE, c, NULL, NULL, NULL);
			}
			InvalidateRect(hwnd, NULL, FALSE);
		}
		else if (id == IDC_BTN_GENCODE)
		{
			fl_set_status("Generating 6-digit hardware code...", 0);
			InvalidateRect(hwnd, NULL, FALSE);
			fl_launch_async(FL_ASYNC_GEN_CODE, NULL, NULL, NULL, NULL);
		}
		else if (id == IDC_BTN_COPYCODE)
		{
			char c[32] = "";
			GetWindowTextA(h_ed_code, c, sizeof(c));
			if (c[0] && OpenClipboard(hwnd))
			{
				HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, strlen(c) + 1);
				if (hg)
				{
					char *dst = (char *)GlobalLock(hg);
					if (dst) { memcpy(dst, c, strlen(c) + 1); GlobalUnlock(hg); }
					EmptyClipboard();
					SetClipboardData(CF_TEXT, hg);
				}
				CloseClipboard();
				fl_set_status("Copied 6-digit code to clipboard.", 0);
			}
			else
				fl_set_status("Generate a 6-digit code first.", 1);
			InvalidateRect(hwnd, NULL, FALSE);
		}
		else if (id == IDC_BTN_RESETPW)
		{
			char u[96] = "", c[32] = "", npw[96] = "";
			GetWindowTextA(h_ed_user, u, sizeof(u));
			GetWindowTextA(h_ed_code, c, sizeof(c));
			GetWindowTextA(h_ed_pass, npw, sizeof(npw));
			fl_set_status("Resetting password via linked hardware ID...", 0);
			InvalidateRect(hwnd, NULL, FALSE);
			fl_launch_async(FL_ASYNC_RESET_PW, u, c, npw, NULL);
		}
		else if (id == IDC_BTN_SIGNOUT)
		{
			fl_core_sign_out();
			fl_set_status("Signed out (switched to Offline Local Profile).", 0);
			fl_sync_control_visibility();
		}
		else if (id == IDC_ROOM_GLOBAL || id == IDC_ROOM_GAME)
		{
			s_room_game = (id == IDC_ROOM_GAME) ? 1 : 0;
			fl_sync_control_visibility();
			fl_launch_async(FL_ASYNC_SOCIAL, fl_active_room_slug(), NULL, NULL, NULL);
		}
		else if (id == IDC_BTN_SOC_REF)
		{
			fl_launch_async(FL_ASYNC_SOCIAL, fl_active_room_slug(), NULL, NULL, NULL);
		}
		else if (id == IDC_BTN_CHAT_SEND)
		{
			char msg_txt[192] = "";
			GetWindowTextA(h_ed_chat_in, msg_txt, sizeof(msg_txt));
			if (msg_txt[0])
				fl_launch_async(FL_ASYNC_CHAT_SEND, fl_active_room_slug(), NULL, NULL, msg_txt);
		}
		else if (id == IDC_BTN_STAT_REF)
		{
			fl_launch_async(FL_ASYNC_STATS, NULL, NULL, NULL, NULL);
		}
		return 0;
	}

	case WM_DESTROY:
		if (s_fnt_title) { DeleteObject(s_fnt_title); s_fnt_title = NULL; }
		if (s_fnt_bold) { DeleteObject(s_fnt_bold); s_fnt_bold = NULL; }
		if (s_fnt_reg) { DeleteObject(s_fnt_reg); s_fnt_reg = NULL; }
		if (s_fnt_mono) { DeleteObject(s_fnt_mono); s_fnt_mono = NULL; }
		if (s_br_bg) { DeleteObject(s_br_bg); s_br_bg = NULL; }
		if (s_br_shell) { DeleteObject(s_br_shell); s_br_shell = NULL; }
		if (s_br_hdr) { DeleteObject(s_br_hdr); s_br_hdr = NULL; }
		if (s_br_panel) { DeleteObject(s_br_panel); s_br_panel = NULL; }
		if (s_br_edit) { DeleteObject(s_br_edit); s_br_edit = NULL; }
		PostQuitMessage(0);
		return 0;

	default:
		return DefWindowProcA(hwnd, msg, wp, lp);
	}
}

static DWORD WINAPI fl_overlay_ui_thread(LPVOID param)
{
	WNDCLASSEXA wc;
	MSG msg;
	HINSTANCE hinst = GetModuleHandleA(NULL);
	(void)param;

	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = fl_overlay_wnd_proc;
	wc.hInstance = hinst;
	wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
	wc.lpszClassName = FL_OV_CLASS;
	RegisterClassExA(&wc);

	s_hwnd = CreateWindowExA(
		WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
		FL_OV_CLASS,
		"FaberOnline Lite Overlay",
		WS_POPUP | WS_CLIPCHILDREN,
		0, 0, s_win_w, s_win_h,
		NULL, NULL, hinst, NULL);
	if (s_hwnd)
		SetLayeredWindowAttributes(s_hwnd, 0, 244, LWA_ALPHA);

	if (s_ready_ev)
		SetEvent(s_ready_ev);

	while (GetMessageA(&msg, NULL, 0, 0) > 0)
	{
		if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE)
		{
			fl_overlay_hide();
			continue;
		}
		if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && s_tab == 1 && GetFocus() == h_ed_chat_in)
		{
			PostMessageA(s_hwnd, WM_COMMAND, IDC_BTN_CHAT_SEND, 0);
			continue;
		}
		if (!s_hwnd || !IsDialogMessageA(s_hwnd, &msg))
		{
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
	}
	s_hwnd = NULL;
	UnregisterClassA(FL_OV_CLASS, hinst);
	return 0;
}

/* Internal overlay entrypoints. */

void fl_overlay_init(void)
{
	if (s_ui_thread)
		return;
	s_ready_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
	s_ui_thread = CreateThread(NULL, 0, fl_overlay_ui_thread, NULL, 0, NULL);
	if (s_ui_thread && s_ready_ev)
		WaitForSingleObject(s_ready_ev, 3000);
	if (s_ready_ev)
	{
		CloseHandle(s_ready_ev);
		s_ready_ev = NULL;
	}
}

void fl_overlay_shutdown(void)
{
	if (s_hwnd)
		PostMessageA(s_hwnd, FL_MSG_QUIT, 0, 0);
	if (s_ui_thread)
	{
		WaitForSingleObject(s_ui_thread, 3000);
		CloseHandle(s_ui_thread);
		s_ui_thread = NULL;
	}
	InterlockedExchange(&s_visible, 0);
}

static DWORD s_last_attach_spawn_ms = 0;

static int fl_is_hub_overlay_hosted(void)
{
	const char *host_ov = getenv("HALO_FABERONLINE_HOST_OVERLAY");
	const char *live_ov = getenv("HALO_FABERLIVE_OVERLAY");
	if (host_ov && host_ov[0] == '1')
		return 1;
	if (live_ov && live_ov[0] == '1')
		return 1;
	return 0;
}

static void fl_signal_hub_overlay(int open_guide)
{
	const char *pid_s = getenv("HALO_FABERLIVE_OVERLAY_PID");
	size_t i, len;
	char ev_name[96];
	HANDLE hev;
	if (!pid_s || !pid_s[0])
		return;
	len = strlen(pid_s);
	if (len < 1 || len > 16)
		return;
	for (i = 0; i < len; i++)
	{
		if (pid_s[i] < '0' || pid_s[i] > '9')
			return;
	}
	snprintf(ev_name, sizeof(ev_name),
		open_guide ? "Local\\FaberOnline_OverlayGuide_%s" : "Local\\FaberOnline_OverlayToggle_%s",
		pid_s);
	hev = OpenEventA(EVENT_MODIFY_STATE, FALSE, ev_name);
	if (hev)
	{
		SetEvent(hev);
		CloseHandle(hev);
	}
}

static int fl_check_hub_exe(const char *path, char *out, size_t cap)
{
	DWORD attr;
	if (!path || !path[0]) return 0;
	attr = GetFileAttributesA(path);
	if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
		return 0;
	snprintf(out, cap, "%s", path);
	return 1;
}

static int fl_strip_path_component(char *path)
{
	char *sl = strrchr(path, '\\');
	char *fs = strrchr(path, '/');
	if (fs && (!sl || fs > sl)) sl = fs;
	if (!sl) return 0;
	*sl = '\0';
	return 1;
}

static int fl_find_hub_exe(char *out, size_t cap)
{
	char cand[MAX_PATH], dir[MAX_PATH];
	const char *rt_dir = g_fl.runtime_dir;
	HMODULE hmod = NULL;
	int up;

	if (!out || cap < 8) return 0;
	out[0] = '\0';

	/* 1. Registered hub_exe_path.txt in %LOCALAPPDATA%\FaberOnline\runtime */
	if (rt_dir && rt_dir[0])
		snprintf(cand, sizeof(cand), "%s\\hub_exe_path.txt", rt_dir);
	else
	{
		char la[MAX_PATH] = "";
		if (GetEnvironmentVariableA("LOCALAPPDATA", la, (DWORD)sizeof(la)) > 0)
			snprintf(cand, sizeof(cand), "%s\\FaberOnline\\runtime\\hub_exe_path.txt", la);
		else
			cand[0] = '\0';
	}
	if (cand[0])
	{
		FILE *fp = fopen(cand, "r");
		if (fp)
		{
			char line[MAX_PATH] = "";
			if (fgets(line, (int)sizeof(line), fp))
			{
				size_t ln = strlen(line);
				while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n' || line[ln - 1] == ' '))
					line[--ln] = '\0';
				fclose(fp);
				if (fl_check_hub_exe(line, out, cap))
					return 1;
			}
			else
				fclose(fp);
		}
	}

	/* 2. Relative to current host executable directory */
	if (GetModuleFileNameA(NULL, dir, (DWORD)sizeof(dir)) > 0 && fl_strip_path_component(dir))
	{
		for (up = 0; up < 4; up++)
		{
			snprintf(cand, sizeof(cand), "%s\\FaberOnline.exe", dir);
			if (fl_check_hub_exe(cand, out, cap))
				return 1;
			if (!fl_strip_path_component(dir))
				break;
		}
	}

	/* 3. Relative to FaberOnlineLite.dll's own location */
	if (GetModuleHandleExA(
			GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			(LPCSTR)&fl_find_hub_exe, &hmod) &&
		GetModuleFileNameA(hmod, dir, (DWORD)sizeof(dir)) > 0 && fl_strip_path_component(dir))
	{
		for (up = 0; up < 3; up++)
		{
			snprintf(cand, sizeof(cand), "%s\\FaberOnline.exe", dir);
			if (fl_check_hub_exe(cand, out, cap))
				return 1;
			if (!fl_strip_path_component(dir))
				break;
		}
	}
	return 0;
}

static int fl_try_delegate_to_hub_overlay(int tab_index, int auth_mode)
{
	DWORD my_pid, now;
	char ev_name[96], hub_exe[MAX_PATH], slug[32], cmd[MAX_PATH + 128];
	HANDLE hev;
	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	size_t i, j = 0;
	(void)tab_index;
	(void)auth_mode;

	/* Launched through FaberOnline.exe: never open the legacy Win32 GDI overlay */
	if (fl_is_hub_overlay_hosted())
	{
		int alt_f1 = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) && ((GetAsyncKeyState(VK_F1) & 0x8000) != 0);
		if (!alt_f1)
			fl_signal_hub_overlay(0);
		return 1;
	}

	/* Standalone launch: reuse already-attached FaberOnline.exe host if present */
	my_pid = GetCurrentProcessId();
	snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_AttachToggle_%lu", (unsigned long)my_pid);
	hev = OpenEventA(EVENT_MODIFY_STATE, FALSE, ev_name);
	if (hev)
	{
		SetEvent(hev);
		CloseHandle(hev);
		return 1;
	}

	now = GetTickCount();
	if (s_last_attach_spawn_ms != 0 && (now - s_last_attach_spawn_ms) < 1500UL)
		return 1;

	/* Otherwise spawn a silent attached FaberOnline.exe Guide Blade host */
	if (fl_find_hub_exe(hub_exe, sizeof(hub_exe)))
	{
		const char *src_slug = g_fl.game_id[0] ? g_fl.game_id : "faberce";
		char hub_dir[MAX_PATH];
		for (i = 0; src_slug[i] && j + 1 < sizeof(slug); i++)
		{
			char ch = src_slug[i];
			if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
				(ch >= '0' && ch <= '9') || ch == '_' || ch == '-')
				slug[j++] = ch;
		}
		slug[j] = '\0';
		if (!slug[0])
			snprintf(slug, sizeof(slug), "faberce");
		snprintf(hub_dir, sizeof(hub_dir), "%s", hub_exe);
		if (!fl_strip_path_component(hub_dir))
			hub_dir[0] = '\0';
		snprintf(cmd, sizeof(cmd), "\"%s\" --attach-overlay-pid %lu --attach-game %s --attach-open",
			hub_exe, (unsigned long)my_pid, slug);
		memset(&si, 0, sizeof(si));
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESHOWWINDOW;
		si.wShowWindow = SW_HIDE;
		memset(&pi, 0, sizeof(pi));
		if (CreateProcessA(hub_exe, cmd, NULL, NULL, FALSE, 0, NULL, hub_dir[0] ? hub_dir : NULL, &si, &pi))
		{
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
			s_last_attach_spawn_ms = now;
			return 1;
		}
	}
	return 0;
}

int fl_overlay_open(int tab_index, int auth_mode)
{
	DWORD now = GetTickCount();
	if (fl_try_delegate_to_hub_overlay(tab_index, auth_mode))
		return 1;
	if (!s_hwnd)
		fl_overlay_init();
	if (!s_hwnd)
		return 0;
	if (now - s_last_toggle_ms < 220UL)
		return 1;
	s_last_toggle_ms = now;

	if (!s_visible)
	{
		HWND fg = GetForegroundWindow();
		DWORD fg_pid = 0;
		if (fg) GetWindowThreadProcessId(fg, &fg_pid);
		if (fg && fg != s_hwnd && fg_pid == GetCurrentProcessId())
			s_host_hwnd = fg;
		else
			s_host_hwnd = fl_find_host_hwnd();
		PostMessageA(s_hwnd, FL_MSG_SHOW, (WPARAM)tab_index, (LPARAM)auth_mode);
	}
	else
	{
		int mapped_tab = s_tab;
		if (tab_index == 0) mapped_tab = 0;
		else if (tab_index == 4) mapped_tab = 1;
		else if (tab_index >= 1 && tab_index <= 3) mapped_tab = 2;
		if (tab_index >= 0 && mapped_tab != s_tab)
			PostMessageA(s_hwnd, FL_MSG_SHOW, (WPARAM)tab_index, (LPARAM)auth_mode);
		else
			PostMessageA(s_hwnd, FL_MSG_HIDE, 0, 0);
	}
	return 1;
}

void fl_overlay_hide(void)
{
	DWORD now = GetTickCount();
	s_last_toggle_ms = now;
	if (s_hwnd)
		PostMessageA(s_hwnd, FL_MSG_HIDE, 0, 0);
}

int fl_overlay_is_visible(void)
{
	return s_visible ? 1 : 0;
}

void fl_overlay_poll_hotkeys(void)
{
	HWND fg;
	DWORD fg_pid = 0;
	int alt_f1, stab;
	char ev_name[96];
	HANDLE hev;
	if (fl_is_hub_overlay_hosted())
	{
		s_prev_alt_f1 = 0;
		s_prev_stab = 0;
		return;
	}
	snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_AttachToggle_%lu", (unsigned long)GetCurrentProcessId());
	hev = OpenEventA(SYNCHRONIZE, FALSE, ev_name);
	if (hev)
	{
		CloseHandle(hev);
		s_prev_alt_f1 = 0;
		s_prev_stab = 0;
		return;
	}
	fg = GetForegroundWindow();
	if (!fg) return;
	GetWindowThreadProcessId(fg, &fg_pid);
	if (fg_pid != GetCurrentProcessId())
	{
		s_prev_alt_f1 = 0;
		s_prev_stab = 0;
		return;
	}
	alt_f1 = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) && ((GetAsyncKeyState(VK_F1) & 0x8000) != 0);
	stab = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) && ((GetAsyncKeyState(VK_TAB) & 0x8000) != 0);
	if ((alt_f1 && !s_prev_alt_f1) || (stab && !s_prev_stab))
		fl_overlay_open(-1, -1);
	s_prev_alt_f1 = alt_f1;
	s_prev_stab = stab;
}
