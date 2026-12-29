#include "fs_setup.h"
#include "fs_audio.h"
#include "fs_faberlive.h"
#include "fs_hub_chrome.h"
#include "fs_importers.h"
#include "fs_updater.h"
#include "fs_voice.h"
#include "shared_forge_packs.h"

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

static int count_maps_in_dir(const char *dir)
{
	int count = 0;
#ifdef _WIN32
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	snprintf(pat, sizeof(pat), "%s\\*.map", dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) count++;
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	snprintf(pat, sizeof(pat), "%s\\*.yelo", dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) count++;
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
#else
	(void)dir;
#endif
	return count;
}

static void resolve_maps_dir(const char *suite_root, const struct fs_config *cfg, char *out, size_t cap)
{
	const char *m = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS";
	if ((m[0] && m[1] == ':') || m[0] == '\\' || m[0] == '/')
		snprintf(out, cap, "%s", m);
	else
		snprintf(out, cap, "%s\\%s", suite_root, m);
#ifdef _WIN32
	{
		static const char *const k_kids[] = {
			"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps",
			"spv34_maps", "spv3_maps", "halo2_xbox", "halo3_xbox360",
			"halo3_odst_xbox360", "halo_reach_xbox360", NULL
		};
		char parent[640], *sl, *sl2;
		size_t n = strlen(out);
		int i, hit = 0;
		while (n > 3 && (out[n - 1] == '\\' || out[n - 1] == '/'))
			out[--n] = '\0';
		snprintf(parent, sizeof(parent), "%s", out);
		sl = strrchr(parent, '\\');
		sl2 = strrchr(parent, '/');
		if (sl2 && (!sl || sl2 > sl)) sl = sl2;
		if (sl && sl != parent && !(sl == parent + 2 && parent[1] == ':'))
		{
			for (i = 0; k_kids[i]; i++)
				if (_stricmp(sl + 1, k_kids[i]) == 0) { hit = 1; break; }
			if (hit)
			{
				*sl = '\0';
				if (GetFileAttributesA(parent) != INVALID_FILE_ATTRIBUTES)
					snprintf(out, cap, "%s", parent);
			}
		}
	}
#endif
}

static void format_bytes_human(unsigned long long bytes, char *out, size_t cap)
{
	if (bytes >= 1073741824ULL)
		snprintf(out, cap, "%.2f GB", (double)bytes / 1073741824.0);
	else if (bytes >= 1048576ULL)
		snprintf(out, cap, "%.1f MB", (double)bytes / 1048576.0);
	else if (bytes >= 1024ULL)
		snprintf(out, cap, "%llu KB", (unsigned long long)(bytes / 1024ULL));
	else
		snprintf(out, cap, "%llu B", (unsigned long long)bytes);
}

void fs_setup_init(struct fs_setup_state *st)
{
	if (!st) return;
#ifdef _WIN32
	if (!st->job_lock)
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		if (cs)
		{
			InitializeCriticalSection(cs);
			st->job_lock = cs;
		}
	}
#endif
}

void fs_setup_shutdown(struct fs_setup_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->job_cancel, 1);
	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, 5000);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}
	if (st->job_lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)st->job_lock);
		free(st->job_lock);
		st->job_lock = NULL;
	}
#endif
	st->job_active = 0;
	st->job_finished = 0;
}

int fs_setup_is_busy(const struct fs_setup_state *st)
{
	int active = 0;
	if (!st) return 0;
#ifdef _WIN32
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	active = st->job_active ? 1 : 0;
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
#else
	active = st->job_active ? 1 : 0;
#endif
	return active;
}

void fs_setup_cancel_job(struct fs_setup_state *st)
{
	if (!st) return;
#ifdef _WIN32
	InterlockedExchange(&st->job_cancel, 1);
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	snprintf(st->job_stage, sizeof(st->job_stage), "Cancelling operation...");
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
#endif
}

#ifdef _WIN32
struct fs_setup_worker_args
{
	struct fs_setup_state *st;
	int kind;
	int edition_idx;
	char source_path[600];
	char suite_root[600];
	struct fs_config cfg;
	struct fs_edition_runtime rt_item;
};

static void setup_worker_progress_cb(const struct fs_import_progress *prog, void *user)
{
	struct fs_setup_state *st = (struct fs_setup_state *)user;
	if (!st || !prog) return;
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	if (prog->stage[0]) snprintf(st->job_stage, sizeof(st->job_stage), "%s", prog->stage);
	if (prog->current_file[0]) snprintf(st->job_file, sizeof(st->job_file), "%s", prog->current_file);
	st->job_files_done = prog->files_done;
	st->job_files_total = prog->files_total;
	st->job_bytes_done = prog->bytes_done;
	st->job_bytes_total = prog->bytes_total;
	st->job_fraction = prog->fraction;
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
}

static DWORD WINAPI setup_worker_proc(LPVOID param)
{
	struct fs_setup_worker_args *args = (struct fs_setup_worker_args *)param;
	struct fs_setup_state *st = args->st;
	char msg[256] = "";
	int ok = 0;

	switch (args->kind)
	{
	case FS_JOB_XBOX_FOLDER:
		ok = fs_import_xbox_maps_folder_ex(args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_XBOX_ISO:
		ok = fs_import_xbox_iso_ex(args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_SPV3:
		ok = fs_import_spv3_ex(args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_STUBBS:
		ok = fs_import_stubbs_folder_ex(args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_STUBBS_ISO:
		ok = fs_import_stubbs_iso_ex(args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_EXT_ZIP:
	{
		char err[200] = "";
		const struct fs_edition_desc *ed = fs_editions_get(args->edition_idx);
		ok = fs_zip_validate_and_install_edition_ex(args->edition_idx, args->source_path, args->suite_root,
			"local-zip", setup_worker_progress_cb, st, &st->job_cancel, err, sizeof(err));
		if (ok)
			snprintf(msg, sizeof(msg), "Installed %s cleanly from ZIP.", ed ? ed->title : "client");
		else
			snprintf(msg, sizeof(msg), "%s install failed: %s", ed ? ed->title : "Client", err);
		break;
	}
	case FS_JOB_EXT_DOWNLOAD:
		ok = fs_updater_check_and_install_edition_ex(args->edition_idx, args->suite_root, 1,
			&args->rt_item, setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_EXT_CHECK:
		ok = fs_updater_check_and_install_edition_ex(args->edition_idx, args->suite_root, 0,
			&args->rt_item, setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_MANTLECS_INSTALL:
		ok = fs_updater_check_and_install_mantlecs_ex(args->suite_root,
			_stricmp(args->cfg.mantlecs_channel, "beta") == 0 ? 1 : 0,
			1, &args->rt_item, setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_MANTLECS_CHECK:
		ok = fs_updater_check_and_install_mantlecs_ex(args->suite_root,
			_stricmp(args->cfg.mantlecs_channel, "beta") == 0 ? 1 : 0,
			0, &args->rt_item, setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_H2_ISO:
		ok = fs_import_nextgen_iso_ex(FS_ED_FABERH2, args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_H3_ISO:
		ok = fs_import_nextgen_iso_ex(FS_ED_FABERH3, args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_ODST_ISO:
		ok = fs_import_nextgen_iso_ex(FS_ED_FABERODST, args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_HR_ISO:
		ok = fs_import_nextgen_iso_ex(FS_ED_FABERHR, args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	case FS_JOB_H3_ODST_DLC:
		ok = fs_import_h3_odst_dlc_ex(args->source_path, args->suite_root, &args->cfg,
			setup_worker_progress_cb, st, &st->job_cancel, msg, sizeof(msg));
		break;
	default:
		break;
	}

	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	st->job_ok = ok;
	snprintf(st->job_result_msg, sizeof(st->job_result_msg), "%s", msg);
	st->job_finished = 1;
	st->job_active = 0;
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);

	free(args);
	return 0;
}

static int start_async_job(
	struct fs_setup_state *st,
	int kind,
	int edition_idx,
	const char *title,
	const char *source_path,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime *rt_opt)
{
	struct fs_setup_worker_args *args;
	HANDLE h;
	DWORD tid = 0;

	if (!st || fs_setup_is_busy(st))
		return 0;
	fs_setup_init(st);
	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, INFINITE);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}

	args = (struct fs_setup_worker_args *)calloc(1, sizeof(*args));
	if (!args) return 0;
	args->st = st;
	args->kind = kind;
	args->edition_idx = edition_idx;
	if (source_path) snprintf(args->source_path, sizeof(args->source_path), "%s", source_path);
	if (suite_root) snprintf(args->suite_root, sizeof(args->suite_root), "%s", suite_root);
	if (cfg) args->cfg = *cfg;
	if (rt_opt) args->rt_item = *rt_opt;

	InterlockedExchange(&st->job_cancel, 0);
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	st->job_active = 1;
	st->job_finished = 0;
	st->job_ok = 0;
	st->job_kind = kind;
	st->job_edition_idx = edition_idx;
	snprintf(st->job_title, sizeof(st->job_title), "%s", title ? title : "IMPORTING CONTENT...");
	snprintf(st->job_stage, sizeof(st->job_stage), "Initializing worker...");
	st->job_file[0] = '\0';
	st->job_files_done = 0;
	st->job_files_total = 0;
	st->job_bytes_done = 0ULL;
	st->job_bytes_total = 0ULL;
	st->job_fraction = -1.0f;
	st->job_started_ms = GetTickCount();
	st->job_result_msg[0] = '\0';
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);

	h = CreateThread(NULL, 0, setup_worker_proc, args, 0, &tid);
	if (!h)
	{
		if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
		st->job_active = 0;
		if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
		free(args);
		snprintf(st->status_msg, sizeof(st->status_msg), "Failed starting background import thread.");
		st->status_ok = 0;
		return 0;
	}
	st->job_thread = (void *)h;
	return 1;
}
#endif

int fs_setup_tick(
	struct fs_setup_state *st,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	char *out_toast,
	size_t toast_sz)
{
	int finished = 0, ok = 0, kind = 0, ed_idx = -1;
	char msg[256] = "";
	if (out_toast && toast_sz) out_toast[0] = '\0';
	if (!st) return 0;

#ifdef _WIN32
	if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
	if (st->job_finished)
	{
		finished = 1;
		ok = st->job_ok;
		kind = st->job_kind;
		ed_idx = st->job_edition_idx;
		snprintf(msg, sizeof(msg), "%s", st->job_result_msg);
		st->job_finished = 0;
	}
	if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);

	if (!finished)
		return 0;

	if (st->job_thread)
	{
		WaitForSingleObject((HANDLE)st->job_thread, 2000);
		CloseHandle((HANDLE)st->job_thread);
		st->job_thread = NULL;
	}

	st->status_ok = ok;
	snprintf(st->status_msg, sizeof(st->status_msg), "%s", msg[0] ? msg : (ok ? "Operation completed." : "Operation failed."));

	if (ok && (kind == FS_JOB_EXT_ZIP || kind == FS_JOB_EXT_DOWNLOAD || kind == FS_JOB_MANTLECS_INSTALL) &&
		ed_idx >= 0 && ed_idx < FS_EDITION_COUNT && cfg)
	{
		fs_edition_set_visible(ed_idx, cfg, 1);
		fs_config_save(cfg, toml_path);
	}
	fs_setup_refresh_counts(st, suite_root, cfg);
	fs_editions_refresh_status(suite_root, cfg, rt);
	if (out_toast && toast_sz)
		snprintf(out_toast, toast_sz, "%s", st->status_msg);
	return 1;
#else
	(void)suite_root; (void)toml_path; (void)cfg; (void)rt;
	return 0;
#endif
}

void fs_setup_refresh_counts(struct fs_setup_state *st, const char *suite_root, const struct fs_config *cfg)
{
	char maps_root[600], sub[600];
	if (!st) return;
	resolve_maps_dir(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(sub, sizeof(sub), "%s\\maps", maps_root);
	st->xbox_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\custom_maps", maps_root);
	st->custom_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\mcc_maps", maps_root);
	st->mcc_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\stubbs_maps", maps_root);
	st->stubbs_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\yelo_maps", maps_root);
	st->yelo_maps_count = count_maps_in_dir(sub);
	snprintf(sub, sizeof(sub), "%s\\spv34_maps", maps_root);
	st->spv3_maps_count = count_maps_in_dir(sub);
	if (st->spv3_maps_count == 0)
	{
		snprintf(sub, sizeof(sub), "%s\\spv34_maps\\maps", maps_root);
		st->spv3_maps_count = count_maps_in_dir(sub);
	}
	if (st->spv3_maps_count == 0)
	{
		snprintf(sub, sizeof(sub), "%s\\spv3_maps", maps_root);
		st->spv3_maps_count = count_maps_in_dir(sub);
	}
	if (st->spv3_maps_count == 0)
	{
		snprintf(sub, sizeof(sub), "%s\\spv3_maps\\maps", maps_root);
		st->spv3_maps_count = count_maps_in_dir(sub);
	}
	{
		char src_buf[16], dir_buf[600];
		if (!fs_detect_steam_mcc_root(st->mcc_root_path, sizeof(st->mcc_root_path)))
			st->mcc_root_path[0] = '\0';
		if (fs_detect_steam_workshop_root(cfg, st->workshop_root_path, sizeof(st->workshop_root_path)))
		{
			st->workshop_h3_mods = fs_count_workshop_mods_for_engine(st->workshop_root_path, "Halo3");
			st->workshop_odst_mods = fs_count_workshop_mods_for_engine(st->workshop_root_path, "Halo3ODST");
		}
		else
		{
			st->workshop_root_path[0] = '\0';
			st->workshop_h3_mods = 0;
			st->workshop_odst_mods = 0;
		}
		fs_resolve_nextgen_content(FS_ED_FABERH2, suite_root, cfg, src_buf, sizeof(src_buf), dir_buf, sizeof(dir_buf), &st->h2_xbox_ready, &st->h2_mcc_ready);
		fs_resolve_nextgen_content(FS_ED_FABERH3, suite_root, cfg, src_buf, sizeof(src_buf), dir_buf, sizeof(dir_buf), &st->h3_xbox_ready, &st->h3_mcc_ready);
		fs_resolve_nextgen_content(FS_ED_FABERODST, suite_root, cfg, src_buf, sizeof(src_buf), dir_buf, sizeof(dir_buf), &st->odst_xbox_ready, &st->odst_mcc_ready);
		fs_resolve_nextgen_content(FS_ED_FABERHR, suite_root, cfg, src_buf, sizeof(src_buf), dir_buf, sizeof(dir_buf), &st->hr_xbox_ready, &st->hr_mcc_ready);
	}
	st->map_counts_valid = 1;
}

static int pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

struct fs_setup_layout
{
	float s;
	float pad;
	float inner_w;
	float col_w;
	float left_x;
	float right_x;
	float theme_y;
	float theme_h;
	float sec1_y;
	float sec1_h;
	float sec2_y;
	float sec2_h;
	float bx, bw, bw_full, bh1, bh3, by1, by2, by3, by4;
	float tx, ty, toggle_row_h;
	float row_base_y, row_step, row_h, btn_w, btn_h;
};

static int su_px(float base, float s)
{
	int v = (int)(base * 1.12f * s + 0.5f);
	int fl = fs_hub_is_big_picture_scale() ? 14 : 12;
	return v < fl ? fl : v;
}

static void compute_setup_layout(float x, float y, float w, float h, struct fs_setup_layout *L)
{
	float sx = w / 1168.0f;
	float sy = h / 610.0f;
	float s = sx < sy ? sx : sy;
	if (s < 0.85f) s = 0.85f;
	if (s > 1.85f) s = 1.85f;

	L->s = s;
	L->pad = 18.0f * s;
	L->inner_w = w - L->pad * 2.0f;
	L->col_w = (L->inner_w - 14.0f * s) * 0.5f;
	L->left_x = x + L->pad;
	L->right_x = L->left_x + L->col_w + 14.0f * s;
	L->theme_y = y + 48.0f * s;
	L->theme_h = 34.0f * s;
	L->sec1_y = L->theme_y + L->theme_h + 8.0f * s;
	L->sec1_h = h * 0.45f;
	if (L->sec1_h < 274.0f * s) L->sec1_h = 274.0f * s;
	L->sec2_y = L->sec1_y + L->sec1_h + 8.0f * s;
	L->sec2_h = h - (L->sec2_y - y) - 42.0f * s;

	L->bx = L->left_x + 14.0f * s;
	L->bw_full = L->col_w - 28.0f * s;
	L->bw = (L->bw_full - 10.0f * s) * 0.5f;
	L->bh1 = 26.0f * s;
	L->bh3 = 26.0f * s;
	L->by1 = L->sec1_y + 142.0f * s;
	L->by2 = L->by1 + 30.0f * s;
	L->by3 = L->by2 + 30.0f * s;
	L->by4 = L->by3 + 30.0f * s;

	L->tx = L->right_x + 14.0f * s;
	L->ty = L->sec1_y + 36.0f * s;
	L->toggle_row_h = (L->sec1_h - 42.0f * s) / (float)(FS_EDITION_COUNT - FS_ED_OPENFORGE);

	L->row_base_y = L->sec2_y + 38.0f * s;
	L->row_h = 54.0f * s;
	if (L->row_h > L->sec2_h - 46.0f * s) L->row_h = L->sec2_h - 46.0f * s;
	if (L->row_h < 34.0f * s) L->row_h = 34.0f * s;
	L->row_step = L->row_h + 6.0f * s;
	L->btn_w = 104.0f * s;
	L->btn_h = 26.0f * s;
}

static void compute_progress_card_rect(
	float x, float y, float w, float h, float s,
	float *out_cx, float *out_cy, float *out_cw, float *out_ch,
	float *out_cbx, float *out_cby, float *out_cbw, float *out_cbh)
{
	float cw = w - 64.0f * s;
	float max_cw = 650.0f * s;
	float ch = 242.0f * s;
	float cx, cy, cbw, cbh, cbx, cby;
	if (cw > max_cw) cw = max_cw;
	if (cw < 360.0f * s) cw = 360.0f * s;
	cx = x + (w - cw) * 0.5f;
	cy = y + (h - ch) * 0.5f;
	cbw = 176.0f * s;
	cbh = 34.0f * s;
	cbx = cx + (cw - cbw) * 0.5f;
	cby = cy + ch - 48.0f * s;

	if (out_cx) *out_cx = cx;
	if (out_cy) *out_cy = cy;
	if (out_cw) *out_cw = cw;
	if (out_ch) *out_ch = ch;
	if (out_cbx) *out_cbx = cbx;
	if (out_cby) *out_cby = cby;
	if (out_cbw) *out_cbw = cbw;
	if (out_cbh) *out_cbh = cbh;
}

int fs_setup_start_mantlecs_job(
	struct fs_setup_state *st,
	int download_and_install,
	int is_beta,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime *rt_item)
{
#ifdef _WIN32
	struct fs_config local_cfg;
	if (cfg) local_cfg = *cfg;
	else fs_config_set_defaults(&local_cfg);
	snprintf(local_cfg.mantlecs_channel, sizeof(local_cfg.mantlecs_channel), "%s", is_beta ? "beta" : "stable");
	return start_async_job(st,
		download_and_install ? FS_JOB_MANTLECS_INSTALL : FS_JOB_MANTLECS_CHECK,
		FS_ED_MANTLECS,
		download_and_install ? (is_beta ? "DOWNLOADING MANTLE CS (BETA PORTABLE)" : "DOWNLOADING MANTLE CS (STABLE PORTABLE)") : "CHECKING MANTLE CS UPDATES",
		"", suite_root, &local_cfg, rt_item);
#else
	(void)st; (void)download_and_install; (void)is_beta; (void)suite_root; (void)cfg; (void)rt_item;
	return 0;
#endif
}

int fs_setup_start_ext_job(
	struct fs_setup_state *st,
	int edition_idx,
	int download_and_install,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime *rt_item)
{
#ifdef _WIN32
	const struct fs_edition_desc *ed = fs_editions_get(edition_idx);
	char title_buf[96];
	if (edition_idx == FS_ED_MANTLECS)
		return fs_setup_start_mantlecs_job(st, download_and_install,
			(cfg && _stricmp(cfg->mantlecs_channel, "beta") == 0), suite_root, cfg, rt_item);
	snprintf(title_buf, sizeof(title_buf), "%s %s",
		download_and_install ? "DOWNLOADING" : "CHECKING UPDATES:",
		ed ? ed->title : "Client");
	return start_async_job(st,
		download_and_install ? FS_JOB_EXT_DOWNLOAD : FS_JOB_EXT_CHECK,
		edition_idx, title_buf, "", suite_root, cfg, rt_item);
#else
	(void)st; (void)edition_idx; (void)download_and_install; (void)suite_root; (void)cfg; (void)rt_item;
	return 0;
#endif
}

int fs_setup_start_ext_zip_job(
	struct fs_setup_state *st,
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg)
{
#ifdef _WIN32
	const struct fs_edition_desc *ed = fs_editions_get(edition_idx);
	char picked[600], title_buf[96];
	if (!fs_pick_file_dialog("Release Archive (*.zip)\0*.zip\0All Files (*.*)\0*.*\0", "Select External Release .ZIP", picked, sizeof(picked)))
		return 0;
	snprintf(title_buf, sizeof(title_buf), "INSTALLING %s (.ZIP)", ed ? ed->title : "CLIENT");
	return start_async_job(st, FS_JOB_EXT_ZIP, edition_idx, title_buf, picked, suite_root, cfg, NULL);
#else
	(void)st; (void)edition_idx; (void)suite_root; (void)cfg;
	return 0;
#endif
}

int fs_setup_start_import_job(
	struct fs_setup_state *st,
	int job_kind,
	const char *suite_root,
	const struct fs_config *cfg)
{
#ifdef _WIN32
	char picked[600];
	switch (job_kind)
	{
	case FS_JOB_XBOX_FOLDER:
		if (!fs_pick_folder_dialog("Select Halo Xbox maps Folder (containing ui.map or maps\\ui.map)", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_XBOX_FOLDER, -1, "IMPORTING XBOX MAPS FOLDER", picked, suite_root, cfg, NULL);
	case FS_JOB_XBOX_ISO:
		if (!fs_pick_file_dialog("Xbox ISO (*.iso)\0*.iso\0All Files (*.*)\0*.*\0", "Select Halo: Combat Evolved Xbox .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_XBOX_ISO, -1, "EXTRACTING HALO XBOX .ISO", picked, suite_root, cfg, NULL);
	case FS_JOB_SPV3:
		if (!fs_pick_file_dialog("SPV3.4 Archive (*.zip)\0*.zip\0All Files (*.*)\0*.*\0", "Select Halo SPV3.4 .ZIP Archive", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_SPV3, -1, "IMPORTING HALO SPV3.4 (.ZIP)", picked, suite_root, cfg, NULL);
	case FS_JOB_STUBBS:
		if (!fs_pick_folder_dialog("Select Stubbs PC Game Folder", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_STUBBS, -1, "IMPORTING STUBBS PC MAPS", picked, suite_root, cfg, NULL);
	case FS_JOB_STUBBS_ISO:
		if (!fs_pick_file_dialog("Stubbs PC Disc Image (*.iso)\0*.iso\0All Files (*.*)\0*.*\0", "Select Stubbs the Zombie PC .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_STUBBS_ISO, -1, "EXTRACTING STUBBS PC .ISO", picked, suite_root, cfg, NULL);
	case FS_JOB_H2_ISO:
		if (!fs_pick_file_dialog("Xbox ISO (*.iso;*.xiso)\0*.iso;*.xiso\0All Files (*.*)\0*.*\0", "Select Halo 2 Original Xbox .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_H2_ISO, FS_ED_FABERH2, "EXTRACTING HALO 2 XBOX .ISO", picked, suite_root, cfg, NULL);
	case FS_JOB_H3_ISO:
		if (!fs_pick_file_dialog("Xbox 360 ISO (*.iso;*.xiso)\0*.iso;*.xiso\0All Files (*.*)\0*.*\0", "Select Halo 3 Xbox 360 .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_H3_ISO, FS_ED_FABERH3, "EXTRACTING HALO 3 X360 .ISO", picked, suite_root, cfg, NULL);
	case FS_JOB_ODST_ISO:
		if (!fs_pick_file_dialog("Xbox 360 ISO (*.iso;*.xiso)\0*.iso;*.xiso\0All Files (*.*)\0*.*\0", "Select Halo 3: ODST Xbox 360 .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_ODST_ISO, FS_ED_FABERODST, "EXTRACTING ODST X360 .ISO", picked, suite_root, cfg, NULL);
	case FS_JOB_HR_ISO:
		if (!fs_pick_file_dialog("Xbox 360 ISO (*.iso;*.xiso)\0*.iso;*.xiso\0All Files (*.*)\0*.*\0", "Select Halo: Reach Xbox 360 .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_HR_ISO, FS_ED_FABERHR, "EXTRACTING REACH X360 .ISO", picked, suite_root, cfg, NULL);
	case FS_JOB_H3_ODST_DLC:
		if (!fs_pick_file_dialog("Xbox 360 ISO (*.iso;*.xiso)\0*.iso;*.xiso\0All Files (*.*)\0*.*\0", "Select Halo 3: ODST Disc 2 (Halo 3: Mythic) .ISO", picked, sizeof(picked))) return 0;
		return start_async_job(st, FS_JOB_H3_ODST_DLC, FS_ED_FABERH3, "EXTRACTING ODST DISC 2 DLC", picked, suite_root, cfg, NULL);
	default:
		return 0;
	}
#else
	(void)st; (void)job_kind; (void)suite_root; (void)cfg;
	return 0;
#endif
}

static int fs_setup_file_exists(const char *path)
{
	if (!path || !path[0])
		return 0;
#ifdef _WIN32
	{
		DWORD attrs = GetFileAttributesA(path);
		if (attrs == INVALID_FILE_ATTRIBUTES)
			return 0;
		return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? 0 : 1;
	}
#else
	{
		FILE *f = fopen(path, "rb");
		if (f) { fclose(f); return 1; }
		return 0;
	}
#endif
}

static int fs_setup_ensure_dir(const char *path)
{
#ifdef _WIN32
	DWORD attrs;
	if (!path || !path[0])
		return 0;
	attrs = GetFileAttributesA(path);
	if (attrs != INVALID_FILE_ATTRIBUTES)
		return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
	return CreateDirectoryA(path, NULL) ? 1 : 0;
#else
	(void)path;
	return 0;
#endif
}

int fs_setup_verify_and_repair(
	struct fs_setup_state *st,
	const char *suite_root,
	const struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT],
	char *out_summary,
	size_t cap)
{
	static const char *const k_map_subs[7] = {
		"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps", "spv34_maps", "spv3_maps"
	};
	char p[640], missing[128] = "";
	int i, created = 0, installed_dl = 0, core_ok, stubbs_ok, lite32_ok, lite64_ok;
	size_t mlen;

	if (!suite_root || !suite_root[0])
	{
		if (out_summary && cap)
			snprintf(out_summary, cap, "Verify failed: missing suite root path.");
		return 0;
	}

	snprintf(p, sizeof(p), "%s\\GAME MAPS", suite_root);
	if (fs_setup_ensure_dir(p)) created++;
	for (i = 0; i < 7; i++)
	{
		snprintf(p, sizeof(p), "%s\\GAME MAPS\\%s", suite_root, k_map_subs[i]);
		fs_setup_ensure_dir(p);
	}
	snprintf(p, sizeof(p), "%s\\Suite", suite_root);
	fs_setup_ensure_dir(p);
	snprintf(p, sizeof(p), "%s\\Suite\\SharedForge", suite_root);
	fs_setup_ensure_dir(p);
	snprintf(p, sizeof(p), "%s\\Suite\\SharedForge\\packs", suite_root);
	fs_setup_ensure_dir(p);
	snprintf(p, sizeof(p), "%s\\Suite\\FaberLive_data", suite_root);
	fs_setup_ensure_dir(p);
	snprintf(p, sizeof(p), "%s\\Suite\\OverlayThemes", suite_root);
	fs_setup_ensure_dir(p);
	snprintf(p, sizeof(p), "%s\\External", suite_root);
	fs_setup_ensure_dir(p);
	(void)created;

	snprintf(p, sizeof(p), "%s\\FaberOnlineLite.dll", suite_root);
	lite32_ok = fs_setup_file_exists(p);
	snprintf(p, sizeof(p), "%s\\Suite\\HubAssets\\FaberOnlineLite64.dll", suite_root);
	lite64_ok = fs_setup_file_exists(p);
	snprintf(p, sizeof(p), "%s\\Suite\\FaberCore\\FaberCore.exe", suite_root);
	core_ok = fs_setup_file_exists(p);
	snprintf(p, sizeof(p), "%s\\Suite\\Stubbs\\Stubbs.exe", suite_root);
	stubbs_ok = fs_setup_file_exists(p);

	if (st) fs_setup_refresh_counts(st, suite_root, cfg);
	if (rt)
	{
		fs_editions_refresh_status(suite_root, cfg, rt);
		if (rt[FS_ED_FABERCE].exe_present) installed_dl++;
		if (rt[FS_ED_OPENFORGE].exe_present) installed_dl++;
		if (rt[FS_ED_FABERH3].exe_present) installed_dl++;
		if (rt[FS_ED_FABERODST].exe_present) installed_dl++;
	}

	if (!lite32_ok) strncat(missing, "Lite32 ", sizeof(missing) - strlen(missing) - 1);
	if (!lite64_ok) strncat(missing, "Lite64 ", sizeof(missing) - strlen(missing) - 1);
	if (!core_ok) strncat(missing, "FaberCore ", sizeof(missing) - strlen(missing) - 1);
	if (!stubbs_ok) strncat(missing, "Stubbs ", sizeof(missing) - strlen(missing) - 1);
	mlen = strlen(missing);
	while (mlen > 0 && missing[mlen - 1] == ' ') missing[--mlen] = '\0';

	if (mlen == 0)
	{
		if (out_summary && cap)
			snprintf(out_summary, cap, "Verify OK: dirs intact, Lite DLLs OK, %d/4 editions installed.", installed_dl);
		if (st)
		{
			snprintf(st->status_msg, sizeof(st->status_msg), "%s", out_summary ? out_summary : "Verify OK.");
			st->status_ok = 1;
		}
		return 1;
	}
	if (out_summary && cap)
		snprintf(out_summary, cap, "Dirs repaired; missing: %s (%d/4 editions installed).", missing, installed_dl);
	if (st)
	{
		snprintf(st->status_msg, sizeof(st->status_msg), "%s", out_summary ? out_summary : "Verify found missing files.");
		st->status_ok = 0;
	}
	return 0;
}

int fs_setup_activate_health_card(
	struct fs_setup_state *st,
	int card_idx,
	int secondary_btn,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	(void)toml_path;
	if (!st || !cfg) return 0;
	switch (card_idx)
	{
	case 0:
		if (secondary_btn == 2)
		{
			char picked[600];
			if (fs_pick_folder_dialog("Select Halo: MCC Install Root or halo2\\h2_maps_win64_dx11 Folder", picked, sizeof(picked)))
			{
				snprintf(cfg->mcc_root_override, sizeof(cfg->mcc_root_override), "%s", picked);
				fs_config_save(cfg, toml_path);
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
				snprintf(st->status_msg, sizeof(st->status_msg), "MCC path set: %s (H2:%s | H3:%s | ODST:%s | Reach:%s).",
					picked,
					st->h2_mcc_ready ? "OK" : "--",
					st->h3_mcc_ready ? "OK" : "--",
					st->odst_mcc_ready ? "OK" : "--",
					st->hr_mcc_ready ? "OK" : "--");
				st->status_ok = 1;
			}
			return 1;
		}
		fs_setup_start_import_job(st, secondary_btn ? FS_JOB_XBOX_ISO : FS_JOB_XBOX_FOLDER, suite_root, cfg);
		return 1;
	case 1:
		if (secondary_btn)
		{
			char msg[256];
			fs_setup_verify_and_repair(st, suite_root, cfg, rt, msg, sizeof(msg));
			return 1;
		}
		fs_setup_refresh_counts(st, suite_root, cfg);
		fs_editions_refresh_status(suite_root, cfg, rt);
		snprintf(st->status_msg, sizeof(st->status_msg), "Refreshed all Halo edition executables & data readiness.");
		st->status_ok = 1;
		return 1;
	case 2:
		shared_forge_packs_scan(1);
		snprintf(st->status_msg, sizeof(st->status_msg), "Rescanned SharedForge packs: %d .ofpack kits found.", shared_forge_packs_count());
		st->status_ok = 1;
		return 1;
	case 3:
#ifdef _WIN32
		{
			char themes_dir[600];
			snprintf(themes_dir, sizeof(themes_dir), "%s\\Suite\\OverlayThemes", suite_root);
			CreateDirectoryA(themes_dir, NULL);
			ShellExecuteA(NULL, "open", themes_dir, NULL, NULL, SW_SHOWNORMAL);
		}
#endif
		snprintf(st->status_msg, sizeof(st->status_msg), "Opened Suite\\OverlayThemes\\ folder.");
		st->status_ok = 1;
		return 1;
	case 4:
		fs_setup_start_import_job(st, secondary_btn ? FS_JOB_STUBBS_ISO : FS_JOB_SPV3, suite_root, cfg);
		return 1;
	case 5:
		return 2; /* Open + ADD CUSTOM .EXE modal */
	default:
		return 0;
	}
}

int fs_setup_handle_click(
	struct fs_setup_state *st,
	float mx, float my,
	float x, float y, float w, float h,
	const char *suite_root,
	const char *toml_path,
	struct fs_config *cfg,
	struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	struct fs_setup_layout L;
	int i;

	if (!st || !cfg) return 0;
	compute_setup_layout(x, y, w, h, &L);

	if (fs_setup_is_busy(st))
	{
		float cbx, cby, cbw, cbh;
		compute_progress_card_rect(x, y, w, h, L.s, NULL, NULL, NULL, NULL, &cbx, &cby, &cbw, &cbh);
		if (pt_in(mx, my, cbx, cby, cbw, cbh))
			fs_setup_cancel_job(st);
		return 1;
	}

	/* 3-Pill Header Mode Switcher: HEALTH | VOICE & MIC | IMPORTERS (aligned right; outer drawer owns CLOSE [ESC]) */
	{
		float right_edge = x + w - L.pad;
		float gap = 6.0f * L.s;
		float w_imp = 104.0f * L.s, w_vc = 114.0f * L.s, w_hl = 92.0f * L.s;
		float x_imp = right_edge - w_imp;
		float x_vc = x_imp - gap - w_vc;
		float x_hl = x_vc - gap - w_hl;
		if (pt_in(mx, my, x_hl, y + 13.0f * L.s, w_hl, 28.0f * L.s)) { st->view_mode = 0; return 1; }
		if (pt_in(mx, my, x_vc, y + 13.0f * L.s, w_vc, 28.0f * L.s))
		{
			st->view_mode = 2;
			if (st->voice_ref) fs_voice_refresh_mics(st->voice_ref);
			return 1;
		}
		if (pt_in(mx, my, x_imp, y + 13.0f * L.s, w_imp, 28.0f * L.s)) { st->view_mode = 1; return 1; }
	}

	if (st->view_mode == 2)
	{
		float gy = L.theme_y + 4.0f * L.s;
		float gh = h - (gy - y) - 46.0f * L.s;
		float gap = 14.0f * L.s;
		float cw = (L.inner_w - gap) * 0.5f;
		float lx = L.left_x, rx = L.left_x + cw + gap;
		float pad = 16.0f * L.s;
		float bh = 30.0f * L.s;
		struct fs_voice_ctx *vc = st->voice_ref;
		int changed = 0;

		/* Left Card: Microphone & Capture */
		if (pt_in(mx, my, lx + pad, gy + 48.0f * L.s, cw - pad * 2.0f, bh))
		{
			cfg->voice_party_enabled = !cfg->voice_party_enabled;
			snprintf(st->status_msg, sizeof(st->status_msg), "Party Voice %s.", cfg->voice_party_enabled ? "enabled" : "disabled");
			changed = 1;
		}
		/* Mic device < PREV / NEXT > / REFRESH */
		else if (pt_in(mx, my, lx + pad, gy + 114.0f * L.s, 72.0f * L.s, bh) ||
				 pt_in(mx, my, lx + pad + 80.0f * L.s, gy + 114.0f * L.s, 72.0f * L.s, bh))
		{
			if (vc && vc->mic_count > 0)
			{
				int cur = 0, mi, step = pt_in(mx, my, lx + pad, gy + 114.0f * L.s, 72.0f * L.s, bh) ? -1 : 1;
				for (mi = 0; mi < vc->mic_count; mi++)
				{
					if (cfg->voice_mic_device[0] && _stricmp(cfg->voice_mic_device, vc->mic_names[mi]) == 0)
					{ cur = mi; break; }
				}
				cur = (cur + step + vc->mic_count) % vc->mic_count;
				snprintf(cfg->voice_mic_device, sizeof(cfg->voice_mic_device), "%s", vc->mic_names[cur]);
				snprintf(st->status_msg, sizeof(st->status_msg), "Selected mic: %s", cfg->voice_mic_device);
				changed = 1;
			}
			else
			{
				snprintf(st->status_msg, sizeof(st->status_msg), "No capture devices detected.");
				st->status_ok = 0;
			}
		}
		else if (pt_in(mx, my, lx + cw - pad - 108.0f * L.s, gy + 114.0f * L.s, 108.0f * L.s, bh))
		{
			if (vc) fs_voice_refresh_mics(vc);
			snprintf(st->status_msg, sizeof(st->status_msg), "Detected %d microphone(s).", vc ? vc->mic_count : 0);
			st->status_ok = 1;
			return 1;
		}
		/* Capture mode PTT / Open Mic */
		else if (pt_in(mx, my, lx + pad, gy + 178.0f * L.s, cw - pad * 2.0f, bh))
		{
			cfg->voice_push_to_talk = !cfg->voice_push_to_talk;
			snprintf(st->status_msg, sizeof(st->status_msg), "Capture mode: %s.", cfg->voice_push_to_talk ? "Push-to-Talk [V]" : "Open Mic (VAD)");
			changed = 1;
		}
		/* VAD threshold - / + */
		else if (pt_in(mx, my, lx + cw - pad - 96.0f * L.s, gy + 224.0f * L.s, 44.0f * L.s, 26.0f * L.s))
		{
			cfg->voice_vad_threshold -= 5;
			if (cfg->voice_vad_threshold < 5) cfg->voice_vad_threshold = 5;
			snprintf(st->status_msg, sizeof(st->status_msg), "VAD threshold: %d%%", cfg->voice_vad_threshold);
			changed = 1;
		}
		else if (pt_in(mx, my, lx + cw - pad - 46.0f * L.s, gy + 224.0f * L.s, 44.0f * L.s, 26.0f * L.s))
		{
			cfg->voice_vad_threshold += 5;
			if (cfg->voice_vad_threshold > 90) cfg->voice_vad_threshold = 90;
			snprintf(st->status_msg, sizeof(st->status_msg), "VAD threshold: %d%%", cfg->voice_vad_threshold);
			changed = 1;
		}
		/* Mic loopback test */
		else if (pt_in(mx, my, lx + pad, gy + gh - 52.0f * L.s, cw - pad * 2.0f, 34.0f * L.s))
		{
			if (vc)
			{
				fs_voice_set_mic_test(vc, vc->mic_test ? 0 : 1);
				snprintf(st->status_msg, sizeof(st->status_msg), vc->mic_test ? "Mic loopback test active — speak to check levels." : "Mic test stopped.");
				st->status_ok = 1;
			}
			return 1;
		}
		/* Right Card: Playback, Channels & 360 Notifications */
		else if (pt_in(mx, my, rx + cw - pad - 96.0f * L.s, gy + 52.0f * L.s, 44.0f * L.s, 26.0f * L.s))
		{
			cfg->voice_volume -= 10;
			if (cfg->voice_volume < 10) cfg->voice_volume = 10;
			snprintf(st->status_msg, sizeof(st->status_msg), "Master voice volume: %d%%", cfg->voice_volume);
			changed = 1;
		}
		else if (pt_in(mx, my, rx + cw - pad - 46.0f * L.s, gy + 52.0f * L.s, 44.0f * L.s, 26.0f * L.s))
		{
			cfg->voice_volume += 10;
			if (cfg->voice_volume > 100) cfg->voice_volume = 100;
			snprintf(st->status_msg, sizeof(st->status_msg), "Master voice volume: %d%%", cfg->voice_volume);
			changed = 1;
		}
		else if (pt_in(mx, my, rx + pad, gy + 122.0f * L.s, cw - pad * 2.0f, bh))
		{
			cfg->voice_channel_mode = !cfg->voice_channel_mode;
			snprintf(st->status_msg, sizeof(st->status_msg), "Default voice channel: %s.", cfg->voice_channel_mode ? "Game Chat" : "Party Chat");
			changed = 1;
		}
		else if (pt_in(mx, my, rx + pad, gy + 168.0f * L.s, cw - pad * 2.0f, bh))
		{
			cfg->voice_hud_pill = !cfg->voice_hud_pill;
			snprintf(st->status_msg, sizeof(st->status_msg), "\"Who's Talking\" HUD pill %s.", cfg->voice_hud_pill ? "enabled" : "hidden");
			changed = 1;
		}
		else if (pt_in(mx, my, rx + pad, gy + 214.0f * L.s, cw - pad * 2.0f, bh))
		{
			cfg->x360_bloop_toasts = !cfg->x360_bloop_toasts;
			snprintf(st->status_msg, sizeof(st->status_msg), "Xbox 360 Bloop notifications %s.", cfg->x360_bloop_toasts ? "enabled" : "muted");
			changed = 1;
		}
		else if (pt_in(mx, my, rx + pad, gy + gh - 52.0f * L.s, cw - pad * 2.0f, 34.0f * L.s))
		{
			if (st->audio_ref) fs_audio_play(st->audio_ref, FS_SFX_BLOOP);
			snprintf(st->status_msg, sizeof(st->status_msg), "Played classic Xbox 360 Bloop notification chime.");
			st->status_ok = 1;
			return 1;
		}

		if (changed)
		{
			if (toml_path && toml_path[0]) fs_config_save(cfg, toml_path);
			if (vc) fs_voice_apply_config(vc, cfg);
			st->status_ok = 1;
			return 1;
		}
		return 0;
	}

	if (st->view_mode == 0)
	{
		float gy = L.theme_y + 4.0f * L.s;
		float diag_h = 34.0f * L.s;
		float diag_y = y + h - 42.0f * L.s - diag_h;
		float gh = diag_y - gy - 10.0f * L.s;
		float gap = 10.0f * L.s;
		float cw = (L.inner_w - gap * 2.0f) / 3.0f;
		float ch = (gh - gap) * 0.5f;
		/* Identity Diagnostics strip buttons */
		if (st->live_ref)
		{
			float bk_w = 148.0f * L.s, br_w = 128.0f * L.s;
			float br_x = L.left_x + L.inner_w - br_w - 8.0f * L.s;
			float bk_x = br_x - bk_w - 8.0f * L.s;
			if (pt_in(mx, my, bk_x, diag_y + 4.0f * L.s, bk_w, diag_h - 8.0f * L.s))
			{
				SDL_SetClipboardText(st->live_ref->ed25519_pubkey);
				snprintf(st->status_msg, sizeof(st->status_msg), "Copied Ed25519 public key to clipboard.");
				st->status_ok = 1;
				return 1;
			}
			if (pt_in(mx, my, br_x, diag_y + 4.0f * L.s, br_w, diag_h - 8.0f * L.s))
			{
				if (fs_faberlive_restore_pc_hardware_identity(st->live_ref))
					snprintf(st->status_msg, sizeof(st->status_msg), "Restored PC Hardware Identity: %s", st->live_ref->player_id);
				else
					snprintf(st->status_msg, sizeof(st->status_msg), "Failed to restore PC Hardware Identity.");
				st->status_ok = 1;
				return 1;
			}
		}
		for (i = 0; i < 6; i++)
		{
			int col = i % 3, row = i / 3;
			float cx = L.left_x + (float)col * (cw + gap);
			float cy = gy + (float)row * (ch + gap);
			float bw_half = (cw - 28.0f * L.s) * 0.5f;
			float by = cy + ch - 36.0f * L.s;
			if (pt_in(mx, my, cx, cy, cw, ch))
				st->health_focus = i;
			if (i == 0)
			{
				float bw3 = (cw - 32.0f * L.s) / 3.0f;
				if (pt_in(mx, my, cx + 10.0f * L.s, by, bw3, 27.0f * L.s))
					return fs_setup_activate_health_card(st, i, 0, suite_root, toml_path, cfg, rt);
				if (pt_in(mx, my, cx + 16.0f * L.s + bw3, by, bw3, 27.0f * L.s))
					return fs_setup_activate_health_card(st, i, 1, suite_root, toml_path, cfg, rt);
				if (pt_in(mx, my, cx + 22.0f * L.s + bw3 * 2.0f, by, bw3, 27.0f * L.s))
					return fs_setup_activate_health_card(st, i, 2, suite_root, toml_path, cfg, rt);
			}
			else if (i == 1 || i == 4)
			{
				if (pt_in(mx, my, cx + 10.0f * L.s, by, bw_half, 27.0f * L.s))
					return fs_setup_activate_health_card(st, i, 0, suite_root, toml_path, cfg, rt);
				if (pt_in(mx, my, cx + 18.0f * L.s + bw_half, by, bw_half, 27.0f * L.s))
					return fs_setup_activate_health_card(st, i, 1, suite_root, toml_path, cfg, rt);
			}
			else if (pt_in(mx, my, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s))
			{
				return fs_setup_activate_health_card(st, i, 0, suite_root, toml_path, cfg, rt);
			}
		}
		return 0;
	}

	/* Overlay Themes Strip (Strict Overlay-Only Themes) */
	{
		float open_w = 186.0f * L.s;
		float open_x = L.left_x + L.inner_w - open_w - 8.0f * L.s;
		float open_y = L.theme_y + 4.0f * L.s;
		float open_h = L.theme_h - 8.0f * L.s;
		if (pt_in(mx, my, open_x, open_y, open_w, open_h))
		{
#ifdef _WIN32
			char themes_dir[600];
			snprintf(themes_dir, sizeof(themes_dir), "%s\\Suite\\OverlayThemes", suite_root);
			CreateDirectoryA(themes_dir, NULL);
			ShellExecuteA(NULL, "open", themes_dir, NULL, NULL, SW_SHOWNORMAL);
#endif
			snprintf(st->status_msg, sizeof(st->status_msg), "Opened Suite\\OverlayThemes\\ folder (customize theme.toml + bitmaps/ + fonts/).");
			st->status_ok = 1;
			return 1;
		}
	}

	/* Left Section 1: Shared GAME MAPS/ & Importers (2x4 grid) + Steam Workshop override */
	{
		char picked[600];
		int ws_manual = (cfg && cfg->workshop_dir_override[0] != '\0');
		float ws_y = L.sec1_y + 88.0f * L.s;
		float ws_h = 22.0f * L.s;
		float auto_w = ws_manual ? 54.0f * L.s : 0.0f;
		float set_w = 132.0f * L.s;
		float set_x = L.left_x + L.col_w - 14.0f * L.s - set_w;
		float auto_x = set_x - auto_w - (ws_manual ? 6.0f * L.s : 0.0f);

		if (pt_in(mx, my, set_x, ws_y, set_w, ws_h))
		{
			if (fs_pick_folder_dialog("Select Steam Workshop / MCC Mods Folder (e.g. steamapps\\workshop\\content\\976730)", picked, sizeof(picked)))
			{
				snprintf(cfg->workshop_dir_override, sizeof(cfg->workshop_dir_override), "%s", picked);
				fs_config_save(cfg, toml_path);
				fs_setup_refresh_counts(st, suite_root, cfg);
				snprintf(st->status_msg, sizeof(st->status_msg), "Workshop folder set: %s (H3: %d | ODST: %d mods).",
					picked, st->workshop_h3_mods, st->workshop_odst_mods);
				st->status_ok = 1;
			}
			return 1;
		}
		if (ws_manual && pt_in(mx, my, auto_x, ws_y, auto_w, ws_h))
		{
			cfg->workshop_dir_override[0] = '\0';
			fs_config_save(cfg, toml_path);
			fs_setup_refresh_counts(st, suite_root, cfg);
			snprintf(st->status_msg, sizeof(st->status_msg), "Workshop folder reset to Steam Auto-Detect (H3: %d | ODST: %d mods).",
				st->workshop_h3_mods, st->workshop_odst_mods);
			st->status_ok = 1;
			return 1;
		}
		{
			int mcc_manual = (cfg && cfg->mcc_root_override[0] != '\0');
			float mcc_y = ws_y + 25.0f * L.s;
			float mcc_auto_w = mcc_manual ? 54.0f * L.s : 0.0f;
			float mcc_auto_x = set_x - mcc_auto_w - (mcc_manual ? 6.0f * L.s : 0.0f);
			if (pt_in(mx, my, set_x, mcc_y, set_w, ws_h))
			{
				if (fs_pick_folder_dialog("Select Halo: MCC Install Root or halo2\\h2_maps_win64_dx11 Folder", picked, sizeof(picked)))
				{
					snprintf(cfg->mcc_root_override, sizeof(cfg->mcc_root_override), "%s", picked);
					fs_config_save(cfg, toml_path);
					fs_setup_refresh_counts(st, suite_root, cfg);
					fs_editions_refresh_status(suite_root, cfg, rt);
					snprintf(st->status_msg, sizeof(st->status_msg), "MCC path set: %s (H2:%s | H3:%s | ODST:%s | Reach:%s).",
						picked,
						st->h2_mcc_ready ? "OK" : "--",
						st->h3_mcc_ready ? "OK" : "--",
						st->odst_mcc_ready ? "OK" : "--",
						st->hr_mcc_ready ? "OK" : "--");
					st->status_ok = 1;
				}
				return 1;
			}
			if (mcc_manual && pt_in(mx, my, mcc_auto_x, mcc_y, mcc_auto_w, ws_h))
			{
				cfg->mcc_root_override[0] = '\0';
				fs_config_save(cfg, toml_path);
				fs_setup_refresh_counts(st, suite_root, cfg);
				fs_editions_refresh_status(suite_root, cfg, rt);
				snprintf(st->status_msg, sizeof(st->status_msg), "MCC path reset to Steam Auto-Detect (H2:%s).",
					st->h2_mcc_ready ? "READY" : "NOT FOUND");
				st->status_ok = 1;
				return 1;
			}
		}

		if (pt_in(mx, my, L.bx, L.by1, L.bw, L.bh1))
		{
			fs_setup_start_import_job(st, FS_JOB_XBOX_FOLDER, suite_root, cfg);
			return 1;
		}
		if (pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by1, L.bw, L.bh1))
		{
			fs_setup_start_import_job(st, FS_JOB_XBOX_ISO, suite_root, cfg);
			return 1;
		}
		if (pt_in(mx, my, L.bx, L.by2, L.bw, L.bh1))
		{
			fs_setup_start_import_job(st, FS_JOB_SPV3, suite_root, cfg);
			return 1;
		}
		if (pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by2, L.bw, L.bh1))
		{
			if (fs_pick_folder_dialog("Select SPV3.4 Folder (full install, maps/, or downloaded update files)", picked, sizeof(picked)))
			{
#ifdef _WIN32
				start_async_job(st, FS_JOB_SPV3, -1, "SYNCING / IMPORTING HALO SPV3.4 FOLDER", picked, suite_root, cfg, NULL);
#endif
			}
			return 1;
		}
		if (pt_in(mx, my, L.bx, L.by3, L.bw, L.bh3))
		{
			fs_setup_start_import_job(st, FS_JOB_STUBBS, suite_root, cfg);
			return 1;
		}
		if (pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by3, L.bw, L.bh3))
		{
			fs_setup_start_import_job(st, FS_JOB_STUBBS_ISO, suite_root, cfg);
			return 1;
		}
		if (pt_in(mx, my, L.bx, L.by4, L.bw, L.bh3))
		{
			int moved = 0, skipped = 0;
			st->status_ok = fs_migrate_legacy_maps_to_root(suite_root, cfg, &moved, &skipped, st->status_msg, sizeof(st->status_msg));
			fs_setup_refresh_counts(st, suite_root, cfg);
			fs_editions_refresh_status(suite_root, cfg, rt);
			return 1;
		}
		if (pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by4, L.bw, L.bh3))
		{
			return 2; /* Signal caller (fs_main.c) to open + ADD CUSTOM .EXE modal */
		}
	}

	/* Right Section 2: Launchpad Card Visibility Toggles */
	{
		int row_idx = 0;
		for (i = FS_ED_OPENFORGE; i < FS_EDITION_COUNT; i++)
		{
			float ry = L.ty + (float)row_idx * L.toggle_row_h;
			if (pt_in(mx, my, L.tx, ry, L.col_w - 28.0f * L.s, L.toggle_row_h - 3.0f * L.s))
			{
				int cur = fs_edition_is_visible(i, cfg);
				fs_edition_set_visible(i, cfg, !cur);
				fs_config_save(cfg, toml_path);
				fs_editions_refresh_status(suite_root, cfg, rt);
				snprintf(st->status_msg, sizeof(st->status_msg), "%s card %s on Hub.",
					fs_editions_get(i)->title, !cur ? "shown" : "hidden");
				st->status_ok = 1;
				return 1;
			}
			row_idx++;
		}
	}

	/* Bottom Section 3: Modding Tools Manager (Mantle CS Portable) */
	{
		int ed_idx = FS_ED_MANTLECS;
		float row_y = L.row_base_y;
		float btn_y = row_y + (L.row_h - L.btn_h) * 0.5f;
		float gap = 6.0f * L.s;
		float b1 = L.left_x + 14.0f * L.s + (L.inner_w - 28.0f * L.s) - 14.0f * L.s - L.btn_w * 4.0f - gap * 3.0f;
		float b2 = b1 + L.btn_w + gap;
		float b3 = b2 + L.btn_w + gap;
		float b4 = b3 + L.btn_w + gap;
		float ch_w = 110.0f * L.s;
		float ch_x = b1 - ch_w - 8.0f * L.s;
		if (pt_in(mx, my, ch_x, btn_y, ch_w, L.btn_h))
		{
			int cur_beta = (_stricmp(cfg->mantlecs_channel, "beta") == 0);
			snprintf(cfg->mantlecs_channel, sizeof(cfg->mantlecs_channel), "%s", cur_beta ? "stable" : "beta");
			fs_config_save(cfg, toml_path);
			snprintf(st->status_msg, sizeof(st->status_msg), "Mantle CS channel switched to %s Portable.",
				cur_beta ? "Stable" : "Beta");
			st->status_ok = 1;
			return 1;
		}
		if (pt_in(mx, my, b1, btn_y, L.btn_w, L.btn_h))
		{
			int is_beta = (_stricmp(cfg->mantlecs_channel, "beta") == 0);
			fs_setup_start_mantlecs_job(st, 1, is_beta, suite_root, cfg, &rt[ed_idx]);
			return 1;
		}
		if (pt_in(mx, my, b2, btn_y, L.btn_w, L.btn_h))
		{
			int is_beta = (_stricmp(cfg->mantlecs_channel, "beta") == 0);
			fs_setup_start_mantlecs_job(st, 0, is_beta, suite_root, cfg, &rt[ed_idx]);
			return 1;
		}
		if (pt_in(mx, my, b3, btn_y, L.btn_w, L.btn_h))
		{
#ifdef _WIN32
			ShellExecuteA(NULL, "open", "https://mantlecs.com/#downloads", NULL, NULL, SW_SHOWNORMAL);
#endif
			return 1;
		}
		if (rt[ed_idx].installed && pt_in(mx, my, b4, btn_y, L.btn_w, L.btn_h))
		{
			fs_edition_uninstall_external(ed_idx, suite_root);
			fs_editions_refresh_status(suite_root, cfg, rt);
			snprintf(st->status_msg, sizeof(st->status_msg), "Removed Mantle CS Portable.");
			st->status_ok = 1;
			return 1;
		}
	}

	return 0;
}

void fs_setup_render(
	struct fs_art_ctx *art,
	struct fs_setup_state *st,
	float x, float y, float w, float h,
	float mx, float my,
	const char *suite_root,
	const struct fs_config *cfg,
	const struct fs_edition_runtime rt[FS_EDITION_COUNT])
{
	const struct fs_theme_palette *T = fs_art_get_theme(art);
	struct fs_setup_layout L;
	char maps_root[600], line[256];
	int i;

	if (!st->map_counts_valid)
		fs_setup_refresh_counts(st, suite_root, cfg);
	compute_setup_layout(x, y, w, h, &L);

	/* Glass Modal frame */
	fs_art_draw_glass_panel(art, x, y, w, h, 14.0f * L.s, T->chrome_r, T->chrome_g, T->chrome_b, 246, T->pri_r, T->pri_g, T->pri_b, 200, 1);
	fs_art_draw_ce_brackets(art, x + 6.0f * L.s, y + 6.0f * L.s, w - 12.0f * L.s, h - 12.0f * L.s, 18.0f * L.s, 2.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 180);
	fs_art_draw_text(art, FS_FONT_HALO,
		st->view_mode == 2 ? "VOICE & MICROPHONE SETTINGS" :
		(st->view_mode == 0 ? "SYSTEM HEALTH DIAGNOSTICS" : "SYSTEM, MAPS & VISIBILITY"),
		x + L.pad, y + 12.0f * L.s, su_px(20.0f, L.s), T->pri_r, T->pri_g, T->pri_b, 255, w - 450.0f * L.s);
	{
		float right_edge = x + w - L.pad;
		float gap = 6.0f * L.s;
		float w_imp = 104.0f * L.s, w_vc = 114.0f * L.s, w_hl = 92.0f * L.s;
		float x_imp = right_edge - w_imp;
		float x_vc = x_imp - gap - w_vc;
		float x_hl = x_vc - gap - w_hl;
		fs_art_pill_button(art, x_hl, y + 13.0f * L.s, w_hl, 28.0f * L.s, "HEALTH",
			pt_in(mx, my, x_hl, y + 13.0f * L.s, w_hl, 28.0f * L.s), st->view_mode == 0, 52, 211, 153, su_px(10.0f, L.s));
		fs_art_pill_button(art, x_vc, y + 13.0f * L.s, w_vc, 28.0f * L.s, "VOICE & MIC",
			pt_in(mx, my, x_vc, y + 13.0f * L.s, w_vc, 28.0f * L.s), st->view_mode == 2, 56, 189, 248, su_px(10.0f, L.s));
		fs_art_pill_button(art, x_imp, y + 13.0f * L.s, w_imp, 28.0f * L.s, "IMPORTERS",
			pt_in(mx, my, x_imp, y + 13.0f * L.s, w_imp, 28.0f * L.s), st->view_mode == 1, 79, 209, 197, su_px(10.0f, L.s));
	}

	if (st->view_mode == 2 && !fs_setup_is_busy(st) && !st->preview_progress)
	{
		float gy = L.theme_y + 4.0f * L.s;
		float gh = h - (gy - y) - 46.0f * L.s;
		float gap = 14.0f * L.s;
		float cw = (L.inner_w - gap) * 0.5f;
		float lx = L.left_x, rx = L.left_x + cw + gap;
		float pad = 16.0f * L.s;
		float bh = 30.0f * L.s;
		struct fs_voice_ctx *vc = st->voice_ref;
		float mic_lvl = vc ? fs_voice_get_input_level(vc) : 0.0f;
		char mic_lbl[160], buf[96];
		int seg;

		/* Left Card: Microphone & Capture */
		fs_art_draw_glass_panel(art, lx, gy, cw, gh, 12.0f * L.s,
			T->panel_r, T->panel_g, T->panel_b, 238, 56, 189, 248, 195, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "MICROPHONE & CAPTURE",
			lx + pad, gy + 14.0f * L.s, su_px(14.5f, L.s), 56, 189, 248, 255, cw - pad * 2.0f);

		snprintf(buf, sizeof(buf), "PARTY VOICE: %s", (cfg && cfg->voice_party_enabled) ? "ENABLED" : "DISABLED");
		fs_art_button(art, lx + pad, gy + 48.0f * L.s, cw - pad * 2.0f, bh, buf,
			pt_in(mx, my, lx + pad, gy + 48.0f * L.s, cw - pad * 2.0f, bh),
			(cfg && cfg->voice_party_enabled), 52, 211, 153, su_px(11.0f, L.s));

		if (cfg && cfg->voice_mic_device[0])
			snprintf(mic_lbl, sizeof(mic_lbl), "Input: %s", cfg->voice_mic_device);
		else if (vc && vc->mic_count > 0)
			snprintf(mic_lbl, sizeof(mic_lbl), "Input: %s (Default)", vc->mic_names[0]);
		else
			snprintf(mic_lbl, sizeof(mic_lbl), "Input: System Default Microphone");
		fs_art_draw_text(art, FS_FONT_BOLD, mic_lbl,
			lx + pad, gy + 90.0f * L.s, su_px(11.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, cw - pad * 2.0f);
		fs_art_pill_button(art, lx + pad, gy + 114.0f * L.s, 72.0f * L.s, bh, "< PREV",
			pt_in(mx, my, lx + pad, gy + 114.0f * L.s, 72.0f * L.s, bh), 0, 56, 189, 248, su_px(10.0f, L.s));
		fs_art_pill_button(art, lx + pad + 80.0f * L.s, gy + 114.0f * L.s, 72.0f * L.s, bh, "NEXT >",
			pt_in(mx, my, lx + pad + 80.0f * L.s, gy + 114.0f * L.s, 72.0f * L.s, bh), 0, 56, 189, 248, su_px(10.0f, L.s));
		fs_art_pill_button(art, lx + cw - pad - 108.0f * L.s, gy + 114.0f * L.s, 108.0f * L.s, bh, "REFRESH MICS",
			pt_in(mx, my, lx + cw - pad - 108.0f * L.s, gy + 114.0f * L.s, 108.0f * L.s, bh), 0, T->pri_r, T->pri_g, T->pri_b, su_px(9.5f, L.s));

		snprintf(buf, sizeof(buf), "MODE: %s", (cfg && cfg->voice_push_to_talk) ? "PUSH-TO-TALK [V]" : "OPEN MIC (VOICE ACTIVITY)");
		fs_art_button(art, lx + pad, gy + 178.0f * L.s, cw - pad * 2.0f, bh, buf,
			pt_in(mx, my, lx + pad, gy + 178.0f * L.s, cw - pad * 2.0f, bh),
			(cfg && cfg->voice_push_to_talk), 56, 189, 248, su_px(10.5f, L.s));

		snprintf(buf, sizeof(buf), "VAD Sensitivity Threshold: %d%%", cfg ? cfg->voice_vad_threshold : 25);
		fs_art_draw_text(art, FS_FONT_BOLD, buf,
			lx + pad, gy + 228.0f * L.s, su_px(11.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, cw - pad * 2.0f - 108.0f * L.s);
		fs_art_pill_button(art, lx + cw - pad - 96.0f * L.s, gy + 224.0f * L.s, 44.0f * L.s, 26.0f * L.s, "-",
			pt_in(mx, my, lx + cw - pad - 96.0f * L.s, gy + 224.0f * L.s, 44.0f * L.s, 26.0f * L.s), 0, 56, 189, 248, su_px(13.0f, L.s));
		fs_art_pill_button(art, lx + cw - pad - 46.0f * L.s, gy + 224.0f * L.s, 44.0f * L.s, 26.0f * L.s, "+",
			pt_in(mx, my, lx + cw - pad - 46.0f * L.s, gy + 224.0f * L.s, 44.0f * L.s, 26.0f * L.s), 0, 56, 189, 248, su_px(13.0f, L.s));

		/* 24-segment Live Input Level Meter */
		{
			float my_bar = gy + gh - 96.0f * L.s;
			float mw = cw - pad * 2.0f;
			float sgap = 3.0f * L.s;
			float sw = (mw - sgap * 23.0f) / 24.0f;
			float display_lvl = (vc && vc->mic_test) ? mic_lvl : (mic_lvl > 0.01f ? mic_lvl : 0.28f);
			fs_art_draw_text(art, FS_FONT_BOLD, "LIVE INPUT LEVEL",
				lx + pad, my_bar - 20.0f * L.s, su_px(10.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 240, mw);
			fs_art_draw_rounded_box(art, lx + pad - 3.0f * L.s, my_bar - 3.0f * L.s, mw + 6.0f * L.s, 24.0f * L.s, 6.0f * L.s, 8, 16, 26, 230);
			for (seg = 0; seg < 24; seg++)
			{
				float frac = (float)(seg + 1) / 24.0f;
				int lit = display_lvl >= frac * 0.90f;
				unsigned char sr = seg >= 20 ? 239 : (seg >= 14 ? 245 : 52);
				unsigned char sg = seg >= 20 ? 68 : (seg >= 14 ? 166 : 211);
				unsigned char sb = seg >= 20 ? 68 : (seg >= 14 ? 35 : 153);
				fs_art_draw_rounded_box(art, lx + pad + (float)seg * (sw + sgap), my_bar, sw, 18.0f * L.s, 2.0f,
					lit ? sr : 42, lit ? sg : 54, lit ? sb : 68, lit ? 255 : 150);
			}
		}
		fs_art_button(art, lx + pad, gy + gh - 52.0f * L.s, cw - pad * 2.0f, 34.0f * L.s,
			(vc && vc->mic_test) ? "STOP MIC LOOPBACK TEST" : "START MIC LOOPBACK TEST",
			pt_in(mx, my, lx + pad, gy + gh - 52.0f * L.s, cw - pad * 2.0f, 34.0f * L.s),
			(vc && vc->mic_test), (vc && vc->mic_test) ? 239 : 52, (vc && vc->mic_test) ? 68 : 211, (vc && vc->mic_test) ? 68 : 153, su_px(11.0f, L.s));

		/* Right Card: Playback, Channels & 360 Notifications */
		fs_art_draw_glass_panel(art, rx, gy, cw, gh, 12.0f * L.s,
			T->panel_r, T->panel_g, T->panel_b, 238, 245, 166, 35, 195, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, "PLAYBACK, CHANNELS & 360 TOASTS",
			rx + pad, gy + 14.0f * L.s, su_px(14.0f, L.s), 245, 166, 35, 255, cw - pad * 2.0f);

		snprintf(buf, sizeof(buf), "Master Voice Volume: %d%%", cfg ? cfg->voice_volume : 85);
		fs_art_draw_text(art, FS_FONT_BOLD, buf,
			rx + pad, gy + 56.0f * L.s, su_px(12.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, cw - pad * 2.0f - 108.0f * L.s);
		fs_art_pill_button(art, rx + cw - pad - 96.0f * L.s, gy + 52.0f * L.s, 44.0f * L.s, 26.0f * L.s, "-",
			pt_in(mx, my, rx + cw - pad - 96.0f * L.s, gy + 52.0f * L.s, 44.0f * L.s, 26.0f * L.s), 0, 245, 166, 35, su_px(13.0f, L.s));
		fs_art_pill_button(art, rx + cw - pad - 46.0f * L.s, gy + 52.0f * L.s, 44.0f * L.s, 26.0f * L.s, "+",
			pt_in(mx, my, rx + cw - pad - 46.0f * L.s, gy + 52.0f * L.s, 44.0f * L.s, 26.0f * L.s), 0, 245, 166, 35, su_px(13.0f, L.s));
		{
			float vw = cw - pad * 2.0f;
			float vf = (float)(cfg ? cfg->voice_volume : 85) / 100.0f;
			if (vf < 0.0f) vf = 0.0f;
			if (vf > 1.0f) vf = 1.0f;
			fs_art_draw_rounded_box(art, rx + pad, gy + 88.0f * L.s, vw, 12.0f * L.s, 6.0f * L.s, T->surf_r, T->surf_g, T->surf_b, 240);
			fs_art_draw_visor_bar(art, rx + pad + 2.0f, gy + 90.0f * L.s, (vw - 4.0f) * vf, 8.0f * L.s, 245, 166, 35, 255);
		}

		snprintf(buf, sizeof(buf), "DEFAULT CHANNEL: %s", (cfg && cfg->voice_channel_mode) ? "GAME CHAT" : "PARTY CHAT");
		fs_art_button(art, rx + pad, gy + 122.0f * L.s, cw - pad * 2.0f, bh, buf,
			pt_in(mx, my, rx + pad, gy + 122.0f * L.s, cw - pad * 2.0f, bh),
			!(cfg && cfg->voice_channel_mode), 167, 139, 250, su_px(11.0f, L.s));

		snprintf(buf, sizeof(buf), "\"WHO'S TALKING\" HUD PILL: %s", (cfg && cfg->voice_hud_pill) ? "ON" : "OFF");
		fs_art_button(art, rx + pad, gy + 168.0f * L.s, cw - pad * 2.0f, bh, buf,
			pt_in(mx, my, rx + pad, gy + 168.0f * L.s, cw - pad * 2.0f, bh),
			(cfg && cfg->voice_hud_pill), 52, 211, 153, su_px(11.0f, L.s));

		snprintf(buf, sizeof(buf), "XBOX 360 BLOOP TOASTS: %s", (cfg && cfg->x360_bloop_toasts) ? "ON" : "OFF");
		fs_art_button(art, rx + pad, gy + 214.0f * L.s, cw - pad * 2.0f, bh, buf,
			pt_in(mx, my, rx + pad, gy + 214.0f * L.s, cw - pad * 2.0f, bh),
			(cfg && cfg->x360_bloop_toasts), 52, 211, 153, su_px(11.0f, L.s));

		fs_art_draw_text(art, FS_FONT_REGULAR,
			"Party Voice uses Opus + Monocypher AEAD encrypted UDP with STUN traversal and Leader Relay fallback.",
			rx + pad, gy + 266.0f * L.s, su_px(11.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 235, cw - pad * 2.0f);

		fs_art_button(art, rx + pad, gy + gh - 52.0f * L.s, cw - pad * 2.0f, 34.0f * L.s, "TEST BLOOP CHIME",
			pt_in(mx, my, rx + pad, gy + gh - 52.0f * L.s, cw - pad * 2.0f, 34.0f * L.s),
			1, 245, 166, 35, su_px(11.0f, L.s));

		fs_art_draw_glass_panel(art, L.left_x, y + h - 38.0f * L.s, L.inner_w, 28.0f * L.s, 8.0f * L.s,
			T->panel_r, T->panel_g, T->panel_b, 240,
			st->status_ok ? 52 : T->sec_r, st->status_ok ? 211 : T->sec_g, st->status_ok ? 153 : T->sec_b, 185, 0);
		fs_art_draw_text(art, FS_FONT_REGULAR,
			st->status_msg[0] ? st->status_msg : "Voice & Bloop settings save immediately to FaberSuite.toml.",
			L.left_x + 12.0f * L.s, y + h - 31.0f * L.s, su_px(11.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.inner_w - 24.0f * L.s);
		return;
	}

	if (st->view_mode == 0 && !fs_setup_is_busy(st) && !st->preview_progress)
	{
		float gy = L.theme_y + 4.0f * L.s;
		float diag_h = 34.0f * L.s;
		float diag_y = y + h - 42.0f * L.s - diag_h;
		float gh = diag_y - gy - 10.0f * L.s;
		float gap = 10.0f * L.s;
		float cw = (L.inner_w - gap * 2.0f) / 3.0f;
		float ch = (gh - gap) * 0.5f;
		int tot_maps = st->xbox_maps_count + st->custom_maps_count + st->mcc_maps_count;
		int ready_eds = 0, pack_cnt = 0, pack_act = 0;
		for (i = 0; i < FS_EDITION_COUNT; i++)
		{
			if (rt && rt[i].exe_present && rt[i].data_ready)
				ready_eds++;
		}
		shared_forge_packs_scan(0);
		pack_cnt = shared_forge_packs_count();
		for (i = 0; i < pack_cnt; i++)
		{
			const struct shared_forge_pack_info *pk = shared_forge_packs_get(i);
			if (pk && pk->active) pack_act++;
		}

		for (i = 0; i < 6; i++)
		{
			int col = i % 3, row = i / 3;
			float cx = L.left_x + (float)col * (cw + gap);
			float cy = gy + (float)row * (ch + gap);
			float bw_half = (cw - 28.0f * L.s) * 0.5f;
			float by = cy + ch - 36.0f * L.s;
			int foc = (st->health_focus == i);
			int hov = pt_in(mx, my, cx, cy, cw, ch);
			int health = 1; /* 1=ok (green), 0=warn (amber), -1=missing (red) */
			const char *title = "";
			const char *stat = "";
			char l1[96] = "", l2[96] = "";
			unsigned char hr, hg, hb;

			if (i == 0)
			{
				title = "HALO MAPS";
				health = tot_maps > 0 ? 1 : -1;
				stat = tot_maps > 0 ? "HEALTHY" : "NEEDS MAPS";
				snprintf(l1, sizeof(l1), "%d maps (%d base | %d custom | %d MCC)", tot_maps, st->xbox_maps_count, st->custom_maps_count, st->mcc_maps_count);
				snprintf(l2, sizeof(l2), "MCC H2: %s  |  Shared GAME MAPS\\", st->h2_mcc_ready ? "READY" : "NOT SET");
			}
			else if (i == 1)
			{
				title = "EDITION BINARIES";
				health = ready_eds >= 2 ? 1 : (ready_eds == 1 ? 0 : -1);
				stat = ready_eds >= 2 ? "READY" : (ready_eds == 1 ? "PARTIAL" : "NONE READY");
				snprintf(l1, sizeof(l1), "%d / %d Halo engines ready", ready_eds, FS_EDITION_COUNT - 1);
				snprintf(l2, sizeof(l2), "Includes FaberCE, OpenForge, SPV3, Stubbs.");
			}
			else if (i == 2)
			{
				title = "SHAREDFORGE PACKS";
				health = pack_cnt > 0 ? 1 : 0;
				stat = pack_cnt > 0 ? (pack_act > 0 ? "MODS ACTIVE" : "STANDBY") : "VANILLA";
				snprintf(l1, sizeof(l1), "%d .ofpack installed (%d active)", pack_cnt, pack_act);
				snprintf(l2, sizeof(l2), "Switch saved presets in 02 PLAY.");
			}
			else if (i == 3)
			{
				title = "OVERLAY THEMES";
				health = 1;
				stat = "ACTIVE";
				snprintf(l1, sizeof(l1), "Active: %s", (cfg && cfg->overlay_theme[0]) ? cfg->overlay_theme : "Halo_CE_Classic");
				snprintf(l2, sizeof(l2), "Customize live in 04 WORKSHOP -> Studio.");
			}
			else if (i == 4)
			{
				int sp_tot = st->spv3_maps_count + st->stubbs_maps_count;
				title = "SPV3.4 & STUBBS";
				health = (st->spv3_maps_count > 0 && st->stubbs_maps_count > 0) ? 1 : (sp_tot > 0 ? 0 : 0);
				stat = sp_tot > 0 ? "DETECTED" : "OPTIONAL";
				snprintf(l1, sizeof(l1), "SPV3.4 maps: %d  |  Stubbs maps: %d", st->spv3_maps_count, st->stubbs_maps_count);
				snprintf(l2, sizeof(l2), "Import .zip or disc .iso archives.");
			}
			else
			{
				title = "TOOLS & SHORTCUTS";
				health = (rt && rt[FS_ED_MANTLECS].installed) ? 1 : 0;
				stat = (rt && rt[FS_ED_MANTLECS].installed) ? "MANTLE READY" : "ADD SHORTCUT";
				snprintf(l1, sizeof(l1), "MantleCS: %s", (rt && rt[FS_ED_MANTLECS].installed) ? "Installed" : "Available in Play");
				snprintf(l2, sizeof(l2), "Pin external .exes for [Alt+F1] overlay.");
			}

			hr = (health > 0) ? 52 : (health == 0 ? 245 : 239);
			hg = (health > 0) ? 211 : (health == 0 ? 184 : 68);
			hb = (health > 0) ? 153 : (health == 0 ? 61 : 68);

			fs_art_draw_glass_panel(art, cx, cy, cw, ch, 10.0f * L.s,
				T->panel_r, T->panel_g, T->panel_b, 236,
				foc ? 245 : (hov ? hr : T->border_r), foc ? 184 : (hov ? hg : T->border_g), foc ? 61 : (hov ? hb : T->border_b),
				foc ? 255 : (hov ? 235 : 175), foc);
			if (foc)
				fs_art_draw_ce_brackets(art, cx + 4.0f * L.s, cy + 4.0f * L.s, cw - 8.0f * L.s, ch - 8.0f * L.s, 14.0f * L.s, 2.0f * L.s, 245, 184, 61, 235);

			fs_art_draw_rounded_box(art, cx + 12.0f * L.s, cy + 14.0f * L.s, 10.0f * L.s, 10.0f * L.s, 5.0f * L.s, hr, hg, hb, 255);
			fs_art_draw_text(art, FS_FONT_BOLD, title, cx + 28.0f * L.s, cy + 11.0f * L.s, su_px(12.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 122.0f * L.s);
			fs_art_draw_pill(art, cx + cw - 98.0f * L.s, cy + 10.0f * L.s, 86.0f * L.s, 20.0f * L.s, stat,
				T->chrome_r, T->chrome_g, T->chrome_b, 230, hr, hg, hb, 200, hr, hg, hb, 1, su_px(8.5f, L.s));

			fs_art_draw_text(art, FS_FONT_BOLD, l1, cx + 12.0f * L.s, cy + 44.0f * L.s, su_px(11.0f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, cw - 24.0f * L.s);
			fs_art_draw_text(art, FS_FONT_REGULAR, l2, cx + 12.0f * L.s, cy + 64.0f * L.s, su_px(10.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 240, cw - 24.0f * L.s);

			if (i == 0)
			{
				float bw3 = (cw - 32.0f * L.s) / 3.0f;
				float b0x = cx + 10.0f * L.s;
				float b1x = cx + 16.0f * L.s + bw3;
				float b2x = cx + 22.0f * L.s + bw3 * 2.0f;
				fs_art_button(art, b0x, by, bw3, 27.0f * L.s, "IMPORT MAPS", pt_in(mx, my, b0x, by, bw3, 27.0f * L.s), 0, T->pri_r, T->pri_g, T->pri_b, su_px(8.8f, L.s));
				fs_art_button(art, b1x, by, bw3, 27.0f * L.s, "XBOX .ISO", pt_in(mx, my, b1x, by, bw3, 27.0f * L.s), 0, 34, 197, 94, su_px(8.8f, L.s));
				fs_art_button(art, b2x, by, bw3, 27.0f * L.s, "SET MCC DIR", pt_in(mx, my, b2x, by, bw3, 27.0f * L.s), 0, 56, 189, 248, su_px(8.8f, L.s));
			}
			else if (i == 1)
			{
				fs_art_button(art, cx + 10.0f * L.s, by, bw_half, 27.0f * L.s, "REFRESH", pt_in(mx, my, cx + 10.0f * L.s, by, bw_half, 27.0f * L.s), 0, T->pri_r, T->pri_g, T->pri_b, su_px(9.5f, L.s));
				fs_art_button(art, cx + 18.0f * L.s + bw_half, by, bw_half, 27.0f * L.s, "VERIFY / REPAIR", pt_in(mx, my, cx + 18.0f * L.s + bw_half, by, bw_half, 27.0f * L.s), 0, 52, 211, 153, su_px(9.0f, L.s));
			}
			else if (i == 2)
				fs_art_button(art, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s, "RESCAN .OFPACKS", pt_in(mx, my, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s), 0, 79, 209, 197, su_px(10.0f, L.s));
			else if (i == 3)
				fs_art_button(art, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s, "OPEN THEMES FOLDER", pt_in(mx, my, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s), 0, T->sec_r, T->sec_g, T->sec_b, su_px(10.0f, L.s));
			else if (i == 4)
			{
				fs_art_button(art, cx + 10.0f * L.s, by, bw_half, 27.0f * L.s, "SPV3.4 .ZIP", pt_in(mx, my, cx + 10.0f * L.s, by, bw_half, 27.0f * L.s), 0, 167, 139, 250, su_px(9.5f, L.s));
				fs_art_button(art, cx + 18.0f * L.s + bw_half, by, bw_half, 27.0f * L.s, "STUBBS .ISO", pt_in(mx, my, cx + 18.0f * L.s + bw_half, by, bw_half, 27.0f * L.s), 0, 245, 166, 35, su_px(9.5f, L.s));
			}
			else
				fs_art_button(art, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s, "+ ADD CUSTOM .EXE", pt_in(mx, my, cx + 10.0f * L.s, by, cw - 20.0f * L.s, 27.0f * L.s), 0, 245, 166, 35, su_px(10.0f, L.s));
		}

		/* Identity Diagnostics strip (moved off main Spartan Profile card) */
		{
			char id_txt[160];
			float bk_w = 148.0f * L.s, br_w = 128.0f * L.s;
			float br_x = L.left_x + L.inner_w - br_w - 8.0f * L.s;
			float bk_x = br_x - bk_w - 8.0f * L.s;
			fs_art_draw_glass_panel(art, L.left_x, diag_y, L.inner_w, diag_h, 8.0f * L.s,
				T->panel_r, T->panel_g, T->panel_b, 236, T->border_r, T->border_g, T->border_b, 170, 0);
			snprintf(id_txt, sizeof(id_txt), "IDENTITY DIAGNOSTICS   |   Device ID: %s",
				(st->live_ref && st->live_ref->player_id[0]) ? st->live_ref->player_id : "local-device");
			fs_art_draw_text(art, FS_FONT_REGULAR, id_txt,
				L.left_x + 12.0f * L.s, diag_y + 9.0f * L.s, su_px(11.0f, L.s),
				T->mut_r, T->mut_g, T->mut_b, 245, bk_x - L.left_x - 20.0f * L.s);
			fs_art_pill_button(art, bk_x, diag_y + 4.0f * L.s, bk_w, diag_h - 8.0f * L.s, "COPY ED25519 KEY",
				pt_in(mx, my, bk_x, diag_y + 4.0f * L.s, bk_w, diag_h - 8.0f * L.s), 0, 52, 211, 153, su_px(9.5f, L.s));
			fs_art_pill_button(art, br_x, diag_y + 4.0f * L.s, br_w, diag_h - 8.0f * L.s, "RESTORE HW ID",
				pt_in(mx, my, br_x, diag_y + 4.0f * L.s, br_w, diag_h - 8.0f * L.s), 0, T->sec_r, T->sec_g, T->sec_b, su_px(9.5f, L.s));
		}

		fs_art_draw_glass_panel(art, L.left_x, y + h - 38.0f * L.s, L.inner_w, 28.0f * L.s, 8.0f * L.s,
			T->panel_r, T->panel_g, T->panel_b, 240,
			st->status_ok ? 52 : T->sec_r, st->status_ok ? 211 : T->sec_g, st->status_ok ? 153 : T->sec_b, 185, 0);
		fs_art_draw_text(art, FS_FONT_REGULAR,
			st->status_msg[0] ? st->status_msg : "Select a Health card or switch to ADVANCED IMPORTERS for visibility & external clients.",
			L.left_x + 12.0f * L.s, y + h - 31.0f * L.s, su_px(11.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.inner_w - 24.0f * L.s);
		return;
	}

	/* Overlay Themes Info Bar (Strict [Alt+F1] Overlay Only) */
	{
		float open_w = 186.0f * L.s;
		float open_x = L.left_x + L.inner_w - open_w - 8.0f * L.s;
		float open_y = L.theme_y + 4.0f * L.s;
		float open_h = L.theme_h - 8.0f * L.s;
		char ov_txt[180];
		fs_art_draw_glass_panel(art, L.left_x, L.theme_y, L.inner_w, L.theme_h, 9.0f * L.s,
			T->panel_r, T->panel_g, T->panel_b, 235, T->border_r, T->border_g, T->border_b, 190, 0);
		snprintf(ov_txt, sizeof(ov_txt),
			"OVERLAY THEMES (Suite\\OverlayThemes\\):   Active: %s   |   Themes style [Alt+F1] Overlay only",
			(cfg && cfg->overlay_theme[0]) ? cfg->overlay_theme : "Halo_CE_Classic");
		fs_art_draw_text(art, FS_FONT_BOLD, ov_txt,
			L.left_x + 12.0f * L.s, L.theme_y + 9.0f * L.s, su_px(11.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, open_x - L.left_x - 20.0f * L.s);
		fs_art_pill_button(art, open_x, open_y, open_w, open_h, "OPEN THEMES FOLDER",
			pt_in(mx, my, open_x, open_y, open_w, open_h), 0, T->pri_r, T->pri_g, T->pri_b, su_px(10.5f, L.s));
	}

	/* Section 1: Shared GAME MAPS/ & Importers */
	resolve_maps_dir(suite_root, cfg, maps_root, sizeof(maps_root));
	fs_art_draw_glass_panel(art, L.left_x, L.sec1_y, L.col_w, L.sec1_h, 10.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "SHARED GAME MAPS\\ DIRECTORY & IMPORTERS",
		L.left_x + 14.0f * L.s, L.sec1_y + 9.0f * L.s, su_px(13.0f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.col_w - 28.0f * L.s);
	snprintf(line, sizeof(line), "Root: %s", maps_root);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L.left_x + 14.0f * L.s, L.sec1_y + 29.0f * L.s, su_px(11.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, L.col_w - 28.0f * L.s);
	snprintf(line, sizeof(line), "maps/: %d   |   custom_maps/: %d   |   mcc_maps/: %d",
		st->xbox_maps_count, st->custom_maps_count, st->mcc_maps_count);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L.left_x + 14.0f * L.s, L.sec1_y + 49.0f * L.s, su_px(11.5f, L.s), T->pri_r, T->pri_g, T->pri_b, 255, L.col_w - 28.0f * L.s);
	snprintf(line, sizeof(line), "stubbs_maps/: %d   |   yelo_maps/: %d   |   spv34_maps/: %d",
		st->stubbs_maps_count, st->yelo_maps_count, st->spv3_maps_count);
	fs_art_draw_text(art, FS_FONT_REGULAR, line,
		L.left_x + 14.0f * L.s, L.sec1_y + 68.0f * L.s, su_px(11.5f, L.s), 52, 211, 153, 255, L.col_w - 28.0f * L.s);
	{
		int ws_manual = (cfg && cfg->workshop_dir_override[0] != '\0');
		float ws_y = L.sec1_y + 88.0f * L.s;
		float ws_h = 22.0f * L.s;
		float auto_w = ws_manual ? 54.0f * L.s : 0.0f;
		float set_w = 132.0f * L.s;
		float set_x = L.left_x + L.col_w - 14.0f * L.s - set_w;
		float auto_x = set_x - auto_w - (ws_manual ? 6.0f * L.s : 0.0f);
		float text_max = (ws_manual ? auto_x : set_x) - (L.left_x + 22.0f * L.s);
		char ws_line[220];
		snprintf(ws_line, sizeof(ws_line), "Workshop (976730, %s): %s [H3:%d | ODST:%d]",
			ws_manual ? "Manual" : "Auto",
			st->workshop_root_path[0] ? st->workshop_root_path : "Not Detected",
			st->workshop_h3_mods, st->workshop_odst_mods);
		fs_art_draw_text(art, FS_FONT_REGULAR, ws_line,
			L.left_x + 14.0f * L.s, ws_y + 3.0f * L.s, su_px(10.5f, L.s), 245, 166, 35, 255, text_max);
		if (ws_manual)
			fs_art_pill_button(art, auto_x, ws_y, auto_w, ws_h, "AUTO",
				pt_in(mx, my, auto_x, ws_y, auto_w, ws_h), 0, T->sec_r, T->sec_g, T->sec_b, su_px(9.0f, L.s));
		fs_art_pill_button(art, set_x, ws_y, set_w, ws_h, "SET WORKSHOP DIR",
			pt_in(mx, my, set_x, ws_y, set_w, ws_h), 0, 245, 166, 35, su_px(9.0f, L.s));
		{
			int mcc_manual = (cfg && cfg->mcc_root_override[0] != '\0');
			float mcc_y = ws_y + 25.0f * L.s;
			float mcc_auto_w = mcc_manual ? 54.0f * L.s : 0.0f;
			float mcc_auto_x = set_x - mcc_auto_w - (mcc_manual ? 6.0f * L.s : 0.0f);
			float mcc_text_max = (mcc_manual ? mcc_auto_x : set_x) - (L.left_x + 22.0f * L.s);
			char mcc_line[220];
			snprintf(mcc_line, sizeof(mcc_line), "MCC (%s): %s [H2:%s]",
				mcc_manual ? "Manual" : "Auto",
				mcc_manual ? cfg->mcc_root_override : (st->mcc_root_path[0] ? st->mcc_root_path : "Not Detected"),
				st->h2_mcc_ready ? "READY" : "NOT SET");
			fs_art_draw_text(art, FS_FONT_REGULAR, mcc_line,
				L.left_x + 14.0f * L.s, mcc_y + 3.0f * L.s, su_px(10.5f, L.s),
				st->h2_mcc_ready ? 52 : 245, st->h2_mcc_ready ? 211 : 184, st->h2_mcc_ready ? 153 : 61, 255, mcc_text_max);
			if (mcc_manual)
				fs_art_pill_button(art, mcc_auto_x, mcc_y, mcc_auto_w, ws_h, "AUTO",
					pt_in(mx, my, mcc_auto_x, mcc_y, mcc_auto_w, ws_h), 0, T->sec_r, T->sec_g, T->sec_b, su_px(9.0f, L.s));
			fs_art_pill_button(art, set_x, mcc_y, set_w, ws_h, "SET MCC DIR",
				pt_in(mx, my, set_x, mcc_y, set_w, ws_h), 0, 56, 189, 248, su_px(9.0f, L.s));
		}
	}

	fs_art_button(art, L.bx, L.by1, L.bw, L.bh1, "IMPORT MAPS FOLDER",
		pt_in(mx, my, L.bx, L.by1, L.bw, L.bh1), 0, T->pri_r, T->pri_g, T->pri_b, su_px(10.5f, L.s));
	fs_art_button(art, L.bx + L.bw + 10.0f * L.s, L.by1, L.bw, L.bh1, "IMPORT XBOX .ISO",
		pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by1, L.bw, L.bh1), 0, 34, 197, 94, su_px(10.5f, L.s));
	fs_art_button(art, L.bx, L.by2, L.bw, L.bh1, "IMPORT SPV3.4 (.ZIP)",
		pt_in(mx, my, L.bx, L.by2, L.bw, L.bh1), 0, 167, 139, 250, su_px(10.5f, L.s));
	fs_art_button(art, L.bx + L.bw + 10.0f * L.s, L.by2, L.bw, L.bh1, "SYNC / IMPORT SPV3.4",
		pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by2, L.bw, L.bh1), 0, 192, 132, 252, su_px(10.5f, L.s));
	fs_art_button(art, L.bx, L.by3, L.bw, L.bh3, "IMPORT STUBBS PC",
		pt_in(mx, my, L.bx, L.by3, L.bw, L.bh3), 0, 20, 184, 166, su_px(10.5f, L.s));
	fs_art_button(art, L.bx + L.bw + 10.0f * L.s, L.by3, L.bw, L.bh3, "IMPORT STUBBS .ISO",
		pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by3, L.bw, L.bh3), 1, 52, 211, 153, su_px(10.5f, L.s));
	fs_art_button(art, L.bx, L.by4, L.bw, L.bh3, "MIGRATE LEGACY MAPS",
		pt_in(mx, my, L.bx, L.by4, L.bw, L.bh3), 0, T->sec_r, T->sec_g, T->sec_b, su_px(10.5f, L.s));
	fs_art_button(art, L.bx + L.bw + 10.0f * L.s, L.by4, L.bw, L.bh3, "+ ADD CUSTOM .EXE",
		pt_in(mx, my, L.bx + L.bw + 10.0f * L.s, L.by4, L.bw, L.bh3), 0, 245, 166, 35, su_px(10.5f, L.s));

	/* Section 2: Hub Card Visibility Toggles */
	fs_art_draw_glass_panel(art, L.right_x, L.sec1_y, L.col_w, L.sec1_h, 10.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "GAMES & TOOLS VISIBILITY (FABERSUITE.TOML)",
		L.right_x + 14.0f * L.s, L.sec1_y + 9.0f * L.s, su_px(13.0f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.col_w - 28.0f * L.s);
	{
		int row_idx = 0;
		for (i = FS_ED_OPENFORGE; i < FS_EDITION_COUNT; i++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(i);
			int vis = fs_edition_is_visible(i, cfg);
			float ry = L.ty + (float)row_idx * L.toggle_row_h;
			float rh = L.toggle_row_h - 3.0f * L.s;
			int hov = pt_in(mx, my, L.tx, ry, L.col_w - 28.0f * L.s, rh);
			unsigned char ar, ag, ab;
			float tg_h = 15.0f * L.s;
			fs_art_edition_accent(i, &ar, &ag, &ab);
			fs_art_draw_rounded_box(art, L.tx, ry, L.col_w - 28.0f * L.s, rh, 6.0f * L.s,
				hov ? T->surf_r : T->chrome_r, hov ? T->surf_g : T->chrome_g, hov ? T->surf_b : T->chrome_b, 224);
			fs_art_draw_toggle(art, L.tx + 6.0f * L.s, ry + (rh - tg_h) * 0.5f, 30.0f * L.s, tg_h, vis, hov, ar, ag, ab);
			fs_art_draw_text(art, FS_FONT_REGULAR, ed->title,
				L.tx + 44.0f * L.s, ry + (rh - 13.0f * L.s) * 0.5f - 1.0f, su_px(12.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.col_w - 146.0f * L.s);
			fs_art_draw_text(art, FS_FONT_BOLD, vis ? "SHOWN" : "HIDDEN",
				L.right_x + L.col_w - 78.0f * L.s, ry + (rh - 11.0f * L.s) * 0.5f - 1.0f, su_px(10.5f, L.s),
				vis ? 52 : T->mut_r, vis ? 211 : T->mut_g, vis ? 153 : T->mut_b, 255, 64.0f * L.s);
			row_idx++;
		}
	}

	/* Section 3: Modding Tools Manager (Mantle CS Portable) */
	fs_art_draw_glass_panel(art, L.left_x, L.sec2_y, L.inner_w, L.sec2_h, 10.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 232, T->border_r, T->border_g, T->border_b, 190, 0);
	fs_art_draw_text(art, FS_FONT_BOLD, "MODDING TOOLS (MANTLE CS PORTABLE  |  USE + ADD CUSTOM .EXE ON PLAY FOR OTHER BUILDS)",
		L.left_x + 14.0f * L.s, L.sec2_y + 9.0f * L.s, su_px(12.0f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, L.inner_w - 28.0f * L.s);

	{
		int ed_idx = FS_ED_MANTLECS;
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &rt[ed_idx];
		float row_y = L.row_base_y;
		float row_w = L.inner_w - 28.0f * L.s;
		float btn_y = row_y + (L.row_h - L.btn_h) * 0.5f;
		float gap = 6.0f * L.s;
		float b1 = L.left_x + 14.0f * L.s + row_w - 14.0f * L.s - L.btn_w * 4.0f - gap * 3.0f;
		float b2 = b1 + L.btn_w + gap;
		float b3 = b2 + L.btn_w + gap;
		float b4 = b3 + L.btn_w + gap;
		int is_beta = (cfg && _stricmp(cfg->mantlecs_channel, "beta") == 0);
		float ch_w = 110.0f * L.s;
		float ch_x = b1 - ch_w - 8.0f * L.s;
		unsigned char ar, ag, ab;
		char meta[192];

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_glass_panel(art, L.left_x + 14.0f * L.s, row_y, row_w, L.row_h, 9.0f * L.s,
			T->surf_r, T->surf_g, T->surf_b, 235, ar, ag, ab, 155, 0);
		fs_art_draw_text(art, FS_FONT_BOLD, ed->title,
			L.left_x + 26.0f * L.s, row_y + 8.0f * L.s, su_px(13.5f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, 204.0f * L.s);
		fs_art_draw_pill(art, L.left_x + 236.0f * L.s, row_y + 8.0f * L.s, 108.0f * L.s, 18.0f * L.s,
			r->installed ? "READY" : "NOT INSTALLED",
			T->chrome_r, T->chrome_g, T->chrome_b, 230,
			r->installed ? 34 : 110, r->installed ? 197 : 128, r->installed ? 94 : 150, 210,
			r->installed ? 52 : T->mut_r, r->installed ? 211 : T->mut_g, r->installed ? 153 : T->mut_b, 1, su_px(9.5f, L.s));
		snprintf(meta, sizeof(meta), "Portable .exe (%s)  |  Installed: %s",
			is_beta ? "Beta" : "Stable",
			r->installed_version[0] ? r->installed_version : "none");
		fs_art_draw_text(art, FS_FONT_REGULAR, meta,
			L.left_x + 26.0f * L.s, row_y + L.row_h * 0.56f, su_px(11.0f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, ch_x - L.left_x - 36.0f * L.s);
		fs_art_pill_button(art, ch_x, btn_y, ch_w, L.btn_h, is_beta ? "CH: BETA" : "CH: STABLE",
			pt_in(mx, my, ch_x, btn_y, ch_w, L.btn_h), is_beta, ar, ag, ab, su_px(10.0f, L.s));
		fs_art_button(art, b1, btn_y, L.btn_w, L.btn_h, "DOWNLOAD", pt_in(mx, my, b1, btn_y, L.btn_w, L.btn_h), 0, T->pri_r, T->pri_g, T->pri_b, su_px(10.0f, L.s));
		fs_art_button(art, b2, btn_y, L.btn_w, L.btn_h, "CHECK UPDATE", pt_in(mx, my, b2, btn_y, L.btn_w, L.btn_h), 0, T->sec_r, T->sec_g, T->sec_b, su_px(10.0f, L.s));
		fs_art_button(art, b3, btn_y, L.btn_w, L.btn_h, "WEBSITE", pt_in(mx, my, b3, btn_y, L.btn_w, L.btn_h), 0, ar, ag, ab, su_px(10.0f, L.s));
		if (r->installed)
			fs_art_button(art, b4, btn_y, L.btn_w, L.btn_h, "UNINSTALL", pt_in(mx, my, b4, btn_y, L.btn_w, L.btn_h), 0, 239, 68, 68, su_px(10.0f, L.s));
	}

	/* Status banner */
	fs_art_draw_glass_panel(art, L.left_x, y + h - 38.0f * L.s, L.inner_w, 28.0f * L.s, 8.0f * L.s,
		T->panel_r, T->panel_g, T->panel_b, 240,
		st->status_ok ? 52 : T->sec_r, st->status_ok ? 211 : T->sec_g, st->status_ok ? 153 : T->sec_b, 185, 0);
	fs_art_draw_text(art, FS_FONT_REGULAR,
		st->status_msg[0] ? st->status_msg : "Use IMPORT MAPS FOLDER / XBOX .ISO or IMPORT SPV3 above to populate GAME MAPS\\.",
		L.left_x + 12.0f * L.s, y + h - 31.0f * L.s, su_px(12.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, L.inner_w - 24.0f * L.s);

	/* Live Background Import Progress Overlay Card */
	if (fs_setup_is_busy(st) || st->preview_progress)
	{
		char title[96], stage[96], cur_file[160], pct_lbl[32], bdone_s[32], btot_s[32], stats_line[192], file_line[192];
		int f_done = 0, f_tot = 0, cancelling = 0;
		unsigned long long b_done = 0ULL, b_tot = 0ULL;
		unsigned long elapsed_s = 0UL;
		float frac = -1.0f;
		float cx, cy, cw, ch, cbx, cby, cbw, cbh;
		float bar_x, bar_y, bar_w, bar_h;

		if (st->preview_progress && !fs_setup_is_busy(st))
		{
			snprintf(title, sizeof(title), "IMPORTING HALO SPV3.4 (.ZIP)");
			snprintf(stage, sizeof(stage), "INFLATING + CRC-32...");
			snprintf(cur_file, sizeof(cur_file), "spv3a10.yelo");
			f_done = 7;
			f_tot = 24;
			b_done = 1589137899ULL;
			b_tot = 4509715660ULL;
			frac = 0.352f;
			elapsed_s = 42UL;
		}
		else
		{
#ifdef _WIN32
			if (st->job_lock) EnterCriticalSection((CRITICAL_SECTION *)st->job_lock);
			snprintf(title, sizeof(title), "%s", st->job_title);
			snprintf(stage, sizeof(stage), "%s", st->job_stage);
			snprintf(cur_file, sizeof(cur_file), "%s", st->job_file);
			f_done = st->job_files_done;
			f_tot = st->job_files_total;
			b_done = st->job_bytes_done;
			b_tot = st->job_bytes_total;
			frac = st->job_fraction;
			elapsed_s = (GetTickCount() - st->job_started_ms) / 1000UL;
			cancelling = st->job_cancel ? 1 : 0;
			if (st->job_lock) LeaveCriticalSection((CRITICAL_SECTION *)st->job_lock);
#endif
		}

		compute_progress_card_rect(x, y, w, h, L.s, &cx, &cy, &cw, &ch, &cbx, &cby, &cbw, &cbh);
		fs_art_draw_rounded_box(art, x + 2.0f * L.s, y + 2.0f * L.s, w - 4.0f * L.s, h - 4.0f * L.s,
			12.0f * L.s, T->bg_r, T->bg_g, T->bg_b, 192);
		fs_art_draw_glass_panel(art, cx, cy, cw, ch, 12.0f * L.s,
			T->chrome_r, T->chrome_g, T->chrome_b, 252, T->pri_r, T->pri_g, T->pri_b, 235, 1);
		fs_art_draw_ce_brackets(art, cx + 6.0f * L.s, cy + 6.0f * L.s, cw - 12.0f * L.s, ch - 12.0f * L.s,
			16.0f * L.s, 2.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 210);

		fs_art_draw_text(art, FS_FONT_HALO, title[0] ? title : "IMPORTING CONTENT...",
			cx + 24.0f * L.s, cy + 20.0f * L.s, su_px(18.0f, L.s), T->pri_r, T->pri_g, T->pri_b, 255, cw - 165.0f * L.s);
		if (frac >= 0.0f)
			snprintf(pct_lbl, sizeof(pct_lbl), "%.1f%%", (double)(frac * 100.0f));
		else
			snprintf(pct_lbl, sizeof(pct_lbl), "WORKING...");
		fs_art_draw_pill(art, cx + cw - 134.0f * L.s, cy + 19.0f * L.s, 110.0f * L.s, 26.0f * L.s, pct_lbl,
			T->panel_r, T->panel_g, T->panel_b, 240, T->sec_r, T->sec_g, T->sec_b, 220, T->sec_r, T->sec_g, T->sec_b, 1, su_px(11.5f, L.s));

		fs_art_draw_text(art, FS_FONT_BOLD, stage[0] ? stage : "Working...",
			cx + 24.0f * L.s, cy + 58.0f * L.s, su_px(13.0f, L.s), T->txt_r, T->txt_g, T->txt_b, 255, cw - 48.0f * L.s);

		/* Progress Bar Track & Illuminated Fill */
		bar_x = cx + 24.0f * L.s;
		bar_y = cy + 86.0f * L.s;
		bar_w = cw - 48.0f * L.s;
		bar_h = 24.0f * L.s;
		fs_art_draw_rounded_box(art, bar_x, bar_y, bar_w, bar_h, 7.0f * L.s, T->surf_r, T->surf_g, T->surf_b, 240);
		fs_art_draw_rounded_outline(art, bar_x, bar_y, bar_w, bar_h, 7.0f * L.s, T->border_r, T->border_g, T->border_b, 210);
		if (frac >= 0.0f)
		{
			float fill_w = (bar_w - 6.0f * L.s) * (frac > 1.0f ? 1.0f : frac);
			if (fill_w > 6.0f * L.s)
			{
				fs_art_draw_rounded_box(art, bar_x + 3.0f * L.s, bar_y + 3.0f * L.s, fill_w, bar_h - 6.0f * L.s, 5.0f * L.s, T->pri_r, T->pri_g, T->pri_b, 235);
				fs_art_draw_visor_bar(art, bar_x + 4.0f * L.s, bar_y + 4.0f * L.s, fill_w - 2.0f * L.s, 4.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 220);
			}
		}
		else
		{
			float seg_w = (bar_w - 6.0f * L.s) * 0.28f;
			float span = (bar_w - 6.0f * L.s) - seg_w;
			float t = 0.5f;
#ifdef _WIN32
			t = (float)((GetTickCount() % 1400UL) / 1400.0);
#endif
			fs_art_draw_rounded_box(art, bar_x + 3.0f * L.s + span * t, bar_y + 3.0f * L.s, seg_w, bar_h - 6.0f * L.s, 5.0f * L.s, T->pri_r, T->pri_g, T->pri_b, 220);
			fs_art_draw_visor_bar(art, bar_x + 4.0f * L.s + span * t, bar_y + 4.0f * L.s, seg_w - 2.0f * L.s, 4.0f * L.s, T->sec_r, T->sec_g, T->sec_b, 210);
		}

		snprintf(file_line, sizeof(file_line), "Current: %s", cur_file[0] ? cur_file : "Preparing files...");
		fs_art_draw_text(art, FS_FONT_REGULAR, file_line,
			cx + 24.0f * L.s, cy + 122.0f * L.s, su_px(12.5f, L.s), T->mut_r, T->mut_g, T->mut_b, 255, cw - 48.0f * L.s);

		if (b_tot > 0ULL)
		{
			format_bytes_human(b_done, bdone_s, sizeof(bdone_s));
			format_bytes_human(b_tot, btot_s, sizeof(btot_s));
			if (f_tot > 0)
				snprintf(stats_line, sizeof(stats_line), "%s / %s   |   %d / %d files   |   Elapsed %lu:%02lu",
					bdone_s, btot_s, f_done, f_tot, elapsed_s / 60UL, elapsed_s % 60UL);
			else
				snprintf(stats_line, sizeof(stats_line), "%s / %s   |   Elapsed %lu:%02lu",
					bdone_s, btot_s, elapsed_s / 60UL, elapsed_s % 60UL);
		}
		else if (b_done > 0ULL)
		{
			format_bytes_human(b_done, bdone_s, sizeof(bdone_s));
			snprintf(stats_line, sizeof(stats_line), "%s downloaded   |   Elapsed %lu:%02lu",
				bdone_s, elapsed_s / 60UL, elapsed_s % 60UL);
		}
		else if (f_tot > 0)
		{
			snprintf(stats_line, sizeof(stats_line), "%d / %d files   |   Elapsed %lu:%02lu",
				f_done, f_tot, elapsed_s / 60UL, elapsed_s % 60UL);
		}
		else
		{
			snprintf(stats_line, sizeof(stats_line), "Scanning files...   |   Elapsed %lu:%02lu",
				elapsed_s / 60UL, elapsed_s % 60UL);
		}
		fs_art_draw_text(art, FS_FONT_BOLD, stats_line,
			cx + 24.0f * L.s, cy + 146.0f * L.s, su_px(12.5f, L.s), T->sec_r, T->sec_g, T->sec_b, 255, cw - 48.0f * L.s);

		fs_art_pill_button(art, cbx, cby, cbw, cbh, cancelling ? "CANCELLING..." : "CANCEL IMPORT",
			pt_in(mx, my, cbx, cby, cbw, cbh), 0, 220, 48, 60, su_px(11.5f, L.s));
	}
}
