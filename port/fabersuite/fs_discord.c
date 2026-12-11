#include "fs_discord.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static void json_esc(const char *src, char *dst, size_t cap)
{
	size_t o = 0;
	if (!dst || cap == 0) return;
	if (!src) { dst[0] = '\0'; return; }
	while (*src && o + 2 < cap)
	{
		unsigned char c = (unsigned char)*src++;
		if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; }
		else if (c >= 32) dst[o++] = (char)c;
	}
	dst[o] = '\0';
}

static int send_ipc_frame(HANDLE pipe, unsigned int opcode, const char *json)
{
	unsigned int len = (unsigned int)strlen(json);
	unsigned char hdr[8];
	DWORD written = 0;
	hdr[0] = (unsigned char)(opcode & 0xFFu);
	hdr[1] = (unsigned char)((opcode >> 8) & 0xFFu);
	hdr[2] = (unsigned char)((opcode >> 16) & 0xFFu);
	hdr[3] = (unsigned char)((opcode >> 24) & 0xFFu);
	hdr[4] = (unsigned char)(len & 0xFFu);
	hdr[5] = (unsigned char)((len >> 8) & 0xFFu);
	hdr[6] = (unsigned char)((len >> 16) & 0xFFu);
	hdr[7] = (unsigned char)((len >> 24) & 0xFFu);
	if (!WriteFile(pipe, hdr, 8, &written, NULL) || written != 8)
		return 0;
	if (len > 0 && (!WriteFile(pipe, json, len, &written, NULL) || written != len))
		return 0;
	return 1;
}

static void drain_ipc_reply(HANDLE pipe)
{
	DWORD avail = 0;
	char buf[512];
	DWORD got = 0;
	Sleep(35);
	while (PeekNamedPipe(pipe, NULL, 0, NULL, &avail, NULL) && avail > 0)
	{
		DWORD want = avail > sizeof(buf) ? (DWORD)sizeof(buf) : avail;
		if (!ReadFile(pipe, buf, want, &got, NULL) || got == 0)
			break;
	}
}

static DWORD WINAPI discord_worker_proc(LPVOID param)
{
	struct fs_discord_ctx *d = (struct fs_discord_ctx *)param;
	HANDLE pipe = INVALID_HANDLE_VALUE;
	int nonce = 1;

	while (!d->stop_flag)
	{
		int want_en, dirty;
		char det[128], st[128];
		int ps, pm;

		EnterCriticalSection((CRITICAL_SECTION *)d->lock);
		want_en = d->enabled;
		dirty = d->dirty;
		snprintf(det, sizeof(det), "%s", d->details);
		snprintf(st, sizeof(st), "%s", d->state_text);
		ps = d->party_size;
		pm = d->party_max;
		if (pipe != INVALID_HANDLE_VALUE && dirty) d->dirty = 0;
		LeaveCriticalSection((CRITICAL_SECTION *)d->lock);

		if (!want_en)
		{
			if (pipe != INVALID_HANDLE_VALUE)
			{
				CloseHandle(pipe);
				pipe = INVALID_HANDLE_VALUE;
				d->connected = 0;
			}
			WaitForSingleObject((HANDLE)d->ev, 1500);
			continue;
		}

		if (pipe == INVALID_HANDLE_VALUE)
		{
			int pi;
			for (pi = 0; pi < 6 && !d->stop_flag; pi++)
			{
				char pname[64];
				snprintf(pname, sizeof(pname), "\\\\.\\pipe\\discord-ipc-%d", pi);
				pipe = CreateFileA(pname, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
				if (pipe != INVALID_HANDLE_VALUE)
				{
					const char *hs = "{\"v\":1,\"client_id\":\"1324501928374650912\"}";
					if (send_ipc_frame(pipe, 0u, hs))
					{
						drain_ipc_reply(pipe);
						d->connected = 1;
						dirty = 1;
					}
					else
					{
						CloseHandle(pipe);
						pipe = INVALID_HANDLE_VALUE;
					}
					break;
				}
			}
		}

		if (pipe != INVALID_HANDLE_VALUE && dirty)
		{
			char edet[256], est[256], party_part[128] = "", payload[1024];
			json_esc(det[0] ? det : "In FaberOnline Hub", edet, sizeof(edet));
			json_esc(st[0] ? st : "Browsing Lobbies & Workshop", est, sizeof(est));
			if (ps > 0 && pm >= ps)
				snprintf(party_part, sizeof(party_part), ",\"party\":{\"id\":\"faberlive\",\"size\":[%d,%d]}", ps, pm);
			snprintf(payload, sizeof(payload),
				"{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu,\"activity\":{\"details\":\"%s\",\"state\":\"%s\"%s}},\"nonce\":\"%d\"}",
				(unsigned long)GetCurrentProcessId(), edet, est, party_part, nonce++);
			if (!send_ipc_frame(pipe, 1u, payload))
			{
				CloseHandle(pipe);
				pipe = INVALID_HANDLE_VALUE;
				d->connected = 0;
			}
			else
			{
				drain_ipc_reply(pipe);
			}
		}

		WaitForSingleObject((HANDLE)d->ev, 2500);
	}

	if (pipe != INVALID_HANDLE_VALUE)
		CloseHandle(pipe);
	d->connected = 0;
	return 0;
}

int fs_discord_init(struct fs_discord_ctx *d, int enabled)
{
	CRITICAL_SECTION *cs;
	if (!d) return 0;
	memset(d, 0, sizeof(*d));
	d->enabled = enabled ? 1 : 0;
	d->dirty = 1;
	cs = (CRITICAL_SECTION *)calloc(1, sizeof(CRITICAL_SECTION));
	if (!cs) return 0;
	InitializeCriticalSection(cs);
	d->lock = cs;
	d->ev = (void *)CreateEventA(NULL, FALSE, FALSE, NULL);
	d->thread = (void *)CreateThread(NULL, 0, discord_worker_proc, d, 0, NULL);
	d->initialized = 1;
	return 1;
}

void fs_discord_shutdown(struct fs_discord_ctx *d)
{
	if (!d || !d->initialized) return;
	InterlockedExchange(&d->stop_flag, 1);
	if (d->ev) SetEvent((HANDLE)d->ev);
	if (d->thread)
	{
		WaitForSingleObject((HANDLE)d->thread, 2500);
		CloseHandle((HANDLE)d->thread);
		d->thread = NULL;
	}
	if (d->ev) { CloseHandle((HANDLE)d->ev); d->ev = NULL; }
	if (d->lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)d->lock);
		free(d->lock);
		d->lock = NULL;
	}
	d->initialized = 0;
}

void fs_discord_set_enabled(struct fs_discord_ctx *d, int enabled)
{
	if (!d || !d->initialized || !d->lock) return;
	EnterCriticalSection((CRITICAL_SECTION *)d->lock);
	d->enabled = enabled ? 1 : 0;
	d->dirty = 1;
	LeaveCriticalSection((CRITICAL_SECTION *)d->lock);
	if (d->ev) SetEvent((HANDLE)d->ev);
}

void fs_discord_set_activity(struct fs_discord_ctx *d, const char *details, const char *state_text, int party_size, int party_max)
{
	const char *nd = details ? details : "";
	const char *ns = state_text ? state_text : "";
	if (!d || !d->initialized || !d->lock) return;
	EnterCriticalSection((CRITICAL_SECTION *)d->lock);
	if (strcmp(d->details, nd) != 0 || strcmp(d->state_text, ns) != 0 ||
		d->party_size != party_size || d->party_max != party_max)
	{
		snprintf(d->details, sizeof(d->details), "%s", nd);
		snprintf(d->state_text, sizeof(d->state_text), "%s", ns);
		d->party_size = party_size;
		d->party_max = party_max;
		d->dirty = 1;
	}
	LeaveCriticalSection((CRITICAL_SECTION *)d->lock);
	if (d->ev && d->dirty) SetEvent((HANDLE)d->ev);
}
#else
int fs_discord_init(struct fs_discord_ctx *d, int enabled) { (void)d; (void)enabled; return 0; }
void fs_discord_shutdown(struct fs_discord_ctx *d) { (void)d; }
void fs_discord_set_enabled(struct fs_discord_ctx *d, int enabled) { (void)d; (void)enabled; }
void fs_discord_set_activity(struct fs_discord_ctx *d, const char *details, const char *state_text, int party_size, int party_max)
{
	(void)d; (void)details; (void)state_text; (void)party_size; (void)party_max;
}
#endif
