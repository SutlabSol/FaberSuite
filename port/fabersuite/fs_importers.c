#include "fs_importers.h"
#include "fs_editions.h"
#include "xiso.h"
#include "spv3_extractor.h"
#include "stubbs_iso.h"
#include "zlib_prefixed.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#endif

static void imp_normalize_maps_root(char *path, size_t cap)
{
#ifdef _WIN32
	static const char *const k_kids[] = {
		"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps",
		"spv34_maps", "spv3_maps", "halo2_xbox", "halo3_xbox360",
		"halo3_odst_xbox360", "halo_reach_xbox360", NULL
	};
	char parent[640], *sl, *sl2;
	size_t n;
	int i, hit = 0;
	if (!path || !path[0]) return;
	n = strlen(path);
	while (n > 3 && (path[n - 1] == '\\' || path[n - 1] == '/'))
		path[--n] = '\0';
	snprintf(parent, sizeof(parent), "%s", path);
	sl = strrchr(parent, '\\');
	sl2 = strrchr(parent, '/');
	if (sl2 && (!sl || sl2 > sl)) sl = sl2;
	if (!sl || sl == parent || (sl == parent + 2 && parent[1] == ':')) return;
	for (i = 0; k_kids[i]; i++)
	{
		if (_stricmp(sl + 1, k_kids[i]) == 0) { hit = 1; break; }
	}
	if (!hit) return;
	*sl = '\0';
	if (GetFileAttributesA(parent) != INVALID_FILE_ATTRIBUTES)
		snprintf(path, cap, "%s", parent);
#else
	(void)path; (void)cap;
#endif
}

static void imp_normalize_mcc_root(char *path, size_t cap)
{
#ifdef _WIN32
	static const char *const k_kids[] = {
		"halo1", "halo2", "halo3", "halo3odst", "haloreach",
		"maps", "h2_maps_win64_dx11", NULL
	};
	static const char *const k_sibs[] = { "halo1", "halo2", "halo3", "halo3odst", "haloreach", NULL };
	int step, i;
	size_t n;
	if (!path || !path[0]) return;
	n = strlen(path);
	while (n > 3 && (path[n - 1] == '\\' || path[n - 1] == '/'))
		path[--n] = '\0';
	for (step = 0; step < 2; step++)
	{
		char parent[640], *sl, *sl2;
		int hit = 0, sib = 0;
		snprintf(parent, sizeof(parent), "%s", path);
		sl = strrchr(parent, '\\');
		sl2 = strrchr(parent, '/');
		if (sl2 && (!sl || sl2 > sl)) sl = sl2;
		if (!sl || sl == parent || (sl == parent + 2 && parent[1] == ':')) break;
		for (i = 0; k_kids[i]; i++)
			if (_stricmp(sl + 1, k_kids[i]) == 0) { hit = 1; break; }
		if (!hit) break;
		*sl = '\0';
		for (i = 0; k_sibs[i]; i++)
		{
			char probe[680];
			DWORD attr;
			snprintf(probe, sizeof(probe), "%s\\%s", parent, k_sibs[i]);
			attr = GetFileAttributesA(probe);
			if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
			{ sib = 1; break; }
		}
		if (!sib) break;
		snprintf(path, cap, "%s", parent);
	}
#else
	(void)path; (void)cap;
#endif
}

static void imp_maps_root(const char *suite_root, const struct fs_config *cfg, char *out, size_t cap)
{
	const char *m = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS";
	if ((m[0] && m[1] == ':') || m[0] == '\\' || m[0] == '/')
		snprintf(out, cap, "%s", m);
	else
		snprintf(out, cap, "%s\\%s", suite_root, m);
	imp_normalize_maps_root(out, cap);
}

static void imp_emit_progress(
	fs_import_progress_fn cb,
	void *user,
	const char *stage,
	const char *current_file,
	int files_done,
	int files_total,
	unsigned long long bytes_done,
	unsigned long long bytes_total,
	float fraction)
{
	struct fs_import_progress pr;
	if (!cb)
		return;
	memset(&pr, 0, sizeof(pr));
	if (stage) snprintf(pr.stage, sizeof(pr.stage), "%s", stage);
	if (current_file) snprintf(pr.current_file, sizeof(pr.current_file), "%s", current_file);
	pr.files_done = files_done;
	pr.files_total = files_total;
	pr.bytes_done = bytes_done;
	pr.bytes_total = bytes_total;
	if (fraction >= 0.0f)
	{
		if (fraction > 1.0f) fraction = 1.0f;
		pr.fraction = fraction;
	}
	else if (bytes_total > 0ULL)
	{
		double f = (double)bytes_done / (double)bytes_total;
		pr.fraction = (f > 1.0) ? 1.0f : (float)f;
	}
	else if (files_total > 0)
	{
		double f = (double)files_done / (double)files_total;
		pr.fraction = (f > 1.0) ? 1.0f : (float)f;
	}
	else
	{
		pr.fraction = -1.0f;
	}
	cb(&pr, user);
}

static int imp_ends_with_ci(const char *s, const char *suffix)
{
	size_t sl, xl;
	if (!s || !suffix) return 0;
	sl = strlen(s);
	xl = strlen(suffix);
	if (sl < xl) return 0;
	return _stricmp(s + (sl - xl), suffix) == 0;
}

static void imp_normalize_slash(char *s, char sep)
{
	size_t i;
	if (!s) return;
	for (i = 0; s[i]; i++)
	{
		if (s[i] == '/' || s[i] == '\\')
			s[i] = sep;
	}
}

static void imp_trim_trailing_seps(char *s)
{
	size_t n;
	if (!s) return;
	n = strlen(s);
	while (n > 3 && (s[n - 1] == '\\' || s[n - 1] == '/'))
		s[--n] = '\0';
}

static int imp_paths_equal_ci(const char *a, const char *b)
{
	char na[600], nb[600];
	if (!a || !b) return 0;
	snprintf(na, sizeof(na), "%s", a);
	snprintf(nb, sizeof(nb), "%s", b);
	imp_normalize_slash(na, '\\');
	imp_normalize_slash(nb, '\\');
	imp_trim_trailing_seps(na);
	imp_trim_trailing_seps(nb);
	return _stricmp(na, nb) == 0;
}

#ifdef _WIN32
static void imp_ensure_dir_tree(const char *path, int is_file_path)
{
	char tmp[600];
	size_t i;
	snprintf(tmp, sizeof(tmp), "%s", path);
	imp_normalize_slash(tmp, '\\');
	for (i = 0; tmp[i]; i++)
	{
		if (tmp[i] == '\\' && i > 2)
		{
			tmp[i] = '\0';
			CreateDirectoryA(tmp, NULL);
			tmp[i] = '\\';
		}
	}
	if (!is_file_path)
		CreateDirectoryA(tmp, NULL);
}

struct imp_copy_cb_ctx
{
	fs_import_progress_fn cb;
	void *user;
	volatile long *cancel_flag;
	const char *stage;
	const char *file_label;
	int files_done;
	int files_total;
	unsigned long long base_done;
	unsigned long long total_bytes;
	BOOL cancel_win32;
};

static DWORD CALLBACK imp_win32_copy_progress(
	LARGE_INTEGER TotalFileSize,
	LARGE_INTEGER TotalBytesTransferred,
	LARGE_INTEGER StreamSize,
	LARGE_INTEGER StreamBytesTransferred,
	DWORD dwStreamNumber,
	DWORD dwCallbackReason,
	HANDLE hSourceFile,
	HANDLE hDestinationFile,
	LPVOID lpData)
{
	struct imp_copy_cb_ctx *ctx = (struct imp_copy_cb_ctx *)lpData;
	(void)TotalFileSize; (void)StreamSize; (void)StreamBytesTransferred;
	(void)dwStreamNumber; (void)dwCallbackReason; (void)hSourceFile; (void)hDestinationFile;
	if (!ctx) return PROGRESS_CONTINUE;
	if (ctx->cancel_flag && *ctx->cancel_flag)
	{
		ctx->cancel_win32 = TRUE;
		return PROGRESS_CANCEL;
	}
	if (ctx->cb)
	{
		unsigned long long cur_done = ctx->base_done + (unsigned long long)TotalBytesTransferred.QuadPart;
		imp_emit_progress(ctx->cb, ctx->user, ctx->stage, ctx->file_label,
			ctx->files_done, ctx->files_total, cur_done, ctx->total_bytes, -1.0f);
	}
	return PROGRESS_CONTINUE;
}

static int imp_copy_file_with_progress(
	const char *src,
	const char *dst,
	unsigned long long base_done,
	unsigned long long total_bytes,
	int files_done,
	int files_total,
	const char *stage,
	const char *file_label,
	fs_import_progress_fn cb,
	void *user,
	volatile long *cancel_flag,
	int *out_cancelled)
{
	struct imp_copy_cb_ctx ctx;
	DWORD attr;

	if (out_cancelled) *out_cancelled = 0;
	if (cancel_flag && *cancel_flag)
	{
		if (out_cancelled) *out_cancelled = 1;
		return 0;
	}
	imp_ensure_dir_tree(dst, 1);
	attr = GetFileAttributesA(dst);
	if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY))
		SetFileAttributesA(dst, attr & ~FILE_ATTRIBUTE_READONLY);

	memset(&ctx, 0, sizeof(ctx));
	ctx.cb = cb;
	ctx.user = user;
	ctx.cancel_flag = cancel_flag;
	ctx.stage = stage;
	ctx.file_label = file_label;
	ctx.files_done = files_done;
	ctx.files_total = files_total;
	ctx.base_done = base_done;
	ctx.total_bytes = total_bytes;
	ctx.cancel_win32 = FALSE;

	if (!CopyFileExA(src, dst, imp_win32_copy_progress, &ctx, &ctx.cancel_win32, 0))
	{
		if (ctx.cancel_win32 || (cancel_flag && *cancel_flag) || GetLastError() == ERROR_REQUEST_ABORTED)
		{
			DeleteFileA(dst);
			if (out_cancelled) *out_cancelled = 1;
		}
		return 0;
	}
	return 1;
}

struct imp_copy_item
{
	char src[600];
	char dst[600];
	char label[160];
	unsigned long long size;
};

struct imp_copy_list
{
	struct imp_copy_item *items;
	int count;
	int cap;
	unsigned long long total_bytes;
};

static int imp_copy_list_add(struct imp_copy_list *list, const char *src, const char *dst, const char *label, unsigned long long size)
{
	struct imp_copy_item *it;
	if (list->count >= list->cap)
	{
		int next_cap = list->cap ? list->cap * 2 : 32;
		struct imp_copy_item *grown = (struct imp_copy_item *)realloc(list->items, (size_t)next_cap * sizeof(*list->items));
		if (!grown) return 0;
		list->items = grown;
		list->cap = next_cap;
	}
	it = &list->items[list->count++];
	snprintf(it->src, sizeof(it->src), "%s", src);
	snprintf(it->dst, sizeof(it->dst), "%s", dst);
	snprintf(it->label, sizeof(it->label), "%s", label);
	it->size = size;
	list->total_bytes += size;
	return 1;
}

static void imp_copy_list_free(struct imp_copy_list *list)
{
	free(list->items);
	list->items = NULL;
	list->count = 0;
	list->cap = 0;
	list->total_bytes = 0ULL;
}

static void imp_collect_glob_ex(
	struct imp_copy_list *list,
	const char *src_dir,
	const char *dst_dir,
	const char *pattern,
	const char *label_prefix,
	int delta_only,
	int *out_skipped);

#ifdef _WIN32
static int imp_file_needs_update(const char *src, const char *dst)
{
	WIN32_FILE_ATTRIBUTE_DATA sa, da;
	unsigned long long ssz, dsz, stm, dtm, diff;
	if (!GetFileAttributesExA(src, GetFileExInfoStandard, &sa))
		return 0;
	if (sa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		return 0;
	if (!GetFileAttributesExA(dst, GetFileExInfoStandard, &da))
		return 1;
	if (da.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		return 1;
	ssz = ((unsigned long long)sa.nFileSizeHigh << 32) | (unsigned long long)sa.nFileSizeLow;
	dsz = ((unsigned long long)da.nFileSizeHigh << 32) | (unsigned long long)da.nFileSizeLow;
	if (ssz != dsz)
		return 1;
	stm = ((unsigned long long)sa.ftLastWriteTime.dwHighDateTime << 32) | (unsigned long long)sa.ftLastWriteTime.dwLowDateTime;
	dtm = ((unsigned long long)da.ftLastWriteTime.dwHighDateTime << 32) | (unsigned long long)da.ftLastWriteTime.dwLowDateTime;
	diff = (stm > dtm) ? (stm - dtm) : (dtm - stm);
	return (diff > 20000000ULL) ? 1 : 0; /* > 2s tolerance in 100ns FILETIME ticks */
}
#endif

static void imp_collect_glob_ex(
	struct imp_copy_list *list,
	const char *src_dir,
	const char *dst_dir,
	const char *pattern,
	const char *label_prefix,
	int delta_only,
	int *out_skipped)
{
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	snprintf(pat, sizeof(pat), "%s\\%s", src_dir, pattern);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return;
	do
	{
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			char s[600], d[600], lbl[160];
			unsigned long long fsz = ((unsigned long long)fd.nFileSizeHigh << 32) | (unsigned long long)fd.nFileSizeLow;
			snprintf(s, sizeof(s), "%s\\%s", src_dir, fd.cFileName);
			snprintf(d, sizeof(d), "%s\\%s", dst_dir, fd.cFileName);
			if (imp_paths_equal_ci(s, d))
			{
				if (out_skipped) (*out_skipped)++;
				continue;
			}
			if (delta_only && !imp_file_needs_update(s, d))
			{
				if (out_skipped) (*out_skipped)++;
				continue;
			}
			if (label_prefix && label_prefix[0])
				snprintf(lbl, sizeof(lbl), "%s/%s", label_prefix, fd.cFileName);
			else
				snprintf(lbl, sizeof(lbl), "%s", fd.cFileName);
			imp_copy_list_add(list, s, d, lbl, fsz);
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

static void imp_collect_glob(
	struct imp_copy_list *list,
	const char *src_dir,
	const char *dst_dir,
	const char *pattern,
	const char *label_prefix)
{
	imp_collect_glob_ex(list, src_dir, dst_dir, pattern, label_prefix, 0, NULL);
}

static int imp_execute_copy_list(
	const struct imp_copy_list *list,
	const char *stage,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	int *out_copied,
	int *out_cancelled)
{
	unsigned long long done_bytes = 0ULL;
	int i, copied = 0;

	if (out_copied) *out_copied = 0;
	if (out_cancelled) *out_cancelled = 0;
	for (i = 0; i < list->count; i++)
	{
		const struct imp_copy_item *it = &list->items[i];
		int cancelled = 0;
		imp_emit_progress(progress_cb, progress_user, stage, it->label,
			i, list->count, done_bytes, list->total_bytes, -1.0f);
		if (!imp_copy_file_with_progress(it->src, it->dst, done_bytes, list->total_bytes,
			i, list->count, stage, it->label, progress_cb, progress_user, cancel_flag, &cancelled))
		{
			if (cancelled)
			{
				if (out_cancelled) *out_cancelled = 1;
				return 0;
			}
			continue;
		}
		done_bytes += it->size;
		copied++;
		imp_emit_progress(progress_cb, progress_user, stage, it->label,
			i + 1, list->count, done_bytes, list->total_bytes, -1.0f);
	}
	if (out_copied) *out_copied = copied;
	return copied > 0 ? 1 : 0;
}

static int imp_count_dir_pattern(const char *dir, const char *pattern)
{
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	int n = 0;
	snprintf(pat, sizeof(pat), "%s\\%s", dir, pattern);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return 0;
	do
	{
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			n++;
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return n;
}
#endif

int fs_pick_file_dialog(const char *filter, const char *title, char *out_path, size_t cap)
{
#ifdef _WIN32
	OPENFILENAMEA ofn;
	if (!out_path || cap == 0) return 0;
	out_path[0] = '\0';
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.lpstrFilter = filter ? filter : "All Files (*.*)\0*.*\0";
	ofn.lpstrFile = out_path;
	ofn.nMaxFile = (DWORD)cap;
	ofn.lpstrTitle = title ? title : "Select File";
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	return GetOpenFileNameA(&ofn) ? 1 : 0;
#else
	(void)filter; (void)title; (void)out_path; (void)cap;
	return 0;
#endif
}

int fs_pick_folder_dialog(const char *title, char *out_path, size_t cap)
{
#ifdef _WIN32
	BROWSEINFOA bi;
	LPITEMIDLIST pidl;
	char disp[MAX_PATH] = "";
	if (!out_path || cap < MAX_PATH) return 0;
	out_path[0] = '\0';
	memset(&bi, 0, sizeof(bi));
	bi.lpszTitle = title ? title : "Select Folder";
	bi.pszDisplayName = disp;
	bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;
	pidl = SHBrowseForFolderA(&bi);
	if (!pidl) return 0;
	{
		BOOL ok = SHGetPathFromIDListA(pidl, out_path);
		CoTaskMemFree(pidl);
		return ok ? 1 : 0;
	}
#else
	(void)title; (void)out_path; (void)cap;
	return 0;
#endif
}

static void move_dir_contents_nocopy(const char *src_dir, const char *dst_dir, int *moved, int *skipped)
{
#ifdef _WIN32
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;

	CreateDirectoryA(dst_dir, NULL);
	snprintf(pat, sizeof(pat), "%s\\*", src_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return;
	do
	{
		char s[600], d[600];
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		snprintf(s, sizeof(s), "%s\\%s", src_dir, fd.cFileName);
		snprintf(d, sizeof(d), "%s\\%s", dst_dir, fd.cFileName);
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			move_dir_contents_nocopy(s, d, moved, skipped);
			RemoveDirectoryA(s);
		}
		else
		{
			if (GetFileAttributesA(d) != INVALID_FILE_ATTRIBUTES)
			{
				(*skipped)++;
			}
			else if (MoveFileExA(s, d, 0))
			{
				(*moved)++;
			}
			else
			{
				(*skipped)++;
			}
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
#else
	(void)src_dir; (void)dst_dir; (void)moved; (void)skipped;
#endif
}

int fs_migrate_legacy_maps_to_root(
	const char *suite_root,
	const struct fs_config *cfg,
	int *out_moved,
	int *out_skipped,
	char *msg_buf,
	size_t msg_sz)
{
	static const char *const k_legacy_dirs[] = {
		"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps", "spv34_maps", "spv3_maps"
	};
	char maps_root[600];
	int moved = 0, skipped = 0, i;

	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
#ifdef _WIN32
	CreateDirectoryA(maps_root, NULL);
#endif
	for (i = 0; i < 7; i++)
	{
		const char *bases[5];
		char b_root[600], b_maps[600], b_fce[600], b_ofg[600], b_stb[600];
		int bi;
		snprintf(b_root, sizeof(b_root), "%s\\%s", suite_root, k_legacy_dirs[i]);
		snprintf(b_maps, sizeof(b_maps), "%s\\MAPS\\%s", suite_root, k_legacy_dirs[i]);
		snprintf(b_fce, sizeof(b_fce), "%s\\Suite\\FaberCE\\%s", suite_root, k_legacy_dirs[i]);
		snprintf(b_ofg, sizeof(b_ofg), "%s\\Suite\\OpenForge\\%s", suite_root, k_legacy_dirs[i]);
		snprintf(b_stb, sizeof(b_stb), "%s\\Suite\\Stubbs\\%s", suite_root, k_legacy_dirs[i]);
		bases[0] = b_root;
		bases[1] = b_maps;
		bases[2] = b_fce;
		bases[3] = b_ofg;
		bases[4] = b_stb;
		for (bi = 0; bi < 5; bi++)
		{
#ifdef _WIN32
			DWORD attr = GetFileAttributesA(bases[bi]);
			if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
			{
				char dst[600];
				snprintf(dst, sizeof(dst), "%s\\%s", maps_root, k_legacy_dirs[i]);
				CreateDirectoryA(dst, NULL);
				if (_stricmp(bases[bi], dst) != 0)
				{
					move_dir_contents_nocopy(bases[bi], dst, &moved, &skipped);
					RemoveDirectoryA(bases[bi]);
				}
			}
#endif
		}
	}
#ifdef _WIN32
	{
		char leg_maps_dir[600];
		snprintf(leg_maps_dir, sizeof(leg_maps_dir), "%s\\MAPS", suite_root);
		if (_stricmp(leg_maps_dir, maps_root) != 0)
			RemoveDirectoryA(leg_maps_dir);
	}
#endif
	if (out_moved) *out_moved = moved;
	if (out_skipped) *out_skipped = skipped;
	if (msg_buf)
	{
		snprintf(msg_buf, msg_sz, "Legacy migration to GAME MAPS\\ complete: %d moved, %d kept/skipped",
			moved, skipped);
	}
	return 1;
}

struct imp_xiso_ctx
{
	fs_import_progress_fn cb;
	void *user;
	char last_file[160];
	int files_seen;
	unsigned long long last_done;
	unsigned long long last_total;
};

static void imp_xiso_progress_adapter(void *ctx_v, const char *file, unsigned long long done, unsigned long long total)
{
	struct imp_xiso_ctx *ctx = (struct imp_xiso_ctx *)ctx_v;
	if (!ctx || !ctx->cb)
		return;
	if (file && file[0] && _stricmp(ctx->last_file, file) != 0)
	{
		snprintf(ctx->last_file, sizeof(ctx->last_file), "%s", file);
		ctx->files_seen++;
	}
	ctx->last_done = done;
	ctx->last_total = total;
	imp_emit_progress(ctx->cb, ctx->user, "Extracting Halo Xbox .ISO...",
		file ? file : "maps", ctx->files_seen, 0, done, total,
		(total > 0ULL) ? (float)((double)done / (double)total) : 0.0f);
}

int fs_import_xbox_iso_ex(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	char maps_root[600], err[256] = "";
	struct imp_xiso_ctx ctx;

	if (!iso_path || !iso_path[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No .iso file specified");
		return 0;
	}
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
#ifdef _WIN32
	imp_ensure_dir_tree(maps_root, 0);
#endif
	memset(&ctx, 0, sizeof(ctx));
	ctx.cb = progress_cb;
	ctx.user = progress_user;
	imp_emit_progress(progress_cb, progress_user, "Reading Xbox .ISO disc image...", iso_path, 0, 0, 0ULL, 0ULL, -1.0f);

	if (xiso_extract_maps_ex(iso_path, maps_root, imp_xiso_progress_adapter, &ctx, cancel_flag, err, (int)sizeof(err)))
	{
		xiso_write_missing_loading_picture(iso_path, maps_root);
		imp_emit_progress(progress_cb, progress_user, "Extracted Halo Xbox maps", "maps\\ui.map",
			ctx.files_seen, ctx.files_seen,
			ctx.last_total ? ctx.last_total : ctx.last_done,
			ctx.last_total ? ctx.last_total : ctx.last_done, 1.0f);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Extracted Halo Xbox maps into %s\\maps", maps_root);
		return 1;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Failed reading Halo Xbox .iso image");
	return 0;
}

int fs_import_xbox_iso(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_import_xbox_iso_ex(iso_path, suite_root, cfg, NULL, NULL, NULL, msg_buf, msg_sz);
}

/* Direct ZIP fallback for pre-extracted SPV3 archives (ZIP64-aware). */

static uint16_t spz_r16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t spz_r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t spz_r64(const uint8_t *p) { return (uint64_t)spz_r32(p) | ((uint64_t)spz_r32(p + 4) << 32); }

static int spz_fseek64(FILE *f, uint64_t off, int whence)
{
#ifdef _WIN32
	return _fseeki64(f, (__int64)off, whence) == 0;
#else
	return fseeko(f, (off_t)off, whence) == 0;
#endif
}

static int spz_ftell64(FILE *f, uint64_t *out)
{
#ifdef _WIN32
	__int64 p = _ftelli64(f);
	if (p < 0) return 0;
	*out = (uint64_t)p;
	return 1;
#else
	off_t p = ftello(f);
	if (p < 0) return 0;
	*out = (uint64_t)p;
	return 1;
#endif
}

static int spz_name_safe(const char *p)
{
	const char *c;
	if (!p || !p[0] || p[0] == '/' || p[0] == '\\' || strchr(p, ':') != NULL)
		return 0;
	for (c = p; *c; )
	{
		if (c[0] == '.' && c[1] == '.' && (c[2] == '\0' || c[2] == '/' || c[2] == '\\'))
			return 0;
		while (*c && *c != '/' && *c != '\\') c++;
		while (*c == '/' || *c == '\\') c++;
	}
	return 1;
}

static int spz_classify_zip_entry(const char *raw_name, char *out_rel_dest, size_t cap, int *out_is_yelo)
{
	char norm[512];
	const char *leaf, *p;
	size_t i;

	if (out_is_yelo) *out_is_yelo = 0;
	if (!spz_name_safe(raw_name))
		return 0;
	snprintf(norm, sizeof(norm), "%s", raw_name);
	imp_normalize_slash(norm, '/');
	i = strlen(norm);
	if (i == 0 || norm[i - 1] == '/')
		return 0;
	if (strstr(norm, "/.git/") != NULL || strstr(norm, "/DEPRECATED/") != NULL)
		return 0;
	leaf = strrchr(norm, '/');
	leaf = leaf ? (leaf + 1) : norm;
	if (!leaf[0] || _stricmp(leaf, "CheApe.map") == 0)
		return 0;

	if (imp_ends_with_ci(leaf, ".yelo"))
	{
		if (out_is_yelo) *out_is_yelo = 1;
		snprintf(out_rel_dest, cap, "%s", leaf);
		return 1;
	}
	if (_stricmp(leaf, "bitmaps.map") == 0 || _stricmp(leaf, "sounds.map") == 0 || _stricmp(leaf, "loc.map") == 0 ||
		_stricmp(leaf, "doom.bin") == 0 || _stricmp(leaf, "photo.bin") == 0)
	{
		snprintf(out_rel_dest, cap, "%s", leaf);
		return 1;
	}
	if (imp_ends_with_ci(leaf, ".bik"))
	{
		snprintf(out_rel_dest, cap, "bink/%s", leaf);
		return 1;
	}
	for (p = norm; *p; p++)
	{
		if ((p == norm || p[-1] == '/') && _strnicmp(p, "controls/", 9) == 0)
		{
			snprintf(out_rel_dest, cap, "%s", p);
			return 1;
		}
	}
	if (imp_ends_with_ci(leaf, ".lua"))
	{
		p = strstr(norm, "chimera/lua/");
		if (!p) p = strstr(norm, "CHIMERA/LUA/");
		if (p)
		{
			snprintf(out_rel_dest, cap, "lua/scripts/%s", p + strlen("chimera/lua/"));
			return 1;
		}
		for (p = norm; *p; p++)
		{
			if ((p == norm || p[-1] == '/') && _strnicmp(p, "lua/", 4) == 0)
			{
				snprintf(out_rel_dest, cap, "%s", p);
				return 1;
			}
		}
	}
	return 0;
}

struct spz_entry_item
{
	char rel_dest[220];
	uint16_t method;
	uint64_t comp_size;
	uint64_t uncomp_size;
	uint64_t lfh_offset;
	int is_yelo;
};

static int extract_direct_spv3_zip(
	const char *zip_path,
	const char *spv3_dest,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	FILE *zf = NULL;
	uint64_t fsize = 0ULL, cd_size = 0ULL, cd_off = 0ULL, eocd_off = 0ULL, pos = 0ULL;
	size_t tail_len;
	long rel_off;
	uint8_t *tail = NULL, *cd_buf = NULL;
	int found_eocd = 0;
	struct spz_entry_item *items = NULL;
	int count = 0, cap = 0, yelo_count = 0, files_done = 0, i;
	uint64_t total_bytes = 0ULL, bytes_done = 0ULL;

	zf = fopen(zip_path, "rb");
	if (!zf)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Cannot open SPV3 .zip archive");
		return 0;
	}
	if (!spz_fseek64(zf, 0ULL, SEEK_END) || !spz_ftell64(zf, &fsize) || fsize < 22ULL)
	{
		fclose(zf);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Invalid SPV3 .zip archive");
		return 0;
	}

	tail_len = (fsize < 65560ULL) ? (size_t)fsize : 65560U;
	tail = (uint8_t *)malloc(tail_len);
	if (!tail || !spz_fseek64(zf, fsize - (uint64_t)tail_len, SEEK_SET) || fread(tail, 1, tail_len, zf) != tail_len)
	{
		free(tail); fclose(zf);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed reading SPV3 .zip footer");
		return 0;
	}
	for (rel_off = (long)tail_len - 22; rel_off >= 0; rel_off--)
	{
		if (spz_r32(tail + rel_off) == 0x06054B50UL)
		{
			uint16_t cmt = spz_r16(tail + rel_off + 20);
			if ((uint64_t)rel_off + 22ULL + (uint64_t)cmt == (uint64_t)tail_len)
			{
				eocd_off = fsize - (uint64_t)tail_len + (uint64_t)rel_off;
				cd_size = (uint64_t)spz_r32(tail + rel_off + 12);
				cd_off = (uint64_t)spz_r32(tail + rel_off + 16);
				found_eocd = 1;
				break;
			}
		}
	}
	free(tail);
	if (!found_eocd)
	{
		fclose(zf);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Invalid .zip directory header");
		return 0;
	}
	if (eocd_off >= 20ULL)
	{
		uint8_t loc[20], z64[56];
		if (spz_fseek64(zf, eocd_off - 20ULL, SEEK_SET) && fread(loc, 1, sizeof(loc), zf) == sizeof(loc) &&
			spz_r32(loc) == 0x07064B50UL)
		{
			uint64_t z64_off = spz_r64(loc + 8);
			if (z64_off + 56ULL <= eocd_off && spz_fseek64(zf, z64_off, SEEK_SET) &&
				fread(z64, 1, sizeof(z64), zf) == sizeof(z64) && spz_r32(z64) == 0x06064B50UL)
			{
				cd_size = spz_r64(z64 + 40);
				cd_off = spz_r64(z64 + 48);
			}
		}
	}
	if (cd_size == 0ULL || cd_size > 16ULL * 1024ULL * 1024ULL || cd_off + cd_size > fsize)
	{
		fclose(zf);
		if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3 .zip central directory corrupted");
		return 0;
	}

	cd_buf = (uint8_t *)malloc((size_t)cd_size);
	if (!cd_buf || !spz_fseek64(zf, cd_off, SEEK_SET) || fread(cd_buf, 1, (size_t)cd_size, zf) != (size_t)cd_size)
	{
		free(cd_buf); fclose(zf);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed reading SPV3 .zip central directory");
		return 0;
	}

	while (pos + 46ULL <= cd_size)
	{
		const uint8_t *rec = cd_buf + (size_t)pos;
		uint16_t method, nlen, xlen, clen;
		uint32_t c32, u32, l32;
		uint64_t c64, u64, l64;
		char raw_name[512], rel_dest[220];
		int is_yelo = 0;

		if (spz_r32(rec) != 0x02014B50UL) break;
		method = spz_r16(rec + 10);
		c32 = spz_r32(rec + 20);
		u32 = spz_r32(rec + 24);
		nlen = spz_r16(rec + 28);
		xlen = spz_r16(rec + 30);
		clen = spz_r16(rec + 32);
		l32 = spz_r32(rec + 42);
		if (pos + 46ULL + nlen + xlen + clen > cd_size) break;

		c64 = (uint64_t)c32;
		u64 = (uint64_t)u32;
		l64 = (uint64_t)l32;
		if (xlen >= 4)
		{
			const uint8_t *ex = rec + 46 + nlen;
			uint16_t ep = 0;
			while (ep + 4 <= xlen)
			{
				uint16_t tag = spz_r16(ex + ep);
				uint16_t esz = spz_r16(ex + ep + 2);
				if (ep + 4 + esz > xlen) break;
				if (tag == 0x0001u)
				{
					uint16_t zp = (uint16_t)(ep + 4);
					if (u32 == 0xFFFFFFFFUL && zp + 8 <= ep + 4 + esz) { u64 = spz_r64(ex + zp); zp += 8; }
					if (c32 == 0xFFFFFFFFUL && zp + 8 <= ep + 4 + esz) { c64 = spz_r64(ex + zp); zp += 8; }
					if (l32 == 0xFFFFFFFFUL && zp + 8 <= ep + 4 + esz) { l64 = spz_r64(ex + zp); }
				}
				ep = (uint16_t)(ep + 4 + esz);
			}
		}

		if (nlen < sizeof(raw_name))
		{
			memcpy(raw_name, rec + 46, nlen);
			raw_name[nlen] = '\0';
			if ((method == 0 || method == 8) && spz_classify_zip_entry(raw_name, rel_dest, sizeof(rel_dest), &is_yelo))
			{
				if (count >= cap)
				{
					int ncap = cap ? cap * 2 : 32;
					struct spz_entry_item *grown = (struct spz_entry_item *)realloc(items, (size_t)ncap * sizeof(*items));
					if (!grown) { free(items); free(cd_buf); fclose(zf); return 0; }
					items = grown;
					cap = ncap;
				}
				if (u64 > 2147483648ULL || total_bytes + u64 < total_bytes ||
					total_bytes + u64 > 16ULL * 1024ULL * 1024ULL * 1024ULL)
				{
					free(items); free(cd_buf); fclose(zf);
					if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3 archive exceeds safe extraction limit");
					return 0;
				}
				snprintf(items[count].rel_dest, sizeof(items[count].rel_dest), "%s", rel_dest);
				items[count].method = method;
				items[count].comp_size = c64;
				items[count].uncomp_size = u64;
				items[count].lfh_offset = l64;
				items[count].is_yelo = is_yelo;
				count++;
				total_bytes += u64;
				if (is_yelo) yelo_count++;
			}
		}
		pos += 46ULL + nlen + xlen + clen;
	}
	free(cd_buf);

	if (yelo_count == 0 || count == 0)
	{
		free(items);
		fclose(zf);
		if (msg_buf) snprintf(msg_buf, msg_sz, "No SPV3 data/manifest.bin or .yelo maps found inside .zip");
		return 0;
	}

	for (i = 0; i < count; i++)
	{
		const struct spz_entry_item *it = &items[i];
		uint8_t lfh[30], in_buf[65536], out_buf[65536];
		uint16_t ln, lx;
		char dst_path[600], part_path[620];
		FILE *of;
		int ok = 1;

		if (cancel_flag && *cancel_flag)
		{
			free(items); fclose(zf);
			if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3 import cancelled (completed files preserved).");
			return 0;
		}
		if (!spz_fseek64(zf, it->lfh_offset, SEEK_SET) || fread(lfh, 1, 30, zf) != 30 || spz_r32(lfh) != 0x04034B50UL)
		{
			free(items); fclose(zf);
			if (msg_buf) snprintf(msg_buf, msg_sz, "Corrupt SPV3 ZIP entry: %s", it->rel_dest);
			return 0;
		}
		ln = spz_r16(lfh + 26);
		lx = spz_r16(lfh + 28);
		if (!spz_fseek64(zf, it->lfh_offset + 30ULL + ln + lx, SEEK_SET))
		{
			free(items); fclose(zf);
			return 0;
		}
		snprintf(dst_path, sizeof(dst_path), "%s\\%s", spv3_dest, it->rel_dest);
		imp_normalize_slash(dst_path, '\\');
		snprintf(part_path, sizeof(part_path), "%s.part", dst_path);
#ifdef _WIN32
		imp_ensure_dir_tree(dst_path, 1);
#endif
		of = fopen(part_path, "wb");
		if (!of)
		{
			free(items); fclose(zf);
			if (msg_buf) snprintf(msg_buf, msg_sz, "Cannot write %s", dst_path);
			return 0;
		}

		imp_emit_progress(progress_cb, progress_user, "Extracting SPV3 .ZIP archive...", it->rel_dest,
			files_done, count, (unsigned long long)bytes_done, (unsigned long long)total_bytes, -1.0f);

		if (it->method == 0)
		{
			uint64_t left = it->uncomp_size;
			while (left > 0ULL)
			{
				size_t want = (left < sizeof(in_buf)) ? (size_t)left : sizeof(in_buf);
				if (cancel_flag && *cancel_flag) { ok = 0; break; }
				if (fread(in_buf, 1, want, zf) != want || fwrite(in_buf, 1, want, of) != want) { ok = 0; break; }
				left -= (uint64_t)want;
				bytes_done += (uint64_t)want;
				imp_emit_progress(progress_cb, progress_user, "Extracting SPV3 .ZIP archive...", it->rel_dest,
					files_done, count, (unsigned long long)bytes_done, (unsigned long long)total_bytes, -1.0f);
			}
		}
		else
		{
			z_stream zs;
			uint64_t comp_left = it->comp_size;
			uint64_t entry_written = 0ULL;
			int zrc = Z_OK;
			memset(&zs, 0, sizeof(zs));
			if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) ok = 0;
			else
			{
				while (ok && zrc != Z_STREAM_END)
				{
					if (cancel_flag && *cancel_flag) { ok = 0; break; }
					if (zs.avail_in == 0 && comp_left > 0ULL)
					{
						size_t want = (comp_left < sizeof(in_buf)) ? (size_t)comp_left : sizeof(in_buf);
						size_t got = fread(in_buf, 1, want, zf);
						if (got == 0) { ok = 0; break; }
						comp_left -= (uint64_t)got;
						zs.next_in = (Bytef *)in_buf;
						zs.avail_in = (uInt)got;
					}
					zs.next_out = (Bytef *)out_buf;
					zs.avail_out = (uInt)sizeof(out_buf);
					zrc = inflate(&zs, Z_NO_FLUSH);
					if (zrc != Z_OK && zrc != Z_STREAM_END && zrc != Z_BUF_ERROR) { ok = 0; break; }
					{
						size_t produced = sizeof(out_buf) - (size_t)zs.avail_out;
						if (produced > 0)
						{
							if (entry_written + (uint64_t)produced > it->uncomp_size + 4096ULL) { ok = 0; break; }
							if (fwrite(out_buf, 1, produced, of) != produced) { ok = 0; break; }
							entry_written += (uint64_t)produced;
							bytes_done += (uint64_t)produced;
							imp_emit_progress(progress_cb, progress_user, "Extracting SPV3 .ZIP archive...", it->rel_dest,
								files_done, count, (unsigned long long)bytes_done, (unsigned long long)total_bytes, -1.0f);
						}
						else if (zs.avail_in == 0 && comp_left == 0ULL && zrc != Z_STREAM_END)
						{
							ok = 0;
							break;
						}
					}
				}
				inflateEnd(&zs);
			}
		}
		fclose(of);
		if (!ok)
		{
			remove(part_path);
			free(items); fclose(zf);
			if (msg_buf)
				snprintf(msg_buf, msg_sz, (cancel_flag && *cancel_flag)
					? "SPV3 import cancelled (completed files preserved)."
					: "Failed extracting %s from SPV3 .zip", it->rel_dest);
			return 0;
		}
#ifdef _WIN32
		if (!MoveFileExA(part_path, dst_path, MOVEFILE_REPLACE_EXISTING))
		{
			DeleteFileA(dst_path);
			if (rename(part_path, dst_path) != 0)
			{
				remove(part_path);
				free(items); fclose(zf);
				if (msg_buf) snprintf(msg_buf, msg_sz, "Failed writing %s", dst_path);
				return 0;
			}
		}
#else
		remove(dst_path);
		if (rename(part_path, dst_path) != 0)
		{
			remove(part_path);
			free(items); fclose(zf);
			if (msg_buf) snprintf(msg_buf, msg_sz, "Failed writing %s", dst_path);
			return 0;
		}
#endif
		files_done++;
	}

	free(items);
	fclose(zf);
	if (msg_buf) snprintf(msg_buf, msg_sz, "Imported SPV3 (%d files, %d .yelo maps) into %s", files_done, yelo_count, spv3_dest);
	return 1;
}

#ifdef _WIN32
static void imp_collect_tree_delta(
	struct imp_copy_list *list,
	const char *src_dir,
	const char *dst_dir,
	const char *rel_prefix,
	int delta_only,
	int *out_skipped)
{
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	snprintf(pat, sizeof(pat), "%s\\*", src_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return;
	do
	{
		char s[600], d[600], rel[160];
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		if (_stricmp(fd.cFileName, ".git") == 0 || _stricmp(fd.cFileName, "DEPRECATED") == 0)
			continue;
		snprintf(s, sizeof(s), "%s\\%s", src_dir, fd.cFileName);
		snprintf(d, sizeof(d), "%s\\%s", dst_dir, fd.cFileName);
		if (rel_prefix && rel_prefix[0])
			snprintf(rel, sizeof(rel), "%s/%s", rel_prefix, fd.cFileName);
		else
			snprintf(rel, sizeof(rel), "%s", fd.cFileName);
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			imp_collect_tree_delta(list, s, d, rel, delta_only, out_skipped);
		}
		else
		{
			unsigned long long fsz = ((unsigned long long)fd.nFileSizeHigh << 32) | (unsigned long long)fd.nFileSizeLow;
			if (imp_paths_equal_ci(s, d))
			{
				if (out_skipped) (*out_skipped)++;
				continue;
			}
			if (delta_only && !imp_file_needs_update(s, d))
			{
				if (out_skipped) (*out_skipped)++;
				continue;
			}
			imp_copy_list_add(list, s, d, rel, fsz);
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

static void imp_collect_spv34_root_payload(
	struct imp_copy_list *list,
	const char *src_dir,
	const char *spv3_dest,
	int *out_skipped)
{
	char sub_s[600], sub_d[600];

	imp_collect_glob_ex(list, src_dir, spv3_dest, "*.yelo", "", 1, out_skipped);
	imp_collect_glob_ex(list, src_dir, spv3_dest, "bitmaps.map", "", 1, out_skipped);
	imp_collect_glob_ex(list, src_dir, spv3_dest, "sounds.map", "", 1, out_skipped);
	imp_collect_glob_ex(list, src_dir, spv3_dest, "loc.map", "", 1, out_skipped);
	imp_collect_glob_ex(list, src_dir, spv3_dest, "doom.bin", "", 1, out_skipped);
	imp_collect_glob_ex(list, src_dir, spv3_dest, "photo.bin", "", 1, out_skipped);

	snprintf(sub_s, sizeof(sub_s), "%s\\bink", src_dir);
	if (GetFileAttributesA(sub_s) != INVALID_FILE_ATTRIBUTES)
	{
		snprintf(sub_d, sizeof(sub_d), "%s\\bink", spv3_dest);
		imp_collect_glob_ex(list, sub_s, sub_d, "*.bik", "bink", 1, out_skipped);
	}
	snprintf(sub_s, sizeof(sub_s), "%s\\lua", src_dir);
	if (GetFileAttributesA(sub_s) != INVALID_FILE_ATTRIBUTES)
	{
		snprintf(sub_d, sizeof(sub_d), "%s\\lua", spv3_dest);
		imp_collect_tree_delta(list, sub_s, sub_d, "lua", 1, out_skipped);
	}
	snprintf(sub_s, sizeof(sub_s), "%s\\chimera\\lua", src_dir);
	if (GetFileAttributesA(sub_s) != INVALID_FILE_ATTRIBUTES)
	{
		snprintf(sub_d, sizeof(sub_d), "%s\\lua\\scripts", spv3_dest);
		imp_collect_tree_delta(list, sub_s, sub_d, "lua/scripts", 1, out_skipped);
	}
	snprintf(sub_s, sizeof(sub_s), "%s\\controls", src_dir);
	if (GetFileAttributesA(sub_s) != INVALID_FILE_ATTRIBUTES)
	{
		snprintf(sub_d, sizeof(sub_d), "%s\\controls", spv3_dest);
		imp_collect_tree_delta(list, sub_s, sub_d, "controls", 1, out_skipped);
	}
}
#endif

int fs_sync_spv34_delta_folder_ex(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char maps_root[600], spv3_dest[600], src_win[600], maps_sub[600], parent[600];
	struct imp_copy_list list;
	int skipped = 0, copied = 0, cancelled = 0;

	if (!source_dir || !source_dir[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No SPV3.4 source folder specified");
		return 0;
	}
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(spv3_dest, sizeof(spv3_dest), "%s\\spv34_maps", maps_root);
	imp_ensure_dir_tree(maps_root, 0);
	imp_ensure_dir_tree(spv3_dest, 0);

	snprintf(src_win, sizeof(src_win), "%s", source_dir);
	imp_normalize_slash(src_win, '\\');
	imp_trim_trailing_seps(src_win);

	memset(&list, 0, sizeof(list));
	imp_collect_spv34_root_payload(&list, src_win, spv3_dest, &skipped);

	snprintf(maps_sub, sizeof(maps_sub), "%s\\maps", src_win);
	if (GetFileAttributesA(maps_sub) != INVALID_FILE_ATTRIBUTES)
		imp_collect_spv34_root_payload(&list, maps_sub, spv3_dest, &skipped);

	snprintf(parent, sizeof(parent), "%s", src_win);
	if (imp_ends_with_ci(parent, "\\maps"))
	{
		parent[strlen(parent) - 5] = '\0';
		if (parent[0] && !imp_paths_equal_ci(parent, src_win))
			imp_collect_spv34_root_payload(&list, parent, spv3_dest, &skipped);
	}

	if (list.count == 0)
	{
		imp_copy_list_free(&list);
		if (skipped > 0)
		{
			if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3.4 is already up to date (%d unchanged file(s) skipped).", skipped);
			return 1;
		}
		if (msg_buf) snprintf(msg_buf, msg_sz, "No SPV3.4 maps or assets found inside %s", src_win);
		return 0;
	}

	imp_execute_copy_list(&list, "Syncing updated SPV3.4 files...", progress_cb, progress_user, cancel_flag, &copied, &cancelled);
	imp_copy_list_free(&list);
	if (cancelled)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3.4 sync cancelled (completed files preserved).");
		return 0;
	}
	if (copied == 0)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed copying updated SPV3.4 files into %s", spv3_dest);
		return 0;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "Synced %d updated SPV3.4 file(s) (%d unchanged skipped) into %s", copied, skipped, spv3_dest);
	return 1;
#else
	(void)source_dir; (void)suite_root; (void)cfg; (void)progress_cb; (void)progress_user; (void)cancel_flag;
	if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}

int fs_import_spv3_ex(
	const char *source_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	char resolved_src[600], maps_root[600], spv3_dest[600];
	struct spv3_extract_plan plan;
	struct spv3_extract_progress prog;

	if (!source_path || !source_path[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No SPV3.4 source path specified");
		return 0;
	}
	if (imp_ends_with_ci(source_path, ".7z"))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "7-Zip (.7z) archives must be extracted first; then click SYNC / IMPORT SPV3.4 FOLDER.");
		return 0;
	}

	snprintf(resolved_src, sizeof(resolved_src), "%s", source_path);
#ifdef _WIN32
	{
		DWORD attr = GetFileAttributesA(resolved_src);
		if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY) &&
			!imp_ends_with_ci(resolved_src, ".zip"))
		{
			char *sl = strrchr(resolved_src, '\\');
			char *fsl = strrchr(resolved_src, '/');
			if (fsl > sl) sl = fsl;
			if (sl && sl > resolved_src) *sl = '\0';
		}
	}
#endif

	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(spv3_dest, sizeof(spv3_dest), "%s\\spv34_maps", maps_root);
#ifdef _WIN32
	imp_ensure_dir_tree(maps_root, 0);
	imp_ensure_dir_tree(spv3_dest, 0);
#endif
	imp_emit_progress(progress_cb, progress_user, "Scanning SPV3.4 source...", resolved_src, 0, 0, 0ULL, 0ULL, -1.0f);

	memset(&plan, 0, sizeof(plan));
	spv3_extract_reset();
	if (!spv3_extract_probe(resolved_src, spv3_dest, &plan) || !plan.valid)
	{
		if (imp_ends_with_ci(resolved_src, ".zip"))
			return extract_direct_spv3_zip(resolved_src, spv3_dest, progress_cb, progress_user, cancel_flag, msg_buf, msg_sz);
		if (!plan.error_message[0] || !strstr(plan.error_message, "SPV3.3"))
		{
			char sync_msg[256] = "";
			if (fs_sync_spv34_delta_folder_ex(resolved_src, suite_root, cfg,
				progress_cb, progress_user, cancel_flag, sync_msg, sizeof(sync_msg)))
			{
				if (msg_buf) snprintf(msg_buf, msg_sz, "%s", sync_msg);
				return 1;
			}
		}
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", plan.error_message[0] ? plan.error_message : "Invalid SPV3.4 source");
		return 0;
	}

	if (plan.source_is_existing)
	{
#ifdef _WIN32
		if (imp_paths_equal_ci(plan.source_data_dir, spv3_dest))
		{
			int yelo_n = imp_count_dir_pattern(spv3_dest, "*.yelo");
			if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3.4 maps already present in %s (%d .yelo files)", spv3_dest, yelo_n);
			return yelo_n > 0 ? 1 : 0;
		}
		return fs_sync_spv34_delta_folder_ex(plan.source_data_dir, suite_root, cfg,
			progress_cb, progress_user, cancel_flag, msg_buf, msg_sz);
#else
		if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
		return 0;
#endif
	}

	if (!spv3_extract_start(&plan))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed starting SPV3 extraction");
		return 0;
	}
	do
	{
		if (cancel_flag && *cancel_flag)
			spv3_extract_cancel();
		spv3_extract_poll(&prog);
		imp_emit_progress(progress_cb, progress_user,
			prog.current_status[0] ? prog.current_status : "Extracting SPV3 packages...",
			prog.current_file,
			prog.files_done, prog.files_total,
			prog.bytes_done, prog.bytes_total,
			(prog.bytes_total > 0ULL) ? (float)((double)prog.bytes_done / (double)prog.bytes_total)
				: (prog.files_total > 0 ? (float)prog.files_done / (float)prog.files_total : -1.0f));
#ifdef _WIN32
		if (prog.state == SPV3_EXTRACT_PROBING || prog.state == SPV3_EXTRACT_RUNNING)
			Sleep(40);
#endif
	} while (prog.state == SPV3_EXTRACT_PROBING || prog.state == SPV3_EXTRACT_RUNNING);

	if (prog.state == SPV3_EXTRACT_CANCELLED)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3 import cancelled (completed files preserved).");
		return 0;
	}
	if (prog.state == SPV3_EXTRACT_DONE)
	{
#ifdef _WIN32
		int yelo_after = imp_count_dir_pattern(spv3_dest, "*.yelo");
		if (yelo_after <= 0)
		{
			if (msg_buf) snprintf(msg_buf, msg_sz, "SPV3 extraction completed but no .yelo maps found in %s", spv3_dest);
			return 0;
		}
#endif
		if (msg_buf) snprintf(msg_buf, msg_sz, "Imported SPV3 maps (%d files) into %s", prog.files_done, spv3_dest);
		return 1;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "%s", prog.error_message[0] ? prog.error_message : "SPV3 import failed");
	return 0;
}

int fs_import_spv3(
	const char *source_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_import_spv3_ex(source_path, suite_root, cfg, NULL, NULL, NULL, msg_buf, msg_sz);
}

struct imp_stubbs_iso_ctx
{
	fs_import_progress_fn cb;
	void *user;
};

static void imp_stubbs_iso_progress_adapter(
	void *ctx_v,
	const char *stage,
	const char *file,
	int files_done,
	int files_total,
	unsigned long long bytes_done,
	unsigned long long bytes_total)
{
	struct imp_stubbs_iso_ctx *ctx = (struct imp_stubbs_iso_ctx *)ctx_v;
	float frac;
	if (!ctx || !ctx->cb) return;
	frac = (bytes_total > 0ULL) ? (float)((double)bytes_done / (double)bytes_total) : -1.0f;
	imp_emit_progress(ctx->cb, ctx->user, stage ? stage : "Extracting Stubbs .ISO...",
		file ? file : "stubbs_maps", files_done, files_total, bytes_done, bytes_total, frac);
}

int fs_import_stubbs_iso_ex(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char maps_root[600], dst_dir[600], err[256] = "", gk[600];
	struct imp_stubbs_iso_ctx ctx;
	int cnt = 0;

	if (!iso_path || !iso_path[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No Stubbs .iso file specified");
		return 0;
	}
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(dst_dir, sizeof(dst_dir), "%s\\stubbs_maps", maps_root);
	imp_ensure_dir_tree(maps_root, 0);
	imp_ensure_dir_tree(dst_dir, 0);
	snprintf(gk, sizeof(gk), "%s\\.gitkeep", dst_dir);
	DeleteFileA(gk);

	ctx.cb = progress_cb;
	ctx.user = progress_user;
	imp_emit_progress(progress_cb, progress_user, "Reading Stubbs .ISO disc image...", iso_path, 0, 13, 0ULL, 0ULL, -1.0f);

	if (stubbs_iso_extract_maps(iso_path, dst_dir, imp_stubbs_iso_progress_adapter, &ctx, cancel_flag, err, (int)sizeof(err)))
	{
		char pat[600];
		WIN32_FIND_DATAA fd;
		HANDLE h;
		snprintf(pat, sizeof(pat), "%s\\*.map", dst_dir);
		h = FindFirstFileA(pat, &fd);
		if (h != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
					cnt++;
			} while (FindNextFileA(h, &fd));
			FindClose(h);
		}
		if (msg_buf) snprintf(msg_buf, msg_sz, "Extracted %d Stubbs PC v5 .map file(s) from .ISO into %s", cnt, dst_dir);
		return cnt > 0 ? 1 : 0;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Stubbs .ISO extraction failed.");
	return 0;
#else
	(void)iso_path; (void)suite_root; (void)cfg; (void)progress_cb; (void)progress_user; (void)cancel_flag;
	if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}

int fs_import_stubbs_iso(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_import_stubbs_iso_ex(iso_path, suite_root, cfg, NULL, NULL, NULL, msg_buf, msg_sz);
}

int fs_import_stubbs_folder_ex(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char maps_root[600], dst_dir[600], cand[600];
	struct imp_copy_list list;
	int copied = 0, cancelled = 0;

	if (!source_dir || !source_dir[0]) return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(dst_dir, sizeof(dst_dir), "%s\\stubbs_maps", maps_root);
	imp_ensure_dir_tree(maps_root, 0);
	imp_ensure_dir_tree(dst_dir, 0);

	snprintf(cand, sizeof(cand), "%s\\maps", source_dir);
	if (GetFileAttributesA(cand) == INVALID_FILE_ATTRIBUTES)
	{
		snprintf(cand, sizeof(cand), "%s\\Data\\maps", source_dir);
		if (GetFileAttributesA(cand) == INVALID_FILE_ATTRIBUTES)
			snprintf(cand, sizeof(cand), "%s", source_dir);
	}

	memset(&list, 0, sizeof(list));
	imp_collect_glob(&list, cand, dst_dir, "*.map", "");
	if (list.count == 0)
	{
		imp_copy_list_free(&list);
		if (msg_buf) snprintf(msg_buf, msg_sz, "No .map files found in selected Stubbs folder");
		return 0;
	}
	imp_execute_copy_list(&list, "Copying Stubbs PC maps...", progress_cb, progress_user, cancel_flag, &copied, &cancelled);
	imp_copy_list_free(&list);
	if (cancelled)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Stubbs import cancelled.");
		return 0;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "Imported %d Stubbs map(s) into %s", copied, dst_dir);
	return copied > 0 ? 1 : 0;
#else
	(void)source_dir; (void)suite_root; (void)cfg; (void)progress_cb; (void)progress_user; (void)cancel_flag;
	if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}

int fs_import_stubbs_folder(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_import_stubbs_folder_ex(source_dir, suite_root, cfg, NULL, NULL, NULL, msg_buf, msg_sz);
}

int fs_import_xbox_maps_folder_ex(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char maps_root[600], dst_dir[600], cand[600], ui_probe[600], gk[600];
	struct imp_copy_list list;
	int copied = 0, cancelled = 0;

	if (!source_dir || !source_dir[0]) return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(dst_dir, sizeof(dst_dir), "%s\\maps", maps_root);

	snprintf(cand, sizeof(cand), "%s", source_dir);
	snprintf(ui_probe, sizeof(ui_probe), "%s\\ui.map", cand);
	if (GetFileAttributesA(ui_probe) == INVALID_FILE_ATTRIBUTES)
	{
		snprintf(cand, sizeof(cand), "%s\\maps", source_dir);
		snprintf(ui_probe, sizeof(ui_probe), "%s\\ui.map", cand);
		if (GetFileAttributesA(ui_probe) == INVALID_FILE_ATTRIBUTES)
		{
			if (msg_buf) snprintf(msg_buf, msg_sz, "No maps\\ui.map found in selected folder.");
			return 0;
		}
	}

	imp_ensure_dir_tree(maps_root, 0);
	imp_ensure_dir_tree(dst_dir, 0);
	snprintf(gk, sizeof(gk), "%s\\.gitkeep", dst_dir);
	DeleteFileA(gk);

	memset(&list, 0, sizeof(list));
	imp_collect_glob(&list, cand, dst_dir, "*.map", "");
	imp_collect_glob(&list, cand, dst_dir, "loading.tga", "");
	if (list.count == 0)
	{
		imp_copy_list_free(&list);
		if (msg_buf) snprintf(msg_buf, msg_sz, "No .map files found in %s", cand);
		return 0;
	}
	imp_execute_copy_list(&list, "Copying Halo Xbox maps...", progress_cb, progress_user, cancel_flag, &copied, &cancelled);
	imp_copy_list_free(&list);
	if (cancelled)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Xbox maps import cancelled.");
		return 0;
	}
	snprintf(ui_probe, sizeof(ui_probe), "%s\\ui.map", dst_dir);
	if (GetFileAttributesA(ui_probe) == INVALID_FILE_ATTRIBUTES)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed copying ui.map from %s", cand);
		return 0;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "Imported %d Xbox map(s) (including ui.map) into %s", copied, dst_dir);
	return copied > 0 ? 1 : 0;
#else
	(void)source_dir; (void)suite_root; (void)cfg; (void)progress_cb; (void)progress_user; (void)cancel_flag;
	if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}

int fs_import_xbox_maps_folder(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	return fs_import_xbox_maps_folder_ex(source_dir, suite_root, cfg, NULL, NULL, NULL, msg_buf, msg_sz);
}

/* =========================================================================
 * Phase 1 (v5.8.0): Dual-Source Next-Gen Importer (Xbox/360 ISO + Steam MCC)
 * ========================================================================= */

const char *fs_nextgen_xbox_subdir(int edition_idx)
{
	switch (edition_idx)
	{
	case FS_ED_FABERH2:   return "halo2_xbox";
	case FS_ED_FABERH3:   return "halo3_xbox360";
	case FS_ED_FABERODST: return "halo3_odst_xbox360";
	case FS_ED_FABERHR:   return "halo_reach_xbox360";
	default:              return NULL;
	}
}

const char *fs_nextgen_mcc_relpath(int edition_idx)
{
	switch (edition_idx)
	{
	case FS_ED_FABERH2:   return "halo2\\h2_maps_win64_dx11";
	case FS_ED_FABERH3:   return "halo3\\maps";
	case FS_ED_FABERODST: return "halo3odst\\maps";
	case FS_ED_FABERHR:   return "haloreach\\maps";
	default:              return NULL;
	}
}

int fs_nextgen_master_game_id(int edition_idx)
{
	switch (edition_idx)
	{
	case FS_ED_FABERH2:   return 2;
	case FS_ED_FABERH3:   return 3;
	case FS_ED_FABERODST: return 4;
	case FS_ED_FABERHR:   return 5;
	default:              return 1;
	}
}

static const char *nextgen_exe_name(int edition_idx)
{
	return (edition_idx == FS_ED_FABERH2) ? "default.xbe" : "default.xex";
}

static int ng_dir_exists(const char *path)
{
#ifdef _WIN32
	DWORD a = GetFileAttributesA(path);
	return (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
#else
	(void)path;
	return 0;
#endif
}

static int ng_file_exists(const char *path)
{
#ifdef _WIN32
	DWORD a = GetFileAttributesA(path);
	return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
#else
	FILE *f = fopen(path, "rb");
	if (f) { fclose(f); return 1; }
	return 0;
#endif
}

static int ng_has_any_map(const char *dir)
{
#ifdef _WIN32
	char pat[640];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	int found = 0;
	snprintf(pat, sizeof(pat), "%s\\*.map", dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				found = 1;
				break;
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	return found;
#else
	(void)dir;
	return 0;
#endif
}

static int ng_try_mcc_library(const char *steam_root, char *out_mcc_root, size_t cap)
{
	char cand[640];
	if (!steam_root || !steam_root[0])
		return 0;
	snprintf(cand, sizeof(cand), "%s\\steamapps\\common\\Halo The Master Chief Collection", steam_root);
	imp_normalize_slash(cand, '\\');
	if (ng_dir_exists(cand))
	{
		snprintf(out_mcc_root, cap, "%s", cand);
		return 1;
	}
	return 0;
}

static void ng_unescape_vdf_path(const char *in, char *out, size_t cap)
{
	size_t i = 0, o = 0;
	while (in[i] && o + 1 < cap)
	{
		if (in[i] == '\\' && in[i + 1] == '\\')
		{
			out[o++] = '\\';
			i += 2;
		}
		else
		{
			out[o++] = in[i++];
		}
	}
	out[o] = '\0';
	imp_trim_trailing_seps(out);
}

int fs_detect_steam_mcc_root(char *out_mcc_root, size_t cap)
{
#ifdef _WIN32
	char roots[4][512];
	int root_cnt = 0, r;
	HKEY hk = NULL;

	if (!out_mcc_root || cap == 0)
		return 0;
	out_mcc_root[0] = '\0';

	if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &hk) == ERROR_SUCCESS)
	{
		DWORD sz = (DWORD)sizeof(roots[0]);
		DWORD typ = 0;
		if (RegQueryValueExA(hk, "SteamPath", NULL, &typ, (LPBYTE)roots[0], &sz) == ERROR_SUCCESS && roots[0][0])
		{
			imp_normalize_slash(roots[0], '\\');
			imp_trim_trailing_seps(roots[0]);
			root_cnt = 1;
		}
		RegCloseKey(hk);
	}
	if (root_cnt < 4) snprintf(roots[root_cnt++], sizeof(roots[0]), "C:\\Program Files (x86)\\Steam");
	if (root_cnt < 4) snprintf(roots[root_cnt++], sizeof(roots[0]), "C:\\Program Files\\Steam");

	for (r = 0; r < root_cnt; r++)
	{
		char vdf_path[640];
		FILE *f;
		if (ng_try_mcc_library(roots[r], out_mcc_root, cap))
			return 1;
		snprintf(vdf_path, sizeof(vdf_path), "%s\\steamapps\\libraryfolders.vdf", roots[r]);
		f = fopen(vdf_path, "rb");
		if (f)
		{
			char line[1024];
			while (fgets(line, sizeof(line), f))
			{
				const char *k = strstr(line, "\"path\"");
				const char *q1, *q2;
				char raw[512], clean[512];
				size_t len;
				if (!k) continue;
				q1 = strchr(k + 6, '"');
				if (!q1) continue;
				q1++;
				q2 = strchr(q1, '"');
				if (!q2) continue;
				len = (size_t)(q2 - q1);
				if (len == 0 || len >= sizeof(raw)) continue;
				memcpy(raw, q1, len);
				raw[len] = '\0';
				ng_unescape_vdf_path(raw, clean, sizeof(clean));
				if (ng_try_mcc_library(clean, out_mcc_root, cap))
				{
					fclose(f);
					return 1;
				}
			}
			fclose(f);
		}
	}
	return 0;
#else
	if (out_mcc_root && cap) out_mcc_root[0] = '\0';
	return 0;
#endif
}

static int ng_try_workshop_library(const char *steam_root, char *out_ws, size_t cap)
{
	char cand[640];
	if (!steam_root || !steam_root[0])
		return 0;
	snprintf(cand, sizeof(cand), "%s\\steamapps\\workshop\\content\\976730", steam_root);
	imp_normalize_slash(cand, '\\');
	if (ng_dir_exists(cand))
	{
		snprintf(out_ws, cap, "%s", cand);
		return 1;
	}
	return 0;
}

int fs_detect_steam_workshop_root(const struct fs_config *cfg, char *out_ws_root, size_t cap)
{
#ifdef _WIN32
	char roots[4][512];
	int root_cnt = 0, r;
	HKEY hk = NULL;

	if (!out_ws_root || cap == 0)
		return 0;
	out_ws_root[0] = '\0';

	if (cfg && cfg->workshop_dir_override[0])
	{
		char ov[600];
		snprintf(ov, sizeof(ov), "%s", cfg->workshop_dir_override);
		imp_normalize_slash(ov, '\\');
		imp_trim_trailing_seps(ov);
		if (ng_dir_exists(ov))
		{
			snprintf(out_ws_root, cap, "%s", ov);
			return 1;
		}
	}

	if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &hk) == ERROR_SUCCESS)
	{
		DWORD sz = (DWORD)sizeof(roots[0]);
		DWORD typ = 0;
		if (RegQueryValueExA(hk, "SteamPath", NULL, &typ, (LPBYTE)roots[0], &sz) == ERROR_SUCCESS && roots[0][0])
		{
			imp_normalize_slash(roots[0], '\\');
			imp_trim_trailing_seps(roots[0]);
			root_cnt = 1;
		}
		RegCloseKey(hk);
	}
	if (root_cnt < 4) snprintf(roots[root_cnt++], sizeof(roots[0]), "C:\\Program Files (x86)\\Steam");
	if (root_cnt < 4) snprintf(roots[root_cnt++], sizeof(roots[0]), "C:\\Program Files\\Steam");

	for (r = 0; r < root_cnt; r++)
	{
		char vdf_path[640];
		FILE *f;
		if (ng_try_workshop_library(roots[r], out_ws_root, cap))
			return 1;
		snprintf(vdf_path, sizeof(vdf_path), "%s\\steamapps\\libraryfolders.vdf", roots[r]);
		f = fopen(vdf_path, "rb");
		if (f)
		{
			char line[1024];
			while (fgets(line, sizeof(line), f))
			{
				const char *k = strstr(line, "\"path\"");
				const char *q1, *q2;
				char raw[512], clean[512];
				size_t len;
				if (!k) continue;
				q1 = strchr(k + 6, '"');
				if (!q1) continue;
				q1++;
				q2 = strchr(q1, '"');
				if (!q2) continue;
				len = (size_t)(q2 - q1);
				if (len == 0 || len >= sizeof(raw)) continue;
				memcpy(raw, q1, len);
				raw[len] = '\0';
				ng_unescape_vdf_path(raw, clean, sizeof(clean));
				if (ng_try_workshop_library(clean, out_ws_root, cap))
				{
					fclose(f);
					return 1;
				}
			}
			fclose(f);
		}
	}
	return 0;
#else
	(void)cfg;
	if (out_ws_root && cap) out_ws_root[0] = '\0';
	return 0;
#endif
}

int fs_count_workshop_mods_for_engine(const char *ws_root, const char *engine_name)
{
#ifdef _WIN32
	char pattern[640], needle[64];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	int count = 0;

	if (!ws_root || !ws_root[0] || !engine_name || !engine_name[0])
		return 0;
	snprintf(needle, sizeof(needle), "\"%s\"", engine_name);
	snprintf(pattern, sizeof(pattern), "%s\\*", ws_root);
	h = FindFirstFileA(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return 0;
	do
	{
		char mi_path[700];
		FILE *f;
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			continue;
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		snprintf(mi_path, sizeof(mi_path), "%s\\%s\\ModInfo.json", ws_root, fd.cFileName);
		f = fopen(mi_path, "rb");
		if (f)
		{
			char buf[4096];
			size_t n = fread(buf, 1, sizeof(buf) - 1, f);
			const char *eng_key;
			fclose(f);
			buf[n] = '\0';
			eng_key = strstr(buf, "\"Engine\"");
			if (eng_key)
			{
				const char *colon = strchr(eng_key + 8, ':');
				const char *q1 = colon ? strchr(colon + 1, '"') : NULL;
				if (q1 && _strnicmp(q1, needle, strlen(needle)) == 0)
					count++;
			}
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return count;
#else
	(void)ws_root;
	(void)engine_name;
	return 0;
#endif
}

int fs_detect_mcc_game_dir(int edition_idx, const struct fs_config *cfg, char *out_dir, size_t cap)
{
	const char *rel = fs_nextgen_mcc_relpath(edition_idx);
	char mcc_root[600], cand[640], probe[680];

	if (!out_dir || cap == 0 || !rel)
		return 0;
	out_dir[0] = '\0';

	if (cfg && cfg->mcc_root_override[0])
	{
		snprintf(mcc_root, sizeof(mcc_root), "%s", cfg->mcc_root_override);
		imp_trim_trailing_seps(mcc_root);
		if (ng_dir_exists(mcc_root) && ng_has_any_map(mcc_root))
		{
			/* Allow user to pick halo2\h2_maps_win64_dx11 directly as override. */
			snprintf(probe, sizeof(probe), "%s\\shared.map", mcc_root);
			if (ng_file_exists(probe))
			{
				snprintf(out_dir, cap, "%s", mcc_root);
				return 1;
			}
		}
		imp_normalize_mcc_root(mcc_root, sizeof(mcc_root));
		imp_trim_trailing_seps(mcc_root);
		snprintf(cand, sizeof(cand), "%s\\%s", mcc_root, rel);
		if (ng_dir_exists(cand))
		{
			snprintf(probe, sizeof(probe), "%s\\shared.map", cand);
			if (ng_file_exists(probe) || ng_has_any_map(cand))
			{
				snprintf(out_dir, cap, "%s", cand);
				return 1;
			}
		}
	}
	/* Always fall back to Steam MCC auto-detection if override is empty or lacks this game. */
	if (!fs_detect_steam_mcc_root(mcc_root, sizeof(mcc_root)))
		return 0;

	imp_trim_trailing_seps(mcc_root);
	snprintf(cand, sizeof(cand), "%s\\%s", mcc_root, rel);
	if (!ng_dir_exists(cand))
		return 0;
	snprintf(probe, sizeof(probe), "%s\\shared.map", cand);
	if (ng_file_exists(probe) || ng_has_any_map(cand))
	{
		snprintf(out_dir, cap, "%s", cand);
		return 1;
	}
	return 0;
}

static int ng_has_xbox_dir_ready(int edition_idx, const char *suite_root, const struct fs_config *cfg, char *out_dir, size_t cap)
{
	const char *sub = fs_nextgen_xbox_subdir(edition_idx);
	const char *exe = nextgen_exe_name(edition_idx);
	char maps_root[600], cand[640], exe_probe[680], maps_probe[680];

	if (!sub || !suite_root) return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(cand, sizeof(cand), "%s\\%s", maps_root, sub);
	if (out_dir && cap) snprintf(out_dir, cap, "%s", cand);
	if (!ng_dir_exists(cand))
		return 0;
	snprintf(exe_probe, sizeof(exe_probe), "%s\\%s", cand, exe);
	snprintf(maps_probe, sizeof(maps_probe), "%s\\maps", cand);
	if (ng_file_exists(exe_probe) && ng_dir_exists(maps_probe) && ng_has_any_map(maps_probe))
		return 1;
	return 0;
}

static const char *ng_pref_source(int edition_idx, const struct fs_config *cfg)
{
	if (!cfg) return "auto";
	switch (edition_idx)
	{
	case FS_ED_FABERH2:   return cfg->h2_content_source;
	case FS_ED_FABERH3:   return cfg->h3_content_source;
	case FS_ED_FABERODST: return cfg->odst_content_source;
	case FS_ED_FABERHR:   return cfg->hr_content_source;
	default:              return "auto";
	}
}

int fs_resolve_nextgen_content(
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg,
	char *out_source,
	size_t src_cap,
	char *out_dir,
	size_t dir_cap,
	int *out_has_xbox,
	int *out_has_mcc)
{
	char xbox_dir[640] = "", mcc_dir[640] = "";
	int has_xbox = ng_has_xbox_dir_ready(edition_idx, suite_root, cfg, xbox_dir, sizeof(xbox_dir));
	int has_mcc = fs_detect_mcc_game_dir(edition_idx, cfg, mcc_dir, sizeof(mcc_dir));
	const char *pref = ng_pref_source(edition_idx, cfg);

	if (out_has_xbox) *out_has_xbox = has_xbox;
	if (out_has_mcc) *out_has_mcc = has_mcc;
	if (out_source && src_cap) out_source[0] = '\0';
	if (out_dir && dir_cap) out_dir[0] = '\0';

	(void)pref;
	/* Always boot native Xbox/360 content when extracted; MCC/Workshop are discovered separately by Layer 1/2. */
	if (has_xbox)
	{
		if (out_source && src_cap) snprintf(out_source, src_cap, "xbox");
		if (out_dir && dir_cap) snprintf(out_dir, dir_cap, "%s", xbox_dir);
		return 1;
	}
	if (has_mcc)
	{
		if (out_source && src_cap) snprintf(out_source, src_cap, "mcc");
		if (out_dir && dir_cap) snprintf(out_dir, dir_cap, "%s", mcc_dir);
		return 1;
	}
	if (out_source && src_cap) snprintf(out_source, src_cap, "none");
	if (out_dir && dir_cap) snprintf(out_dir, dir_cap, "%s", xbox_dir);
	return 0;
}

static void imp_nextgen_xiso_progress(void *ctx_v, const char *file, unsigned long long done, unsigned long long total)
{
	struct imp_xiso_ctx *ctx = (struct imp_xiso_ctx *)ctx_v;
	if (!ctx || !ctx->cb)
		return;
	if (file && file[0] && _stricmp(ctx->last_file, file) != 0)
	{
		snprintf(ctx->last_file, sizeof(ctx->last_file), "%s", file);
		ctx->files_seen++;
	}
	ctx->last_done = done;
	ctx->last_total = total;
	imp_emit_progress(ctx->cb, ctx->user, "Extracting Xbox/360 .ISO...",
		file ? file : "maps", ctx->files_seen, 0, done, total,
		(total > 0ULL) ? (float)((double)done / (double)total) : 0.0f);
}

static unsigned long imp_xdv_u16(const unsigned char *p)
{
	return (unsigned long)p[0] | ((unsigned long)p[1] << 8);
}

static unsigned long imp_xdv_u32(const unsigned char *p)
{
	return imp_xdv_u16(p) | (imp_xdv_u16(p + 2) << 16);
}

#ifdef _WIN32
static int imp_xdv_read_at(HANDLE hf, unsigned long long off, void *buf, unsigned long sz)
{
	LARGE_INTEGER li;
	unsigned long total = 0;
	DWORD got = 0;
	li.QuadPart = (LONGLONG)off;
	if (!SetFilePointerEx(hf, li, NULL, FILE_BEGIN))
		return 0;
	while (total < sz)
	{
		DWORD chunk = (sz - total > 0x100000UL) ? 0x100000UL : (sz - total);
		if (!ReadFile(hf, (char *)buf + total, chunk, &got, NULL) || got == 0)
			return 0;
		total += (unsigned long)got;
	}
	return 1;
}

static int imp_xdv_find_maps_dir(
	const unsigned char *table,
	unsigned long table_sz,
	unsigned long *out_sector,
	unsigned long *out_size)
{
	unsigned long stack[512];
	unsigned char *visited;
	int sp = 0, visits = 0, found = 0;
	size_t vis_sz;

	if (!table || table_sz < 16)
		return 0;
	vis_sz = (size_t)((table_sz / 4UL + 7UL) / 8UL + 1UL);
	visited = (unsigned char *)calloc(1, vis_sz);
	if (!visited)
		return 0;

	stack[sp++] = 0;
	while (sp > 0 && visits < 4096)
	{
		unsigned long off_units = stack[--sp];
		unsigned long byte_off = off_units * 4UL;
		unsigned long left, right, esec, esz;
		unsigned char attr, nlen;
		char ename[256];

		if (byte_off + 14UL > table_sz)
			continue;
		if (visited[off_units >> 3] & (1u << (off_units & 7)))
			continue;
		visited[off_units >> 3] |= (unsigned char)(1u << (off_units & 7));
		visits++;

		left = imp_xdv_u16(table + byte_off);
		right = imp_xdv_u16(table + byte_off + 2);
		if (left == 0xFFFFUL)
			continue;
		esec = imp_xdv_u32(table + byte_off + 4);
		esz = imp_xdv_u32(table + byte_off + 8);
		attr = table[byte_off + 12];
		nlen = table[byte_off + 13];
		if (nlen == 0 || byte_off + 14UL + (unsigned long)nlen > table_sz)
			continue;
		memcpy(ename, table + byte_off + 14, nlen);
		ename[nlen] = '\0';
		if ((attr & 0x10u) && _stricmp(ename, "maps") == 0)
		{
			*out_sector = esec;
			*out_size = esz;
			found = 1;
			break;
		}
		if (left != 0 && left != 0xFFFFUL && sp < 512)
			stack[sp++] = left;
		if (right != 0 && right != 0xFFFFUL && sp < 512)
			stack[sp++] = right;
	}
	free(visited);
	return found;
}

static void imp_xdv_scan_maps_flags(
	const unsigned char *table,
	unsigned long table_sz,
	int *out_armory,
	int *out_docks,
	int *out_midship,
	int *out_005_intro,
	int *out_h100)
{
	unsigned long stack[512];
	unsigned char *visited;
	int sp = 0, visits = 0;
	size_t vis_sz;

	*out_armory = 0;
	*out_docks = 0;
	*out_midship = 0;
	*out_005_intro = 0;
	*out_h100 = 0;
	if (!table || table_sz < 16)
		return;
	vis_sz = (size_t)((table_sz / 4UL + 7UL) / 8UL + 1UL);
	visited = (unsigned char *)calloc(1, vis_sz);
	if (!visited)
		return;

	stack[sp++] = 0;
	while (sp > 0 && visits < 4096)
	{
		unsigned long off_units = stack[--sp];
		unsigned long byte_off = off_units * 4UL;
		unsigned long left, right;
		unsigned char attr, nlen;
		char ename[256];

		if (byte_off + 14UL > table_sz)
			continue;
		if (visited[off_units >> 3] & (1u << (off_units & 7)))
			continue;
		visited[off_units >> 3] |= (unsigned char)(1u << (off_units & 7));
		visits++;

		left = imp_xdv_u16(table + byte_off);
		right = imp_xdv_u16(table + byte_off + 2);
		if (left == 0xFFFFUL)
			continue;
		attr = table[byte_off + 12];
		nlen = table[byte_off + 13];
		if (nlen == 0 || byte_off + 14UL + (unsigned long)nlen > table_sz)
			continue;
		memcpy(ename, table + byte_off + 14, nlen);
		ename[nlen] = '\0';
		if (!(attr & 0x10u))
		{
			if (_stricmp(ename, "armory.map") == 0) *out_armory = 1;
			else if (_stricmp(ename, "docks.map") == 0) *out_docks = 1;
			else if (_stricmp(ename, "midship.map") == 0) *out_midship = 1;
			else if (_stricmp(ename, "005_intro.map") == 0) *out_005_intro = 1;
			else if (_stricmp(ename, "h100.map") == 0) *out_h100 = 1;
		}
		if (left != 0 && left != 0xFFFFUL && sp < 512)
			stack[sp++] = left;
		if (right != 0 && right != 0xFFFFUL && sp < 512)
			stack[sp++] = right;
	}
	free(visited);
}
#endif

int fs_is_odst_disc2_iso(const char *iso_path)
{
#ifdef _WIN32
	static const unsigned long long parts[4] = {
		0x00000000ULL, 0x0FD90000ULL, 0x02080000ULL, 0x18300000ULL
	};
	HANDLE hf;
	unsigned char desc[2048];
	unsigned long long part_base = 0;
	unsigned long root_sec = 0, root_sz = 0, maps_sec = 0, maps_sz = 0;
	unsigned char *root_tbl = NULL, *maps_tbl = NULL;
	int i, found_vol = 0, res = 0;
	int has_armory = 0, has_docks = 0, has_midship = 0, has_intro = 0, has_h100 = 0;

	if (!iso_path || !iso_path[0])
		return 0;
	hf = CreateFileA(iso_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hf == INVALID_HANDLE_VALUE)
		return 0;

	for (i = 0; i < 4; i++)
	{
		if (imp_xdv_read_at(hf, parts[i] + 0x10000ULL, desc, sizeof(desc)) &&
			memcmp(desc, "MICROSOFT*XBOX*MEDIA", 20) == 0 &&
			memcmp(desc + 0x7EC, "MICROSOFT*XBOX*MEDIA", 20) == 0)
		{
			part_base = parts[i];
			root_sec = imp_xdv_u32(desc + 0x14);
			root_sz = imp_xdv_u32(desc + 0x18);
			found_vol = 1;
			break;
		}
	}
	if (!found_vol || root_sz == 0 || root_sz > (4UL * 1024UL * 1024UL))
	{
		CloseHandle(hf);
		return 0;
	}

	root_tbl = (unsigned char *)malloc(root_sz);
	if (!root_tbl || !imp_xdv_read_at(hf, part_base + (unsigned long long)root_sec * 2048ULL, root_tbl, root_sz))
	{
		free(root_tbl);
		CloseHandle(hf);
		return 0;
	}
	if (!imp_xdv_find_maps_dir(root_tbl, root_sz, &maps_sec, &maps_sz) ||
		maps_sz == 0 || maps_sz > (4UL * 1024UL * 1024UL))
	{
		free(root_tbl);
		CloseHandle(hf);
		return 0;
	}
	free(root_tbl);

	maps_tbl = (unsigned char *)malloc(maps_sz);
	if (!maps_tbl || !imp_xdv_read_at(hf, part_base + (unsigned long long)maps_sec * 2048ULL, maps_tbl, maps_sz))
	{
		free(maps_tbl);
		CloseHandle(hf);
		return 0;
	}
	imp_xdv_scan_maps_flags(maps_tbl, maps_sz, &has_armory, &has_docks, &has_midship, &has_intro, &has_h100);
	free(maps_tbl);
	CloseHandle(hf);

	res = (has_armory && (has_docks || has_midship) && !has_intro && !has_h100) ? 1 : 0;
	return res;
#else
	(void)iso_path;
	return 0;
#endif
}

int fs_h3_odst_dlc_installed(const char *suite_root)
{
	char p1[700], p2[700], p3[700];
	if (!suite_root || !suite_root[0])
		return 0;
	snprintf(p1, sizeof(p1), "%s\\Suite\\FaberH3\\saves\\dlc\\odst_mythic\\midship.map", suite_root);
	snprintf(p2, sizeof(p2), "%s\\Suite\\FaberH3\\saves\\dlc\\odst_mythic\\armory.map", suite_root);
	snprintf(p3, sizeof(p3), "%s\\Suite\\FaberH3\\saves\\dlc\\odst_mythic\\sandbox.map", suite_root);
	return (ng_file_exists(p1) && ng_file_exists(p2) && ng_file_exists(p3)) ? 1 : 0;
}

static void imp_parse_odst_dlc_line(
	const char *line,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	int *cur_done,
	char *last_err,
	size_t err_cap)
{
	const char *p;
	if (!line || !line[0])
		return;
	if (line[0] == '[')
	{
		int num = 0, tot = 0;
		if (sscanf(line, "[%d/%d]", &num, &tot) == 2 && tot > 0)
		{
			char label[128];
			const char *bar = strchr(line, ']');
			snprintf(label, sizeof(label), "%s", bar ? (bar + 1) : line);
			while (label[0] == ' ') memmove(label, label + 1, strlen(label));
			*cur_done = num;
			imp_emit_progress(progress_cb, progress_user,
				"Extracting ODST Disc 2 (Halo 3: Mythic DLC)...",
				label, num, tot + 1, 0ULL, 0ULL,
				(float)num / (float)(tot + 1));
		}
		else if (strstr(line, "[ SPA ]"))
		{
			*cur_done = 13;
			imp_emit_progress(progress_cb, progress_user,
				"Extracting 1,750 G Achievement SPA...",
				"4D5307E6.spa", 13, 14, 0ULL, 0ULL, 13.0f / 14.0f);
		}
	}
	p = strstr(line, "error:");
	if (p && last_err && err_cap > 0)
		snprintf(last_err, err_cap, "%s", p);
}

int fs_import_h3_odst_dlc_ex(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char tool_path[700], dst_dir[700], cmdline[1600];
	char line_buf[512], chunk[256], last_err[256];
	SECURITY_ATTRIBUTES sa;
	HANDLE hread = NULL, hwrite = NULL;
	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	DWORD exit_code = 1, avail = 0, got = 0, i;
	size_t line_len = 0;
	int cur_done = 0, cancelled = 0;

	(void)cfg;
	last_err[0] = '\0';
	if (!iso_path || !iso_path[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No ODST Disc 2 .iso file specified.");
		return 0;
	}
	if (!suite_root || !suite_root[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Invalid suite root path.");
		return 0;
	}

	snprintf(tool_path, sizeof(tool_path), "%s\\Suite\\FaberH3\\extract-odst-dlc.exe", suite_root);
	if (!ng_file_exists(tool_path))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Missing Suite\\FaberH3\\extract-odst-dlc.exe.");
		return 0;
	}

	snprintf(dst_dir, sizeof(dst_dir), "%s\\Suite\\FaberH3\\saves\\dlc\\odst_mythic", suite_root);
	imp_ensure_dir_tree(dst_dir, 0);

	imp_emit_progress(progress_cb, progress_user,
		"Extracting ODST Disc 2 (Halo 3: Mythic DLC)...",
		iso_path, 0, 14, 0ULL, 0ULL, 0.0f);

	memset(&sa, 0, sizeof(sa));
	sa.nLength = sizeof(sa);
	sa.bInheritHandle = TRUE;
	if (!CreatePipe(&hread, &hwrite, &sa, 0))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed creating pipe for extract-odst-dlc.exe.");
		return 0;
	}
	SetHandleInformation(hread, HANDLE_FLAG_INHERIT, 0);

	memset(&si, 0, sizeof(si));
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = hwrite;
	si.hStdError = hwrite;
	si.hStdInput = INVALID_HANDLE_VALUE;
	memset(&pi, 0, sizeof(pi));

	snprintf(cmdline, sizeof(cmdline), "\"%s\" \"%s\" \"%s\"", tool_path, iso_path, dst_dir);
	if (!CreateProcessA(tool_path, cmdline, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
	{
		CloseHandle(hwrite);
		CloseHandle(hread);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed launching extract-odst-dlc.exe (err %lu).", (unsigned long)GetLastError());
		return 0;
	}
	CloseHandle(hwrite);

	for (;;)
	{
		if (cancel_flag && *cancel_flag)
		{
			cancelled = 1;
			TerminateProcess(pi.hProcess, 2);
			break;
		}
		avail = 0;
		if (PeekNamedPipe(hread, NULL, 0, NULL, &avail, NULL) && avail > 0)
		{
			DWORD to_read = (avail < (DWORD)sizeof(chunk)) ? avail : (DWORD)sizeof(chunk);
			if (!ReadFile(hread, chunk, to_read, &got, NULL) || got == 0)
				break;
			for (i = 0; i < got; i++)
			{
				char ch = chunk[i];
				if (ch == '\r' || ch == '\n')
				{
					if (line_len > 0)
					{
						line_buf[line_len] = '\0';
						imp_parse_odst_dlc_line(line_buf, progress_cb, progress_user, &cur_done, last_err, sizeof(last_err));
						line_len = 0;
					}
				}
				else if (line_len + 1 < sizeof(line_buf))
				{
					line_buf[line_len++] = ch;
				}
			}
		}
		else
		{
			if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0)
			{
				while (PeekNamedPipe(hread, NULL, 0, NULL, &avail, NULL) && avail > 0)
				{
					DWORD to_read = (avail < (DWORD)sizeof(chunk)) ? avail : (DWORD)sizeof(chunk);
					if (!ReadFile(hread, chunk, to_read, &got, NULL) || got == 0)
						break;
					for (i = 0; i < got; i++)
					{
						char ch = chunk[i];
						if (ch == '\r' || ch == '\n')
						{
							if (line_len > 0)
							{
								line_buf[line_len] = '\0';
								imp_parse_odst_dlc_line(line_buf, progress_cb, progress_user, &cur_done, last_err, sizeof(last_err));
								line_len = 0;
							}
						}
						else if (line_len + 1 < sizeof(line_buf))
						{
							line_buf[line_len++] = ch;
						}
					}
				}
				break;
			}
		}
	}
	if (line_len > 0)
	{
		line_buf[line_len] = '\0';
		imp_parse_odst_dlc_line(line_buf, progress_cb, progress_user, &cur_done, last_err, sizeof(last_err));
	}
	WaitForSingleObject(pi.hProcess, 3000);
	GetExitCodeProcess(pi.hProcess, &exit_code);
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	CloseHandle(hread);

	if (cancelled)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "ODST Disc 2 DLC extraction cancelled.");
		return 0;
	}
	if (exit_code == 0 && fs_h3_odst_dlc_installed(suite_root))
	{
		imp_emit_progress(progress_cb, progress_user,
			"ODST Disc 2 DLC extracted!", "13 Halo 3 maps + 4D5307E6.spa", 14, 14, 0ULL, 0ULL, 1.0f);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Installed ODST Disc 2 DLC (13 Halo 3 Mythic maps + 1,750 G SPA) into %s", dst_dir);
		return 1;
	}
	if (msg_buf)
		snprintf(msg_buf, msg_sz, "%s", last_err[0] ? last_err : "ODST Disc 2 DLC extraction failed (check ISO is ODST Disc 2 / Halo 3: Mythic).");
	return 0;
#else
	(void)iso_path; (void)suite_root; (void)cfg; (void)progress_cb; (void)progress_user; (void)cancel_flag;
	if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}

int fs_import_nextgen_iso_ex(
	int edition_idx,
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *msg_buf,
	size_t msg_sz)
{
	const char *sub = fs_nextgen_xbox_subdir(edition_idx);
	const char *exe = nextgen_exe_name(edition_idx);
	char maps_root[600], dst_dir[640], err[256] = "";
	struct imp_xiso_ctx ctx;

	if (!sub)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Unsupported edition for next-gen ISO import.");
		return 0;
	}
	if (!iso_path || !iso_path[0])
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No .iso file specified.");
		return 0;
	}
	if ((edition_idx == FS_ED_FABERH3 || edition_idx == FS_ED_FABERODST) &&
		fs_is_odst_disc2_iso(iso_path))
	{
		return fs_import_h3_odst_dlc_ex(iso_path, suite_root, cfg,
			progress_cb, progress_user, cancel_flag, msg_buf, msg_sz);
	}
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(dst_dir, sizeof(dst_dir), "%s\\%s", maps_root, sub);
#ifdef _WIN32
	imp_ensure_dir_tree(maps_root, 0);
#endif
	memset(&ctx, 0, sizeof(ctx));
	ctx.cb = progress_cb;
	ctx.user = progress_user;
	imp_emit_progress(progress_cb, progress_user, "Reading Xbox/360 .ISO disc image...", iso_path, 0, 0, 0ULL, 0ULL, -1.0f);
	if (xiso_extract_title_disc_ex(iso_path, dst_dir, exe, 1, 1, imp_nextgen_xiso_progress, &ctx, cancel_flag, err, (int)sizeof(err)))
	{
		imp_emit_progress(progress_cb, progress_user, "Extracted disc image", exe,
			ctx.files_seen, ctx.files_seen,
			ctx.last_total ? ctx.last_total : ctx.last_done,
			ctx.last_total ? ctx.last_total : ctx.last_done, 1.0f);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Extracted %s disc into %s", sub, dst_dir);
		return 1;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Failed extracting Xbox/360 .iso image.");
	return 0;
}
