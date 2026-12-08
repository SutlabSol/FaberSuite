/*
 * WIN32_STUBBS_FABERLIVE.C
 * Signed asynchronous telemetry uploader for Stubbs the Zombie (game_id: "stubbs").
 * Shares FaberLive_data/device_identity.txt via HALO_FABER_IDENTITY_FILE.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern void p2p_ed25519_public(const unsigned char *seed, unsigned char *public_key, unsigned char *x25519_secret);
extern void p2p_ed25519_sign(const unsigned char *seed, const unsigned char *public_key, const void *message, int size, unsigned char *signature);

static long s_brains_eaten = 0;
static long s_zombies_raised = 0;

struct st_sha256_ctx { uint32_t state[8]; uint64_t bitlen; uint8_t buf[64]; size_t used; };

static uint32_t st_rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32u - n)); }

static void st_sha256_block(struct st_sha256_ctx *c, const uint8_t *blk)
{
	static const uint32_t K[64] = {
		0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
		0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
		0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
		0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
		0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
		0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
		0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
		0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
	};
	uint32_t W[64], a, b, c0, d, e, f, g, h;
	int i;
	for (i = 0; i < 16; i++)
		W[i] = ((uint32_t)blk[i*4]<<24)|((uint32_t)blk[i*4+1]<<16)|((uint32_t)blk[i*4+2]<<8)|(uint32_t)blk[i*4+3];
	for (; i < 64; i++)
	{
		uint32_t s0 = st_rotr(W[i-15],7) ^ st_rotr(W[i-15],18) ^ (W[i-15]>>3);
		uint32_t s1 = st_rotr(W[i-2],17) ^ st_rotr(W[i-2],19) ^ (W[i-2]>>10);
		W[i] = W[i-16] + s0 + W[i-7] + s1;
	}
	a=c->state[0]; b=c->state[1]; c0=c->state[2]; d=c->state[3];
	e=c->state[4]; f=c->state[5]; g=c->state[6]; h=c->state[7];
	for (i = 0; i < 64; i++)
	{
		uint32_t S1 = st_rotr(e,6) ^ st_rotr(e,11) ^ st_rotr(e,25);
		uint32_t ch = (e & f) ^ ((~e) & g);
		uint32_t t1 = h + S1 + ch + K[i] + W[i];
		uint32_t S0 = st_rotr(a,2) ^ st_rotr(a,13) ^ st_rotr(a,22);
		uint32_t maj = (a & b) ^ (a & c0) ^ (b & c0);
		uint32_t t2 = S0 + maj;
		h=g; g=f; f=e; e=d+t1; d=c0; c0=b; b=a; a=t1+t2;
	}
	c->state[0]+=a; c->state[1]+=b; c->state[2]+=c0; c->state[3]+=d;
	c->state[4]+=e; c->state[5]+=f; c->state[6]+=g; c->state[7]+=h;
}

static void st_sha256_init(struct st_sha256_ctx *c)
{
	c->state[0]=0x6a09e667u; c->state[1]=0xbb67ae85u; c->state[2]=0x3c6ef372u; c->state[3]=0xa54ff53au;
	c->state[4]=0x510e527fu; c->state[5]=0x9b05688cu; c->state[6]=0x1f83d9abu; c->state[7]=0x5be0cd19u;
	c->bitlen = 0; c->used = 0;
}

static void st_sha256_update(struct st_sha256_ctx *c, const void *data, size_t len)
{
	const uint8_t *p = (const uint8_t *)data;
	while (len--)
	{
		c->buf[c->used++] = *p++;
		c->bitlen += 8;
		if (c->used == 64) { st_sha256_block(c, c->buf); c->used = 0; }
	}
}

static void st_sha256_final(struct st_sha256_ctx *c, uint8_t out[32])
{
	int i;
	uint64_t bl = c->bitlen;
	c->buf[c->used++] = 0x80;
	if (c->used > 56) { while (c->used < 64) c->buf[c->used++] = 0; st_sha256_block(c, c->buf); c->used = 0; }
	while (c->used < 56) c->buf[c->used++] = 0;
	for (i = 0; i < 8; i++) c->buf[56 + i] = (uint8_t)(bl >> ((7 - i) * 8));
	st_sha256_block(c, c->buf);
	for (i = 0; i < 8; i++)
	{
		out[i*4]   = (uint8_t)(c->state[i] >> 24);
		out[i*4+1] = (uint8_t)(c->state[i] >> 16);
		out[i*4+2] = (uint8_t)(c->state[i] >> 8);
		out[i*4+3] = (uint8_t)(c->state[i]);
	}
}

static void st_sha256(const void *data, size_t len, unsigned char out[32])
{
	struct st_sha256_ctx ctx;
	st_sha256_init(&ctx);
	if (data && len > 0) st_sha256_update(&ctx, data, len);
	st_sha256_final(&ctx, out);
}

static void st_hmac_sha256(const void *key, size_t klen, const void *data, size_t dlen, unsigned char out[32])
{
	unsigned char kp[64], ip[64], op[64], inner[32];
	struct st_sha256_ctx ctx;
	size_t i;

	memset(kp, 0, sizeof(kp));
	if (key && klen > 64) st_sha256(key, klen, kp);
	else if (key && klen > 0) memcpy(kp, key, klen);
	for (i = 0; i < 64; i++) { ip[i] = (unsigned char)(kp[i] ^ 0x36u); op[i] = (unsigned char)(kp[i] ^ 0x5cu); }
	st_sha256_init(&ctx); st_sha256_update(&ctx, ip, 64);
	if (data && dlen > 0) st_sha256_update(&ctx, data, dlen);
	st_sha256_final(&ctx, inner);
	st_sha256_init(&ctx); st_sha256_update(&ctx, op, 64); st_sha256_update(&ctx, inner, 32);
	st_sha256_final(&ctx, out);
}

static void st_to_hex(const unsigned char *in, size_t n, char *out)
{
	static char const hex[] = "0123456789abcdef";
	size_t i;
	for (i = 0; i < n; i++) { out[i * 2] = hex[(in[i] >> 4) & 0xF]; out[i * 2 + 1] = hex[in[i] & 0xF]; }
	out[n * 2] = '\0';
}

static int st_load_identity(char *out_id, size_t id_sz, char *out_key, size_t key_sz)
{
	char path[512];
	char const *env_id = getenv("HALO_FABER_IDENTITY_FILE");
	FILE *fp;

	if (env_id && env_id[0]) snprintf(path, sizeof(path), "%s", env_id);
	else if (GetFileAttributesA("..\\..\\FaberLive_data\\device_identity.txt") != INVALID_FILE_ATTRIBUTES)
		snprintf(path, sizeof(path), "..\\..\\FaberLive_data\\device_identity.txt");
	else snprintf(path, sizeof(path), "device_identity.txt");

	fp = fopen(path, "r");
	if (!fp) return 0;
	if (fscanf(fp, "%16[^:\r\n]:%32[^\r\n]", out_id, out_key) == 2 &&
		strlen(out_id) >= 8 && strlen(out_key) >= 16)
	{
		fclose(fp);
		return 1;
	}
	fclose(fp);
	return 0;
}

struct st_tel_job { char body[1024]; char pid[24]; char key[40]; };

static DWORD WINAPI st_tel_thread(LPVOID lp)
{
	struct st_tel_job *job = (struct st_tel_job *)lp;
	unsigned char body_hash[32], ed_seed[32], ed_pub[32], x_tmp[32], ed_sig[64], sig_raw[32], enroll_raw[32];
	char preimage[96], enroll_hex[65], pub_hex[65], body_hex[65], sig_hex[65], ed_sig_hex[129];
	char canonical[512], headers_a[1024];
	wchar_t headers_w[1024];
	HINTERNET hSess = NULL, hConn = NULL, hReq = NULL;
	long ts = (long)time(NULL);
	size_t i;

	if (!job) return 0;

	snprintf(preimage, sizeof(preimage), "faber_auth_v1:%s", job->key);
	st_sha256(preimage, strlen(preimage), enroll_raw);
	st_to_hex(enroll_raw, 32, enroll_hex);

	snprintf(preimage, sizeof(preimage), "faber_ed25519_v1:%s", job->key);
	st_sha256(preimage, strlen(preimage), ed_seed);
	p2p_ed25519_public(ed_seed, ed_pub, x_tmp);
	memset(x_tmp, 0, sizeof(x_tmp));
	st_to_hex(ed_pub, 32, pub_hex);

	st_sha256(job->body, strlen(job->body), body_hash);
	st_to_hex(body_hash, 32, body_hex);

	snprintf(canonical, sizeof(canonical), "POST\n/api/stats\n%ld\n%s\n%s", ts, job->pid, body_hex);
	st_hmac_sha256(enroll_hex, strlen(enroll_hex), canonical, strlen(canonical), sig_raw);
	st_to_hex(sig_raw, 32, sig_hex);
	p2p_ed25519_sign(ed_seed, ed_pub, canonical, (int)strlen(canonical), ed_sig);
	memset(ed_seed, 0, sizeof(ed_seed));
	st_to_hex(ed_sig, 64, ed_sig_hex);

	snprintf(headers_a, sizeof(headers_a),
		"Content-Type: application/json; charset=utf-8\r\n"
		"X-Faber-Player: %s\r\n"
		"X-Faber-Ts: %ld\r\n"
		"X-Faber-Enroll: %s\r\n"
		"X-Faber-Sig: %s\r\n"
		"X-Faber-PubKey: ed25519:%s\r\n"
		"X-Faber-EdSig: %s\r\n",
		job->pid, ts, enroll_hex, sig_hex, pub_hex, ed_sig_hex);
	for (i = 0; headers_a[i] && i + 1 < 1024; i++) headers_w[i] = (wchar_t)(unsigned char)headers_a[i];
	headers_w[i] = 0;

	hSess = WinHttpOpen(L"Stubbs/2.27", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (hSess)
	{
		WinHttpSetTimeouts(hSess, 4000, 4000, 4000, 4000);
		hConn = WinHttpConnect(hSess, L"halostats.cc", INTERNET_DEFAULT_HTTPS_PORT, 0);
		if (hConn)
		{
			hReq = WinHttpOpenRequest(hConn, L"POST", L"/api/stats", NULL, WINHTTP_NO_REFERER,
				WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
			if (hReq)
			{
				WinHttpSendRequest(hReq, headers_w, (DWORD)-1L,
					(LPVOID)job->body, (DWORD)strlen(job->body), (DWORD)strlen(job->body), 0);
				WinHttpReceiveResponse(hReq, NULL);
				WinHttpCloseHandle(hReq);
			}
			WinHttpCloseHandle(hConn);
		}
		WinHttpCloseHandle(hSess);
	}
	free(job);
	return 0;
}

void stubbs_faberlive_flush(char const *level_name)
{
	char pid[24] = "", key[40] = "";
	struct st_tel_job *job;
	char clean_lvl[96];
	size_t i, j = 0;
	HANDLE th;

	if (!st_load_identity(pid, sizeof(pid), key, sizeof(key))) return;
	if (!level_name) level_name = "punchbowl";
	for (i = 0; level_name[i] && j + 1 < sizeof(clean_lvl); i++)
	{
		unsigned char c = (unsigned char)level_name[i];
		clean_lvl[j++] = (c >= 32 && c != '"' && c != '\\') ? (char)c : '_';
	}
	clean_lvl[j] = '\0';

	job = (struct st_tel_job *)calloc(1, sizeof(*job));
	if (!job) return;
	snprintf(job->pid, sizeof(job->pid), "%s", pid);
	snprintf(job->key, sizeof(job->key), "%s", key);
	snprintf(job->body, sizeof(job->body),
		"{\"game_id\":\"stubbs\",\"player_id\":\"%s\",\"map_name\":\"%s\",\"brains_eaten\":%ld,\"zombies_raised\":%ld}",
		pid, clean_lvl, s_brains_eaten, s_zombies_raised);

	th = CreateThread(NULL, 0, st_tel_thread, job, 0, NULL);
	if (th) CloseHandle(th);
	else free(job);
}

void stubbs_faberlive_record_brain(void)
{
	s_brains_eaten++;
	s_zombies_raised++;
	if ((s_brains_eaten % 5L) == 1L)
		stubbs_faberlive_flush("punchbowl");
}
