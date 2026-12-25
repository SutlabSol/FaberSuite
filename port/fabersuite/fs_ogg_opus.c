#include "fs_ogg_opus.h"
#include "opus.h"

#include <stdlib.h>
#include <string.h>

#define FS_OPUS_PRE_SKIP 312
#define FS_OPUS_MAX_PKT  1275

static unsigned int ogg_crc32(const unsigned char *data, size_t len)
{
	unsigned int crc = 0;
	size_t i;
	int b;
	for (i = 0; i < len; i++)
	{
		crc ^= ((unsigned int)data[i]) << 24;
		for (b = 0; b < 8; b++)
		{
			if (crc & 0x80000000U)
				crc = (crc << 1) ^ 0x04C11DB7U;
			else
				crc <<= 1;
		}
	}
	return crc;
}

static void wr_u16_le(unsigned char *p, unsigned short v)
{
	p[0] = (unsigned char)(v & 0xFFU);
	p[1] = (unsigned char)((v >> 8) & 0xFFU);
}

static void wr_u32_le(unsigned char *p, unsigned int v)
{
	p[0] = (unsigned char)(v & 0xFFU);
	p[1] = (unsigned char)((v >> 8) & 0xFFU);
	p[2] = (unsigned char)((v >> 16) & 0xFFU);
	p[3] = (unsigned char)((v >> 24) & 0xFFU);
}

static void wr_u64_le(unsigned char *p, unsigned long long v)
{
	int i;
	for (i = 0; i < 8; i++)
		p[i] = (unsigned char)((v >> (i * 8)) & 0xFFULL);
}

static unsigned short rd_u16_le(const unsigned char *p)
{
	return (unsigned short)((unsigned short)p[0] | ((unsigned short)p[1] << 8));
}

static unsigned int rd_u32_le(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

struct byte_buf
{
	unsigned char *data;
	size_t len;
	size_t cap;
};

static int bb_reserve(struct byte_buf *b, size_t extra)
{
	size_t need = b->len + extra;
	if (need <= b->cap) return 1;
	{
		size_t ncap = b->cap ? b->cap * 2 : 4096;
		unsigned char *np;
		while (ncap < need) ncap *= 2;
		np = (unsigned char *)realloc(b->data, ncap);
		if (!np) return 0;
		b->data = np;
		b->cap = ncap;
	}
	return 1;
}

static int bb_append(struct byte_buf *b, const unsigned char *src, size_t n)
{
	if (!bb_reserve(b, n)) return 0;
	if (n > 0) memcpy(b->data + b->len, src, n);
	b->len += n;
	return 1;
}

static int ogg_write_page(
	struct byte_buf *out,
	unsigned char header_type,
	unsigned long long granule,
	unsigned int serial,
	unsigned int page_seq,
	const unsigned char *body,
	size_t body_len)
{
	unsigned char segs[255];
	int seg_cnt = 0;
	size_t rem = body_len;
	unsigned char hdr[27];
	size_t page_start = out->len;
	unsigned int crc;

	if (body_len == 0)
	{
		segs[seg_cnt++] = 0;
	}
	else
	{
		while (rem >= 255)
		{
			if (seg_cnt >= 255) return 0;
			segs[seg_cnt++] = 255;
			rem -= 255;
		}
		if (seg_cnt >= 255) return 0;
		segs[seg_cnt++] = (unsigned char)rem;
	}

	hdr[0] = 'O'; hdr[1] = 'g'; hdr[2] = 'g'; hdr[3] = 'S';
	hdr[4] = 0; /* version */
	hdr[5] = header_type;
	wr_u64_le(hdr + 6, granule);
	wr_u32_le(hdr + 14, serial);
	wr_u32_le(hdr + 18, page_seq);
	wr_u32_le(hdr + 22, 0); /* CRC placeholder */
	hdr[26] = (unsigned char)seg_cnt;

	if (!bb_append(out, hdr, 27)) return 0;
	if (!bb_append(out, segs, (size_t)seg_cnt)) return 0;
	if (!bb_append(out, body, body_len)) return 0;

	crc = ogg_crc32(out->data + page_start, out->len - page_start);
	wr_u32_le(out->data + page_start + 22, crc);
	return 1;
}

int fs_ogg_opus_encode_clip(
	const float *pcm48k,
	int total_samples,
	int bitrate_bps,
	unsigned char **out_ogg,
	size_t *out_len)
{
	OpusEncoder *enc = NULL;
	int err = 0;
	int max_samples = FS_OGG_OPUS_MAX_SECONDS * FS_OGG_OPUS_RATE;
	struct byte_buf out;
	unsigned char head[19];
	unsigned char tags[32];
	const char *vendor = "FaberOnline";
	size_t vlen = strlen(vendor);
	unsigned int serial = 0x46414231U;
	unsigned int page_seq = 0;
	unsigned long long granule = 0;
	int pos = 0;
	float frame[FS_OGG_OPUS_FRAME_SAMPLES];
	unsigned char pkt[FS_OPUS_MAX_PKT];

	if (!out_ogg || !out_len || !pcm48k || total_samples <= 0)
		return 0;
	*out_ogg = NULL;
	*out_len = 0;
	if (total_samples > max_samples)
		total_samples = max_samples;
	if (bitrate_bps < 6000) bitrate_bps = 16000;
	if (bitrate_bps > 64000) bitrate_bps = 64000;

	enc = opus_encoder_create(FS_OGG_OPUS_RATE, 1, OPUS_APPLICATION_VOIP, &err);
	if (!enc || err != OPUS_OK)
		return 0;
	opus_encoder_ctl(enc, OPUS_SET_BITRATE(bitrate_bps));
	opus_encoder_ctl(enc, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
	opus_encoder_ctl(enc, OPUS_SET_COMPLEXITY(5));

	memset(&out, 0, sizeof(out));

	/* Page 0: OpusHead (BOS) */
	memset(head, 0, sizeof(head));
	memcpy(head, "OpusHead", 8);
	head[8] = 1; /* version */
	head[9] = 1; /* mono */
	wr_u16_le(head + 10, FS_OPUS_PRE_SKIP);
	wr_u32_le(head + 12, FS_OGG_OPUS_RATE);
	wr_u16_le(head + 16, 0); /* output gain */
	head[18] = 0; /* channel mapping family */
	if (!ogg_write_page(&out, 0x02, 0, serial, page_seq++, head, sizeof(head)))
		goto fail;

	/* Page 1: OpusTags */
	memset(tags, 0, sizeof(tags));
	memcpy(tags, "OpusTags", 8);
	wr_u32_le(tags + 8, (unsigned int)vlen);
	memcpy(tags + 12, vendor, vlen);
	wr_u32_le(tags + 12 + vlen, 0); /* user comment count */
	if (!ogg_write_page(&out, 0x00, 0, serial, page_seq++, tags, 16 + vlen))
		goto fail;

	/* Audio pages: one Opus packet per page for minimal overhead & clean EOS trimming */
	while (pos < total_samples)
	{
		int chunk = total_samples - pos;
		int is_last = (pos + FS_OGG_OPUS_FRAME_SAMPLES >= total_samples) ? 1 : 0;
		int nbytes;
		if (chunk > FS_OGG_OPUS_FRAME_SAMPLES)
			chunk = FS_OGG_OPUS_FRAME_SAMPLES;
		memset(frame, 0, sizeof(frame));
		memcpy(frame, pcm48k + pos, (size_t)chunk * sizeof(float));
		nbytes = opus_encode_float(enc, frame, FS_OGG_OPUS_FRAME_SAMPLES, pkt, FS_OPUS_MAX_PKT);
		if (nbytes < 0)
			goto fail;
		granule += (unsigned long long)(is_last ? chunk : FS_OGG_OPUS_FRAME_SAMPLES);
		if (!ogg_write_page(&out, is_last ? 0x04 : 0x00, granule, serial, page_seq++, pkt, (size_t)nbytes))
			goto fail;
		pos += FS_OGG_OPUS_FRAME_SAMPLES;
	}

	opus_encoder_destroy(enc);
	*out_ogg = out.data;
	*out_len = out.len;
	return 1;

fail:
	opus_encoder_destroy(enc);
	free(out.data);
	return 0;
}

int fs_ogg_opus_decode_clip(
	const unsigned char *ogg,
	size_t ogg_len,
	float **out_pcm48k,
	int *out_samples,
	int *out_duration_ms)
{
	OpusDecoder *dec = NULL;
	int err = 0;
	int channels = 1;
	int pre_skip = FS_OPUS_PRE_SKIP;
	int got_head = 0, got_tags = 0;
	size_t off = 0;
	float *pcm_out = NULL;
	int pcm_len = 0, pcm_cap = 0;
	int max_out_samples = (FS_OGG_OPUS_MAX_SECONDS + 2) * FS_OGG_OPUS_RATE;
	float dec_buf[FS_OGG_OPUS_FRAME_SAMPLES * 2];
	struct byte_buf pkt_acc;

	if (!out_pcm48k || !out_samples || !out_duration_ms || !ogg || ogg_len < 28)
		return 0;
	*out_pcm48k = NULL;
	*out_samples = 0;
	*out_duration_ms = 0;
	memset(&pkt_acc, 0, sizeof(pkt_acc));

	while (off + 27 <= ogg_len)
	{
		unsigned int stored_crc, calc_crc;
		int seg_cnt, s;
		size_t body_len = 0, page_len, body_off;
		unsigned char tmp_crc[4];
		unsigned char *page_copy;

		if (memcmp(ogg + off, "OggS", 4) != 0)
			goto fail;
		if (ogg[off + 4] != 0)
			goto fail;
		seg_cnt = (int)ogg[off + 26];
		if (off + 27 + (size_t)seg_cnt > ogg_len)
			goto fail;
		for (s = 0; s < seg_cnt; s++)
			body_len += (size_t)ogg[off + 27 + (size_t)s];
		page_len = 27 + (size_t)seg_cnt + body_len;
		if (off + page_len > ogg_len)
			goto fail;

		/* Verify CRC-32 with bytes 22..25 zeroed */
		stored_crc = rd_u32_le(ogg + off + 22);
		page_copy = (unsigned char *)malloc(page_len);
		if (!page_copy) goto fail;
		memcpy(page_copy, ogg + off, page_len);
		memset(tmp_crc, 0, 4);
		memcpy(page_copy + 22, tmp_crc, 4);
		calc_crc = ogg_crc32(page_copy, page_len);
		free(page_copy);
		if (calc_crc != stored_crc)
			goto fail;

		body_off = off + 27 + (size_t)seg_cnt;
		for (s = 0; s < seg_cnt; s++)
		{
			unsigned char lace = ogg[off + 27 + (size_t)s];
			if (!bb_append(&pkt_acc, ogg + body_off, (size_t)lace))
				goto fail;
			body_off += (size_t)lace;
			if (lace < 255)
			{
				if (!got_head)
				{
					if (pkt_acc.len < 19 || memcmp(pkt_acc.data, "OpusHead", 8) != 0)
						goto fail;
					channels = (int)pkt_acc.data[9];
					if (channels < 1 || channels > 2) goto fail;
					pre_skip = (int)rd_u16_le(pkt_acc.data + 10);
					if (pre_skip < 0) pre_skip = 0;
					dec = opus_decoder_create(FS_OGG_OPUS_RATE, channels, &err);
					if (!dec || err != OPUS_OK) goto fail;
					got_head = 1;
				}
				else if (!got_tags)
				{
					if (pkt_acc.len < 8 || memcmp(pkt_acc.data, "OpusTags", 8) != 0)
						goto fail;
					got_tags = 1;
				}
				else if (pkt_acc.len > 0)
				{
					int ns = opus_decode_float(dec, pkt_acc.data, (opus_int32)pkt_acc.len,
						dec_buf, FS_OGG_OPUS_FRAME_SAMPLES * 2, 0);
					if (ns > 0 && pcm_len < max_out_samples)
					{
						int i;
						if (pcm_len + ns > pcm_cap)
						{
							int ncap = pcm_cap ? pcm_cap * 2 : 16384;
							float *np;
							while (ncap < pcm_len + ns) ncap *= 2;
							np = (float *)realloc(pcm_out, (size_t)ncap * sizeof(float));
							if (!np) goto fail;
							pcm_out = np;
							pcm_cap = ncap;
						}
						for (i = 0; i < ns && pcm_len < max_out_samples; i++)
						{
							if (channels == 2)
								pcm_out[pcm_len++] = 0.5f * (dec_buf[i * 2] + dec_buf[i * 2 + 1]);
							else
								pcm_out[pcm_len++] = dec_buf[i];
						}
					}
				}
				pkt_acc.len = 0;
			}
		}
		off += page_len;
	}

	free(pkt_acc.data);
	pkt_acc.data = NULL;
	if (dec) opus_decoder_destroy(dec);
	if (!got_head || !pcm_out || pcm_len <= 0)
	{
		free(pcm_out);
		return 0;
	}
	if (pre_skip > 0 && pre_skip < pcm_len)
	{
		memmove(pcm_out, pcm_out + pre_skip, (size_t)(pcm_len - pre_skip) * sizeof(float));
		pcm_len -= pre_skip;
	}
	*out_pcm48k = pcm_out;
	*out_samples = pcm_len;
	*out_duration_ms = (int)(((long long)pcm_len * 1000LL) / FS_OGG_OPUS_RATE);
	return 1;

fail:
	free(pkt_acc.data);
	free(pcm_out);
	if (dec) opus_decoder_destroy(dec);
	return 0;
}

static const char k_b64_tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int b64_val(unsigned char c)
{
	if (c >= 'A' && c <= 'Z') return (int)(c - 'A');
	if (c >= 'a' && c <= 'z') return (int)(c - 'a') + 26;
	if (c >= '0' && c <= '9') return (int)(c - '0') + 52;
	if (c == '+') return 62;
	if (c == '/') return 63;
	return -1;
}

char *fs_b64_encode(const unsigned char *data, size_t len, size_t *out_len)
{
	size_t olen = ((len + 2) / 3) * 4;
	char *out = (char *)malloc(olen + 1);
	size_t i = 0, o = 0;
	if (!out) return NULL;
	while (i < len)
	{
		unsigned int a = data[i++];
		unsigned int b = (i < len) ? data[i++] : 0;
		unsigned int c = (i < len) ? data[i++] : 0;
		unsigned int triple = (a << 16) | (b << 8) | c;
		size_t rem = len - (i - ((i <= len) ? 0 : 0));
		(void)rem;
		out[o++] = k_b64_tab[(triple >> 18) & 0x3FU];
		out[o++] = k_b64_tab[(triple >> 12) & 0x3FU];
		out[o++] = k_b64_tab[(triple >> 6) & 0x3FU];
		out[o++] = k_b64_tab[triple & 0x3FU];
	}
	if ((len % 3) == 1)
	{
		out[olen - 1] = '=';
		out[olen - 2] = '=';
	}
	else if ((len % 3) == 2)
	{
		out[olen - 1] = '=';
	}
	out[olen] = '\0';
	if (out_len) *out_len = olen;
	return out;
}

unsigned char *fs_b64_decode(const char *b64, size_t b64_len, size_t *out_len)
{
	unsigned char *out;
	size_t cap, o = 0, i = 0;
	int vals[4], vc = 0;
	if (!b64 || b64_len == 0) return NULL;
	cap = (b64_len / 4) * 3 + 4;
	out = (unsigned char *)malloc(cap);
	if (!out) return NULL;
	while (i < b64_len)
	{
		unsigned char ch = (unsigned char)b64[i++];
		if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') continue;
		if (ch == '=')
		{
			vals[vc++] = -2;
		}
		else
		{
			int v = b64_val(ch);
			if (v < 0) { free(out); return NULL; }
			vals[vc++] = v;
		}
		if (vc == 4)
		{
			unsigned int a = (vals[0] >= 0) ? (unsigned int)vals[0] : 0;
			unsigned int b = (vals[1] >= 0) ? (unsigned int)vals[1] : 0;
			unsigned int c = (vals[2] >= 0) ? (unsigned int)vals[2] : 0;
			unsigned int d = (vals[3] >= 0) ? (unsigned int)vals[3] : 0;
			unsigned int t = (a << 18) | (b << 12) | (c << 6) | d;
			if (vals[0] < 0 || vals[1] < 0) { free(out); return NULL; }
			out[o++] = (unsigned char)((t >> 16) & 0xFFU);
			if (vals[2] >= 0) out[o++] = (unsigned char)((t >> 8) & 0xFFU);
			if (vals[3] >= 0) out[o++] = (unsigned char)(t & 0xFFU);
			vc = 0;
		}
	}
	if (out_len) *out_len = o;
	return out;
}
