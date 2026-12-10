#include "fs_custom_games.h"
#include "fs_art.h"
#include "tomlc17.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static const char *const k_preset_names[FS_CUSTOM_PRESET_COUNT] = {
	"Forerunner", "Fantasy", "Modern City", "Castle", "Landscape", "Space"
};

static const char *const k_preset_files[FS_CUSTOM_PRESET_COUNT] = {
	"presets\\preset_forerunner.jpg",
	"presets\\preset_fantasy.jpg",
	"presets\\preset_modern_city.jpg",
	"presets\\preset_castle.jpg",
	"presets\\preset_landscape.jpg",
	"presets\\preset_space.jpg"
};

const char *fs_custom_preset_name(int preset_id)
{
	if (preset_id < 0 || preset_id >= FS_CUSTOM_PRESET_COUNT) preset_id = 0;
	return k_preset_names[preset_id];
}

const char *fs_custom_preset_file(int preset_id)
{
	if (preset_id < 0 || preset_id >= FS_CUSTOM_PRESET_COUNT) preset_id = 0;
	return k_preset_files[preset_id];
}

static int cg_hex(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
	if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
	return -1;
}

void fs_custom_parse_solid_rgb(const char *hex, unsigned char *r, unsigned char *g, unsigned char *b)
{
	const char *s = hex;
	int i, d[6];
	*r = 28; *g = 76; *b = 142;
	if (!s || !s[0]) return;
	if (s[0] == '#') s++;
	if (strlen(s) < 6) return;
	for (i = 0; i < 6; i++)
	{
		d[i] = cg_hex(s[i]);
		if (d[i] < 0) return;
	}
	*r = (unsigned char)((d[0] << 4) | d[1]);
	*g = (unsigned char)((d[2] << 4) | d[3]);
	*b = (unsigned char)((d[4] << 4) | d[5]);
}

void fs_custom_games_init(struct fs_custom_games_mgr *mgr, SDL_Renderer *renderer, const char *suite_root)
{
	if (!mgr) return;
	memset(mgr, 0, sizeof(*mgr));
	mgr->renderer = renderer;
	snprintf(mgr->toml_path, sizeof(mgr->toml_path), "%s\\Suite\\FaberLive_data\\custom_games.toml",
		(suite_root && suite_root[0]) ? suite_root : ".");
	fs_custom_games_load(mgr);
}

void fs_custom_games_shutdown(struct fs_custom_games_mgr *mgr)
{
	int i;
	if (!mgr) return;
	for (i = 0; i < FS_MAX_CUSTOM_GAMES; i++)
	{
		if (mgr->custom_tex[i])
			SDL_DestroyTexture(mgr->custom_tex[i]);
		mgr->custom_tex[i] = NULL;
	}
	mgr->count = 0;
}

static void tbl_str(toml_datum_t tbl, const char *key, char *out, size_t cap)
{
	toml_datum_t d = toml_get(tbl, key);
	if (d.type == TOML_STRING && d.u.s)
		snprintf(out, cap, "%s", d.u.s);
}

static void tbl_int(toml_datum_t tbl, const char *key, int *out)
{
	toml_datum_t d = toml_get(tbl, key);
	if (d.type == TOML_INT64) *out = (int)d.u.int64;
}

int fs_custom_games_load(struct fs_custom_games_mgr *mgr)
{
	FILE *f;
	long sz;
	char *buf;
	toml_result_t res;
	toml_datum_t arr;
	int i;

	if (!mgr) return 0;
	for (i = 0; i < FS_MAX_CUSTOM_GAMES; i++)
	{
		if (mgr->custom_tex[i]) SDL_DestroyTexture(mgr->custom_tex[i]);
		mgr->custom_tex[i] = NULL;
	}
	mgr->count = 0;

	f = fopen(mgr->toml_path, "rb");
	if (!f) return 0;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (sz <= 0 || sz > 512 * 1024L) { fclose(f); return 0; }
	buf = (char *)malloc((size_t)sz + 1u);
	if (!buf) { fclose(f); return 0; }
	if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return 0; }
	fclose(f);
	buf[sz] = '\0';

	res = toml_parse(buf, (int)sz);
	free(buf);
	if (!res.ok) { toml_free(res); return 0; }

	arr = toml_seek(res.toptab, "games");
	if (arr.type == TOML_ARRAY)
	{
		for (i = 0; i < arr.u.arr.size && mgr->count < FS_MAX_CUSTOM_GAMES; i++)
		{
			toml_datum_t item = arr.u.arr.elem[i];
			struct fs_custom_game cg;
			char mode[32] = "";
			if (item.type != TOML_TABLE) continue;
			memset(&cg, 0, sizeof(cg));
			snprintf(cg.solid_color, sizeof(cg.solid_color), "#1C4C8E");
			tbl_str(item, "id", cg.id, sizeof(cg.id));
			tbl_str(item, "name", cg.name, sizeof(cg.name));
			tbl_str(item, "description", cg.description, sizeof(cg.description));
			tbl_str(item, "exe_path", cg.exe_path, sizeof(cg.exe_path));
			tbl_str(item, "working_dir", cg.working_dir, sizeof(cg.working_dir));
			tbl_str(item, "launch_args", cg.launch_args, sizeof(cg.launch_args));
			tbl_str(item, "artwork_mode", mode, sizeof(mode));
			tbl_str(item, "artwork_path", cg.artwork_path, sizeof(cg.artwork_path));
			tbl_int(item, "preset_id", &cg.preset_id);
			tbl_str(item, "solid_color", cg.solid_color, sizeof(cg.solid_color));
			if (cg.preset_id < 0 || cg.preset_id >= FS_CUSTOM_PRESET_COUNT) cg.preset_id = 0;
			if (_stricmp(mode, "custom_image") == 0) cg.artwork_mode = FS_CUSTOM_ART_IMAGE;
			else if (_stricmp(mode, "solid_color") == 0) cg.artwork_mode = FS_CUSTOM_ART_SOLID;
			else cg.artwork_mode = FS_CUSTOM_ART_PRESET;
			if (!cg.name[0] || !cg.exe_path[0]) continue;
			if (!cg.id[0]) snprintf(cg.id, sizeof(cg.id), "custom_%d", mgr->count + 1);
			mgr->items[mgr->count++] = cg;
		}
	}

	toml_free(res);
	return 1;
}

static void write_toml_escaped(FILE *f, const char *key, const char *val)
{
	const char *p = val ? val : "";
	fprintf(f, "%s = \"", key);
	while (*p)
	{
		unsigned char c = (unsigned char)*p++;
		if (c == '\\') fputs("\\\\", f);
		else if (c == '"') fputs("\\\"", f);
		else if (c == '\r' || c == '\n') fputc(' ', f);
		else fputc((int)c, f);
	}
	fputs("\"\n", f);
}

int fs_custom_games_save(const struct fs_custom_games_mgr *mgr)
{
	char tmp[640], dir[600], *sl;
	FILE *f;
	int i;

	if (!mgr || !mgr->toml_path[0]) return 0;
	snprintf(dir, sizeof(dir), "%s", mgr->toml_path);
	sl = strrchr(dir, '\\');
	if (!sl) sl = strrchr(dir, '/');
	if (sl)
	{
		*sl = '\0';
#ifdef _WIN32
		CreateDirectoryA(dir, NULL);
#endif
	}

	snprintf(tmp, sizeof(tmp), "%s.tmp", mgr->toml_path);
	f = fopen(tmp, "wb");
	if (!f) return 0;
	fprintf(f, "# FaberSuite Custom External Game Shortcuts (Pure Overlay Mode)\n\n");
	for (i = 0; i < mgr->count; i++)
	{
		const struct fs_custom_game *cg = &mgr->items[i];
		const char *mstr = (cg->artwork_mode == FS_CUSTOM_ART_IMAGE) ? "custom_image"
			: (cg->artwork_mode == FS_CUSTOM_ART_SOLID ? "solid_color" : "preset");
		fprintf(f, "[[games]]\n");
		write_toml_escaped(f, "id", cg->id);
		write_toml_escaped(f, "name", cg->name);
		write_toml_escaped(f, "description", cg->description);
		write_toml_escaped(f, "exe_path", cg->exe_path);
		write_toml_escaped(f, "working_dir", cg->working_dir);
		write_toml_escaped(f, "launch_args", cg->launch_args);
		write_toml_escaped(f, "artwork_mode", mstr);
		write_toml_escaped(f, "artwork_path", cg->artwork_path);
		fprintf(f, "preset_id = %d\n", cg->preset_id);
		write_toml_escaped(f, "solid_color", cg->solid_color);
		fputc('\n', f);
	}
	fflush(f);
	fclose(f);
#ifdef _WIN32
	if (MoveFileExA(tmp, mgr->toml_path, MOVEFILE_REPLACE_EXISTING))
		return 1;
#endif
	remove(mgr->toml_path);
	return (rename(tmp, mgr->toml_path) == 0) ? 1 : 0;
}

static void derive_default_workdir(const char *exe_path, char *out, size_t cap)
{
	const char *s1 = strrchr(exe_path, '\\');
	const char *s2 = strrchr(exe_path, '/');
	const char *sl = (s1 && (!s2 || s1 > s2)) ? s1 : s2;
	if (sl && sl > exe_path)
	{
		size_t n = (size_t)(sl - exe_path);
		if (n >= cap) n = cap - 1;
		memcpy(out, exe_path, n);
		out[n] = '\0';
	}
	else
	{
		out[0] = '\0';
	}
}

int fs_custom_games_add_or_update(struct fs_custom_games_mgr *mgr, int edit_idx, const struct fs_custom_game *entry)
{
	struct fs_custom_game clean;
	int slot;

	if (!mgr || !entry || !entry->name[0] || !entry->exe_path[0])
		return -1;
	clean = *entry;
	if (!clean.working_dir[0])
		derive_default_workdir(clean.exe_path, clean.working_dir, sizeof(clean.working_dir));
	if (clean.preset_id < 0 || clean.preset_id >= FS_CUSTOM_PRESET_COUNT) clean.preset_id = 0;
	if (!clean.solid_color[0]) snprintf(clean.solid_color, sizeof(clean.solid_color), "#1C4C8E");

	if (edit_idx >= 0 && edit_idx < mgr->count)
	{
		slot = edit_idx;
		if (!clean.id[0]) snprintf(clean.id, sizeof(clean.id), "%s", mgr->items[slot].id);
	}
	else
	{
		if (mgr->count >= FS_MAX_CUSTOM_GAMES) return -1;
		slot = mgr->count++;
		if (!clean.id[0])
		{
#ifdef _WIN32
			snprintf(clean.id, sizeof(clean.id), "cg_%lu_%d", (unsigned long)GetTickCount(), slot + 1);
#else
			snprintf(clean.id, sizeof(clean.id), "cg_%d", slot + 1);
#endif
		}
	}
	if (mgr->custom_tex[slot])
	{
		SDL_DestroyTexture(mgr->custom_tex[slot]);
		mgr->custom_tex[slot] = NULL;
	}
	mgr->items[slot] = clean;
	fs_custom_games_save(mgr);
	return slot;
}

int fs_custom_games_remove(struct fs_custom_games_mgr *mgr, int index)
{
	int i;
	if (!mgr || index < 0 || index >= mgr->count) return 0;
	if (mgr->custom_tex[index])
	{
		SDL_DestroyTexture(mgr->custom_tex[index]);
		mgr->custom_tex[index] = NULL;
	}
	for (i = index; i + 1 < mgr->count; i++)
	{
		mgr->items[i] = mgr->items[i + 1];
		mgr->custom_tex[i] = mgr->custom_tex[i + 1];
	}
	mgr->count--;
	mgr->custom_tex[mgr->count] = NULL;
	fs_custom_games_save(mgr);
	return 1;
}

SDL_Texture *fs_custom_games_get_image_tex(struct fs_custom_games_mgr *mgr, int index)
{
	int w = 0, h = 0;
	unsigned char *rgba;
	SDL_Texture *tex;
	if (!mgr || !mgr->renderer || index < 0 || index >= mgr->count)
		return NULL;
	if (mgr->items[index].artwork_mode != FS_CUSTOM_ART_IMAGE || !mgr->items[index].artwork_path[0])
		return NULL;
	if (mgr->custom_tex[index])
		return mgr->custom_tex[index];

	rgba = fs_art_load_image_rgba(mgr->items[index].artwork_path, &w, &h);
	if (!rgba || w <= 0 || h <= 0)
	{
		free(rgba);
		return NULL;
	}
	tex = SDL_CreateTexture(mgr->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, rgba, w * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
		mgr->custom_tex[index] = tex;
	}
	free(rgba);
	return tex;
}
