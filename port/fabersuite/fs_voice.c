#include "fs_voice.h"
#include "monocypher.h"

#include <stdlib.h>
#include <string.h>

static void vp_wr_u16_le(unsigned char *p, unsigned short v)
{
	p[0] = (unsigned char)(v & 0xFFU);
	p[1] = (unsigned char)((v >> 8) & 0xFFU);
}

static void vp_wr_u32_le(unsigned char *p, unsigned int v)
{
	p[0] = (unsigned char)(v & 0xFFU);
	p[1] = (unsigned char)((v >> 8) & 0xFFU);
	p[2] = (unsigned char)((v >> 16) & 0xFFU);
	p[3] = (unsigned char)((v >> 24) & 0xFFU);
}

static unsigned short vp_rd_u16_le(const unsigned char *p)
{
	return (unsigned short)((unsigned short)p[0] | ((unsigned short)p[1] << 8));
}

static unsigned int vp_rd_u32_le(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

int fs_voice_pack_packet(
	const unsigned char key[32],
	unsigned char type,
	unsigned char sender_slot,
	unsigned char target_slot,
	unsigned short seq,
	unsigned int ts_ms,
	const unsigned char *opus_data,
	int opus_len,
	unsigned char *out_buf,
	int out_cap)
{
	unsigned char hdr[FS_VOICE_HDR_BYTES];
	unsigned char nonce[FS_VOICE_NONCE_BYTES];
	int total;
	if (!key || !out_buf || opus_len < 0 || opus_len > FS_VOICE_MAX_OPUS)
		return -1;
	total = FS_VOICE_HDR_BYTES + FS_VOICE_NONCE_BYTES + FS_VOICE_MAC_BYTES + opus_len;
	if (out_cap < total)
		return -1;

	hdr[0] = 'F';
	hdr[1] = 'V';
	hdr[2] = 1;
	hdr[3] = type;
	hdr[4] = sender_slot;
	hdr[5] = target_slot;
	vp_wr_u16_le(hdr + 6, seq);
	vp_wr_u32_le(hdr + 8, ts_ms);

	/* Deterministic unique 24-byte nonce derived from (sender, type, seq, ts_ms) */
	memset(nonce, 0, sizeof(nonce));
	nonce[0] = 'F'; nonce[1] = 'V'; nonce[2] = type; nonce[3] = sender_slot;
	vp_wr_u16_le(nonce + 4, seq);
	vp_wr_u32_le(nonce + 6, ts_ms);
	vp_wr_u32_le(nonce + 10, ts_ms ^ 0x9E3779B9U ^ ((unsigned int)seq << 11));
	nonce[14] = target_slot;
	nonce[15] = (unsigned char)(sender_slot ^ (type * 17U));

	memcpy(out_buf, hdr, FS_VOICE_HDR_BYTES);
	memcpy(out_buf + FS_VOICE_HDR_BYTES, nonce, FS_VOICE_NONCE_BYTES);
	crypto_aead_lock(
		out_buf + FS_VOICE_HDR_BYTES + FS_VOICE_NONCE_BYTES + FS_VOICE_MAC_BYTES,
		out_buf + FS_VOICE_HDR_BYTES + FS_VOICE_NONCE_BYTES,
		key,
		nonce,
		hdr,
		FS_VOICE_HDR_BYTES,
		opus_data ? opus_data : (const unsigned char *)"",
		(size_t)opus_len);
	return total;
}

int fs_voice_unpack_packet(
	const unsigned char key[32],
	const unsigned char *pkt,
	int pkt_len,
	unsigned char *out_type,
	unsigned char *out_sender,
	unsigned char *out_target,
	unsigned short *out_seq,
	unsigned int *out_ts_ms,
	unsigned char *out_opus,
	int opus_cap)
{
	int min_len = FS_VOICE_HDR_BYTES + FS_VOICE_NONCE_BYTES + FS_VOICE_MAC_BYTES;
	int payload_len;
	unsigned char plain[FS_VOICE_MAX_OPUS];
	if (!key || !pkt || pkt_len < min_len)
		return -1;
	if (pkt[0] != 'F' || pkt[1] != 'V' || pkt[2] != 1)
		return -1;
	payload_len = pkt_len - min_len;
	if (payload_len > FS_VOICE_MAX_OPUS || (out_opus && opus_cap < payload_len))
		return -1;
	if (crypto_aead_unlock(
			plain,
			pkt + FS_VOICE_HDR_BYTES + FS_VOICE_NONCE_BYTES,
			key,
			pkt + FS_VOICE_HDR_BYTES,
			pkt,
			FS_VOICE_HDR_BYTES,
			pkt + min_len,
			(size_t)payload_len) != 0)
	{
		return -1;
	}
	if (out_type) *out_type = pkt[3];
	if (out_sender) *out_sender = pkt[4];
	if (out_target) *out_target = pkt[5];
	if (out_seq) *out_seq = vp_rd_u16_le(pkt + 6);
	if (out_ts_ms) *out_ts_ms = vp_rd_u32_le(pkt + 8);
	if (out_opus && payload_len > 0)
		memcpy(out_opus, plain, (size_t)payload_len);
	return payload_len;
}

#ifndef FS_VOICE_PACKET_TEST_ONLY

#include "fs_ogg_opus.h"
#include "opus.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#endif

#define FS_VOICE_RATE 48000
#define FS_VOICE_FRAME 960
#define FS_VOICE_RING_CAP 24000
#define FS_VOICE_PREBUF (3 * FS_VOICE_FRAME)
#define FS_VOICE_MAX_REC_SAMPLES (FS_OGG_OPUS_MAX_SECONDS * FS_VOICE_RATE)

static float v_rms(const float *buf, int n)
{
	double sum = 0.0;
	int i;
	if (!buf || n <= 0) return 0.0f;
	for (i = 0; i < n; i++) sum += (double)buf[i] * (double)buf[i];
	return (float)sqrt(sum / (double)n);
}

static int hex_to_bytes32(const char *hex, unsigned char out[32])
{
	int i;
	if (!hex || strlen(hex) != 64) return 0;
	for (i = 0; i < 32; i++)
	{
		unsigned int v = 0;
		if (sscanf(hex + i * 2, "%02x", &v) != 1) return 0;
		out[i] = (unsigned char)v;
	}
	return 1;
}

static int key_name_to_vk(const char *name)
{
	if (!name || !name[0]) return 'V';
	if (strlen(name) == 1)
	{
		char c = name[0];
		if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return (int)c;
	}
	if (_stricmp(name, "CAPSLOCK") == 0) return 0x14;
	if (_stricmp(name, "LCTRL") == 0 || _stricmp(name, "CTRL") == 0) return 0xA2;
	if (_stricmp(name, "LALT") == 0 || _stricmp(name, "ALT") == 0) return 0xA4;
	if (_stricmp(name, "SPACE") == 0) return 0x20;
	return 'V';
}

#ifdef _WIN32
static void v_lock(struct fs_voice_ctx *v) { if (v && v->lock) EnterCriticalSection((CRITICAL_SECTION *)v->lock); }
static void v_unlock(struct fs_voice_ctx *v) { if (v && v->lock) LeaveCriticalSection((CRITICAL_SECTION *)v->lock); }

struct voice_slot_rt
{
	OpusDecoder *dec;
	float ring[FS_VOICE_RING_CAP];
	int rd, cnt;
	int playing;
	int has_seq;
	unsigned short next_seq;
	unsigned long last_pkt_ms;
	float level;
};

static int parse_ipv4_ep(const char *ep, struct sockaddr_in *out)
{
	char ip[64];
	const char *colon;
	int port;
	if (!ep || !ep[0] || !out) return 0;
	colon = strrchr(ep, ':');
	if (!colon || colon == ep) return 0;
	if ((size_t)(colon - ep) >= sizeof(ip)) return 0;
	memcpy(ip, ep, (size_t)(colon - ep));
	ip[colon - ep] = '\0';
	port = atoi(colon + 1);
	if (port <= 0 || port > 65535) return 0;
	memset(out, 0, sizeof(*out));
	out->sin_family = AF_INET;
	out->sin_port = htons((unsigned short)port);
	if (inet_pton(AF_INET, ip, &out->sin_addr) != 1) return 0;
	return 1;
}

static void stun_discover_endpoint(SOCKET sock, char out_ep[64])
{
	static const char *const k_hosts[2] = { "stun.l.google.com", "stun.cloudflare.com" };
	static const char *const k_ports[2] = { "19302", "3478" };
	int hi;
	out_ep[0] = '\0';
	for (hi = 0; hi < 2; hi++)
	{
		struct addrinfo hints, *res = NULL;
		unsigned char req[20];
		int i;
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;
		if (getaddrinfo(k_hosts[hi], k_ports[hi], &hints, &res) != 0 || !res)
			continue;
		memset(req, 0, sizeof(req));
		req[0] = 0x00; req[1] = 0x01; /* Binding Request */
		req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42; /* Magic cookie */
		for (i = 8; i < 20; i++) req[i] = (unsigned char)((GetTickCount() + i * 37U) & 0xFFU);
		sendto(sock, (const char *)req, 20, 0, res->ai_addr, (int)res->ai_addrlen);
		freeaddrinfo(res);
		{
			unsigned long start = GetTickCount();
			while (GetTickCount() - start < 350UL)
			{
				unsigned char resp[512];
				struct sockaddr_in from;
				int flen = sizeof(from);
				int n = recvfrom(sock, (char *)resp, sizeof(resp), 0, (struct sockaddr *)&from, &flen);
				if (n >= 28 && resp[0] == 0x01 && resp[1] == 0x01 &&
					memcmp(resp + 8, req + 8, 12) == 0)
				{
					int pos = 20;
					while (pos + 4 <= n)
					{
						unsigned short at = ((unsigned short)resp[pos] << 8) | resp[pos + 1];
						unsigned short al = ((unsigned short)resp[pos + 2] << 8) | resp[pos + 3];
						pos += 4;
						if (pos + al > n) break;
						if ((at == 0x0020 || at == 0x0001) && al >= 8 && resp[pos + 1] == 0x01)
						{
							unsigned short port = ((unsigned short)resp[pos + 2] << 8) | resp[pos + 3];
							unsigned char a = resp[pos + 4], b = resp[pos + 5], c = resp[pos + 6], d = resp[pos + 7];
							if (at == 0x0020)
							{
								port ^= 0x2112;
								a ^= 0x21; b ^= 0x12; c ^= 0xA4; d ^= 0x42;
							}
							snprintf(out_ep, 64, "%u.%u.%u.%u:%u", a, b, c, d, (unsigned int)port);
							return;
						}
						pos += al;
						if (al & 3) pos += 4 - (al & 3);
					}
				}
				Sleep(10);
			}
		}
	}
}

static void slot_push_samples(struct voice_slot_rt *sl, const float *pcm, int n)
{
	int i;
	for (i = 0; i < n; i++)
	{
		if (sl->cnt >= FS_VOICE_RING_CAP)
		{
			sl->rd = (sl->rd + 1) % FS_VOICE_RING_CAP;
			sl->cnt--;
		}
		sl->ring[(sl->rd + sl->cnt) % FS_VOICE_RING_CAP] = pcm[i];
		sl->cnt++;
	}
	if (!sl->playing && sl->cnt >= FS_VOICE_PREBUF)
		sl->playing = 1;
}

static DWORD WINAPI party_voice_thread(LPVOID param)
{
	struct fs_voice_ctx *v = (struct fs_voice_ctx *)param;
	SOCKET sock = INVALID_SOCKET;
	struct sockaddr_in bind_addr;
	u_long nonblock = 1;
	int addr_len = sizeof(bind_addr);
	OpusEncoder *enc = NULL;
	int err = 0;
	struct voice_slot_rt slots[FS_VOICE_MAX_MEMBERS];
	unsigned short seq = 1;
	unsigned long last_stun = 0, last_ping = 0, last_vad_ms = 0, last_mix_ms = 0;
	int i;

	memset(slots, 0, sizeof(slots));
	sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock == INVALID_SOCKET)
		return 0;
	memset(&bind_addr, 0, sizeof(bind_addr));
	bind_addr.sin_family = AF_INET;
	bind_addr.sin_addr.s_addr = INADDR_ANY;
	bind_addr.sin_port = 0;
	if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) != 0)
	{
		closesocket(sock);
		return 0;
	}
	ioctlsocket(sock, FIONBIO, &nonblock);
	if (getsockname(sock, (struct sockaddr *)&bind_addr, &addr_len) == 0)
	{
		unsigned short port = ntohs(bind_addr.sin_port);
		char host[64] = "";
		struct addrinfo hints, *res = NULL;
		char lan_ip[48] = "127.0.0.1";
		if (gethostname(host, sizeof(host) - 1) == 0)
		{
			memset(&hints, 0, sizeof(hints));
			hints.ai_family = AF_INET;
			if (getaddrinfo(host, NULL, &hints, &res) == 0 && res)
			{
				struct sockaddr_in *s4 = (struct sockaddr_in *)res->ai_addr;
				inet_ntop(AF_INET, &s4->sin_addr, lan_ip, sizeof(lan_ip));
				freeaddrinfo(res);
			}
		}
		v_lock(v);
		snprintf(v->my_lan_ep, sizeof(v->my_lan_ep), "%s:%u", lan_ip, (unsigned int)port);
		v->endpoint_dirty = 1;
		v_unlock(v);
	}

	enc = opus_encoder_create(FS_VOICE_RATE, 1, OPUS_APPLICATION_VOIP, &err);
	if (enc && err == OPUS_OK)
	{
		opus_encoder_ctl(enc, OPUS_SET_BITRATE(24000));
		opus_encoder_ctl(enc, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
		opus_encoder_ctl(enc, OPUS_SET_INBAND_FEC(1));
	}
	for (i = 0; i < FS_VOICE_MAX_MEMBERS; i++)
		slots[i].dec = opus_decoder_create(FS_VOICE_RATE, 1, &err);

	while (!v->stop_flag)
	{
		unsigned long now = GetTickCount();
		unsigned char key[32];
		int has_key = 0, self_slot = -1, leader_slot = 0, mcnt = 0;
		struct fs_voice_peer_desc members[FS_VOICE_MAX_MEMBERS];
		int lmuted[FS_VOICE_MAX_MEMBERS];
		float mvol[FS_VOICE_MAX_MEMBERS];
		int pactive = 0, can_tx = 0, ptt = 0;
		float vad_th = 0.025f, master_vol = 0.85f;
		SDL_AudioStream *mic_st = NULL, *out_st = NULL;
		int any_direct = 0;

		v_lock(v);
		pactive = v->party_active && v->party_enabled;
		has_key = v->has_party_key;
		memcpy(key, v->party_key, 32);
		self_slot = v->self_slot;
		leader_slot = v->leader_slot;
		mcnt = v->member_count;
		if (mcnt > FS_VOICE_MAX_MEMBERS) mcnt = FS_VOICE_MAX_MEMBERS;
		memcpy(members, v->members, sizeof(members));
		memcpy(lmuted, v->member_local_muted, sizeof(lmuted));
		memcpy(mvol, v->member_volume, sizeof(mvol));
		vad_th = v->vad_threshold;
		master_vol = v->master_volume;
		mic_st = (SDL_AudioStream *)v->mic_stream;
		out_st = (SDL_AudioStream *)v->out_stream;
		can_tx = pactive && !v->mic_muted && !(v->channel_mode == 1 && v->game_running);
		ptt = v->push_to_talk ? ((GetAsyncKeyState(v->ptt_vk) & 0x8000) != 0) : 1;
		v->ptt_active = (can_tx && ptt) ? 1 : 0;
		v_unlock(v);

		if (pactive && (last_stun == 0 || (now - last_stun) >= 25000UL))
		{
			char sep[64];
			last_stun = now;
			stun_discover_endpoint(sock, sep);
			if (sep[0])
			{
				v_lock(v);
				if (strcmp(v->my_stun_ep, sep) != 0)
				{
					snprintf(v->my_stun_ep, sizeof(v->my_stun_ep), "%s", sep);
					v->endpoint_dirty = 1;
				}
				v_unlock(v);
			}
		}

		/* Receive & decrypt incoming UDP voice packets */
		for (;;)
		{
			unsigned char rbuf[512];
			struct sockaddr_in from;
			int flen = sizeof(from);
			int n = recvfrom(sock, (char *)rbuf, sizeof(rbuf), 0, (struct sockaddr *)&from, &flen);
			unsigned char ptype = 0, psender = 0, ptarget = 0, opus_buf[FS_VOICE_MAX_OPUS];
			unsigned short pseq = 0;
			unsigned int pts = 0;
			int olen;
			if (n <= 0) break;
			if (!has_key) continue;
			olen = fs_voice_unpack_packet(key, rbuf, n, &ptype, &psender, &ptarget, &pseq, &pts, opus_buf, FS_VOICE_MAX_OPUS);
			if (olen < 0 || psender >= FS_VOICE_MAX_MEMBERS) continue;
			slots[psender].last_pkt_ms = now;
			if (ptype == FS_VOICE_PKT_AUDIO && psender != self_slot && !lmuted[psender])
			{
				float pcm[FS_VOICE_FRAME];
				if (slots[psender].dec && olen > 0)
				{
					if (slots[psender].has_seq && pseq != slots[psender].next_seq)
					{
						int miss = (int)(unsigned short)(pseq - slots[psender].next_seq);
						if (miss > 0 && miss <= 3)
						{
							int mi;
							for (mi = 0; mi < miss; mi++)
							{
								int cn = opus_decode_float(slots[psender].dec, opus_buf, olen, pcm, FS_VOICE_FRAME, 1);
								if (cn > 0) slot_push_samples(&slots[psender], pcm, cn);
							}
						}
					}
					{
						int dn = opus_decode_float(slots[psender].dec, opus_buf, olen, pcm, FS_VOICE_FRAME, 0);
						if (dn > 0)
						{
							float lv = v_rms(pcm, dn) * 3.2f;
							if (lv > 1.0f) lv = 1.0f;
							slots[psender].level = lv;
							slot_push_samples(&slots[psender], pcm, dn);
						}
					}
					slots[psender].has_seq = 1;
					slots[psender].next_seq = (unsigned short)(pseq + 1);
				}
			}
			else if (ptype == FS_VOICE_PKT_RELAY && self_slot == leader_slot && ptarget < mcnt && ptarget != self_slot)
			{
				struct sockaddr_in dst;
				if (parse_ipv4_ep(members[ptarget].voice_ep, &dst) || parse_ipv4_ep(members[ptarget].voice_lan_ep, &dst))
				{
					unsigned char fwd[512];
					int fn = fs_voice_pack_packet(key, FS_VOICE_PKT_AUDIO, psender, ptarget, pseq, pts, opus_buf, olen, fwd, sizeof(fwd));
					if (fn > 0) sendto(sock, (const char *)fwd, fn, 0, (struct sockaddr *)&dst, sizeof(dst));
				}
			}
		}

		/* Keepalive PINGs every 1 s */
		if (pactive && has_key && self_slot >= 0 && (now - last_ping) >= 1000UL)
		{
			unsigned char ping_pkt[128];
			int pn = fs_voice_pack_packet(key, FS_VOICE_PKT_PING, (unsigned char)self_slot, 0xFF, seq++, (unsigned int)now, NULL, 0, ping_pkt, sizeof(ping_pkt));
			last_ping = now;
			if (pn > 0)
			{
				for (i = 0; i < mcnt; i++)
				{
					struct sockaddr_in dst;
					if (i == self_slot) continue;
					if (parse_ipv4_ep(members[i].voice_ep, &dst))
						sendto(sock, (const char *)ping_pkt, pn, 0, (struct sockaddr *)&dst, sizeof(dst));
					if (parse_ipv4_ep(members[i].voice_lan_ep, &dst))
						sendto(sock, (const char *)ping_pkt, pn, 0, (struct sockaddr *)&dst, sizeof(dst));
				}
			}
		}

		/* Transmit 20 ms microphone frames when PTT held or VAD triggers */
		if (pactive && has_key && self_slot >= 0 && can_tx && enc && mic_st &&
			SDL_GetAudioStreamAvailable(mic_st) >= FS_VOICE_FRAME * (int)sizeof(float))
		{
			float frame[FS_VOICE_FRAME];
			while (SDL_GetAudioStreamAvailable(mic_st) >= FS_VOICE_FRAME * (int)sizeof(float))
			{
				int got = SDL_GetAudioStreamData(mic_st, frame, FS_VOICE_FRAME * (int)sizeof(float));
				float rms, lvl;
				int send_now;
				if (got != FS_VOICE_FRAME * (int)sizeof(float)) break;
				rms = v_rms(frame, FS_VOICE_FRAME);
				lvl = rms * 3.8f; if (lvl > 1.0f) lvl = 1.0f;
				if (rms >= vad_th) last_vad_ms = now;
				send_now = v->push_to_talk ? ptt : ((now - last_vad_ms) <= 280UL);
				v_lock(v);
				v->input_level = lvl;
				if (send_now)
				{
					v->member_speaking[self_slot] = 1;
					v->member_level[self_slot] = lvl;
					v->member_last_heard_ms[self_slot] = now;
				}
				v_unlock(v);
				if (send_now)
				{
					unsigned char opus_pkt[FS_VOICE_MAX_OPUS];
					int olen = opus_encode_float(enc, frame, FS_VOICE_FRAME, opus_pkt, FS_VOICE_MAX_OPUS);
					if (olen > 0)
					{
						unsigned char wire[512];
						int wn = fs_voice_pack_packet(key, FS_VOICE_PKT_AUDIO, (unsigned char)self_slot, 0xFF, seq++, (unsigned int)now, opus_pkt, olen, wire, sizeof(wire));
						for (i = 0; i < mcnt; i++)
						{
							struct sockaddr_in dst;
							if (i == self_slot) continue;
							if ((now - slots[i].last_pkt_ms) < 2500UL && parse_ipv4_ep(members[i].voice_ep, &dst))
							{
								if (wn > 0) sendto(sock, (const char *)wire, wn, 0, (struct sockaddr *)&dst, sizeof(dst));
							}
							else if (parse_ipv4_ep(members[i].voice_lan_ep, &dst))
							{
								if (wn > 0) sendto(sock, (const char *)wire, wn, 0, (struct sockaddr *)&dst, sizeof(dst));
							}
							else if (self_slot != leader_slot && leader_slot >= 0 && leader_slot < mcnt && parse_ipv4_ep(members[leader_slot].voice_ep, &dst))
							{
								unsigned char rwire[512];
								int rn = fs_voice_pack_packet(key, FS_VOICE_PKT_RELAY, (unsigned char)self_slot, (unsigned char)i, seq, (unsigned int)now, opus_pkt, olen, rwire, sizeof(rwire));
								if (rn > 0) sendto(sock, (const char *)rwire, rn, 0, (struct sockaddr *)&dst, sizeof(dst));
							}
						}
					}
				}
			}
		}

		/* Mix jitter-buffered remote speakers every 20 ms into dedicated playback stream */
		if (out_st && (now - last_mix_ms) >= 18UL)
		{
			float mix[FS_VOICE_FRAME];
			int any_audio = 0;
			last_mix_ms = now;
			memset(mix, 0, sizeof(mix));
			for (i = 0; i < mcnt; i++)
			{
				struct voice_slot_rt *sl = &slots[i];
				if (i == self_slot) continue;
				if ((now - sl->last_pkt_ms) < 3500UL) any_direct = 1;
				if (sl->playing && sl->cnt > 0 && !lmuted[i])
				{
					int k, take = (sl->cnt < FS_VOICE_FRAME) ? sl->cnt : FS_VOICE_FRAME;
					float g = mvol[i] * master_vol;
					for (k = 0; k < take; k++)
					{
						mix[k] += sl->ring[sl->rd] * g;
						sl->rd = (sl->rd + 1) % FS_VOICE_RING_CAP;
						sl->cnt--;
					}
					any_audio = 1;
					if (sl->cnt == 0) sl->playing = 0;
				}
				else if ((now - sl->last_pkt_ms) > 350UL)
				{
					sl->level *= 0.72f;
				}
			}
			if (any_audio)
			{
				int k;
				for (k = 0; k < FS_VOICE_FRAME; k++)
					mix[k] = tanhf(mix[k]);
				SDL_PutAudioStreamData(out_st, mix, FS_VOICE_FRAME * (int)sizeof(float));
			}
		}

		v_lock(v);
		v->party_connected = any_direct;
		for (i = 0; i < mcnt; i++)
		{
			if (i == self_slot)
			{
				if ((now - v->member_last_heard_ms[i]) > 350UL)
				{
					v->member_speaking[i] = 0;
					v->member_level[i] *= 0.72f;
				}
				continue;
			}
			v->member_level[i] = slots[i].level;
			v->member_speaking[i] = ((now - slots[i].last_pkt_ms) < 400UL && slots[i].level > 0.04f) ? 1 : 0;
			if (v->member_speaking[i]) v->member_last_heard_ms[i] = now;
		}
		v_unlock(v);

		Sleep(8);
	}

	for (i = 0; i < FS_VOICE_MAX_MEMBERS; i++)
		if (slots[i].dec) opus_decoder_destroy(slots[i].dec);
	if (enc) opus_encoder_destroy(enc);
	closesocket(sock);
	return 0;
}
#endif

static void ensure_mic_open(struct fs_voice_ctx *v, int want_open)
{
	if (!v || v->headless) return;
	if (want_open && !v->mic_stream)
	{
		SDL_AudioSpec spec;
		SDL_AudioDeviceID dev = SDL_AUDIO_DEVICE_DEFAULT_RECORDING;
		int i;
		if (v->active_mic_name[0])
		{
			for (i = 1; i < v->mic_count; i++)
			{
				if (_stricmp(v->mic_names[i], v->active_mic_name) == 0 && v->mic_ids[i] != 0)
				{
					dev = (SDL_AudioDeviceID)v->mic_ids[i];
					break;
				}
			}
		}
		SDL_zero(spec);
		spec.format = SDL_AUDIO_F32;
		spec.channels = 1;
		spec.freq = FS_VOICE_RATE;
		v->mic_stream = (void *)SDL_OpenAudioDeviceStream(dev, &spec, NULL, NULL);
		if (!v->mic_stream && dev != SDL_AUDIO_DEVICE_DEFAULT_RECORDING)
			v->mic_stream = (void *)SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &spec, NULL, NULL);
		if (v->mic_stream)
			SDL_ResumeAudioStreamDevice((SDL_AudioStream *)v->mic_stream);
	}
	else if (!want_open && v->mic_stream)
	{
		SDL_DestroyAudioStream((SDL_AudioStream *)v->mic_stream);
		v->mic_stream = NULL;
		v->input_level = 0.0f;
	}
}

int fs_voice_init(struct fs_voice_ctx *v, int headless)
{
	int i;
	if (!v) return 0;
	memset(v, 0, sizeof(*v));
	v->headless = headless ? 1 : 0;
	v->party_enabled = 1;
	v->push_to_talk = 1;
	v->ptt_vk = 'V';
	v->vad_threshold = 0.025f;
	v->master_volume = 0.85f;
	v->self_slot = -1;
	v->leader_slot = 0;
	for (i = 0; i < FS_VOICE_MAX_MEMBERS; i++)
		v->member_volume[i] = 1.0f;
	snprintf(v->mic_names[0], sizeof(v->mic_names[0]), "Default Microphone");
	v->mic_count = 1;
	snprintf(v->status_text, sizeof(v->status_text), "VOICE READY");
#ifdef _WIN32
	{
		WSADATA wsa;
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		if (cs)
		{
			InitializeCriticalSection(cs);
			v->lock = cs;
		}
		if (!headless) WSAStartup(MAKEWORD(2, 2), &wsa);
	}
#endif
	if (!headless)
	{
		SDL_AudioSpec spec;
		SDL_zero(spec);
		spec.format = SDL_AUDIO_F32;
		spec.channels = 1;
		spec.freq = FS_VOICE_RATE;
		v->out_stream = (void *)SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
		if (v->out_stream) SDL_ResumeAudioStreamDevice((SDL_AudioStream *)v->out_stream);
		v->play_stream = (void *)SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
		if (v->play_stream) SDL_ResumeAudioStreamDevice((SDL_AudioStream *)v->play_stream);
		fs_voice_refresh_mics(v);
	}
	v->initialized = 1;
	return 1;
}

void fs_voice_shutdown(struct fs_voice_ctx *v)
{
	if (!v) return;
	v->stop_flag = 1;
#ifdef _WIN32
	if (v->thread)
	{
		WaitForSingleObject((HANDLE)v->thread, 2500);
		CloseHandle((HANDLE)v->thread);
		v->thread = NULL;
	}
#endif
	if (v->mic_stream) { SDL_DestroyAudioStream((SDL_AudioStream *)v->mic_stream); v->mic_stream = NULL; }
	if (v->out_stream) { SDL_DestroyAudioStream((SDL_AudioStream *)v->out_stream); v->out_stream = NULL; }
	if (v->play_stream) { SDL_DestroyAudioStream((SDL_AudioStream *)v->play_stream); v->play_stream = NULL; }
	free(v->rec_pcm); v->rec_pcm = NULL;
	free(v->rec_ogg); v->rec_ogg = NULL;
#ifdef _WIN32
	if (v->lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)v->lock);
		free(v->lock);
		v->lock = NULL;
	}
#endif
	v->initialized = 0;
}

void fs_voice_refresh_mics(struct fs_voice_ctx *v)
{
	int cnt = 0, i;
	SDL_AudioDeviceID *devs;
	if (!v) return;
	snprintf(v->mic_names[0], sizeof(v->mic_names[0]), "Default Microphone");
	v->mic_ids[0] = 0;
	v->mic_count = 1;
	if (v->headless) return;
	devs = SDL_GetAudioRecordingDevices(&cnt);
	if (!devs) return;
	for (i = 0; i < cnt && v->mic_count < FS_VOICE_MAX_DEVICES; i++)
	{
		const char *nm = SDL_GetAudioDeviceName(devs[i]);
		if (nm && nm[0])
		{
			snprintf(v->mic_names[v->mic_count], sizeof(v->mic_names[0]), "%s", nm);
			v->mic_ids[v->mic_count] = (unsigned int)devs[i];
			v->mic_count++;
		}
	}
	SDL_free(devs);
}

void fs_voice_apply_config(struct fs_voice_ctx *v, const struct fs_config *cfg)
{
	if (!v || !cfg) return;
#ifdef _WIN32
	v_lock(v);
#endif
	v->party_enabled = cfg->voice_party_enabled ? 1 : 0;
	v->push_to_talk = cfg->voice_push_to_talk ? 1 : 0;
	v->ptt_vk = key_name_to_vk(cfg->voice_ptt_key);
	v->vad_threshold = (float)cfg->voice_vad_threshold * 0.001f;
	v->master_volume = (float)cfg->voice_volume * 0.01f;
	v->channel_mode = cfg->voice_channel_mode ? 1 : 0;
	if (strcmp(v->active_mic_name, cfg->voice_mic_device) != 0)
	{
		snprintf(v->active_mic_name, sizeof(v->active_mic_name), "%s", cfg->voice_mic_device);
		if (v->mic_stream)
		{
			SDL_DestroyAudioStream((SDL_AudioStream *)v->mic_stream);
			v->mic_stream = NULL;
		}
	}
#ifdef _WIN32
	v_unlock(v);
#endif
}

void fs_voice_set_mic_muted(struct fs_voice_ctx *v, int muted)
{
	if (!v) return;
	v->mic_muted = muted ? 1 : 0;
	if (v->mic_muted) v->input_level = 0.0f;
}

void fs_voice_set_mic_test(struct fs_voice_ctx *v, int enabled)
{
	if (!v) return;
	v->mic_test = enabled ? 1 : 0;
}

float fs_voice_get_input_level(const struct fs_voice_ctx *v)
{
	return v ? v->input_level : 0.0f;
}

int fs_voice_rec_start(struct fs_voice_ctx *v)
{
	if (!v) return 0;
	free(v->rec_ogg); v->rec_ogg = NULL; v->rec_ogg_len = 0;
	if (!v->rec_pcm)
		v->rec_pcm = (float *)calloc((size_t)FS_VOICE_MAX_REC_SAMPLES, sizeof(float));
	if (!v->rec_pcm) return 0;
	v->rec_samples = 0;
	v->rec_duration_ms = 0;
	memset(v->rec_bars, 0, sizeof(v->rec_bars));
	v->rec_state = 1;
	ensure_mic_open(v, 1);
	return 1;
}

void fs_voice_rec_stop(struct fs_voice_ctx *v)
{
	if (!v || v->rec_state != 1) return;
	v->rec_state = 0;
	if (v->rec_pcm && v->rec_samples >= FS_VOICE_RATE / 4)
	{
		unsigned char *ogg = NULL;
		size_t olen = 0;
		if (fs_ogg_opus_encode_clip(v->rec_pcm, v->rec_samples, 16000, &ogg, &olen))
		{
			free(v->rec_ogg);
			v->rec_ogg = ogg;
			v->rec_ogg_len = olen;
			v->rec_duration_ms = (int)(((long long)v->rec_samples * 1000LL) / FS_VOICE_RATE);
			v->rec_state = 2;
		}
	}
}

void fs_voice_rec_cancel(struct fs_voice_ctx *v)
{
	if (!v) return;
	v->rec_state = 0;
	v->rec_samples = 0;
	v->rec_duration_ms = 0;
	memset(v->rec_bars, 0, sizeof(v->rec_bars));
	free(v->rec_ogg); v->rec_ogg = NULL; v->rec_ogg_len = 0;
}

int fs_voice_rec_get_state(const struct fs_voice_ctx *v, int *out_dur_ms, float out_bars[FS_VOICE_WAVE_BARS])
{
	if (!v) return 0;
	if (out_dur_ms) *out_dur_ms = v->rec_duration_ms;
	if (out_bars) memcpy(out_bars, v->rec_bars, sizeof(v->rec_bars));
	return v->rec_state;
}

int fs_voice_rec_take_ogg(struct fs_voice_ctx *v, unsigned char **out_ogg, size_t *out_len, int *out_dur_ms)
{
	if (!v || v->rec_state != 2 || !v->rec_ogg || v->rec_ogg_len == 0 || !out_ogg || !out_len)
		return 0;
	*out_ogg = v->rec_ogg;
	*out_len = v->rec_ogg_len;
	if (out_dur_ms) *out_dur_ms = v->rec_duration_ms;
	v->rec_ogg = NULL;
	v->rec_ogg_len = 0;
	v->rec_state = 0;
	v->rec_samples = 0;
	v->rec_duration_ms = 0;
	memset(v->rec_bars, 0, sizeof(v->rec_bars));
	return 1;
}

int fs_voice_rec_preview(struct fs_voice_ctx *v)
{
	if (!v || v->rec_state != 2 || !v->rec_ogg || v->rec_ogg_len == 0) return 0;
	return fs_voice_play_ogg(v, -1, v->rec_ogg, v->rec_ogg_len);
}

int fs_voice_play_ogg(struct fs_voice_ctx *v, long msg_id, const unsigned char *ogg, size_t ogg_len)
{
	float *pcm = NULL;
	int ns = 0, dur_ms = 0;
	if (!v || !ogg || ogg_len < 28) return 0;
	fs_voice_stop_play(v);
	if (!fs_ogg_opus_decode_clip(ogg, ogg_len, &pcm, &ns, &dur_ms))
		return 0;
	v->play_msg_id = msg_id;
	v->play_total_samples = ns;
	v->play_consumed_samples = 0;
	v->play_duration_ms = dur_ms;
	if (v->play_stream && !v->headless)
		SDL_PutAudioStreamData((SDL_AudioStream *)v->play_stream, pcm, ns * (int)sizeof(float));
	free(pcm);
	return 1;
}

void fs_voice_stop_play(struct fs_voice_ctx *v)
{
	if (!v) return;
	if (v->play_stream) SDL_ClearAudioStream((SDL_AudioStream *)v->play_stream);
	v->play_msg_id = 0;
	v->play_total_samples = 0;
	v->play_consumed_samples = 0;
	v->play_duration_ms = 0;
}

int fs_voice_get_play_state(struct fs_voice_ctx *v, long *out_msg_id, int *out_pos_ms, int *out_dur_ms)
{
	if (!v || v->play_msg_id == 0 || v->play_duration_ms <= 0) return 0;
	if (out_msg_id) *out_msg_id = v->play_msg_id;
	if (out_dur_ms) *out_dur_ms = v->play_duration_ms;
	if (out_pos_ms)
	{
		int pos = (v->play_total_samples > 0)
			? (int)(((long long)v->play_consumed_samples * (long long)v->play_duration_ms) / (long long)v->play_total_samples)
			: 0;
		*out_pos_ms = pos;
	}
	return 1;
}

void fs_voice_sync_party(
	struct fs_voice_ctx *v,
	const char *party_id,
	const char *self_pid,
	const char *leader_pid,
	const char *voice_key_hex,
	const struct fs_voice_peer_desc *members,
	int member_count,
	const struct fs_config *cfg,
	int game_running)
{
	int active, i;
	if (!v) return;
	if (cfg) fs_voice_apply_config(v, cfg);
	active = (party_id && party_id[0] && member_count > 0 && v->party_enabled) ? 1 : 0;

#ifdef _WIN32
	v_lock(v);
#endif
	v->game_running = game_running ? 1 : 0;
	v->party_active = active;
	snprintf(v->party_id, sizeof(v->party_id), "%s", party_id ? party_id : "");
	snprintf(v->self_pid, sizeof(v->self_pid), "%s", self_pid ? self_pid : "");
	snprintf(v->leader_pid, sizeof(v->leader_pid), "%s", leader_pid ? leader_pid : "");
	v->has_party_key = hex_to_bytes32(voice_key_hex, v->party_key);
	if (member_count > FS_VOICE_MAX_MEMBERS) member_count = FS_VOICE_MAX_MEMBERS;
	v->member_count = (member_count > 0) ? member_count : 0;
	v->self_slot = -1;
	v->leader_slot = 0;
	for (i = 0; i < v->member_count; i++)
	{
		v->members[i] = members[i];
		if (self_pid && _stricmp(members[i].player_id, self_pid) == 0) v->self_slot = i;
		if (leader_pid && _stricmp(members[i].player_id, leader_pid) == 0) v->leader_slot = i;
	}
	if (!active)
	{
		v->party_connected = 0;
		snprintf(v->status_text, sizeof(v->status_text), v->party_enabled ? "VOICE READY" : "VOICE OFF");
	}
	else if (v->mic_muted)
	{
		snprintf(v->status_text, sizeof(v->status_text), "MIC MUTED");
	}
	else if (v->channel_mode == 1 && game_running)
	{
		snprintf(v->status_text, sizeof(v->status_text), "GAME CHAT");
	}
	else if (v->party_connected && v->has_party_key)
	{
		snprintf(v->status_text, sizeof(v->status_text), "P2P ENCRYPTED");
	}
	else
	{
		snprintf(v->status_text, sizeof(v->status_text), "VOICE READY");
	}
#ifdef _WIN32
	v_unlock(v);

	if (!v->headless && active && !v->thread)
	{
		v->stop_flag = 0;
		v->thread = (void *)CreateThread(NULL, 0, party_voice_thread, v, 0, NULL);
	}
	else if ((!active || v->headless) && v->thread)
	{
		v->stop_flag = 1;
		WaitForSingleObject((HANDLE)v->thread, 1500);
		CloseHandle((HANDLE)v->thread);
		v->thread = NULL;
		v->stop_flag = 0;
	}
#endif
}

void fs_voice_set_member_muted(struct fs_voice_ctx *v, const char *player_id, int muted)
{
	int i;
	if (!v || !player_id || !player_id[0]) return;
	for (i = 0; i < v->member_count; i++)
	{
		if (_stricmp(v->members[i].player_id, player_id) == 0)
			v->member_local_muted[i] = muted ? 1 : 0;
	}
}

void fs_voice_adjust_member_volume(struct fs_voice_ctx *v, const char *player_id, float delta)
{
	int i;
	if (!v || !player_id || !player_id[0]) return;
	for (i = 0; i < v->member_count; i++)
	{
		if (_stricmp(v->members[i].player_id, player_id) == 0)
		{
			float nv = v->member_volume[i] + delta;
			if (nv < 0.0f) nv = 0.0f;
			if (nv > 2.0f) nv = 2.0f;
			v->member_volume[i] = nv;
		}
	}
}

float fs_voice_get_member_volume(const struct fs_voice_ctx *v, const char *player_id)
{
	int i;
	if (!v || !player_id || !player_id[0]) return 1.0f;
	for (i = 0; i < v->member_count; i++)
		if (_stricmp(v->members[i].player_id, player_id) == 0) return v->member_volume[i];
	return 1.0f;
}

int fs_voice_is_member_local_muted(const struct fs_voice_ctx *v, const char *player_id)
{
	int i;
	if (!v || !player_id || !player_id[0]) return 0;
	for (i = 0; i < v->member_count; i++)
		if (_stricmp(v->members[i].player_id, player_id) == 0) return v->member_local_muted[i];
	return 0;
}

int fs_voice_get_member_speaking(const struct fs_voice_ctx *v, int slot, float *out_level)
{
	if (!v || slot < 0 || slot >= FS_VOICE_MAX_MEMBERS) return 0;
	if (out_level) *out_level = v->member_level[slot];
	return v->member_speaking[slot];
}

int fs_voice_get_member_speaking_by_id(const struct fs_voice_ctx *v, const char *player_id, float *out_level)
{
	int i;
	if (!v || !player_id || !player_id[0]) return 0;
	if (v->preview_talking && (_stricmp(player_id, "P2") == 0 || _stricmp(player_id, "SELF") == 0))
	{
		if (out_level) *out_level = 0.72f;
		return 1;
	}
	for (i = 0; i < v->member_count; i++)
	{
		if (_stricmp(v->members[i].player_id, player_id) == 0)
			return fs_voice_get_member_speaking(v, i, out_level);
	}
	return 0;
}

int fs_voice_get_active_talkers(
	const struct fs_voice_ctx *v,
	char out_names[FS_VOICE_MAX_MEMBERS][40],
	float out_levels[FS_VOICE_MAX_MEMBERS],
	int max_n)
{
	int i, n = 0;
	if (!v || max_n <= 0) return 0;
	if (v->preview_talking)
	{
		snprintf(out_names[n], 40, "Chief_117");
		out_levels[n++] = 0.78f;
		if (n < max_n)
		{
			snprintf(out_names[n], 40, "NobleSix");
			out_levels[n++] = 0.52f;
		}
		return n;
	}
	for (i = 0; i < v->member_count && n < max_n; i++)
	{
		if (v->member_speaking[i])
		{
			snprintf(out_names[n], 40, "%s", v->members[i].gamertag[0] ? v->members[i].gamertag : v->members[i].player_id);
			out_levels[n] = v->member_level[i];
			n++;
		}
	}
	return n;
}

int fs_voice_consume_endpoint_update(struct fs_voice_ctx *v, char out_stun[64], char out_lan[64], int *out_muted)
{
	int dirty = 0;
	if (!v) return 0;
#ifdef _WIN32
	v_lock(v);
#endif
	if (v->endpoint_dirty)
	{
		if (out_stun) snprintf(out_stun, 64, "%s", v->my_stun_ep);
		if (out_lan) snprintf(out_lan, 64, "%s", v->my_lan_ep);
		if (out_muted) *out_muted = v->mic_muted;
		v->endpoint_dirty = 0;
		dirty = 1;
	}
#ifdef _WIN32
	v_unlock(v);
#endif
	return dirty;
}

#ifdef _WIN32
#pragma pack(push, 4)
struct fs_voice_ipc_block
{
	unsigned int magic;
	unsigned int version;
	unsigned int seq;
	unsigned int updated_tick_ms;
	unsigned int party_active;
	unsigned int mic_muted;
	unsigned int talker_count;
	struct {
		char gamertag[40];
		float level;
	} talkers[FS_VOICE_MAX_MEMBERS];
};
#pragma pack(pop)

static HANDLE g_voice_ipc_map = NULL;
static struct fs_voice_ipc_block *g_voice_ipc_view = NULL;
static unsigned int g_voice_ipc_seq = 0;
static DWORD g_voice_ipc_last_ms = 0;

static void fs_voice_publish_ipc(const struct fs_voice_ctx *v)
{
	char names[FS_VOICE_MAX_MEMBERS][40];
	float levels[FS_VOICE_MAX_MEMBERS];
	int n, i;
	DWORD now_ms;

	if (!v || v->headless) return;
	now_ms = GetTickCount();
	if (g_voice_ipc_view && !v->party_active && (now_ms - g_voice_ipc_last_ms) < 250)
		return;
	if (!v->party_active && (now_ms - g_voice_ipc_last_ms) < 60 && g_voice_ipc_view && g_voice_ipc_view->talker_count == 0)
		return;
	if (!g_voice_ipc_map)
	{
		g_voice_ipc_map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
			(DWORD)sizeof(struct fs_voice_ipc_block), "Local\\FaberOnline_VoiceTalkers_v1");
		if (g_voice_ipc_map)
			g_voice_ipc_view = (struct fs_voice_ipc_block *)MapViewOfFile(
				g_voice_ipc_map, FILE_MAP_WRITE, 0, 0, sizeof(struct fs_voice_ipc_block));
	}
	if (!g_voice_ipc_view) return;
	if (v->party_active && (now_ms - g_voice_ipc_last_ms) < 60)
		return;

	n = fs_voice_get_active_talkers(v, names, levels, FS_VOICE_MAX_MEMBERS);
	g_voice_ipc_view->magic = 0x46565431u;
	g_voice_ipc_view->version = 1u;
	g_voice_ipc_view->party_active = v->party_active ? 1u : 0u;
	g_voice_ipc_view->mic_muted = v->mic_muted ? 1u : 0u;
	g_voice_ipc_view->talker_count = (unsigned int)n;
	for (i = 0; i < FS_VOICE_MAX_MEMBERS; i++)
	{
		if (i < n)
		{
			snprintf(g_voice_ipc_view->talkers[i].gamertag, 40, "%s", names[i]);
			g_voice_ipc_view->talkers[i].level = levels[i];
		}
		else
		{
			g_voice_ipc_view->talkers[i].gamertag[0] = '\0';
			g_voice_ipc_view->talkers[i].level = 0.0f;
		}
	}
	g_voice_ipc_view->updated_tick_ms = (unsigned int)now_ms;
	g_voice_ipc_view->seq = ++g_voice_ipc_seq;
	g_voice_ipc_last_ms = now_ms;
}
#endif

void fs_voice_tick(struct fs_voice_ctx *v)
{
	int need_mic;
	if (!v) return;
#ifdef _WIN32
	fs_voice_publish_ipc(v);
#endif

	need_mic = (v->rec_state == 1 || v->mic_test || (v->party_active && v->party_enabled && !v->mic_muted)) ? 1 : 0;
	ensure_mic_open(v, need_mic);

	if (v->rec_state == 1 && v->mic_stream && v->rec_pcm)
	{
		float buf[FS_VOICE_FRAME];
		while (SDL_GetAudioStreamAvailable((SDL_AudioStream *)v->mic_stream) >= FS_VOICE_FRAME * (int)sizeof(float))
		{
			int got = SDL_GetAudioStreamData((SDL_AudioStream *)v->mic_stream, buf, FS_VOICE_FRAME * (int)sizeof(float));
			int take, bar;
			float lvl;
			if (got != FS_VOICE_FRAME * (int)sizeof(float)) break;
			lvl = v_rms(buf, FS_VOICE_FRAME) * 3.8f;
			if (lvl > 1.0f) lvl = 1.0f;
			v->input_level = lvl;
			take = FS_VOICE_MAX_REC_SAMPLES - v->rec_samples;
			if (take > FS_VOICE_FRAME) take = FS_VOICE_FRAME;
			if (take > 0)
			{
				memcpy(v->rec_pcm + v->rec_samples, buf, (size_t)take * sizeof(float));
				v->rec_samples += take;
				v->rec_duration_ms = (int)(((long long)v->rec_samples * 1000LL) / FS_VOICE_RATE);
				bar = (v->rec_samples * FS_VOICE_WAVE_BARS) / FS_VOICE_MAX_REC_SAMPLES;
				if (bar >= FS_VOICE_WAVE_BARS) bar = FS_VOICE_WAVE_BARS - 1;
				if (lvl > v->rec_bars[bar]) v->rec_bars[bar] = lvl;
			}
			if (v->rec_samples >= FS_VOICE_MAX_REC_SAMPLES)
			{
				fs_voice_rec_stop(v);
				break;
			}
		}
	}
	else if (v->mic_test && v->mic_stream && !v->party_active)
	{
		float buf[FS_VOICE_FRAME];
		while (SDL_GetAudioStreamAvailable((SDL_AudioStream *)v->mic_stream) >= FS_VOICE_FRAME * (int)sizeof(float))
		{
			int got = SDL_GetAudioStreamData((SDL_AudioStream *)v->mic_stream, buf, FS_VOICE_FRAME * (int)sizeof(float));
			if (got != FS_VOICE_FRAME * (int)sizeof(float)) break;
			v->input_level = v_rms(buf, FS_VOICE_FRAME) * 3.8f;
			if (v->input_level > 1.0f) v->input_level = 1.0f;
			if (v->play_stream && !v->headless)
				SDL_PutAudioStreamData((SDL_AudioStream *)v->play_stream, buf, got);
		}
	}

	if (v->play_msg_id != 0 && v->play_stream)
	{
		int queued = SDL_GetAudioStreamQueued((SDL_AudioStream *)v->play_stream) / (int)sizeof(float);
		if (queued <= 0)
		{
			fs_voice_stop_play(v);
		}
		else
		{
			int consumed = v->play_total_samples - queued;
			v->play_consumed_samples = (consumed > 0) ? consumed : 0;
		}
	}
}

#endif /* FS_VOICE_PACKET_TEST_ONLY */
