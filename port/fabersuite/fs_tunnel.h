#ifndef FS_TUNNEL_H
#define FS_TUNNEL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * FaberTunnel — Day-1 CGNAT 3-Tier UDP Transport (v5.8.0)
 *
 * Tier 1: Direct / LAN UDP
 * Tier 2: Simultaneous UDP Hole Punching (standard / cone CGNAT, $0 relay BW)
 * Tier 3: Stateless Encrypted UDP Relay ("FTR1" header, symmetric CGNAT fallback)
 */

#define FS_TUNNEL_MAGIC_STUN_REQ  "FTSQ"
#define FS_TUNNEL_MAGIC_STUN_RSP  "FTSR"
#define FS_TUNNEL_MAGIC_RELAY     "FTR1"
#define FS_TUNNEL_MAGIC_PUNCH     "FTPN"
#define FS_TUNNEL_SESSION_LEN     16
#define FS_TUNNEL_TOKEN_LEN       8
#define FS_TUNNEL_RELAY_HDR_LEN   (4 + FS_TUNNEL_SESSION_LEN + FS_TUNNEL_TOKEN_LEN)
#define FS_TUNNEL_MAX_FRAME       1400

enum fs_nat_kind
{
	FS_NAT_UNKNOWN = 0,
	FS_NAT_OPEN = 1,
	FS_NAT_CONE_CGNAT = 2,
	FS_NAT_SYMMETRIC_CGNAT = 3,
	FS_NAT_UNREACHABLE = 4
};

enum fs_tunnel_tier
{
	FS_TIER_DIRECT = 1,
	FS_TIER_HOLE_PUNCH = 2,
	FS_TIER_RELAY = 3
};

struct fs_nat_diag
{
	int ok;
	int nat_kind;              /* enum fs_nat_kind */
	int recommended_tier;      /* enum fs_tunnel_tier */
	char public_ip_a[64];
	unsigned short public_port_a;
	char public_ip_b[64];
	unsigned short public_port_b;
	int rtt_ms;
	char summary[160];
};

const char *fs_nat_kind_name(int nat_kind);

/* Dual-port STUN-lite probe against a FaberRelay server.
 * Compares reflexive external port seen by port_a vs port_b to detect
 * Symmetric CGNAT (where pure UDP hole punching fails and Tier 3 relay is used). */
int fs_tunnel_probe_nat(
	const char *relay_host,
	unsigned short port_a,
	unsigned short port_b,
	int timeout_ms,
	struct fs_nat_diag *out);

/* Parse "host:port" (defaults to port 47800 if omitted) */
int fs_tunnel_parse_addr(const char *addr, char *out_host, size_t host_cap, unsigned short *out_port);

/* Encrypt + frame a payload into an FTR1 relay packet (Monocypher XChaCha20-Poly1305).
 * Returns total packet bytes written, or 0 on error. */
size_t fs_tunnel_seal_relay_frame(
	const unsigned char session_id[FS_TUNNEL_SESSION_LEN],
	const unsigned char peer_token[FS_TUNNEL_TOKEN_LEN],
	const unsigned char key[32],
	const unsigned char nonce[24],
	const void *plain,
	size_t plain_len,
	unsigned char *out_buf,
	size_t out_cap);

/* Verify + decrypt an FTR1 relay packet.
 * Returns plaintext length, or -1 on auth/format failure. */
int fs_tunnel_open_relay_frame(
	const unsigned char *frame,
	size_t frame_len,
	const unsigned char expected_session[FS_TUNNEL_SESSION_LEN],
	const unsigned char key[32],
	unsigned char *out_peer_token,
	unsigned char *out_plain,
	size_t plain_cap);

#ifdef __cplusplus
}
#endif

#endif /* FS_TUNNEL_H */
