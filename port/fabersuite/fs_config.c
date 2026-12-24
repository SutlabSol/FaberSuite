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
	snprintf(cfg->hub_theme, sizeof(cfg->hub_theme), "Xbox_360_Classic");
	snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "Halo_CE_Classic");
	cfg->show_openforge = 1;
	cfg->show_spv3 = 1;
	cfg->show_stubbs = 1;
	cfg->show_mantlecs = 1;
	snprintf(cfg->mantlecs_channel, sizeof(cfg->mantlecs_channel), "stable");
	cfg->show_opence = 0;
	cfg->show_content_evolved = 0;
	cfg->show_chupathingy = 0;
	cfg->auto_check_updates = 1;
	snprintf(cfg->update_channel, sizeof(cfg->update_channel), "stable");
	cfg->show_presence = 1;
	cfg->ui_sound_enabled = 1;
	cfg->ui_sound_muted = 0;
	cfg->ui_sound_volume = 65;
	cfg->smooth_motion = 1;
	cfg->skip_startup_intro = 0;
	cfg->discord_rpc = 1;
	cfg->fireteam_rail_open = 0;
	cfg->first_run_done = 0;
	cfg->show_custom_visors = 1;
	cfg->show_armor_fx = 1;
	cfg->show_weapon_skins = 1;
	cfg->show_armor_skins = 1;
	snprintf(cfg->maps_dir, sizeof(cfg->maps_dir), "GAME MAPS");
	snprintf(cfg->shared_forge_dir, sizeof(cfg->shared_forge_dir), "Suite\\SharedForge");
	snprintf(cfg->api_base_url, sizeof(cfg->api_base_url), "https://halostats.cc");
}

const char *fs_theme_legacy_to_folder(const char *s)
{
	if (!s || !s[0]) return "Halo_CE_Classic";
	if (_stricmp(s, "forerunner") == 0 || _stricmp(s, "abyss") == 0) return "Forerunner_Abyss";
	if (_stricmp(s, "unsc") == 0 || _stricmp(s, "autumn") == 0) return "UNSC_Autumn";
	if (_stricmp(s, "covenant") == 0 || _stricmp(s, "plasma") == 0) return "Covenant_Plasma";
	if (_stricmp(s, "cartographer") == 0 || _stricmp(s, "ring") == 0) return "Silent_Cartographer";
	if (_stricmp(s, "halo_ce") == 0 || _stricmp(s, "halo ce") == 0) return "Halo_CE_Classic";
	return s;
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

static void read_int_key(toml_datum_t top, const char *key, int *out_val)
{
	toml_datum_t d = toml_seek(top, key);
	if (d.type == TOML_INT64)
		*out_val = (int)d.u.int64;
}

int fs_config_load(struct fs_config *cfg, const char *toml_path)
{
	FILE *f;
	long sz;
	char *buf;
	toml_result_t res;
	char theme_buf[64] = "";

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

	{
		char hub_theme_buf[64] = "";
		read_str_key(res.toptab, "ui.hub_theme", hub_theme_buf, sizeof(hub_theme_buf));
		read_str_key(res.toptab, "ui.overlay_theme", theme_buf, sizeof(theme_buf));
		if (!theme_buf[0])
			read_str_key(res.toptab, "ui.theme", theme_buf, sizeof(theme_buf));
		if (hub_theme_buf[0])
			snprintf(cfg->hub_theme, sizeof(cfg->hub_theme), "%s", fs_theme_legacy_to_folder(hub_theme_buf));
		else
			snprintf(cfg->hub_theme, sizeof(cfg->hub_theme), "Xbox_360_Classic");
		if (theme_buf[0])
		{
			/* Legacy configs defaulted overlay_theme to Xbox_360_Classic when hub_theme did not exist;
			 * upgrade that default to Halo_CE_Classic so Hub=360 Blades & In-Game Overlay=Halo CE glass. */
			if (!hub_theme_buf[0] && _stricmp(theme_buf, "Xbox_360_Classic") == 0)
				snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "Halo_CE_Classic");
			else
				snprintf(cfg->overlay_theme, sizeof(cfg->overlay_theme), "%s", fs_theme_legacy_to_folder(theme_buf));
		}
	}

	read_bool_key(res.toptab, "visibility.openforge", &cfg->show_openforge);
	read_bool_key(res.toptab, "visibility.spv3", &cfg->show_spv3);
	read_bool_key(res.toptab, "visibility.stubbs", &cfg->show_stubbs);
	read_bool_key(res.toptab, "visibility.mantlecs", &cfg->show_mantlecs);
	read_str_key(res.toptab, "tools.mantlecs_channel", cfg->mantlecs_channel, sizeof(cfg->mantlecs_channel));
	if (_stricmp(cfg->mantlecs_channel, "beta") != 0)
		snprintf(cfg->mantlecs_channel, sizeof(cfg->mantlecs_channel), "stable");
	read_bool_key(res.toptab, "visibility.opence", &cfg->show_opence);
	read_bool_key(res.toptab, "visibility.content_evolved", &cfg->show_content_evolved);
	read_bool_key(res.toptab, "visibility.chupathingy", &cfg->show_chupathingy);

	read_bool_key(res.toptab, "updates.auto_check", &cfg->auto_check_updates);
	read_str_key(res.toptab, "updates.channel", cfg->update_channel, sizeof(cfg->update_channel));
	if (_stricmp(cfg->update_channel, "testing") == 0)
		snprintf(cfg->update_channel, sizeof(cfg->update_channel), "testing");
	else
		snprintf(cfg->update_channel, sizeof(cfg->update_channel), "stable");
	read_bool_key(res.toptab, "social.show_presence", &cfg->show_presence);
	read_bool_key(res.toptab, "social.discord_rpc", &cfg->discord_rpc);
	read_bool_key(res.toptab, "social.fireteam_rail_open", &cfg->fireteam_rail_open);
	read_bool_key(res.toptab, "ui.sound_enabled", &cfg->ui_sound_enabled);
	read_bool_key(res.toptab, "ui.sound_muted", &cfg->ui_sound_muted);
	read_int_key(res.toptab, "ui.sound_volume", &cfg->ui_sound_volume);
	if (cfg->ui_sound_volume < 0) cfg->ui_sound_volume = 0;
	if (cfg->ui_sound_volume > 100) cfg->ui_sound_volume = 100;
	read_bool_key(res.toptab, "ui.smooth_motion", &cfg->smooth_motion);
	read_bool_key(res.toptab, "ui.skip_startup_intro", &cfg->skip_startup_intro);
	read_bool_key(res.toptab, "ui.first_run_done", &cfg->first_run_done);
	read_bool_key(res.toptab, "cosmetics.show_visors", &cfg->show_custom_visors);
	read_bool_key(res.toptab, "cosmetics.show_armor_fx", &cfg->show_armor_fx);
	read_bool_key(res.toptab, "cosmetics.show_weapon_skins", &cfg->show_weapon_skins);
	read_bool_key(res.toptab, "cosmetics.show_armor_skins", &cfg->show_armor_skins);

	read_str_key(res.toptab, "paths.maps_dir", cfg->maps_dir, sizeof(cfg->maps_dir));
	read_str_key(res.toptab, "paths.shared_forge_dir", cfg->shared_forge_dir, sizeof(cfg->shared_forge_dir));
	read_str_key(res.toptab, "social.api_base_url", cfg->api_base_url, sizeof(cfg->api_base_url));
	{
		static const char *const k_link_keys[9] = {
			"linked_installs.xbox", "linked_installs.faberce", "linked_installs.openforge",
			"linked_installs.spv3", "linked_installs.stubbs", "linked_installs.opence",
			"linked_installs.content_evolved", "linked_installs.chupathingy", "linked_installs.mantlecs"
		};
		int li;
		for (li = 0; li < 9; li++)
			read_str_key(res.toptab, k_link_keys[li], cfg->linked_exe_path[li], sizeof(cfg->linked_exe_path[li]));
	}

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

static void write_toml_escaped(FILE *f, const char *s)
{
	const unsigned char *p = (const unsigned char *)(s ? s : "");
	fputc('"', f);
	while (*p)
	{
		unsigned char c = *p++;
		if (c == '\\') fputs("\\\\", f);
		else if (c == '"') fputs("\\\"", f);
		else if (c == '\n') fputs("\\n", f);
		else if (c == '\r') fputs("\\r", f);
		else if (c == '\t') fputs("\\t", f);
		else fputc(c, f);
	}
	fputc('"', f);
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
	fprintf(f, "# FaberOnline Hub Configuration\n\n[ui]\nhub_theme = ");
	write_toml_escaped(f, cfg->hub_theme[0] ? cfg->hub_theme : "Xbox_360_Classic");
	fprintf(f, "\noverlay_theme = ");
	write_toml_escaped(f, cfg->overlay_theme[0] ? cfg->overlay_theme : "Halo_CE_Classic");
	fprintf(f, "\nsound_enabled = %s\nsound_muted = %s\nsound_volume = %d\nsmooth_motion = %s\nskip_startup_intro = %s\nfirst_run_done = %s\n\n",
		cfg->ui_sound_enabled ? "true" : "false",
		cfg->ui_sound_muted ? "true" : "false",
		cfg->ui_sound_volume,
		cfg->smooth_motion ? "true" : "false",
		cfg->skip_startup_intro ? "true" : "false",
		cfg->first_run_done ? "true" : "false");
	fprintf(f, "[visibility]\n");
	fprintf(f, "# Original Xbox and FaberCE are always visible.\n");
	fprintf(f, "openforge = %s\n", cfg->show_openforge ? "true" : "false");
	fprintf(f, "spv3 = %s\n", cfg->show_spv3 ? "true" : "false");
	fprintf(f, "stubbs = %s\n", cfg->show_stubbs ? "true" : "false");
	fprintf(f, "mantlecs = %s\n", cfg->show_mantlecs ? "true" : "false");
	fprintf(f, "opence = %s\n", cfg->show_opence ? "true" : "false");
	fprintf(f, "content_evolved = %s\n", cfg->show_content_evolved ? "true" : "false");
	fprintf(f, "chupathingy = %s\n\n", cfg->show_chupathingy ? "true" : "false");
	fprintf(f, "[tools]\nmantlecs_channel = \"%s\"\n\n",
		(_stricmp(cfg->mantlecs_channel, "beta") == 0) ? "beta" : "stable");
	fprintf(f, "[paths]\nmaps_dir = ");
	write_toml_escaped(f, cfg->maps_dir);
	fprintf(f, "\nshared_forge_dir = ");
	write_toml_escaped(f, cfg->shared_forge_dir);
	fprintf(f, "\n\n[updates]\nauto_check = %s\nchannel = \"%s\"\n\n",
		cfg->auto_check_updates ? "true" : "false",
		(_stricmp(cfg->update_channel, "testing") == 0) ? "testing" : "stable");
	fprintf(f, "[social]\nshow_presence = %s\ndiscord_rpc = %s\nfireteam_rail_open = %s\napi_base_url = ",
		cfg->show_presence ? "true" : "false",
		cfg->discord_rpc ? "true" : "false",
		cfg->fireteam_rail_open ? "true" : "false");
	write_toml_escaped(f, cfg->api_base_url);
	fprintf(f, "\n\n");
	fprintf(f, "[cosmetics]\nshow_visors = %s\nshow_armor_fx = %s\nshow_weapon_skins = %s\nshow_armor_skins = %s\n\n",
		cfg->show_custom_visors ? "true" : "false",
		cfg->show_armor_fx ? "true" : "false",
		cfg->show_weapon_skins ? "true" : "false",
		cfg->show_armor_skins ? "true" : "false");
	fprintf(f, "[linked_installs]\n");
	{
		static const char *const k_link_names[9] = {
			"xbox", "faberce", "openforge", "spv3", "stubbs",
			"opence", "content_evolved", "chupathingy", "mantlecs"
		};
		int li;
		for (li = 0; li < 9; li++)
		{
			if (cfg->linked_exe_path[li][0])
			{
				char esc[1024];
				size_t si = 0, oi = 0;
				const char *s = cfg->linked_exe_path[li];
				while (s[si] && oi + 2 < sizeof(esc))
				{
					if (s[si] == '\\' || s[si] == '"') esc[oi++] = '\\';
					esc[oi++] = s[si++];
				}
				esc[oi] = '\0';
				fprintf(f, "%s = \"%s\"\n", k_link_names[li], esc);
			}
		}
	}
	fflush(f);
	fclose(f);

#ifdef _WIN32
	if (MoveFileExA(tmp_path, toml_path, MOVEFILE_REPLACE_EXISTING))
		return 1;
#endif
	remove(toml_path);
	return (rename(tmp_path, toml_path) == 0) ? 1 : 0;
}
