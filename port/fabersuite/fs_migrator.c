#include "fs_migrator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static int mig_dir_exists(const char *path)
{
#ifdef _WIN32
	DWORD a = GetFileAttributesA(path);
	return (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
#else
	(void)path;
	return 0;
#endif
}

static int mig_file_exists(const char *path)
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

static void mig_ensure_dir(const char *path)
{
#ifdef _WIN32
	char tmp[600];
	size_t i;
	snprintf(tmp, sizeof(tmp), "%s", path);
	for (i = 0; tmp[i]; i++)
	{
		if (tmp[i] == '/') tmp[i] = '\\';
		if (tmp[i] == '\\' && i > 2)
		{
			tmp[i] = '\0';
			CreateDirectoryA(tmp, NULL);
			tmp[i] = '\\';
		}
	}
	CreateDirectoryA(tmp, NULL);
#else
	(void)path;
#endif
}

static long long mig_file_size(const char *path)
{
	FILE *f = fopen(path, "rb");
	long long sz = -1;
	if (!f) return -1;
	_fseeki64(f, 0, SEEK_END);
	sz = _ftelli64(f);
	fclose(f);
	return sz;
}

static int mig_files_identical(const char *a, const char *b)
{
	long long sa = mig_file_size(a), sb = mig_file_size(b);
	FILE *fa, *fb;
	unsigned char ba[8192], bb[8192];
	size_t na, nb;
	int eq = 1;
	if (sa < 0 || sa != sb) return 0;
	if (sa == 0) return 1;
	fa = fopen(a, "rb");
	fb = fopen(b, "rb");
	if (!fa || !fb) { if (fa) fclose(fa); if (fb) fclose(fb); return 0; }
	while ((na = fread(ba, 1, sizeof(ba), fa)) > 0)
	{
		nb = fread(bb, 1, sizeof(bb), fb);
		if (na != nb || memcmp(ba, bb, na) != 0) { eq = 0; break; }
	}
	fclose(fa);
	fclose(fb);
	return eq;
}

static void mig_log_line(FILE *logf, const char *line)
{
	if (logf && line)
		fprintf(logf, "%s\n", line);
}

static int mig_move_or_copy(const char *src, const char *dst)
{
#ifdef _WIN32
	if (MoveFileExA(src, dst, 0))
		return 1;
	if (CopyFileA(src, dst, TRUE))
	{
		if (mig_file_size(src) == mig_file_size(dst))
		{
			remove(src);
			return 1;
		}
	}
	return 0;
#else
	(void)src; (void)dst;
	return 0;
#endif
}

static void mig_merge_dir_recursive(
	const char *src_dir,
	const char *dst_dir,
	int to_ver,
	FILE *logf,
	int *out_moved,
	int *out_backed_up)
{
#ifdef _WIN32
	char pat[600], s_item[600], d_item[600], bak[640], log_entry[1400];
	WIN32_FIND_DATAA fd;
	HANDLE h;

	if (!mig_dir_exists(src_dir))
		return;
	mig_ensure_dir(dst_dir);
	snprintf(pat, sizeof(pat), "%s\\*", src_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
		return;
	do
	{
		if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
			continue;
		snprintf(s_item, sizeof(s_item), "%s\\%s", src_dir, fd.cFileName);
		snprintf(d_item, sizeof(d_item), "%s\\%s", dst_dir, fd.cFileName);
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			mig_merge_dir_recursive(s_item, d_item, to_ver, logf, out_moved, out_backed_up);
			RemoveDirectoryA(s_item);
		}
		else
		{
			if (!mig_file_exists(d_item))
			{
				if (mig_move_or_copy(s_item, d_item))
				{
					(*out_moved)++;
					snprintf(log_entry, sizeof(log_entry), "MOVE %s -> %s", s_item, d_item);
					mig_log_line(logf, log_entry);
				}
			}
			else if (mig_files_identical(s_item, d_item))
			{
				remove(s_item);
				snprintf(log_entry, sizeof(log_entry), "DEDUP %s (identical to %s)", s_item, d_item);
				mig_log_line(logf, log_entry);
			}
			else
			{
				snprintf(bak, sizeof(bak), "%s.pre_v%d.bak", d_item, to_ver);
				if (!mig_file_exists(bak) && mig_move_or_copy(s_item, bak))
				{
					(*out_backed_up)++;
					snprintf(log_entry, sizeof(log_entry), "BACKUP_COLLISION %s -> %s", s_item, bak);
					mig_log_line(logf, log_entry);
				}
			}
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	RemoveDirectoryA(src_dir);
#else
	(void)src_dir; (void)dst_dir; (void)to_ver; (void)logf; (void)out_moved; (void)out_backed_up;
#endif
}

static int mig_read_schema(const char *cookie_path)
{
	FILE *f = fopen(cookie_path, "r");
	int v = 1;
	if (!f) return 1;
	if (fscanf(f, "%d", &v) != 1 || v < 1) v = 1;
	fclose(f);
	return v;
}

static void mig_write_schema(const char *cookie_path, int ver)
{
	FILE *f = fopen(cookie_path, "w");
	if (f) { fprintf(f, "%d\n", ver); fclose(f); }
}

int fs_migrator_run_app_dir(
	const char *app_dir,
	const char *slug,
	int target_schema,
	char *log_summary,
	size_t cap)
{
	char data_sub[600], cookie[600], log_path[600];
	int cur_ver, moved = 0, backed = 0;
	FILE *logf;

	if (log_summary && cap > 0) log_summary[0] = '\0';
	if (!app_dir || !app_dir[0] || !mig_dir_exists(app_dir))
		return 0;

	if (slug && _stricmp(slug, "openforge") == 0)
		snprintf(data_sub, sizeof(data_sub), "%s\\OpenForge", app_dir);
	else
		snprintf(data_sub, sizeof(data_sub), "%s\\Faber_data", app_dir);

	mig_ensure_dir(data_sub);
	snprintf(cookie, sizeof(cookie), "%s\\layout_version.txt", data_sub);
	cur_ver = mig_read_schema(cookie);
	if (cur_ver >= target_schema)
		return 1;

	snprintf(log_path, sizeof(log_path), "%s\\migration_v%d.log", data_sub, target_schema);
	logf = fopen(log_path, "a");

	if (!slug || _stricmp(slug, "faberce") == 0)
	{
		char leg1[600], leg2[600], dst[600];
		snprintf(leg1, sizeof(leg1), "%s\\OpenCE Forge", app_dir);
		mig_merge_dir_recursive(leg1, data_sub, target_schema, logf, &moved, &backed);

		snprintf(leg2, sizeof(leg2), "%s\\forge_maps", app_dir);
		snprintf(dst, sizeof(dst), "%s\\forge_maps", data_sub);
		mig_merge_dir_recursive(leg2, dst, target_schema, logf, &moved, &backed);
	}
	else if (_stricmp(slug, "openforge") == 0)
	{
		char leg1[600];
		snprintf(leg1, sizeof(leg1), "%s\\OpenForge_data", app_dir);
		mig_merge_dir_recursive(leg1, data_sub, target_schema, logf, &moved, &backed);
	}

	if (logf)
	{
		fprintf(logf, "DONE schema %d -> %d (moved=%d, backed_up=%d)\n", cur_ver, target_schema, moved, backed);
		fclose(logf);
	}
	mig_write_schema(cookie, target_schema);
	if (log_summary && cap > 0)
		snprintf(log_summary, cap, "Migrated %s layout v%d -> v%d (%d moved, %d .bak preserved)",
			slug ? slug : "app", cur_ver, target_schema, moved, backed);
	return 1;
}

int fs_migrator_run_hub_root(
	const char *hub_root,
	char *log_summary,
	size_t cap)
{
	char live_dir[600], cookie[600], log_path[600];
	char leg_live[600], leg_sf[600], suite_sf[600], leg_toml[600], new_toml[600], leg_hub_toml[600];
	int cur_ver, moved = 0, backed = 0;
	FILE *logf;

	if (log_summary && cap > 0) log_summary[0] = '\0';
	if (!hub_root || !hub_root[0])
		return 0;

	snprintf(live_dir, sizeof(live_dir), "%s\\Suite\\FaberLive_data", hub_root);
	mig_ensure_dir(live_dir);
	snprintf(cookie, sizeof(cookie), "%s\\layout_version.txt", live_dir);
	cur_ver = mig_read_schema(cookie);
	if (cur_ver >= FS_HUB_LAYOUT_VERSION)
		return 1;

	snprintf(log_path, sizeof(log_path), "%s\\migration_v%d.log", live_dir, FS_HUB_LAYOUT_VERSION);
	logf = fopen(log_path, "a");

	snprintf(leg_live, sizeof(leg_live), "%s\\FaberLive_data", hub_root);
	mig_merge_dir_recursive(leg_live, live_dir, FS_HUB_LAYOUT_VERSION, logf, &moved, &backed);

	snprintf(leg_sf, sizeof(leg_sf), "%s\\SharedForge", hub_root);
	snprintf(suite_sf, sizeof(suite_sf), "%s\\Suite\\SharedForge", hub_root);
	mig_merge_dir_recursive(leg_sf, suite_sf, FS_HUB_LAYOUT_VERSION, logf, &moved, &backed);

	/* Promote FaberSuite.toml -> FaberOnline.toml cleanly without overwriting if FaberOnline.toml already exists */
	snprintf(new_toml, sizeof(new_toml), "%s\\Suite\\FaberOnline.toml", hub_root);
	snprintf(leg_toml, sizeof(leg_toml), "%s\\Suite\\fabersuite.toml", hub_root);
	snprintf(leg_hub_toml, sizeof(leg_hub_toml), "%s\\fabersuite.toml", hub_root);
	if (!mig_file_exists(new_toml))
	{
		if (mig_file_exists(leg_toml) && mig_move_or_copy(leg_toml, new_toml))
		{
			moved++;
			mig_log_line(logf, "PROMOTE Suite/fabersuite.toml -> Suite/FaberOnline.toml");
		}
		else if (mig_file_exists(leg_hub_toml) && mig_move_or_copy(leg_hub_toml, new_toml))
		{
			moved++;
			mig_log_line(logf, "PROMOTE fabersuite.toml -> Suite/FaberOnline.toml");
		}
	}

	/* Auto-migrate standalone Suite/FaberCE -> External/FaberCE & Suite/OpenForge -> External/OpenForge on upgrade */
	{
		char s_fce[600], e_fce[600], s_of[600], e_of[600];
		snprintf(s_fce, sizeof(s_fce), "%s\\Suite\\FaberCE", hub_root);
		snprintf(e_fce, sizeof(e_fce), "%s\\External\\FaberCE", hub_root);
		if (mig_dir_exists(s_fce) && !mig_dir_exists(e_fce))
			mig_merge_dir_recursive(s_fce, e_fce, FS_HUB_LAYOUT_VERSION, logf, &moved, &backed);

		snprintf(s_of, sizeof(s_of), "%s\\Suite\\OpenForge", hub_root);
		snprintf(e_of, sizeof(e_of), "%s\\External\\OpenForge", hub_root);
		if (mig_dir_exists(s_of) && !mig_dir_exists(e_of))
			mig_merge_dir_recursive(s_of, e_of, FS_HUB_LAYOUT_VERSION, logf, &moved, &backed);
	}

	if (logf)
	{
		fprintf(logf, "DONE hub schema %d -> %d (moved=%d, backed_up=%d)\n", cur_ver, FS_HUB_LAYOUT_VERSION, moved, backed);
		fclose(logf);
	}
	mig_write_schema(cookie, FS_HUB_LAYOUT_VERSION);
	if (log_summary && cap > 0)
		snprintf(log_summary, cap, "FaberOnline directory layout migrated (moved=%d, bak=%d).", moved, backed);
	return 1;
}
