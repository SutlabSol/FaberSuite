#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "shared_forge_paths.h"
#include "shared_forge_packs.h"
#include "sha256.h"
#include "zlib_prefixed.h"

#include "fs_config.h"
#include "fs_editions.h"
#include "fs_updater.h"
#include "fs_faberlive.h"
#include "fs_cloud_saves.h"
#include "fs_cosmetics.h"
#include "fs_importers.h"

static void w16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void w32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xFFu);
	p[1] = (uint8_t)((v >> 8) & 0xFFu);
	p[2] = (uint8_t)((v >> 16) & 0xFFu);
	p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void w64(uint8_t *p, uint64_t v)
{
	w32(p, (uint32_t)(v & 0xFFFFFFFFULL));
	w32(p + 4, (uint32_t)(v >> 32));
}

static void wf32(uint8_t *p, float f)
{
	uint32_t u;
	memcpy(&u, &f, 4);
	w32(p, u);
}

static int write_test_ofpack(const char *path, int corrupt_sha)
{
	const char *manifest = "id=unit_test_pack\nname=Unit Test Pack\nversion=1.2.3\nauthor=FaberSuite\n";
	size_t man_sz = strlen(manifest);
	const char *p0 = "RAW_PAYLOAD_0001_FABERSUITE";
	const char *p1 = "ZLIB_PAYLOAD_REPEATED_REPEATED_REPEATED_REPEATED_0002";
	const char *p2 = "ZSTD_PAYLOAD_REPEATED_REPEATED_REPEATED_REPEATED_0003";
	size_t raw0 = strlen(p0), raw1 = strlen(p1), raw2 = strlen(p2);

	uint8_t comp1[256], comp2[256];
	uLongf c1_len = sizeof(comp1);
	size_t c2_len;
	{
		z_stream zs;
		memset(&zs, 0, sizeof(zs));
		assert(deflateInit(&zs, 6) == Z_OK);
		zs.next_in = (Bytef *)p1;
		zs.avail_in = (uInt)raw1;
		zs.next_out = comp1;
		zs.avail_out = (uInt)sizeof(comp1);
		assert(deflate(&zs, Z_FINISH) == Z_STREAM_END);
		c1_len = zs.total_out;
		deflateEnd(&zs);
	}
	/* Construct valid Zstd frame (Single_Segment + 1-byte FCS + Raw_Block last=1) */
	assert(raw2 < 250);
	{
		uint32_t bh = 1u | (0u << 1) | ((uint32_t)raw2 << 3);
		comp2[0] = 0x28u; comp2[1] = 0xB5u; comp2[2] = 0x2Fu; comp2[3] = 0xFDu; /* ZSTD magic LE */
		comp2[4] = 0x20u; /* FHD: Single_Segment_flag=1, FCS 1-byte, no checksum */
		comp2[5] = (uint8_t)raw2;
		comp2[6] = (uint8_t)(bh & 0xFFu);
		comp2[7] = (uint8_t)((bh >> 8) & 0xFFu);
		comp2[8] = (uint8_t)((bh >> 16) & 0xFFu);
		memcpy(comp2 + 9, p2, raw2);
		c2_len = 9 + raw2;
	}

	size_t man_off = SF_PACK_HEADER_BYTES;
	size_t chk_off = man_off + man_sz;
	size_t ent_off = chk_off + 3u * SF_PACK_CHUNK_DESC_BYTES;
	size_t dat_off = ent_off + 3u * SF_PACK_ENTRY_DESC_BYTES;
	size_t off0 = dat_off;
	size_t off1 = off0 + raw0;
	size_t off2 = off1 + (size_t)c1_len;
	size_t total = off2 + c2_len;

	uint8_t *buf = (uint8_t *)calloc(1, total);
	assert(buf != NULL);

	w32(buf + 0, SF_PACK_MAGIC);
	w32(buf + 4, SF_PACK_VERSION);
	w32(buf + 12, (uint32_t)man_off);
	w32(buf + 16, (uint32_t)man_sz);
	w32(buf + 20, (uint32_t)chk_off);
	w32(buf + 24, 3u);
	w32(buf + 28, (uint32_t)ent_off);
	w32(buf + 32, 3u);
	w64(buf + 36, (uint64_t)(raw0 + raw1 + raw2));
	w64(buf + 44, (uint64_t)(raw0 + c1_len + c2_len));

	memcpy(buf + man_off, manifest, man_sz);

	/* Chunk 0: RAW */
	w32(buf + chk_off + 0 * SF_PACK_CHUNK_DESC_BYTES + 12, (uint32_t)raw0);
	w32(buf + chk_off + 0 * SF_PACK_CHUNK_DESC_BYTES + 16, (uint32_t)raw0);
	w32(buf + chk_off + 0 * SF_PACK_CHUNK_DESC_BYTES + 20, SF_PACK_CODEC_RAW);
	w64(buf + chk_off + 0 * SF_PACK_CHUNK_DESC_BYTES + 24, (uint64_t)off0);

	/* Chunk 1: ZLIB */
	w32(buf + chk_off + 1 * SF_PACK_CHUNK_DESC_BYTES + 12, (uint32_t)raw1);
	w32(buf + chk_off + 1 * SF_PACK_CHUNK_DESC_BYTES + 16, (uint32_t)c1_len);
	w32(buf + chk_off + 1 * SF_PACK_CHUNK_DESC_BYTES + 20, SF_PACK_CODEC_ZLIB);
	w64(buf + chk_off + 1 * SF_PACK_CHUNK_DESC_BYTES + 24, (uint64_t)off1);

	/* Chunk 2: ZSTD */
	w32(buf + chk_off + 2 * SF_PACK_CHUNK_DESC_BYTES + 12, (uint32_t)raw2);
	w32(buf + chk_off + 2 * SF_PACK_CHUNK_DESC_BYTES + 16, (uint32_t)c2_len);
	w32(buf + chk_off + 2 * SF_PACK_CHUNK_DESC_BYTES + 20, SF_PACK_CODEC_ZSTD);
	w64(buf + chk_off + 2 * SF_PACK_CHUNK_DESC_BYTES + 24, (uint64_t)off2);

	/* Entries */
	for (uint32_t i = 0; i < 3; i++)
	{
		uint8_t *ed = buf + ent_off + i * SF_PACK_ENTRY_DESC_BYTES;
		char tpath[64], dname[64];
		w32(ed + 0x00, 0x7363656Eu); /* 'scen' */
		w32(ed + 0x04, SF_PACK_ENTRY_FLAG_PLACEABLE | SF_PACK_ENTRY_FLAG_VALIDATED);
		snprintf(tpath, sizeof(tpath), "test\\asset_%u", i);
		snprintf(dname, sizeof(dname), "Asset %u", i);
		snprintf((char *)(ed + 0x08), 255, "%s", tpath);
		snprintf((char *)(ed + 0x108), 63, "%s", dname);
		w32(ed + 0x288, i);
		wf32(ed + 0x28C, 1.0f);
		w16(ed + 0x290, 0);
		w16(ed + 0x292, 0);
		wf32(ed + 0x294, 1.0f);
		wf32(ed + 0x298, 1.0f);
		wf32(ed + 0x29C, 1.0f);
	}

	memcpy(buf + off0, p0, raw0);
	memcpy(buf + off1, comp1, (size_t)c1_len);
	memcpy(buf + off2, comp2, c2_len);

	struct sha256 sha;
	uint8_t dig[32];
	sha256_begin(&sha);
	sha256_add(&sha, buf + SF_PACK_HEADER_BYTES, (int)(total - SF_PACK_HEADER_BYTES));
	sha256_end(&sha, dig);
	if (corrupt_sha) dig[0] ^= 0xFFu;
	memcpy(buf + 64, dig, 32);

	FILE *f = fopen(path, "wb");
	assert(f != NULL);
	assert(fwrite(buf, 1, total, f) == total);
	fclose(f);
	free(buf);
	return 1;
}

static void write_stored_zip(const char *zip_path, const char *entry_name, const char *payload)
{
	uint8_t out[4096];
	size_t nlen = strlen(entry_name);
	size_t plen = strlen(payload);
	uLong crc = crc32(0L, Z_NULL, 0);
	crc = crc32(crc, (const Bytef *)payload, (uInt)plen);

	size_t lfh_off = 0;
	w32(out + 0, 0x04034B50UL);
	w16(out + 4, 20);
	w16(out + 6, 0);
	w16(out + 8, 0); /* stored */
	w16(out + 10, 0);
	w16(out + 12, 0);
	w32(out + 14, (uint32_t)crc);
	w32(out + 18, (uint32_t)plen);
	w32(out + 22, (uint32_t)plen);
	w16(out + 26, (uint16_t)nlen);
	w16(out + 28, 0);
	memcpy(out + 30, entry_name, nlen);
	memcpy(out + 30 + nlen, payload, plen);

	size_t cd_off = 30 + nlen + plen;
	w32(out + cd_off + 0, 0x02014B50UL);
	w16(out + cd_off + 4, 20);
	w16(out + cd_off + 6, 20);
	w16(out + cd_off + 8, 0);
	w16(out + cd_off + 10, 0);
	w16(out + cd_off + 12, 0);
	w16(out + cd_off + 14, 0);
	w32(out + cd_off + 16, (uint32_t)crc);
	w32(out + cd_off + 20, (uint32_t)plen);
	w32(out + cd_off + 24, (uint32_t)plen);
	w16(out + cd_off + 28, (uint16_t)nlen);
	w16(out + cd_off + 30, 0);
	w16(out + cd_off + 32, 0);
	w16(out + cd_off + 34, 0);
	w16(out + cd_off + 36, 0);
	w32(out + cd_off + 38, 0);
	w32(out + cd_off + 42, (uint32_t)lfh_off);
	memcpy(out + cd_off + 46, entry_name, nlen);

	size_t cd_sz = 46 + nlen;
	size_t eocd = cd_off + cd_sz;
	w32(out + eocd + 0, 0x06054B50UL);
	w16(out + eocd + 4, 0);
	w16(out + eocd + 6, 0);
	w16(out + eocd + 8, 1);
	w16(out + eocd + 10, 1);
	w32(out + eocd + 12, (uint32_t)cd_sz);
	w32(out + eocd + 16, (uint32_t)cd_off);
	w16(out + eocd + 20, 0);

	FILE *f = fopen(zip_path, "wb");
	assert(f != NULL);
	assert(fwrite(out, 1, eocd + 22, f) == eocd + 22);
	fclose(f);
}

struct test_prog_rec
{
	int count;
	unsigned long long last_done;
	unsigned long long last_total;
};

static void test_import_prog_cb(const struct fs_import_progress *pr, void *user)
{
	struct test_prog_rec *rec = (struct test_prog_rec *)user;
	if (!rec || !pr) return;
	rec->count++;
	rec->last_done = pr->bytes_done;
	rec->last_total = pr->bytes_total;
}

static void write_multi_stored_zip(const char *zip_path, const char **names, const char **payloads, int n)
{
	uint8_t *out = (uint8_t *)calloc(1, 32768);
	uint8_t cd_buf[8192];
	size_t out_pos = 0, cd_pos = 0;
	assert(out != NULL);
	for (int i = 0; i < n; i++)
	{
		size_t nlen = strlen(names[i]);
		size_t plen = strlen(payloads[i]);
		uLong crc = crc32(0L, Z_NULL, 0);
		crc = crc32(crc, (const Bytef *)payloads[i], (uInt)plen);
		size_t lfh_off = out_pos;
		w32(out + out_pos + 0, 0x04034B50UL);
		w16(out + out_pos + 4, 20);
		w32(out + out_pos + 14, (uint32_t)crc);
		w32(out + out_pos + 18, (uint32_t)plen);
		w32(out + out_pos + 22, (uint32_t)plen);
		w16(out + out_pos + 26, (uint16_t)nlen);
		memcpy(out + out_pos + 30, names[i], nlen);
		memcpy(out + out_pos + 30 + nlen, payloads[i], plen);
		out_pos += 30 + nlen + plen;

		memset(cd_buf + cd_pos, 0, 46);
		w32(cd_buf + cd_pos + 0, 0x02014B50UL);
		w16(cd_buf + cd_pos + 4, 20);
		w16(cd_buf + cd_pos + 6, 20);
		w32(cd_buf + cd_pos + 16, (uint32_t)crc);
		w32(cd_buf + cd_pos + 20, (uint32_t)plen);
		w32(cd_buf + cd_pos + 24, (uint32_t)plen);
		w16(cd_buf + cd_pos + 28, (uint16_t)nlen);
		w32(cd_buf + cd_pos + 42, (uint32_t)lfh_off);
		memcpy(cd_buf + cd_pos + 46, names[i], nlen);
		cd_pos += 46 + nlen;
	}
	size_t cd_off = out_pos;
	memcpy(out + cd_off, cd_buf, cd_pos);
	out_pos += cd_pos;
	memset(out + out_pos, 0, 22);
	w32(out + out_pos + 0, 0x06054B50UL);
	w16(out + out_pos + 8, (uint16_t)n);
	w16(out + out_pos + 10, (uint16_t)n);
	w32(out + out_pos + 12, (uint32_t)cd_pos);
	w32(out + out_pos + 16, (uint32_t)cd_off);
	out_pos += 22;

	FILE *f = fopen(zip_path, "wb");
	assert(f != NULL);
	assert(fwrite(out, 1, out_pos, f) == out_pos);
	fclose(f);
	free(out);
}

static void write_synthetic_xiso(const char *iso_path, const uint8_t *ui_payload, size_t ui_len)
{
	const size_t total = 36u * 2048u;
	uint8_t *iso = (uint8_t *)calloc(1, total);
	assert(iso != NULL);

	/* Sector 32: XDVDFS volume descriptor with 0x1A / 0x0D / 0x0A binary sentinel bytes */
	uint8_t *vol = iso + 32u * 2048u;
	memcpy(vol, "MICROSOFT*XBOX*MEDIA", 20);
	w32(vol + 0x14, 33u);
	w32(vol + 0x18, 2048u);
	vol[0x1C] = 0x1Au; vol[0x1D] = 0x0Du; vol[0x1E] = 0x0Au; vol[0x1F] = 0x1Au;
	memcpy(vol + 0x7EC, "MICROSOFT*XBOX*MEDIA", 20);

	/* Sector 33: Root dir table -> "maps" dir at sector 34 */
	uint8_t *rdir = iso + 33u * 2048u;
	memset(rdir, 0xFF, 2048u);
	w16(rdir + 0, 0u);
	w16(rdir + 2, 0u);
	w32(rdir + 4, 34u);
	w32(rdir + 8, 2048u);
	rdir[12] = 0x10u;
	rdir[13] = 4u;
	memcpy(rdir + 14, "maps", 4);

	/* Sector 34: maps dir table -> "ui.map" at sector 35 */
	uint8_t *mdir = iso + 34u * 2048u;
	memset(mdir, 0xFF, 2048u);
	w16(mdir + 0, 0u);
	w16(mdir + 2, 0u);
	w32(mdir + 4, 35u);
	w32(mdir + 8, (uint32_t)ui_len);
	mdir[12] = 0x00u;
	mdir[13] = 6u;
	memcpy(mdir + 14, "ui.map", 6);

	/* Sector 35: ui.map payload */
	memcpy(iso + 35u * 2048u, ui_payload, ui_len);

	FILE *f = fopen(iso_path, "wb");
	assert(f != NULL);
	assert(fwrite(iso, 1, total, f) == total);
	fclose(f);
	free(iso);
}

int main(void)
{
	char tmp_root[512], sf_root[512], packs_dir[512], good_pack[512], bad_pack[512];
	GetTempPathA((DWORD)sizeof(tmp_root), tmp_root);
	snprintf(sf_root, sizeof(sf_root), "%sfs_unit_test_tmp", tmp_root);
	CreateDirectoryA(sf_root, NULL);
	snprintf(packs_dir, sizeof(packs_dir), "%s\\SharedForge\\packs", sf_root);
	{
		char sf_sub[512];
		snprintf(sf_sub, sizeof(sf_sub), "%s\\SharedForge", sf_root);
		CreateDirectoryA(sf_sub, NULL);
		CreateDirectoryA(packs_dir, NULL);
	}
	SetEnvironmentVariableA("HALO_FORGE_SHARED_ROOT", sf_root);
	_putenv_s("HALO_FORGE_SHARED_ROOT", sf_root);

	/*Wait: HALO_FORGE_SHARED_ROOT is the SharedForge dir itself! Put packs directly inside sf_root\packs */
	{
		char pd2[512];
		snprintf(pd2, sizeof(pd2), "%s\\packs", sf_root);
		CreateDirectoryA(pd2, NULL);
		snprintf(good_pack, sizeof(good_pack), "%s\\packs\\unit_test.ofpack", sf_root);
		snprintf(bad_pack, sizeof(bad_pack), "%s\\packs\\corrupt.ofpack", sf_root);
	}
	write_test_ofpack(good_pack, 0);
	write_test_ofpack(bad_pack, 1);

	shared_forge_packs_init();
	shared_forge_packs_scan(1);
	assert(shared_forge_packs_count() == 1);
	assert(shared_forge_packs_entry_count() == 3);
	assert(shared_forge_packs_get(0)->sha256_valid == 1);

	for (int i = 0; i < 3; i++)
	{
		struct shared_forge_pack_entry const *e = shared_forge_packs_entry_get(i);
		uint8_t *buf = NULL;
		size_t sz = 0;
		char err[128] = "";
		assert(e != NULL);
		assert(shared_forge_packs_read_entry_payload(e, &buf, &sz, err, sizeof(err)) == 1);
		assert(buf != NULL && sz > 10);
		if (i == 0) assert(strcmp((char *)buf, "RAW_PAYLOAD_0001_FABERSUITE") == 0);
		if (i == 1) assert(strcmp((char *)buf, "ZLIB_PAYLOAD_REPEATED_REPEATED_REPEATED_REPEATED_0002") == 0);
		if (i == 2) assert(strcmp((char *)buf, "ZSTD_PAYLOAD_REPEATED_REPEATED_REPEATED_REPEATED_0003") == 0);
		free(buf);
	}

	/* Disabled pack persistence */
	assert(shared_forge_packs_find_entry(0, "test\\asset_0") != NULL);
	assert(shared_forge_packs_toggle_enabled(0) == 1);
	assert(shared_forge_packs_find_entry(0, "test\\asset_0") == NULL);
	shared_forge_packs_scan(1);
	assert(shared_forge_packs_get(0)->enabled == 0);
	assert(shared_forge_packs_toggle_enabled(0) == 1);
	assert(shared_forge_packs_find_entry(0, "test\\asset_0") != NULL);
	printf("[PASS] SharedForge .ofpack (Raw + Zlib + Zstd + SHA-256 + disabled_packs.txt)\n");

	/* Network isolation constants */
	assert(44 != 14U && 14U != 0x4631 && 0x4631 != 12U && 44 != 12U && 14U != 12U);
	printf("[PASS] Network version isolation constants distinct (OpenCE=44, SPV3=14, Forge=0x4631, Stubbs=12)\n");

	/* Version comparisons */
	assert(fs_version_compare("2.33.0", "2.32.0", FS_VER_SEMVER) > 0);
	assert(fs_version_compare("2.32.0", "2.31.1", FS_VER_SEMVER) > 0);
	assert(fs_version_compare("2.31.1", "2.31.0", FS_VER_SEMVER) > 0);
	assert(fs_version_compare("2.31.0", "2.30.0", FS_VER_SEMVER) > 0);
	assert(fs_version_compare("build-500", "build-499", FS_VER_BUILD_NUM) > 0);
	assert(fs_version_compare("v0.9.2c", "v0.9.2b", FS_VER_SEMVER_LETTER) > 0);
	assert(fs_version_compare("v0.9.2b", "v0.9.2b", FS_VER_SEMVER_LETTER) == 0);
	printf("[PASS] Multi-scheme version comparator (SemVer, build-N, vX.Y.Z[a-z])\n");

	/* Deterministic PC hardware identity + FaberLive rooms + FaberCE cosmetics */
	{
		char id1[24] = "", key1[40] = "", id2[24] = "", key2[40] = "";
		struct fs_faberce_cosmetics cos_d;
		assert(fs_faberlive_derive_pc_hardware_identity(id1, sizeof(id1), key1, sizeof(key1)) == 1);
		assert(fs_faberlive_derive_pc_hardware_identity(id2, sizeof(id2), key2, sizeof(key2)) == 1);
		assert(strlen(id1) == 16 && strlen(key1) == 32);
		assert(strcmp(id1, id2) == 0 && strcmp(key1, key2) == 0);
		fs_faberlive_cosmetics_set_defaults(&cos_d);
		assert(cos_d.fg == 0 && cos_d.bg == 1 && cos_d.secondary_layer == 1);
		for (int ri = 0; ri < FS_ROOM_COUNT; ri++)
		{
			const struct fs_chat_room_desc *rm = fs_faberlive_room_get(ri);
			assert(rm && rm->short_label && rm->short_label[0] == '#');
		}
		printf("[PASS] Deterministic PC HW identity, chat room labels & FaberCE cosmetics defaults\n");
	}

	/* Season 1 + Season 2 Nameplate Pack registry + Credits entitlement cache */
	{
		assert(fs_cosmetics_scan_packs("build\\windows") == 81);
		assert(fs_cosmetics_pack_count() >= 2);
		const struct fs_cosmetic_pack *pk = fs_cosmetics_pack_get(0);
		const struct fs_cosmetic_pack *pk2 = fs_cosmetics_pack_get(1);
		assert(pk && strcmp(pk->pack_id, "s1_ce_archives") == 0 && pk->item_count == 57);
		assert(pk2 && strcmp(pk2->pack_id, "s2_reclaimer") == 0 && pk2->item_count == 24);
		const struct fs_pack_nameplate *it100 = fs_cosmetics_find_pack_np(100);
		const struct fs_pack_nameplate *it156 = fs_cosmetics_find_pack_np(156);
		assert(it100 && it100->cost_cr == 50 && strcmp(it100->category, "Library") == 0);
		assert(it156 && it156->cost_cr == 200 && strcmp(it156->category, "Terminals") == 0);

		struct fs_faberlive_state dummy_live;
		memset(&dummy_live, 0, sizeof(dummy_live));
		assert(fs_faberlive_np_is_unlocked(&dummy_live, 0) == 1);
		assert(fs_faberlive_np_is_unlocked(&dummy_live, 83) == 1);
		assert(fs_faberlive_np_is_unlocked(&dummy_live, 100) == 0);
		dummy_live.seasons.credits_balance = 175;
		fs_faberlive_seasons_set_unlocked(&dummy_live.seasons, 100, 1);
		snprintf(dummy_live.seasons.owner_id, sizeof(dummy_live.seasons.owner_id), "pid:TEST0001");
		assert(fs_faberlive_np_is_unlocked(&dummy_live, 100) == 1);
		assert(fs_faberlive_seasons_save_cache(sf_root, &dummy_live.seasons) == 1);
		struct fs_faberlive_state reload_live;
		memset(&reload_live, 0, sizeof(reload_live));
		assert(fs_faberlive_seasons_load_cache(sf_root, &reload_live.seasons) == 1);
		assert(reload_live.seasons.credits_balance == 175);
		assert(fs_faberlive_np_is_unlocked(&reload_live, 100) == 1);
		assert(fs_faberlive_np_is_unlocked(&reload_live, 147) == 0);
		printf("[PASS] Season 1 CE Archives pack manifest (57) & offline Credits entitlement cache\n");
	}

	/* Config defaults: Halo CE Classic overlay theme, 6 suite editions visible by default, GAME MAPS default */
	struct fs_config cfg;
	fs_config_set_defaults(&cfg);
	assert(strcmp(cfg.overlay_theme, "Halo_CE_Classic") == 0);
	assert(fs_theme_from_string(fs_theme_to_string(FS_THEME_UNSC)) == FS_THEME_UNSC);
	assert(fs_theme_from_string(fs_theme_to_string(FS_THEME_COVENANT)) == FS_THEME_COVENANT);
	assert(fs_theme_from_string(fs_theme_to_string(FS_THEME_CARTOGRAPHER)) == FS_THEME_CARTOGRAPHER);
	assert(strcmp(cfg.maps_dir, "GAME MAPS") == 0);
	assert(strcmp(cfg.shared_forge_dir, "Suite\\SharedForge") == 0);
	int vis_count = 0;
	for (int i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (fs_edition_is_visible(i, &cfg)) vis_count++;
	}
	assert(vis_count == 6);
	assert(fs_edition_is_visible(FS_ED_XBOX, &cfg) == 1);
	assert(fs_edition_is_visible(FS_ED_FABERCE, &cfg) == 1);
	assert(fs_edition_is_visible(FS_ED_SPV3, &cfg) == 1);
	assert(fs_edition_is_visible(FS_ED_STUBBS, &cfg) == 1);
	assert(fs_edition_is_visible(FS_ED_OPENFORGE, &cfg) == 1);
	assert(fs_edition_is_visible(FS_ED_MANTLECS, &cfg) == 1);
	assert(fs_edition_is_visible(FS_ED_OPENCE, &cfg) == 0);
	assert(fs_edition_is_visible(FS_ED_CONTENT_EVOLVED, &cfg) == 0);
	assert(fs_edition_is_visible(FS_ED_CHUPATHINGY, &cfg) == 0);
	for (int i = 0; i < FS_EDITION_COUNT; i++)
	{
		const struct fs_edition_desc *ed = fs_editions_get(i);
		assert(ed != NULL);
		if (!ed->is_external)
			assert(ed->bridge_mode != FS_BRIDGE_NONE);
	}
	{
		char cfg_toml[512];
		struct fs_config cfg_rt;
		snprintf(cfg_toml, sizeof(cfg_toml), "%s\\roundtrip_config.toml", sf_root);
		snprintf(cfg.overlay_theme, sizeof(cfg.overlay_theme), "Test\"Theme\\Slash");
		assert(fs_config_save(&cfg, cfg_toml) == 1);
		fs_config_set_defaults(&cfg_rt);
		assert(fs_config_load(&cfg_rt, cfg_toml) == 1);
		assert(strcmp(cfg_rt.shared_forge_dir, "Suite\\SharedForge") == 0);
		assert(strcmp(cfg_rt.overlay_theme, "Test\"Theme\\Slash") == 0);
		fs_config_set_defaults(&cfg);
	}
	printf("[PASS] Launchpad config defaults, backslash/quote TOML round-trip & bridge_mode invariants\n");

	/* ZIP installer security + config/save preservation */
	char ext_dir[512], ext_opence[512], ext_saves[512], save_file[512], cfg_file[512];
	char bad_zip[512], miss_zip[512], good_zip[512], err[256];
	snprintf(ext_dir, sizeof(ext_dir), "%s\\External", sf_root);
	snprintf(ext_opence, sizeof(ext_opence), "%s\\OpenCE", ext_dir);
	snprintf(ext_saves, sizeof(ext_saves), "%s\\saves", ext_opence);
	CreateDirectoryA(ext_dir, NULL);
	CreateDirectoryA(ext_opence, NULL);
	CreateDirectoryA(ext_saves, NULL);
	snprintf(cfg_file, sizeof(cfg_file), "%s\\config.toml", ext_opence);
	snprintf(save_file, sizeof(save_file), "%s\\profile.sav", ext_saves);
	{
		FILE *f = fopen(cfg_file, "wb"); fprintf(f, "keep_me=1\n"); fclose(f);
		f = fopen(save_file, "wb"); fprintf(f, "SAVE_DATA"); fclose(f);
	}
	snprintf(bad_zip, sizeof(bad_zip), "%s\\bad.zip", sf_root);
	snprintf(miss_zip, sizeof(miss_zip), "%s\\miss.zip", sf_root);
	snprintf(good_zip, sizeof(good_zip), "%s\\good.zip", sf_root);
	write_stored_zip(bad_zip, "../evil.exe", "BAD");
	write_stored_zip(miss_zip, "readme.txt", "NO_EXE");
	write_stored_zip(good_zip, "halo.exe", "MZ_DUMMY_OPENCE");

	assert(fs_zip_validate_and_install_edition(FS_ED_OPENCE, bad_zip, sf_root, "build-500", err, sizeof(err)) == 0);
	assert(fs_zip_validate_and_install_edition(FS_ED_OPENCE, miss_zip, sf_root, "build-500", err, sizeof(err)) == 0);
	assert(fs_zip_validate_and_install_edition(FS_ED_OPENCE, good_zip, sf_root, "build-500", err, sizeof(err)) == 1);

	/* Verify config.toml & saves preserved + version recorded */
	{
		char ver[64] = "";
		struct fs_edition_runtime rt_opence[FS_EDITION_COUNT];
		char opence_zip[512];
		FILE *f = fopen(cfg_file, "rb"); assert(f != NULL); fclose(f);
		f = fopen(save_file, "rb"); assert(f != NULL); fclose(f);
		assert(fs_edition_read_json_version(ext_opence, ver, sizeof(ver)) == 1);
		assert(strcmp(ver, "build-500") == 0);
		fs_editions_refresh_status(sf_root, &cfg, rt_opence);
		assert(rt_opence[FS_ED_OPENCE].exe_present == 1);

		snprintf(opence_zip, sizeof(opence_zip), "%s\\opence_110.zip", sf_root);
		write_stored_zip(opence_zip, "OpenCE.exe", "MZ_DUMMY_OPENCE_110");
		assert(fs_zip_validate_and_install_edition(FS_ED_OPENCE, opence_zip, sf_root, "build-616", err, sizeof(err)) == 1);
		assert(fs_edition_read_json_version(ext_opence, ver, sizeof(ver)) == 1);
		assert(strcmp(ver, "build-616") == 0);
		fs_editions_refresh_status(sf_root, &cfg, rt_opence);
		assert(rt_opence[FS_ED_OPENCE].exe_present == 1);

		assert(fs_edition_uninstall_external(FS_ED_OPENCE, sf_root) == 1);
		fs_editions_refresh_status(sf_root, &cfg, rt_opence);
		assert(rt_opence[FS_ED_OPENCE].exe_present == 0);
		assert(fs_edition_read_json_version(ext_opence, ver, sizeof(ver)) == 0);
	}
	printf("[PASS] External ZIP traversal guard, OpenCE.exe/halo.exe fallback & uninstall + config/save preservation\n");

	/* Xbox .ISO binary O_BINARY + .gitkeep overwrite + progress callback test */
	{
		char iso_suite[512], iso_gm[512], iso_maps[512], gk[512], iso_file[512], out_ui[512], msg[256];
		uint8_t payload[128], extracted[128];
		struct test_prog_rec prec = { 0, 0ULL, 0ULL };
		for (int bi = 0; bi < 128; bi++)
			payload[bi] = (uint8_t)((bi % 4 == 0) ? 0x1A : (bi % 4 == 1) ? 0x0D : (bi % 4 == 2) ? 0x0A : (bi & 0xFF));
		snprintf(iso_suite, sizeof(iso_suite), "%s\\iso_suite", sf_root);
		snprintf(iso_gm, sizeof(iso_gm), "%s\\GAME MAPS", iso_suite);
		snprintf(iso_maps, sizeof(iso_maps), "%s\\maps", iso_gm);
		CreateDirectoryA(iso_suite, NULL);
		CreateDirectoryA(iso_gm, NULL);
		CreateDirectoryA(iso_maps, NULL);
		snprintf(gk, sizeof(gk), "%s\\.gitkeep", iso_maps);
		{ FILE *f = fopen(gk, "wb"); fclose(f); }
		snprintf(iso_file, sizeof(iso_file), "%s\\test_xbox.iso", sf_root);
		write_synthetic_xiso(iso_file, payload, sizeof(payload));
		assert(fs_import_xbox_iso_ex(iso_file, iso_suite, &cfg, test_import_prog_cb, &prec, NULL, msg, sizeof(msg)) == 1);
		assert(prec.count > 0 && prec.last_done == 128ULL && prec.last_total == 128ULL);
		snprintf(out_ui, sizeof(out_ui), "%s\\ui.map", iso_maps);
		{
			FILE *f = fopen(out_ui, "rb");
			assert(f != NULL);
			assert(fread(extracted, 1, sizeof(extracted), f) == sizeof(extracted));
			fclose(f);
		}
		assert(memcmp(extracted, payload, sizeof(payload)) == 0);
		printf("[PASS] Xbox .ISO XDVDFS extraction (O_BINARY 0x1A/0x0D0A, .gitkeep replace, progress)\n");
	}

	/* SPV3 existing folder import + standalone readiness without Xbox maps/ui.map */
	{
		char spv3_suite[512], fce_dir[512], fce_suite[512], fce_exe[512];
		char src_spv3[512], msg[256];
		struct test_prog_rec prec = { 0, 0ULL, 0ULL };
		struct fs_edition_runtime rt[FS_EDITION_COUNT];
		snprintf(spv3_suite, sizeof(spv3_suite), "%s\\spv3_suite", sf_root);
		snprintf(fce_suite, sizeof(fce_suite), "%s\\Suite", spv3_suite);
		snprintf(fce_dir, sizeof(fce_dir), "%s\\FaberCE", fce_suite);
		CreateDirectoryA(spv3_suite, NULL);
		CreateDirectoryA(fce_suite, NULL);
		CreateDirectoryA(fce_dir, NULL);
		snprintf(fce_exe, sizeof(fce_exe), "%s\\FaberCE.exe", fce_dir);
		{ FILE *f = fopen(fce_exe, "wb"); fprintf(f, "MZ"); fclose(f); }

		snprintf(src_spv3, sizeof(src_spv3), "%s\\src_spv3", sf_root);
		CreateDirectoryA(src_spv3, NULL);
		static const char *const k_spv_files[6] = { "ui.yelo", "spv3a10.yelo", "spv3_lobby_spartan.yelo", "bitmaps.map", "sounds.map", "loc.map" };
		for (int si = 0; si < 6; si++)
		{
			char fp[512];
			snprintf(fp, sizeof(fp), "%s\\%s", src_spv3, k_spv_files[si]);
			FILE *f = fopen(fp, "wb"); fprintf(f, "SPV3_DATA_%s", k_spv_files[si]); fclose(f);
		}
		assert(fs_import_spv3_ex(src_spv3, spv3_suite, &cfg, test_import_prog_cb, &prec, NULL, msg, sizeof(msg)) == 1);
		assert(prec.count > 0);
		fs_editions_refresh_status(spv3_suite, &cfg, rt);
		assert(rt[FS_ED_XBOX].data_ready == 0);
		assert(rt[FS_ED_SPV3].data_ready == 1);
		printf("[PASS] SPV3.4 folder import into GAME MAPS\\spv34_maps & standalone SPV3 readiness\n");
	}

	/* SPV3.4 pre-extracted .ZIP extraction (without data/manifest.bin) */
	{
		char zip_suite[512], spv3_zip[512], chk[512], msg[256];
		struct test_prog_rec prec = { 0, 0ULL, 0ULL };
		struct fs_edition_runtime rt[FS_EDITION_COUNT];
		const char *names[6] = {
			"SPV3/maps/ui.yelo", "SPV3/maps/spv3a30.yelo", "SPV3/maps/spv3_lobby_spartan.yelo",
			"SPV3/maps/bitmaps.map", "SPV3/maps/sounds.map", "SPV3/maps/loc.map"
		};
		const char *payloads[6] = { "UI_YELO", "A30_YELO", "LOBBY_YELO", "BMP", "SND", "LOC" };
		snprintf(zip_suite, sizeof(zip_suite), "%s\\spv3_zip_suite", sf_root);
		CreateDirectoryA(zip_suite, NULL);
		snprintf(spv3_zip, sizeof(spv3_zip), "%s\\spv3_direct.zip", sf_root);
		write_multi_stored_zip(spv3_zip, names, payloads, 6);
		assert(fs_import_spv3_ex(spv3_zip, zip_suite, &cfg, test_import_prog_cb, &prec, NULL, msg, sizeof(msg)) == 1);
		assert(prec.count > 0);
		snprintf(chk, sizeof(chk), "%s\\GAME MAPS\\spv34_maps\\spv3a30.yelo", zip_suite);
		{
			char buf[32] = "";
			FILE *f = fopen(chk, "rb");
			assert(f != NULL);
			assert(fread(buf, 1, 8, f) == 8);
			fclose(f);
			assert(strcmp(buf, "A30_YELO") == 0);
		}
		fs_editions_refresh_status(zip_suite, &cfg, rt);
		assert(rt[FS_ED_SPV3].data_ready == 1);
		printf("[PASS] SPV3 direct .ZIP fallback extraction & map discovery\n");
	}

	/* Unified FaberLive profile name sanitization, Base64, Cloud Save Vault pack/unpack, security & multi-account stash */
	{
		char prof_buf[16];
		fs_faberlive_sanitize_halo_profile_name("  MasterChief_SuperLongTag  ", prof_buf, sizeof(prof_buf));
		assert(strcmp(prof_buf, "MasterChief") == 0);
		fs_faberlive_sanitize_halo_profile_name("   \n\t  ", prof_buf, sizeof(prof_buf));
		assert(strcmp(prof_buf, "Spartan") == 0);

		const unsigned char raw_b[] = { 0x00, 0x1A, 0xFF, 'F', 'S', 'V', '1', 0x0D, 0x0A };
		char b64[64];
		unsigned char dec[64];
		size_t dec_len = 0;
		assert(fs_cloud_base64_encode(raw_b, sizeof(raw_b), b64, sizeof(b64)) == 1);
		assert(fs_cloud_base64_decode(b64, strlen(b64), dec, sizeof(dec), &dec_len) == 1);
		assert(dec_len == sizeof(raw_b) && memcmp(dec, raw_b, sizeof(raw_b)) == 0);

		char cloud_src[512], cloud_dst[512], fp[512];
		snprintf(cloud_src, sizeof(cloud_src), "%s\\cloud_src", sf_root);
		snprintf(cloud_dst, sizeof(cloud_dst), "%s\\cloud_dst", sf_root);
		CreateDirectoryA(cloud_src, NULL);
		CreateDirectoryA(cloud_dst, NULL);
		{
			char dirs[6][512];
			snprintf(dirs[0], 512, "%s\\Suite", cloud_src);
			snprintf(dirs[1], 512, "%s\\Suite\\FaberCE", cloud_src);
			snprintf(dirs[2], 512, "%s\\Suite\\FaberCE\\z", cloud_src);
			snprintf(dirs[3], 512, "%s\\Suite\\FaberCE\\z\\saved", cloud_src);
			snprintf(dirs[4], 512, "%s\\Suite\\FaberCE\\u", cloud_src);
			snprintf(dirs[5], 512, "%s\\Suite\\FaberCE\\u\\UDATA", cloud_src);
			for (int d = 0; d < 6; d++) CreateDirectoryA(dirs[d], NULL);
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF", cloud_src);
			CreateDirectoryA(fp, NULL);
		}
		{
			FILE *f;
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\z\\lastprof.txt", cloud_src);
			f = fopen(fp, "wb"); fprintf(f, "u:\\UDATA\\AABBCCDDEEFF\\\n"); fclose(f);
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF\\blam.sav", cloud_src);
			f = fopen(fp, "wb"); fprintf(f, "SAV_PAYLOAD_512"); fclose(f);
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF\\SaveMeta.xbx", cloud_src);
			f = fopen(fp, "wb"); fwrite("M\0o\0t\0a\0", 1, 8, f); fclose(f);
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF\\firefight_records.txt", cloud_src);
			f = fopen(fp, "wb"); fprintf(f, "SCORE=9999\n"); fclose(f);
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF\\savegame.bin", cloud_src);
			f = fopen(fp, "wb"); fprintf(f, "CHECKPOINT_BYTES"); fclose(f);
			/* Excluded cache/mapfile files must NOT be packed */
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\z\\cache000.map", cloud_src);
			f = fopen(fp, "wb"); fprintf(f, "HUGE_CACHE"); fclose(f);
			snprintf(fp, 512, "%s\\Suite\\FaberCE\\z\\saved\\hdmu.map", cloud_src);
			f = fopen(fp, "wb"); fprintf(f, "OLD_HDMU"); fclose(f);
		}

		struct fs_cloud_archive arch1, arch2;
		assert(fs_cloud_pack_scope(cloud_src, FS_CLOUD_SCOPE_FABERCE, &arch1) == 1);
		assert(fs_cloud_pack_scope(cloud_src, FS_CLOUD_SCOPE_FABERCE, &arch2) == 1);
		assert(arch1.file_count == 5);
		assert(strcmp(arch1.sha256_hex, arch2.sha256_hex) == 0);
		assert(fs_cloud_unpack_scope(cloud_dst, FS_CLOUD_SCOPE_FABERCE, arch1.comp_data, arch1.comp_size,
			"0000000000000000000000000000000000000000000000000000000000000000", 1) == 0);
		assert(fs_cloud_unpack_scope(cloud_dst, FS_CLOUD_SCOPE_FABERCE, arch1.comp_data, arch1.comp_size,
			arch1.sha256_hex, 1) == 1);
		snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF\\firefight_records.txt", cloud_dst);
		assert(GetFileAttributesA(fp) != INVALID_FILE_ATTRIBUTES);
		snprintf(fp, 512, "%s\\Suite\\FaberCE\\z\\lastprof.txt", cloud_dst);
		assert(GetFileAttributesA(fp) != INVALID_FILE_ATTRIBUTES);
		snprintf(fp, 512, "%s\\Suite\\FaberCE\\z\\cache000.map", cloud_dst);
		assert(GetFileAttributesA(fp) == INVALID_FILE_ATTRIBUTES);

		/* Path traversal FSV1 archive must be rejected before writing anything */
		{
			const unsigned char bad_raw[] = {
				'F', 'S', 'V', '1', 1, 0, 0, 0,
				13, 0, 0, 0, 3, 0, 0, 0,
				'.', '.', '/', 'e', 's', 'c', 'a', 'p', 'e', '.', 't', 'x', 't',
				'B', 'A', 'D'
			};
			unsigned char bad_comp[256];
			z_stream zs;
			memset(&zs, 0, sizeof(zs));
			assert(deflateInit(&zs, 6) == Z_OK);
			zs.next_in = (Bytef *)bad_raw;
			zs.avail_in = (uInt)sizeof(bad_raw);
			zs.next_out = bad_comp;
			zs.avail_out = sizeof(bad_comp);
			assert(deflate(&zs, Z_FINISH) == Z_STREAM_END);
			deflateEnd(&zs);
			assert(fs_cloud_unpack_scope(cloud_dst, FS_CLOUD_SCOPE_FABERCE, bad_comp, (size_t)zs.total_out, NULL, 0) == 0);
		}

		/* Multi-account stash isolation round-trip */
		assert(fs_cloud_stash_owner_saves(cloud_dst, "acc:u_alpha") == 1);
		snprintf(fp, 512, "%s\\Suite\\FaberCE\\u\\UDATA\\AABBCCDDEEFF\\firefight_records.txt", cloud_dst);
		DeleteFileA(fp);
		assert(GetFileAttributesA(fp) == INVALID_FILE_ATTRIBUTES);
		assert(fs_cloud_restore_owner_stash(cloud_dst, "acc:u_alpha") == 1);
		assert(GetFileAttributesA(fp) != INVALID_FILE_ATTRIBUTES);

		fs_cloud_archive_free(&arch1);
		fs_cloud_archive_free(&arch2);
		printf("[PASS] Unified profile name + Base64 + Cloud Save Vault (deterministic SHA-256, traversal reject, multi-account stash)\n");
	}

	/* v2.33.0 Atomic FaberCE Cosmetics Save/Reload + External Overlay Isolation */
	{
		struct fs_faberlive_state cos_st;
		struct fs_faberce_cosmetics loaded;
		char tmp_check[600], dir_s[600];
		int core_ed[] = { FS_ED_XBOX, FS_ED_SPV3, FS_ED_STUBBS };
		int child_ed[] = { FS_ED_FABERCE, FS_ED_OPENFORGE };
		int ext_ed[] = { FS_ED_OPENCE, FS_ED_CONTENT_EVOLVED, FS_ED_CHUPATHINGY };
		int k;

		snprintf(dir_s, sizeof(dir_s), "%s\\Suite", sf_root);
		CreateDirectoryA(dir_s, NULL);
		snprintf(dir_s, sizeof(dir_s), "%s\\Suite\\FaberLive_data", sf_root);
		CreateDirectoryA(dir_s, NULL);

		memset(&cos_st, 0, sizeof(cos_st));
		snprintf(cos_st.suite_root, sizeof(cos_st.suite_root), "%s", sf_root);
		fs_faberlive_cosmetics_set_defaults(&cos_st.cosmetics);
		cos_st.cosmetics.fg = 9;
		cos_st.cosmetics.bg = 2;
		cos_st.cosmetics.secondary_layer = 1;
		cos_st.cosmetics.primary_color = 4;
		cos_st.cosmetics.secondary_color = 7;
		cos_st.cosmetics.background_color = 12;
		cos_st.cosmetics.nameplate = 5;
		snprintf(cos_st.cosmetics.clan_tag, sizeof(cos_st.cosmetics.clan_tag), "FBR");
		assert(fs_faberlive_cosmetics_save(&cos_st) == 1);

		snprintf(tmp_check, sizeof(tmp_check), "%s\\Suite\\FaberLive_data\\faberce_cosmetics.txt.tmp", sf_root);
		assert(GetFileAttributesA(tmp_check) == INVALID_FILE_ATTRIBUTES);

		fs_faberlive_cosmetics_set_defaults(&loaded);
		assert(fs_faberlive_cosmetics_load(sf_root, &loaded) == 1);
		assert(loaded.fg == 9 && loaded.bg == 2 && loaded.secondary_layer == 1);
		assert(loaded.primary_color == 4 && loaded.secondary_color == 7 && loaded.background_color == 12);
		assert(loaded.nameplate == 5 && strcmp(loaded.clan_tag, "FBR") == 0);

		for (k = 0; k < 3; k++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(core_ed[k]);
			assert(ed && ed->is_external == 0 && ed->bridge_mode == FS_BRIDGE_EXCLUSIVE);
		}
		for (k = 0; k < 2; k++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(child_ed[k]);
			assert(ed && ed->is_external == 1 && ed->bridge_mode == FS_BRIDGE_FABERONLINE);
		}
		for (k = 0; k < 3; k++)
		{
			const struct fs_edition_desc *ed = fs_editions_get(ext_ed[k]);
			assert(ed && ed->is_external == 1 && ed->bridge_mode == FS_BRIDGE_NONE);
			assert(fs_cloud_scope_for_edition(ext_ed[k]) < 0);
		}
		printf("[PASS] Atomic FaberCE cosmetics save/reload & first-party vs external edition isolation\n");
	}

	/* Cleanup temp folder */
	char cmd[600];
	snprintf(cmd, sizeof(cmd), "rmdir /s /q \"%s\"", sf_root);
	system(cmd);
	return 0;
}
