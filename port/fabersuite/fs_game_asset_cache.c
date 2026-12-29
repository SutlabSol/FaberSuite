#include "fs_game_asset_cache.h"
#include "fs_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#define GA_MAX_SRC_BYTES (128u * 1024u * 1024u)
#define GA_MAX_PNG_BYTES (256u * 1024u)

int fs_game_assets_get_root(char *out, size_t cap)
{
	char base[512];
	if (!out || cap == 0)
		return 0;
	if (!fs_plat_get_local_appdata(base, sizeof(base)))
		return 0;
	snprintf(out, cap, "%s\\FaberOnline\\cache\\game_assets", base);
	fs_plat_ensure_dir_recursive(out);
	return 1;
}

static unsigned long ga_r32be(const unsigned char *p)
{
	return ((unsigned long)p[0] << 24) |
		((unsigned long)p[1] << 16) |
		((unsigned long)p[2] << 8) |
		(unsigned long)p[3];
}

static int ga_valid_png_slice(const unsigned char *p, size_t len)
{
	static const unsigned char k_sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	size_t off = 8u;
	int saw_ihdr = 0;
	int saw_iend = 0;

	if (!p || len < 45u || len > GA_MAX_PNG_BYTES)
		return 0;
	if (memcmp(p, k_sig, 8u) != 0)
		return 0;
	while (off + 12u <= len)
	{
		unsigned long clen = ga_r32be(p + off);
		const unsigned char *tag = p + off + 4u;
		if (clen > len || off + 12u + (size_t)clen > len)
			return 0;
		if (off == 8u)
		{
			if (memcmp(tag, "IHDR", 4u) != 0 || clen != 13u)
				return 0;
			saw_ihdr = 1;
		}
		if (memcmp(tag, "IEND", 4u) == 0)
		{
			if (clen == 0 && off + 12u == len)
				saw_iend = 1;
			break;
		}
		off += 12u + (size_t)clen;
	}
	return saw_ihdr && saw_iend;
}

static int ga_write_atomic(const char *path, const unsigned char *data, size_t len)
{
	char tmp[640];
	FILE *f;
	if (!path || !data || len == 0)
		return 0;
	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	f = fopen(tmp, "wb");
	if (!f)
		return 0;
	if (fwrite(data, 1u, len, f) != len)
	{
		fclose(f);
		remove(tmp);
		return 0;
	}
	fclose(f);
#ifdef _WIN32
	if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		remove(tmp);
		return 0;
	}
	return 1;
#else
	if (rename(tmp, path) != 0)
	{
		remove(tmp);
		return 0;
	}
	return 1;
#endif
}

int fs_game_assets_extract_xdbf_pngs_mem(
	const unsigned char *data,
	size_t data_len,
	const char *out_dir,
	int max_pngs)
{
	static const unsigned char k_sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	size_t pos = 0;
	int extracted = 0;

	if (!data || data_len < 45u || !out_dir || !out_dir[0] || max_pngs <= 0)
		return 0;
	fs_plat_ensure_dir_recursive(out_dir);

	/* Walk embedded PNG payloads inside Xbox 360 XDBF/SPA/XEX blobs */
	while (pos + 45u <= data_len && extracted < max_pngs)
	{
		size_t found = data_len;
		size_t i;
		size_t coff;
		int ok = 0;

		for (i = pos; i + 8u <= data_len; i++)
		{
			if (data[i] == 0x89u && memcmp(data + i, k_sig, 8u) == 0)
			{
				found = i;
				break;
			}
		}
		if (found >= data_len)
			break;

		coff = found + 8u;
		while (coff + 12u <= data_len && (coff - found) <= GA_MAX_PNG_BYTES)
		{
			unsigned long clen = ga_r32be(data + coff);
			const unsigned char *tag = data + coff + 4u;
			if (clen > GA_MAX_PNG_BYTES || coff + 12u + (size_t)clen > data_len)
				break;
			if (coff == found + 8u && (memcmp(tag, "IHDR", 4u) != 0 || clen != 13u))
				break;
			if (memcmp(tag, "IEND", 4u) == 0 && clen == 0)
			{
				size_t png_len = (coff + 12u) - found;
				if (ga_valid_png_slice(data + found, png_len))
				{
					char out_path[640];
					snprintf(out_path, sizeof(out_path), "%s\\ach_%d.png", out_dir, extracted);
					if (ga_write_atomic(out_path, data + found, png_len))
						extracted++;
					pos = found + png_len;
					ok = 1;
				}
				break;
			}
			coff += 12u + (size_t)clen;
		}
		if (!ok)
			pos = found + 8u;
	}
	return extracted;
}

int fs_game_assets_extract_xdbf_pngs_file(
	const char *src_path,
	const char *out_dir,
	int max_pngs)
{
	FILE *f;
	long sz;
	unsigned char *buf;
	int got = 0;

	if (!src_path || !src_path[0] || !out_dir || max_pngs <= 0)
		return 0;
	f = fopen(src_path, "rb");
	if (!f)
		return 0;
	if (fseek(f, 0, SEEK_END) != 0 || (sz = ftell(f)) < 45L || (unsigned long)sz > GA_MAX_SRC_BYTES)
	{
		fclose(f);
		return 0;
	}
	fseek(f, 0, SEEK_SET);
	buf = (unsigned char *)malloc((size_t)sz);
	if (!buf)
	{
		fclose(f);
		return 0;
	}
	if (fread(buf, 1u, (size_t)sz, f) == (size_t)sz)
		got = fs_game_assets_extract_xdbf_pngs_mem(buf, (size_t)sz, out_dir, max_pngs);
	free(buf);
	fclose(f);
	return got;
}

static int ga_has_img_ext(const char *name)
{
	const char *dot;
	if (!name) return 0;
	dot = strrchr(name, '.');
	if (!dot) return 0;
#ifdef _WIN32
	return _stricmp(dot, ".png") == 0 || _stricmp(dot, ".jpg") == 0 ||
		_stricmp(dot, ".jpeg") == 0 || _stricmp(dot, ".bmp") == 0;
#else
	return strcmp(dot, ".png") == 0 || strcmp(dot, ".jpg") == 0 ||
		strcmp(dot, ".jpeg") == 0 || strcmp(dot, ".bmp") == 0;
#endif
}

static void ga_copy_image_file(const char *src, const char *dst)
{
	FILE *fi;
	long sz;
	unsigned char *buf;

	if (fs_plat_file_exists(dst))
		return;
	fi = fopen(src, "rb");
	if (!fi)
		return;
	if (fseek(fi, 0, SEEK_END) != 0 || (sz = ftell(fi)) <= 0 || (unsigned long)sz > 8u * 1024u * 1024u)
	{
		fclose(fi);
		return;
	}
	fseek(fi, 0, SEEK_SET);
	buf = (unsigned char *)malloc((size_t)sz);
	if (!buf)
	{
		fclose(fi);
		return;
	}
	if (fread(buf, 1u, (size_t)sz, fi) == (size_t)sz)
		ga_write_atomic(dst, buf, (size_t)sz);
	free(buf);
	fclose(fi);
}

static void ga_copy_dir_images(const char *src_dir, const char *dst_dir, int max_files)
{
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE hf;
	char pat[640];
	int copied = 0;

	if (!src_dir || !dst_dir || !fs_plat_dir_exists(src_dir))
		return;
	fs_plat_ensure_dir_recursive(dst_dir);
	snprintf(pat, sizeof(pat), "%s\\*", src_dir);
	hf = FindFirstFileA(pat, &fd);
	if (hf == INVALID_HANDLE_VALUE)
		return;
	do
	{
		char sp[640];
		char dp[640];
		if (copied >= max_files)
			break;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		if (!ga_has_img_ext(fd.cFileName))
			continue;
		snprintf(sp, sizeof(sp), "%s\\%s", src_dir, fd.cFileName);
		snprintf(dp, sizeof(dp), "%s\\%s", dst_dir, fd.cFileName);
		ga_copy_image_file(sp, dp);
		copied++;
	} while (FindNextFileA(hf, &fd));
	FindClose(hf);
#else
	(void)src_dir; (void)dst_dir; (void)max_files;
#endif
}

static void ga_scan_xdbf_dir(const char *dir_path, const char *ach_out_dir, int *total_out, int max_total)
{
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE hf;
	char pat[640];
	if (!dir_path || !fs_plat_dir_exists(dir_path) || *total_out >= max_total)
		return;
	snprintf(pat, sizeof(pat), "%s\\*", dir_path);
	hf = FindFirstFileA(pat, &fd);
	if (hf == INVALID_HANDLE_VALUE)
		return;
	do
	{
		const char *dot;
		char full[640];
		if (*total_out >= max_total)
			break;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		dot = strrchr(fd.cFileName, '.');
		if (!dot)
			continue;
		if (_stricmp(dot, ".xex") == 0 || _stricmp(dot, ".spa") == 0)
		{
			snprintf(full, sizeof(full), "%s\\%s", dir_path, fd.cFileName);
			*total_out += fs_game_assets_extract_xdbf_pngs_file(full, ach_out_dir, max_total - *total_out);
		}
	} while (FindNextFileA(hf, &fd));
	FindClose(hf);
#else
	(void)dir_path; (void)ach_out_dir; (void)total_out; (void)max_total;
#endif
}

static int ga_resolve_first_existing(const char *const *cands, int n, char *out_path, size_t cap)
{
	int i;
	size_t j;
	if (!out_path || cap == 0)
		return 0;
	for (i = 0; i < n; i++)
	{
		if (cands[i] && cands[i][0] && fs_plat_file_exists(cands[i]))
		{
			snprintf(out_path, cap, "%s", cands[i]);
			for (j = 0; out_path[j]; j++)
			{
				if (out_path[j] == '\\')
					out_path[j] = '/';
			}
			return 1;
		}
	}
	return 0;
}

int fs_game_assets_resolve_rank_icon(
	const char *game_slug,
	const char *rank_slug,
	int tier_idx,
	char *out_path,
	size_t cap)
{
	char root[512];
	char c0[640];
	char c1[640];
	const char *cands[2];

	if (!game_slug || !out_path || cap == 0)
		return 0;
	if (!fs_game_assets_get_root(root, sizeof(root)))
		return 0;
	snprintf(c0, sizeof(c0), "%s\\%s\\ranks\\%s.png", root, game_slug, (rank_slug && rank_slug[0]) ? rank_slug : "default");
	snprintf(c1, sizeof(c1), "%s\\%s\\ranks\\rank_%d.png", root, game_slug, tier_idx);
	cands[0] = c0;
	cands[1] = c1;
	return ga_resolve_first_existing(cands, 2, out_path, cap);
}

int fs_game_assets_resolve_ach_icon(
	const char *game_slug,
	const char *ach_key,
	int idx,
	int unlocked,
	char *out_path,
	size_t cap)
{
	char root[512];
	char c0[640];
	char c1[640];
	char c2[640];
	const char *cands[3];

	(void)unlocked;
	if (!game_slug || !out_path || cap == 0)
		return 0;
	if (!fs_game_assets_get_root(root, sizeof(root)))
		return 0;
	snprintf(c0, sizeof(c0), "%s\\%s\\achievements\\%s.png", root, game_slug, (ach_key && ach_key[0]) ? ach_key : "none");
	snprintf(c1, sizeof(c1), "%s\\%s\\achievements\\ach_%d.png", root, game_slug, idx);
	snprintf(c2, sizeof(c2), "%s\\%s\\achievements\\ach_%02d.png", root, game_slug, idx);
	cands[0] = c0;
	cands[1] = c1;
	cands[2] = c2;
	return ga_resolve_first_existing(cands, 3, out_path, cap);
}

int fs_game_assets_resolve_armor_preview(
	const char *game_slug,
	int armor_preset,
	char *out_path,
	size_t cap)
{
	char root[512];
	char c0[640];
	char c1[640];
	const char *cands[2];

	if (!game_slug || !out_path || cap == 0)
		return 0;
	if (!fs_game_assets_get_root(root, sizeof(root)))
		return 0;
	snprintf(c0, sizeof(c0), "%s\\%s\\armor\\preset_%d.png", root, game_slug, armor_preset);
	snprintf(c1, sizeof(c1), "%s\\%s\\armor\\preview.png", root, game_slug);
	cands[0] = c0;
	cands[1] = c1;
	return ga_resolve_first_existing(cands, 2, out_path, cap);
}

/* Implementation taking explicit dirs so unit tests don't need full struct fs_app */
static void ga_scan_one_game(
	const char *cache_root,
	const char *slug,
	const char *install_dir,
	const char *mcc_subdir,
	const char *mcc_root,
	int force_rescan)
{
	char gdir[600];
	char stamp[640];
	char ach_dir[640];
	char rank_dir[640];
	char armor_dir[640];
	int extracted = 0;

	snprintf(gdir, sizeof(gdir), "%s\\%s", cache_root, slug);
	snprintf(stamp, sizeof(stamp), "%s\\.scan_v2", gdir);
	if (!force_rescan && fs_plat_file_exists(stamp))
		return;

	snprintf(ach_dir, sizeof(ach_dir), "%s\\achievements", gdir);
	snprintf(rank_dir, sizeof(rank_dir), "%s\\ranks", gdir);
	snprintf(armor_dir, sizeof(armor_dir), "%s\\armor", gdir);
	fs_plat_ensure_dir_recursive(ach_dir);
	fs_plat_ensure_dir_recursive(rank_dir);
	fs_plat_ensure_dir_recursive(armor_dir);

	if (install_dir && install_dir[0] && fs_plat_dir_exists(install_dir))
	{
		static const char *const k_extra_subs[4] = { "Decomp", "Xbox360", "Content", "Game" };
		char sub[640];
		int s;
		ga_scan_xdbf_dir(install_dir, ach_dir, &extracted, 64);
		for (s = 0; s < 4; s++)
		{
			snprintf(sub, sizeof(sub), "%s\\%s", install_dir, k_extra_subs[s]);
			ga_scan_xdbf_dir(sub, ach_dir, &extracted, 64);
		}
		snprintf(sub, sizeof(sub), "%s\\assets\\ranks", install_dir);
		ga_copy_dir_images(sub, rank_dir, 64);
		snprintf(sub, sizeof(sub), "%s\\assets\\achievements", install_dir);
		ga_copy_dir_images(sub, ach_dir, 64);
		snprintf(sub, sizeof(sub), "%s\\assets\\armor", install_dir);
		ga_copy_dir_images(sub, armor_dir, 32);
	}

	if (mcc_root && mcc_root[0] && mcc_subdir && mcc_subdir[0] && fs_plat_dir_exists(mcc_root))
	{
		char sub[640];
		snprintf(sub, sizeof(sub), "%s\\%s\\ui\\ranks", mcc_root, mcc_subdir);
		ga_copy_dir_images(sub, rank_dir, 64);
		snprintf(sub, sizeof(sub), "%s\\%s\\ui\\achievements", mcc_root, mcc_subdir);
		ga_copy_dir_images(sub, ach_dir, 64);
		snprintf(sub, sizeof(sub), "%s\\%s\\ui\\armor", mcc_root, mcc_subdir);
		ga_copy_dir_images(sub, armor_dir, 32);
	}

	ga_write_atomic(stamp, (const unsigned char *)"v1\n", 3u);
}

#ifndef FS_GAME_ASSET_CACHE_STANDALONE
#include "fs_app_internal.h"

int fs_game_assets_scan_installed(struct fs_app *app, int force_rescan)
{
	static const struct {
		int ed_id;
		const char *slug;
		const char *mcc_sub;
	} k_map[5] = {
		{ FS_ED_FABERCE,   "halo_ce", "halo1" },
		{ FS_ED_FABERH2,   "halo_2",  "halo2" },
		{ FS_ED_FABERH3,   "halo_3",  "halo3" },
		{ FS_ED_FABERODST, "odst",    "halo3odst" },
		{ FS_ED_FABERHR,   "reach",   "haloreach" }
	};
	static const char *const k_mcc_roots[] = {
		"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Halo The Master Chief Collection",
		"D:\\SteamLibrary\\steamapps\\common\\Halo The Master Chief Collection",
		"E:\\SteamLibrary\\steamapps\\common\\Halo The Master Chief Collection",
		"C:\\XboxGames\\Halo- The Master Chief Collection\\Content"
	};
	char root[512];
	const char *mcc_root = "";
	int i, scanned = 0;

	if (!app || !fs_game_assets_get_root(root, sizeof(root)))
		return 0;

	if (app->cfg.mcc_root_override[0] && fs_plat_dir_exists(app->cfg.mcc_root_override))
		mcc_root = app->cfg.mcc_root_override;
	else
	{
		for (i = 0; i < (int)(sizeof(k_mcc_roots) / sizeof(k_mcc_roots[0])); i++)
		{
			if (fs_plat_dir_exists(k_mcc_roots[i]))
			{
				mcc_root = k_mcc_roots[i];
				break;
			}
		}
	}

	for (i = 0; i < 5; i++)
	{
		int ed = k_map[i].ed_id;
		if (app->rt[ed].installed)
		{
			ga_scan_one_game(root, k_map[i].slug, app->rt[ed].resolved_dir, k_map[i].mcc_sub, mcc_root, force_rescan);
			scanned++;
		}
	}
	return scanned;
}
#endif
