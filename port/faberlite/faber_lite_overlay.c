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
static int s_win_w = 840;
static int s_win_h = 580;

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
		MoveWindow(h_lbl_1, 44, 174, 150, 20, TRUE);
		MoveWindow(h_ed_user, 44, 196, 330, 30, TRUE);
		MoveWindow(h_lbl_2, 404, 174, 150, 20, TRUE);
		MoveWindow(h_ed_pass, 404, 196, 330, 30, TRUE);
		MoveWindow(h_btn_submit, 44, 246, 260, 36, TRUE);
	}
	else if (m1)
	{
		SetWindowTextA(h_lbl_1, "NEW USERNAME:");
		SetWindowTextA(h_lbl_3, "PROFILE GAMERTAG:");
		SetWindowTextA(h_lbl_2, "PASSWORD (4+ CHARS):");
		SetWindowTextA(h_btn_submit, "CREATE HALOSTATS ACCOUNT");
		MoveWindow(h_lbl_1, 44, 174, 160, 20, TRUE);
		MoveWindow(h_ed_user, 44, 196, 224, 30, TRUE);
		MoveWindow(h_lbl_3, 286, 174, 180, 20, TRUE);
		MoveWindow(h_ed_prof, 286, 196, 224, 30, TRUE);
		MoveWindow(h_lbl_2, 528, 174, 180, 20, TRUE);
		MoveWindow(h_ed_pass, 528, 196, 224, 30, TRUE);
		MoveWindow(h_btn_submit, 44, 246, 276, 36, TRUE);
	}
	else if (m2)
	{
		SetWindowTextA(h_lbl_4, "6-DIGIT HARDWARE CODE:");
		SetWindowTextA(h_lbl_1, "USERNAME (FOR PW RESET):");
		SetWindowTextA(h_lbl_2, "NEW PASSWORD (FOR RESET):");
		SetWindowTextA(h_btn_submit, "LOGIN WITH 6-DIGIT CODE");
		MoveWindow(h_lbl_4, 44, 170, 200, 20, TRUE);
		MoveWindow(h_ed_code, 44, 192, 180, 30, TRUE);
		MoveWindow(h_btn_gen, 240, 190, 180, 34, TRUE);
		MoveWindow(h_btn_copy, 430, 190, 120, 34, TRUE);
		MoveWindow(h_btn_submit, 44, 236, 236, 34, TRUE);
		MoveWindow(h_lbl_1, 44, 286, 220, 20, TRUE);
		MoveWindow(h_ed_user, 44, 308, 260, 30, TRUE);
		MoveWindow(h_lbl_2, 324, 286, 240, 20, TRUE);
		MoveWindow(h_ed_pass, 324, 308, 260, 30, TRUE);
		MoveWindow(h_btn_reset, 600, 306, 192, 34, TRUE);
	}
	else if (t0 && signed_in)
	{
		SetWindowTextA(h_lbl_4, "LINK / RECOVERY CODE:");
		MoveWindow(h_lbl_4, 44, 262, 200, 20, TRUE);
		MoveWindow(h_ed_code, 44, 286, 180, 32, TRUE);
		MoveWindow(h_btn_gen, 238, 285, 190, 34, TRUE);
		MoveWindow(h_btn_copy, 438, 285, 118, 34, TRUE);
		MoveWindow(h_btn_openweb, 44, 342, 220, 36, TRUE);
		MoveWindow(h_btn_out, 280, 342, 146, 36, TRUE);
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
	char buf[256], game_upper[32];
	size_t i;
	GetClientRect(hwnd, &cr);

	/* Outer Halo CE Frosted Glass Shell */
	FillRect(hdc, &cr, s_br_bg);
	fl_draw_round_rect(hdc, 4, 4, cr.right - 8, cr.bottom - 8, 16, RGB(7, 18, 34), RGB(56, 189, 248), 2);
	fl_draw_brackets(hdc, 10, 10, cr.right - 20, cr.bottom - 20, 18, RGB(125, 211, 252));

	/* Header Strip */
	fl_draw_round_rect(hdc, 12, 12, cr.right - 24, 52, 10, RGB(11, 27, 50), RGB(40, 110, 168), 1);
	SetBkMode(hdc, TRANSPARENT);
	SelectObject(hdc, s_fnt_title);
	SetTextColor(hdc, RGB(236, 248, 255));
	SetRect(&r, 26, 16, 360, 44);
	DrawTextA(hdc, "FABERONLINE LITE", -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	for (i = 0; g_fl.game_id[i] && i + 1 < sizeof(game_upper); i++)
		game_upper[i] = (char)toupper((unsigned char)g_fl.game_id[i]);
	game_upper[i] = '\0';
	if (g_fl.runtime_update_staged && g_fl.staged_version[0])
		snprintf(buf, sizeof(buf), "v%s  //  %s  //  Lite v%s staged for next launch",
			FL_VERSION_STR,
			game_upper[0] ? game_upper : "HALO CE",
			g_fl.staged_version);
	else
		snprintf(buf, sizeof(buf), "v%s  //  %s  //  %s",
			FL_VERSION_STR,
			game_upper[0] ? game_upper : "HALO CE",
			g_fl.signed_in ? "HALOSTATS LINKED" : "OFFLINE READY");
	SelectObject(hdc, s_fnt_reg);
	SetTextColor(hdc, (g_fl.runtime_update_staged && g_fl.staged_version[0])
		? RGB(250, 204, 21)
		: (g_fl.signed_in ? RGB(52, 211, 153) : RGB(148, 190, 224)));
	SetRect(&r, 26, 42, cr.right - 26, 62);
	DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	/* Tab Bar Underline */
	fl_draw_round_rect(hdc, 20, 116, cr.right - 40, cr.bottom - 156, 12, RGB(10, 24, 46), RGB(34, 96, 150), 1);

	if (s_tab == 0)
	{
		if (g_fl.signed_in)
		{
			fl_draw_round_rect(hdc, 38, 134, cr.right - 76, 114, 10, RGB(13, 33, 62), RGB(52, 211, 153), 1);
			SelectObject(hdc, s_fnt_title);
			SetTextColor(hdc, RGB(240, 252, 255));
			SetRect(&r, 56, 144, cr.right - 60, 174);
			DrawTextA(hdc, g_fl.gamertag[0] ? g_fl.gamertag : "Spartan", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

			SelectObject(hdc, s_fnt_reg);
			SetTextColor(hdc, RGB(125, 211, 252));
			snprintf(buf, sizeof(buf), "@%s   |   Hardware ID: %s   |   Shared via %%LOCALAPPDATA%%\\FaberOnline",
				g_fl.username[0] ? g_fl.username : "spartan", g_fl.player_id);
			SetRect(&r, 56, 180, cr.right - 60, 206);
			DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

			SetTextColor(hdc, RGB(148, 210, 184));
			SetRect(&r, 56, 208, cr.right - 60, 234);
			DrawTextA(hdc, "Your sign-in & cosmetics sync across FaberOnline, FaberCE, and OpenForge.", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
		}
		else
		{
			SelectObject(hdc, s_fnt_reg);
			SetTextColor(hdc, RGB(156, 188, 218));
			SetRect(&r, 44, cr.bottom - 92, cr.right - 44, cr.bottom - 52);
			snprintf(buf, sizeof(buf),
				"PC Hardware ID: %s   |   Offline play & LAN games work freely without signing in.\r\n"
				"Resetting a lost password via 6-digit code requires a previously linked PC.",
				g_fl.player_id);
			DrawTextA(hdc, buf, -1, &r, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
		}
	}
	else if (s_tab == 1)
	{
		SelectObject(hdc, s_fnt_bold);
		SetTextColor(hdc, RGB(125, 211, 252));
		SetRect(&r, 34, 166, 260, 184);
		DrawTextA(hdc, "ONLINE ROSTER", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
		SetRect(&r, 316, 166, cr.right - 34, 184);
		DrawTextA(hdc, "FABERLIVE CHAT", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
	}
	else if (s_tab == 2)
	{
		SelectObject(hdc, s_fnt_bold);
		SetTextColor(hdc, RGB(125, 211, 252));
		SetRect(&r, 34, 134, 480, 156);
		DrawTextA(hdc, "HALOSTATS.CC SERVICE RECORD", -1, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
	}

	/* Bottom Status Bar */
	fl_draw_round_rect(hdc, 12, cr.bottom - 34, cr.right - 24, 24, 6, RGB(11, 26, 48), RGB(34, 88, 138), 1);
	SelectObject(hdc, s_fnt_reg);
	SetTextColor(hdc, s_status_err ? RGB(248, 113, 113) : RGB(125, 211, 252));
	SetRect(&r, 22, cr.bottom - 32, cr.right - 260, cr.bottom - 12);
	DrawTextA(hdc, s_status_line, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	SetTextColor(hdc, RGB(148, 163, 184));
	SetRect(&r, cr.right - 256, cr.bottom - 32, cr.right - 22, cr.bottom - 12);
	DrawTextA(hdc, "[Alt+F1] / [ESC] Close Overlay", -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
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

		(void)fl_mk_ctrl(hwnd, "BUTTON", "WEB GUIDE", WS_VISIBLE | BS_OWNERDRAW, 560, 21, 120, 34, IDC_BTN_WEBGUIDE, s_fnt_bold);
		(void)fl_mk_ctrl(hwnd, "BUTTON", "RESUME [ESC]", WS_VISIBLE | BS_OWNERDRAW, 690, 21, 126, 34, IDC_BTN_RESUME, s_fnt_bold);

		h_tab_acc = fl_mk_ctrl(hwnd, "BUTTON", "01 ACCOUNT & PROFILE", WS_VISIBLE | BS_OWNERDRAW, 20, 74, 210, 34, IDC_TAB_ACCOUNT, s_fnt_bold);
		h_tab_soc = fl_mk_ctrl(hwnd, "BUTTON", "02 FRIENDS & CHAT", WS_VISIBLE | BS_OWNERDRAW, 240, 74, 200, 34, IDC_TAB_SOCIAL, s_fnt_bold);
		h_tab_stat = fl_mk_ctrl(hwnd, "BUTTON", "03 SERVICE RECORD", WS_VISIBLE | BS_OWNERDRAW, 450, 74, 200, 34, IDC_TAB_STATS, s_fnt_bold);

		/* Account Controls */
		h_mode_in = fl_mk_ctrl(hwnd, "BUTTON", "SIGN IN", BS_OWNERDRAW, 44, 130, 126, 30, IDC_MODE_SIGNIN, s_fnt_bold);
		h_mode_reg = fl_mk_ctrl(hwnd, "BUTTON", "CREATE ACCOUNT", BS_OWNERDRAW, 180, 130, 156, 30, IDC_MODE_REGISTER, s_fnt_bold);
		h_mode_code = fl_mk_ctrl(hwnd, "BUTTON", "6-DIGIT CODE / RESET", BS_OWNERDRAW, 346, 130, 186, 30, IDC_MODE_CODE, s_fnt_bold);

		h_lbl_1 = fl_mk_ctrl(hwnd, "STATIC", "USERNAME:", 0, 44, 174, 160, 20, 0, s_fnt_bold);
		h_lbl_2 = fl_mk_ctrl(hwnd, "STATIC", "PASSWORD:", 0, 404, 174, 160, 20, 0, s_fnt_bold);
		h_lbl_3 = fl_mk_ctrl(hwnd, "STATIC", "GAMERTAG:", 0, 286, 174, 160, 20, 0, s_fnt_bold);
		h_lbl_4 = fl_mk_ctrl(hwnd, "STATIC", "6-DIGIT CODE:", 0, 44, 262, 190, 20, 0, s_fnt_bold);

		h_ed_user = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | WS_BORDER, 44, 196, 330, 30, IDC_ED_USER, s_fnt_reg);
		h_ed_pass = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | ES_PASSWORD | WS_BORDER, 404, 196, 330, 30, IDC_ED_PASS, s_fnt_reg);
		h_ed_prof = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | WS_BORDER, 286, 196, 224, 30, IDC_ED_PROFILE, s_fnt_reg);
		h_ed_code = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | ES_UPPERCASE | WS_BORDER, 44, 192, 180, 30, IDC_ED_CODE, s_fnt_mono);

		h_btn_submit = fl_mk_ctrl(hwnd, "BUTTON", "SIGN IN & LINK THIS PC", BS_OWNERDRAW, 44, 246, 260, 36, IDC_BTN_SUBMIT, s_fnt_bold);
		h_btn_gen = fl_mk_ctrl(hwnd, "BUTTON", "GEN 6-DIGIT CODE", BS_OWNERDRAW, 238, 285, 190, 34, IDC_BTN_GENCODE, s_fnt_bold);
		h_btn_copy = fl_mk_ctrl(hwnd, "BUTTON", "COPY CODE", BS_OWNERDRAW, 438, 285, 118, 34, IDC_BTN_COPYCODE, s_fnt_bold);
		h_btn_reset = fl_mk_ctrl(hwnd, "BUTTON", "RESET PASSWORD", BS_OWNERDRAW, 600, 306, 192, 34, IDC_BTN_RESETPW, s_fnt_bold);
		h_btn_openweb = fl_mk_ctrl(hwnd, "BUTTON", "OPEN HALOSTATS.CC", BS_OWNERDRAW, 44, 342, 220, 36, IDC_BTN_OPEN_WEB, s_fnt_bold);
		h_btn_out = fl_mk_ctrl(hwnd, "BUTTON", "SIGN OUT", BS_OWNERDRAW, 280, 342, 146, 36, IDC_BTN_SIGNOUT, s_fnt_bold);

		/* Friends & Chat Controls */
		h_room_glob = fl_mk_ctrl(hwnd, "BUTTON", "#GLOBAL", BS_OWNERDRAW, 34, 128, 120, 30, IDC_ROOM_GLOBAL, s_fnt_bold);
		h_room_gm = fl_mk_ctrl(hwnd, "BUTTON", "#GAME ROOM", BS_OWNERDRAW, 162, 128, 140, 30, IDC_ROOM_GAME, s_fnt_bold);
		h_btn_soc_ref = fl_mk_ctrl(hwnd, "BUTTON", "REFRESH FEED", BS_OWNERDRAW, 666, 128, 140, 30, IDC_BTN_SOC_REF, s_fnt_bold);
		h_ed_roster = fl_mk_ctrl(hwnd, "EDIT", s_roster_txt, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
			34, 188, 268, 332, IDC_ED_ROSTER, s_fnt_mono);
		h_ed_chat = fl_mk_ctrl(hwnd, "EDIT", s_chat_txt, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
			316, 188, 490, 290, IDC_ED_CHAT_LOG, s_fnt_mono);
		h_ed_chat_in = fl_mk_ctrl(hwnd, "EDIT", "", ES_AUTOHSCROLL | WS_BORDER, 316, 488, 378, 32, IDC_ED_CHAT_IN, s_fnt_reg);
		h_btn_chat_send = fl_mk_ctrl(hwnd, "BUTTON", "SEND", BS_OWNERDRAW, 704, 487, 102, 34, IDC_BTN_CHAT_SEND, s_fnt_bold);

		/* Service Record Controls */
		h_btn_stat_ref = fl_mk_ctrl(hwnd, "BUTTON", "REFRESH STATS", BS_OWNERDRAW, 666, 128, 140, 30, IDC_BTN_STAT_REF, s_fnt_bold);
		h_ed_stats = fl_mk_ctrl(hwnd, "EDIT", s_stats_txt, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
			34, 168, 772, 352, IDC_ED_STATS_BOX, s_fnt_mono);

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
			sx = hr.left + ((hr.right - hr.left) - s_win_w) / 2;
			sy = hr.top + ((hr.bottom - hr.top) - s_win_h) / 2;
		}
		else
		{
			RECT wa;
			SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
			sx = wa.left + ((wa.right - wa.left) - s_win_w) / 2;
			sy = wa.top + ((wa.bottom - wa.top) - s_win_h) / 2;
		}
		if (sx < 0) sx = 0;
		if (sy < 0) sy = 0;
		fl_sync_control_visibility();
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

int fl_overlay_open(int tab_index, int auth_mode)
{
	DWORD now = GetTickCount();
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
	HWND fg = GetForegroundWindow();
	DWORD fg_pid = 0;
	int alt_f1, stab;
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
