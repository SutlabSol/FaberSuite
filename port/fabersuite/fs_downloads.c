#include "fs_downloads.h"
#include "fs_hub_chrome.h"
#include "fs_importers.h"
#include "fs_updater.h"
#include "fs_version.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#define FS_SPV34_DOWNLOAD_URL "https://www.mediafire.com/folder/thwyn9vvbyakx/12-13-26"

static int dl_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static float dl_scale(float w, float h)
{
	float sx = w / 920.0f;
	float sy = h / 540.0f;
	float s = (sx < sy) ? sx : sy;
	if (s < 0.92f) s = 0.92f;
	if (s > 1.85f) s = 1.85f;
	if (fs_hub_is_big_picture_scale())
	{
		s *= 1.14f;
		if (s > 2.10f) s = 2.10f;
	}
	return s;
}

static int dl_px(float base, float s)
{
	int v = (int)(base * 1.18f * s + 0.5f);
	int fl = fs_hub_is_big_picture_scale() ? 15 : 13;
	return v < fl ? fl : v;
}

static void dl_fmt_bytes(unsigned long long b, char *out, size_t cap)
{
	double v = (double)b;
	if (b >= (1024ULL * 1024ULL * 1024ULL))
		snprintf(out, cap, "%.2f GB", v / (1024.0 * 1024.0 * 1024.0));
	else if (b >= (1024ULL * 1024ULL))
		snprintf(out, cap, "%.1f MB", v / (1024.0 * 1024.0));
	else if (b >= 1024ULL)
		snprintf(out, cap, "%.0f KB", v / 1024.0);
	else
		snprintf(out, cap, "%llu B", b);
}

struct fs_dl_layout
{
	float s;
	float ban_x, ban_y, ban_w, ban_h;
	float btn_chk_x, btn_chk_y, btn_chk_w, btn_chk_h;
	float btn_all_x, btn_all_y, btn_all_w, btn_all_h;
	float act_x, act_y, act_w, act_h;
	float btn_pause_x, btn_pause_y, btn_pause_w, btn_pause_h;
	float btn_can_x, btn_can_y, btn_can_w, btn_can_h;
	float left_x, left_y, left_w, left_h;
	float spv_x, spv_y, spv_w, spv_h;
	float spv_b1_x, spv_b1_y, spv_b_w, spv_b_h;
	float spv_b2_x, spv_b2_y;
	float spv_b3_x, spv_b3_y;
};

static void compute_dl_layout(float x, float y, float w, float h, struct fs_dl_layout *L)
{
	float s = dl_scale(w, h);
	float gap = floorf(10.0f * s);
	L->s = s;

	L->ban_x = x;
	L->ban_y = y;
	L->ban_w = w;
	L->ban_h = floorf(122.0f * s);

	L->btn_chk_w = floorf(192.0f * s);
	L->btn_chk_h = floorf(30.0f * s);
	L->btn_chk_x = x + floorf(14.0f * s);
	L->btn_chk_y = y + L->ban_h - L->btn_chk_h - floorf(10.0f * s);

	L->btn_all_w = floorf(152.0f * s);
	L->btn_all_h = L->btn_chk_h;
	L->btn_all_x = L->btn_chk_x + L->btn_chk_w + floorf(8.0f * s);
	L->btn_all_y = L->btn_chk_y;

	L->act_x = x;
	L->act_y = L->ban_y + L->ban_h + gap;
	L->act_w = w;
	L->act_h = floorf(108.0f * s);

	L->btn_can_w = floorf(96.0f * s);
	L->btn_can_h = floorf(28.0f * s);
	L->btn_can_x = x + w - floorf(14.0f * s) - L->btn_can_w;
	L->btn_can_y = L->act_y + floorf(12.0f * s);

	L->btn_pause_w = floorf(108.0f * s);
	L->btn_pause_h = L->btn_can_h;
	L->btn_pause_x = L->btn_can_x - floorf(8.0f * s) - L->btn_pause_w;
	L->btn_pause_y = L->btn_can_y;

	L->left_x = x;
	L->left_y = L->act_y + L->act_h + gap;
	L->left_h = (y + h) - L->left_y;
	L->spv_w = floorf(w * 0.35f);
	if (L->spv_w < floorf(290.0f * s)) L->spv_w = floorf(290.0f * s);
	L->left_w = w - L->spv_w - gap;

	L->spv_x = L->left_x + L->left_w + gap;
	L->spv_y = L->left_y;
	L->spv_h = L->left_h;

	L->spv_b_w = L->spv_w - floorf(28.0f * s);
	L->spv_b_h = floorf(34.0f * s);
	L->spv_b1_x = L->spv_x + floorf(14.0f * s);
	L->spv_b2_x = L->spv_b1_x;
	L->spv_b3_x = L->spv_b1_x;
	L->spv_b3_y = L->spv_y + L->spv_h - L->spv_b_h - floorf(12.0f * s);
	L->spv_b2_y = L->spv_b3_y - L->spv_b_h - floorf(8.0f * s);
	L->spv_b1_y = L->spv_b2_y - L->spv_b_h - floorf(8.0f * s);
}

#ifdef _WIN32
static void dl_worker_progress_cb(const struct fs_import_progress *pr, void *user)
{
	struct fs_downloads_state *dl = (struct fs_downloads_state *)user;
	if (!dl || !pr) return;
	if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
	snprintf(dl->stage, sizeof(dl->stage), "%s", pr->stage);
	snprintf(dl->current_file, sizeof(dl->current_file), "%s", pr->current_file);
	dl->files_done = pr->files_done;
	dl->files_total = pr->files_total;
	dl->bytes_done = pr->bytes_done;
	dl->bytes_total = pr->bytes_total;
	dl->fraction = pr->fraction;
	if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);
}

struct dl_worker_args
{
	struct fs_downloads_state *dl;
	struct fs_dl_item item;
	struct fs_config cfg;
	char suite_root[600];
};

static DWORD WINAPI dl_worker_proc(LPVOID param)
{
	struct dl_worker_args *a = (struct dl_worker_args *)param;
	struct fs_downloads_state *dl = a->dl;
	char msg[192] = "";
	int ok = 0;

	if (a->item.kind == FS_DL_EDITION)
	{
		struct fs_edition_runtime tmp_rt;
		memset(&tmp_rt, 0, sizeof(tmp_rt));
		if (a->item.edition_idx == FS_ED_MANTLECS)
		{
			ok = fs_updater_check_and_install_mantlecs_stream(
				a->suite_root, a->item.is_beta, 1, &tmp_rt,
				dl_worker_progress_cb, dl, &dl->pause_flag, &dl->cancel_flag,
				msg, sizeof(msg));
		}
		else
		{
			ok = fs_updater_check_and_install_edition_stream(
				a->item.edition_idx, a->suite_root, 1, &tmp_rt,
				dl_worker_progress_cb, dl, &dl->pause_flag, &dl->cancel_flag,
				msg, sizeof(msg));
		}
	}
	else if (a->item.kind == FS_DL_PACK)
	{
		char packs_dir[600], dst_file[600], err[128] = "";
		int id_ok = 1;
		size_t pk_i;
		for (pk_i = 0; a->item.id[pk_i]; pk_i++)
		{
			char ch = a->item.id[pk_i];
			if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
				(ch >= '0' && ch <= '9') || ch == '_' || ch == '-'))
			{
				id_ok = 0;
				break;
			}
		}
		if (pk_i < 3 || pk_i > 48) id_ok = 0;
		snprintf(packs_dir, sizeof(packs_dir), "%s\\Suite\\SharedForge\\packs", a->suite_root);
		CreateDirectoryA(packs_dir, NULL);
		snprintf(dst_file, sizeof(dst_file), "%s\\%s.ofpack", packs_dir, id_ok ? a->item.id : "pack");
		if (!id_ok || !fs_updater_url_is_trusted(a->item.source) || strlen(a->item.expected_sha256) != 64u)
		{
			ok = 0;
			snprintf(err, sizeof(err), "Invalid pack ID, untrusted URL, or missing SHA-256");
		}
		else
		{
			ok = fs_updater_download_to_file_resumable(
				a->item.source, dst_file, dl_worker_progress_cb, dl,
				&dl->pause_flag, &dl->cancel_flag, err, sizeof(err));
		}
		if (ok && a->item.expected_sha256[0])
		{
			if (!fs_updater_verify_file_sha256(dst_file, a->item.expected_sha256, NULL, 0))
			{
				remove(dst_file);
				ok = 0;
				snprintf(err, sizeof(err), "SHA-256 mismatch on %s.ofpack (deleted)", a->item.id);
			}
		}
		if (ok)
			snprintf(msg, sizeof(msg), "Downloaded asset pack %s", a->item.title);
		else
			snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Pack download failed");
	}
	else if (a->item.kind == FS_DL_THEME)
	{
		static const char *const k_theme_exts[] = { ".toml", ".png", ".ttf", ".otf", ".txt", ".md", NULL };
		char suite_dir[600], tmp_dir[600], zip_path[600], themes_dir[600], dest_dir[600], err[160] = "";
		int th_ok = 1;
		size_t th_i;
		for (th_i = 0; a->item.id[th_i]; th_i++)
		{
			char ch = a->item.id[th_i];
			if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
				(ch >= '0' && ch <= '9') || ch == '_' || ch == '-'))
			{
				th_ok = 0;
				break;
			}
		}
		if (th_i < 3 || th_i > 48) th_ok = 0;
		snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", a->suite_root);
		CreateDirectoryA(suite_dir, NULL);
		snprintf(tmp_dir, sizeof(tmp_dir), "%s\\Suite\\_theme_dl", a->suite_root);
		CreateDirectoryA(tmp_dir, NULL);
		snprintf(themes_dir, sizeof(themes_dir), "%s\\Suite\\OverlayThemes", a->suite_root);
		CreateDirectoryA(themes_dir, NULL);
		snprintf(zip_path, sizeof(zip_path), "%s\\%s.zip", tmp_dir, th_ok ? a->item.id : "theme");
		snprintf(dest_dir, sizeof(dest_dir), "%s\\%s", themes_dir, th_ok ? a->item.id : "theme");
		remove(zip_path);
		if (!th_ok || !fs_updater_url_is_trusted(a->item.source) || strlen(a->item.expected_sha256) != 64u)
		{
			ok = 0;
			snprintf(err, sizeof(err), "Invalid theme ID, untrusted URL, or missing SHA-256");
		}
		else if (fs_updater_download_to_file_resumable(
			a->item.source, zip_path, dl_worker_progress_cb, dl,
			&dl->pause_flag, &dl->cancel_flag, err, sizeof(err)))
		{
			FILE *zf = fopen(zip_path, "rb");
			long long zsz = -1;
			if (zf)
			{
				_fseeki64(zf, 0, SEEK_END);
				zsz = _ftelli64(zf);
				fclose(zf);
			}
			if (zsz <= 0 || (unsigned long long)zsz > 15ULL * 1024ULL * 1024ULL)
			{
				remove(zip_path);
				ok = 0;
				snprintf(err, sizeof(err), "Theme archive exceeds 15 MB cap");
			}
			else if (!fs_updater_verify_file_sha256(zip_path, a->item.expected_sha256, NULL, 0))
			{
				remove(zip_path);
				ok = 0;
				snprintf(err, sizeof(err), "SHA-256 mismatch on theme archive (deleted)");
			}
			else
			{
				ok = fs_zip_extract_checked(
					zip_path, dest_dir, "theme.toml", k_theme_exts,
					15ULL * 1024ULL * 1024ULL, dl_worker_progress_cb, dl, &dl->cancel_flag, err, sizeof(err));
				remove(zip_path);
			}
		}
		if (ok)
			snprintf(msg, sizeof(msg), "Installed Overlay Theme %s", a->item.title);
		else
			snprintf(msg, sizeof(msg), "%s", err[0] ? err : "Overlay theme install failed");
	}
	else if (a->item.kind == FS_DL_FABERCE_UI_THEME)
	{
		static const char *const k_fce_theme_exts[] = {
			".toml", ".xml", ".json", ".png", ".ttf", ".otf", ".txt", ".md", ".map", NULL
		};
		char suite_dir[600], tmp_dir[600], zip_path[600], themes_dir[600], dest_dir[600], err[160] = "";
		int th_ok = 1;
		size_t th_i;
		for (th_i = 0; a->item.id[th_i]; th_i++)
		{
			unsigned char c = (unsigned char)a->item.id[th_i];
			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				th_ok = 0;
				break;
			}
		}
		if (!a->item.id[0] || _stricmp(a->item.id, "default") == 0)
			th_ok = 0;
		snprintf(suite_dir, sizeof(suite_dir), "%s\\Suite", a->suite_root);
		CreateDirectoryA(suite_dir, NULL);
		snprintf(tmp_dir, sizeof(tmp_dir), "%s\\Temp", suite_dir);
		CreateDirectoryA(tmp_dir, NULL);
		snprintf(themes_dir, sizeof(themes_dir), "%s\\External\\FaberCE\\Faber_data\\themes", a->suite_root);
		CreateDirectoryA(themes_dir, NULL);
		snprintf(zip_path, sizeof(zip_path), "%s\\fce_%s.zip", tmp_dir, th_ok ? a->item.id : "theme");
		snprintf(dest_dir, sizeof(dest_dir), "%s\\%s", themes_dir, th_ok ? a->item.id : "theme");
		remove(zip_path);
		if (!th_ok || !fs_updater_url_is_trusted(a->item.source) || strlen(a->item.expected_sha256) != 64u)
		{
			ok = 0;
			snprintf(err, sizeof(err), "Invalid FaberCE theme ID, untrusted URL, or missing SHA-256");
		}
		else if (fs_updater_download_to_file_resumable(
			a->item.source, zip_path, dl_worker_progress_cb, dl,
			&dl->pause_flag, &dl->cancel_flag, err, sizeof(err)))
		{
			FILE *zf = fopen(zip_path, "rb");
			long long zsz = -1;
			if (zf)
			{
				_fseeki64(zf, 0, SEEK_END);
				zsz = _ftelli64(zf);
				fclose(zf);
			}
			if (zsz <= 0 || (unsigned long long)zsz > 128ULL * 1024ULL * 1024ULL)
			{
				remove(zip_path);
				ok = 0;
				snprintf(err, sizeof(err), "FaberCE UI theme archive exceeds 128 MB cap");
			}
			else if (!fs_updater_verify_file_sha256(zip_path, a->item.expected_sha256, NULL, 0))
			{
				remove(zip_path);
				ok = 0;
				snprintf(err, sizeof(err), "SHA-256 mismatch on FaberCE UI theme (deleted)");
			}
			else
			{
				ok = fs_zip_extract_checked(
					zip_path, dest_dir, "theme.toml", k_fce_theme_exts,
					128ULL * 1024ULL * 1024ULL, dl_worker_progress_cb, dl, &dl->cancel_flag, err, sizeof(err));
				remove(zip_path);
			}
		}
		if (ok)
			snprintf(msg, sizeof(msg), "Installed FaberCE UI Theme %s (+ ui.map)", a->item.title);
		else
			snprintf(msg, sizeof(msg), "%s", err[0] ? err : "FaberCE UI theme install failed");
	}
	else if (a->item.kind == FS_DL_SPV3_IMPORT)
	{
		ok = fs_import_spv3_ex(
			a->item.source, a->suite_root, &a->cfg,
			dl_worker_progress_cb, dl, &dl->cancel_flag, msg, sizeof(msg));
	}
	else if (a->item.kind == FS_DL_SELF_UPDATE)
	{
		struct fs_hub_update_info hub_info;
		char payload_dir[600] = "";
		char helper_exe[600] = "";
		memset(&hub_info, 0, sizeof(hub_info));
		snprintf(hub_info.latest_version, sizeof(hub_info.latest_version), "%s", a->item.id);
		snprintf(hub_info.zip_url, sizeof(hub_info.zip_url), "%s", a->item.source);
		snprintf(hub_info.zip_sha256, sizeof(hub_info.zip_sha256), "%s", a->item.expected_sha256);
		ok = fs_updater_stage_hub_self_update(
			a->suite_root, &hub_info,
			dl_worker_progress_cb, dl, &dl->pause_flag, &dl->cancel_flag,
			payload_dir, sizeof(payload_dir), helper_exe, sizeof(helper_exe),
			msg, sizeof(msg));
		if (ok && helper_exe[0] && payload_dir[0])
		{
			if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
			snprintf(dl->hub_helper_exe, sizeof(dl->hub_helper_exe), "%s", helper_exe);
			snprintf(dl->hub_payload_dir, sizeof(dl->hub_payload_dir), "%s", payload_dir);
			if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);
		}
	}

	if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
	dl->job_ok = ok;
	snprintf(dl->job_result, sizeof(dl->job_result), "%s", msg[0] ? msg : (ok ? "Completed." : "Transfer failed."));
	dl->job_finished = 1;
	dl->active = 0;
	if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);

	free(a);
	return 0;
}

static void dl_start_item(struct fs_downloads_state *dl, const struct fs_dl_item *item)
{
	struct dl_worker_args *a;
	HANDLE h;
	DWORD tid = 0;
	if (!dl || !item) return;

	if (dl->worker_thread)
	{
		WaitForSingleObject((HANDLE)dl->worker_thread, INFINITE);
		CloseHandle((HANDLE)dl->worker_thread);
		dl->worker_thread = NULL;
	}

	a = (struct dl_worker_args *)calloc(1, sizeof(*a));
	if (!a) return;
	a->dl = dl;
	a->item = *item;
	a->cfg = dl->cfg_copy;
	snprintf(a->suite_root, sizeof(a->suite_root), "%s", dl->suite_root);

	InterlockedExchange(&dl->pause_flag, 0);
	InterlockedExchange(&dl->cancel_flag, 0);
	if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
	dl->active = 1;
	dl->job_finished = 0;
	dl->job_ok = 0;
	dl->current = *item;
	snprintf(dl->stage, sizeof(dl->stage), "Starting transfer...");
	dl->current_file[0] = '\0';
	dl->bytes_done = 0ULL;
	dl->bytes_total = 0ULL;
	dl->files_done = 0;
	dl->files_total = 0;
	dl->fraction = -1.0f;
	dl->job_result[0] = '\0';
	dl->last_sample_bytes = 0ULL;
	dl->last_sample_disk = 0ULL;
	dl->last_sample_ms = GetTickCount();
	if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);

	h = CreateThread(NULL, 0, dl_worker_proc, a, 0, &tid);
	if (!h)
	{
		if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
		dl->active = 0;
		if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);
		free(a);
		return;
	}
	dl->worker_thread = (void *)h;
}

struct dl_check_args
{
	struct fs_downloads_state *dl;
	struct fs_edition_runtime rt[FS_EDITION_COUNT];
	int mantle_beta;
	char suite_root[600];
	char api_base_url[256];
	char update_channel[16];
};

static DWORD WINAPI dl_check_proc(LPVOID param)
{
	struct dl_check_args *ca = (struct dl_check_args *)param;
	struct fs_downloads_state *dl = ca->dl;
	int i, found_upd = 0, checked_n = 0;
	int upd[FS_EDITION_COUNT];
	char latest[FS_EDITION_COUNT][64];
	struct fs_hub_update_info hub_info;
	char hub_err[128] = "";

	memset(upd, 0, sizeof(upd));
	memset(latest, 0, sizeof(latest));
	memset(&hub_info, 0, sizeof(hub_info));

	checked_n++;
	if (fs_updater_check_hub_manifest(
			ca->api_base_url, ca->update_channel, FABERONLINE_VERSION_STRING,
			&hub_info, hub_err, sizeof(hub_err)))
	{
		if (hub_info.has_update)
			found_upd++;
	}

	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		const struct fs_edition_desc *ed = fs_editions_get(i);
		struct fs_edition_runtime tmp_rt;
		char msg[128] = "";
		/* Installed-only Steam update check */
		if (!ed || !ca->rt[i].installed)
			continue;
		tmp_rt = ca->rt[i];
		if (i == FS_ED_MANTLECS)
		{
			checked_n++;
			if (fs_updater_check_and_install_mantlecs_ex(ca->suite_root, ca->mantle_beta, 0, &tmp_rt, NULL, NULL, NULL, msg, sizeof(msg)))
			{
				snprintf(latest[i], sizeof(latest[i]), "%s", tmp_rt.latest_version);
				upd[i] = tmp_rt.update_available ? 1 : 0;
				if (upd[i]) found_upd++;
			}
		}
		else if (ed->github_repo && ed->github_repo[0])
		{
			/* Skip legacy GitHub release comparisons for MIT DECOMP / CLEAN BETA local variants. */
			if (strstr(tmp_rt.installed_version, "(MIT DECOMP)") || strstr(tmp_rt.installed_version, "(CLEAN BETA)"))
			{
				snprintf(latest[i], sizeof(latest[i]), "%s", tmp_rt.installed_version);
				upd[i] = 0;
				continue;
			}
			checked_n++;
			if (fs_updater_check_and_install_edition_ex(i, ca->suite_root, 0, &tmp_rt, NULL, NULL, NULL, msg, sizeof(msg)))
			{
				snprintf(latest[i], sizeof(latest[i]), "%s", tmp_rt.latest_version);
				upd[i] = tmp_rt.update_available ? 1 : 0;
				if (upd[i]) found_upd++;
			}
		}
	}

	if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		dl->check_has_upd[i] = upd[i];
		snprintf(dl->check_latest[i], sizeof(dl->check_latest[i]), "%s", latest[i]);
	}
	dl->check_hub_upd = hub_info.has_update ? 1 : 0;
	snprintf(dl->check_hub_ver, sizeof(dl->check_hub_ver), "%s", hub_info.latest_version);
	snprintf(dl->check_hub_tag, sizeof(dl->check_hub_tag), "%s", hub_info.release_tag);
	snprintf(dl->check_hub_url, sizeof(dl->check_hub_url), "%s", hub_info.zip_url);
	snprintf(dl->check_hub_sha, sizeof(dl->check_hub_sha), "%s", hub_info.zip_sha256);
	snprintf(dl->check_spv3_url, sizeof(dl->check_spv3_url), "%s", hub_info.spv3_download_url);
	snprintf(dl->last_check_summary, sizeof(dl->last_check_summary),
		found_upd > 0 ? "%d update(s) ready (%d checked)." : "Hub & %d installed app(s) are up to date.",
		found_upd > 0 ? found_upd : (checked_n > 0 ? checked_n - 1 : 0), checked_n);
	dl->checking_updates = 0;
	dl->check_finished = 1;
	if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);

	free(ca);
	return 0;
}
#endif

void fs_downloads_init(
	struct fs_downloads_state *dl,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	(void)rt;
	if (!dl) return;
	memset(dl, 0, sizeof(*dl));
	if (suite_root) snprintf(dl->suite_root, sizeof(dl->suite_root), "%s", suite_root);
	if (cfg) dl->cfg_copy = *cfg;
	snprintf(dl->spv3_download_url, sizeof(dl->spv3_download_url), "%s", FS_SPV34_DOWNLOAD_URL);
#ifdef _WIN32
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		if (cs)
		{
			InitializeCriticalSection(cs);
			dl->lock = cs;
		}
		dl->last_sample_ms = GetTickCount();
	}
#endif
}

void fs_downloads_shutdown(struct fs_downloads_state *dl)
{
	if (!dl) return;
#ifdef _WIN32
	DWORD w1 = WAIT_OBJECT_0, w2 = WAIT_OBJECT_0;
	InterlockedExchange(&dl->pause_flag, 0);
	InterlockedExchange(&dl->cancel_flag, 1);
	if (dl->worker_thread)
	{
		w1 = WaitForSingleObject((HANDLE)dl->worker_thread, 4000);
		CloseHandle((HANDLE)dl->worker_thread);
		dl->worker_thread = NULL;
	}
	if (dl->check_thread)
	{
		w2 = WaitForSingleObject((HANDLE)dl->check_thread, 3000);
		CloseHandle((HANDLE)dl->check_thread);
		dl->check_thread = NULL;
	}
	if (w1 == WAIT_OBJECT_0 && w2 == WAIT_OBJECT_0 && dl->lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)dl->lock);
		free(dl->lock);
		dl->lock = NULL;
	}
#endif
}

static int dl_enqueue(struct fs_downloads_state *dl, const struct fs_dl_item *item)
{
	int i;
	if (!dl || !item) return 0;
	if (dl->active)
	{
		if (dl->current.kind == item->kind && dl->current.edition_idx == item->edition_idx &&
			strcmp(dl->current.source, item->source) == 0)
			return 1;
		for (i = 0; i < dl->queue_count; i++)
		{
			if (dl->queue[i].kind == item->kind && dl->queue[i].edition_idx == item->edition_idx &&
				strcmp(dl->queue[i].source, item->source) == 0)
				return 1;
		}
		if (dl->queue_count < FS_DL_QUEUE_CAP)
		{
			dl->queue[dl->queue_count++] = *item;
			return 1;
		}
		return 0;
	}
#ifdef _WIN32
	dl_start_item(dl, item);
	return 1;
#else
	return 0;
#endif
}

int fs_downloads_queue_edition(struct fs_downloads_state *dl, int edition_idx, int is_beta)
{
	const struct fs_edition_desc *ed = fs_editions_get(edition_idx);
	struct fs_dl_item item;
	if (!dl || !ed || (!ed->github_repo && edition_idx != FS_ED_MANTLECS))
		return 0;
	memset(&item, 0, sizeof(item));
	item.kind = FS_DL_EDITION;
	item.edition_idx = edition_idx;
	item.is_beta = is_beta ? 1 : 0;
	snprintf(item.id, sizeof(item.id), "%s", ed->slug);
	snprintf(item.title, sizeof(item.title), "%s", ed->title);
	return dl_enqueue(dl, &item);
}

int fs_downloads_queue_pack_verified(struct fs_downloads_state *dl, const char *pack_id, const char *title, const char *url, const char *expected_sha256)
{
	struct fs_dl_item item;
	if (!dl || !url || !url[0]) return 0;
	dl->last_pack_failed = 0;
	memset(&item, 0, sizeof(item));
	item.kind = FS_DL_PACK;
	item.edition_idx = -1;
	snprintf(item.id, sizeof(item.id), "%s", (pack_id && pack_id[0]) ? pack_id : "pack");
	snprintf(item.title, sizeof(item.title), "%s", (title && title[0]) ? title : item.id);
	snprintf(item.source, sizeof(item.source), "%s", url);
	if (expected_sha256 && strlen(expected_sha256) == 64u)
		snprintf(item.expected_sha256, sizeof(item.expected_sha256), "%s", expected_sha256);
	return dl_enqueue(dl, &item);
}

int fs_downloads_queue_pack(struct fs_downloads_state *dl, const char *pack_id, const char *title, const char *url)
{
	return fs_downloads_queue_pack_verified(dl, pack_id, title, url, NULL);
}

int fs_downloads_queue_theme(struct fs_downloads_state *dl, const char *theme_id, const char *title, const char *url, const char *expected_sha256)
{
	static const char *const k_reserved[] = {
		"halo_ce_classic", "forerunner_abyss", "unsc_autumn", "covenant_plasma", "silent_cartographer"
	};
	struct fs_dl_item item;
	size_t i;
	if (!dl || !theme_id || strlen(theme_id) < 3u || !url || !url[0] || !expected_sha256 || strlen(expected_sha256) != 64u)
		return 0;
	for (i = 0; theme_id[i]; i++)
	{
		unsigned char c = (unsigned char)theme_id[i];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			return 0;
	}
	for (i = 0; i < sizeof(k_reserved) / sizeof(k_reserved[0]); i++)
	{
		if (_stricmp(theme_id, k_reserved[i]) == 0)
			return 0;
	}
	memset(&item, 0, sizeof(item));
	item.kind = FS_DL_THEME;
	item.edition_idx = -1;
	snprintf(item.id, sizeof(item.id), "%s", theme_id);
	snprintf(item.title, sizeof(item.title), "%s", (title && title[0]) ? title : theme_id);
	snprintf(item.source, sizeof(item.source), "%s", url);
	snprintf(item.expected_sha256, sizeof(item.expected_sha256), "%s", expected_sha256);
	return dl_enqueue(dl, &item);
}

int fs_downloads_queue_faberce_theme(struct fs_downloads_state *dl, const char *theme_id, const char *title, const char *url, const char *expected_sha256)
{
	struct fs_dl_item item;
	size_t i;
	if (!dl || !theme_id || strlen(theme_id) < 3u || !url || !url[0] || !expected_sha256 || strlen(expected_sha256) != 64u)
		return 0;
	if (_stricmp(theme_id, "default") == 0)
		return 0;
	for (i = 0; theme_id[i]; i++)
	{
		unsigned char c = (unsigned char)theme_id[i];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			return 0;
	}
	memset(&item, 0, sizeof(item));
	item.kind = FS_DL_FABERCE_UI_THEME;
	item.edition_idx = -1;
	snprintf(item.id, sizeof(item.id), "%s", theme_id);
	snprintf(item.title, sizeof(item.title), "%s", (title && title[0]) ? title : theme_id);
	snprintf(item.source, sizeof(item.source), "%s", url);
	snprintf(item.expected_sha256, sizeof(item.expected_sha256), "%s", expected_sha256);
	return dl_enqueue(dl, &item);
}

int fs_downloads_queue_spv3_import(struct fs_downloads_state *dl, const char *source_path)
{
	struct fs_dl_item item;
	if (!dl || !source_path || !source_path[0]) return 0;
	memset(&item, 0, sizeof(item));
	item.kind = FS_DL_SPV3_IMPORT;
	item.edition_idx = FS_ED_SPV3;
	snprintf(item.id, sizeof(item.id), "spv3");
	snprintf(item.title, sizeof(item.title), "HALO SPV3.4 IMPORT / SYNC");
	snprintf(item.source, sizeof(item.source), "%s", source_path);
	return dl_enqueue(dl, &item);
}

int fs_downloads_queue_self_update(struct fs_downloads_state *dl)
{
	struct fs_dl_item item;
	if (!dl || !dl->hub_update_available || !dl->hub_zip_url[0] || strlen(dl->hub_zip_sha256) != 64u)
		return 0;
	memset(&item, 0, sizeof(item));
	item.kind = FS_DL_SELF_UPDATE;
	item.edition_idx = -1;
	snprintf(item.id, sizeof(item.id), "%s", dl->hub_latest_ver[0] ? dl->hub_latest_ver : "update");
	snprintf(item.title, sizeof(item.title), "FABERONLINE HUB v%s", item.id);
	snprintf(item.source, sizeof(item.source), "%s", dl->hub_zip_url);
	snprintf(item.expected_sha256, sizeof(item.expected_sha256), "%s", dl->hub_zip_sha256);
	return dl_enqueue(dl, &item);
}

void fs_downloads_check_installed_async(
	struct fs_downloads_state *dl,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	int mantle_beta)
{
#ifdef _WIN32
	struct dl_check_args *ca;
	HANDLE h;
	DWORD tid = 0;
	int i;
	if (!dl || dl->checking_updates) return;
	if (dl->check_thread)
	{
		WaitForSingleObject((HANDLE)dl->check_thread, 0);
		CloseHandle((HANDLE)dl->check_thread);
		dl->check_thread = NULL;
	}
	ca = (struct dl_check_args *)calloc(1, sizeof(*ca));
	if (!ca) return;
	ca->dl = dl;
	ca->mantle_beta = mantle_beta ? 1 : 0;
	snprintf(ca->suite_root, sizeof(ca->suite_root), "%s", dl->suite_root);
	snprintf(ca->api_base_url, sizeof(ca->api_base_url), "%s",
		dl->cfg_copy.api_base_url[0] ? dl->cfg_copy.api_base_url : "https://halostats.cc");
	snprintf(ca->update_channel, sizeof(ca->update_channel), "%s",
		(_stricmp(dl->cfg_copy.update_channel, "testing") == 0) ? "testing" : "stable");
	for (i = 0; i < FS_EDITION_COUNT; i++)
		ca->rt[i] = rt[i];
	dl->checking_updates = 1;
	dl->check_finished = 0;
	h = CreateThread(NULL, 0, dl_check_proc, ca, 0, &tid);
	if (!h)
	{
		dl->checking_updates = 0;
		free(ca);
		return;
	}
	dl->check_thread = (void *)h;
#else
	(void)dl; (void)rt; (void)mantle_beta;
#endif
}

int fs_downloads_tick(
	struct fs_downloads_state *dl,
	const struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	int *out_need_refresh,
	char *out_toast,
	size_t toast_sz)
{
	int changed = 0;
	if (out_need_refresh) *out_need_refresh = 0;
	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!dl) return 0;

	if (cfg) dl->cfg_copy = *cfg;

#ifdef _WIN32
	{
		DWORD now = GetTickCount();
		unsigned long long cur_bytes = 0ULL;
		int cur_kind = 0, is_active = 0;
		int chk_fin = 0, job_fin = 0, job_ok = 0;
		struct fs_dl_item fin_item;
		char res_msg[192] = "";
		char chk_sum[160] = "";
		int upd_flags[FS_EDITION_COUNT];
		char upd_latest[FS_EDITION_COUNT][64];
		int chk_hub_upd = 0;
		char chk_hub_ver[32] = "";
		char chk_hub_tag[32] = "";
		char chk_hub_url[512] = "";
		char chk_hub_sha[68] = "";
		char chk_spv3_url[512] = "";
		int i;

		if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
		is_active = dl->active;
		cur_bytes = dl->bytes_done;
		cur_kind = dl->current.kind;
		if (dl->check_finished)
		{
			chk_fin = 1;
			dl->check_finished = 0;
			snprintf(chk_sum, sizeof(chk_sum), "%s", dl->last_check_summary);
			for (i = 0; i < FS_EDITION_COUNT; i++)
			{
				upd_flags[i] = dl->check_has_upd[i];
				snprintf(upd_latest[i], sizeof(upd_latest[i]), "%s", dl->check_latest[i]);
			}
			chk_hub_upd = dl->check_hub_upd;
			snprintf(chk_hub_ver, sizeof(chk_hub_ver), "%s", dl->check_hub_ver);
			snprintf(chk_hub_tag, sizeof(chk_hub_tag), "%s", dl->check_hub_tag);
			snprintf(chk_hub_url, sizeof(chk_hub_url), "%s", dl->check_hub_url);
			snprintf(chk_hub_sha, sizeof(chk_hub_sha), "%s", dl->check_hub_sha);
			snprintf(chk_spv3_url, sizeof(chk_spv3_url), "%s", dl->check_spv3_url);
		}
		if (dl->job_finished)
		{
			job_fin = 1;
			job_ok = dl->job_ok;
			fin_item = dl->current;
			snprintf(res_msg, sizeof(res_msg), "%s", dl->job_result);
			dl->job_finished = 0;
		}
		if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);

		if (now - dl->last_sample_ms >= 900UL)
		{
			double dt = (double)(now - dl->last_sample_ms) / 1000.0;
			unsigned long long net_delta = 0ULL, disk_delta = 0ULL;
			float n_mbps = 0.0f, d_mbps = 0.0f;
			if (dt < 0.2) dt = 0.2;
			if (is_active && cur_bytes >= dl->last_sample_bytes)
			{
				unsigned long long d = cur_bytes - dl->last_sample_bytes;
				if (cur_kind == FS_DL_SPV3_IMPORT)
					disk_delta = d;
				else
				{
					net_delta = d;
					disk_delta = d;
					dl->total_bytes_downloaded += d;
				}
			}
			dl->last_sample_bytes = is_active ? cur_bytes : 0ULL;
			dl->last_sample_ms = now;

			n_mbps = (float)(((double)net_delta / (1024.0 * 1024.0)) / dt);
			d_mbps = (float)(((double)disk_delta / (1024.0 * 1024.0)) / dt);
			dl->cur_net_mbps = n_mbps;
			dl->cur_disk_mbps = d_mbps;
			if (n_mbps > dl->peak_net_mbps) dl->peak_net_mbps = n_mbps;
			for (i = 0; i + 1 < FS_DL_HIST_SAMPLES; i++)
			{
				dl->net_mbps[i] = dl->net_mbps[i + 1];
				dl->disk_mbps[i] = dl->disk_mbps[i + 1];
			}
			dl->net_mbps[FS_DL_HIST_SAMPLES - 1] = n_mbps;
			dl->disk_mbps[FS_DL_HIST_SAMPLES - 1] = d_mbps;
		}

		if (chk_fin)
		{
			int count_u = 0;
			dl->hub_update_available = chk_hub_upd ? 1 : 0;
			snprintf(dl->hub_latest_ver, sizeof(dl->hub_latest_ver), "%s", chk_hub_ver);
			snprintf(dl->hub_release_tag, sizeof(dl->hub_release_tag), "%s", chk_hub_tag);
			snprintf(dl->hub_zip_url, sizeof(dl->hub_zip_url), "%s", chk_hub_url);
			snprintf(dl->hub_zip_sha256, sizeof(dl->hub_zip_sha256), "%s", chk_hub_sha);
			if (chk_spv3_url[0])
				snprintf(dl->spv3_download_url, sizeof(dl->spv3_download_url), "%s", chk_spv3_url);
			if (dl->hub_update_available) count_u++;
			for (i = 0; i < FS_EDITION_COUNT; i++)
			{
				if (upd_latest[i][0])
					snprintf(rt[i].latest_version, sizeof(rt[i].latest_version), "%s", upd_latest[i]);
				rt[i].update_available = (rt[i].installed && upd_flags[i]) ? 1 : 0;
				if (rt[i].update_available) count_u++;
			}
			fs_editions_refresh_status(dl->suite_root, cfg, rt);
			if (out_need_refresh) *out_need_refresh = 1;
			if (count_u > 0 && out_toast && toast_sz > 0)
				snprintf(out_toast, toast_sz, "%s", chk_sum);
			changed = 1;
		}

		if (job_fin)
		{
			struct fs_dl_history_item hist;
			memset(&hist, 0, sizeof(hist));
			hist.kind = fin_item.kind;
			hist.edition_idx = fin_item.edition_idx;
			hist.ok = job_ok;
			snprintf(hist.title, sizeof(hist.title), "%s", fin_item.title);
			snprintf(hist.result, sizeof(hist.result), "%s", res_msg);
			for (i = (dl->completed_count < FS_DL_HIST_CAP ? dl->completed_count : FS_DL_HIST_CAP - 1); i > 0; i--)
				dl->completed[i] = dl->completed[i - 1];
			dl->completed[0] = hist;
			if (dl->completed_count < FS_DL_HIST_CAP) dl->completed_count++;

			if (job_ok && fin_item.kind == FS_DL_EDITION && fin_item.edition_idx >= 0 && fin_item.edition_idx < FS_EDITION_COUNT)
				rt[fin_item.edition_idx].update_available = 0;
			if (job_ok && fin_item.kind == FS_DL_SELF_UPDATE)
			{
				dl->hub_update_available = 0;
				dl->hub_restart_pending = 1;
			}
			dl->last_job_kind = fin_item.kind;
			dl->last_job_ok = job_ok;
			if (fin_item.kind == FS_DL_PACK && !job_ok)
				dl->last_pack_failed = 1;
			if (job_ok && fin_item.kind == FS_DL_THEME)
				dl->theme_installed_flag = 1;

			fs_editions_refresh_status(dl->suite_root, cfg, rt);
			if (out_need_refresh) *out_need_refresh = 1;
			if (out_toast && toast_sz > 0)
				snprintf(out_toast, toast_sz, "%s", res_msg);
			changed = 1;

			if (dl->queue_count > 0)
			{
				struct fs_dl_item nxt = dl->queue[0];
				for (i = 0; i + 1 < dl->queue_count; i++)
					dl->queue[i] = dl->queue[i + 1];
				dl->queue_count--;
				dl_start_item(dl, &nxt);
			}
		}
	}
#else
	(void)rt;
#endif
	return changed;
}

void fs_downloads_active_summary(
	const struct fs_downloads_state *dl,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	char *out_buf,
	size_t cap,
	int *out_badge_count)
{
	int upd_cnt = 0, i, badge = 0;
	if (dl && dl->hub_update_available)
		upd_cnt++;
	if (rt)
	{
		for (i = 0; i < FS_EDITION_COUNT; i++)
		{
			if (rt[i].installed && rt[i].update_available)
				upd_cnt++;
		}
	}
	if (dl && dl->active)
		badge = 1 + dl->queue_count + upd_cnt;
	else
		badge = (dl ? dl->queue_count : 0) + upd_cnt;
	if (out_badge_count) *out_badge_count = badge;
	if (!out_buf || cap == 0) return;

	if (dl && dl->active)
	{
		if (dl->pause_flag)
			snprintf(out_buf, cap, "PAUSED: %s", dl->current.title);
		else if (dl->fraction >= 0.0f)
			snprintf(out_buf, cap, "DL: %s (%.0f%%)", dl->current.title, (double)(dl->fraction * 100.0f));
		else
			snprintf(out_buf, cap, "DL: %s", dl->current.title);
	}
	else if (upd_cnt > 0)
	{
		snprintf(out_buf, cap, "DOWNLOADS (%d UPD)", upd_cnt);
	}
	else
	{
		out_buf[0] = '\0';
	}
}

int fs_downloads_has_pending_work(const struct fs_downloads_state *dl)
{
	int pending = 0;
	if (!dl)
		return 0;
#ifdef _WIN32
	if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
	pending = (dl->active || dl->queue_count > 0) ? 1 : 0;
	if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);
#else
	pending = (dl->active || dl->queue_count > 0) ? 1 : 0;
#endif
	return pending;
}

void fs_downloads_render(
	struct fs_art_ctx *art,
	struct fs_downloads_state *dl,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_config *cfg,
	float x, float y, float w, float h,
	float mx, float my)
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	struct fs_dl_layout L;
	char buf_tot[32], line[192];
	int i, upd_count = 0, spv3_ready = 0;
	int is_act = 0, is_paused = 0;
	float cur_frac = -1.0f;
	unsigned long long b_done = 0ULL, b_tot = 0ULL;
	char act_title[96] = "", act_stage[96] = "", act_file[160] = "";

	(void)cfg;
	if (!art || !dl) return;
	compute_dl_layout(x, y, w, h, &L);

	if (rt)
	{
		for (i = 0; i < FS_EDITION_COUNT; i++)
		{
			if (rt[i].installed && rt[i].update_available)
				upd_count++;
		}
		spv3_ready = rt[FS_ED_SPV3].data_ready ? 1 : 0;
	}

#ifdef _WIN32
	if (dl->lock) EnterCriticalSection((CRITICAL_SECTION *)dl->lock);
	is_act = dl->active;
	is_paused = dl->pause_flag ? 1 : 0;
	cur_frac = dl->fraction;
	b_done = dl->bytes_done;
	b_tot = dl->bytes_total;
	snprintf(act_title, sizeof(act_title), "%s", dl->current.title);
	snprintf(act_stage, sizeof(act_stage), "%s", dl->stage);
	snprintf(act_file, sizeof(act_file), "%s", dl->current_file);
	if (dl->lock) LeaveCriticalSection((CRITICAL_SECTION *)dl->lock);
#endif

	/* 1. Top Steam-Style Telemetry Banner */
	fs_art_draw_ce_panel(art, L.ban_x, L.ban_y, L.ban_w, L.ban_h, 11.0f * L.s, 238, 1, 1);
	{
		float gx = L.ban_x + floorf(410.0f * L.s);
		float gy = L.ban_y + floorf(12.0f * L.s);
		float gw = L.ban_w - floorf(426.0f * L.s);
		float gh = L.ban_h - floorf(24.0f * L.s);
		float max_v = 8.0f;
		float bw;

		dl_fmt_bytes(dl->total_bytes_downloaded, buf_tot, sizeof(buf_tot));
		snprintf(line, sizeof(line), "CURRENT: %.1f MB/s   |   PEAK: %.1f MB/s   |   TOTAL: %s",
			(double)dl->cur_net_mbps, (double)dl->peak_net_mbps, buf_tot);
		fs_art_draw_text(art, FS_FONT_BOLD, line,
			L.ban_x + 14.0f * L.s, L.ban_y + 14.0f * L.s, dl_px(13.0f, L.s),
			T->sec_r, T->sec_g, T->sec_b, 255, floorf(386.0f * L.s));
		snprintf(line, sizeof(line), "DISK WRITE: %.1f MB/s   |   %s",
			(double)dl->cur_disk_mbps,
			dl->checking_updates ? "Checking installed external releases..." :
			(dl->last_check_summary[0] ? dl->last_check_summary : "Installed external apps checked automatically."));
		fs_art_draw_text(art, FS_FONT_REGULAR, line,
			L.ban_x + 14.0f * L.s, L.ban_y + 38.0f * L.s, dl_px(11.5f, L.s),
			T->mut_r, T->mut_g, T->mut_b, 255, floorf(386.0f * L.s));

		fs_art_pill_button(art, L.btn_chk_x, L.btn_chk_y, L.btn_chk_w, L.btn_chk_h,
			dl->checking_updates ? "CHECKING..." : "CHECK INSTALLED UPDATES",
			dl_pt_in(mx, my, L.btn_chk_x, L.btn_chk_y, L.btn_chk_w, L.btn_chk_h), 0,
			56, 189, 248, dl_px(10.5f, L.s));
		snprintf(line, sizeof(line), upd_count > 0 ? "UPDATE ALL (%d)" : "NO UPDATES", upd_count);
		fs_art_pill_button(art, L.btn_all_x, L.btn_all_y, L.btn_all_w, L.btn_all_h, line,
			dl_pt_in(mx, my, L.btn_all_x, L.btn_all_y, L.btn_all_w, L.btn_all_h), upd_count > 0,
			52, 211, 153, dl_px(10.5f, L.s));

		if (gw > 80.0f)
		{
			fs_art_draw_rounded_box(art, gx, gy, gw, gh, 7.0f * L.s, T->surf_r, T->surf_g, T->surf_b, 225);
			fs_art_draw_rounded_outline(art, gx, gy, gw, gh, 7.0f * L.s, T->border_r, T->border_g, T->border_b, 170);
			for (i = 0; i < FS_DL_HIST_SAMPLES; i++)
			{
				if (dl->net_mbps[i] > max_v) max_v = dl->net_mbps[i];
				if (dl->disk_mbps[i] > max_v) max_v = dl->disk_mbps[i];
			}
			bw = (gw - 12.0f * L.s) / (float)FS_DL_HIST_SAMPLES;
			for (i = 0; i < FS_DL_HIST_SAMPLES; i++)
			{
				float bx = gx + 6.0f * L.s + (float)i * bw;
				float nh = ((gh - 12.0f * L.s) * (dl->net_mbps[i] / max_v));
				float dh = ((gh - 12.0f * L.s) * (dl->disk_mbps[i] / max_v));
				if (dh > 2.0f)
					fs_art_fill_rect(art->renderer, bx, gy + gh - 6.0f * L.s - dh, bw - 1.5f, dh, 52, 211, 153, 95);
				if (nh > 2.0f)
					fs_art_fill_rect(art->renderer, bx, gy + gh - 6.0f * L.s - nh, bw - 1.5f, nh, 56, 189, 248, 220);
			}
			fs_art_draw_text(art, FS_FONT_BOLD, "NET (BLUE) / DISK (GREEN)",
				gx + 8.0f * L.s, gy + 5.0f * L.s, dl_px(9.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 210, gw - 16.0f * L.s);
		}
	}

	/* 2. Active Transfer Card */
	fs_art_draw_ce_panel(art, L.act_x, L.act_y, L.act_w, L.act_h, 11.0f * L.s, 238, is_act, 1);
	if (is_act)
	{
		char b1[32], b2[32], pct[24];
		float bar_x = L.act_x + 14.0f * L.s;
		float bar_y = L.act_y + L.act_h - 30.0f * L.s;
		float bar_w = L.act_w - 28.0f * L.s;
		float bar_h = 18.0f * L.s;
		snprintf(line, sizeof(line), "%s   %s", act_title, is_paused ? "[PAUSED]" : "");
		fs_art_draw_text(art, FS_FONT_HALO, line,
			L.act_x + 14.0f * L.s, L.act_y + 11.0f * L.s, dl_px(16.0f, L.s),
			is_paused ? 245 : 56, is_paused ? 166 : 189, is_paused ? 35 : 248, 255, L.btn_pause_x - L.act_x - 24.0f * L.s);

		dl_fmt_bytes(b_done, b1, sizeof(b1));
		dl_fmt_bytes(b_tot, b2, sizeof(b2));
		if (cur_frac >= 0.0f)
			snprintf(pct, sizeof(pct), "%.0f%%", (double)(cur_frac * 100.0f));
		else
			snprintf(pct, sizeof(pct), "ACTIVE");
		if (b_tot > 0ULL)
			snprintf(line, sizeof(line), "%s   |   %s   |   %s / %s (%s)", act_stage, act_file, b1, b2, pct);
		else if (b_done > 0ULL)
			snprintf(line, sizeof(line), "%s   |   %s   |   %s", act_stage, act_file, b1);
		else
			snprintf(line, sizeof(line), "%s   |   %s", act_stage, act_file);
		fs_art_draw_text(art, FS_FONT_REGULAR, line,
			L.act_x + 14.0f * L.s, L.act_y + 39.0f * L.s, dl_px(11.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.btn_pause_x - L.act_x - 24.0f * L.s);

		fs_art_pill_button(art, L.btn_pause_x, L.btn_pause_y, L.btn_pause_w, L.btn_pause_h,
			is_paused ? "RESUME" : "PAUSE",
			dl_pt_in(mx, my, L.btn_pause_x, L.btn_pause_y, L.btn_pause_w, L.btn_pause_h), is_paused,
			245, 166, 35, dl_px(10.5f, L.s));
		fs_art_pill_button(art, L.btn_can_x, L.btn_can_y, L.btn_can_w, L.btn_can_h, "CANCEL",
			dl_pt_in(mx, my, L.btn_can_x, L.btn_can_y, L.btn_can_w, L.btn_can_h), 0,
			239, 68, 68, dl_px(10.5f, L.s));

		fs_art_draw_rounded_box(art, bar_x, bar_y, bar_w, bar_h, 6.0f * L.s, T->surf_r, T->surf_g, T->surf_b, 240);
		fs_art_draw_rounded_outline(art, bar_x, bar_y, bar_w, bar_h, 6.0f * L.s, T->border_r, T->border_g, T->border_b, 195);
		if (cur_frac >= 0.0f)
		{
			float fw = (bar_w - 6.0f * L.s) * (cur_frac > 1.0f ? 1.0f : cur_frac);
			if (fw > 6.0f)
			{
				fs_art_draw_rounded_box(art, bar_x + 3.0f * L.s, bar_y + 3.0f * L.s, fw, bar_h - 6.0f * L.s, 4.0f * L.s,
					56, 189, 248, 235);
				fs_art_draw_visor_bar(art, bar_x + 4.0f * L.s, bar_y + 4.0f * L.s, fw - 2.0f * L.s, 3.0f * L.s, 180, 235, 255, 220);
			}
		}
		else
		{
			float sw = (bar_w - 6.0f * L.s) * 0.24f;
			float span = (bar_w - 6.0f * L.s) - sw;
			float t = 0.3f;
#ifdef _WIN32
			t = (float)((GetTickCount() % 1400UL) / 1400.0);
#endif
			fs_art_draw_rounded_box(art, bar_x + 3.0f * L.s + span * t, bar_y + 3.0f * L.s, sw, bar_h - 6.0f * L.s, 4.0f * L.s, 56, 189, 248, 210);
		}
	}
	else
	{
		fs_art_draw_text(art, FS_FONT_HALO, "NO ACTIVE DOWNLOADS OR EXTRACTS",
			L.act_x + 14.0f * L.s, L.act_y + 20.0f * L.s, dl_px(17.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.act_w - 28.0f * L.s);
		snprintf(line, sizeof(line),
			"Queued: %d   |   Completed this session: %d   |   Install clients from 01 GAMES or click UPDATE below.",
			dl->queue_count, dl->completed_count);
		fs_art_draw_text(art, FS_FONT_REGULAR, line,
			L.act_x + 14.0f * L.s, L.act_y + 54.0f * L.s, dl_px(12.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, L.act_w - 28.0f * L.s);
	}

	/* 3. Bottom Left: Installed Updates / Queue / Completed List */
	fs_art_draw_ce_panel(art, L.left_x, L.left_y, L.left_w, L.left_h, 11.0f * L.s, 236, 0, 1);
	fs_art_draw_text(art, FS_FONT_BOLD, "UPDATES AVAILABLE (INSTALLED)  //  QUEUE & COMPLETED",
		L.left_x + 14.0f * L.s, L.left_y + 11.0f * L.s, dl_px(12.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.left_w - 28.0f * L.s);
	{
		float ry0 = L.left_y + 38.0f * L.s;
		float row_h = floorf(56.0f * L.s);
		float rgap = floorf(6.0f * L.s);
		int max_rows = (int)((L.left_h - 48.0f * L.s) / (row_h + rgap));
		int drawn = 0, skipped = 0;

		if (max_rows < 1) max_rows = 1;
		if (dl->hub_update_available && drawn < max_rows)
		{
			if (skipped < dl->scroll_offset) { skipped++; }
			else
			{
				float ry = ry0 + (float)drawn * (row_h + rgap);
				float bw = 136.0f * L.s;
				float bx = L.left_x + L.left_w - bw - 22.0f * L.s;
				fs_art_draw_glass_panel(art, L.left_x + 12.0f * L.s, ry, L.left_w - 24.0f * L.s, row_h, 7.0f * L.s,
					42, 34, 14, 236, 250, 204, 21, 225, 0);
				snprintf(line, sizeof(line), "FABERONLINE HUB v%s READY  (%s -> %s)",
					dl->hub_latest_ver, FABERONLINE_VERSION_STRING, dl->hub_latest_ver);
				fs_art_draw_text(art, FS_FONT_BOLD, line, L.left_x + 22.0f * L.s, ry + 11.0f * L.s, dl_px(12.0f, L.s),
					253, 224, 71, 255, L.left_w - bw - 52.0f * L.s);
				fs_art_pill_button(art, bx, ry + 7.0f * L.s, bw, row_h - 14.0f * L.s, "UPDATE & RESTART",
					dl_pt_in(mx, my, bx, ry + 7.0f * L.s, bw, row_h - 14.0f * L.s), 1,
					234, 179, 8, dl_px(10.0f, L.s));
				drawn++;
			}
		}
		for (i = 0; i < FS_EDITION_COUNT && drawn < max_rows; i++)
		{
			const struct fs_edition_desc *ed;
			float ry;
			if (!rt || !rt[i].installed || !rt[i].update_available) continue;
			if (skipped < dl->scroll_offset) { skipped++; continue; }
			ed = fs_editions_get(i);
			ry = ry0 + (float)drawn * (row_h + rgap);
			fs_art_draw_glass_panel(art, L.left_x + 12.0f * L.s, ry, L.left_w - 24.0f * L.s, row_h, 7.0f * L.s,
				T->surf_r, T->surf_g, T->surf_b, 232, 245, 166, 35, 195, 0);
			snprintf(line, sizeof(line), "%s   (%s -> %s)", ed->title, rt[i].installed_version, rt[i].latest_version);
			fs_art_draw_text(art, FS_FONT_BOLD, line, L.left_x + 22.0f * L.s, ry + 11.0f * L.s, dl_px(12.0f, L.s),
				T->txt_r, T->txt_g, T->txt_b, 255, L.left_w - 160.0f * L.s);
			fs_art_pill_button(art, L.left_x + L.left_w - 118.0f * L.s, ry + 7.0f * L.s, 96.0f * L.s, row_h - 14.0f * L.s, "UPDATE",
				dl_pt_in(mx, my, L.left_x + L.left_w - 118.0f * L.s, ry + 7.0f * L.s, 96.0f * L.s, row_h - 14.0f * L.s), 1,
				52, 211, 153, dl_px(10.5f, L.s));
			drawn++;
		}
		for (i = 0; i < dl->queue_count && drawn < max_rows; i++)
		{
			float ry;
			if (skipped < dl->scroll_offset) { skipped++; continue; }
			ry = ry0 + (float)drawn * (row_h + rgap);
			fs_art_draw_glass_panel(art, L.left_x + 12.0f * L.s, ry, L.left_w - 24.0f * L.s, row_h, 7.0f * L.s,
				T->surf_r, T->surf_g, T->surf_b, 224, 56, 189, 248, 175, 0);
			snprintf(line, sizeof(line), "QUEUED #%d: %s", i + 1, dl->queue[i].title);
			fs_art_draw_text(art, FS_FONT_BOLD, line, L.left_x + 22.0f * L.s, ry + 11.0f * L.s, dl_px(12.0f, L.s),
				T->txt_r, T->txt_g, T->txt_b, 255, L.left_w - 160.0f * L.s);
			fs_art_pill_button(art, L.left_x + L.left_w - 118.0f * L.s, ry + 7.0f * L.s, 96.0f * L.s, row_h - 14.0f * L.s, "REMOVE",
				dl_pt_in(mx, my, L.left_x + L.left_w - 118.0f * L.s, ry + 7.0f * L.s, 96.0f * L.s, row_h - 14.0f * L.s), 0,
				239, 68, 68, dl_px(10.0f, L.s));
			drawn++;
		}
		for (i = 0; i < dl->completed_count && drawn < max_rows; i++)
		{
			const struct fs_dl_history_item *hi = &dl->completed[i];
			float ry;
			if (skipped < dl->scroll_offset) { skipped++; continue; }
			ry = ry0 + (float)drawn * (row_h + rgap);
			fs_art_draw_glass_panel(art, L.left_x + 12.0f * L.s, ry, L.left_w - 24.0f * L.s, row_h, 7.0f * L.s,
				T->panel_r, T->panel_g, T->panel_b, 220, hi->ok ? 34 : 239, hi->ok ? 197 : 68, hi->ok ? 94 : 68, 165, 0);
			fs_art_draw_text(art, FS_FONT_BOLD, hi->title, L.left_x + 22.0f * L.s, ry + 5.0f * L.s, dl_px(11.5f, L.s),
				hi->ok ? 52 : 248, hi->ok ? 211 : 113, hi->ok ? 153 : 113, 255, L.left_w - 48.0f * L.s);
			fs_art_draw_text(art, FS_FONT_REGULAR, hi->result, L.left_x + 22.0f * L.s, ry + 22.0f * L.s, dl_px(10.5f, L.s),
				T->mut_r, T->mut_g, T->mut_b, 255, L.left_w - 48.0f * L.s);
			drawn++;
		}
		if (drawn == 0)
		{
			fs_art_draw_text(art, FS_FONT_REGULAR, "No pending updates for currently installed external apps.",
				L.left_x + 16.0f * L.s, ry0 + 12.0f * L.s, dl_px(12.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, L.left_w - 32.0f * L.s);
		}
	}

	/* 4. Bottom Right: HALO SPV3.4 Acquisition & Delta Sync Importer Card */
	fs_art_draw_ce_panel(art, L.spv_x, L.spv_y, L.spv_w, L.spv_h, 11.0f * L.s, 238, 1, 1);
	fs_art_draw_text(art, FS_FONT_HALO, "HALO SPV3.4",
		L.spv_x + 14.0f * L.s, L.spv_y + 12.0f * L.s, dl_px(18.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.spv_w - 140.0f * L.s);
	fs_art_draw_pill(art, L.spv_x + L.spv_w - 122.0f * L.s, L.spv_y + 12.0f * L.s, 108.0f * L.s, 22.0f * L.s,
		spv3_ready ? "MAPS READY" : "NEEDS SPV3.4",
		T->panel_r, T->panel_g, T->panel_b, 235,
		spv3_ready ? 34 : 245, spv3_ready ? 197 : 166, spv3_ready ? 94 : 35, 220,
		spv3_ready ? 52 : 245, spv3_ready ? 211 : 166, spv3_ready ? 153 : 35, 1, dl_px(10.0f, L.s));
	fs_art_draw_text(art, FS_FONT_REGULAR,
		"Runs inside lean FaberCore.exe (--mode spv3).",
		L.spv_x + 14.0f * L.s, L.spv_y + 44.0f * L.s, dl_px(11.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.spv_w - 28.0f * L.s);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		"Download from MediaFire or import/sync updates:",
		L.spv_x + 14.0f * L.s, L.spv_y + 62.0f * L.s, dl_px(11.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, L.spv_w - 28.0f * L.s);

	fs_art_button(art, L.spv_b1_x, L.spv_b1_y, L.spv_b_w, L.spv_b_h, "GET SPV3.4 (MEDIAFIRE)",
		dl_pt_in(mx, my, L.spv_b1_x, L.spv_b1_y, L.spv_b_w, L.spv_b_h), 1,
		56, 189, 248, dl_px(11.5f, L.s));
	fs_art_pill_button(art, L.spv_b2_x, L.spv_b2_y, L.spv_b_w, L.spv_b_h, "IMPORT SPV3.4 (.ZIP / .EXE)",
		dl_pt_in(mx, my, L.spv_b2_x, L.spv_b2_y, L.spv_b_w, L.spv_b_h), 0,
		52, 211, 153, dl_px(11.0f, L.s));
	fs_art_pill_button(art, L.spv_b3_x, L.spv_b3_y, L.spv_b_w, L.spv_b_h, "SYNC / IMPORT SPV3.4 FOLDER",
		dl_pt_in(mx, my, L.spv_b3_x, L.spv_b3_y, L.spv_b_w, L.spv_b_h), 0,
		245, 166, 35, dl_px(10.5f, L.s));
}

int fs_downloads_handle_click(
	struct fs_downloads_state *dl,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	const struct fs_config *cfg,
	float mx, float my,
	float x, float y, float w, float h,
	char *out_toast,
	size_t toast_sz)
{
	struct fs_dl_layout L;
	int i, drawn = 0, skipped = 0, max_rows;
	float ry0, row_h, rgap;

	if (out_toast && toast_sz > 0) out_toast[0] = '\0';
	if (!dl) return 0;
	compute_dl_layout(x, y, w, h, &L);

	if (dl_pt_in(mx, my, L.btn_chk_x, L.btn_chk_y, L.btn_chk_w, L.btn_chk_h))
	{
		int is_beta = (cfg && _stricmp(cfg->mantlecs_channel, "beta") == 0);
		fs_downloads_check_installed_async(dl, rt, is_beta);
		if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Checking installed external releases on GitHub...");
		return 1;
	}
	if (dl_pt_in(mx, my, L.btn_all_x, L.btn_all_y, L.btn_all_w, L.btn_all_h))
	{
		int queued = 0;
		int is_beta = (cfg && _stricmp(cfg->mantlecs_channel, "beta") == 0);
		if (dl->hub_update_available && fs_downloads_queue_self_update(dl))
			queued++;
		for (i = 0; i < FS_EDITION_COUNT; i++)
		{
			if (rt && rt[i].installed && rt[i].update_available)
			{
				if (fs_downloads_queue_edition(dl, i, (i == FS_ED_MANTLECS) ? is_beta : 0))
					queued++;
			}
		}
		if (out_toast && toast_sz > 0)
			snprintf(out_toast, toast_sz, queued > 0 ? "Queued %d update(s)." : "No installed updates pending.", queued);
		return 1;
	}

	if (dl->active && dl_pt_in(mx, my, L.btn_pause_x, L.btn_pause_y, L.btn_pause_w, L.btn_pause_h))
	{
#ifdef _WIN32
		long cur = dl->pause_flag;
		InterlockedExchange(&dl->pause_flag, cur ? 0 : 1);
		if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, cur ? "Resumed download." : "Paused download.");
#endif
		return 1;
	}
	if (dl->active && dl_pt_in(mx, my, L.btn_can_x, L.btn_can_y, L.btn_can_w, L.btn_can_h))
	{
#ifdef _WIN32
		InterlockedExchange(&dl->pause_flag, 0);
		InterlockedExchange(&dl->cancel_flag, 1);
		if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Cancelling current download...");
#endif
		return 1;
	}

	/* SPV3.4 card buttons */
	if (dl_pt_in(mx, my, L.spv_b1_x, L.spv_b1_y, L.spv_b_w, L.spv_b_h))
	{
#ifdef _WIN32
		const char *open_url = dl->spv3_download_url[0] ? dl->spv3_download_url : FS_SPV34_DOWNLOAD_URL;
		if (_strnicmp(open_url, "https://", 8) == 0)
			ShellExecuteA(NULL, "open", open_url, NULL, NULL, SW_SHOWNORMAL);
#endif
		if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Opened SPV3.4 MediaFire download folder.");
		return 1;
	}
	if (dl_pt_in(mx, my, L.spv_b2_x, L.spv_b2_y, L.spv_b_w, L.spv_b_h))
	{
		char picked[600];
		if (fs_pick_file_dialog("SPV3.4 Archive or Installer (*.zip;*.exe)\0*.zip;*.exe\0All Files (*.*)\0*.*\0",
			"Select Halo SPV3.4 .ZIP or Installer .EXE", picked, sizeof(picked)))
		{
			size_t ln = strlen(picked);
			if (ln >= 4 && _stricmp(picked + ln - 4, ".exe") == 0)
			{
#ifdef _WIN32
				ShellExecuteA(NULL, "open", picked, NULL, NULL, SW_SHOWNORMAL);
#endif
				if (out_toast && toast_sz > 0)
					snprintf(out_toast, toast_sz, "Launched SPV3 installer — once extracted, click SYNC / IMPORT SPV3.4 FOLDER.");
			}
			else
			{
				fs_downloads_queue_spv3_import(dl, picked);
				if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Queued SPV3.4 .ZIP extraction to GAME MAPS\\spv34_maps\\.");
			}
		}
		return 1;
	}
	if (dl_pt_in(mx, my, L.spv_b3_x, L.spv_b3_y, L.spv_b_w, L.spv_b_h))
	{
		char picked[600];
		if (fs_pick_folder_dialog("Select SPV3.4 Folder (full install, maps/, or downloaded update files)", picked, sizeof(picked)))
		{
			fs_downloads_queue_spv3_import(dl, picked);
			if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Queued SPV3.4 folder delta sync into GAME MAPS\\spv34_maps\\.");
		}
		return 1;
	}

	/* Left list clicks */
	ry0 = L.left_y + 38.0f * L.s;
	row_h = floorf(56.0f * L.s);
	rgap = floorf(6.0f * L.s);
	max_rows = (int)((L.left_h - 48.0f * L.s) / (row_h + rgap));
	if (max_rows < 1) max_rows = 1;

	if (dl->hub_update_available && drawn < max_rows)
	{
		if (skipped < dl->scroll_offset) { skipped++; }
		else
		{
			float ry = ry0 + (float)drawn * (row_h + rgap);
			float bw = 136.0f * L.s;
			float bx = L.left_x + L.left_w - bw - 22.0f * L.s;
			if (dl_pt_in(mx, my, bx, ry + 7.0f * L.s, bw, row_h - 14.0f * L.s))
			{
				if (fs_downloads_queue_self_update(dl))
				{
					if (out_toast && toast_sz > 0)
						snprintf(out_toast, toast_sz, "Queued FaberOnline Hub v%s self-update.", dl->hub_latest_ver);
				}
				return 1;
			}
			drawn++;
		}
	}

	for (i = 0; i < FS_EDITION_COUNT && drawn < max_rows; i++)
	{
		float ry;
		if (!rt || !rt[i].installed || !rt[i].update_available) continue;
		if (skipped < dl->scroll_offset) { skipped++; continue; }
		ry = ry0 + (float)drawn * (row_h + rgap);
		if (dl_pt_in(mx, my, L.left_x + L.left_w - 118.0f * L.s, ry + 7.0f * L.s, 96.0f * L.s, row_h - 14.0f * L.s))
		{
			int is_beta = (cfg && _stricmp(cfg->mantlecs_channel, "beta") == 0);
			fs_downloads_queue_edition(dl, i, (i == FS_ED_MANTLECS) ? is_beta : 0);
			if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Queued %s update.", fs_editions_get(i)->title);
			return 1;
		}
		drawn++;
	}
	for (i = 0; i < dl->queue_count && drawn < max_rows; i++)
	{
		float ry;
		if (skipped < dl->scroll_offset) { skipped++; continue; }
		ry = ry0 + (float)drawn * (row_h + rgap);
		if (dl_pt_in(mx, my, L.left_x + L.left_w - 118.0f * L.s, ry + 7.0f * L.s, 96.0f * L.s, row_h - 14.0f * L.s))
		{
			int k;
			for (k = i; k + 1 < dl->queue_count; k++)
				dl->queue[k] = dl->queue[k + 1];
			dl->queue_count--;
			if (out_toast && toast_sz > 0) snprintf(out_toast, toast_sz, "Removed item from queue.");
			return 1;
		}
		drawn++;
	}

	return 0;
}

void fs_downloads_handle_wheel(struct fs_downloads_state *dl, int delta_y)
{
	if (!dl) return;
	dl->scroll_offset -= delta_y;
	if (dl->scroll_offset < 0) dl->scroll_offset = 0;
}
