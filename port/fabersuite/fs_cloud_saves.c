#include "fs_cloud_saves.h"
#include "fs_editions.h"
#include "sha256.h"
#include "zlib_prefixed.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#define FSV1_MAGIC_0 'F'
#define FSV1_MAGIC_1 'S'
#define FSV1_MAGIC_2 'V'
#define FSV1_MAGIC_3 '1'
#define FSV1_MAX_FILES 256
#define FSV1_MAX_RAW_BYTES (128U * 1024U * 1024U)
#define FSV1_MAX_SINGLE_FILE (32U * 1024U * 1024U)

static const char *const k_scope_names[FS_CLOUD_SCOPE_COUNT] = {
	"suite",
	"faberce",
	"openforge",
	"stubbs",
	"faberh3",
	"faberodst"
};

const char *fs_cloud_scope_name(int scope_idx)
{
	if (scope_idx < 0 || scope_idx >= FS_CLOUD_SCOPE_COUNT)
		return "suite";
	return k_scope_names[scope_idx];
}

int fs_cloud_scope_from_name(const char *name)
{
	int i;
	if (!name || !name[0]) return -1;
	for (i = 0; i < FS_CLOUD_SCOPE_COUNT; i++)
	{
		if (strcmp(name, k_scope_names[i]) == 0)
			return i;
	}
	return -1;
}

int fs_cloud_scope_for_edition(int edition_idx)
{
	switch (edition_idx)
	{
		case FS_ED_XBOX:
		case FS_ED_FABERCE:
		case FS_ED_SPV3:
			return FS_CLOUD_SCOPE_FABERCE;
		case FS_ED_OPENFORGE:
			return FS_CLOUD_SCOPE_OPENFORGE;
		case FS_ED_STUBBS:
			return FS_CLOUD_SCOPE_STUBBS;
		case FS_ED_FABERH3:
			return FS_CLOUD_SCOPE_FABERH3;
		case FS_ED_FABERODST:
			return FS_CLOUD_SCOPE_FABERODST;
		default:
			return -1;
	}
}

void fs_faberlive_sanitize_halo_profile_name(const char *gamertag, char *out_name, size_t cap)
{
	size_t max_chars;
	size_t len = 0;
	const unsigned char *p;
	if (!out_name || cap == 0)
		return;
	max_chars = cap - 1;
	if (max_chars > 11)
		max_chars = 11;
	p = (const unsigned char *)(gamertag ? gamertag : "");
	while (*p && (*p == ' ' || *p == '\t'))
		p++;
	while (*p && len < max_chars)
	{
		unsigned char ch = *p++;
		if (ch >= 0x20 && ch <= 0x7E)
			out_name[len++] = (char)ch;
	}
	while (len > 0 && out_name[len - 1] == ' ')
		len--;
	out_name[len] = '\0';
	if (!out_name[0])
		snprintf(out_name, cap, "%s", "Spartan");
}

static void sha256_hex_buf(const void *data, size_t len, char out_hex[65])
{
	static const char hex[] = "0123456789abcdef";
	unsigned char dig[32];
	struct sha256 ctx;
	int i;

	sha256_begin(&ctx);
	if (data && len > 0)
		sha256_add(&ctx, data, (int)len);
	sha256_end(&ctx, dig);
	for (i = 0; i < 32; i++)
	{
		out_hex[i * 2] = hex[(dig[i] >> 4) & 0xF];
		out_hex[i * 2 + 1] = hex[dig[i] & 0xF];
	}
	out_hex[64] = '\0';
}

size_t fs_cloud_base64_encoded_size(size_t in_len)
{
	return ((in_len + 2U) / 3U) * 4U + 1U;
}

int fs_cloud_base64_encode(const unsigned char *in, size_t in_len, char *out, size_t out_cap)
{
	static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t need, i = 0, j = 0;
	if (!out || out_cap == 0)
		return 0;
	need = fs_cloud_base64_encoded_size(in_len);
	if (out_cap < need)
		return 0;
	while (i < in_len)
	{
		uint32_t a = i < in_len ? in[i++] : 0;
		uint32_t b = i < in_len ? in[i++] : 0;
		uint32_t c = i < in_len ? in[i++] : 0;
		uint32_t triple = (a << 16) | (b << 8) | c;
		out[j++] = tbl[(triple >> 18) & 0x3F];
		out[j++] = tbl[(triple >> 12) & 0x3F];
		out[j++] = tbl[(triple >> 6) & 0x3F];
		out[j++] = tbl[triple & 0x3F];
	}
	if (in_len % 3U == 1U)
	{
		out[j - 1] = '=';
		out[j - 2] = '=';
	}
	else if (in_len % 3U == 2U)
	{
		out[j - 1] = '=';
	}
	out[j] = '\0';
	return 1;
}

static int b64_val(unsigned char c)
{
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	if (c == '+') return 62;
	if (c == '/') return 63;
	return -1;
}

int fs_cloud_base64_decode(const char *in, size_t in_len, unsigned char *out, size_t out_cap, size_t *out_len)
{
	size_t i = 0, j = 0;
	if (out_len) *out_len = 0;
	if (!in || !out || (in_len % 4U) != 0)
		return 0;
	while (i < in_len)
	{
		unsigned char c0 = (unsigned char)in[i++];
		unsigned char c1 = (unsigned char)in[i++];
		unsigned char c2 = (unsigned char)in[i++];
		unsigned char c3 = (unsigned char)in[i++];
		int v0 = b64_val(c0), v1 = b64_val(c1);
		int v2 = (c2 == '=') ? 0 : b64_val(c2);
		int v3 = (c3 == '=') ? 0 : b64_val(c3);
		uint32_t triple;
		if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0)
			return 0;
		if (c2 == '=' && c3 != '=')
			return 0;
		triple = ((uint32_t)v0 << 18) | ((uint32_t)v1 << 12) | ((uint32_t)v2 << 6) | (uint32_t)v3;
		if (j >= out_cap) return 0;
		out[j++] = (unsigned char)((triple >> 16) & 0xFF);
		if (c2 != '=')
		{
			if (j >= out_cap) return 0;
			out[j++] = (unsigned char)((triple >> 8) & 0xFF);
		}
		if (c3 != '=')
		{
			if (j >= out_cap) return 0;
			out[j++] = (unsigned char)(triple & 0xFF);
		}
	}
	if (out_len) *out_len = j;
	return 1;
}

static void write_u32_le(unsigned char *dst, uint32_t v)
{
	dst[0] = (unsigned char)(v & 0xFFU);
	dst[1] = (unsigned char)((v >> 8) & 0xFFU);
	dst[2] = (unsigned char)((v >> 16) & 0xFFU);
	dst[3] = (unsigned char)((v >> 24) & 0xFFU);
}

static uint32_t read_u32_le(const unsigned char *src)
{
	return (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

static void scope_root_dir(const char *suite_root, int scope_idx, char *out, size_t cap)
{
	switch (scope_idx)
	{
		case FS_CLOUD_SCOPE_SUITE:
			snprintf(out, cap, "%s\\Suite\\FaberLive_data", suite_root);
			break;
		case FS_CLOUD_SCOPE_FABERCE:
			snprintf(out, cap, "%s\\Suite\\FaberCE", suite_root);
			break;
		case FS_CLOUD_SCOPE_OPENFORGE:
			snprintf(out, cap, "%s\\Suite\\OpenForge", suite_root);
			break;
		case FS_CLOUD_SCOPE_STUBBS:
			snprintf(out, cap, "%s\\Suite\\Stubbs", suite_root);
			break;
		case FS_CLOUD_SCOPE_FABERH3:
			snprintf(out, cap, "%s\\Suite\\FaberH3\\saves", suite_root);
			break;
		case FS_CLOUD_SCOPE_FABERODST:
			snprintf(out, cap, "%s\\Suite\\FaberODST\\saves", suite_root);
			break;
		default:
			out[0] = '\0';
			break;
	}
}

static int ensure_dirs_for_path(const char *full_path, int has_filename)
{
#ifdef _WIN32
	char tmp[700];
	size_t i, len;
	if (!full_path || !full_path[0]) return 0;
	snprintf(tmp, sizeof(tmp), "%s", full_path);
	len = strlen(tmp);
	for (i = 0; i < len; i++)
	{
		if (tmp[i] == '/') tmp[i] = '\\';
	}
	for (i = 0; i < len; i++)
	{
		if (tmp[i] == '\\')
		{
			if (i == 0 || (i == 2 && tmp[1] == ':')) continue;
			tmp[i] = '\0';
			CreateDirectoryA(tmp, NULL);
			tmp[i] = '\\';
		}
	}
	if (!has_filename)
		CreateDirectoryA(tmp, NULL);
	return 1;
#else
	(void)full_path; (void)has_filename;
	return 0;
#endif
}

static void remove_directory_tree_win(const char *dir)
{
#ifdef _WIN32
	char pat[700];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	snprintf(pat, sizeof(pat), "%s\\*", dir);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			char sub[700];
			if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
				continue;
			snprintf(sub, sizeof(sub), "%s\\%s", dir, fd.cFileName);
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				remove_directory_tree_win(sub);
			else
			{
				SetFileAttributesA(sub, FILE_ATTRIBUTE_NORMAL);
				DeleteFileA(sub);
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	RemoveDirectoryA(dir);
#else
	(void)dir;
#endif
}

static int is_safe_archive_rel_path(int scope_idx, const char *rel)
{
	size_t i;
	if (!rel || !rel[0] || strlen(rel) > 220)
		return 0;
	if (rel[0] == '/' || rel[0] == '\\')
		return 0;
	if (strstr(rel, "..") != NULL)
		return 0;
	for (i = 0; rel[i]; i++)
	{
		unsigned char c = (unsigned char)rel[i];
		if (c < 0x20 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
			return 0;
	}
	if (scope_idx == FS_CLOUD_SCOPE_SUITE)
	{
		return strcmp(rel, "profile_local.txt") == 0 ||
			strcmp(rel, "faberce_cosmetics.txt") == 0 ||
			strcmp(rel, "suite_hubs.ini") == 0;
	}
	if (scope_idx == FS_CLOUD_SCOPE_FABERH3 || scope_idx == FS_CLOUD_SCOPE_FABERODST)
	{
		if (strncmp(rel, "dlc/", 4) == 0 || strstr(rel, ".map") != NULL)
			return 0;
		return strcmp(rel, "halo3.ini") == 0 ||
			strcmp(rel, "halo3_odst.ini") == 0 ||
			strcmp(rel, "faberh3_progress.json") == 0 ||
			strcmp(rel, "faberodst_progress.json") == 0 ||
			strcmp(rel, "profiles/catalog.txt") == 0 ||
			strncmp(rel, "profiles/", 9) == 0;
	}
	if (strcmp(rel, "z/lastprof.txt") == 0 ||
		strcmp(rel, "z/lastmpvr.txt") == 0 ||
		strcmp(rel, "z/last_language.dat") == 0 ||
		strcmp(rel, "u/saved_games/firefight_records.txt") == 0 ||
		strncmp(rel, "u/UDATA/", 8) == 0)
	{
		return 1;
	}
	return 0;
}

struct collected_file
{
	char rel_path[224];
	unsigned char *data;
	size_t size;
	long mtime;
};

static int collected_cmp(const void *a, const void *b)
{
	const struct collected_file *fa = (const struct collected_file *)a;
	const struct collected_file *fb = (const struct collected_file *)b;
	return strcmp(fa->rel_path, fb->rel_path);
}

static void add_collected_file(
	const char *base_dir,
	const char *rel_path,
	struct collected_file **arr,
	int *count,
	int *cap)
{
	char full[700];
	size_t i, flen;
	FILE *fp;
	struct stat st;
	unsigned char *buf;

	if (*count >= FSV1_MAX_FILES)
		return;
	snprintf(full, sizeof(full), "%s\\%s", base_dir, rel_path);
	flen = strlen(full);
	for (i = 0; i < flen; i++)
	{
		if (full[i] == '/') full[i] = '\\';
	}
	if (stat(full, &st) != 0 || st.st_size <= 0 || (size_t)st.st_size > FSV1_MAX_SINGLE_FILE)
		return;
	fp = fopen(full, "rb");
	if (!fp)
		return;
	buf = (unsigned char *)malloc((size_t)st.st_size);
	if (!buf) { fclose(fp); return; }
	if (fread(buf, 1, (size_t)st.st_size, fp) != (size_t)st.st_size)
	{
		free(buf);
		fclose(fp);
		return;
	}
	fclose(fp);

	if (*count >= *cap)
	{
		int ncap = (*cap == 0) ? 16 : (*cap * 2);
		struct collected_file *narr = (struct collected_file *)realloc(*arr, (size_t)ncap * sizeof(*narr));
		if (!narr) { free(buf); return; }
		*arr = narr;
		*cap = ncap;
	}
	memset(&(*arr)[*count], 0, sizeof(struct collected_file));
	snprintf((*arr)[*count].rel_path, sizeof((*arr)[*count].rel_path), "%s", rel_path);
	(*arr)[*count].data = buf;
	(*arr)[*count].size = (size_t)st.st_size;
	(*arr)[*count].mtime = (long)st.st_mtime;
	(*count)++;
}

static int udata_filename_allowlisted(const char *fname, int include_checkpoints)
{
	if (strcmp(fname, "blam.sav") == 0 ||
		strcmp(fname, "blam.lst") == 0 ||
		strcmp(fname, "SaveMeta.xbx") == 0 ||
		strcmp(fname, "firefight_records.txt") == 0 ||
		strcmp(fname, "settings.toml") == 0 ||
		strncmp(fname, "mcc_progress", 12) == 0)
	{
		return 1;
	}
	if (include_checkpoints && strcmp(fname, "savegame.bin") == 0)
		return 1;
	return 0;
}

static int pack_collected_list(
	const struct collected_file *files,
	int count,
	struct fs_cloud_archive *out_arch)
{
	size_t raw_size = 8;
	unsigned char *raw;
	size_t off = 8;
	uLongf bound;
	unsigned char *comp;
	z_stream zs;
	int i, rc;
	long max_mt = 0;

	for (i = 0; i < count; i++)
	{
		size_t plen = strlen(files[i].rel_path);
		raw_size += 8U + plen + files[i].size;
		if (files[i].mtime > max_mt) max_mt = files[i].mtime;
	}
	if (raw_size > FSV1_MAX_RAW_BYTES)
		return 0;

	raw = (unsigned char *)malloc(raw_size);
	if (!raw) return 0;
	raw[0] = FSV1_MAGIC_0;
	raw[1] = FSV1_MAGIC_1;
	raw[2] = FSV1_MAGIC_2;
	raw[3] = FSV1_MAGIC_3;
	write_u32_le(raw + 4, (uint32_t)count);
	for (i = 0; i < count; i++)
	{
		uint32_t plen = (uint32_t)strlen(files[i].rel_path);
		uint32_t dlen = (uint32_t)files[i].size;
		write_u32_le(raw + off, plen);
		write_u32_le(raw + off + 4, dlen);
		off += 8;
		memcpy(raw + off, files[i].rel_path, plen);
		off += plen;
		if (dlen > 0)
		{
			memcpy(raw + off, files[i].data, dlen);
			off += dlen;
		}
	}

	memset(&zs, 0, sizeof(zs));
	if (deflateInit(&zs, 6) != Z_OK)
	{
		free(raw);
		return 0;
	}
	bound = deflateBound(&zs, (uLong)raw_size);
	comp = (unsigned char *)malloc((size_t)bound);
	if (!comp)
	{
		deflateEnd(&zs);
		free(raw);
		return 0;
	}
	zs.next_in = (Bytef *)raw;
	zs.avail_in = (uInt)raw_size;
	zs.next_out = (Bytef *)comp;
	zs.avail_out = (uInt)bound;
	rc = deflate(&zs, Z_FINISH);
	deflateEnd(&zs);
	free(raw);

	if (rc != Z_STREAM_END)
	{
		free(comp);
		return 0;
	}

	memset(out_arch, 0, sizeof(*out_arch));
	out_arch->comp_data = comp;
	out_arch->comp_size = (size_t)zs.total_out;
	out_arch->raw_size = raw_size;
	out_arch->file_count = count;
	out_arch->max_mtime = max_mt;
	sha256_hex_buf(comp, out_arch->comp_size, out_arch->sha256_hex);
	return 1;
}

static int pack_scope_pass(const char *suite_root, int scope_idx, int include_checkpoints, struct fs_cloud_archive *out_arch)
{
	char base_dir[640];
	struct collected_file *files = NULL;
	int count = 0, cap = 0, i, ok = 0;

	scope_root_dir(suite_root, scope_idx, base_dir, sizeof(base_dir));
	if (!base_dir[0])
		return 0;

	if (scope_idx == FS_CLOUD_SCOPE_SUITE)
	{
		add_collected_file(base_dir, "profile_local.txt", &files, &count, &cap);
		add_collected_file(base_dir, "faberce_cosmetics.txt", &files, &count, &cap);
		add_collected_file(base_dir, "suite_hubs.ini", &files, &count, &cap);
	}
	else if (scope_idx == FS_CLOUD_SCOPE_FABERH3 || scope_idx == FS_CLOUD_SCOPE_FABERODST)
	{
		add_collected_file(base_dir, "halo3.ini", &files, &count, &cap);
		add_collected_file(base_dir, "halo3_odst.ini", &files, &count, &cap);
		add_collected_file(base_dir, "faberh3_progress.json", &files, &count, &cap);
		add_collected_file(base_dir, "faberodst_progress.json", &files, &count, &cap);
		add_collected_file(base_dir, "profiles/catalog.txt", &files, &count, &cap);
#ifdef _WIN32
		{
			char prof_pat[700];
			WIN32_FIND_DATAA fd_p;
			HANDLE h_p;
			snprintf(prof_pat, sizeof(prof_pat), "%s\\profiles\\*", base_dir);
			h_p = FindFirstFileA(prof_pat, &fd_p);
			if (h_p != INVALID_HANDLE_VALUE)
			{
				do
				{
					char sub_pat[700], rel[224];
					WIN32_FIND_DATAA fd_f;
					HANDLE h_f;
					if (!(fd_p.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
					if (strcmp(fd_p.cFileName, ".") == 0 || strcmp(fd_p.cFileName, "..") == 0) continue;
					snprintf(rel, sizeof(rel), "profiles/%s/profile.txt", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					snprintf(rel, sizeof(rel), "profiles/%s/profile_settings.bin", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					snprintf(rel, sizeof(rel), "profiles/%s/achievements.bin", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					snprintf(rel, sizeof(rel), "profiles/%s/odst-campaign.bin", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					snprintf(rel, sizeof(rel), "profiles/%s/odst-gpdt.bin", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					snprintf(rel, sizeof(rel), "profiles/%s/4D530877/profile_settings.bin", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					snprintf(rel, sizeof(rel), "profiles/%s/4D530877/achievements.bin", fd_p.cFileName);
					add_collected_file(base_dir, rel, &files, &count, &cap);
					if (include_checkpoints)
					{
						snprintf(sub_pat, sizeof(sub_pat), "%s\\profiles\\%s\\mmiof.bmf", base_dir, fd_p.cFileName);
						if (GetFileAttributesA(sub_pat) != INVALID_FILE_ATTRIBUTES)
						{
							snprintf(rel, sizeof(rel), "profiles/%s/mmiof.bmf", fd_p.cFileName);
							add_collected_file(base_dir, rel, &files, &count, &cap);
						}
					}
					(void)h_f; (void)fd_f;
				} while (FindNextFileA(h_p, &fd_p));
				FindClose(h_p);
			}
		}
#endif
	}
	else
	{
		add_collected_file(base_dir, "z/lastprof.txt", &files, &count, &cap);
		add_collected_file(base_dir, "z/lastmpvr.txt", &files, &count, &cap);
		add_collected_file(base_dir, "z/last_language.dat", &files, &count, &cap);
		add_collected_file(base_dir, "u/saved_games/firefight_records.txt", &files, &count, &cap);

#ifdef _WIN32
		{
			char udata_pat[700];
			WIN32_FIND_DATAA fd_dir;
			HANDLE h_dir;
			snprintf(udata_pat, sizeof(udata_pat), "%s\\u\\UDATA\\*", base_dir);
			h_dir = FindFirstFileA(udata_pat, &fd_dir);
			if (h_dir != INVALID_HANDLE_VALUE)
			{
				do
				{
					char sub_pat[700];
					WIN32_FIND_DATAA fd_f;
					HANDLE h_f;
					if (!(fd_dir.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
						continue;
					if (strcmp(fd_dir.cFileName, ".") == 0 || strcmp(fd_dir.cFileName, "..") == 0)
						continue;
					snprintf(sub_pat, sizeof(sub_pat), "%s\\u\\UDATA\\%s\\*", base_dir, fd_dir.cFileName);
					h_f = FindFirstFileA(sub_pat, &fd_f);
					if (h_f != INVALID_HANDLE_VALUE)
					{
						do
						{
							char rel[224];
							if (fd_f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
								continue;
							if (!udata_filename_allowlisted(fd_f.cFileName, include_checkpoints))
								continue;
							if (snprintf(rel, sizeof(rel), "u/UDATA/%s/%s", fd_dir.cFileName, fd_f.cFileName) < (int)sizeof(rel))
								add_collected_file(base_dir, rel, &files, &count, &cap);
						} while (FindNextFileA(h_f, &fd_f));
						FindClose(h_f);
					}
				} while (FindNextFileA(h_dir, &fd_dir));
				FindClose(h_dir);
			}
		}
#endif
	}

	if (count > 0)
	{
		qsort(files, (size_t)count, sizeof(files[0]), collected_cmp);
		ok = pack_collected_list(files, count, out_arch);
	}
	else
	{
		memset(out_arch, 0, sizeof(*out_arch));
		ok = 1;
	}

	for (i = 0; i < count; i++)
		free(files[i].data);
	free(files);
	return ok;
}

int fs_cloud_pack_scope(const char *suite_root, int scope_idx, struct fs_cloud_archive *out_arch)
{
	if (!suite_root || !suite_root[0] || !out_arch)
		return 0;
	memset(out_arch, 0, sizeof(*out_arch));
	if (!pack_scope_pass(suite_root, scope_idx, 1, out_arch))
		return 0;
	if (out_arch->comp_size > FS_CLOUD_MAX_COMP_BYTES)
	{
		fs_cloud_archive_free(out_arch);
		if (!pack_scope_pass(suite_root, scope_idx, 0, out_arch))
			return 0;
		if (out_arch->comp_size > FS_CLOUD_MAX_COMP_BYTES)
		{
			fs_cloud_archive_free(out_arch);
			return 0;
		}
	}
	return 1;
}

void fs_cloud_archive_free(struct fs_cloud_archive *arch)
{
	if (!arch) return;
	free(arch->comp_data);
	memset(arch, 0, sizeof(*arch));
}

int fs_cloud_unpack_scope(
	const char *suite_root,
	int scope_idx,
	const unsigned char *comp_data,
	size_t comp_size,
	const char *expected_sha256,
	int clear_existing_udata)
{
	char base_dir[640], actual_sha[65];
	z_stream zs;
	size_t cap = 262144U;
	unsigned char *raw = NULL;
	int rc;
	uint32_t file_count, i;
	size_t off = 8;

	if (!suite_root || !suite_root[0] || !comp_data || comp_size == 0)
		return 0;
	scope_root_dir(suite_root, scope_idx, base_dir, sizeof(base_dir));
	if (!base_dir[0])
		return 0;

	if (expected_sha256 && expected_sha256[0])
	{
		sha256_hex_buf(comp_data, comp_size, actual_sha);
		if (_stricmp(actual_sha, expected_sha256) != 0)
			return 0;
	}

	raw = (unsigned char *)malloc(cap);
	if (!raw) return 0;
	memset(&zs, 0, sizeof(zs));
	if (inflateInit(&zs) != Z_OK) { free(raw); return 0; }
	zs.next_in = (Bytef *)comp_data;
	zs.avail_in = (uInt)comp_size;
	for (;;)
	{
		if (zs.total_out >= cap)
		{
			size_t ncap = cap * 2U;
			unsigned char *nraw;
			if (ncap > FSV1_MAX_RAW_BYTES) { inflateEnd(&zs); free(raw); return 0; }
			nraw = (unsigned char *)realloc(raw, ncap);
			if (!nraw) { inflateEnd(&zs); free(raw); return 0; }
			raw = nraw;
			cap = ncap;
		}
		zs.next_out = (Bytef *)(raw + zs.total_out);
		zs.avail_out = (uInt)(cap - zs.total_out);
		rc = inflate(&zs, Z_NO_FLUSH);
		if (rc == Z_STREAM_END)
			break;
		if (rc != Z_OK)
		{
			inflateEnd(&zs);
			free(raw);
			return 0;
		}
	}
	{
		size_t raw_size = (size_t)zs.total_out;
		inflateEnd(&zs);

		if (raw_size < 8 || raw[0] != FSV1_MAGIC_0 || raw[1] != FSV1_MAGIC_1 ||
			raw[2] != FSV1_MAGIC_2 || raw[3] != FSV1_MAGIC_3)
		{
			free(raw);
			return 0;
		}
		file_count = read_u32_le(raw + 4);
		if (file_count > FSV1_MAX_FILES)
		{
			free(raw);
			return 0;
		}

		/* Pass 1: validate entire archive before touching disk */
		for (i = 0; i < file_count; i++)
		{
			uint32_t plen, dlen;
			char rel[224];
			if (off + 8U > raw_size) { free(raw); return 0; }
			plen = read_u32_le(raw + off);
			dlen = read_u32_le(raw + off + 4);
			off += 8U;
			if (plen == 0 || plen >= sizeof(rel) || dlen > FSV1_MAX_SINGLE_FILE || off + plen + dlen > raw_size)
			{
				free(raw);
				return 0;
			}
			memcpy(rel, raw + off, plen);
			rel[plen] = '\0';
			if (strlen(rel) != plen || !is_safe_archive_rel_path(scope_idx, rel))
			{
				free(raw);
				return 0;
			}
			off += plen + dlen;
		}
		if (off != raw_size)
		{
			free(raw);
			return 0;
		}

		/* Pass 2: clear stale UDATA & hdmu.map if requested for game scopes */
		if (clear_existing_udata && scope_idx != FS_CLOUD_SCOPE_SUITE)
		{
			char udata_dir[700], hdmu_path[700];
			snprintf(udata_dir, sizeof(udata_dir), "%s\\u\\UDATA", base_dir);
			remove_directory_tree_win(udata_dir);
			snprintf(hdmu_path, sizeof(hdmu_path), "%s\\z\\saved\\hdmu.map", base_dir);
			remove(hdmu_path);
		}

		/* Pass 3: write all files atomically in binary mode */
		off = 8;
		for (i = 0; i < file_count; i++)
		{
			uint32_t plen = read_u32_le(raw + off);
			uint32_t dlen = read_u32_le(raw + off + 4);
			char rel[224], full[700];
			size_t k, flen;
			FILE *fp;
			off += 8U;
			memcpy(rel, raw + off, plen);
			rel[plen] = '\0';
			off += plen;
			snprintf(full, sizeof(full), "%s\\%s", base_dir, rel);
			flen = strlen(full);
			for (k = 0; k < flen; k++)
			{
				if (full[k] == '/') full[k] = '\\';
			}
			ensure_dirs_for_path(full, 1);
			fp = fopen(full, "wb");
			if (!fp)
			{
				free(raw);
				return 0;
			}
			if (dlen > 0 && fwrite(raw + off, 1, dlen, fp) != dlen)
			{
				fclose(fp);
				free(raw);
				return 0;
			}
			fclose(fp);
			off += dlen;
		}
	}

	free(raw);
	return 1;
}

int fs_cloud_manifest_load(const char *suite_root, struct fs_cloud_sync_manifest *m)
{
	char path[640], line[512];
	FILE *fp;
	if (!m) return 0;
	memset(m, 0, sizeof(*m));
	if (!suite_root || !suite_root[0]) return 0;
	snprintf(path, sizeof(path), "%s\\Suite\\FaberLive_data\\cloud_sync_state.txt", suite_root);
	fp = fopen(path, "r");
	if (!fp) return 0;
	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "OWNER:", 6) == 0)
			snprintf(m->owner_id, sizeof(m->owner_id), "%s", line + 6);
		else if (strncmp(line, "SCOPE:", 6) == 0)
		{
			char sname[32] = "", sha[80] = "";
			int rev = 0, fcnt = 0;
			long ts = 0;
			if (sscanf(line + 6, "%31[^:]:%d:%ld:%d:%79s", sname, &rev, &ts, &fcnt, sha) >= 4)
			{
				int si = fs_cloud_scope_from_name(sname);
				if (si >= 0)
				{
					m->scopes[si].revision = rev;
					m->scopes[si].updated_at = ts;
					m->scopes[si].file_count = fcnt;
					snprintf(m->scopes[si].sha256_hex, sizeof(m->scopes[si].sha256_hex), "%s", sha);
				}
			}
		}
	}
	fclose(fp);
	return 1;
}

int fs_cloud_manifest_save(const char *suite_root, const struct fs_cloud_sync_manifest *m)
{
	char path[640];
	FILE *fp;
	int i;
	if (!suite_root || !suite_root[0] || !m) return 0;
	snprintf(path, sizeof(path), "%s\\Suite\\FaberLive_data\\cloud_sync_state.txt", suite_root);
	ensure_dirs_for_path(path, 1);
	fp = fopen(path, "w");
	if (!fp) return 0;
	fprintf(fp, "OWNER:%s\n", m->owner_id);
	for (i = 0; i < FS_CLOUD_SCOPE_COUNT; i++)
	{
		if (m->scopes[i].revision <= 0 && !m->scopes[i].sha256_hex[0])
			continue;
		fprintf(fp, "SCOPE:%s:%d:%ld:%d:%s\n",
			k_scope_names[i], m->scopes[i].revision, m->scopes[i].updated_at,
			m->scopes[i].file_count, m->scopes[i].sha256_hex[0] ? m->scopes[i].sha256_hex : "-");
	}
	fclose(fp);
	return 1;
}

static void sanitize_owner_folder(const char *owner_id, char *out, size_t cap)
{
	size_t i = 0;
	const char *p = (owner_id && owner_id[0]) ? owner_id : "local";
	while (*p && i + 1 < cap)
	{
		unsigned char c = (unsigned char)*p++;
		out[i++] = (isalnum(c) || c == '-' || c == '_') ? (char)c : '_';
	}
	out[i] = '\0';
}

int fs_cloud_stash_owner_saves(const char *suite_root, const char *owner_id)
{
	char safe_owner[64], dir[640];
	int i, stashed = 0;
	if (!suite_root || !suite_root[0] || !owner_id || !owner_id[0])
		return 0;
	sanitize_owner_folder(owner_id, safe_owner, sizeof(safe_owner));
	snprintf(dir, sizeof(dir), "%s\\Suite\\FaberLive_data\\vault_backups\\%s", suite_root, safe_owner);
	ensure_dirs_for_path(dir, 0);

	for (i = 0; i < FS_CLOUD_SCOPE_COUNT; i++)
	{
		struct fs_cloud_archive arch;
		if (fs_cloud_pack_scope(suite_root, i, &arch) && arch.file_count > 0 && arch.comp_size > 0)
		{
			char fpath[700];
			FILE *fp;
			snprintf(fpath, sizeof(fpath), "%s\\%s.fsv1", dir, k_scope_names[i]);
			fp = fopen(fpath, "wb");
			if (fp)
			{
				fwrite(arch.comp_data, 1, arch.comp_size, fp);
				fclose(fp);
				stashed++;
			}
		}
		fs_cloud_archive_free(&arch);
	}
	return stashed > 0;
}

int fs_cloud_restore_owner_stash(const char *suite_root, const char *owner_id)
{
	char safe_owner[64], dir[640];
	int i, restored = 0;
	if (!suite_root || !suite_root[0] || !owner_id || !owner_id[0])
		return 0;
	sanitize_owner_folder(owner_id, safe_owner, sizeof(safe_owner));
	snprintf(dir, sizeof(dir), "%s\\Suite\\FaberLive_data\\vault_backups\\%s", suite_root, safe_owner);
	for (i = 0; i < FS_CLOUD_SCOPE_COUNT; i++)
	{
		char fpath[700];
		struct stat st;
		FILE *fp;
		unsigned char *buf;
		snprintf(fpath, sizeof(fpath), "%s\\%s.fsv1", dir, k_scope_names[i]);
		if (stat(fpath, &st) != 0 || st.st_size <= 0 || (size_t)st.st_size > FS_CLOUD_MAX_COMP_BYTES)
			continue;
		fp = fopen(fpath, "rb");
		if (!fp) continue;
		buf = (unsigned char *)malloc((size_t)st.st_size);
		if (buf && fread(buf, 1, (size_t)st.st_size, fp) == (size_t)st.st_size)
		{
			if (fs_cloud_unpack_scope(suite_root, i, buf, (size_t)st.st_size, NULL, 1))
				restored++;
		}
		free(buf);
		fclose(fp);
	}
	return restored > 0;
}
