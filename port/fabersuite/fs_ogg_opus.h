#ifndef FS_OGG_OPUS_H
#define FS_OGG_OPUS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FS_OGG_OPUS_RATE 48000
#define FS_OGG_OPUS_FRAME_SAMPLES 960
#define FS_OGG_OPUS_MAX_SECONDS 15

/* Pure-C RFC 7845 Ogg Opus clip encoder/decoder (48 kHz mono float PCM).
 * Caller frees *out_ogg / *out_pcm48k with free(). Returns 1 on success, 0 on error. */
int fs_ogg_opus_encode_clip(
	const float *pcm48k,
	int total_samples,
	int bitrate_bps,
	unsigned char **out_ogg,
	size_t *out_len);

int fs_ogg_opus_decode_clip(
	const unsigned char *ogg,
	size_t ogg_len,
	float **out_pcm48k,
	int *out_samples,
	int *out_duration_ms);

/* Pure-C Base64 encode/decode helpers. Caller frees returned buffer with free(). */
char *fs_b64_encode(const unsigned char *data, size_t len, size_t *out_len);
unsigned char *fs_b64_decode(const char *b64, size_t b64_len, size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* FS_OGG_OPUS_H */
