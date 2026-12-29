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

#ifdef _WIN32
static void fs_cfg_trim_seps(char *p)
{
	size_t n;
	if (!p) return;
	n = strlen(p);
	while (n > 3 && (p[n - 1] == '\\' || p[n - 1] == '/'))
		p[--n] = '\0';
}

static int fs_cfg_is_maps_child(const char *leaf)
{
	static const char *const k_kids[] = {
		"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps",
		"spv34_maps", "spv3_maps", "halo2_xbox", "halo3_xbox360",
		"halo3_odst_xbox360", "halo_reach_xbox360", NULL
	};
	int i;
	if (!leaf || !leaf[0]) return 0;
	for (i = 0; k_kids[i]; i++)
	{
		if (_stricmp(leaf, k_kids[i]) == 0)
			return 1;
	}
	return 0;
}

static void fs_cfg_normalize_maps_root(char *path)
{
	char parent[600], *sl, *sl2;
	if (!path || !path[0]) return;
	fs_cfg_trim_seps(path);
	snprintf(parent, sizeof(parent), "%s", path);
	sl = strrchr(parent, '\\');
	sl2 = strrchr(parent, '/');
	if (sl2 && (!sl || sl2 > sl)) sl = sl2;
	if (!sl || sl == parent || (sl == parent + 2 && parent[1] == ':'))
		return;
	if (!fs_cfg_is_maps_child(sl + 1))
		return;
	*sl = '\0';
	if (GetFileAttributesA(parent) != INVALID_FILE_ATTRIBUTES)
		snprintf(path, 512, "%s", parent);
}

static int fs_cfg_has_sibling_mcc_dir(const char *dir)
{
	static const char *const k_mcc[] = { "halo1", "halo2", "halo3", "halo3odst", "haloreach", NULL };
	int i, hits = 0;
	for (i = 0; k_mcc[i]; i++)
	{
		char probe[640];
		DWORD attr;
		snprintf(probe, sizeof(probe), "%s\\%s", dir, k_mcc[i]);
		attr = GetFileAttributesA(probe);
		if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
			hits++;
	}
	return hits >= 1;
}

static int fs_cfg_is_mcc_child(const char *leaf)
{
	static const char *const k_kids[] = {
		"halo1", "halo2", "halo3", "halo3odst", "haloreach",
		"maps", "h2_maps_win64_dx11", NULL
	};
	int i;
	if (!leaf || !leaf[0]) return 0;
	for (i = 0; k_kids[i]; i++)
	{
		if (_stricmp(leaf, k_kids[i]) == 0)
			return 1;
	}
	return 0;
}

static void fs_cfg_normalize_mcc_root(char *path)
{
	int step;
	if (!path || !path[0]) return;
	fs_cfg_trim_seps(path);
	for (step = 0; step < 2; step++)
	{
		char parent[600], *sl, *sl2;
		snprintf(parent, sizeof(parent), "%s", path);
		sl = strrchr(parent, '\\');
		sl2 = strrchr(parent, '/');
		if (sl2 && (!sl || sl2 > sl)) sl = sl2;
		if (!sl || sl == parent || (sl == parent + 2 && parent[1] == ':'))
			break;
		if (!fs_cfg_is_mcc_child(sl + 1))
			break;
		*sl = '\0';
		if (fs_cfg_has_sibling_mcc_dir(parent))
			snprintf(path, 512, "%s", parent);
		else
			break;
	}
}
#else
static void fs_cfg_normalize_maps_root(char *path) { (void)path; }
static void fs_cfg_normalize_mcc_root(char *path) { (void)path; }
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
	cfg->show_faberh2 = 1;
	cfg->show_faberh3 = 1;
	cfg->show_faberodst = 1;
	cfg->show_faberhr = 1;
	cfg->show_fabertheater = 1;
	cfg->theater_auto_record = 1;
	snprintf(cfg->h2_content_source, sizeof(cfg->h2_content_source), "xbox");
	snprintf(cfg->h3_content_source, sizeof(cfg->h3_content_source), "xbox");
	snprintf(cfg->odst_content_source, sizeof(cfg->odst_content_source), "xbox");
	snprintf(cfg->hr_content_source, sizeof(cfg->hr_content_source), "xbox");
	snprintf(cfg->ce_play_variant, sizeof(cfg->ce_play_variant), "faberce");
	snprintf(cfg->h2_play_variant, sizeof(cfg->h2_play_variant), "faberh2");
	snprintf(cfg->h3_play_variant, sizeof(cfg->h3_play_variant), "faberh3");
	snprintf(cfg->h3_x360_res, sizeof(cfg->h3_x360_res), "640p");
	cfg->h3_clean_beta = 0;
	snprintf(cfg->odst_play_variant, sizeof(cfg->odst_play_variant), "faberodst");
	snprintf(cfg->odst_x360_res, sizeof(cfg->odst_x360_res), "640p");
	cfg->odst_clean_beta = 0;
	snprintf(cfg->hr_play_variant, sizeof(cfg->hr_play_variant), "xbox360");
	cfg->mcc_root_override[0] = '\0';
	cfg->workshop_dir_override[0] = '\0';
	cfg->faber_relay_addr[0] = '\0';
	snprintf(cfg->blam_live_url, sizeof(cfg->blam_live_url), "https://live.halostats.cc");
	cfg->auto_check_updates = 1;
	snprintf(cfg->update_channel, sizeof(cfg->update_channel), "stable");
	cfg->show_presence = 1;
	cfg->live_population_share = 1;
	cfg->ui_sound_enabled = 1;
	cfg->ui_sound_muted = 0;
	cfg->ui_sound_volume = 65;
	cfg->smooth_motion = 1;
	cfg->skip_startup_intro = 1;
	cfg->discord_rpc = 1;
	cfg->fireteam_rail_open = 0;
	cfg->first_run_done = 0;
	cfg->show_custom_visors = 1;
	cfg->show_armor_fx = 1;
	cfg->show_weapon_skins = 1;
	cfg->show_armor_skins = 1;
	cfg->voice_party_enabled = 1;
	cfg->voice_mic_device[0] = '\0';
	cfg->voice_push_to_talk = 1;
	snprintf(cfg->voice_ptt_key, sizeof(cfg->voice_ptt_key), "V");
	cfg->voice_vad_threshold = 25;
	cfg->voice_volume = 85;
	cfg->voice_channel_mode = 0;
	cfg->voice_hud_pill = 1;
	cfg->x360_bloop_toasts = 1;
	snprintf(cfg->ui_theme, sizeof(cfg->ui_theme), "classic_blades_dark");
	cfg->ui_auto_match_game_theme = 0;
	snprintf(cfg->ui_bg_mode, sizeof(cfg->ui_bg_mode), "builtin");
	cfg->ui_bg_custom_path[0] = '\0';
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
	read_bool_key(res.toptab, "visibility.faberh2", &cfg->show_faberh2);
	read_bool_key(res.toptab, "visibility.faberh3", &cfg->show_faberh3);
	read_bool_key(res.toptab, "visibility.faberodst", &cfg->show_faberodst);
	read_bool_key(res.toptab, "visibility.faberhr", &cfg->show_faberhr);
	read_bool_key(res.toptab, "visibility.fabertheater", &cfg->show_fabertheater);
	read_bool_key(res.toptab, "theater.auto_record", &cfg->theater_auto_record);
	read_str_key(res.toptab, "nextgen.h2_source", cfg->h2_content_source, sizeof(cfg->h2_content_source));
	read_str_key(res.toptab, "nextgen.h3_source", cfg->h3_content_source, sizeof(cfg->h3_content_source));
	read_str_key(res.toptab, "nextgen.odst_source", cfg->odst_content_source, sizeof(cfg->odst_content_source));
	read_str_key(res.toptab, "nextgen.hr_source", cfg->hr_content_source, sizeof(cfg->hr_content_source));
	read_str_key(res.toptab, "play.ce_variant", cfg->ce_play_variant, sizeof(cfg->ce_play_variant));
	read_str_key(res.toptab, "play.h2_variant", cfg->h2_play_variant, sizeof(cfg->h2_play_variant));
	read_str_key(res.toptab, "play.h3_variant", cfg->h3_play_variant, sizeof(cfg->h3_play_variant));
	read_str_key(res.toptab, "play.h3_x360_res", cfg->h3_x360_res, sizeof(cfg->h3_x360_res));
	read_bool_key(res.toptab, "play.h3_clean_beta", &cfg->h3_clean_beta);
	read_str_key(res.toptab, "play.odst_variant", cfg->odst_play_variant, sizeof(cfg->odst_play_variant));
	read_str_key(res.toptab, "play.odst_x360_res", cfg->odst_x360_res, sizeof(cfg->odst_x360_res));
	read_bool_key(res.toptab, "play.odst_clean_beta", &cfg->odst_clean_beta);
	read_str_key(res.toptab, "play.hr_variant", cfg->hr_play_variant, sizeof(cfg->hr_play_variant));
	if (_stricmp(cfg->ce_play_variant, "xbox") != 0 && _stricmp(cfg->ce_play_variant, "openforge") != 0)
		snprintf(cfg->ce_play_variant, sizeof(cfg->ce_play_variant), "faberce");
	if (_stricmp(cfg->h2_play_variant, "xbox") != 0)
		snprintf(cfg->h2_play_variant, sizeof(cfg->h2_play_variant), "faberh2");
	if (_stricmp(cfg->h3_play_variant, "xbox360") != 0 && _stricmp(cfg->h3_play_variant, "decomp") != 0)
		snprintf(cfg->h3_play_variant, sizeof(cfg->h3_play_variant), "faberh3");
	if (_stricmp(cfg->h3_x360_res, "hd") != 0)
		snprintf(cfg->h3_x360_res, sizeof(cfg->h3_x360_res), "640p");
	if (_stricmp(cfg->odst_play_variant, "xbox360") != 0 && _stricmp(cfg->odst_play_variant, "decomp") != 0)
		snprintf(cfg->odst_play_variant, sizeof(cfg->odst_play_variant), "faberodst");
	if (_stricmp(cfg->odst_x360_res, "hd") != 0)
		snprintf(cfg->odst_x360_res, sizeof(cfg->odst_x360_res), "640p");
	if (_stricmp(cfg->hr_play_variant, "decomp") != 0 && _stricmp(cfg->hr_play_variant, "faberhr") != 0)
		snprintf(cfg->hr_play_variant, sizeof(cfg->hr_play_variant), "xbox360");
	read_str_key(res.toptab, "nextgen.mcc_root", cfg->mcc_root_override, sizeof(cfg->mcc_root_override));
	fs_cfg_normalize_mcc_root(cfg->mcc_root_override);
	read_str_key(res.toptab, "nextgen.workshop_dir", cfg->workshop_dir_override, sizeof(cfg->workshop_dir_override));
	read_str_key(res.toptab, "network.relay_addr", cfg->faber_relay_addr, sizeof(cfg->faber_relay_addr));
	read_str_key(res.toptab, "network.blam_live_url", cfg->blam_live_url, sizeof(cfg->blam_live_url));
	if (cfg->blam_live_url[0] && _stricmp(cfg->blam_live_url, "offline") != 0)
	{
		int is_https = (_strnicmp(cfg->blam_live_url, "https://", 8) == 0);
		int is_loop = (_strnicmp(cfg->blam_live_url, "http://127.0.0.1", 16) == 0 ||
			_strnicmp(cfg->blam_live_url, "http://localhost", 16) == 0 ||
			_strnicmp(cfg->blam_live_url, "http://[::1]", 12) == 0);
		if (!is_https && !is_loop)
			cfg->blam_live_url[0] = '\0';
	}

	read_bool_key(res.toptab, "updates.auto_check", &cfg->auto_check_updates);
	read_str_key(res.toptab, "updates.channel", cfg->update_channel, sizeof(cfg->update_channel));
	if (_stricmp(cfg->update_channel, "testing") == 0)
		snprintf(cfg->update_channel, sizeof(cfg->update_channel), "testing");
	else
		snprintf(cfg->update_channel, sizeof(cfg->update_channel), "stable");
	read_bool_key(res.toptab, "social.show_presence", &cfg->show_presence);
	read_bool_key(res.toptab, "social.live_population_share", &cfg->live_population_share);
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
	read_bool_key(res.toptab, "voice.party_enabled", &cfg->voice_party_enabled);
	read_str_key(res.toptab, "voice.mic_device", cfg->voice_mic_device, sizeof(cfg->voice_mic_device));
	read_bool_key(res.toptab, "voice.push_to_talk", &cfg->voice_push_to_talk);
	read_str_key(res.toptab, "voice.ptt_key", cfg->voice_ptt_key, sizeof(cfg->voice_ptt_key));
	read_int_key(res.toptab, "voice.vad_threshold", &cfg->voice_vad_threshold);
	if (cfg->voice_vad_threshold < 0) cfg->voice_vad_threshold = 0;
	if (cfg->voice_vad_threshold > 100) cfg->voice_vad_threshold = 100;
	read_int_key(res.toptab, "voice.volume", &cfg->voice_volume);
	if (cfg->voice_volume < 0) cfg->voice_volume = 0;
	if (cfg->voice_volume > 100) cfg->voice_volume = 100;
	read_int_key(res.toptab, "voice.channel_mode", &cfg->voice_channel_mode);
	if (cfg->voice_channel_mode < 0 || cfg->voice_channel_mode > 1) cfg->voice_channel_mode = 0;
	read_bool_key(res.toptab, "voice.hud_pill", &cfg->voice_hud_pill);
	read_bool_key(res.toptab, "ui.x360_bloop_toasts", &cfg->x360_bloop_toasts);
	read_bool_key(res.toptab, "ui.big_picture_mode", &cfg->big_picture_mode);
	read_str_key(res.toptab, "ui.v6_theme", cfg->ui_theme, sizeof(cfg->ui_theme));
	read_bool_key(res.toptab, "ui.auto_match_game_theme", &cfg->ui_auto_match_game_theme);
	read_str_key(res.toptab, "ui.bg_mode", cfg->ui_bg_mode, sizeof(cfg->ui_bg_mode));
	read_str_key(res.toptab, "ui.bg_custom_path", cfg->ui_bg_custom_path, sizeof(cfg->ui_bg_custom_path));

	read_str_key(res.toptab, "paths.maps_dir", cfg->maps_dir, sizeof(cfg->maps_dir));
	fs_cfg_normalize_maps_root(cfg->maps_dir);
	read_str_key(res.toptab, "paths.shared_forge_dir", cfg->shared_forge_dir, sizeof(cfg->shared_forge_dir));
	read_str_key(res.toptab, "social.api_base_url", cfg->api_base_url, sizeof(cfg->api_base_url));
	{
		static const char *const k_link_keys[11] = {
			"linked_installs.xbox", "linked_installs.faberce", "linked_installs.openforge",
			"linked_installs.spv3", "linked_installs.stubbs", "linked_installs.mantlecs",
			"linked_installs.faberh2", "linked_installs.faberh3", "linked_installs.faberodst",
			"linked_installs.faberhr", "linked_installs.fabertheater"
		};
		int li;
		for (li = 0; li < 11; li++)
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
	fprintf(f, "\nsound_enabled = %s\nsound_muted = %s\nsound_volume = %d\nsmooth_motion = %s\nskip_startup_intro = %s\nx360_bloop_toasts = %s\nbig_picture_mode = %s\nfirst_run_done = %s\nv6_theme = ",
		cfg->ui_sound_enabled ? "true" : "false",
		cfg->ui_sound_muted ? "true" : "false",
		cfg->ui_sound_volume,
		cfg->smooth_motion ? "true" : "false",
		cfg->skip_startup_intro ? "true" : "false",
		cfg->x360_bloop_toasts ? "true" : "false",
		cfg->big_picture_mode ? "true" : "false",
		cfg->first_run_done ? "true" : "false");
	write_toml_escaped(f, cfg->ui_theme[0] ? cfg->ui_theme : "classic_blades_dark");
	fprintf(f, "\nauto_match_game_theme = %s\nbg_mode = ",
		cfg->ui_auto_match_game_theme ? "true" : "false");
	write_toml_escaped(f, cfg->ui_bg_mode[0] ? cfg->ui_bg_mode : "builtin");
	fprintf(f, "\nbg_custom_path = ");
	write_toml_escaped(f, cfg->ui_bg_custom_path);
	fprintf(f, "\n\n");
	fprintf(f, "[visibility]\n");
	fprintf(f, "# Original Xbox and FaberCE are always visible.\n");
	fprintf(f, "openforge = %s\n", cfg->show_openforge ? "true" : "false");
	fprintf(f, "spv3 = %s\n", cfg->show_spv3 ? "true" : "false");
	fprintf(f, "stubbs = %s\n", cfg->show_stubbs ? "true" : "false");
	fprintf(f, "mantlecs = %s\n", cfg->show_mantlecs ? "true" : "false");
	fprintf(f, "faberh2 = %s\n", cfg->show_faberh2 ? "true" : "false");
	fprintf(f, "faberh3 = %s\n", cfg->show_faberh3 ? "true" : "false");
	fprintf(f, "faberodst = %s\n", cfg->show_faberodst ? "true" : "false");
	fprintf(f, "faberhr = %s\n", cfg->show_faberhr ? "true" : "false");
	fprintf(f, "fabertheater = %s\n\n", cfg->show_fabertheater ? "true" : "false");
	fprintf(f, "[theater]\nauto_record = %s\n\n", cfg->theater_auto_record ? "true" : "false");
	fprintf(f, "[nextgen]\nh2_source = \"%s\"\nh3_source = \"%s\"\nodst_source = \"%s\"\nhr_source = \"%s\"\nmcc_root = ",
		cfg->h2_content_source[0] ? cfg->h2_content_source : "xbox",
		cfg->h3_content_source[0] ? cfg->h3_content_source : "xbox",
		cfg->odst_content_source[0] ? cfg->odst_content_source : "xbox",
		cfg->hr_content_source[0] ? cfg->hr_content_source : "xbox");
	{
		char norm_mcc[512];
		snprintf(norm_mcc, sizeof(norm_mcc), "%s", cfg->mcc_root_override);
		fs_cfg_normalize_mcc_root(norm_mcc);
		write_toml_escaped(f, norm_mcc);
	}
	fprintf(f, "\nworkshop_dir = ");
	write_toml_escaped(f, cfg->workshop_dir_override);
	fprintf(f, "\n\n[play]\nce_variant = \"%s\"\nh2_variant = \"%s\"\nh3_variant = \"%s\"\nh3_x360_res = \"%s\"\nh3_clean_beta = %s\nodst_variant = \"%s\"\nodst_x360_res = \"%s\"\nodst_clean_beta = %s\nhr_variant = \"%s\"\n\n[network]\nrelay_addr = ",
		(_stricmp(cfg->ce_play_variant, "xbox") == 0) ? "xbox" : ((_stricmp(cfg->ce_play_variant, "openforge") == 0) ? "openforge" : "faberce"),
		(_stricmp(cfg->h2_play_variant, "xbox") == 0) ? "xbox" : "faberh2",
		(_stricmp(cfg->h3_play_variant, "decomp") == 0) ? "decomp" : ((_stricmp(cfg->h3_play_variant, "xbox360") == 0) ? "xbox360" : "faberh3"),
		(_stricmp(cfg->h3_x360_res, "hd") == 0) ? "hd" : "640p",
		cfg->h3_clean_beta ? "true" : "false",
		(_stricmp(cfg->odst_play_variant, "decomp") == 0) ? "decomp" : ((_stricmp(cfg->odst_play_variant, "xbox360") == 0) ? "xbox360" : "faberodst"),
		(_stricmp(cfg->odst_x360_res, "hd") == 0) ? "hd" : "640p",
		cfg->odst_clean_beta ? "true" : "false",
		(_stricmp(cfg->hr_play_variant, "decomp") == 0) ? "decomp" : ((_stricmp(cfg->hr_play_variant, "faberhr") == 0) ? "faberhr" : "xbox360"));
	write_toml_escaped(f, cfg->faber_relay_addr);
	fprintf(f, "\nblam_live_url = ");
	write_toml_escaped(f, cfg->blam_live_url);
	fprintf(f, "\n\n");
	fprintf(f, "[tools]\nmantlecs_channel = \"%s\"\n\n",
		(_stricmp(cfg->mantlecs_channel, "beta") == 0) ? "beta" : "stable");
	fprintf(f, "[paths]\nmaps_dir = ");
	{
		char norm_maps[512];
		snprintf(norm_maps, sizeof(norm_maps), "%s", cfg->maps_dir);
		fs_cfg_normalize_maps_root(norm_maps);
		write_toml_escaped(f, norm_maps);
	}
	fprintf(f, "\nshared_forge_dir = ");
	write_toml_escaped(f, cfg->shared_forge_dir);
	fprintf(f, "\n\n[updates]\nauto_check = %s\nchannel = \"%s\"\n\n",
		cfg->auto_check_updates ? "true" : "false",
		(_stricmp(cfg->update_channel, "testing") == 0) ? "testing" : "stable");
	fprintf(f, "[social]\nshow_presence = %s\nlive_population_share = %s\ndiscord_rpc = %s\nfireteam_rail_open = %s\napi_base_url = ",
		cfg->show_presence ? "true" : "false",
		cfg->live_population_share ? "true" : "false",
		cfg->discord_rpc ? "true" : "false",
		cfg->fireteam_rail_open ? "true" : "false");
	write_toml_escaped(f, cfg->api_base_url);
	fprintf(f, "\n\n");
	fprintf(f, "[cosmetics]\nshow_visors = %s\nshow_armor_fx = %s\nshow_weapon_skins = %s\nshow_armor_skins = %s\n\n",
		cfg->show_custom_visors ? "true" : "false",
		cfg->show_armor_fx ? "true" : "false",
		cfg->show_weapon_skins ? "true" : "false",
		cfg->show_armor_skins ? "true" : "false");
	fprintf(f, "[voice]\nparty_enabled = %s\nmic_device = ",
		cfg->voice_party_enabled ? "true" : "false");
	write_toml_escaped(f, cfg->voice_mic_device);
	fprintf(f, "\npush_to_talk = %s\nptt_key = ", cfg->voice_push_to_talk ? "true" : "false");
	write_toml_escaped(f, cfg->voice_ptt_key[0] ? cfg->voice_ptt_key : "V");
	fprintf(f, "\nvad_threshold = %d\nvolume = %d\nchannel_mode = %d\nhud_pill = %s\n\n",
		cfg->voice_vad_threshold, cfg->voice_volume, cfg->voice_channel_mode,
		cfg->voice_hud_pill ? "true" : "false");
	fprintf(f, "[linked_installs]\n");
	{
		static const char *const k_link_names[11] = {
			"xbox", "faberce", "openforge", "spv3", "stubbs",
			"mantlecs", "faberh2", "faberh3", "faberodst", "faberhr", "fabertheater"
		};
		int li;
		for (li = 0; li < 11; li++)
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
