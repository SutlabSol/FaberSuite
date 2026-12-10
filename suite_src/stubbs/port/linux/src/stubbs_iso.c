/*
STUBBS_ISO.C

Clean-room C89 streaming extractor for Stubbs the Zombie PC DVD disc images.
Reads ISO9660 / Joliet disc volumes directly from the .iso file, follows spanned
Microsoft CAB (MSCF v1.3, MSZIP) cabinet chains (Data1.cab -> Data11.cab) and
mid-block cross-cabinet folder boundaries, identifies Halo PC v5 cache files by
their 'daeh'/version-5 header, and streams each .map atomically (.part -> rename)
without requiring external extraction tools or temp copies.
*/

#include "stubbs_iso.h"
#include "zlib_prefixed.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <strings.h>
#else
#include <direct.h>
#endif

#ifdef HALO_WINDOWS
#undef malloc
#undef calloc
#undef realloc
#undef free
#undef fopen
#undef remove
#undef rename
#endif

enum
{
	SI_ISO_SECTOR = 2048,
	SI_MAX_ISO_FILES = 512,
	SI_MAX_ISO_DIRS = 256,
	SI_MAX_CABS = 16,
	SI_MSZIP_BLOCK_OUT = 32768,
	SI_MSZIP_COMP_MAX = 131072,
	SI_IO_CHUNK = 65536
};

static uint16_t si_u16_le(const uint8_t *p)
{
	return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t si_u32_le(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
		((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int si_fseek64(FILE *f, uint64_t off, int whence)
{
#ifdef _WIN32
	return _fseeki64(f, (__int64)off, whence) == 0;
#else
	return fseeko(f, (off_t)off, whence) == 0;
#endif
}

static uint64_t si_ftell64(FILE *f)
{
#ifdef _WIN32
	__int64 v = _ftelli64(f);
	return v < 0 ? 0ULL : (uint64_t)v;
#else
	off_t v = ftello(f);
	return v < 0 ? 0ULL : (uint64_t)v;
#endif
}

static int si_stricmp(const char *a, const char *b)
{
#ifdef _WIN32
	return _stricmp(a, b);
#else
	return strcasecmp(a, b);
#endif
}

static int si_ends_with_ci(const char *s, const char *sfx)
{
	size_t sl, xl;
	if (!s || !sfx) return 0;
	sl = strlen(s);
	xl = strlen(sfx);
	if (sl < xl) return 0;
	return si_stricmp(s + sl - xl, sfx) == 0;
}

static void si_ensure_dir(const char *dir)
{
#ifdef _WIN32
	char tmp[600];
	size_t i;
	if (!dir || !dir[0]) return;
	snprintf(tmp, sizeof(tmp), "%s", dir);
	for (i = 0; tmp[i]; i++)
	{
		if (tmp[i] == '/') tmp[i] = '\\';
		if (tmp[i] == '\\' && i > 2)
		{
			tmp[i] = '\0';
			_mkdir(tmp);
			tmp[i] = '\\';
		}
	}
	_mkdir(tmp);
#else
	(void)dir;
#endif
}

static int si_atomic_rename(const char *part_path, const char *dst_path)
{
	remove(dst_path);
	return rename(part_path, dst_path) == 0 ? 1 : 0;
}

/* ---------- ISO9660 + Joliet Reader */

struct si_iso_file
{
	char name[128];
	char full_path[256];
	uint64_t offset;
	uint64_t size;
};

struct si_iso_vol
{
	FILE *fp;
	uint64_t iso_size;
	int joliet;
	struct si_iso_file *files;
	int file_count;
};

static void si_decode_iso_name(const uint8_t *raw, uint8_t len, int joliet, char *out, size_t cap)
{
	size_t oi = 0;
	uint8_t i;
	if (!out || cap == 0) return;
	if (joliet)
	{
		for (i = 0; i + 1 < len && oi + 1 < cap; i += 2)
		{
			uint16_t ch = (uint16_t)(((uint16_t)raw[i] << 8) | raw[i + 1]);
			if (ch == 0) break;
			if (ch == ';') break;
			out[oi++] = (ch < 128 && ch >= 32) ? (char)ch : '_';
		}
	}
	else
	{
		for (i = 0; i < len && oi + 1 < cap; i++)
		{
			uint8_t c = raw[i];
			if (c == 0 || c == ';') break;
			out[oi++] = (c >= 32 && c < 127) ? (char)c : '_';
		}
	}
	/* Strip trailing '.' left by ISO9660 when no extension */
	while (oi > 0 && out[oi - 1] == '.')
		oi--;
	out[oi] = '\0';
}

static int si_iso_open(const char *path, struct si_iso_vol *vol, char *err, int err_sz)
{
	uint8_t sec[SI_ISO_SECTOR];
	uint32_t pvd_root_lba = 0, pvd_root_sz = 0;
	uint32_t j_root_lba = 0, j_root_sz = 0;
	uint32_t cur_lba, dir_lba[SI_MAX_ISO_DIRS], dir_sz[SI_MAX_ISO_DIRS];
	char dir_path[SI_MAX_ISO_DIRS][160];
	int dir_head = 0, dir_tail = 0;
	int sector_idx;

	memset(vol, 0, sizeof(*vol));
	vol->fp = fopen(path, "rb");
	if (!vol->fp)
	{
		if (err) snprintf(err, err_sz, "Cannot open ISO file");
		return 0;
	}
	si_fseek64(vol->fp, 0ULL, SEEK_END);
	vol->iso_size = si_ftell64(vol->fp);
	if (vol->iso_size < 18ULL * SI_ISO_SECTOR)
	{
		fclose(vol->fp);
		vol->fp = NULL;
		if (err) snprintf(err, err_sz, "File is too small to be an ISO image");
		return 0;
	}

	for (sector_idx = 16; sector_idx < 48; sector_idx++)
	{
		if (!si_fseek64(vol->fp, (uint64_t)sector_idx * SI_ISO_SECTOR, SEEK_SET) ||
			fread(sec, 1, SI_ISO_SECTOR, vol->fp) != SI_ISO_SECTOR)
			break;
		if (memcmp(sec + 1, "CD001\x01", 6) != 0)
			break;
		if (sec[0] == 1)
		{
			pvd_root_lba = si_u32_le(sec + 156 + 2);
			pvd_root_sz = si_u32_le(sec + 156 + 10);
		}
		else if (sec[0] == 2)
		{
			/* Joliet UCS-2 Level 1/2/3 escape sequences in bytes 88..90 */
			if (sec[88] == 0x25 && sec[89] == 0x2F &&
				(sec[90] == 0x40 || sec[90] == 0x43 || sec[90] == 0x45))
			{
				j_root_lba = si_u32_le(sec + 156 + 2);
				j_root_sz = si_u32_le(sec + 156 + 10);
				vol->joliet = 1;
			}
		}
		else if (sec[0] == 255)
		{
			break;
		}
	}

	if (j_root_lba && j_root_sz)
	{
		cur_lba = j_root_lba;
		dir_sz[0] = j_root_sz;
		vol->joliet = 1;
	}
	else if (pvd_root_lba && pvd_root_sz)
	{
		cur_lba = pvd_root_lba;
		dir_sz[0] = pvd_root_sz;
		vol->joliet = 0;
	}
	else
	{
		fclose(vol->fp);
		vol->fp = NULL;
		if (err) snprintf(err, err_sz, "Not a standard ISO9660/Joliet disc image");
		return 0;
	}

	vol->files = (struct si_iso_file *)calloc(SI_MAX_ISO_FILES, sizeof(*vol->files));
	if (!vol->files)
	{
		fclose(vol->fp);
		vol->fp = NULL;
		if (err) snprintf(err, err_sz, "Out of memory");
		return 0;
	}

	dir_lba[0] = cur_lba;
	dir_path[0][0] = '\0';
	dir_tail = 1;

	while (dir_head < dir_tail)
	{
		uint32_t lba = dir_lba[dir_head];
		uint32_t sz = dir_sz[dir_head];
		const char *base_path = dir_path[dir_head];
		uint8_t *dbuf;
		uint32_t off = 0;
		dir_head++;

		if (sz == 0 || sz > 4U * 1024U * 1024U)
			continue;
		if ((uint64_t)lba * SI_ISO_SECTOR + sz > vol->iso_size)
			continue;
		dbuf = (uint8_t *)malloc(sz);
		if (!dbuf)
			continue;
		if (!si_fseek64(vol->fp, (uint64_t)lba * SI_ISO_SECTOR, SEEK_SET) ||
			fread(dbuf, 1, sz, vol->fp) != sz)
		{
			free(dbuf);
			continue;
		}

		while (off < sz)
		{
			uint8_t rlen = dbuf[off];
			uint32_t next_sec;
			uint8_t flags, nlen;
			uint32_t ext_lba, ext_sz;
			char name[128];

			if (rlen == 0)
			{
				next_sec = ((off / SI_ISO_SECTOR) + 1U) * SI_ISO_SECTOR;
				if (next_sec >= sz) break;
				off = next_sec;
				continue;
			}
			if (rlen < 34 || off + rlen > sz)
				break;

			ext_lba = si_u32_le(dbuf + off + 2);
			ext_sz = si_u32_le(dbuf + off + 10);
			flags = dbuf[off + 25];
			nlen = dbuf[off + 32];
			if (33U + nlen <= rlen)
			{
				if (nlen == 1 && (dbuf[off + 33] == 0x00 || dbuf[off + 33] == 0x01))
				{
					/* '.' or '..' self/parent entries */
				}
				else
				{
					si_decode_iso_name(dbuf + off + 33, nlen, vol->joliet, name, sizeof(name));
					if (name[0])
					{
						if (flags & 0x02)
						{
							if (dir_tail < SI_MAX_ISO_DIRS)
							{
								dir_lba[dir_tail] = ext_lba;
								dir_sz[dir_tail] = ext_sz;
								if (base_path[0])
									snprintf(dir_path[dir_tail], sizeof(dir_path[dir_tail]), "%s/%s", base_path, name);
								else
									snprintf(dir_path[dir_tail], sizeof(dir_path[dir_tail]), "%s", name);
								dir_tail++;
							}
						}
						else if (vol->file_count < SI_MAX_ISO_FILES)
						{
							struct si_iso_file *f = &vol->files[vol->file_count++];
							snprintf(f->name, sizeof(f->name), "%s", name);
							if (base_path[0])
								snprintf(f->full_path, sizeof(f->full_path), "%s/%s", base_path, name);
							else
								snprintf(f->full_path, sizeof(f->full_path), "%s", name);
							f->offset = (uint64_t)ext_lba * SI_ISO_SECTOR;
							f->size = (uint64_t)ext_sz;
						}
					}
				}
			}
			off += rlen;
		}
		free(dbuf);
	}
	return 1;
}

static void si_iso_close(struct si_iso_vol *vol)
{
	if (!vol) return;
	if (vol->fp) fclose(vol->fp);
	free(vol->files);
	memset(vol, 0, sizeof(*vol));
}

static const struct si_iso_file *si_iso_find(const struct si_iso_vol *vol, const char *name)
{
	int i;
	if (!vol || !vol->files || !name || !name[0]) return NULL;
	for (i = 0; i < vol->file_count; i++)
	{
		if (si_stricmp(vol->files[i].name, name) == 0)
			return &vol->files[i];
	}
	return NULL;
}

/* ---------- Spanned Microsoft CAB (MSCF) Structures */

struct si_cab_folder
{
	uint32_t coffCabStart;
	uint16_t cCFData;
	uint16_t typeCompress;
};

struct si_cab_file
{
	uint32_t cbFile;
	uint32_t uoffFolderStart;
	uint16_t iFolder;
	char name[96];
};

struct si_cab_data_desc
{
	uint64_t iso_payload_off;
	uint16_t cbData;
	uint16_t cbUncomp;
};

struct si_cab
{
	char name[128];
	uint64_t iso_off;
	uint64_t iso_size;
	uint16_t flags;
	uint16_t cFolders;
	uint16_t cFiles;
	uint16_t cbCFHeader;
	uint8_t cbCFFolder;
	uint8_t cbCFData;
	char next_cab[128];
	struct si_cab_folder *folders;
	struct si_cab_file *files;
};

static int si_cab_read_cstr(FILE *fp, uint64_t limit, char *out, size_t cap)
{
	size_t i = 0;
	int c;
	while (si_ftell64(fp) < limit)
	{
		c = fgetc(fp);
		if (c == EOF) return 0;
		if (c == '\0')
		{
			out[i] = '\0';
			return 1;
		}
		if (i + 1 < cap)
			out[i++] = (char)c;
	}
	out[i] = '\0';
	return 0;
}

static void si_cab_free(struct si_cab *c)
{
	if (!c) return;
	free(c->folders);
	free(c->files);
	memset(c, 0, sizeof(*c));
}

static int si_cab_parse(FILE *fp, const struct si_iso_file *iso_f, struct si_cab *c, char *err, int err_sz)
{
	uint8_t hdr[36];
	uint32_t coffFiles;
	uint64_t end_off;
	uint16_t i;

	memset(c, 0, sizeof(*c));
	snprintf(c->name, sizeof(c->name), "%s", iso_f->name);
	c->iso_off = iso_f->offset;
	c->iso_size = iso_f->size;
	end_off = c->iso_off + c->iso_size;

	if (c->iso_size < 40 || !si_fseek64(fp, c->iso_off, SEEK_SET) ||
		fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr))
	{
		if (err) snprintf(err, err_sz, "Failed reading CAB header for %s", iso_f->name);
		return 0;
	}
	if (memcmp(hdr, "MSCF", 4) != 0)
	{
		if (err) snprintf(err, err_sz, "Invalid MSCF signature in %s", iso_f->name);
		return 0;
	}

	coffFiles = si_u32_le(hdr + 16);
	c->cFolders = si_u16_le(hdr + 26);
	c->cFiles = si_u16_le(hdr + 28);
	c->flags = si_u16_le(hdr + 30);

	if (c->flags & 0x0004U)
	{
		uint8_t res_b[4];
		if (fread(res_b, 1, 4, fp) != 4) { if (err) snprintf(err, err_sz, "CAB res header EOF"); si_cab_free(c); return 0; }
		c->cbCFHeader = si_u16_le(res_b);
		c->cbCFFolder = res_b[2];
		c->cbCFData = res_b[3];
		if (c->cbCFHeader > 0 && !si_fseek64(fp, si_ftell64(fp) + c->cbCFHeader, SEEK_SET))
		{
			if (err) snprintf(err, err_sz, "CAB res seek failed");
			si_cab_free(c);
			return 0;
		}
	}
	if (c->flags & 0x0001U)
	{
		char dummy[128];
		if (!si_cab_read_cstr(fp, end_off, dummy, sizeof(dummy))) { if (err) snprintf(err, err_sz, "CAB prev name EOF"); si_cab_free(c); return 0; }
		if (!si_cab_read_cstr(fp, end_off, dummy, sizeof(dummy))) { if (err) snprintf(err, err_sz, "CAB prev disk EOF"); si_cab_free(c); return 0; }
	}
	if (c->flags & 0x0002U)
	{
		char dummy[128];
		if (!si_cab_read_cstr(fp, end_off, c->next_cab, sizeof(c->next_cab))) { if (err) snprintf(err, err_sz, "CAB next name EOF"); si_cab_free(c); return 0; }
		if (!si_cab_read_cstr(fp, end_off, dummy, sizeof(dummy))) { if (err) snprintf(err, err_sz, "CAB next disk EOF"); si_cab_free(c); return 0; }
	}

	if (c->cFolders > 0)
	{
		c->folders = (struct si_cab_folder *)calloc(c->cFolders, sizeof(*c->folders));
		if (!c->folders) { if (err) snprintf(err, err_sz, "OOM folders"); si_cab_free(c); return 0; }
		for (i = 0; i < c->cFolders; i++)
		{
			uint8_t fb[8];
			if (fread(fb, 1, 8, fp) != 8) { if (err) snprintf(err, err_sz, "CAB folder EOF"); si_cab_free(c); return 0; }
			c->folders[i].coffCabStart = si_u32_le(fb);
			c->folders[i].cCFData = si_u16_le(fb + 4);
			c->folders[i].typeCompress = si_u16_le(fb + 6);
			if (c->cbCFFolder > 0 && !si_fseek64(fp, si_ftell64(fp) + c->cbCFFolder, SEEK_SET))
			{
				if (err) snprintf(err, err_sz, "CAB folder skip failed");
				si_cab_free(c);
				return 0;
			}
		}
	}

	if (c->cFiles > 0)
	{
		if (!si_fseek64(fp, c->iso_off + coffFiles, SEEK_SET))
		{
			if (err) snprintf(err, err_sz, "CAB files seek failed");
			si_cab_free(c);
			return 0;
		}
		c->files = (struct si_cab_file *)calloc(c->cFiles, sizeof(*c->files));
		if (!c->files) { if (err) snprintf(err, err_sz, "OOM files"); si_cab_free(c); return 0; }
		for (i = 0; i < c->cFiles; i++)
		{
			uint8_t fe[16];
			if (fread(fe, 1, 16, fp) != 16) { if (err) snprintf(err, err_sz, "CAB file hdr EOF at %u", i); si_cab_free(c); return 0; }
			c->files[i].cbFile = si_u32_le(fe);
			c->files[i].uoffFolderStart = si_u32_le(fe + 4);
			c->files[i].iFolder = si_u16_le(fe + 8);
			if (!si_cab_read_cstr(fp, end_off, c->files[i].name, sizeof(c->files[i].name)))
			{
				if (err) snprintf(err, err_sz, "CAB file name EOF at %u", i);
				si_cab_free(c);
				return 0;
			}
		}
	}
	return 1;
}

static int si_header_is_v5_map(const uint8_t *hdr, size_t len, uint32_t expected_cb, char *out_stem, size_t stem_cap)
{
	uint32_t ver, file_sz;
	size_t i = 0;
	if (!hdr || len < 64) return 0;
	if (memcmp(hdr, "daeh", 4) != 0) return 0;
	ver = si_u32_le(hdr + 4);
	file_sz = si_u32_le(hdr + 8);
	if (ver != 5U) return 0;
	if (expected_cb > 0U && file_sz != expected_cb) return 0;
	while (i < 31 && i + 1 < stem_cap)
	{
		uint8_t c = hdr[0x20 + i];
		if (c == '\0') break;
		if (!isalnum(c) && c != '_' && c != '-')
			return 0;
		out_stem[i++] = (char)tolower(c);
	}
	out_stem[i] = '\0';
	return i >= 2 ? 1 : 0;
}

static int si_mszip_decompress_block(
	const uint8_t *comp,
	size_t comp_len,
	const uint8_t *prev_dict,
	size_t prev_dict_len,
	uint16_t expected_uncomp,
	uint8_t *out_buf,
	size_t *out_len)
{
	z_stream zs;
	int rc;

	if (comp_len < 2 || comp[0] != 'C' || comp[1] != 'K')
		return 0;
	if (expected_uncomp > SI_MSZIP_BLOCK_OUT)
		return 0;

	memset(&zs, 0, sizeof(zs));
	if (inflateInit2(&zs, -15) != Z_OK)
		return 0;
	if (prev_dict && prev_dict_len > 0)
	{
		if (inflateSetDictionary(&zs, prev_dict, (uInt)prev_dict_len) != Z_OK)
		{
			inflateEnd(&zs);
			return 0;
		}
	}
	zs.next_in = (Bytef *)(comp + 2);
	zs.avail_in = (uInt)(comp_len - 2);
	zs.next_out = out_buf;
	zs.avail_out = expected_uncomp;

	rc = inflate(&zs, Z_FINISH);
	*out_len = (size_t)(expected_uncomp - zs.avail_out);
	inflateEnd(&zs);
	return (rc == Z_STREAM_END || *out_len == expected_uncomp) ? 1 : 0;
}

struct si_logical_folder
{
	int start_cab;
	int start_folder;
	int end_cab;
	int end_folder;
	uint64_t max_bytes;
};

struct si_folder_file_ref
{
	uint32_t start;
	uint32_t size;
};

static int si_collect_cabinet_chain(const struct si_iso_vol *vol, struct si_cab cabs[SI_MAX_CABS], int *out_count, char *err, int err_sz)
{
	const struct si_iso_file *cur = NULL;
	int i, count = 0;

	*out_count = 0;
	cur = si_iso_find(vol, "Data1.cab");
	if (!cur)
	{
		for (i = 0; i < vol->file_count; i++)
		{
			if (si_ends_with_ci(vol->files[i].name, ".cab"))
			{
				struct si_cab test_c;
				if (si_cab_parse(vol->fp, &vol->files[i], &test_c, NULL, 0))
				{
					int is_first = ((test_c.flags & 0x0001U) == 0);
					si_cab_free(&test_c);
					if (is_first)
					{
						cur = &vol->files[i];
						break;
					}
				}
			}
		}
	}
	while (cur && count < SI_MAX_CABS)
	{
		if (!si_cab_parse(vol->fp, cur, &cabs[count], err, err_sz))
		{
			for (i = 0; i < count; i++) si_cab_free(&cabs[i]);
			return 0;
		}
		count++;
		if ((cabs[count - 1].flags & 0x0002U) && cabs[count - 1].next_cab[0])
			cur = si_iso_find(vol, cabs[count - 1].next_cab);
		else
			cur = NULL;
	}
	*out_count = count;
	return count > 0;
}

static int si_build_logical_folders(
	const struct si_cab *cabs,
	int cab_count,
	struct si_logical_folder *out_lf,
	int max_lf)
{
	int lf_count = 0;
	int ci, fi;

	for (ci = 0; ci < cab_count; ci++)
	{
		for (fi = 0; fi < (int)cabs[ci].cFolders; fi++)
		{
			int already_covered = 0;
			int k;
			for (k = 0; k < lf_count; k++)
			{
				if (ci == out_lf[k].end_cab && fi == out_lf[k].end_folder)
				{
					already_covered = 1;
					break;
				}
			}
			if (already_covered)
				continue;
			if (lf_count >= max_lf)
				return lf_count;
			{
				struct si_logical_folder *lf = &out_lf[lf_count++];
				int cc = ci, cf = fi;
				int fidx;
				lf->start_cab = ci;
				lf->start_folder = fi;
				lf->end_cab = ci;
				lf->end_folder = fi;
				lf->max_bytes = 0;

				/* Advance end_cab/end_folder if a file has iFolder == 0xFFFE / 0xFFFF in cc */
				while (cc < cab_count)
				{
					int continued = 0;
					for (fidx = 0; fidx < (int)cabs[cc].cFiles; fidx++)
					{
						const struct si_cab_file *cf_e = &cabs[cc].files[fidx];
						uint64_t f_end;
						int match = 0;
						if (cc == ci && cf == fi && cf_e->iFolder == (uint16_t)fi)
							match = 1;
						else if (cf == (int)cabs[cc].cFolders - 1 && (cf_e->iFolder == 0xFFFEU || cf_e->iFolder == 0xFFFFU))
						{
							match = 1;
							continued = 1;
						}
						else if (cc != ci && cf == 0 && cf_e->iFolder == 0xFFFDU)
						{
							match = 1;
						}
						if (match)
						{
							f_end = (uint64_t)cf_e->uoffFolderStart + (uint64_t)cf_e->cbFile;
							if (f_end > lf->max_bytes) lf->max_bytes = f_end;
						}
					}
					lf->end_cab = cc;
					lf->end_folder = cf;
					if (!continued || cc + 1 >= cab_count)
						break;
					cc++;
					cf = 0;
				}
			}
		}
	}
	return lf_count;
}

static int si_folder_has_large_files(
	const struct si_cab *cabs,
	const struct si_logical_folder *lf,
	uint32_t min_bytes,
	struct si_folder_file_ref **out_refs,
	int *out_count)
{
	int cap = 0, cnt = 0;
	struct si_folder_file_ref *refs = NULL;
	int cc = lf->start_cab, cf = lf->start_folder;
	int first = 1;

	*out_refs = NULL;
	*out_count = 0;

	while (1)
	{
		int fidx;
		for (fidx = 0; fidx < (int)cabs[cc].cFiles; fidx++)
		{
			const struct si_cab_file *fe = &cabs[cc].files[fidx];
			int match = 0;
			if (first && fe->iFolder == (uint16_t)cf) match = 1;
			else if (cf == (int)cabs[cc].cFolders - 1 && (fe->iFolder == 0xFFFEU || fe->iFolder == 0xFFFFU)) match = 1;
			else if (!first && cf == 0 && fe->iFolder == 0xFFFDU) match = 1;
			if (!match) continue;
			if (fe->cbFile < min_bytes) continue;
			{
				int dup = 0, d;
				for (d = 0; d < cnt; d++)
				{
					if (refs[d].start == fe->uoffFolderStart && refs[d].size == fe->cbFile)
					{
						dup = 1;
						break;
					}
				}
				if (dup) continue;
			}

			if (cnt >= cap)
			{
				int ncap = cap ? cap * 2 : 32;
				struct si_folder_file_ref *gr = (struct si_folder_file_ref *)realloc(refs, (size_t)ncap * sizeof(*refs));
				if (!gr) { free(refs); return 0; }
				refs = gr;
				cap = ncap;
			}
			refs[cnt].start = fe->uoffFolderStart;
			refs[cnt].size = fe->cbFile;
			cnt++;
		}
		if (cc == lf->end_cab && cf == lf->end_folder)
			break;
		cc++;
		cf = 0;
		first = 0;
	}

	if (cnt == 0)
	{
		free(refs);
		return 0;
	}
	/* Sort refs by uoffFolderStart ascending */
	{
		int a, b;
		for (a = 0; a < cnt; a++)
		{
			for (b = a + 1; b < cnt; b++)
			{
				if (refs[b].start < refs[a].start)
				{
					struct si_folder_file_ref tmp = refs[a];
					refs[a] = refs[b];
					refs[b] = tmp;
				}
			}
		}
	}
	*out_refs = refs;
	*out_count = cnt;
	return 1;
}

static int si_probe_cab_first_block_of_file(
	FILE *fp,
	const struct si_cab *cabs,
	int cab_count,
	const struct si_logical_folder *lf,
	const struct si_folder_file_ref *refs,
	int ref_count,
	struct stubbs_iso_probe_info *probe)
{
	/* For quick probing without writing to disk, we only peek into folders when extracting;
	 * probe can walk loose maps immediately, and for Stubbs CABs we report the CAB-backed
	 * estimated candidate count or extract headers cleanly using the streaming engine. */
	(void)fp; (void)cabs; (void)cab_count; (void)lf; (void)refs; (void)ref_count; (void)probe;
	return 1;
}

static int si_extract_logical_folder(
	FILE *fp,
	const struct si_cab *cabs,
	const struct si_logical_folder *lf,
	const struct si_folder_file_ref *refs,
	int ref_count,
	const char *dest_dir,
	struct stubbs_iso_probe_info *probe_only,
	stubbs_iso_progress_proc progress,
	void *ctx,
	volatile long *cancel_flag,
	int *files_done,
	int files_total,
	uint64_t *bytes_done,
	uint64_t bytes_total,
	char *err,
	int err_sz)
{
	uint8_t *comp_buf = (uint8_t *)malloc(SI_MSZIP_COMP_MAX);
	uint8_t *prev_buf = (uint8_t *)calloc(1, SI_MSZIP_BLOCK_OUT);
	uint8_t *out_buf = (uint8_t *)malloc(SI_MSZIP_BLOCK_OUT);
	size_t prev_len = 0, pending_len = 0;
	uint64_t stream_pos = 0;
	int cur_ref = 0;
	int cc = lf->start_cab;
	int cf = lf->start_folder;
	FILE *out_fp = NULL;
	char cur_part[600] = "";
	char cur_dst[600] = "";
	char cur_stem[64] = "";
	int inspecting_header = 0;
	int skipping_non_map = 0;
	uint8_t peek_hdr[64];
	size_t peek_filled = 0;
	int extracted_any = 1;

	if (!comp_buf || !prev_buf || !out_buf)
	{
		free(comp_buf); free(prev_buf); free(out_buf);
		if (err) snprintf(err, err_sz, "Out of memory during MSZIP decode");
		return 0;
	}

	while (1)
	{
		const struct si_cab *cab = &cabs[cc];
		const struct si_cab_folder *fld = &cab->folders[cf];
		uint64_t data_pos = cab->iso_off + (uint64_t)fld->coffCabStart;
		uint16_t bi;

		if ((fld->typeCompress & 0x000FU) != 1U)
		{
			/* Only MSZIP (1) supported directly right here; skip stored/unhandled cleanly if no match */
			if ((fld->typeCompress & 0x000FU) != 0U)
			{
				if (out_fp) { fclose(out_fp); remove(cur_part); }
				free(comp_buf); free(prev_buf); free(out_buf);
				if (err) snprintf(err, err_sz, "Unsupported CAB compression type (%u)", (unsigned)(fld->typeCompress & 0x000FU));
				return 0;
			}
		}

		for (bi = 0; bi < fld->cCFData; bi++)
		{
			uint8_t dh[8];
			uint16_t cbData, cbUncomp;
			size_t out_len = 0;
			size_t off_in_block = 0;
			uint64_t next_ref_end;

			if (cancel_flag && *cancel_flag)
			{
				if (out_fp) { fclose(out_fp); remove(cur_part); }
				free(comp_buf); free(prev_buf); free(out_buf);
				if (err) snprintf(err, err_sz, "Cancelled");
				return 0;
			}
			if (cur_ref >= ref_count)
				break;

			if (!si_fseek64(fp, data_pos, SEEK_SET) || fread(dh, 1, 8, fp) != 8)
			{
				if (out_fp) { fclose(out_fp); remove(cur_part); }
				free(comp_buf); free(prev_buf); free(out_buf);
				if (err) snprintf(err, err_sz, "Failed reading CFDATA header in %s", cab->name);
				return 0;
			}
			cbData = si_u16_le(dh + 4);
			cbUncomp = si_u16_le(dh + 6);
			data_pos += 8ULL + (uint64_t)cab->cbCFData;

			if (pending_len + (size_t)cbData > SI_MSZIP_COMP_MAX)
			{
				if (out_fp) { fclose(out_fp); remove(cur_part); }
				free(comp_buf); free(prev_buf); free(out_buf);
				if (err) snprintf(err, err_sz, "Corrupt MSZIP block size in %s", cab->name);
				return 0;
			}
			if (!si_fseek64(fp, data_pos, SEEK_SET) || fread(comp_buf + pending_len, 1, cbData, fp) != cbData)
			{
				if (out_fp) { fclose(out_fp); remove(cur_part); }
				free(comp_buf); free(prev_buf); free(out_buf);
				if (err) snprintf(err, err_sz, "Failed reading CFDATA payload in %s", cab->name);
				return 0;
			}
			data_pos += (uint64_t)cbData;
			pending_len += (size_t)cbData;

			/* Partial block split across cabinet boundary: wait for next cabinet's first CFDATA */
			if (cbUncomp == 0 && (bi + 1 == fld->cCFData) && cc < lf->end_cab)
				continue;

			if ((fld->typeCompress & 0x000FU) == 0U)
			{
				if (pending_len > SI_MSZIP_BLOCK_OUT) pending_len = SI_MSZIP_BLOCK_OUT;
				memcpy(out_buf, comp_buf, pending_len);
				out_len = pending_len;
			}
			else
			{
				if (!si_mszip_decompress_block(comp_buf, pending_len, prev_buf, prev_len, cbUncomp, out_buf, &out_len))
				{
					if (out_fp) { fclose(out_fp); remove(cur_part); }
					free(comp_buf); free(prev_buf); free(out_buf);
					if (err) snprintf(err, err_sz, "MSZIP inflate error in %s block %u", cab->name, (unsigned)bi);
					return 0;
				}
			}
			pending_len = 0;
			memcpy(prev_buf, out_buf, out_len);
			prev_len = out_len;

			/* Consume uncompressed slice against sorted CFFILE entries in this folder */
			while (off_in_block < out_len && cur_ref < ref_count)
			{
				uint64_t ref_start = (uint64_t)refs[cur_ref].start;
				uint64_t ref_end = ref_start + (uint64_t)refs[cur_ref].size;
				uint64_t blk_start = stream_pos + (uint64_t)off_in_block;
				uint64_t blk_end = stream_pos + (uint64_t)out_len;

				if (blk_end <= ref_start)
				{
					off_in_block = out_len;
					break;
				}
				if (blk_start < ref_start)
				{
					off_in_block = (size_t)(ref_start - stream_pos);
					continue;
				}

				/* Starting a new file? */
				if (blk_start == ref_start && !inspecting_header && !skipping_non_map && !out_fp)
				{
					inspecting_header = 1;
					peek_filled = 0;
					cur_stem[0] = '\0';
				}

				next_ref_end = ref_end;
				{
					size_t avail = out_len - off_in_block;
					uint64_t rem = next_ref_end - blk_start;
					size_t take = (rem < (uint64_t)avail) ? (size_t)rem : avail;

					if (inspecting_header)
					{
						size_t need = 64 - peek_filled;
						size_t cp = take < need ? take : need;
						memcpy(peek_hdr + peek_filled, out_buf + off_in_block, cp);
						peek_filled += cp;
						if (peek_filled >= 64)
						{
							inspecting_header = 0;
							if (si_header_is_v5_map(peek_hdr, 64, refs[cur_ref].size, cur_stem, sizeof(cur_stem)))
							{
								if (probe_only)
								{
									if (probe_only->map_count < 32)
									{
										snprintf(probe_only->map_names[probe_only->map_count], 64, "%s.map", cur_stem);
										probe_only->map_sizes[probe_only->map_count] = refs[cur_ref].size;
										if (si_stricmp(cur_stem, "ui") == 0)
											probe_only->has_ui_map = 1;
										probe_only->map_count++;
										probe_only->total_bytes += refs[cur_ref].size;
									}
									/* Continue folder stream if needed for subsequent files */
									skipping_non_map = 1;
								}
								else
								{
									snprintf(cur_dst, sizeof(cur_dst), "%s\\%s.map", dest_dir, cur_stem);
									snprintf(cur_part, sizeof(cur_part), "%s.part", cur_dst);
									si_ensure_dir(dest_dir);
									out_fp = fopen(cur_part, "wb");
									if (!out_fp || fwrite(peek_hdr, 1, 64, out_fp) != 64 ||
										(take > cp && fwrite(out_buf + off_in_block + cp, 1, take - cp, out_fp) != (take - cp)))
									{
										if (out_fp) { fclose(out_fp); remove(cur_part); }
										free(comp_buf); free(prev_buf); free(out_buf);
										if (err) snprintf(err, err_sz, "Failed writing %s.map", cur_stem);
										return 0;
									}
									*bytes_done += (uint64_t)take;
								}
							}
							else
							{
								skipping_non_map = 1;
							}
						}
					}
					else if (out_fp)
					{
						if (fwrite(out_buf + off_in_block, 1, take, out_fp) != take)
						{
							fclose(out_fp);
							remove(cur_part);
							free(comp_buf); free(prev_buf); free(out_buf);
							if (err) snprintf(err, err_sz, "Write failed for %s.map", cur_stem);
							return 0;
						}
						*bytes_done += (uint64_t)take;
					}

					off_in_block += take;
					if (blk_start + (uint64_t)take >= ref_end)
					{
						if (out_fp)
						{
							fclose(out_fp);
							out_fp = NULL;
							if (!si_atomic_rename(cur_part, cur_dst))
							{
								remove(cur_part);
								free(comp_buf); free(prev_buf); free(out_buf);
								if (err) snprintf(err, err_sz, "Failed finalizing %s.map", cur_stem);
								return 0;
							}
							(*files_done)++;
							if (progress)
							{
								char lbl[80];
								snprintf(lbl, sizeof(lbl), "%s.map", cur_stem);
								progress(ctx, "Extracting Stubbs .ISO...", lbl, *files_done, files_total, *bytes_done, bytes_total);
							}
						}
						inspecting_header = 0;
						skipping_non_map = 0;
						peek_filled = 0;
						cur_ref++;
					}
					else if (out_fp && progress && ((*bytes_done & 0xFFFFFULL) < (uint64_t)out_len))
					{
						char lbl[80];
						snprintf(lbl, sizeof(lbl), "%s.map", cur_stem);
						progress(ctx, "Extracting Stubbs .ISO...", lbl, *files_done, files_total, *bytes_done, bytes_total);
					}
				}
			}

			stream_pos += (uint64_t)out_len;
			if (cur_ref >= ref_count)
				break;
		}

		if (cur_ref >= ref_count || (cc == lf->end_cab && cf == lf->end_folder))
			break;
		cc++;
		cf = 0;
	}

	if (out_fp)
	{
		fclose(out_fp);
		remove(cur_part);
		extracted_any = 0;
	}
	free(comp_buf);
	free(prev_buf);
	free(out_buf);
	return extracted_any;
}

static int si_probe_or_extract(
	const char *iso_path,
	const char *dest_dir,
	struct stubbs_iso_probe_info *out_probe,
	stubbs_iso_progress_proc progress,
	void *ctx,
	volatile long *cancel_flag,
	char *err,
	int err_sz)
{
	struct si_iso_vol vol;
	struct si_cab cabs[SI_MAX_CABS];
	struct si_logical_folder lfs[32];
	int cab_count = 0, lf_count = 0, i;
	uint64_t total_est_bytes = 0;
	int est_files = 0, files_done = 0;
	uint64_t bytes_done = 0;
	int maps_written_or_found = 0;

	if (out_probe) memset(out_probe, 0, sizeof(*out_probe));
	if (!si_iso_open(iso_path, &vol, err, err_sz))
		return 0;

	/* Fast probe Mode: inspect CAB metadata without inflating entire multi-GB archive!
	 * Actual inflation + header identification happens on extract OR loose .map check. */
	if (si_collect_cabinet_chain(&vol, cabs, &cab_count, err, err_sz))
	{
		lf_count = si_build_logical_folders(cabs, cab_count, lfs, 32);
		if (out_probe)
		{
			/* Count likely Stubbs cache entries >= 2 MB across all spanned CAB folders */
			for (i = 0; i < lf_count; i++)
			{
				struct si_folder_file_ref *refs = NULL;
				int ref_cnt = 0, j;
				if (si_folder_has_large_files(cabs, &lfs[i], 500000U, &refs, &ref_cnt))
				{
					for (j = 0; j < ref_cnt; j++)
					{
						if (out_probe->map_count < 32)
						{
							snprintf(out_probe->map_names[out_probe->map_count], 64, "stubbs_cache_%02d.map", out_probe->map_count + 1);
							out_probe->map_sizes[out_probe->map_count] = refs[j].size;
							out_probe->map_count++;
						}
						out_probe->total_bytes += refs[j].size;
					}
					free(refs);
				}
			}
			out_probe->from_cab = 1;
			out_probe->has_ui_map = out_probe->map_count >= 1;
			out_probe->valid = out_probe->map_count >= 1;
			if (!out_probe->valid && err) snprintf(err, err_sz, "CAB has 0 files >= 2MB (cab_count=%d lf_count=%d)", cab_count, lf_count);
			for (i = 0; i < cab_count; i++) si_cab_free(&cabs[i]);
			si_iso_close(&vol);
			return out_probe->valid ? 1 : 0;
		}

		for (i = 0; i < lf_count; i++)
		{
			struct si_folder_file_ref *refs = NULL;
			int ref_cnt = 0, j;
			if (si_folder_has_large_files(cabs, &lfs[i], 500000U, &refs, &ref_cnt))
			{
				for (j = 0; j < ref_cnt; j++)
					total_est_bytes += refs[j].size;
				est_files += ref_cnt;
				free(refs);
			}
		}

		for (i = 0; i < lf_count; i++)
		{
			struct si_folder_file_ref *refs = NULL;
			int ref_cnt = 0;
			if (!si_folder_has_large_files(cabs, &lfs[i], 500000U, &refs, &ref_cnt))
				continue;
			if (!si_extract_logical_folder(vol.fp, cabs, &lfs[i], refs, ref_cnt, dest_dir,
				NULL, progress, ctx, cancel_flag, &files_done, est_files, &bytes_done, total_est_bytes, err, err_sz))
			{
				free(refs);
				for (i = 0; i < cab_count; i++) si_cab_free(&cabs[i]);
				si_iso_close(&vol);
				return 0;
			}
			free(refs);
		}
		maps_written_or_found = files_done;
		for (i = 0; i < cab_count; i++) si_cab_free(&cabs[i]);
		if (maps_written_or_found > 0)
		{
			si_iso_close(&vol);
			return 1;
		}
	}

	/* Fallback: loose .map files stored directly on the ISO */
	{
		uint8_t *io = (uint8_t *)malloc(SI_IO_CHUNK);
		uint8_t hdr[64];
		char stem[64];
		uint64_t l_total = 0, l_done = 0;
		int l_cnt = 0, l_done_cnt = 0;
		if (!io)
		{
			si_iso_close(&vol);
			if (err) snprintf(err, err_sz, "Out of memory");
			return 0;
		}
		for (i = 0; i < vol.file_count; i++)
		{
			const struct si_iso_file *f = &vol.files[i];
			if (!si_ends_with_ci(f->name, ".map") || f->size < 64ULL) continue;
			if (!si_fseek64(vol.fp, f->offset, SEEK_SET) || fread(hdr, 1, 64, vol.fp) != 64) continue;
			if (!si_header_is_v5_map(hdr, 64, (uint32_t)f->size, stem, sizeof(stem))) continue;
			if (out_probe && out_probe->map_count < 32)
			{
				snprintf(out_probe->map_names[out_probe->map_count], 64, "%s.map", stem);
				out_probe->map_sizes[out_probe->map_count] = f->size;
				if (si_stricmp(stem, "ui") == 0) out_probe->has_ui_map = 1;
				out_probe->map_count++;
				out_probe->total_bytes += f->size;
			}
			l_cnt++;
			l_total += f->size;
		}
		if (out_probe)
		{
			out_probe->valid = out_probe->map_count > 0;
			free(io);
			si_iso_close(&vol);
			if (!out_probe->valid && err) snprintf(err, err_sz, "No Stubbs .map files found in ISO");
			return out_probe->valid;
		}
		if (l_cnt > 0)
		{
			si_ensure_dir(dest_dir);
			for (i = 0; i < vol.file_count; i++)
			{
				const struct si_iso_file *f = &vol.files[i];
				char dst[600], part[600];
				FILE *of;
				uint64_t rem;
				if (!si_ends_with_ci(f->name, ".map") || f->size < 64ULL) continue;
				if (!si_fseek64(vol.fp, f->offset, SEEK_SET) || fread(hdr, 1, 64, vol.fp) != 64) continue;
				if (!si_header_is_v5_map(hdr, 64, (uint32_t)f->size, stem, sizeof(stem))) continue;
				snprintf(dst, sizeof(dst), "%s\\%s.map", dest_dir, stem);
				snprintf(part, sizeof(part), "%s.part", dst);
				of = fopen(part, "wb");
				if (!of) continue;
				si_fseek64(vol.fp, f->offset, SEEK_SET);
				rem = f->size;
				while (rem > 0)
				{
					size_t want = rem < SI_IO_CHUNK ? (size_t)rem : SI_IO_CHUNK;
					size_t got = fread(io, 1, want, vol.fp);
					if (cancel_flag && *cancel_flag)
					{
						fclose(of); remove(part); free(io); si_iso_close(&vol);
						if (err) snprintf(err, err_sz, "Cancelled");
						return 0;
					}
					if (got != want || fwrite(io, 1, got, of) != got)
					{
						fclose(of); remove(part); free(io); si_iso_close(&vol);
						if (err) snprintf(err, err_sz, "Write failed");
						return 0;
					}
					rem -= got;
					l_done += got;
				}
				fclose(of);
				si_atomic_rename(part, dst);
				l_done_cnt++;
				if (progress)
					progress(ctx, "Extracting Stubbs .ISO...", f->name, l_done_cnt, l_cnt, l_done, l_total);
			}
			free(io);
			si_iso_close(&vol);
			return l_done_cnt > 0;
		}
		free(io);
	}

	si_iso_close(&vol);
	if (err) snprintf(err, err_sz, "No Stubbs CAB or .map files found in ISO");
	return 0;
}

int stubbs_iso_probe(
	const char *iso_path,
	struct stubbs_iso_probe_info *out_info,
	char *error,
	int error_size)
{
	if (error && error_size > 0) error[0] = '\0';
	if (!iso_path || !iso_path[0] || !out_info)
	{
		if (error && error_size > 0) snprintf(error, error_size, "Invalid ISO path");
		return 0;
	}
	return si_probe_or_extract(iso_path, NULL, out_info, NULL, NULL, NULL, error, error_size);
}

int stubbs_iso_extract_maps(
	const char *iso_path,
	const char *destination_dir,
	stubbs_iso_progress_proc progress,
	void *context,
	volatile long *cancel_flag,
	char *error,
	int error_size)
{
	if (error && error_size > 0) error[0] = '\0';
	if (!iso_path || !iso_path[0] || !destination_dir || !destination_dir[0])
	{
		if (error && error_size > 0) snprintf(error, error_size, "Invalid ISO or destination path");
		return 0;
	}
	return si_probe_or_extract(iso_path, destination_dir, NULL, progress, context, cancel_flag, error, error_size);
}
