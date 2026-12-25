#ifndef FABER_LITE_INTERNAL_H
#define FABER_LITE_INTERNAL_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stddef.h>

#include "../faberlite_sdk/faber_lite_loader.h"

#define FL_VERSION_STR "5.11.0"
#define FL_HOST_W      L"halostats.cc"
#define FL_HOST_A      "halostats.cc"

struct fl_state
{
	int initialized;
	struct fl_host_callbacks cb;
	char game_id[32];
	char app_ver[32];
	char user_root[MAX_PATH];
	char cache_dir[MAX_PATH];
	char runtime_dir[MAX_PATH];

	char player_id[24];
	char stats_key[40];
	char session_token[96];
	char user_id[32];
	char username[40];
	char profile_name[40];
	char primary_device_id[24];
	char gamertag[40];
	char active_code[12];

	int signed_in;
	int has_cosmetics;
	long long cosmetics_rev;
	ULONGLONG cosmetics_mtime;
	DWORD last_cloud_cosmetics_ms;
	DWORD last_cosmetics_poll_ms;
	int fg;
	int bg;
	int secondary_layer;
	int primary_color;
	int secondary_color;
	int background_color;
	int nameplate;
	int country_idx;
	char clan_tag[8];
	char armor_line[128];
	int visor_style;
	int armor_fx;
	int weapon_skin;
	int armor_skin;
	int visor_enabled;
	int armor_fx_enabled;
	int weapon_skins_enabled;
	int armor_skins_enabled;
	int np_display;
	int np_corner;

	int manifest_checked;
	int runtime_update_staged;
	char staged_version[32];
	CRITICAL_SECTION lock;
	int lock_ready;
};

extern struct fl_state g_fl;

int fl_core_http_req(
	const char *method,
	const char *path,
	const char *headers_a,
	const char *body,
	char *out_buf,
	size_t out_cap);
void fl_core_build_signed_headers(
	const char *api_path,
	const char *body,
	char *out_hdrs,
	size_t cap);
void fl_core_build_signed_headers_ex(
	const char *method,
	const char *api_path,
	const char *body,
	char *out_hdrs,
	size_t cap);
void fl_core_json_escape(const char *src, char *dst, size_t cap);
int fl_core_extract_json_str(const char *hay, const char *key, char *out, size_t cap);
int fl_core_extract_json_int(const char *hay, const char *key, int *out_val);

void fl_core_reload_session(void);
int fl_core_save_session(
	const char *token,
	const char *user_id,
	const char *username,
	const char *profile_name);
void fl_core_sign_out(void);

int fl_core_auth_login(const char *username, const char *password, char *out_msg, size_t cap);
int fl_core_auth_register(const char *username, const char *profile_name, const char *password, char *out_msg, size_t cap);
int fl_core_auth_login_by_code(const char *code, char *out_msg, size_t cap);
int fl_core_auth_reset_pw_by_code(const char *username, const char *code, const char *new_pw, char *out_msg, size_t cap);
int fl_core_generate_device_code(char *out_code, size_t cap, char *out_err, size_t err_cap);
int fl_core_fetch_social(const char *room, char *out_roster, size_t rcap, char *out_chat, size_t ccap, char *out_err, size_t ecap);
int fl_core_send_chat(const char *room, const char *message, char *out_err, size_t ecap);
int fl_core_fetch_stats(char *out_summary, size_t cap, char *out_err, size_t ecap);

/* Native Halo CE Win32 Lite Overlay (port/faberlite/faber_lite_overlay.c) */
void fl_overlay_init(void);
void fl_overlay_shutdown(void);
int fl_overlay_open(int tab_index, int auth_mode);
void fl_overlay_hide(void);
int fl_overlay_is_visible(void);
void fl_overlay_poll_hotkeys(void);

#endif /* FABER_LITE_INTERNAL_H */
