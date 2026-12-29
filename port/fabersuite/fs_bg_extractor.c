#include "fs_bg_extractor.h"
#include "fs_platform.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

int fs_bg_get_cache_dir(char *out, size_t cap)
{
	char base[512];
	if (!out || cap == 0)
		return 0;
	if (!fs_plat_get_local_appdata(base, sizeof(base)))
		return 0;
	snprintf(out, cap, "%s\\FaberOnline\\cache\\backgrounds", base);
	fs_plat_ensure_dir_recursive(out);
	return 1;
}

int fs_bg_get_user_dir(char *out, size_t cap)
{
	char base[512];
	if (!out || cap == 0)
		return 0;
	if (!fs_plat_get_local_appdata(base, sizeof(base)))
		return 0;
	snprintf(out, cap, "%s\\FaberOnline\\backgrounds", base);
	fs_plat_ensure_dir_recursive(out);
	return 1;
}

static int has_supported_img_ext(const char *name)
{
	const char *dot;
	if (!name) return 0;
	dot = strrchr(name, '.');
	if (!dot) return 0;
#ifdef _WIN32
	if (_stricmp(dot, ".png") == 0 || _stricmp(dot, ".jpg") == 0 ||
		_stricmp(dot, ".jpeg") == 0 || _stricmp(dot, ".webp") == 0 ||
		_stricmp(dot, ".bmp") == 0)
		return 1;
#else
	if (strcmp(dot, ".png") == 0 || strcmp(dot, ".jpg") == 0 ||
		strcmp(dot, ".jpeg") == 0 || strcmp(dot, ".webp") == 0 ||
		strcmp(dot, ".bmp") == 0)
		return 1;
#endif
	return 0;
}

static void scan_dir_images(const char *dir_path, const char *prefix_id, const char *prefix_label,
	struct fs_bg_item *out_items, int max_items, int *count)
{
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE hf;
	char pat[640];
	if (!dir_path || !dir_path[0] || !fs_plat_dir_exists(dir_path))
		return;
	snprintf(pat, sizeof(pat), "%s\\*", dir_path);
	hf = FindFirstFileA(pat, &fd);
	if (hf == INVALID_HANDLE_VALUE)
		return;
	do
	{
		if (*count >= max_items)
			break;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		if (!has_supported_img_ext(fd.cFileName))
			continue;
		snprintf(out_items[*count].id, sizeof(out_items[*count].id), "%s_%d", prefix_id, *count);
		snprintf(out_items[*count].label, sizeof(out_items[*count].label), "%s: %s", prefix_label, fd.cFileName);
		snprintf(out_items[*count].path, sizeof(out_items[*count].path), "%s\\%s", dir_path, fd.cFileName);
		(*count)++;
	} while (FindNextFileA(hf, &fd));
	FindClose(hf);
#else
	(void)dir_path; (void)prefix_id; (void)prefix_label; (void)out_items; (void)max_items; (void)count;
#endif
}

static void probe_mcc_game_loading_art(const char *mcc_root, const char *sub, const char *id, const char *label,
	struct fs_bg_item *out_items, int max_items, int *count)
{
	char dir[640];
	if (!mcc_root || !mcc_root[0] || *count >= max_items)
		return;
	snprintf(dir, sizeof(dir), "%s\\%s\\bink", mcc_root, sub);
	if (fs_plat_dir_exists(dir))
		scan_dir_images(dir, id, label, out_items, max_items, count);
	snprintf(dir, sizeof(dir), "%s\\%s\\ui\\backgrounds", mcc_root, sub);
	if (fs_plat_dir_exists(dir))
		scan_dir_images(dir, id, label, out_items, max_items, count);
}

int fs_bg_scan_local(const char *suite_root, const char *mcc_root_override,
	struct fs_bg_item *out_items, int max_items)
{
	int count = 0;
	char user_dir[512], cache_dir[512], local_dir[640];
	static const char *const k_mcc_candidates[] = {
		"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Halo The Master Chief Collection",
		"D:\\SteamLibrary\\steamapps\\common\\Halo The Master Chief Collection",
		"E:\\SteamLibrary\\steamapps\\common\\Halo The Master Chief Collection",
		"C:\\XboxGames\\Halo- The Master Chief Collection\\Content"
	};
	int i;

	if (!out_items || max_items <= 0)
		return 0;

	/* 1. User-supplied custom backgrounds folder */
	if (fs_bg_get_user_dir(user_dir, sizeof(user_dir)))
		scan_dir_images(user_dir, "user", "Custom", out_items, max_items, &count);

	/* 2. Cached local game extracts */
	if (fs_bg_get_cache_dir(cache_dir, sizeof(cache_dir)))
		scan_dir_images(cache_dir, "cache", "Game Cache", out_items, max_items, &count);

	/* 3. Suite-local GAME MAPS/backgrounds folder (if user dropped screenshots there) */
	if (suite_root && suite_root[0])
	{
		snprintf(local_dir, sizeof(local_dir), "%s\\GAME MAPS\\backgrounds", suite_root);
		scan_dir_images(local_dir, "maps", "Local", out_items, max_items, &count);
	}

	/* 4. Optional MCC install roots (read-only image probe — zero file mutation) */
	if (mcc_root_override && mcc_root_override[0] && fs_plat_dir_exists(mcc_root_override))
	{
		probe_mcc_game_loading_art(mcc_root_override, "halo1", "mcc_ce", "MCC CE", out_items, max_items, &count);
		probe_mcc_game_loading_art(mcc_root_override, "halo2", "mcc_h2", "MCC H2", out_items, max_items, &count);
		probe_mcc_game_loading_art(mcc_root_override, "halo3", "mcc_h3", "MCC H3", out_items, max_items, &count);
		probe_mcc_game_loading_art(mcc_root_override, "halo3odst", "mcc_odst", "MCC ODST", out_items, max_items, &count);
		probe_mcc_game_loading_art(mcc_root_override, "haloreach", "mcc_hr", "MCC Reach", out_items, max_items, &count);
	}
	else
	{
		for (i = 0; i < (int)(sizeof(k_mcc_candidates) / sizeof(k_mcc_candidates[0])); i++)
		{
			if (fs_plat_dir_exists(k_mcc_candidates[i]))
			{
				probe_mcc_game_loading_art(k_mcc_candidates[i], "halo1", "mcc_ce", "MCC CE", out_items, max_items, &count);
				probe_mcc_game_loading_art(k_mcc_candidates[i], "halo2", "mcc_h2", "MCC H2", out_items, max_items, &count);
				probe_mcc_game_loading_art(k_mcc_candidates[i], "halo3", "mcc_h3", "MCC H3", out_items, max_items, &count);
				probe_mcc_game_loading_art(k_mcc_candidates[i], "halo3odst", "mcc_odst", "MCC ODST", out_items, max_items, &count);
				probe_mcc_game_loading_art(k_mcc_candidates[i], "haloreach", "mcc_hr", "MCC Reach", out_items, max_items, &count);
				break;
			}
		}
	}

	return count;
}
