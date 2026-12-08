#include "fs_config.h"
#include "tomlc17.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

void fs_config_set_defaults(struct fs_config *cfg)
{
	if (!cfg)
		return;
	memset(cfg, 0, sizeof(*cfg));
	cfg->layout = FS_LAYOUT_GRID;
	cfg->theme = FS_THEME_HALO_CE;
	cfg->show_openforge = 0;
	cfg->show_spv3 = 1;
	cfg->show_stubbs = 1;
	cfg->show_opence = 0;
	cfg->show_content_evolved = 0;
	cfg->show_chupathingy = 0;
	cfg->auto_check_updates = 1;
	cfg->show_presence = 1;
	snprintf(cfg->maps_dir, sizeof(cfg->maps_dir), "GAME MAPS");
	snprintf(cfg->shared_forge_dir, sizeof(cfg->shared_forge_dir), "Suite\\SharedForge");
	snprintf(cfg->api_base_url, sizeof(cfg->api_base_url), "https://halostats.cc");
}

const char *fs_layout_to_string(int layout)
{
	if (layout == FS_LAYOUT_VERTICAL) return "vertical";
	if (layout == FS_LAYOUT_HORIZONTAL) return "horizontal";
	return "grid";
}

int fs_layout_from_string(const char *s)
{
	if (!s) return FS_LAYOUT_GRID;
	if (_stricmp(s, "vertical") == 0) return FS_LAYOUT_VERTICAL;
	if (_stricmp(s, "horizontal") == 0 || _stricmp(s, "carousel") == 0) return FS_LAYOUT_HORIZONTAL;
	return FS_LAYOUT_GRID;
}

const char *fs_theme_to_string(int theme)
{
	switch (theme)
	{
	case FS_THEME_FORERUNNER:   return "forerunner";
	case FS_THEME_UNSC:         return "unsc";
	case FS_THEME_COVENANT:     return "covenant";
	case FS_THEME_CARTOGRAPHER: return "cartographer";
	case FS_THEME_HALO_CE:
	default:                    return "halo_ce";
	}
}

const char *fs_theme_display_name(int theme)
{
	switch (theme)
	{
	case FS_THEME_FORERUNNER:   return "FORERUNNER ABYSS";
	case FS_THEME_UNSC:         return "UNSC AUTUMN";
	case FS_THEME_COVENANT:     return "COVENANT PLASMA";
	case FS_THEME_CARTOGRAPHER: return "CARTOGRAPHER";
	case FS_THEME_HALO_CE:
	default:                    return "HALO CE CLASSIC";
	}
}

const char *fs_theme_short_name(int theme)
{
	switch (theme)
	{
	case FS_THEME_FORERUNNER:   return "ABYSS";
	case FS_THEME_UNSC:         return "UNSC";
	case FS_THEME_COVENANT:     return "COVENANT";
	case FS_THEME_CARTOGRAPHER: return "RING";
	case FS_THEME_HALO_CE:
	default:                    return "HALO CE";
	}
}

int fs_theme_from_string(const char *s)
{
	if (!s || !s[0]) return FS_THEME_HALO_CE;
	if (_stricmp(s, "forerunner") == 0 || _stricmp(s, "abyss") == 0) return FS_THEME_FORERUNNER;
	if (_stricmp(s, "unsc") == 0 || _stricmp(s, "autumn") == 0) return FS_THEME_UNSC;
	if (_stricmp(s, "covenant") == 0 || _stricmp(s, "plasma") == 0) return FS_THEME_COVENANT;
	if (_stricmp(s, "cartographer") == 0 || _stricmp(s, "ring") == 0) return FS_THEME_CARTOGRAPHER;
	return FS_THEME_HALO_CE;
}

static void read_bool_key(toml_datum_t top, const char *key, int *out_val)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_BOOLEAN)
		*out_val = d.u.boolean ? 1 : 0;
}

static void read_str_key(toml_datum_t top, const char *key, char *out_buf, size_t out_sz)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_STRING && d.u.s && d.u.s[0])
		snprintf(out_buf, out_sz, "%s", d.u.s);
}

int fs_config_load(struct fs_config *cfg, const char *toml_path)
{
	FILE *f;
	long sz;
	char *buf;
	toml_result_t res;
	char layout_buf[32] = "";
	char theme_buf[32] = "";

	if (!cfg)
		return 0;
	fs_config_set_defaults(cfg);
	if (!toml_path || !toml_path[0])
		return 0;

	f = fopen(toml_path, "rb");
	if (!f)
		return 0;
	fseek(f, 0, SEEK_END);
	sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (sz <= 0 || sz > 1024 * 1024)
	{
		fclose(f);
		return 0;
	}
	buf = (char *)malloc((size_t)sz + 1u);
	if (!buf)
	{
		fclose(f);
		return 0;
	}
	if (fread(buf, 1, (size_t)sz, f) != (size_t)sz)
	{
		free(buf);
		fclose(f);
		return 0;
	}
	fclose(f);
	buf[sz] = '\0';

	res = toml_parse(buf, (int)sz);
	free(buf);
	if (!res.ok)
	{
		toml_free(res);
		return 0;
	}

	read_str_key(res.toptab, "ui.layout", layout_buf, sizeof(layout_buf));
	if (layout_buf[0])
		cfg->layout = fs_layout_from_string(layout_buf);
	read_str_key(res.toptab, "ui.theme", theme_buf, sizeof(theme_buf));
	if (theme_buf[0])
		cfg->theme = fs_theme_from_string(theme_buf);

	read_bool_key(res.toptab, "visibility.openforge", &cfg->show_openforge);
	read_bool_key(res.toptab, "visibility.spv3", &cfg->show_spv3);
	read_bool_key(res.toptab, "visibility.stubbs", &cfg->show_stubbs);
	read_bool_key(res.toptab, "visibility.opence", &cfg->show_opence);
	read_bool_key(res.toptab, "visibility.content_evolved", &cfg->show_content_evolved);
	read_bool_key(res.toptab, "visibility.chupathingy", &cfg->show_chupathingy);

	read_bool_key(res.toptab, "updates.auto_check", &cfg->auto_check_updates);
	read_bool_key(res.toptab, "social.show_presence", &cfg->show_presence);

	read_str_key(res.toptab, "paths.maps_dir", cfg->maps_dir, sizeof(cfg->maps_dir));
	read_str_key(res.toptab, "paths.shared_forge_dir", cfg->shared_forge_dir, sizeof(cfg->shared_forge_dir));
	read_str_key(res.toptab, "social.api_base_url", cfg->api_base_url, sizeof(cfg->api_base_url));

	toml_free(res);

#ifdef _WIN32
	if (_stricmp(cfg->maps_dir, "MAPS") == 0)
	{
		char base_dir[600], old_ui[600], gm_dir[600], *sl;
		snprintf(base_dir, sizeof(base_dir), "%s", toml_path);
		sl = strrchr(base_dir, '\\');
		if (!sl) sl = strrchr(base_dir, '/');
		if (sl) *sl = '\0';
		else snprintf(base_dir, sizeof(base_dir), ".");
		snprintf(old_ui, sizeof(old_ui), "%s\\MAPS\\maps\\ui.map", base_dir);
		snprintf(gm_dir, sizeof(gm_dir), "%s\\GAME MAPS", base_dir);
		if (GetFileAttributesA(old_ui) == INVALID_FILE_ATTRIBUTES &&
			GetFileAttributesA(gm_dir) != INVALID_FILE_ATTRIBUTES)
		{
			snprintf(cfg->maps_dir, sizeof(cfg->maps_dir), "GAME MAPS");
		}
	}
	if (_stricmp(cfg->shared_forge_dir, "SharedForge") == 0)
	{
		char base_dir[600], leg_sf[600], suite_sf[600], *sl, *sl2;
		snprintf(base_dir, sizeof(base_dir), "%s", toml_path);
		sl = strrchr(base_dir, '\\');
		if (!sl) sl = strrchr(base_dir, '/');
		if (sl) *sl = '\0';
		else snprintf(base_dir, sizeof(base_dir), ".");
		sl2 = strrchr(base_dir, '\\');
		if (!sl2) sl2 = strrchr(base_dir, '/');
		if (sl2 && _stricmp(sl2 + 1, "Suite") == 0)
			*sl2 = '\0';
		snprintf(leg_sf, sizeof(leg_sf), "%s\\SharedForge", base_dir);
		snprintf(suite_sf, sizeof(suite_sf), "%s\\Suite\\SharedForge", base_dir);
		if (GetFileAttributesA(leg_sf) == INVALID_FILE_ATTRIBUTES &&
			GetFileAttributesA(suite_sf) != INVALID_FILE_ATTRIBUTES)
		{
			snprintf(cfg->shared_forge_dir, sizeof(cfg->shared_forge_dir), "Suite\\SharedForge");
		}
	}
#endif
	return 1;
}

int fs_config_save(const struct fs_config *cfg, const char *toml_path)
{
	char tmp_path[540];
	FILE *f;
	if (!cfg || !toml_path || !toml_path[0])
		return 0;

	snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", toml_path);
	f = fopen(tmp_path, "wb");
	if (!f)
		return 0;
	fprintf(f, "# FaberSuite Hub Configuration\n\n");
	fprintf(f, "[ui]\nlayout = \"%s\"\ntheme = \"%s\"\n\n",
		fs_layout_to_string(cfg->layout), fs_theme_to_string(cfg->theme));
	fprintf(f, "[visibility]\n");
	fprintf(f, "# Original Xbox and FaberCE are always visible.\n");
	fprintf(f, "openforge = %s\n", cfg->show_openforge ? "true" : "false");
	fprintf(f, "spv3 = %s\n", cfg->show_spv3 ? "true" : "false");
	fprintf(f, "stubbs = %s\n", cfg->show_stubbs ? "true" : "false");
	fprintf(f, "opence = %s\n", cfg->show_opence ? "true" : "false");
	fprintf(f, "content_evolved = %s\n", cfg->show_content_evolved ? "true" : "false");
	fprintf(f, "chupathingy = %s\n\n", cfg->show_chupathingy ? "true" : "false");
	fprintf(f, "[paths]\nmaps_dir = \"%s\"\nshared_forge_dir = \"%s\"\n\n", cfg->maps_dir, cfg->shared_forge_dir);
	fprintf(f, "[updates]\nauto_check = %s\n\n", cfg->auto_check_updates ? "true" : "false");
	fprintf(f, "[social]\nshow_presence = %s\napi_base_url = \"%s\"\n",
		cfg->show_presence ? "true" : "false", cfg->api_base_url);
	fflush(f);
	fclose(f);

#ifdef _WIN32
	if (MoveFileExA(tmp_path, toml_path, MOVEFILE_REPLACE_EXISTING))
		return 1;
#endif
	remove(toml_path);
	return (rename(tmp_path, toml_path) == 0) ? 1 : 0;
}
