#include "fs_welcome.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincrypt.h>
#endif

static int wel_pt_in(float mx, float my, const SDL_FRect *r)
{
	return mx >= r->x && mx <= r->x + r->w && my >= r->y && my <= r->y + r->h;
}

static int wel_px(float base, float s)
{
	int v = (int)(base * s + 0.5f);
	return v < 10 ? 10 : v;
}

/* ---------- Minimal Base64 (for DPAPI token blobs) ---------- */

static const char k_b64_tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int wel_b64_encode(const unsigned char *in, size_t in_len, char *out, size_t out_sz)
{
	size_t i = 0, o = 0;
	if (!out || out_sz == 0) return 0;
	out[0] = '\0';
	while (i < in_len)
	{
		unsigned int a = in[i++];
		unsigned int b = (i < in_len) ? in[i++] : 0;
		unsigned int c = (i < in_len) ? in[i++] : 0;
		unsigned int triple = (a << 16) | (b << 8) | c;
		size_t rem = in_len - (i - ((i <= in_len) ? 0 : 0));
		(void)rem;
		if (o + 5 > out_sz) return 0;
		out[o++] = k_b64_tab[(triple >> 18) & 63];
		out[o++] = k_b64_tab[(triple >> 12) & 63];
		out[o++] = k_b64_tab[(triple >> 6) & 63];
		out[o++] = k_b64_tab[triple & 63];
	}
	if (in_len % 3 == 1 && o >= 2) { out[o - 1] = '='; out[o - 2] = '='; }
	else if (in_len % 3 == 2 && o >= 1) { out[o - 1] = '='; }
	out[o] = '\0';
	return 1;
}

static int wel_b64_val(char ch)
{
	if (ch >= 'A' && ch <= 'Z') return ch - 'A';
	if (ch >= 'a' && ch <= 'z') return 26 + (ch - 'a');
	if (ch >= '0' && ch <= '9') return 52 + (ch - '0');
	if (ch == '+') return 62;
	if (ch == '/') return 63;
	return -1;
}

static size_t wel_b64_decode(const char *in, unsigned char *out, size_t out_cap)
{
	size_t len, i = 0, o = 0;
	if (!in || !out) return 0;
	len = strlen(in);
	while (i + 3 < len)
	{
		int v0 = wel_b64_val(in[i]);
		int v1 = wel_b64_val(in[i + 1]);
		int v2 = (in[i + 2] == '=') ? 0 : wel_b64_val(in[i + 2]);
		int v3 = (in[i + 3] == '=') ? 0 : wel_b64_val(in[i + 3]);
		unsigned int triple;
		if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) break;
		triple = ((unsigned int)v0 << 18) | ((unsigned int)v1 << 12) | ((unsigned int)v2 << 6) | (unsigned int)v3;
		if (o < out_cap) out[o++] = (unsigned char)((triple >> 16) & 0xFF);
		if (in[i + 2] != '=' && o < out_cap) out[o++] = (unsigned char)((triple >> 8) & 0xFF);
		if (in[i + 3] != '=' && o < out_cap) out[o++] = (unsigned char)(triple & 0xFF);
		i += 4;
	}
	return o;
}

static int wel_protect_token(const char *plain, char *out_b64, size_t out_sz)
{
#ifdef _WIN32
	DATA_BLOB in_blob, out_blob;
	int ok;
	if (!plain || !plain[0] || !out_b64 || out_sz == 0) return 0;
	in_blob.pbData = (BYTE *)plain;
	in_blob.cbData = (DWORD)strlen(plain);
	memset(&out_blob, 0, sizeof(out_blob));
	if (!CryptProtectData(&in_blob, L"FaberOnlineSession", NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out_blob))
		return 0;
	ok = wel_b64_encode(out_blob.pbData, (size_t)out_blob.cbData, out_b64, out_sz);
	LocalFree(out_blob.pbData);
	return ok;
#else
	(void)plain; (void)out_b64; (void)out_sz;
	return 0;
#endif
}

static int wel_unprotect_token(const char *in_b64, char *out_plain, size_t out_sz)
{
#ifdef _WIN32
	unsigned char raw[1024];
	size_t raw_len, copy_len;
	DATA_BLOB in_blob, out_blob;
	if (!in_b64 || !in_b64[0] || !out_plain || out_sz == 0) return 0;
	out_plain[0] = '\0';
	raw_len = wel_b64_decode(in_b64, raw, sizeof(raw));
	if (raw_len == 0) return 0;
	in_blob.pbData = raw;
	in_blob.cbData = (DWORD)raw_len;
	memset(&out_blob, 0, sizeof(out_blob));
	if (!CryptUnprotectData(&in_blob, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out_blob))
		return 0;
	copy_len = (size_t)out_blob.cbData;
	if (copy_len >= out_sz) copy_len = out_sz - 1;
	memcpy(out_plain, out_blob.pbData, copy_len);
	out_plain[copy_len] = '\0';
	LocalFree(out_blob.pbData);
	return copy_len > 0 ? 1 : 0;
#else
	(void)in_b64; (void)out_plain; (void)out_sz;
	return 0;
#endif
}

static int wel_resolve_local_dir(char *out_dir, size_t out_sz)
{
#ifdef _WIN32
	char base[512] = "";
	DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", base, (DWORD)sizeof(base));
	if (n == 0 || n >= sizeof(base) || !base[0]) return 0;
	snprintf(out_dir, out_sz, "%s\\FaberOnline", base);
	CreateDirectoryA(out_dir, NULL);
	return 1;
#else
	(void)out_dir; (void)out_sz;
	return 0;
#endif
}

static void wel_format_last_seen(unsigned long epoch, char *out, size_t out_sz)
{
	unsigned long now = (unsigned long)time(NULL);
	unsigned long diff;
	if (!out || out_sz == 0) return;
	if (epoch == 0 || epoch > now)
	{
		snprintf(out, out_sz, "Saved on this PC");
		return;
	}
	diff = now - epoch;
	if (diff < 90) snprintf(out, out_sz, "Active just now");
	else if (diff < 3600) snprintf(out, out_sz, "Signed in %lum ago", diff / 60UL);
	else if (diff < 86400) snprintf(out, out_sz, "Signed in %luh ago", diff / 3600UL);
	else if (diff < 172800) snprintf(out, out_sz, "Signed in yesterday");
	else snprintf(out, out_sz, "Signed in %lud ago", diff / 86400UL);
}

static void wel_make_initials(const char *name, char *out, size_t out_sz)
{
	int oi = 0, i;
	if (!out || out_sz < 4) return;
	out[0] = 'S'; out[1] = 'P'; out[2] = '\0';
	if (!name || !name[0]) return;
	for (i = 0; name[i] && oi < 2; i++)
	{
		if (isalnum((unsigned char)name[i]))
			out[oi++] = (char)toupper((unsigned char)name[i]);
	}
	if (oi > 0) out[oi] = '\0';
}

/* ---------- Public Persistence & Account Management ---------- */

void fs_welcome_init(struct fs_welcome_state *w, const char *suite_root)
{
	if (!w) return;
	memset(w, 0, sizeof(*w));
	snprintf(w->suite_root, sizeof(w->suite_root), "%s", suite_root ? suite_root : ".");
	w->auth_tab = 0;
	w->focus_field = 1;
	w->remember_checked = 1;
	w->auto_checked = 1;
	w->selected_idx = 0;
}

static void wel_write_file(const struct fs_welcome_state *w, const char *path)
{
	FILE *fp;
	int i;
	char b64[1400];
	fp = fopen(path, "w");
	if (!fp) return;
	fprintf(fp, "# FaberOnline Saved Device Accounts (tokens encrypted with Windows DPAPI)\n");
	for (i = 0; i < w->account_count && i < FS_SAVED_ACCOUNTS_MAX; i++)
	{
		const struct fs_saved_account *a = &w->accounts[i];
		if (!a->user_id[0] && !a->username[0] && !a->profile_name[0]) continue;
		fprintf(fp, "[account]\n");
		fprintf(fp, "user_id=%s\n", a->user_id);
		fprintf(fp, "username=%s\n", a->username);
		fprintf(fp, "profile_name=%s\n", a->profile_name);
		fprintf(fp, "primary_device_id=%s\n", a->primary_device_id);
		if (a->token[0] && wel_protect_token(a->token, b64, sizeof(b64)))
			fprintf(fp, "tok_dpapi=%s\n", b64);
		fprintf(fp, "linked_count=%d\n", a->linked_count);
		fprintf(fp, "this_pc_linked=%d\n", a->this_pc_linked);
		fprintf(fp, "gamerscore=%d\n", a->gamerscore);
		fprintf(fp, "credits=%d\n", a->credits);
		fprintf(fp, "emblem_fg=%d\n", a->emblem_fg);
		fprintf(fp, "emblem_bg=%d\n", a->emblem_bg);
		fprintf(fp, "emblem_sec_layer=%d\n", a->emblem_sec_layer);
		fprintf(fp, "emblem_pri_col=%d\n", a->emblem_pri_col);
		fprintf(fp, "emblem_sec_col=%d\n", a->emblem_sec_col);
		fprintf(fp, "emblem_bg_col=%d\n", a->emblem_bg_col);
		fprintf(fp, "last_seen=%lu\n", a->last_seen_epoch);
		fprintf(fp, "auto_signin=%d\n", a->auto_signin ? 1 : 0);
	}
	fclose(fp);
}

void fs_welcome_accounts_save(const struct fs_welcome_state *w)
{
	char local_dir[600], path[640], suite_dir[600], data_dir[600];
	if (!w) return;
	if (wel_resolve_local_dir(local_dir, sizeof(local_dir)))
	{
		snprintf(path, sizeof(path), "%s\\saved_accounts.dat", local_dir);
		wel_write_file(w, path);
	}
	if (w->suite_root[0])
	{
		snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", w->suite_root);
		snprintf(data_dir, sizeof(data_dir), "%s\\Suite\\FaberLive_data", w->suite_root);
#ifdef _WIN32
		CreateDirectoryA(suite_dir, NULL);
		CreateDirectoryA(data_dir, NULL);
#endif
		snprintf(path, sizeof(path), "%s\\saved_accounts.dat", data_dir);
		wel_write_file(w, path);
	}
}

void fs_welcome_accounts_load(struct fs_welcome_state *w)
{
	char local_dir[600], local_path[640] = "", suite_path[640] = "", line[1600];
	const char *use_path = NULL;
	FILE *fp;
	struct fs_saved_account cur;
	int in_acc = 0;

	if (!w) return;
	w->account_count = 0;
	if (wel_resolve_local_dir(local_dir, sizeof(local_dir)))
		snprintf(local_path, sizeof(local_path), "%s\\saved_accounts.dat", local_dir);
	if (w->suite_root[0])
		snprintf(suite_path, sizeof(suite_path), "%s\\Suite\\FaberLive_data\\saved_accounts.dat", w->suite_root);

#ifdef _WIN32
	{
		WIN32_FILE_ATTRIBUTE_DATA fa_l, fa_s;
		int has_l = (local_path[0] && GetFileAttributesExA(local_path, GetFileExInfoStandard, &fa_l)) ? 1 : 0;
		int has_s = (suite_path[0] && GetFileAttributesExA(suite_path, GetFileExInfoStandard, &fa_s)) ? 1 : 0;
		if (has_l && (!has_s || CompareFileTime(&fa_l.ftLastWriteTime, &fa_s.ftLastWriteTime) >= 0))
			use_path = local_path;
		else if (has_s)
			use_path = suite_path;
	}
#else
	use_path = local_path[0] ? local_path : suite_path;
#endif
	if (!use_path || !use_path[0]) return;
	fp = fopen(use_path, "r");
	if (!fp) return;

	memset(&cur, 0, sizeof(cur));
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (line[0] == '#' || line[0] == '\0') continue;
		if (strcmp(line, "[account]") == 0)
		{
			if (in_acc && w->account_count < FS_SAVED_ACCOUNTS_MAX &&
				(cur.user_id[0] || cur.username[0] || cur.profile_name[0]))
			{
				w->accounts[w->account_count++] = cur;
			}
			memset(&cur, 0, sizeof(cur));
			in_acc = 1;
			continue;
		}
		if (!in_acc) continue;
		if (strncmp(line, "user_id=", 8) == 0) snprintf(cur.user_id, sizeof(cur.user_id), "%s", line + 8);
		else if (strncmp(line, "username=", 9) == 0) snprintf(cur.username, sizeof(cur.username), "%s", line + 9);
		else if (strncmp(line, "profile_name=", 13) == 0) snprintf(cur.profile_name, sizeof(cur.profile_name), "%s", line + 13);
		else if (strncmp(line, "primary_device_id=", 18) == 0) snprintf(cur.primary_device_id, sizeof(cur.primary_device_id), "%s", line + 18);
		else if (strncmp(line, "tok_dpapi=", 10) == 0) wel_unprotect_token(line + 10, cur.token, sizeof(cur.token));
		else if (strncmp(line, "linked_count=", 13) == 0) cur.linked_count = atoi(line + 13);
		else if (strncmp(line, "this_pc_linked=", 15) == 0) cur.this_pc_linked = atoi(line + 15) ? 1 : 0;
		else if (strncmp(line, "gamerscore=", 11) == 0) cur.gamerscore = atoi(line + 11);
		else if (strncmp(line, "credits=", 8) == 0) cur.credits = atoi(line + 8);
		else if (strncmp(line, "emblem_fg=", 10) == 0) cur.emblem_fg = atoi(line + 10);
		else if (strncmp(line, "emblem_bg=", 10) == 0) cur.emblem_bg = atoi(line + 10);
		else if (strncmp(line, "emblem_sec_layer=", 17) == 0) cur.emblem_sec_layer = atoi(line + 17);
		else if (strncmp(line, "emblem_pri_col=", 15) == 0) cur.emblem_pri_col = atoi(line + 15);
		else if (strncmp(line, "emblem_sec_col=", 15) == 0) cur.emblem_sec_col = atoi(line + 15);
		else if (strncmp(line, "emblem_bg_col=", 14) == 0) cur.emblem_bg_col = atoi(line + 14);
		else if (strncmp(line, "last_seen=", 10) == 0) cur.last_seen_epoch = (unsigned long)strtoul(line + 10, NULL, 10);
		else if (strncmp(line, "auto_signin=", 12) == 0) cur.auto_signin = atoi(line + 12) ? 1 : 0;
	}
	if (in_acc && w->account_count < FS_SAVED_ACCOUNTS_MAX &&
		(cur.user_id[0] || cur.username[0] || cur.profile_name[0]))
	{
		w->accounts[w->account_count++] = cur;
	}
	fclose(fp);
	if (w->selected_idx >= w->account_count) w->selected_idx = 0;
}

void fs_welcome_upsert_from_live(struct fs_welcome_state *w, const struct fs_faberlive_state *live, int set_auto_signin)
{
	int i, found = -1;
	struct fs_saved_account *a;
	if (!w || !live || !live->account_signed_in || !live->session_token[0]) return;

	for (i = 0; i < w->account_count; i++)
	{
		if ((live->account_user_id[0] && strcmp(w->accounts[i].user_id, live->account_user_id) == 0) ||
			(live->account_username[0] && _stricmp(w->accounts[i].username, live->account_username) == 0))
		{
			found = i;
			break;
		}
	}
	if (found < 0)
	{
		if (w->account_count < FS_SAVED_ACCOUNTS_MAX)
			found = w->account_count++;
		else
			found = FS_SAVED_ACCOUNTS_MAX - 1;
		memset(&w->accounts[found], 0, sizeof(w->accounts[found]));
	}
	a = &w->accounts[found];
	snprintf(a->user_id, sizeof(a->user_id), "%s", live->account_user_id);
	snprintf(a->username, sizeof(a->username), "%s", live->account_username);
	snprintf(a->profile_name, sizeof(a->profile_name), "%s",
		live->account_profile_name[0] ? live->account_profile_name : live->gamertag);
	snprintf(a->primary_device_id, sizeof(a->primary_device_id), "%s", live->account_primary_device_id);
	snprintf(a->token, sizeof(a->token), "%s", live->session_token);
	a->linked_count = live->linked_device_count;
	a->this_pc_linked = live->this_pc_linked;
	if (live->stats.combined_gamerscore > 0 || a->gamerscore == 0)
		a->gamerscore = live->stats.combined_gamerscore;
	if (live->seasons.credits_balance > 0 || a->credits == 0)
		a->credits = live->seasons.credits_balance;
	a->emblem_fg = live->cosmetics.fg;
	a->emblem_bg = live->cosmetics.bg;
	a->emblem_sec_layer = live->cosmetics.secondary_layer;
	a->emblem_pri_col = live->cosmetics.primary_color;
	a->emblem_sec_col = live->cosmetics.secondary_color;
	a->emblem_bg_col = live->cosmetics.background_color;
	a->last_seen_epoch = (unsigned long)time(NULL);
	if (set_auto_signin == 1)
	{
		for (i = 0; i < w->account_count; i++)
			w->accounts[i].auto_signin = (i == found) ? 1 : 0;
	}
	w->selected_idx = found;
	fs_welcome_accounts_save(w);
}

int fs_welcome_set_auto_signin(struct fs_welcome_state *w, int idx)
{
	int i, next;
	if (!w || idx < 0 || idx >= w->account_count) return 0;
	next = w->accounts[idx].auto_signin ? 0 : 1;
	for (i = 0; i < w->account_count; i++)
		w->accounts[i].auto_signin = (next && i == idx) ? 1 : 0;
	fs_welcome_accounts_save(w);
	return next;
}

int fs_welcome_remove_account(struct fs_welcome_state *w, int idx)
{
	int i;
	if (!w || idx < 0 || idx >= w->account_count) return 0;
	for (i = idx; i + 1 < w->account_count; i++)
		w->accounts[i] = w->accounts[i + 1];
	w->account_count--;
	if (w->account_count > 0)
		memset(&w->accounts[w->account_count], 0, sizeof(w->accounts[w->account_count]));
	if (w->selected_idx >= w->account_count)
		w->selected_idx = w->account_count > 0 ? w->account_count - 1 : 0;
	fs_welcome_accounts_save(w);
	return 1;
}

int fs_welcome_find_auto_signin(const struct fs_welcome_state *w)
{
	int i;
	if (!w) return -1;
	for (i = 0; i < w->account_count; i++)
	{
		if (w->accounts[i].auto_signin && w->accounts[i].token[0])
			return i;
	}
	return -1;
}

void fs_welcome_seed_preview(struct fs_welcome_state *w)
{
	unsigned long now = (unsigned long)time(NULL);
	if (!w) return;
	memset(w->accounts, 0, sizeof(w->accounts));
	w->account_count = 3;
	w->selected_idx = 0;

	snprintf(w->accounts[0].user_id, 48, "preview-1");
	snprintf(w->accounts[0].username, 48, "spartan_cdef");
	snprintf(w->accounts[0].profile_name, 48, "Spartan-CDEF");
	snprintf(w->accounts[0].token, 256, "preview-only-not-a-real-token");
	w->accounts[0].gamerscore = 1840;
	w->accounts[0].credits = 2450;
	w->accounts[0].emblem_fg = 1;
	w->accounts[0].emblem_bg = 2;
	w->accounts[0].emblem_pri_col = 4;
	w->accounts[0].emblem_sec_col = 2;
	w->accounts[0].emblem_bg_col = 1;
	w->accounts[0].last_seen_epoch = now - 7200UL;
	w->accounts[0].auto_signin = 1;

	snprintf(w->accounts[1].user_id, 48, "preview-2");
	snprintf(w->accounts[1].username, 48, "john117");
	snprintf(w->accounts[1].profile_name, 48, "Chief-117");
	w->accounts[1].gamerscore = 3420;
	w->accounts[1].credits = 8100;
	w->accounts[1].emblem_fg = 5;
	w->accounts[1].emblem_bg = 4;
	w->accounts[1].emblem_pri_col = 6;
	w->accounts[1].emblem_sec_col = 1;
	w->accounts[1].emblem_bg_col = 9;
	w->accounts[1].last_seen_epoch = now - 90000UL;

	snprintf(w->accounts[2].user_id, 48, "preview-3");
	snprintf(w->accounts[2].username, 48, "thel_vadam");
	snprintf(w->accounts[2].profile_name, 48, "Arbiter-Vadam");
	w->accounts[2].gamerscore = 2190;
	w->accounts[2].credits = 4320;
	w->accounts[2].emblem_fg = 8;
	w->accounts[2].emblem_bg = 6;
	w->accounts[2].emblem_pri_col = 11;
	w->accounts[2].emblem_sec_col = 3;
	w->accounts[2].emblem_bg_col = 7;
	w->accounts[2].last_seen_epoch = now - 345600UL;
}

/* ---------- Layout Metrics ---------- */

struct wel_layout
{
	SDL_FRect banner;
	SDL_FRect left_panel;
	SDL_FRect right_panel;
	SDL_FRect bottom_bar;
	SDL_FRect row_rc[FS_SAVED_ACCOUNTS_MAX];
	SDL_FRect toggle_rc[FS_SAVED_ACCOUNTS_MAX];
	int shown_rows;
	SDL_FRect btn_signin_sel;
	SDL_FRect btn_remove;
	SDL_FRect tab_rc[3];
	SDL_FRect in_user;
	SDL_FRect in_tag;
	SDL_FRect in_pass;
	SDL_FRect in_code;
	SDL_FRect chk_remember;
	SDL_FRect chk_auto;
	SDL_FRect btn_submit;
	SDL_FRect btn_offline;
};

static void compute_wel_layout(float x, float y, float bw, float bh, float s, const struct fs_welcome_state *w, struct wel_layout *L)
{
	float pad = floorf(14.0f * s);
	float gap = floorf(12.0f * s);
	float banner_h = floorf(64.0f * s);
	float bot_h = floorf(48.0f * s);
	float mid_y = y + pad + banner_h + gap;
	float mid_h = bh - pad * 2.0f - banner_h - bot_h - gap * 2.0f;
	float left_w = floorf((bw - pad * 2.0f - gap) * 0.57f);
	float right_w = (bw - pad * 2.0f - gap) - left_w;
	float row_h = floorf(66.0f * s);
	float row_gap = floorf(8.0f * s);
	float list_y, max_h, tab_w, fy, fx, fw;
	int i;

	memset(L, 0, sizeof(*L));
	L->banner = (SDL_FRect){ x + pad, y + pad, bw - pad * 2.0f, banner_h };
	L->left_panel = (SDL_FRect){ x + pad, mid_y, left_w, mid_h };
	L->right_panel = (SDL_FRect){ x + pad + left_w + gap, mid_y, right_w, mid_h };
	L->bottom_bar = (SDL_FRect){ x + pad, mid_y + mid_h + gap, bw - pad * 2.0f, bot_h };

	/* Saved account rows inside left panel */
	list_y = L->left_panel.y + floorf(40.0f * s);
	max_h = L->left_panel.h - floorf(102.0f * s);
	if (max_h < row_h) max_h = row_h;
	for (i = 0; i < w->account_count && i < FS_SAVED_ACCOUNTS_MAX; i++)
	{
		float ry = list_y + (float)i * (row_h + row_gap);
		if (ry + row_h > list_y + max_h + 2.0f) break;
		L->row_rc[i] = (SDL_FRect){ L->left_panel.x + pad, ry, L->left_panel.w - pad * 2.0f, row_h };
		L->toggle_rc[i] = (SDL_FRect){
			L->row_rc[i].x + L->row_rc[i].w - floorf(56.0f * s),
			ry + floorf((row_h - 22.0f * s) * 0.5f),
			floorf(42.0f * s),
			floorf(22.0f * s)
		};
		L->shown_rows++;
	}

	{
		float btn_y = L->left_panel.y + L->left_panel.h - floorf(54.0f * s);
		float rem_w = floorf(154.0f * s);
		L->btn_signin_sel = (SDL_FRect){ L->left_panel.x + pad, btn_y, L->left_panel.w - pad * 2.0f - rem_w - floorf(10.0f * s), floorf(42.0f * s) };
		L->btn_remove = (SDL_FRect){ L->btn_signin_sel.x + L->btn_signin_sel.w + floorf(10.0f * s), btn_y, rem_w, floorf(42.0f * s) };
	}

	/* Right panel 3-tab form */
	fx = L->right_panel.x + pad;
	fw = L->right_panel.w - pad * 2.0f;
	tab_w = floorf((fw - floorf(12.0f * s)) / 3.0f);
	for (i = 0; i < 3; i++)
		L->tab_rc[i] = (SDL_FRect){ fx + (float)i * (tab_w + floorf(6.0f * s)), L->right_panel.y + floorf(38.0f * s), tab_w, floorf(32.0f * s) };

	fy = L->right_panel.y + floorf(84.0f * s);
	if (w->auth_tab == 0)
	{
		L->in_user = (SDL_FRect){ fx, fy + floorf(18.0f * s), fw, floorf(36.0f * s) };
		L->in_pass = (SDL_FRect){ fx, fy + floorf(78.0f * s), fw, floorf(36.0f * s) };
		L->chk_remember = (SDL_FRect){ fx, fy + floorf(124.0f * s), fw, floorf(22.0f * s) };
		L->chk_auto = (SDL_FRect){ fx, fy + floorf(150.0f * s), fw, floorf(22.0f * s) };
	}
	else if (w->auth_tab == 1)
	{
		L->in_user = (SDL_FRect){ fx, fy + floorf(16.0f * s), fw, floorf(33.0f * s) };
		L->in_tag  = (SDL_FRect){ fx, fy + floorf(70.0f * s), fw, floorf(33.0f * s) };
		L->in_pass = (SDL_FRect){ fx, fy + floorf(124.0f * s), fw, floorf(33.0f * s) };
		L->chk_auto = (SDL_FRect){ fx, fy + floorf(164.0f * s), fw, floorf(22.0f * s) };
	}
	else
	{
		L->in_code = (SDL_FRect){ fx, fy + floorf(68.0f * s), fw, floorf(44.0f * s) };
		L->chk_auto = (SDL_FRect){ fx, fy + floorf(124.0f * s), fw, floorf(22.0f * s) };
	}
	L->btn_submit = (SDL_FRect){ fx, L->right_panel.y + L->right_panel.h - floorf(54.0f * s), fw, floorf(42.0f * s) };

	L->btn_offline = (SDL_FRect){
		L->bottom_bar.x + L->bottom_bar.w - floorf(212.0f * s) - floorf(12.0f * s),
		L->bottom_bar.y + floorf((L->bottom_bar.h - 34.0f * s) * 0.5f),
		floorf(212.0f * s),
		floorf(34.0f * s)
	};
}

static void draw_wel_input(
	struct fs_art_ctx *art,
	const SDL_FRect *rc,
	const char *label,
	const char *value,
	const char *placeholder,
	int focused,
	int masked,
	float s)
{
	char disp[96];
	unsigned long len;
	int i;
	if (label && label[0])
		fs_art_draw_text(art, FS_FONT_BOLD, label, rc->x, rc->y - floorf(17.0f * s), wel_px(10.5f, s), 232, 242, 236, 255, rc->w);

	fs_art_draw_rounded_box(art, rc->x, rc->y, rc->w, rc->h, floorf(8.0f * s), 10, 18, 26, 242);
	fs_art_draw_rounded_outline(art, rc->x, rc->y, rc->w, rc->h, floorf(8.0f * s),
		focused ? 255 : 184, focused ? 255 : 204, focused ? 255 : 220, focused ? 250 : 185);
	if (focused)
		fs_art_draw_rounded_outline(art, rc->x - 1.5f, rc->y - 1.5f, rc->w + 3.0f, rc->h + 3.0f, floorf(9.5f * s), 132, 204, 22, 165);

	disp[0] = '\0';
	if (value && value[0])
	{
		if (masked)
		{
			len = (unsigned long)strlen(value);
			if (len > 48) len = 48;
			for (i = 0; i < (int)len; i++) disp[i] = '*';
			disp[len] = '\0';
		}
		else
		{
			snprintf(disp, sizeof(disp), "%s", value);
		}
	}
	if (disp[0])
	{
		fs_art_draw_text(art, FS_FONT_BOLD, disp,
			rc->x + floorf(12.0f * s), rc->y + floorf((rc->h - 14.0f * s) * 0.5f),
			wel_px(13.0f, s), 255, 255, 255, 255, rc->w - floorf(24.0f * s));
	}
	else if (placeholder && placeholder[0])
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, placeholder,
			rc->x + floorf(12.0f * s), rc->y + floorf((rc->h - 13.0f * s) * 0.5f),
			wel_px(12.0f, s), 156, 174, 192, 220, rc->w - floorf(24.0f * s));
	}
	if (focused)
	{
		int tw = disp[0] ? fs_art_measure_text(art, FS_FONT_BOLD, wel_px(13.0f, s), disp) : 0;
		float cx = rc->x + floorf(12.0f * s) + (float)tw + 2.0f;
		if (cx < rc->x + rc->w - 10.0f * s)
			fs_art_fill_rect(art->renderer, cx, rc->y + floorf(8.0f * s), 2.0f, rc->h - floorf(16.0f * s), 254, 240, 138, 255);
	}
}

static void draw_wel_checkbox(struct fs_art_ctx *art, const SDL_FRect *rc, const char *label, int checked, float s)
{
	float sz = floorf(17.0f * s);
	float cy = rc->y + floorf((rc->h - sz) * 0.5f);
	fs_art_draw_rounded_box(art, rc->x, cy, sz, sz, floorf(4.0f * s),
		checked ? 34 : 16, checked ? 197 : 26, checked ? 94 : 38, 250);
	fs_art_draw_rounded_outline(art, rc->x, cy, sz, sz, floorf(4.0f * s),
		checked ? 220 : 184, checked ? 252 : 204, checked ? 231 : 220, 240);
	if (checked)
	{
		SDL_SetRenderDrawColor(art->renderer, 5, 46, 22, 255);
		SDL_RenderLine(art->renderer, rc->x + sz * 0.22f, cy + sz * 0.52f, rc->x + sz * 0.43f, cy + sz * 0.74f);
		SDL_RenderLine(art->renderer, rc->x + sz * 0.22f, cy + sz * 0.52f + 1.0f, rc->x + sz * 0.43f, cy + sz * 0.74f + 1.0f);
		SDL_RenderLine(art->renderer, rc->x + sz * 0.43f, cy + sz * 0.74f, rc->x + sz * 0.78f, cy + sz * 0.28f);
		SDL_RenderLine(art->renderer, rc->x + sz * 0.43f, cy + sz * 0.74f + 1.0f, rc->x + sz * 0.78f, cy + sz * 0.28f + 1.0f);
	}
	fs_art_draw_text(art, FS_FONT_BOLD, label,
		rc->x + sz + floorf(9.0f * s), rc->y + floorf((rc->h - 13.0f * s) * 0.5f),
		wel_px(11.5f, s), 240, 248, 244, 255, rc->w - sz - floorf(12.0f * s));
}

void fs_welcome_render(
	struct fs_art_ctx *art,
	struct fs_cosmetics_ctx *cos,
	const struct fs_welcome_state *w,
	const struct fs_faberlive_state *live,
	float x, float y, float bw, float bh,
	float mx, float my, float s)
{
	struct wel_layout L;
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	char title[128], auto_lbl[96], btn_lbl[96];
	int i, auto_idx;
	static const char *const k_tabs[3] = { "SIGN IN", "CREATE", "6-DIGIT CODE" };

	if (!art || !w) return;
	compute_wel_layout(x, y, bw, bh, s, w, &L);
	auto_idx = fs_welcome_find_auto_signin(w);

	/* Welcome Top Banner */
	fs_art_draw_ce_panel(art, L.banner.x, L.banner.y, L.banner.w, L.banner.h, floorf(12.0f * s), 224, 0, 0);
	fs_art_draw_ring_emblem(art, L.banner.x + floorf(32.0f * s), L.banner.y + L.banner.h * 0.5f, floorf(18.0f * s),
		T->pri_r, T->pri_g, T->pri_b, T->sec_r, T->sec_g, T->sec_b);
	fs_art_draw_text(art, FS_FONT_BOLD, "WELCOME TO FABERONLINE",
		L.banner.x + floorf(62.0f * s), L.banner.y + floorf(11.0f * s), wel_px(10.5f, s), 220, 238, 224, 240, L.banner.w * 0.55f);
	if (w->account_count == 1)
		snprintf(title, sizeof(title), "Sign In  |  1 Profile Found on This PC");
	else if (w->account_count > 1)
		snprintf(title, sizeof(title), "Sign In  |  %d Profiles Found on This PC", w->account_count);
	else
		snprintf(title, sizeof(title), "Sign In  |  Welcome, Spartan");
	fs_art_draw_text(art, FS_FONT_BOLD, title,
		L.banner.x + floorf(62.0f * s), L.banner.y + floorf(28.0f * s), wel_px(20.0f, s), 255, 255, 255, 255, L.banner.w - floorf(340.0f * s));
	if (auto_idx >= 0)
	{
		const char *nm = w->accounts[auto_idx].profile_name[0] ? w->accounts[auto_idx].profile_name : w->accounts[auto_idx].username;
		snprintf(auto_lbl, sizeof(auto_lbl), "AUTO SIGN-IN: %s", nm);
		fs_art_draw_pill(art, L.banner.x + L.banner.w - floorf(256.0f * s), L.banner.y + floorf(18.0f * s),
			floorf(240.0f * s), floorf(28.0f * s), auto_lbl, 22, 101, 52, 245, 134, 239, 172, 245, 240, 253, 244, 1, wel_px(10.5f, s));
	}
	else
	{
		fs_art_draw_pill(art, L.banner.x + L.banner.w - floorf(212.0f * s), L.banner.y + floorf(18.0f * s),
			floorf(196.0f * s), floorf(28.0f * s), "AUTO SIGN-IN: OFF", 18, 28, 38, 242, 184, 200, 214, 220, 240, 248, 255, 1, wel_px(10.5f, s));
	}

	/* Left Panel: Saved Device Profiles */
	fs_art_draw_ce_panel(art, L.left_panel.x, L.left_panel.y, L.left_panel.w, L.left_panel.h, floorf(12.0f * s), 218, 0, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SAVED ACCOUNTS ON THIS DEVICE",
		L.left_panel.x + floorf(14.0f * s), L.left_panel.y + floorf(14.0f * s), wel_px(11.5f, s), 240, 248, 244, 255, L.left_panel.w * 0.6f);
	fs_art_draw_text_right(art, FS_FONT_REGULAR, "Select profile  |  Toggle Auto Sign-In",
		L.left_panel.x + L.left_panel.w - floorf(14.0f * s), L.left_panel.y + floorf(15.0f * s), wel_px(10.5f, s), 212, 226, 218, 230, L.left_panel.w * 0.4f);

	if (w->account_count == 0)
	{
		float cy = L.left_panel.y + L.left_panel.h * 0.34f;
		fs_art_draw_rounded_box(art, L.left_panel.x + floorf(18.0f * s), cy, L.left_panel.w - floorf(36.0f * s), floorf(116.0f * s), floorf(12.0f * s), 12, 22, 30, 195);
		fs_art_draw_rounded_outline(art, L.left_panel.x + floorf(18.0f * s), cy, L.left_panel.w - floorf(36.0f * s), floorf(116.0f * s), floorf(12.0f * s), 200, 218, 232, 120);
		fs_art_draw_text(art, FS_FONT_BOLD, "No saved accounts on this PC yet",
			L.left_panel.x + floorf(38.0f * s), cy + floorf(28.0f * s), wel_px(15.0f, s), 255, 255, 255, 255, L.left_panel.w - floorf(76.0f * s));
		fs_art_draw_text(art, FS_FONT_REGULAR, "Sign in, create a free account, or link with a 6-digit code on the right.",
			L.left_panel.x + floorf(38.0f * s), cy + floorf(56.0f * s), wel_px(12.0f, s), 210, 226, 236, 240, L.left_panel.w - floorf(76.0f * s));
		fs_art_draw_text(art, FS_FONT_REGULAR, "Your token is encrypted with Windows DPAPI and stays local to this PC.",
			L.left_panel.x + floorf(38.0f * s), cy + floorf(78.0f * s), wel_px(11.0f, s), 174, 214, 186, 235, L.left_panel.w - floorf(76.0f * s));
	}
	else
	{
		for (i = 0; i < L.shown_rows; i++)
		{
			const struct fs_saved_account *a = &w->accounts[i];
			const SDL_FRect *rc = &L.row_rc[i];
			const SDL_FRect *tr = &L.toggle_rc[i];
			int sel = (i == w->selected_idx);
			int hov = wel_pt_in(mx, my, rc);
			int thov = wel_pt_in(mx, my, tr);
			char init_s[8], sub1[96], sub2[96], seen[48];
			const char *dname = a->profile_name[0] ? a->profile_name : (a->username[0] ? a->username : "Spartan");
			float av = floorf(48.0f * s);
			float ax = rc->x + floorf(10.0f * s);
			float ay = rc->y + floorf((rc->h - av) * 0.5f);
			float tx = ax + av + floorf(12.0f * s);
			float avail_w = (tr->x - floorf(84.0f * s)) - tx;

			if (sel)
			{
				/* Classic 360 luminous frosted-ivory selected profile card */
				fs_art_draw_shadow(art, rc->x, rc->y, rc->w, rc->h, 11.0f, floorf(11.0f * s), 145);
				fs_art_draw_rounded_vgrad(art, rc->x, rc->y, rc->w, rc->h, floorf(11.0f * s), 248, 253, 242, 255, 208, 232, 184, 255);
				fs_art_draw_rounded_top_gloss(art, rc->x + 1.0f, rc->y + 1.0f, rc->w - 2.0f, rc->h - 2.0f, floorf(10.0f * s), 0.48f, 255, 255, 255, 130, 0);
				fs_art_draw_rounded_outline(art, rc->x, rc->y, rc->w, rc->h, floorf(11.0f * s), 255, 255, 255, 255);
			}
			else
			{
				fs_art_draw_rounded_box(art, rc->x, rc->y, rc->w, rc->h, floorf(11.0f * s),
					hov ? 26 : 14, hov ? 42 : 24, hov ? 50 : 30, hov ? 236 : 216);
				fs_art_draw_rounded_outline(art, rc->x, rc->y, rc->w, rc->h, floorf(11.0f * s),
					hov ? 226 : 186, hov ? 240 : 208, hov ? 250 : 220, hov ? 235 : 138);
			}

			/* Avatar Emblem or crisp monogram */
			fs_art_draw_rounded_box(art, ax, ay, av, av, floorf(10.0f * s),
				(i == 0) ? 22 : ((i == 1) ? 180 : 91),
				(i == 0) ? 132 : ((i == 1) ? 83 : 33),
				(i == 0) ? 58 : ((i == 1) ? 9 : 182), 255);
			if (cos && (a->emblem_fg > 0 || a->emblem_bg > 0))
			{
				fs_cosmetics_draw_emblem(cos, a->emblem_fg, a->emblem_bg, a->emblem_sec_layer,
					a->emblem_pri_col, a->emblem_sec_col, a->emblem_bg_col, ax + 3.0f, ay + 3.0f, av - 6.0f, 255);
			}
			else
			{
				int iw;
				wel_make_initials(dname, init_s, sizeof(init_s));
				iw = fs_art_measure_text(art, FS_FONT_BOLD, wel_px(16.0f, s), init_s);
				fs_art_draw_text(art, FS_FONT_BOLD, init_s, ax + (av - (float)iw) * 0.5f, ay + floorf(13.0f * s),
					wel_px(16.0f, s), 255, 255, 255, 255, av);
			}
			fs_art_draw_rounded_outline(art, ax, ay, av, av, floorf(10.0f * s), sel ? 30 : 255, sel ? 62 : 255, sel ? 18 : 255, sel ? 115 : 195);

			snprintf(sub1, sizeof(sub1), "%s%s%s", dname, a->username[0] ? "   @" : "", a->username);
			fs_art_draw_text(art, FS_FONT_BOLD, sub1, tx, rc->y + floorf(13.0f * s), wel_px(14.5f, s),
				sel ? 10 : 255, sel ? 22 : 255, sel ? 12 : 255, 255, avail_w);

			wel_format_last_seen(a->last_seen_epoch, seen, sizeof(seen));
			snprintf(sub2, sizeof(sub2), "%d G  |  %d cR  |  %s", a->gamerscore, a->credits, seen);
			fs_art_draw_text(art, FS_FONT_BOLD, sub2, tx, rc->y + floorf(37.0f * s), wel_px(11.0f, s),
				sel ? 28 : 187, sel ? 78 : 247, sel ? 18 : 208, 255, avail_w);

			fs_art_draw_text_right(art, FS_FONT_BOLD, a->auto_signin ? "AUTO ON" : "AUTO",
				tr->x - floorf(8.0f * s), tr->y + floorf(4.0f * s), wel_px(10.0f, s),
				sel ? (a->auto_signin ? 21 : 51) : (a->auto_signin ? 134 : 226),
				sel ? (a->auto_signin ? 128 : 65) : (a->auto_signin ? 239 : 236),
				sel ? (a->auto_signin ? 61 : 85) : (a->auto_signin ? 172 : 246),
				255, floorf(74.0f * s));
			fs_art_draw_toggle(art, tr->x, tr->y, tr->w, tr->h, a->auto_signin, thov, 34, 197, 94);
		}
	}

	if (w->account_count > 0 && w->selected_idx >= 0 && w->selected_idx < w->account_count)
	{
		const char *sn = w->accounts[w->selected_idx].profile_name[0]
			? w->accounts[w->selected_idx].profile_name
			: w->accounts[w->selected_idx].username;
		snprintf(btn_lbl, sizeof(btn_lbl), "SIGN IN AS %s", sn);
		fs_art_button(art, L.btn_signin_sel.x, L.btn_signin_sel.y, L.btn_signin_sel.w, L.btn_signin_sel.h,
			btn_lbl, wel_pt_in(mx, my, &L.btn_signin_sel), 1, 101, 194, 31, wel_px(13.5f, s));
		fs_art_button(art, L.btn_remove.x, L.btn_remove.y, L.btn_remove.w, L.btn_remove.h,
			"REMOVE FROM PC", wel_pt_in(mx, my, &L.btn_remove), 0, 239, 68, 68, wel_px(11.0f, s));
	}
	else
	{
		fs_art_button(art, L.btn_signin_sel.x, L.btn_signin_sel.y, L.btn_signin_sel.w + L.btn_remove.w + floorf(10.0f * s), L.btn_signin_sel.h,
			"NO SAVED PROFILE YET - USE FORM ON RIGHT", 0, 0, T->pri_r, T->pri_g, T->pri_b, wel_px(11.5f, s));
	}

	/* Right Panel: Sign In / Create Account / 6-Digit Code */
	fs_art_draw_ce_panel(art, L.right_panel.x, L.right_panel.y, L.right_panel.w, L.right_panel.h, floorf(12.0f * s), 218, 0, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "ADD OR CREATE ACCOUNT",
		L.right_panel.x + floorf(14.0f * s), L.right_panel.y + floorf(14.0f * s), wel_px(11.5f, s), 240, 248, 244, 255, L.right_panel.w - floorf(28.0f * s));
	for (i = 0; i < 3; i++)
	{
		fs_art_pill_button(art, L.tab_rc[i].x, L.tab_rc[i].y, L.tab_rc[i].w, L.tab_rc[i].h,
			k_tabs[i], wel_pt_in(mx, my, &L.tab_rc[i]), w->auth_tab == i,
			T->pri_r, T->pri_g, T->pri_b, wel_px(10.5f, s));
	}

	if (w->auth_tab == 0)
	{
		draw_wel_input(art, &L.in_user, "USERNAME", w->user_draft, "Enter halostats.cc username", w->focus_field == 1, 0, s);
		draw_wel_input(art, &L.in_pass, "PASSWORD", w->pass_draft, "Enter password", w->focus_field == 2, 1, s);
		draw_wel_checkbox(art, &L.chk_remember, "Remember account on this PC (DPAPI encrypted)", w->remember_checked, s);
		draw_wel_checkbox(art, &L.chk_auto, "Auto sign-in on launch", w->auto_checked, s);
		fs_art_button(art, L.btn_submit.x, L.btn_submit.y, L.btn_submit.w, L.btn_submit.h,
			(live && live->auth_busy) ? "SIGNING IN..." : "SIGN IN & ENTER HUB",
			wel_pt_in(mx, my, &L.btn_submit), 1, 101, 194, 31, wel_px(13.0f, s));
	}
	else if (w->auth_tab == 1)
	{
		draw_wel_input(art, &L.in_user, "USERNAME", w->user_draft, "e.g. noble_six", w->focus_field == 1, 0, s);
		draw_wel_input(art, &L.in_tag,  "SPARTAN GAMERTAG", w->tag_draft, "Shown in lobbies & overlay", w->focus_field == 3, 0, s);
		draw_wel_input(art, &L.in_pass, "PASSWORD", w->pass_draft, "Min. 8 characters", w->focus_field == 2, 1, s);
		draw_wel_checkbox(art, &L.chk_auto, "Save & auto sign-in after creating", w->auto_checked, s);
		fs_art_button(art, L.btn_submit.x, L.btn_submit.y, L.btn_submit.w, L.btn_submit.h,
			(live && live->auth_busy) ? "CREATING ACCOUNT..." : "CREATE ACCOUNT",
			wel_pt_in(mx, my, &L.btn_submit), 1, 101, 194, 31, wel_px(13.0f, s));
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "Open halostats.cc -> Settings -> Link PC for a 6-digit code.",
			L.tab_rc[0].x, L.in_code.y - floorf(50.0f * s), wel_px(11.5f, s), 236, 246, 240, 245, L.right_panel.w - floorf(28.0f * s));
		draw_wel_input(art, &L.in_code, "6-DIGIT DEVICE CODE", w->code_draft, "123456", w->focus_field == 4, 0, s);
		draw_wel_checkbox(art, &L.chk_auto, "Save & auto sign-in on this PC", w->auto_checked, s);
		fs_art_button(art, L.btn_submit.x, L.btn_submit.y, L.btn_submit.w, L.btn_submit.h,
			(live && live->auth_busy) ? "VERIFYING CODE..." : "LINK & SIGN IN",
			wel_pt_in(mx, my, &L.btn_submit), 1, 245, 166, 35, wel_px(13.0f, s));
	}

	/* Live auth feedback inside right panel above submit button */
	if (live && live->auth_feedback[0])
	{
		fs_art_draw_text(art, FS_FONT_BOLD, live->auth_feedback,
			L.btn_submit.x, L.btn_submit.y - floorf(24.0f * s), wel_px(10.5f, s),
			live->auth_feedback_ok ? 187 : 254,
			live->auth_feedback_ok ? 247 : 202,
			live->auth_feedback_ok ? 208 : 202,
			255, L.btn_submit.w);
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_REGULAR, "Sessions stay independent - won't log out FaberCE or OpenForge.",
			L.btn_submit.x, L.btn_submit.y - floorf(24.0f * s), wel_px(10.0f, s), 210, 224, 218, 220, L.btn_submit.w);
	}

	/* Bottom Continue Offline Strip */
	fs_art_draw_ce_panel(art, L.bottom_bar.x, L.bottom_bar.y, L.bottom_bar.w, L.bottom_bar.h, floorf(10.0f * s), 220, 0, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "Want to play locally first? Skip sign-in with full Single-Player, Forge & LAN access.",
		L.bottom_bar.x + floorf(16.0f * s), L.bottom_bar.y + floorf((L.bottom_bar.h - 14.0f * s) * 0.5f),
		wel_px(12.0f, s), 242, 248, 244, 255, L.btn_offline.x - L.bottom_bar.x - floorf(28.0f * s));
	fs_art_button(art, L.btn_offline.x, L.btn_offline.y, L.btn_offline.w, L.btn_offline.h,
		"CONTINUE OFFLINE  ->", wel_pt_in(mx, my, &L.btn_offline), 0, T->pri_r, T->pri_g, T->pri_b, wel_px(11.5f, s));
}

int fs_welcome_handle_click(
	struct fs_welcome_state *w,
	float mx, float my,
	float x, float y, float bw, float bh,
	float s,
	int *out_idx,
	char *out_toast,
	size_t toast_sz)
{
	struct wel_layout L;
	int i;
	if (!w) return FS_WEL_ACT_NONE;
	if (out_idx) *out_idx = -1;
	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	compute_wel_layout(x, y, bw, bh, s, w, &L);

	for (i = 0; i < L.shown_rows; i++)
	{
		if (wel_pt_in(mx, my, &L.toggle_rc[i]))
		{
			if (out_idx) *out_idx = i;
			return FS_WEL_ACT_TOGGLE_AUTO;
		}
		if (wel_pt_in(mx, my, &L.row_rc[i]))
		{
			w->selected_idx = i;
			return FS_WEL_ACT_NONE;
		}
	}
	if (w->account_count > 0 && wel_pt_in(mx, my, &L.btn_signin_sel))
	{
		if (out_idx) *out_idx = w->selected_idx;
		return FS_WEL_ACT_SIGNIN_SAVED;
	}
	if (w->account_count > 0 && wel_pt_in(mx, my, &L.btn_remove))
	{
		if (out_idx) *out_idx = w->selected_idx;
		return FS_WEL_ACT_REMOVE_SAVED;
	}

	for (i = 0; i < 3; i++)
	{
		if (wel_pt_in(mx, my, &L.tab_rc[i]))
		{
			w->auth_tab = i;
			w->focus_field = (i == 2) ? 4 : 1;
			return FS_WEL_ACT_NONE;
		}
	}
	if (w->auth_tab == 0)
	{
		if (wel_pt_in(mx, my, &L.in_user)) { w->focus_field = 1; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.in_pass)) { w->focus_field = 2; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.chk_remember)) { w->remember_checked ^= 1; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.chk_auto)) { w->auto_checked ^= 1; return FS_WEL_ACT_NONE; }
	}
	else if (w->auth_tab == 1)
	{
		if (wel_pt_in(mx, my, &L.in_user)) { w->focus_field = 1; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.in_tag))  { w->focus_field = 3; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.in_pass)) { w->focus_field = 2; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.chk_auto)) { w->auto_checked ^= 1; return FS_WEL_ACT_NONE; }
	}
	else
	{
		if (wel_pt_in(mx, my, &L.in_code)) { w->focus_field = 4; return FS_WEL_ACT_NONE; }
		if (wel_pt_in(mx, my, &L.chk_auto)) { w->auto_checked ^= 1; return FS_WEL_ACT_NONE; }
	}

	if (wel_pt_in(mx, my, &L.btn_submit))
	{
		if (w->auth_tab == 0) return FS_WEL_ACT_SUBMIT_LOGIN;
		if (w->auth_tab == 1) return FS_WEL_ACT_SUBMIT_CREATE;
		return FS_WEL_ACT_SUBMIT_CODE;
	}
	if (wel_pt_in(mx, my, &L.btn_offline))
		return FS_WEL_ACT_CONTINUE_OFFLINE;

	return FS_WEL_ACT_NONE;
}

static void wel_append_str(char *dst, size_t cap, const char *src, int digits_only)
{
	size_t ln = strlen(dst), i;
	for (i = 0; src && src[i] && ln + 1 < cap; i++)
	{
		unsigned char c = (unsigned char)src[i];
		if (c < 32 || c == 127) continue;
		if (digits_only && !isdigit(c)) continue;
		dst[ln++] = (char)c;
	}
	dst[ln] = '\0';
}

int fs_welcome_handle_text(struct fs_welcome_state *w, const char *text)
{
	if (!w || !text || !text[0]) return 0;
	if (w->focus_field == 1) { wel_append_str(w->user_draft, sizeof(w->user_draft), text, 0); return 1; }
	if (w->focus_field == 2) { wel_append_str(w->pass_draft, sizeof(w->pass_draft), text, 0); return 1; }
	if (w->focus_field == 3) { wel_append_str(w->tag_draft, sizeof(w->tag_draft), text, 0); return 1; }
	if (w->focus_field == 4) { wel_append_str(w->code_draft, 7, text, 1); return 1; }
	return 0;
}

static void wel_pop_char(char *dst)
{
	size_t ln = strlen(dst);
	if (ln > 0) dst[ln - 1] = '\0';
}

int fs_welcome_handle_backspace(struct fs_welcome_state *w)
{
	if (!w) return 0;
	if (w->focus_field == 1) { wel_pop_char(w->user_draft); return 1; }
	if (w->focus_field == 2) { wel_pop_char(w->pass_draft); return 1; }
	if (w->focus_field == 3) { wel_pop_char(w->tag_draft); return 1; }
	if (w->focus_field == 4) { wel_pop_char(w->code_draft); return 1; }
	return 0;
}

int fs_welcome_handle_tab(struct fs_welcome_state *w, int reverse)
{
	if (!w) return 0;
	if (w->auth_tab == 0)
		w->focus_field = (w->focus_field == 1) ? 2 : 1;
	else if (w->auth_tab == 1)
	{
		static const int order[3] = { 1, 3, 2 };
		int i, pos = 0;
		for (i = 0; i < 3; i++) if (order[i] == w->focus_field) pos = i;
		pos = reverse ? (pos + 2) % 3 : (pos + 1) % 3;
		w->focus_field = order[pos];
	}
	else
	{
		w->focus_field = 4;
	}
	return 1;
}

int fs_welcome_handle_enter(struct fs_welcome_state *w, int *out_idx)
{
	if (!w) return FS_WEL_ACT_NONE;
	if (out_idx) *out_idx = w->selected_idx;
	if (w->auth_tab == 0 && w->user_draft[0] && w->pass_draft[0])
		return FS_WEL_ACT_SUBMIT_LOGIN;
	if (w->auth_tab == 1 && w->user_draft[0] && w->pass_draft[0])
		return FS_WEL_ACT_SUBMIT_CREATE;
	if (w->auth_tab == 2 && w->code_draft[0])
		return FS_WEL_ACT_SUBMIT_CODE;
	if (w->account_count > 0 && w->selected_idx >= 0 && w->selected_idx < w->account_count)
		return FS_WEL_ACT_SIGNIN_SAVED;
	return FS_WEL_ACT_NONE;
}
