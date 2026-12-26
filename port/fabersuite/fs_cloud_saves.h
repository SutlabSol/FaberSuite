#ifndef FS_CLOUD_SAVES_H
#define FS_CLOUD_SAVES_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum fs_cloud_scope
{
	FS_CLOUD_SCOPE_SUITE = 0,     /* Suite/FaberLive_data/ (profile_local.txt, faberce_cosmetics.txt, suite_hubs.ini) */
	FS_CLOUD_SCOPE_FABERCE = 1,   /* Suite/FaberCE/ (Xbox, FaberCE, SPV3 save data) */
	FS_CLOUD_SCOPE_OPENFORGE = 2, /* Suite/OpenForge/ */
	FS_CLOUD_SCOPE_STUBBS = 3,    /* Suite/Stubbs/ */
	FS_CLOUD_SCOPE_FABERH3 = 4,   /* Suite/FaberH3/saves/ (profiles & campaign saves, no Forge maps/DLC) */
	FS_CLOUD_SCOPE_FABERODST = 5, /* Suite/FaberODST/saves/ (profiles & campaign saves, no DLC) */
	FS_CLOUD_SCOPE_COUNT = 6
};

#define FS_CLOUD_CHUNK_RAW_MAX (180000U)
#define FS_CLOUD_MAX_CHUNKS    (24U)
#define FS_CLOUD_MAX_COMP_BYTES (FS_CLOUD_CHUNK_RAW_MAX * FS_CLOUD_MAX_CHUNKS)

struct fs_cloud_archive
{
	unsigned char *comp_data;
	size_t comp_size;
	size_t raw_size;
	int file_count;
	long max_mtime;
	char sha256_hex[65];
};

struct fs_cloud_scope_state
{
	int revision;
	long updated_at;
	int file_count;
	char sha256_hex[65];
};

struct fs_cloud_sync_manifest
{
	char owner_id[48];
	struct fs_cloud_scope_state scopes[FS_CLOUD_SCOPE_COUNT];
};

const char *fs_cloud_scope_name(int scope_idx);
int fs_cloud_scope_from_name(const char *name);
int fs_cloud_scope_for_edition(int edition_idx);

/* Sanitizes a FaberLive gamertag to a valid Halo CE profile name (<= 11 printable ASCII chars). */
void fs_faberlive_sanitize_halo_profile_name(const char *gamertag, char *out_name, size_t cap);

size_t fs_cloud_base64_encoded_size(size_t in_len);
int fs_cloud_base64_encode(const unsigned char *in, size_t in_len, char *out, size_t out_cap);
int fs_cloud_base64_decode(const char *in, size_t in_len, unsigned char *out, size_t out_cap, size_t *out_len);

/* Packs all allowlisted save files for scope_idx into a deterministic FSV1 zlib archive. */
int fs_cloud_pack_scope(const char *suite_root, int scope_idx, struct fs_cloud_archive *out_arch);
void fs_cloud_archive_free(struct fs_cloud_archive *arch);

/* Validates SHA-256 + FSV1 container + safe relative paths and restores files into scope_idx. */
int fs_cloud_unpack_scope(
	const char *suite_root,
	int scope_idx,
	const unsigned char *comp_data,
	size_t comp_size,
	const char *expected_sha256,
	int clear_existing_udata);

int fs_cloud_manifest_load(const char *suite_root, struct fs_cloud_sync_manifest *m);
int fs_cloud_manifest_save(const char *suite_root, const struct fs_cloud_sync_manifest *m);

/* Multi-account isolation helpers: snapshot or restore a specific owner's local Vault files. */
int fs_cloud_stash_owner_saves(const char *suite_root, const char *owner_id);
int fs_cloud_restore_owner_stash(const char *suite_root, const char *owner_id);

#ifdef __cplusplus
}
#endif

#endif /* FS_CLOUD_SAVES_H */
