#include "fs_tunnel.h"
#include "monocypher.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

const char *fs_nat_kind_name(int nat_kind)
{
	switch (nat_kind)
	{
	case FS_NAT_OPEN:            return "Open / Direct";
	case FS_NAT_CONE_CGNAT:      return "Cone CGNAT (Punch OK)";
	case FS_NAT_SYMMETRIC_CGNAT: return "Symmetric CGNAT (Relay Required)";
	case FS_NAT_UNREACHABLE:     return "Relay Unreachable";
	default:                     return "Unknown";
	}
}

int fs_tunnel_parse_addr(const char *addr, char *out_host, size_t host_cap, unsigned short *out_port)
{
	const char *colon;
	size_t hlen;
	int p;

	if (!addr || !addr[0] || !out_host || host_cap < 2)
		return 0;
	colon = strrchr(addr, ':');
	if (colon && colon > addr)
	{
		hlen = (size_t)(colon - addr);
		if (hlen >= host_cap) hlen = host_cap - 1;
		memcpy(out_host, addr, hlen);
		out_host[hlen] = '\0';
		p = atoi(colon + 1);
		if (out_port)
			*out_port = (p > 0 && p <= 65535) ? (unsigned short)p : 47800;
	}
	else
	{
		snprintf(out_host, host_cap, "%s", addr);
		if (out_port) *out_port = 47800;
	}
	return 1;
}

#ifdef _WIN32
static int tunnel_stun_once(
	SOCKET sock,
	const char *host,
	unsigned short port,
	int timeout_ms,
	char *out_ip,
	size_t ip_cap,
	unsigned short *out_port,
	int *out_rtt_ms)
{
	struct addrinfo hints, *res = NULL;
	char port_str[16];
	unsigned char req[12], rsp[96];
	struct sockaddr_storage from;
	int from_len = (int)sizeof(from);
	fd_set rfds;
	struct timeval tv;
	DWORD t0;
	int n;
	unsigned int nonce;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_DGRAM;
	snprintf(port_str, sizeof(port_str), "%u", (unsigned)port);
	if (getaddrinfo(host, port_str, &hints, &res) != 0 || !res)
		return 0;

	nonce = (unsigned int)GetTickCount() ^ ((unsigned int)port * 2654435761U);
	memcpy(req, FS_TUNNEL_MAGIC_STUN_REQ, 4);
	memcpy(req + 4, &nonce, 4);
	req[8] = 0; req[9] = 0; req[10] = 0; req[11] = 0;

	t0 = GetTickCount();
	if (sendto(sock, (const char *)req, (int)sizeof(req), 0, res->ai_addr, (int)res->ai_addrlen) < 0)
	{
		freeaddrinfo(res);
		return 0;
	}
	freeaddrinfo(res);

	FD_ZERO(&rfds);
	FD_SET(sock, &rfds);
	tv.tv_sec = timeout_ms / 1000;
	tv.tv_usec = (timeout_ms % 1000) * 1000;
	if (select(0, &rfds, NULL, NULL, &tv) <= 0)
		return 0;

	n = recvfrom(sock, (char *)rsp, (int)sizeof(rsp), 0, (struct sockaddr *)&from, &from_len);
	if (n < 14 || memcmp(rsp, FS_TUNNEL_MAGIC_STUN_RSP, 4) != 0)
		return 0;
	if (memcmp(rsp + 4, &nonce, 4) != 0)
		return 0;

	if (out_ip && ip_cap >= 16)
		snprintf(out_ip, ip_cap, "%u.%u.%u.%u", rsp[8], rsp[9], rsp[10], rsp[11]);
	if (out_port)
		*out_port = (unsigned short)(((unsigned)rsp[12] << 8) | (unsigned)rsp[13]);
	if (out_rtt_ms)
		*out_rtt_ms = (int)(GetTickCount() - t0);
	return 1;
}
#endif

int fs_tunnel_probe_nat(
	const char *relay_host,
	unsigned short port_a,
	unsigned short port_b,
	int timeout_ms,
	struct fs_nat_diag *out)
{
#ifdef _WIN32
	WSADATA wsa;
	SOCKET sock;
	struct sockaddr_in local_addr;
	int local_len = (int)sizeof(local_addr);
	int rtt_a = 0, rtt_b = 0;
	int ok_a, ok_b;

	if (!out) return 0;
	memset(out, 0, sizeof(*out));
	if (!relay_host || !relay_host[0])
	{
		out->nat_kind = FS_NAT_UNREACHABLE;
		out->recommended_tier = FS_TIER_HOLE_PUNCH;
		snprintf(out->summary, sizeof(out->summary), "No FaberRelay host configured.");
		return 0;
	}
	if (timeout_ms <= 0) timeout_ms = 1200;
	if (port_a == 0) port_a = 47800;
	if (port_b == 0) port_b = (unsigned short)(port_a + 1);

	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
	{
		out->nat_kind = FS_NAT_UNREACHABLE;
		snprintf(out->summary, sizeof(out->summary), "Winsock startup failed.");
		return 0;
	}
	sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock == INVALID_SOCKET)
	{
		WSACleanup();
		out->nat_kind = FS_NAT_UNREACHABLE;
		snprintf(out->summary, sizeof(out->summary), "Could not open UDP socket.");
		return 0;
	}
	memset(&local_addr, 0, sizeof(local_addr));
	local_addr.sin_family = AF_INET;
	local_addr.sin_addr.s_addr = INADDR_ANY;
	local_addr.sin_port = 0;
	bind(sock, (struct sockaddr *)&local_addr, sizeof(local_addr));
	getsockname(sock, (struct sockaddr *)&local_addr, &local_len);

	ok_a = tunnel_stun_once(sock, relay_host, port_a, timeout_ms, out->public_ip_a, sizeof(out->public_ip_a), &out->public_port_a, &rtt_a);
	ok_b = ok_a ? tunnel_stun_once(sock, relay_host, port_b, timeout_ms, out->public_ip_b, sizeof(out->public_ip_b), &out->public_port_b, &rtt_b) : 0;

	closesocket(sock);
	WSACleanup();

	if (!ok_a)
	{
		out->nat_kind = FS_NAT_UNREACHABLE;
		out->recommended_tier = FS_TIER_RELAY;
		snprintf(out->summary, sizeof(out->summary), "FaberRelay %s:%u unreachable.", relay_host, (unsigned)port_a);
		return 0;
	}
	out->ok = 1;
	out->rtt_ms = rtt_a;
	if (!ok_b)
	{
		out->nat_kind = FS_NAT_CONE_CGNAT;
		out->recommended_tier = FS_TIER_HOLE_PUNCH;
		snprintf(out->summary, sizeof(out->summary), "Mapped %s:%u (%dms) - single-port probe OK.", out->public_ip_a, (unsigned)out->public_port_a, rtt_a);
		return 1;
	}
	if (out->public_port_a != out->public_port_b)
	{
		out->nat_kind = FS_NAT_SYMMETRIC_CGNAT;
		out->recommended_tier = FS_TIER_RELAY;
		snprintf(out->summary, sizeof(out->summary), "Symmetric CGNAT detected (%u vs %u) -> Tier 3 encrypted relay ready.",
			(unsigned)out->public_port_a, (unsigned)out->public_port_b);
	}
	else
	{
		unsigned short lp = ntohs(local_addr.sin_port);
		if (lp == out->public_port_a && strcmp(out->public_ip_a, "127.0.0.1") != 0)
		{
			out->nat_kind = FS_NAT_OPEN;
			out->recommended_tier = FS_TIER_DIRECT;
		}
		else
		{
			out->nat_kind = FS_NAT_CONE_CGNAT;
			out->recommended_tier = FS_TIER_HOLE_PUNCH;
		}
		snprintf(out->summary, sizeof(out->summary), "%s: %s:%u (%dms).",
			fs_nat_kind_name(out->nat_kind), out->public_ip_a, (unsigned)out->public_port_a, rtt_a);
	}
	return 1;
#else
	(void)relay_host; (void)port_a; (void)port_b; (void)timeout_ms;
	if (out) memset(out, 0, sizeof(*out));
	return 0;
#endif
}

size_t fs_tunnel_seal_relay_frame(
	const unsigned char session_id[FS_TUNNEL_SESSION_LEN],
	const unsigned char peer_token[FS_TUNNEL_TOKEN_LEN],
	const unsigned char key[32],
	const unsigned char nonce[24],
	const void *plain,
	size_t plain_len,
	unsigned char *out_buf,
	size_t out_cap)
{
	/* Wire format: 'FTR1'(4) | session_id(16) | peer_token(8) | nonce(24) | mac(16) | cipher(plain_len) */
	size_t total = FS_TUNNEL_RELAY_HDR_LEN + 24 + 16 + plain_len;
	unsigned char ad[FS_TUNNEL_RELAY_HDR_LEN];
	unsigned char *mac_ptr;
	unsigned char *cipher_ptr;

	if (!session_id || !peer_token || !key || !nonce || !out_buf || total > out_cap || total > FS_TUNNEL_MAX_FRAME)
		return 0;
	memcpy(ad, FS_TUNNEL_MAGIC_RELAY, 4);
	memcpy(ad + 4, session_id, FS_TUNNEL_SESSION_LEN);
	memcpy(ad + 4 + FS_TUNNEL_SESSION_LEN, peer_token, FS_TUNNEL_TOKEN_LEN);

	memcpy(out_buf, ad, FS_TUNNEL_RELAY_HDR_LEN);
	memcpy(out_buf + FS_TUNNEL_RELAY_HDR_LEN, nonce, 24);
	mac_ptr = out_buf + FS_TUNNEL_RELAY_HDR_LEN + 24;
	cipher_ptr = mac_ptr + 16;

	crypto_aead_lock(cipher_ptr, mac_ptr, key, nonce, ad, FS_TUNNEL_RELAY_HDR_LEN,
		(const uint8_t *)plain, plain_len);
	return total;
}

int fs_tunnel_open_relay_frame(
	const unsigned char *frame,
	size_t frame_len,
	const unsigned char expected_session[FS_TUNNEL_SESSION_LEN],
	const unsigned char key[32],
	unsigned char *out_peer_token,
	unsigned char *out_plain,
	size_t plain_cap)
{
	size_t overhead = FS_TUNNEL_RELAY_HDR_LEN + 24 + 16;
	size_t cipher_len;
	const unsigned char *nonce_ptr;
	const unsigned char *mac_ptr;
	const unsigned char *cipher_ptr;

	if (!frame || !expected_session || !key || frame_len < overhead)
		return -1;
	if (memcmp(frame, FS_TUNNEL_MAGIC_RELAY, 4) != 0)
		return -1;
	if (memcmp(frame + 4, expected_session, FS_TUNNEL_SESSION_LEN) != 0)
		return -1;
	cipher_len = frame_len - overhead;
	if (cipher_len > plain_cap)
		return -1;

	nonce_ptr = frame + FS_TUNNEL_RELAY_HDR_LEN;
	mac_ptr = nonce_ptr + 24;
	cipher_ptr = mac_ptr + 16;

	if (crypto_aead_unlock(out_plain, mac_ptr, key, nonce_ptr, frame, FS_TUNNEL_RELAY_HDR_LEN,
		cipher_ptr, cipher_len) != 0)
		return -1;

	if (out_peer_token)
		memcpy(out_peer_token, frame + 4 + FS_TUNNEL_SESSION_LEN, FS_TUNNEL_TOKEN_LEN);
	return (int)cipher_len;
}
