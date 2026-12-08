#include "fs_importers.h"
#include "xiso.h"
#include "spv3_extractor.h"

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

static void imp_maps_root(const char *suite_root, const struct fs_config *cfg, char *out, size_t cap)
{
	const char *m = (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS";
	if ((m[0] && m[1] == ':') || m[0] == '\\' || m[0] == '/')
		snprintf(out, cap, "%s", m);
	else
		snprintf(out, cap, "%s\\%s", suite_root, m);
}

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
		"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps", "spv3_maps"
	};
	char maps_root[600];
	int moved = 0, skipped = 0, i;

	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
#ifdef _WIN32
	CreateDirectoryA(maps_root, NULL);
#endif
	for (i = 0; i < 6; i++)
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

static void xiso_cb_noop(void *ctx, const char *file, unsigned long long done, unsigned long long total)
{
	(void)ctx; (void)file; (void)done; (void)total;
}

int fs_import_xbox_iso(
	const char *iso_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	char maps_root[600], err[256] = "";
	if (!iso_path || !iso_path[0])
		return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
#ifdef _WIN32
	CreateDirectoryA(maps_root, NULL);
#endif
	if (xiso_extract_maps(iso_path, maps_root, xiso_cb_noop, NULL, err, (int)sizeof(err)))
	{
		xiso_write_missing_loading_picture(iso_path, maps_root);
		if (msg_buf) snprintf(msg_buf, msg_sz, "Extracted Halo Xbox maps into %s\\maps", maps_root);
		return 1;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "%s", err[0] ? err : "Failed reading Halo Xbox .iso image");
	return 0;
}

int fs_import_spv3(
	const char *source_path,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
	char maps_root[600], spv3_dest[600];
	struct spv3_extract_plan plan;
	struct spv3_extract_progress prog;

	if (!source_path || !source_path[0])
		return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(spv3_dest, sizeof(spv3_dest), "%s\\spv3_maps", maps_root);
#ifdef _WIN32
	CreateDirectoryA(maps_root, NULL);
	CreateDirectoryA(spv3_dest, NULL);
#endif
	memset(&plan, 0, sizeof(plan));
	spv3_extract_reset();
	if (!spv3_extract_probe(source_path, spv3_dest, &plan) || !plan.valid)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "%s", plan.error_message[0] ? plan.error_message : "Invalid SPV3 source");
		return 0;
	}
	if (!spv3_extract_start(&plan))
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed starting SPV3 extraction");
		return 0;
	}
	do
	{
		spv3_extract_poll(&prog);
#ifdef _WIN32
		Sleep(25);
#endif
	} while (prog.state == SPV3_EXTRACT_PROBING || prog.state == SPV3_EXTRACT_RUNNING);

	if (prog.state == SPV3_EXTRACT_DONE)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Imported SPV3 maps (%d files) into %s", prog.files_done, spv3_dest);
		return 1;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "%s", prog.error_message[0] ? prog.error_message : "SPV3 import failed");
	return 0;
}

int fs_import_stubbs_folder(
	const char *source_dir,
	const char *suite_root,
	const struct fs_config *cfg,
	char *msg_buf,
	size_t msg_sz)
{
#ifdef _WIN32
	char maps_root[600], dst_dir[600], cand[600], pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	int copied = 0;

	if (!source_dir || !source_dir[0]) return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(dst_dir, sizeof(dst_dir), "%s\\stubbs_maps", maps_root);
	CreateDirectoryA(maps_root, NULL);
	CreateDirectoryA(dst_dir, NULL);

	/* Check <source_dir>/maps or <source_dir>/Data/maps or <source_dir> directly */
	snprintf(cand, sizeof(cand), "%s\\maps", source_dir);
	if (GetFileAttributesA(cand) == INVALID_FILE_ATTRIBUTES)
	{
		snprintf(cand, sizeof(cand), "%s\\Data\\maps", source_dir);
		if (GetFileAttributesA(cand) == INVALID_FILE_ATTRIBUTES)
			snprintf(cand, sizeof(cand), "%s", source_dir);
	}
	snprintf(pat, sizeof(pat), "%s\\*.map", cand);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "No .map files found in selected Stubbs folder");
		return 0;
	}
	do
	{
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			char s[600], d[600];
			snprintf(s, sizeof(s), "%s\\%s", cand, fd.cFileName);
			snprintf(d, sizeof(d), "%s\\%s", dst_dir, fd.cFileName);
			if (CopyFileA(s, d, FALSE))
				copied++;
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	if (msg_buf) snprintf(msg_buf, msg_sz, "Imported %d Stubbs map(s) into %s", copied, dst_dir);
	return copied > 0 ? 1 : 0;
#else
	(void)source_dir; (void)suite_root; (void)cfg;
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
#ifdef _WIN32
	char maps_root[600], dst_dir[600], cand[600], ui_probe[600], pat[600], gk[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	int copied = 0, has_ui = 0;

	if (!source_dir || !source_dir[0]) return 0;
	imp_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(dst_dir, sizeof(dst_dir), "%s\\maps", maps_root);

	/* Accept either a folder containing ui.map directly OR a root containing maps\ui.map */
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

	CreateDirectoryA(maps_root, NULL);
	CreateDirectoryA(dst_dir, NULL);
	snprintf(gk, sizeof(gk), "%s\\.gitkeep", dst_dir);
	DeleteFileA(gk);

	snprintf(pat, sizeof(pat), "%s\\*.map", cand);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				char s[600], d[600];
				snprintf(s, sizeof(s), "%s\\%s", cand, fd.cFileName);
				snprintf(d, sizeof(d), "%s\\%s", dst_dir, fd.cFileName);
				if (CopyFileA(s, d, FALSE))
				{
					copied++;
					if (_stricmp(fd.cFileName, "ui.map") == 0) has_ui = 1;
				}
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}

	{
		char s_tga[600], d_tga[600];
		snprintf(s_tga, sizeof(s_tga), "%s\\loading.tga", cand);
		snprintf(d_tga, sizeof(d_tga), "%s\\loading.tga", dst_dir);
		if (GetFileAttributesA(s_tga) != INVALID_FILE_ATTRIBUTES)
			CopyFileA(s_tga, d_tga, FALSE);
	}

	if (!has_ui)
	{
		if (msg_buf) snprintf(msg_buf, msg_sz, "Failed copying ui.map from %s", cand);
		return 0;
	}
	if (msg_buf) snprintf(msg_buf, msg_sz, "Imported %d Xbox map(s) (including ui.map) into %s", copied, dst_dir);
	return copied > 0 ? 1 : 0;
#else
	(void)source_dir; (void)suite_root; (void)cfg;
	if (msg_buf) snprintf(msg_buf, msg_sz, "Windows required");
	return 0;
#endif
}
