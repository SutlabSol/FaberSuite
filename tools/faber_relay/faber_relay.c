/*
 * FaberRelay — Stateless Dual-Port STUN-lite & Encrypted "FTR1" UDP Relay (v5.8.0)
 *
 * Solves CGNAT / Symmetric NAT for FaberH2, FaberH3, FaberODST, FaberHR, and FaberCE
 * without inspecting encrypted payloads.
 *
 * Usage:
 *   FaberRelay.exe [--port-a 47800] [--port-b 47801] [--max-seconds 0]
 *
 * Build (Windows clang):
 *   clang -O2 -Wall -Wextra -target x86_64-pc-windows-msvc faber_relay.c -lws2_32 -o FaberRelay.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET relay_sock_t;
#define RELAY_INVALID_SOCK INVALID_SOCKET
#define relay_close(s) closesocket(s)
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int relay_sock_t;
#define RELAY_INVALID_SOCK (-1)
#define relay_close(s) close(s)
#endif

#define MAGIC_STUN_REQ "FTSQ"
#define MAGIC_STUN_RSP "FTSR"
#define MAGIC_RELAY    "FTR1"
#define MAGIC_H3RL     "H3RL"
#define H3RL_VERSION   1
#define H3RL_REGISTER       1
#define H3RL_REGISTER_ACK   2
#define H3RL_PUNCH_REQUEST  3
#define H3RL_PUNCH_PEER     4
#define H3RL_DATA           7
#define SESSION_LEN    16
#define TOKEN_LEN      8
#define RELAY_HDR_LEN  (4 + SESSION_LEN + TOKEN_LEN)
#define MAX_PEERS      256
#define PEER_TTL_SEC   120

struct relay_peer
{
	int used;
	unsigned char session_id[SESSION_LEN];
	unsigned char peer_token[TOKEN_LEN];
	struct sockaddr_in addr;
	time_t last_seen;
};

struct h3rl_peer
{
	int used;
	unsigned char mac[6];
	unsigned char xuid[8];
	struct sockaddr_in addr;
	time_t last_seen;
};

static struct relay_peer g_peers[MAX_PEERS];
static struct h3rl_peer g_h3rl_peers[MAX_PEERS];

static void h3rl_put_u16(unsigned char *p, unsigned short v)
{
	p[0] = (unsigned char)((v >> 8) & 0xFF);
	p[1] = (unsigned char)(v & 0xFF);
}

static void h3rl_put_u32(unsigned char *p, unsigned int v)
{
	p[0] = (unsigned char)((v >> 24) & 0xFF);
	p[1] = (unsigned char)((v >> 16) & 0xFF);
	p[2] = (unsigned char)((v >> 8) & 0xFF);
	p[3] = (unsigned char)(v & 0xFF);
}

static void h3rl_send_punch_peer(relay_sock_t sock, const struct sockaddr_in *dst,
	const unsigned char peer_mac[6], const struct sockaddr_in *peer_addr)
{
	unsigned char pkt[18];
	unsigned int ip_host = ntohl(peer_addr->sin_addr.s_addr);
	unsigned short port_host = ntohs(peer_addr->sin_port);
	memcpy(pkt, MAGIC_H3RL, 4);
	pkt[4] = H3RL_VERSION;
	pkt[5] = H3RL_PUNCH_PEER;
	memcpy(pkt + 6, peer_mac, 6);
	h3rl_put_u32(pkt + 12, ip_host);
	h3rl_put_u16(pkt + 16, port_host);
	sendto(sock, (const char *)pkt, (int)sizeof(pkt), 0, (const struct sockaddr *)dst, (int)sizeof(*dst));
}

static void handle_h3rl_packet(relay_sock_t sock, const unsigned char *buf, int len,
	const struct sockaddr_in *from, time_t now)
{
	int i, found = -1, free_slot = -1, oldest_slot = 0;
	const unsigned char *mac;
	unsigned char type;

	if (len < 12 || buf[4] != H3RL_VERSION)
		return;
	type = buf[5];
	mac = buf + 6;

	/* Evict stale entries and locate sender by 6-byte MAC */
	for (i = 0; i < MAX_PEERS; i++)
	{
		if (!g_h3rl_peers[i].used || (now - g_h3rl_peers[i].last_seen) > PEER_TTL_SEC)
		{
			g_h3rl_peers[i].used = 0;
			if (free_slot < 0) free_slot = i;
			continue;
		}
		if (g_h3rl_peers[i].last_seen < g_h3rl_peers[oldest_slot].last_seen)
			oldest_slot = i;
		if (memcmp(g_h3rl_peers[i].mac, mac, 6) == 0)
			found = i;
	}

	if (type == H3RL_REGISTER && len >= 30)
	{
		unsigned char ack[20];
		unsigned int ip_host = ntohl(from->sin_addr.s_addr);
		unsigned short port_host = ntohs(from->sin_port);
		if (found < 0)
		{
			found = (free_slot >= 0) ? free_slot : oldest_slot;
			g_h3rl_peers[found].used = 1;
			memcpy(g_h3rl_peers[found].mac, mac, 6);
		}
		memcpy(g_h3rl_peers[found].xuid, buf + 12, 8);
		g_h3rl_peers[found].addr = *from;
		g_h3rl_peers[found].last_seen = now;

		memcpy(ack, MAGIC_H3RL, 4);
		ack[4] = H3RL_VERSION;
		ack[5] = H3RL_REGISTER_ACK;
		h3rl_put_u32(ack + 6, ip_host);
		h3rl_put_u16(ack + 10, port_host);
		memcpy(ack + 12, buf + 20, 8);
		sendto(sock, (const char *)ack, (int)sizeof(ack), 0, (const struct sockaddr *)from, (int)sizeof(*from));
		return;
	}

	if (type == H3RL_PUNCH_REQUEST && len >= 18)
	{
		const unsigned char *dst_mac = buf + 12;
		int dst_idx = -1;
		for (i = 0; i < MAX_PEERS; i++)
		{
			if (g_h3rl_peers[i].used && memcmp(g_h3rl_peers[i].mac, dst_mac, 6) == 0)
			{
				dst_idx = i;
				break;
			}
		}
		if (found >= 0)
		{
			g_h3rl_peers[found].addr = *from;
			g_h3rl_peers[found].last_seen = now;
		}
		if (dst_idx >= 0)
		{
			h3rl_send_punch_peer(sock, from, dst_mac, &g_h3rl_peers[dst_idx].addr);
			h3rl_send_punch_peer(sock, &g_h3rl_peers[dst_idx].addr, mac, from);
		}
		return;
	}

	if (type == H3RL_DATA && len > 18)
	{
		const unsigned char *dst_mac = buf + 12;
		if (found >= 0)
		{
			g_h3rl_peers[found].addr = *from;
			g_h3rl_peers[found].last_seen = now;
		}
		for (i = 0; i < MAX_PEERS; i++)
		{
			if (g_h3rl_peers[i].used && memcmp(g_h3rl_peers[i].mac, dst_mac, 6) == 0)
			{
				sendto(sock, (const char *)buf, len, 0,
					(const struct sockaddr *)&g_h3rl_peers[i].addr, (int)sizeof(g_h3rl_peers[i].addr));
				break;
			}
		}
	}
}

static relay_sock_t bind_udp(unsigned short port, unsigned short *out_port)
{
	relay_sock_t s;
	struct sockaddr_in sa;
#ifdef _WIN32
	int slen = (int)sizeof(sa);
#else
	socklen_t slen = sizeof(sa);
#endif

	s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (s == RELAY_INVALID_SOCK)
		return RELAY_INVALID_SOCK;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = INADDR_ANY;
	sa.sin_port = htons(port);
	if (bind(s, (struct sockaddr *)&sa, sizeof(sa)) != 0)
	{
		relay_close(s);
		return RELAY_INVALID_SOCK;
	}
	if (out_port && getsockname(s, (struct sockaddr *)&sa, &slen) == 0)
		*out_port = ntohs(sa.sin_port);
	return s;
}

static void handle_packet(relay_sock_t sock, const unsigned char *buf, int len, const struct sockaddr_in *from)
{
	time_t now = time(NULL);
	int i, free_slot = -1, oldest_slot = 0;

	/* Tier 2 helper: STUN-lite reflexive endpoint echo */
	if (len >= 8 && memcmp(buf, MAGIC_STUN_REQ, 4) == 0)
	{
		unsigned char rsp[14];
		unsigned long ip = from->sin_addr.s_addr;
		unsigned short port = ntohs(from->sin_port);
		memcpy(rsp, MAGIC_STUN_RSP, 4);
		memcpy(rsp + 4, buf + 4, 4);
		memcpy(rsp + 8, &ip, 4);
		rsp[12] = (unsigned char)((port >> 8) & 0xFF);
		rsp[13] = (unsigned char)(port & 0xFF);
		sendto(sock, (const char *)rsp, (int)sizeof(rsp), 0, (const struct sockaddr *)from, (int)sizeof(*from));
		return;
	}

	/* Halo 3 / ODST native H3RL UDP hole-punch + relay forwarding */
	if (len >= 12 && memcmp(buf, MAGIC_H3RL, 4) == 0)
	{
		handle_h3rl_packet(sock, buf, len, from, now);
		return;
	}

	/* Tier 3: Stateless FTR1 encrypted packet forwarding */
	if (len >= RELAY_HDR_LEN && memcmp(buf, MAGIC_RELAY, 4) == 0)
	{
		const unsigned char *sid = buf + 4;
		const unsigned char *tok = buf + 4 + SESSION_LEN;
		int found = -1;

		for (i = 0; i < MAX_PEERS; i++)
		{
			if (!g_peers[i].used || (now - g_peers[i].last_seen) > PEER_TTL_SEC)
			{
				g_peers[i].used = 0;
				if (free_slot < 0) free_slot = i;
				continue;
			}
			if (g_peers[i].last_seen < g_peers[oldest_slot].last_seen)
				oldest_slot = i;
			if (memcmp(g_peers[i].session_id, sid, SESSION_LEN) == 0 &&
				memcmp(g_peers[i].peer_token, tok, TOKEN_LEN) == 0)
			{
				found = i;
			}
		}
		if (found < 0)
		{
			found = (free_slot >= 0) ? free_slot : oldest_slot;
			g_peers[found].used = 1;
			memcpy(g_peers[found].session_id, sid, SESSION_LEN);
			memcpy(g_peers[found].peer_token, tok, TOKEN_LEN);
		}
		g_peers[found].addr = *from;
		g_peers[found].last_seen = now;

		/* Forward opaque encrypted datagram to all other peers in the same session */
		for (i = 0; i < MAX_PEERS; i++)
		{
			if (!g_peers[i].used || i == found)
				continue;
			if (memcmp(g_peers[i].session_id, sid, SESSION_LEN) == 0)
			{
				sendto(sock, (const char *)buf, len, 0,
					(const struct sockaddr *)&g_peers[i].addr, (int)sizeof(g_peers[i].addr));
			}
		}
	}
}

int main(int argc, char **argv)
{
	unsigned short req_a = 47800, req_b = 47801;
	unsigned short bound_a = 0, bound_b = 0;
	int max_seconds = 0;
	time_t start_time;
	relay_sock_t sa, sb;
	unsigned char buf[2048];
	int i;
#ifdef _WIN32
	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
		return 1;
#endif

	for (i = 1; i + 1 < argc; i++)
	{
		if (strcmp(argv[i], "--port-a") == 0) req_a = (unsigned short)atoi(argv[++i]);
		else if (strcmp(argv[i], "--port-b") == 0) req_b = (unsigned short)atoi(argv[++i]);
		else if (strcmp(argv[i], "--max-seconds") == 0) max_seconds = atoi(argv[++i]);
	}

	sa = bind_udp(req_a, &bound_a);
	sb = bind_udp(req_b, &bound_b);
	if (sa == RELAY_INVALID_SOCK || sb == RELAY_INVALID_SOCK)
	{
		fprintf(stderr, "FaberRelay failed to bind UDP ports %u/%u\n", (unsigned)req_a, (unsigned)req_b);
		if (sa != RELAY_INVALID_SOCK) relay_close(sa);
		if (sb != RELAY_INVALID_SOCK) relay_close(sb);
#ifdef _WIN32
		WSACleanup();
#endif
		return 2;
	}
	printf("FABER_RELAY_READY port_a=%u port_b=%u\n", (unsigned)bound_a, (unsigned)bound_b);
	fflush(stdout);

	start_time = time(NULL);
	for (;;)
	{
		fd_set rfds;
		struct timeval tv;
		int maxfd = (int)(sa > sb ? sa : sb);
		int r;

		if (max_seconds > 0 && (time(NULL) - start_time) >= max_seconds)
			break;

		FD_ZERO(&rfds);
		FD_SET(sa, &rfds);
		FD_SET(sb, &rfds);
		tv.tv_sec = 0;
		tv.tv_usec = 250000;
		r = select(maxfd + 1, &rfds, NULL, NULL, &tv);
		if (r <= 0)
			continue;

		if (FD_ISSET(sa, &rfds))
		{
			struct sockaddr_in from;
#ifdef _WIN32
			int fl = (int)sizeof(from);
#else
			socklen_t fl = sizeof(from);
#endif
			int n = (int)recvfrom(sa, (char *)buf, (int)sizeof(buf), 0, (struct sockaddr *)&from, &fl);
			if (n > 0) handle_packet(sa, buf, n, &from);
		}
		if (FD_ISSET(sb, &rfds))
		{
			struct sockaddr_in from;
#ifdef _WIN32
			int fl = (int)sizeof(from);
#else
			socklen_t fl = sizeof(from);
#endif
			int n = (int)recvfrom(sb, (char *)buf, (int)sizeof(buf), 0, (struct sockaddr *)&from, &fl);
			if (n > 0) handle_packet(sb, buf, n, &from);
		}
	}

	relay_close(sa);
	relay_close(sb);
#ifdef _WIN32
	WSACleanup();
#endif
	return 0;
}
