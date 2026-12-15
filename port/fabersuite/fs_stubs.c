/*
FS_STUBS.C

Minimal platform, pthread, and config shims so FaberSuite.exe can link
xiso.c, spv3_extractor.c, and win32_files.c cleanly without the game engine.
*/

#include "posix.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static char s_spv3_path[600] = "";
static pthread_mutex_t s_spv3_cfg_lock = { NULL };

FILE *platform_fopen64(const char *host_path, const char *mode)
{
	return fopen(host_path, mode);
}

int platform_stream_seek64(FILE *stream, unsigned long long offset, int whence)
{
	if (!stream) return 0;
#ifdef _WIN32
	return _fseeki64(stream, (long long)offset, whence) == 0;
#else
	return fseek(stream, (long)offset, whence) == 0;
#endif
}

int platform_stream_size64(FILE *stream, unsigned long long *out_size)
{
	long long end_pos;
	if (!stream || !out_size) return 0;
#ifdef _WIN32
	if (_fseeki64(stream, 0, SEEK_END) != 0 || (end_pos = _ftelli64(stream)) < 0 ||
		_fseeki64(stream, 0, SEEK_SET) != 0)
		return 0;
	*out_size = (unsigned long long)end_pos;
	return 1;
#else
	if (fseek(stream, 0, SEEK_END) != 0 || (end_pos = ftell(stream)) < 0 ||
		fseek(stream, 0, SEEK_SET) != 0)
		return 0;
	*out_size = (unsigned long long)end_pos;
	return 1;
#endif
}

void platform_log(const char *format, ...)
{
	char buf[1024];
	va_list ap;
	if (!format) return;
	va_start(ap, format);
	vsnprintf(buf, sizeof(buf), format, ap);
	va_end(ap);
#ifdef _WIN32
	OutputDebugStringA(buf);
	OutputDebugStringA("\n");
#endif
	fprintf(stderr, "%s\n", buf);
}

const char *platform_data_root(void)
{
	const char *maps_env = getenv("HALO_DATA_ROOT");
	return (maps_env && maps_env[0]) ? maps_env : "GAME MAPS";
}

void platform_translate_path(const char *xbox_path, char *host_path, size_t size)
{
	const char *maps_env = getenv("HALO_DATA_ROOT");
	const char *base = (maps_env && maps_env[0]) ? maps_env : "GAME MAPS";
	if (!host_path || size == 0) return;
	if (!xbox_path) { host_path[0] = '\0'; return; }
	if ((xbox_path[0] == 'd' || xbox_path[0] == 'D') && xbox_path[1] == ':')
	{
		const char *rest = xbox_path + 2;
		while (*rest == '\\' || *rest == '/') rest++;
		snprintf(host_path, size, "%s\\%s", base, rest);
		return;
	}
	snprintf(host_path, size, "%s", xbox_path);
}

const char *config_string(const char *name)
{
	static char s_spv3_ret[600];
	if (name && (strcmp(name, "paths.spv34") == 0 || strcmp(name, "paths.spv3") == 0))
	{
		pthread_mutex_lock(&s_spv3_cfg_lock);
		snprintf(s_spv3_ret, sizeof(s_spv3_ret), "%s", s_spv3_path);
		pthread_mutex_unlock(&s_spv3_cfg_lock);
		return s_spv3_ret;
	}
	return "";
}

int config_write(const char *name, const char *value)
{
	if (name && (strcmp(name, "paths.spv34") == 0 || strcmp(name, "paths.spv3") == 0))
	{
		pthread_mutex_lock(&s_spv3_cfg_lock);
		snprintf(s_spv3_path, sizeof(s_spv3_path), "%s", value ? value : "");
		pthread_mutex_unlock(&s_spv3_cfg_lock);
		return 1;
	}
	return 0;
}

#ifdef _WIN32
struct fs_thread_wrap
{
	void *(*start)(void *);
	void *arg;
};

static DWORD WINAPI fs_thread_trampoline(LPVOID param)
{
	struct fs_thread_wrap w = *(struct fs_thread_wrap *)param;
	free(param);
	w.start(w.arg);
	return 0;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attributes, void *(*start)(void *), void *argument)
{
	struct fs_thread_wrap *w = (struct fs_thread_wrap *)malloc(sizeof(*w));
	HANDLE h;
	DWORD tid = 0;
	(void)attributes;
	if (!w || !start) { free(w); return 1; }
	w->start = start;
	w->arg = argument;
	h = CreateThread(NULL, 0, fs_thread_trampoline, w, 0, &tid);
	if (!h) { free(w); return 1; }
	if (thread) *thread = (pthread_t)h;
	else CloseHandle(h);
	return 0;
}

int pthread_detach(pthread_t thread)
{
	if (thread) CloseHandle((HANDLE)thread);
	return 0;
}

static void ensure_cs(pthread_mutex_t *mutex)
{
	if (!mutex->section)
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)malloc(sizeof(CRITICAL_SECTION));
		if (cs)
		{
			InitializeCriticalSection(cs);
			if (InterlockedCompareExchangePointer(&mutex->section, cs, NULL) != NULL)
			{
				DeleteCriticalSection(cs);
				free(cs);
			}
		}
	}
}

int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attributes)
{
	(void)attributes;
	if (!mutex) return 1;
	mutex->section = NULL;
	ensure_cs(mutex);
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex)
{
	if (mutex)
	{
		void *sec = InterlockedExchangePointer(&mutex->section, NULL);
		if (sec)
		{
			DeleteCriticalSection((CRITICAL_SECTION *)sec);
			free(sec);
		}
	}
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
	if (!mutex) return 1;
	ensure_cs(mutex);
	if (mutex->section) EnterCriticalSection((CRITICAL_SECTION *)mutex->section);
	return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
	if (!mutex) return 1;
	if (mutex->section) LeaveCriticalSection((CRITICAL_SECTION *)mutex->section);
	return 0;
}
#endif
