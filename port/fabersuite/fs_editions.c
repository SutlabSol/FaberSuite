#include "fs_editions.h"
#include "fs_cloud_saves.h"
#include "fs_migrator.h"
#include "fs_version.h"
#include "zlib_prefixed.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static const struct fs_edition_desc k_editions[FS_EDITION_COUNT] = {
	{
		FS_ED_XBOX, "xbox", "ORIGINAL XBOX", "Classic 2001 Campaign & Splitscreen",
		"xbox", "Suite\\FaberCore", "FaberCore.exe", NULL, "--mode xbox",
		NULL, NULL, NULL, FS_VER_SEMVER, 0, 1, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_FABERCE, "faberce", "FABERCE", "Multiplayer Forge, Firefight & Bots (Standalone)",
		"faberce", "External\\FaberCE", "FaberCE.exe", NULL, "",
		"SutlabSol/OpenCE-Faber", "FaberCE-windows-release.zip", "halo-windows-release.zip", FS_VER_SEMVER, 1, 1, FS_BRIDGE_FABERONLINE
	},
	{
		FS_ED_OPENFORGE, "openforge", "OPENFORGE STUDIO", "Campaign, Logic Wiring & .OFPACK Builder (Standalone)",
		"openforge", "External\\OpenForge", "OpenForge.exe", NULL, "",
		"SutlabSol/OpenForge", "OpenForge-windows-standalone.zip", "-windows-x86-standalone.zip", FS_VER_SEMVER, 1, 0, FS_BRIDGE_FABERONLINE
	},
	{
		FS_ED_SPV3, "spv3", "HALO SPV3.4", "SPV3.4 Campaign & 4-Arena Firefight",
		"spv3", "Suite\\FaberCore", "FaberCore.exe", NULL, "--mode spv3",
		NULL, NULL, NULL, FS_VER_SEMVER, 0, 0, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_STUBBS, "stubbs", "STUBBS THE ZOMBIE", "Confluence Engine (Net v12)",
		"stubbs", "Suite\\Stubbs", "Stubbs.exe", NULL, "--mode stubbs",
		NULL, NULL, NULL, FS_VER_SEMVER, 0, 0, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_MANTLECS, "mantlecs", "MANTLE CS", "Halo CE Map Editor, BSP Sculptor & Tag Studio",
		"global", "External\\MantleCS", "Mantle.CS.exe", NULL, "",
		NULL, NULL, NULL,
		FS_VER_SEMVER, 1, 0, FS_BRIDGE_NONE
	},
	{
		FS_ED_FABERH2, "faberh2", "HALO 2", "FaberH2 - Native Halo 2 PC Port (Renamed from OpenH2)",
		"faberh2", "Suite\\FaberH2", "FaberH2.exe", NULL, "--mode faberh2",
		"SutlabSol/FaberH2", "-windows-x86.zip", "FaberH2-windows-x86.zip",
		FS_VER_SEMVER, 0, 1, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_FABERH3, "faberh3", "HALO 3", "FaberH3 - Native Halo 3 PC Port (Vulkan)",
		"faberh3", "Suite\\FaberH3", "FaberH3.exe", NULL, "--mode faberh3",
		"SutlabSol/FaberH3", "-windows-x64.zip", "FaberH3-windows-x64.zip",
		FS_VER_SEMVER, 0, 1, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_FABERODST, "faberodst", "HALO 3: ODST", "FaberODST - Native Halo 3: ODST PC Port (Vulkan)",
		"faberodst", "Suite\\FaberODST", "FaberODST.exe", NULL, "--mode faberodst",
		"SutlabSol/FaberODST", "-windows-x64.zip", "FaberODST-windows-x64.zip",
		FS_VER_SEMVER, 0, 1, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_FABERHR, "faberhr", "HALO: REACH", "FaberHR - Authentic Xbox 360 Halo: Reach (FaberBlam360 Vulkan)",
		"faberhr", "Suite\\FaberHR", "FaberHR.exe", NULL, "--mode faberhr",
		NULL, NULL, NULL,
		FS_VER_SEMVER, 0, 1, FS_BRIDGE_EXCLUSIVE
	},
	{
		FS_ED_FABERTHEATER, "fabertheater", "FABER THEATER", "Cross-Halo Theater, Replay Editor & Clip Exporter",
		"global", "Suite\\FaberTheater", "FaberTheater.exe", NULL, "",
		"SutlabSol/FaberTheater", "-windows-x64.zip", "FaberTheater-windows-x64.zip",
		FS_VER_SEMVER, 0, 0, FS_BRIDGE_FABERONLINE
	}
};

const struct fs_edition_desc *fs_editions_get(int index)
{
	if (index < 0 || index >= FS_EDITION_COUNT)
		return NULL;
	return &k_editions[index];
}

int fs_editions_find_by_slug(const char *slug)
{
	int i;
	if (!slug || !slug[0])
		return -1;
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (_stricmp(k_editions[i].slug, slug) == 0)
			return i;
	}
	return -1;
}

int fs_edition_is_visible(int index, const struct fs_config *cfg)
{
	const struct fs_edition_desc *ed = fs_editions_get(index);
	if (!ed)
		return 0;
	if (ed->always_visible)
		return 1;
	if (!cfg)
		return 0;
	switch (index)
	{
	case FS_ED_OPENFORGE: return cfg->show_openforge ? 1 : 0;
	case FS_ED_SPV3: return cfg->show_spv3 ? 1 : 0;
	case FS_ED_STUBBS: return cfg->show_stubbs ? 1 : 0;
	case FS_ED_MANTLECS: return cfg->show_mantlecs ? 1 : 0;
	case FS_ED_FABERH2: return cfg->show_faberh2 ? 1 : 0;
	case FS_ED_FABERH3: return cfg->show_faberh3 ? 1 : 0;
	case FS_ED_FABERODST: return cfg->show_faberodst ? 1 : 0;
	case FS_ED_FABERHR: return cfg->show_faberhr ? 1 : 0;
	case FS_ED_FABERTHEATER: return cfg->show_fabertheater ? 1 : 0;
	default: return 0;
	}
}

int fs_edition_is_wip(int index)
{
	(void)index;
	return 0; /* Halo 2 unlocked; Reach is active via Xbox 360 Version (FaberHR option is WIP-locked) */
}

void fs_edition_set_visible(int index, struct fs_config *cfg, int visible)
{
	int v = visible ? 1 : 0;
	if (!cfg)
		return;
	switch (index)
	{
	case FS_ED_OPENFORGE: cfg->show_openforge = v; break;
	case FS_ED_SPV3: cfg->show_spv3 = v; break;
	case FS_ED_STUBBS: cfg->show_stubbs = v; break;
	case FS_ED_MANTLECS: cfg->show_mantlecs = v; break;
	case FS_ED_FABERH2: cfg->show_faberh2 = v; break;
	case FS_ED_FABERH3: cfg->show_faberh3 = v; break;
	case FS_ED_FABERODST: cfg->show_faberodst = v; break;
	case FS_ED_FABERHR: cfg->show_faberhr = v; break;
	case FS_ED_FABERTHEATER: cfg->show_fabertheater = v; break;
	default: break;
	}
}

static int file_exists_a(const char *p)
{
#ifdef _WIN32
	DWORD a = GetFileAttributesA(p);
	return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
#else
	FILE *f = fopen(p, "rb");
	if (f) { fclose(f); return 1; }
	return 0;
#endif
}

static int has_any_file_pattern(const char *dir, const char *pattern)
{
#ifdef _WIN32
	char pat[600];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	int found = 0;
	snprintf(pat, sizeof(pat), "%s\\%s", dir, pattern);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				found = 1;
				break;
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	return found;
#else
	(void)dir; (void)pattern;
	return 0;
#endif
}

static int resolve_edition_exe_path(
	const struct fs_edition_desc *ed,
	const char *dir,
	char *out_exe,
	size_t cap)
{
	if (!ed || !dir || !out_exe || cap == 0)
		return 0;
	snprintf(out_exe, cap, "%s\\%s", dir, ed->exe_name);
	if (file_exists_a(out_exe))
		return 1;
	if (ed->fallback_exe_name && ed->fallback_exe_name[0])
	{
		char fb[600];
		snprintf(fb, sizeof(fb), "%s\\%s", dir, ed->fallback_exe_name);
		if (file_exists_a(fb))
		{
			snprintf(out_exe, cap, "%s", fb);
			return 1;
		}
	}
	return 0;
}

static void join_suite_path(const char *root, const char *rel, char *out, size_t cap)
{
	if (rel && ((rel[0] && rel[1] == ':') || rel[0] == '\\' || rel[0] == '/'))
		snprintf(out, cap, "%s", rel);
	else
		snprintf(out, cap, "%s\\%s", root, rel ? rel : "");
}

int fs_edition_read_json_version(const char *install_dir, char *out_ver, size_t cap)
{
	char p[600];
	FILE *f;
	char buf[1024];
	size_t n;
	const char *k;

	if (!out_ver || cap == 0)
		return 0;
	out_ver[0] = '\0';
	snprintf(p, sizeof(p), "%s\\edition.json", install_dir);
	f = fopen(p, "rb");
	if (!f)
		return 0;
	n = fread(buf, 1, sizeof(buf) - 1, f);
	fclose(f);
	buf[n] = '\0';
	k = strstr(buf, "\"version\"");
	if (!k)
		return 0;
	k = strchr(k, ':');
	if (!k) return 0;
	k = strchr(k, '"');
	if (!k) return 0;
	k++;
	{
		size_t i = 0;
		while (k[i] && k[i] != '"' && i + 1 < cap)
		{
			out_ver[i] = k[i];
			i++;
		}
		out_ver[i] = '\0';
	}
	return out_ver[0] ? 1 : 0;
}

int fs_edition_write_json(const char *install_dir, const struct fs_edition_desc *ed, const char *version)
{
	char p[600];
	FILE *f;
	if (!install_dir || !ed)
		return 0;
	snprintf(p, sizeof(p), "%s\\edition.json", install_dir);
	f = fopen(p, "wb");
	if (!f)
		return 0;
	fprintf(f,
		"{\n"
		"  \"id\": \"%s\",\n"
		"  \"title\": \"%s\",\n"
		"  \"repo\": \"%s\",\n"
		"  \"version\": \"%s\",\n"
		"  \"external\": %s\n"
		"}\n",
		ed->slug, ed->title, ed->github_repo ? ed->github_repo : "",
		(version && version[0]) ? version : "installed",
		ed->is_external ? "true" : "false");
	fclose(f);
	return 1;
}

static void ed_normalize_maps_root(char *path, size_t cap)
{
#ifdef _WIN32
	static const char *const k_kids[] = {
		"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps",
		"spv34_maps", "spv3_maps", "halo2_xbox", "halo3_xbox360",
		"halo3_odst_xbox360", "halo_reach_xbox360", NULL
	};
	char parent[640], *sl, *sl2;
	size_t n;
	int i, hit = 0;
	if (!path || !path[0]) return;
	n = strlen(path);
	while (n > 3 && (path[n - 1] == '\\' || path[n - 1] == '/'))
		path[--n] = '\0';
	snprintf(parent, sizeof(parent), "%s", path);
	sl = strrchr(parent, '\\');
	sl2 = strrchr(parent, '/');
	if (sl2 && (!sl || sl2 > sl)) sl = sl2;
	if (!sl || sl == parent || (sl == parent + 2 && parent[1] == ':')) return;
	for (i = 0; k_kids[i]; i++)
	{
		if (_stricmp(sl + 1, k_kids[i]) == 0) { hit = 1; break; }
	}
	if (!hit) return;
	*sl = '\0';
	if (GetFileAttributesA(parent) != INVALID_FILE_ATTRIBUTES)
		snprintf(path, cap, "%s", parent);
#else
	(void)path; (void)cap;
#endif
}

static int maps_root_has_any_game_data(const char *root)
{
	char probe[640];
	if (!root || !root[0]) return 0;
	snprintf(probe, sizeof(probe), "%s\\maps\\ui.map", root);
	if (file_exists_a(probe)) return 1;
	snprintf(probe, sizeof(probe), "%s\\custom_maps", root);
	if (has_any_file_pattern(probe, "*.map")) return 1;
	snprintf(probe, sizeof(probe), "%s\\spv34_maps", root);
	if (has_any_file_pattern(probe, "*.yelo")) return 1;
	snprintf(probe, sizeof(probe), "%s\\spv3_maps", root);
	if (has_any_file_pattern(probe, "*.yelo")) return 1;
	snprintf(probe, sizeof(probe), "%s\\halo2_xbox\\default.xex", root);
	if (file_exists_a(probe)) return 1;
	snprintf(probe, sizeof(probe), "%s\\halo3_xbox360\\default.xex", root);
	if (file_exists_a(probe)) return 1;
	snprintf(probe, sizeof(probe), "%s\\halo3_odst_xbox360\\default.xex", root);
	if (file_exists_a(probe)) return 1;
	snprintf(probe, sizeof(probe), "%s\\halo_reach_xbox360\\default.xex", root);
	if (file_exists_a(probe)) return 1;
	return 0;
}

static void resolve_effective_maps_root(const char *suite_root, const struct fs_config *cfg, char *out, size_t cap)
{
	char cands[5][600];
	char def_root[600];
	int i;

	join_suite_path(suite_root, (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS", def_root, sizeof(def_root));
	ed_normalize_maps_root(def_root, sizeof(def_root));
	if (maps_root_has_any_game_data(def_root))
	{
		snprintf(out, cap, "%s", def_root);
		return;
	}
	snprintf(cands[0], sizeof(cands[0]), "%s", def_root);
	snprintf(cands[1], sizeof(cands[1]), "%s\\GAME MAPS", suite_root);
	snprintf(cands[2], sizeof(cands[2]), "%s\\..\\..\\GAME MAPS", suite_root);
	snprintf(cands[3], sizeof(cands[3]), "%s\\MAPS", suite_root);
	snprintf(cands[4], sizeof(cands[4]), "%s", suite_root);
	for (i = 0; i < 5; i++)
	{
		if (maps_root_has_any_game_data(cands[i]))
		{
			snprintf(out, cap, "%s", cands[i]);
			return;
		}
	}
	snprintf(out, cap, "%s", def_root);
}

static int dir_has_spv3_maps(const char *dir)
{
	return (dir && dir[0] && has_any_file_pattern(dir, "*.yelo")) ? 1 : 0;
}

static int resolve_effective_spv3_dir(
	const char *suite_root,
	const struct fs_config *cfg,
	const char *maps_root,
	char *out_dir,
	size_t cap)
{
	char def_root[600];
	char cands[16][600];
	const char *mr = (maps_root && maps_root[0]) ? maps_root : NULL;
	int i;

	join_suite_path(suite_root, (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS", def_root, sizeof(def_root));
	if (!mr) mr = def_root;

	/* Prefer canonical SPV3.4 folders first, then fall back to legacy spv3_maps installs. */
	snprintf(cands[0], sizeof(cands[0]), "%s\\spv34_maps", def_root);
	snprintf(cands[1], sizeof(cands[1]), "%s\\spv34_maps\\maps", def_root);
	snprintf(cands[2], sizeof(cands[2]), "%s\\spv34_maps", mr);
	snprintf(cands[3], sizeof(cands[3]), "%s\\spv34_maps\\maps", mr);
	snprintf(cands[4], sizeof(cands[4]), "%s\\GAME MAPS\\spv34_maps", suite_root);
	snprintf(cands[5], sizeof(cands[5]), "%s\\GAME MAPS\\spv34_maps\\maps", suite_root);
	snprintf(cands[6], sizeof(cands[6]), "%s\\spv34_maps", suite_root);
	snprintf(cands[7], sizeof(cands[7]), "%s\\spv34_maps\\maps", suite_root);

	snprintf(cands[8], sizeof(cands[8]), "%s\\spv3_maps", def_root);
	snprintf(cands[9], sizeof(cands[9]), "%s\\spv3_maps\\maps", def_root);
	snprintf(cands[10], sizeof(cands[10]), "%s\\spv3_maps", mr);
	snprintf(cands[11], sizeof(cands[11]), "%s\\spv3_maps\\maps", mr);
	snprintf(cands[12], sizeof(cands[12]), "%s\\GAME MAPS\\spv3_maps", suite_root);
	snprintf(cands[13], sizeof(cands[13]), "%s\\GAME MAPS\\spv3_maps\\maps", suite_root);
	snprintf(cands[14], sizeof(cands[14]), "%s\\spv3_maps", suite_root);
	snprintf(cands[15], sizeof(cands[15]), "%s\\spv3_maps\\maps", suite_root);

	for (i = 0; i < 16; i++)
	{
		if (dir_has_spv3_maps(cands[i]))
		{
			if (out_dir && cap > 0)
				snprintf(out_dir, cap, "%s", cands[i]);
			return 1;
		}
	}
	if (out_dir && cap > 0)
		snprintf(out_dir, cap, "%s\\spv34_maps", def_root);
	return 0;
}

static int resolve_effective_stubbs_dir(
	const char *suite_root,
	const struct fs_config *cfg,
	const char *maps_root,
	char *out_dir,
	size_t cap)
{
	char def_root[600];
	char cands[3][600];
	int i;

	join_suite_path(suite_root, (cfg && cfg->maps_dir[0]) ? cfg->maps_dir : "GAME MAPS", def_root, sizeof(def_root));
	snprintf(cands[0], sizeof(cands[0]), "%s\\stubbs_maps", def_root);
	snprintf(cands[1], sizeof(cands[1]), "%s\\stubbs_maps", (maps_root && maps_root[0]) ? maps_root : def_root);
	snprintf(cands[2], sizeof(cands[2]), "%s\\GAME MAPS\\stubbs_maps", suite_root);
	for (i = 0; i < 3; i++)
	{
		if (has_any_file_pattern(cands[i], "*.map"))
		{
			if (out_dir && cap > 0)
				snprintf(out_dir, cap, "%s", cands[i]);
			return 1;
		}
	}
	if (out_dir && cap > 0)
		snprintf(out_dir, cap, "%s\\stubbs_maps", def_root);
	return 0;
}

static void derive_parent_dir(const char *file_path, char *out_dir, size_t cap)
{
	const char *sl;
	size_t n;
	if (!out_dir || !cap) return;
	out_dir[0] = '\0';
	if (!file_path || !file_path[0]) return;
	sl = strrchr(file_path, '\\');
	if (!sl) sl = strrchr(file_path, '/');
	if (sl && sl > file_path)
	{
		n = (size_t)(sl - file_path);
		if (n >= cap) n = cap - 1;
		memcpy(out_dir, file_path, n);
		out_dir[n] = '\0';
	}
	else
		snprintf(out_dir, cap, ".");
}

int fs_edition_link_existing(int edition_idx, const char *exe_path, struct fs_config *cfg)
{
	if (!cfg || edition_idx < 0 || edition_idx >= FS_EDITION_COUNT || !exe_path || !exe_path[0])
		return 0;
	if (!file_exists_a(exe_path))
		return 0;
	snprintf(cfg->linked_exe_path[edition_idx], sizeof(cfg->linked_exe_path[edition_idx]), "%s", exe_path);
	fs_edition_set_visible(edition_idx, cfg, 1);
	return 1;
}

int fs_edition_unlink(int edition_idx, struct fs_config *cfg)
{
	if (!cfg || edition_idx < 0 || edition_idx >= FS_EDITION_COUNT)
		return 0;
	cfg->linked_exe_path[edition_idx][0] = '\0';
	return 1;
}

int fs_edition_clean_beta_available(int ed_idx, const char *suite_root, char *out_exe, size_t out_cap)
{
	char exe[640];
	if (out_exe && out_cap > 0) out_exe[0] = '\0';
	if (!suite_root || !suite_root[0]) return 0;
	if (ed_idx == FS_ED_FABERH3)
		snprintf(exe, sizeof(exe), "%s\\Suite\\FaberH3\\Clean\\FaberH3.exe", suite_root);
	else if (ed_idx == FS_ED_FABERODST)
		snprintf(exe, sizeof(exe), "%s\\Suite\\FaberODST\\Clean\\FaberODST.exe", suite_root);
	else
		return 0;
	if (!file_exists_a(exe))
		return 0;
	if (out_exe && out_cap > 0)
		snprintf(out_exe, out_cap, "%s", exe);
	return 1;
}

int fs_edition_decomp_available(int ed_idx, const char *suite_root, char *out_exe, size_t out_cap)
{
	char exe[640];
	if (out_exe && out_cap > 0) out_exe[0] = '\0';
	if (!suite_root || !suite_root[0]) return 0;
	if (ed_idx == FS_ED_FABERH3)
		snprintf(exe, sizeof(exe), "%s\\Suite\\FaberH3\\Decomp\\halo3_native.exe", suite_root);
	else if (ed_idx == FS_ED_FABERODST)
		snprintf(exe, sizeof(exe), "%s\\Suite\\FaberODST\\Decomp\\odst_native.exe", suite_root);
	else if (ed_idx == FS_ED_FABERHR)
		snprintf(exe, sizeof(exe), "%s\\Suite\\FaberHR\\Decomp\\reach_native.exe", suite_root);
	else
		return 0;
	if (!file_exists_a(exe))
		return 0;
	if (out_exe && out_cap > 0)
		snprintf(out_exe, out_cap, "%s", exe);
	return 1;
}

void fs_editions_refresh_status(
	const char *suite_root,
	const struct fs_config *cfg,
	struct fs_edition_runtime out_rt[FS_EDITION_COUNT])
{
	char maps_root[600], ui_map[600], spv3_sub[600], stubbs_sub[600];
	int has_xbox_maps, has_spv3_maps, has_stubbs_maps;
	int i;

	resolve_effective_maps_root(suite_root, cfg, maps_root, sizeof(maps_root));
	snprintf(ui_map, sizeof(ui_map), "%s\\maps\\ui.map", maps_root);

	has_xbox_maps = file_exists_a(ui_map);
	has_spv3_maps = resolve_effective_spv3_dir(suite_root, cfg, maps_root, spv3_sub, sizeof(spv3_sub));
	has_stubbs_maps = resolve_effective_stubbs_dir(suite_root, cfg, maps_root, stubbs_sub, sizeof(stubbs_sub));

	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		const struct fs_edition_desc *ed = &k_editions[i];
		struct fs_edition_runtime *rt = &out_rt[i];
		char dir[600], exe[600];
		char prev_latest[64];
		int prev_upd = rt->update_available;

		snprintf(prev_latest, sizeof(prev_latest), "%s", rt->latest_version);
		memset(rt, 0, sizeof(*rt));
		snprintf(rt->latest_version, sizeof(rt->latest_version), "%s", prev_latest);
		rt->update_available = prev_upd;

		if (cfg && cfg->linked_exe_path[i][0] && file_exists_a(cfg->linked_exe_path[i]))
		{
			snprintf(exe, sizeof(exe), "%s", cfg->linked_exe_path[i]);
			derive_parent_dir(exe, dir, sizeof(dir));
			rt->exe_present = 1;
			rt->is_linked = 1;
		}
		else
		{
			join_suite_path(suite_root, ed->install_subdir, dir, sizeof(dir));
			rt->exe_present = resolve_edition_exe_path(ed, dir, exe, sizeof(exe));
		}
		snprintf(rt->resolved_dir, sizeof(rt->resolved_dir), "%s", dir);
		rt->visible = fs_edition_is_visible(i, cfg);

		if (i == FS_ED_SPV3)
			rt->data_ready = has_spv3_maps ? 1 : 0;
		else if (i == FS_ED_STUBBS)
			rt->data_ready = (has_xbox_maps && has_stubbs_maps) ? 1 : 0;
		else if (i == FS_ED_MANTLECS || i == FS_ED_FABERTHEATER)
			rt->data_ready = 1;
		else if (i >= FS_ED_FABERH2 && i <= FS_ED_FABERHR)
		{
			char src_buf[16], dir_buf[600], ver_path[640], ver_txt[64] = "";
			int has_xb = 0, has_mc = 0;
			FILE *vf;
			if (fs_edition_is_wip(i))
			{
				rt->data_ready = 0;
				rt->installed = 0;
				rt->exe_present = 0;
				rt->update_available = 0;
				snprintf(rt->installed_version, sizeof(rt->installed_version), "WIP");
				snprintf(rt->status_label, sizeof(rt->status_label), "WIP");
				continue;
			}
			fs_resolve_nextgen_content(i, suite_root, cfg, src_buf, sizeof(src_buf), dir_buf, sizeof(dir_buf), &has_xb, &has_mc);
			/* Placeholder/wrapper launcher can always open so players can import ISO / detect MCC / test CGNAT */
			rt->data_ready = 1;
			{
				const char *pv = (i == FS_ED_FABERH3) ? (cfg ? cfg->h3_play_variant : "")
				               : (i == FS_ED_FABERODST) ? (cfg ? cfg->odst_play_variant : "")
				               : (i == FS_ED_FABERHR) ? (cfg ? cfg->hr_play_variant : "") : "";
				int use_decomp = (pv[0] && _stricmp(pv, "decomp") == 0);
				int use_clean = ((i == FS_ED_FABERH3 && cfg && cfg->h3_clean_beta) ||
				                 (i == FS_ED_FABERODST && cfg && cfg->odst_clean_beta));
				char decomp_exe[640] = "";
				char clean_exe[640] = "";
				if (use_decomp && fs_edition_decomp_available(i, suite_root, decomp_exe, sizeof(decomp_exe)))
				{
					char ddir[640], dver_path[680], dver_txt[64] = "";
					FILE *dvf;
					derive_parent_dir(decomp_exe, ddir, sizeof(ddir));
					snprintf(rt->resolved_dir, sizeof(rt->resolved_dir), "%s", ddir);
					rt->exe_present = 1;
					rt->installed = 1;
					snprintf(dver_path, sizeof(dver_path), "%s\\version.txt", ddir);
					dvf = fopen(dver_path, "r");
					if (dvf)
					{
						if (fgets(dver_txt, (int)sizeof(dver_txt), dvf))
						{
							size_t dvn = strlen(dver_txt);
							while (dvn > 0 && (dver_txt[dvn - 1] == '\r' || dver_txt[dvn - 1] == '\n' || dver_txt[dvn - 1] == ' ' || dver_txt[dvn - 1] == '\t'))
								dver_txt[--dvn] = '\0';
						}
						fclose(dvf);
					}
					if (dver_txt[0])
						snprintf(rt->installed_version, sizeof(rt->installed_version), "%s%s (MIT DECOMP)",
							(dver_txt[0] == 'v' || dver_txt[0] == 'V') ? "" : "v", dver_txt);
					else
						snprintf(rt->installed_version, sizeof(rt->installed_version), "v0.5.6 (MIT DECOMP)");
					snprintf(rt->status_label, sizeof(rt->status_label), has_xb ? "DECOMP READY" : "IMPORT ISO");
					continue;
				}
				if (use_clean && fs_edition_clean_beta_available(i, suite_root, clean_exe, sizeof(clean_exe)))
				{
					char cdir[640], cver_path[680], cver_txt[64] = "";
					FILE *cvf;
					derive_parent_dir(clean_exe, cdir, sizeof(cdir));
					snprintf(rt->resolved_dir, sizeof(rt->resolved_dir), "%s", cdir);
					rt->exe_present = 1;
					rt->installed = 1;
					snprintf(cver_path, sizeof(cver_path), "%s\\version.txt", cdir);
					cvf = fopen(cver_path, "r");
					if (cvf)
					{
						if (fgets(cver_txt, (int)sizeof(cver_txt), cvf))
						{
							size_t cvn = strlen(cver_txt);
							while (cvn > 0 && (cver_txt[cvn - 1] == '\r' || cver_txt[cvn - 1] == '\n' || cver_txt[cvn - 1] == ' ' || cver_txt[cvn - 1] == '\t'))
								cver_txt[--cvn] = '\0';
						}
						fclose(cvf);
					}
					if (cver_txt[0])
						snprintf(rt->installed_version, sizeof(rt->installed_version), "%s%s (CLEAN BETA)",
							(cver_txt[0] == 'v' || cver_txt[0] == 'V') ? "" : "v", cver_txt);
					else
						snprintf(rt->installed_version, sizeof(rt->installed_version), "v1.0.0 (CLEAN BETA)");
					snprintf(rt->status_label, sizeof(rt->status_label), "CLEAN BETA");
					continue;
				}
			}
			rt->installed = rt->exe_present ? 1 : 0;
			if (!rt->exe_present)
			{
				if (ed->github_repo && ed->github_repo[0])
				{
					snprintf(rt->installed_version, sizeof(rt->installed_version), "not installed");
					snprintf(rt->status_label, sizeof(rt->status_label), "INSTALL");
				}
				else
				{
					snprintf(rt->installed_version, sizeof(rt->installed_version), "v0.1.0");
					snprintf(rt->status_label, sizeof(rt->status_label), "MISSING EXE");
				}
				continue;
			}
			snprintf(ver_path, sizeof(ver_path), "%s\\version.txt", dir);
			vf = fopen(ver_path, "r");
			if (vf)
			{
				if (fgets(ver_txt, (int)sizeof(ver_txt), vf))
				{
					size_t vn = strlen(ver_txt);
					while (vn > 0 && (ver_txt[vn - 1] == '\r' || ver_txt[vn - 1] == '\n' || ver_txt[vn - 1] == ' ' || ver_txt[vn - 1] == '\t'))
						ver_txt[--vn] = '\0';
				}
				fclose(vf);
			}
			if (ver_txt[0])
			{
				if (ver_txt[0] == 'v' || ver_txt[0] == 'V')
					snprintf(rt->installed_version, sizeof(rt->installed_version), "%s", ver_txt);
				else
					snprintf(rt->installed_version, sizeof(rt->installed_version), "v%s", ver_txt);
			}
			else if (!fs_edition_read_json_version(dir, rt->installed_version, sizeof(rt->installed_version)))
			{
				snprintf(rt->installed_version, sizeof(rt->installed_version), "v0.1.0");
			}
			if (rt->update_available && rt->latest_version[0])
				snprintf(rt->status_label, sizeof(rt->status_label), "UPDATE %s", rt->latest_version);
			else if (_stricmp(src_buf, "mcc") == 0)
				snprintf(rt->status_label, sizeof(rt->status_label), "MCC READY");
			else if (_stricmp(src_buf, "xbox") == 0)
				snprintf(rt->status_label, sizeof(rt->status_label), "XBOX READY");
			else
				snprintf(rt->status_label, sizeof(rt->status_label), "LAUNCHER");
			continue;
		}
		else
			rt->data_ready = has_xbox_maps ? 1 : 0;

		rt->installed = rt->exe_present ? 1 : 0;
		if (!ed->is_external)
		{
			snprintf(rt->installed_version, sizeof(rt->installed_version), "v%s", FABERSUITE_VERSION_STRING);
			if (!rt->exe_present)
				snprintf(rt->status_label, sizeof(rt->status_label), "MISSING EXE");
			else if (!rt->data_ready)
				snprintf(rt->status_label, sizeof(rt->status_label), "SETUP MAPS");
			else
				snprintf(rt->status_label, sizeof(rt->status_label), "READY");
		}
		else
		{
			if (!rt->exe_present)
			{
				snprintf(rt->installed_version, sizeof(rt->installed_version), "not installed");
				snprintf(rt->status_label, sizeof(rt->status_label), "UNINSTALLED");
			}
			else
			{
				if (!fs_edition_read_json_version(dir, rt->installed_version, sizeof(rt->installed_version)))
					snprintf(rt->installed_version, sizeof(rt->installed_version), rt->is_linked ? "linked" : "installed");
				if (rt->update_available && rt->latest_version[0])
					snprintf(rt->status_label, sizeof(rt->status_label), "UPDATE %s", rt->latest_version);
				else if (!rt->data_ready)
					snprintf(rt->status_label, sizeof(rt->status_label), "SETUP MAPS");
				else if (rt->is_linked)
					snprintf(rt->status_label, sizeof(rt->status_label), "LINKED");
				else
					snprintf(rt->status_label, sizeof(rt->status_label), "%s", rt->installed_version);
			}
		}
	}
}

/* Safe ZIP validation and atomic extraction via .partial. */

static uint16_t z_r16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t z_r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static void ensure_dirs_recursive(const char *path, int is_file_path)
{
#ifdef _WIN32
	char tmp[600];
	size_t i;
	snprintf(tmp, sizeof(tmp), "%s", path);
	for (i = 0; tmp[i]; i++)
	{
		if (tmp[i] == '/') tmp[i] = '\\';
		if (tmp[i] == '\\' && i > 2)
		{
			tmp[i] = '\0';
			CreateDirectoryA(tmp, NULL);
			tmp[i] = '\\';
		}
	}
	if (!is_file_path)
		CreateDirectoryA(tmp, NULL);
#else
	(void)path; (void)is_file_path;
#endif
}

static int zip_name_is_safe(const char *name)
{
	if (!name || !name[0])
		return 0;
	if (name[0] == '/' || name[0] == '\\')
		return 0;
	if (isalpha((unsigned char)name[0]) && name[1] == ':')
		return 0;
	if (strchr(name, ':') != NULL)
		return 0;
	if (strstr(name, "..") != NULL)
	{
		/* Reject any '..' path segment */
		const char *p = name;
		while (*p)
		{
			if (p[0] == '.' && p[1] == '.' && (p[2] == '\0' || p[2] == '/' || p[2] == '\\'))
				return 0;
			while (*p && *p != '/' && *p != '\\') p++;
			while (*p == '/' || *p == '\\') p++;
		}
	}
	return 1;
}

static int zip_is_user_preserved_rel(const char *rel)
{
	if (_stricmp(rel, "config.toml") == 0)
		return 1;
	if (_strnicmp(rel, "saves/", 6) == 0 || _strnicmp(rel, "saves\\", 6) == 0)
		return 1;
	if (_strnicmp(rel, "maps/", 5) == 0 || _strnicmp(rel, "maps\\", 5) == 0)
		return 1;
	if (_strnicmp(rel, "custom_maps/", 12) == 0 || _strnicmp(rel, "custom_maps\\", 12) == 0)
		return 1;
	if (_strnicmp(rel, "mcc_maps/", 9) == 0 || _strnicmp(rel, "mcc_maps\\", 9) == 0)
		return 1;
	if (_strnicmp(rel, "Faber_data/forge_maps/", 22) == 0 || _strnicmp(rel, "Faber_data\\forge_maps\\", 22) == 0)
		return 1;
	if (_strnicmp(rel, "Faber_data/custom_tags/", 23) == 0 || _strnicmp(rel, "Faber_data\\custom_tags\\", 23) == 0)
		return 1;
	if (_strnicmp(rel, "OpenForge/projects/", 19) == 0 || _strnicmp(rel, "OpenForge\\projects\\", 19) == 0)
		return 1;
	if (_strnicmp(rel, "OpenForge/packs/", 16) == 0 || _strnicmp(rel, "OpenForge\\packs\\", 16) == 0)
		return 1;
	return 0;
}

static int zip_name_has_allowed_ext(const char *rel, const char *const *allowed_exts)
{
	int i;
	size_t rlen;
	if (!allowed_exts) return 1;
	if (!rel || !rel[0]) return 0;
	rlen = strlen(rel);
	for (i = 0; allowed_exts[i]; i++)
	{
		size_t elen = strlen(allowed_exts[i]);
		if (rlen >= elen && _stricmp(rel + rlen - elen, allowed_exts[i]) == 0)
			return 1;
	}
	return 0;
}

static void rm_tree_partial(const char *dir_path)
{
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE h;
	char pat[640], sub[640];
	if (!dir_path || !dir_path[0]) return;
	snprintf(pat, sizeof(pat), "%s\\*", dir_path);
	h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
				continue;
			snprintf(sub, sizeof(sub), "%s\\%s", dir_path, fd.cFileName);
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				rm_tree_partial(sub);
			else
				DeleteFileA(sub);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	RemoveDirectoryA(dir_path);
#else
	(void)dir_path;
#endif
}

static int fs_zip_extract_internal(
	const char *zip_path,
	const char *dest_dir,
	const char *stage_label,
	const char *required_entry_opt,
	const char *fallback_required_opt,
	const char *const *allowed_exts_opt,
	unsigned long long max_total_bytes,
	int preserve_user_files,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz)
{
	FILE *zf;
	long fsz, scan_start;
	uint8_t *tail;
	long tail_len, pos;
	uint32_t cd_off = 0, cd_sz = 0;
	uint16_t cd_entries = 0;
	uint8_t *cd_buf;
	int has_required = ((required_entry_opt && required_entry_opt[0]) ||
		(fallback_required_opt && fallback_required_opt[0])) ? 1 : 0;
	int found_eocd = 0, found_required = has_required ? 0 : 1;
	int total_files = 0, files_done = 0;
	unsigned long long bytes_total = 0, bytes_done = 0;
	char prefix_strip[128] = "";
	char partial_dir[600];
	uint32_t p;

	if (err_buf && err_sz) err_buf[0] = '\0';
	if (!zip_path || !zip_path[0] || !dest_dir || !dest_dir[0])
	{
		if (err_buf) snprintf(err_buf, err_sz, "Invalid arguments");
		return 0;
	}

	zf = fopen(zip_path, "rb");
	if (!zf)
	{
		if (err_buf) snprintf(err_buf, err_sz, "Cannot open archive");
		return 0;
	}
	fseek(zf, 0, SEEK_END);
	fsz = ftell(zf);
	if (fsz < 22 || fsz > 700L * 1024L * 1024L)
	{
		fclose(zf);
		if (err_buf) snprintf(err_buf, err_sz, "Unsupported ZIP size");
		return 0;
	}

	tail_len = (fsz < 65560L) ? fsz : 65560L;
	scan_start = fsz - tail_len;
	fseek(zf, scan_start, SEEK_SET);
	tail = (uint8_t *)malloc((size_t)tail_len);
	if (!tail || fread(tail, 1, (size_t)tail_len, zf) != (size_t)tail_len)
	{
		free(tail); fclose(zf);
		if (err_buf) snprintf(err_buf, err_sz, "Failed reading ZIP footer");
		return 0;
	}
	for (pos = tail_len - 22; pos >= 0; pos--)
	{
		if (tail[pos] == 0x50 && tail[pos + 1] == 0x4B && tail[pos + 2] == 0x05 && tail[pos + 3] == 0x06)
		{
			cd_entries = z_r16(tail + pos + 10);
			cd_sz = z_r32(tail + pos + 12);
			cd_off = z_r32(tail + pos + 16);
			found_eocd = 1;
			break;
		}
	}
	free(tail);

	if (!found_eocd || cd_sz == 0 || (long)cd_off + (long)cd_sz > fsz || cd_entries == 0)
	{
		fclose(zf);
		if (err_buf) snprintf(err_buf, err_sz, "Invalid or empty ZIP central directory");
		return 0;
	}

	cd_buf = (uint8_t *)malloc(cd_sz);
	if (!cd_buf || fseek(zf, (long)cd_off, SEEK_SET) != 0 || fread(cd_buf, 1, cd_sz, zf) != cd_sz)
	{
		free(cd_buf); fclose(zf);
		if (err_buf) snprintf(err_buf, err_sz, "Failed reading ZIP central directory");
		return 0;
	}

	/* Pass 1: Validate ALL entries (no traversal, extension allowlist, size limit, required basename, single wrapper prefix) */
	for (p = 0; p + 46u <= cd_sz; )
	{
		uint16_t nlen, xlen, clen;
		uint32_t uncomp_sz;
		char name[512];
		const char *base;
		if (z_r32(cd_buf + p) != 0x02014B50u)
			break;
		uncomp_sz = z_r32(cd_buf + p + 24);
		nlen = z_r16(cd_buf + p + 28);
		xlen = z_r16(cd_buf + p + 30);
		clen = z_r16(cd_buf + p + 32);
		if (p + 46u + nlen + xlen + clen > cd_sz || nlen >= sizeof(name))
		{
			free(cd_buf); fclose(zf);
			if (err_buf) snprintf(err_buf, err_sz, "Corrupt ZIP entry");
			return 0;
		}
		memcpy(name, cd_buf + p + 46u, nlen);
		name[nlen] = '\0';
		if (!zip_name_is_safe(name))
		{
			free(cd_buf); fclose(zf);
			if (err_buf) snprintf(err_buf, err_sz, "Unsafe path in ZIP: %s", name);
			return 0;
		}
		if (nlen > 0 && name[nlen - 1] != '/' && name[nlen - 1] != '\\')
		{
			if (!zip_name_has_allowed_ext(name, allowed_exts_opt))
			{
				free(cd_buf); fclose(zf);
				if (err_buf) snprintf(err_buf, err_sz, "Disallowed file type in ZIP: %s", name);
				return 0;
			}
			total_files++;
			bytes_total += (unsigned long long)uncomp_sz;
			if (max_total_bytes > 0ULL && bytes_total > max_total_bytes)
			{
				free(cd_buf); fclose(zf);
				if (err_buf) snprintf(err_buf, err_sz, "Archive exceeds maximum allowed uncompressed size");
				return 0;
			}
		}
		{
			const char *b_f = strrchr(name, '/');
			const char *b_b = strrchr(name, '\\');
			base = (b_f && (!b_b || b_f > b_b)) ? (b_f + 1) : (b_b ? (b_b + 1) : name);
		}
		if ((required_entry_opt && required_entry_opt[0] && _stricmp(base, required_entry_opt) == 0) ||
			(fallback_required_opt && fallback_required_opt[0] && _stricmp(base, fallback_required_opt) == 0))
		{
			found_required = 1;
			if (base > name && prefix_strip[0] == '\0')
			{
				size_t plen = (size_t)(base - name);
				if (plen < sizeof(prefix_strip))
				{
					memcpy(prefix_strip, name, plen);
					prefix_strip[plen] = '\0';
				}
			}
		}
		p += 46u + nlen + xlen + clen;
	}

	if (!found_required)
	{
		const char *req_lbl = (required_entry_opt && required_entry_opt[0]) ? required_entry_opt : fallback_required_opt;
		free(cd_buf); fclose(zf);
		if (err_buf) snprintf(err_buf, err_sz, "Archive does not contain expected %s", req_lbl ? req_lbl : "entry");
		return 0;
	}

	snprintf(partial_dir, sizeof(partial_dir), "%s\\.partial", dest_dir);
	rm_tree_partial(partial_dir);
	ensure_dirs_recursive(partial_dir, 0);

	/* Pass 2: Extract safely into .partial first, then move atomically into dest_dir */
	for (p = 0; p + 46u <= cd_sz; )
	{
		uint16_t method, nlen, xlen, clen, lfh_nlen, lfh_xlen;
		uint32_t comp_sz, uncomp_sz, lfh_off;
		char name[512];
		const char *rel;
		uint8_t lfh[30];
		uint8_t *comp = NULL, *raw = NULL;
		char out_part[600];
		FILE *of;

		if (cancel_flag && *cancel_flag)
		{
			free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Installation cancelled");
			return 0;
		}
		if (z_r32(cd_buf + p) != 0x02014B50u)
			break;
		method = z_r16(cd_buf + p + 10);
		comp_sz = z_r32(cd_buf + p + 20);
		uncomp_sz = z_r32(cd_buf + p + 24);
		nlen = z_r16(cd_buf + p + 28);
		xlen = z_r16(cd_buf + p + 30);
		clen = z_r16(cd_buf + p + 32);
		lfh_off = z_r32(cd_buf + p + 42);
		memcpy(name, cd_buf + p + 46u, nlen);
		name[nlen] = '\0';
		p += 46u + nlen + xlen + clen;

		if (name[nlen - 1] == '/' || name[nlen - 1] == '\\')
			continue;

		rel = name;
		if (prefix_strip[0] && _strnicmp(name, prefix_strip, strlen(prefix_strip)) == 0)
			rel = name + strlen(prefix_strip);
		if (!rel[0])
			continue;

		if (progress_cb)
		{
			struct fs_import_progress pr;
			memset(&pr, 0, sizeof(pr));
			snprintf(pr.stage, sizeof(pr.stage), "Extracting %s...", stage_label ? stage_label : "archive");
			snprintf(pr.current_file, sizeof(pr.current_file), "%s", rel);
			pr.files_done = files_done;
			pr.files_total = total_files;
			pr.bytes_done = bytes_done;
			pr.bytes_total = bytes_total;
			pr.fraction = (bytes_total > 0ULL) ? (float)((double)bytes_done / (double)bytes_total)
				: (total_files > 0 ? (float)files_done / (float)total_files : 0.0f);
			progress_cb(&pr, progress_user);
		}

		snprintf(out_part, sizeof(out_part), "%s\\%s", dest_dir, rel);
		if (preserve_user_files && zip_is_user_preserved_rel(rel) && file_exists_a(out_part))
		{
			files_done++;
			bytes_done += (unsigned long long)uncomp_sz;
			continue;
		}

		if (uncomp_sz > 256u * 1024u * 1024u || (long)lfh_off + 30 > fsz ||
			fseek(zf, (long)lfh_off, SEEK_SET) != 0 || fread(lfh, 1, 30, zf) != 30 ||
			z_r32(lfh) != 0x04034B50u)
		{
			free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Corrupt ZIP local header: %s", rel);
			return 0;
		}
		lfh_nlen = z_r16(lfh + 26);
		lfh_xlen = z_r16(lfh + 28);
		if (fseek(zf, (long)lfh_off + 30 + lfh_nlen + lfh_xlen, SEEK_SET) != 0)
		{
			free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			return 0;
		}
		comp = (uint8_t *)malloc(comp_sz ? comp_sz : 1u);
		raw = (uint8_t *)malloc(uncomp_sz ? uncomp_sz : 1u);
		if (!comp || !raw || (comp_sz > 0 && fread(comp, 1, comp_sz, zf) != comp_sz))
		{
			free(comp); free(raw); free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Read error extracting %s", rel);
			return 0;
		}
		if (method == 0)
		{
			if (comp_sz != uncomp_sz)
			{
				free(comp); free(raw); free(cd_buf); fclose(zf);
				rm_tree_partial(partial_dir);
				return 0;
			}
			memcpy(raw, comp, uncomp_sz);
		}
		else if (method == 8)
		{
			z_stream zs;
			int zrc;
			memset(&zs, 0, sizeof(zs));
			zs.next_in = (Bytef *)comp;
			zs.avail_in = (uInt)comp_sz;
			zs.next_out = (Bytef *)raw;
			zs.avail_out = (uInt)uncomp_sz;
			if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
			{
				free(comp); free(raw); free(cd_buf); fclose(zf);
				rm_tree_partial(partial_dir);
				return 0;
			}
			zrc = inflate(&zs, Z_FINISH);
			inflateEnd(&zs);
			if (zrc != Z_STREAM_END || (uint32_t)zs.total_out != uncomp_sz)
			{
				free(comp); free(raw); free(cd_buf); fclose(zf);
				rm_tree_partial(partial_dir);
				if (err_buf) snprintf(err_buf, err_sz, "Inflate failed for %s", rel);
				return 0;
			}
		}
		else
		{
			free(comp); free(raw); free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Unsupported ZIP compression (%u)", (unsigned)method);
			return 0;
		}
		free(comp);
		comp = NULL;

		if (snprintf(out_part, sizeof(out_part), "%s\\%s", partial_dir, rel) >= (int)sizeof(out_part))
		{
			free(raw); free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Archive path too long");
			return 0;
		}
		ensure_dirs_recursive(out_part, 1);
		of = fopen(out_part, "wb");
		if (!of || (uncomp_sz > 0 && fwrite(raw, 1, uncomp_sz, of) != uncomp_sz))
		{
			if (of) fclose(of);
			free(raw); free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Write failed for %s", rel);
			return 0;
		}
		fclose(of);
		free(raw);
		files_done++;
		bytes_done += (unsigned long long)uncomp_sz;
	}

	if (progress_cb)
	{
		struct fs_import_progress pr;
		memset(&pr, 0, sizeof(pr));
		snprintf(pr.stage, sizeof(pr.stage), "Finalizing %s files...", stage_label ? stage_label : "archive");
		pr.files_done = total_files;
		pr.files_total = total_files;
		pr.bytes_done = bytes_total;
		pr.bytes_total = bytes_total;
		pr.fraction = 1.0f;
		progress_cb(&pr, progress_user);
	}

	/* Pass 3: Commit staged files from .partial -> dest_dir */
	for (p = 0; p + 46u <= cd_sz; )
	{
		uint16_t nlen = z_r16(cd_buf + p + 28);
		uint16_t xlen = z_r16(cd_buf + p + 30);
		uint16_t clen = z_r16(cd_buf + p + 32);
		char name[512];
		const char *rel;
		char src_p[600], dst_p[600];
		if (z_r32(cd_buf + p) != 0x02014B50u)
			break;
		memcpy(name, cd_buf + p + 46u, nlen);
		name[nlen] = '\0';
		p += 46u + nlen + xlen + clen;
		if (name[nlen - 1] == '/' || name[nlen - 1] == '\\')
			continue;
		rel = name;
		if (prefix_strip[0] && _strnicmp(name, prefix_strip, strlen(prefix_strip)) == 0)
			rel = name + strlen(prefix_strip);
		if (!rel[0])
			continue;
		if (snprintf(src_p, sizeof(src_p), "%s\\%s", partial_dir, rel) >= (int)sizeof(src_p) ||
			snprintf(dst_p, sizeof(dst_p), "%s\\%s", dest_dir, rel) >= (int)sizeof(dst_p))
		{
			free(cd_buf); fclose(zf);
			rm_tree_partial(partial_dir);
			if (err_buf) snprintf(err_buf, err_sz, "Archive path exceeds MAX_PATH");
			return 0;
		}
		if (file_exists_a(src_p))
		{
			int mv_ok = 0;
			ensure_dirs_recursive(dst_p, 1);
#ifdef _WIN32
			mv_ok = MoveFileExA(src_p, dst_p, MOVEFILE_REPLACE_EXISTING) ? 1 : 0;
#else
			mv_ok = (rename(src_p, dst_p) == 0) ? 1 : 0;
#endif
			if (!mv_ok)
			{
				free(cd_buf); fclose(zf);
				rm_tree_partial(partial_dir);
				if (err_buf) snprintf(err_buf, err_sz, "Failed moving extracted file: %s", rel);
				return 0;
			}
		}
	}

	free(cd_buf);
	fclose(zf);
	rm_tree_partial(partial_dir);
	return 1;
}

int fs_zip_extract_checked(
	const char *zip_path,
	const char *dest_dir,
	const char *required_entry_opt,
	const char *const *allowed_exts_opt,
	unsigned long long max_total_bytes,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz)
{
	return fs_zip_extract_internal(
		zip_path, dest_dir, "archive",
		required_entry_opt, NULL, allowed_exts_opt, max_total_bytes, 0,
		progress_cb, progress_user, cancel_flag, err_buf, err_sz);
}

int fs_zip_validate_and_install_edition_ex(
	int edition_idx,
	const char *zip_path,
	const char *suite_root,
	const char *version_opt,
	fs_import_progress_fn progress_cb,
	void *progress_user,
	volatile long *cancel_flag,
	char *err_buf,
	size_t err_sz)
{
	const struct fs_edition_desc *ed = fs_editions_get(edition_idx);
	char dest_dir[600];

	if (!ed || !suite_root || !suite_root[0])
	{
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "Invalid arguments");
		return 0;
	}
	join_suite_path(suite_root, ed->install_subdir, dest_dir, sizeof(dest_dir));
	if (!fs_zip_extract_internal(zip_path, dest_dir, ed->title, ed->exe_name, ed->fallback_exe_name, NULL, 0ULL, 1,
		progress_cb, progress_user, cancel_flag, err_buf, err_sz))
	{
		return 0;
	}
	fs_edition_write_json(dest_dir, ed, (version_opt && version_opt[0]) ? version_opt : "local-zip");
	fs_migrator_run_app_dir(dest_dir, ed->slug, FS_APP_LAYOUT_VERSION, NULL, 0);
	return 1;
}

int fs_zip_validate_and_install_edition(
	int edition_idx,
	const char *zip_path,
	const char *suite_root,
	const char *version_opt,
	char *err_buf,
	size_t err_sz)
{
	return fs_zip_validate_and_install_edition_ex(
		edition_idx, zip_path, suite_root, version_opt, NULL, NULL, NULL, err_buf, err_sz);
}

int fs_edition_uninstall_external(int edition_idx, const char *suite_root)
{
	const struct fs_edition_desc *ed = fs_editions_get(edition_idx);
	char dir[600], exe[600], fb_exe[600], json_p[600];
	if (!ed || !ed->is_external || !suite_root)
		return 0;
	join_suite_path(suite_root, ed->install_subdir, dir, sizeof(dir));
	snprintf(exe, sizeof(exe), "%s\\%s", dir, ed->exe_name);
	snprintf(json_p, sizeof(json_p), "%s\\edition.json", dir);
	remove(exe);
	if (ed->fallback_exe_name && ed->fallback_exe_name[0])
	{
		snprintf(fb_exe, sizeof(fb_exe), "%s\\%s", dir, ed->fallback_exe_name);
		remove(fb_exe);
	}
	remove(json_p);
	return 1;
}

/* Process supervisor. */

static void read_suite_gamertag(const char *suite_root, char *out, size_t cap)
{
	char path[600], line[160];
	FILE *fp;
	if (!out || !cap) return;
	out[0] = '\0';
	snprintf(path, sizeof(path), "%s\\Suite\\FaberLive_data\\profile_local.txt", suite_root);
	fp = fopen(path, "r");
	if (fp)
	{
		while (fgets(line, sizeof(line), fp))
		{
			size_t ln = strlen(line);
			while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
			if (strncmp(line, "gamertag=", 9) == 0 && line[9])
			{
				snprintf(out, cap, "%s", line + 9);
				break;
			}
		}
		fclose(fp);
	}
	if (!out[0])
	{
		snprintf(path, sizeof(path), "%s\\Suite\\FaberLive_data\\account_session.txt", suite_root);
		fp = fopen(path, "r");
		if (fp)
		{
			while (fgets(line, sizeof(line), fp))
			{
				size_t ln = strlen(line);
				while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
				if (strncmp(line, "profile_name=", 13) == 0 && line[13])
				{
					snprintf(out, cap, "%s", line + 13);
					break;
				}
			}
			fclose(fp);
		}
	}
	if (!out[0])
		snprintf(out, cap, "%s", "Spartan");
}

#ifdef _WIN32
static void clear_halo_env_vars(void);
static void read_suite_player_id(const char *id_abs, char *out_pid, size_t cap);
struct fs_hwnd_search
{
	DWORD pid;
	HWND best;
	long long best_score;
};

static BOOL CALLBACK enum_pid_hwnd_cb(HWND hwnd, LPARAM lp)
{
	struct fs_hwnd_search *s = (struct fs_hwnd_search *)lp;
	DWORD wpid = 0;
	RECT r;
	if (!IsWindowVisible(hwnd))
		return TRUE;
	if (GetWindow(hwnd, GW_OWNER) != NULL)
		return TRUE;
	GetWindowThreadProcessId(hwnd, &wpid);
	if (wpid == s->pid)
	{
		long long w = 0, h = 0, area = 0, score = 0;
		int has_title = (GetWindowTextLengthA(hwnd) > 0) ? 1 : 0;
		if (GetWindowRect(hwnd, &r))
		{
			w = (long long)(r.right - r.left);
			h = (long long)(r.bottom - r.top);
			if (w > 0 && h > 0)
				area = w * h;
		}
		if (has_title)
			score += 1000000000LL;
		if (w >= 160 && h >= 120)
			score += 100000000LL;
		score += area;
		if (score > s->best_score)
		{
			s->best_score = score;
			s->best = hwnd;
		}
	}
	return TRUE;
}

static HWND find_process_main_hwnd(DWORD pid)
{
	struct fs_hwnd_search s;
	if (pid == 0)
		return NULL;
	s.pid = pid;
	s.best = NULL;
	s.best_score = -1;
	EnumWindows(enum_pid_hwnd_cb, (LPARAM)&s);
	return s.best;
}

static int session_spawn_edition(
	struct fs_game_session *sess,
	int ed_idx,
	const char *args_opt,
	const char *suite_root,
	const struct fs_config *cfg,
	char *err_buf,
	size_t err_sz)
{
	const struct fs_edition_desc *ed;
	char dir[600], exe[600], maps_abs[600], shared_abs[600], id_abs[600], logs_dir[600], cache_dir[600];
	char cmd[2048];
	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	const char *use_args;

	int use_clean_beta = 0;
	int use_decomp = 0;

	if (!sess || ed_idx < 0 || ed_idx >= FS_EDITION_COUNT)
	{
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "Invalid edition index");
		return 0;
	}
	ed = &k_editions[ed_idx];
	use_args = (args_opt && args_opt[0]) ? args_opt : ed->default_args;

	if ((ed_idx == FS_ED_FABERH3 && cfg && _stricmp(cfg->h3_play_variant, "decomp") == 0) ||
	    (ed_idx == FS_ED_FABERODST && cfg && _stricmp(cfg->odst_play_variant, "decomp") == 0) ||
	    (ed_idx == FS_ED_FABERHR && cfg && _stricmp(cfg->hr_play_variant, "decomp") == 0))
	{
		const char *gname = (ed_idx == FS_ED_FABERH3) ? "FaberH3" : ((ed_idx == FS_ED_FABERODST) ? "FaberODST" : "FaberHR");
		const char *dexe = (ed_idx == FS_ED_FABERH3) ? "halo3_native.exe" : ((ed_idx == FS_ED_FABERODST) ? "odst_native.exe" : "reach_native.exe");
		use_decomp = 1;
		snprintf(dir, sizeof(dir), "%s\\Suite\\%s\\Decomp", suite_root, gname);
		snprintf(exe, sizeof(exe), "%s\\%s", dir, dexe);
		if (!file_exists_a(exe))
		{
			if (err_buf && err_sz)
				snprintf(err_buf, err_sz, "FaberBlamDecomp not staged in Suite\\%s\\Decomp", gname);
			return 0;
		}
	}
	else if ((ed_idx == FS_ED_FABERH3 && cfg && (cfg->h3_clean_beta || _stricmp(cfg->h3_play_variant, "xbox360") == 0)) ||
	    (ed_idx == FS_ED_FABERODST && cfg && (cfg->odst_clean_beta || _stricmp(cfg->odst_play_variant, "xbox360") == 0)))
	{
		use_clean_beta = 1;
		snprintf(dir, sizeof(dir), "%s\\Suite\\%s\\Clean",
			suite_root, (ed_idx == FS_ED_FABERH3) ? "FaberH3" : "FaberODST");
		snprintf(exe, sizeof(exe), "%s\\%s",
			dir, (ed_idx == FS_ED_FABERH3) ? "FaberH3.exe" : "FaberODST.exe");
		if (!file_exists_a(exe))
		{
			if (err_buf && err_sz)
				snprintf(err_buf, err_sz, "Clean Build (BETA) not staged in Suite\\%s\\Clean",
					(ed_idx == FS_ED_FABERH3) ? "FaberH3" : "FaberODST");
			return 0;
		}
	}
	else if (cfg && cfg->linked_exe_path[ed_idx][0] && file_exists_a(cfg->linked_exe_path[ed_idx]))
	{
		snprintf(exe, sizeof(exe), "%s", cfg->linked_exe_path[ed_idx]);
		derive_parent_dir(exe, dir, sizeof(dir));
	}
	else
	{
		join_suite_path(suite_root, ed->install_subdir, dir, sizeof(dir));
		resolve_edition_exe_path(ed, dir, exe, sizeof(exe));
	}
	if (!file_exists_a(exe))
	{
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "Executable not found: %s", exe);
		return 0;
	}

	resolve_effective_maps_root(suite_root, cfg, maps_abs, sizeof(maps_abs));
	join_suite_path(suite_root, (cfg && cfg->shared_forge_dir[0]) ? cfg->shared_forge_dir : "Suite\\SharedForge", shared_abs, sizeof(shared_abs));
	snprintf(id_abs, sizeof(id_abs), "%s\\Suite\\FaberLive_data\\device_identity.txt", suite_root);
	snprintf(logs_dir, sizeof(logs_dir), "%s\\logs", dir);
	snprintf(cache_dir, sizeof(cache_dir), "%s\\cache", dir);
	ensure_dirs_recursive(maps_abs, 0);
	{
		static const char *const k_map_subs[] = {
			"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps", "spv34_maps", "spv3_maps",
			"halo2_xbox", "halo3_xbox360", "halo3_odst_xbox360", "halo_reach_xbox360"
		};
		int si_sub;
		for (si_sub = 0; si_sub < 11; si_sub++)
		{
			char msub[600];
			snprintf(msub, sizeof(msub), "%s\\%s", maps_abs, k_map_subs[si_sub]);
			ensure_dirs_recursive(msub, 0);
		}
	}
	ensure_dirs_recursive(shared_abs, 0);
	ensure_dirs_recursive(id_abs, 1);
	ensure_dirs_recursive(logs_dir, 0);
	ensure_dirs_recursive(cache_dir, 0);

	/* Configure isolated environment for child edition */
	{
		int is_pure_xbox =
			(ed_idx == FS_ED_XBOX) ||
			(ed_idx == FS_ED_FABERH2 && cfg && _stricmp(cfg->h2_play_variant, "xbox") == 0) ||
			(ed_idx == FS_ED_FABERH3 && cfg && _stricmp(cfg->h3_play_variant, "xbox360") == 0) ||
			(ed_idx == FS_ED_FABERODST && cfg && _stricmp(cfg->odst_play_variant, "xbox360") == 0);
		int has_bridge = (!is_pure_xbox && ed->bridge_mode != FS_BRIDGE_NONE) ? 1 : 0;
		int exclusive_overlay = (!is_pure_xbox && ed->bridge_mode == FS_BRIDGE_EXCLUSIVE) ? 1 : 0;
		int theater_eligible = (!is_pure_xbox &&
			(ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_FABERH2 || ed_idx == FS_ED_FABERH3 ||
			 ed_idx == FS_ED_FABERODST || ed_idx == FS_ED_FABERHR || ed_idx == FS_ED_FABERTHEATER)) ? 1 : 0;
		SetEnvironmentVariableA("HALO_DATA_ROOT", maps_abs);
		SetEnvironmentVariableA("HALO_SAVE_ROOT", dir);
		SetEnvironmentVariableA("HALO_LOG_ROOT", logs_dir);
		SetEnvironmentVariableA("HALO_CACHE_ROOT", cache_dir);
		SetEnvironmentVariableA("HALO_FORGE_SHARED_ROOT", has_bridge ? shared_abs : NULL);
		if (theater_eligible)
		{
			char theater_abs[600];
			join_suite_path(suite_root, "Suite\\SharedTheater", theater_abs, sizeof(theater_abs));
			ensure_dirs_recursive(theater_abs, 0);
			SetEnvironmentVariableA("HALO_THEATER_SHARED_ROOT", theater_abs);
			SetEnvironmentVariableA("HALO_THEATER_AUTO_RECORD", (!cfg || cfg->theater_auto_record) ? "1" : "0");
		}
		else
		{
			SetEnvironmentVariableA("HALO_THEATER_SHARED_ROOT", NULL);
			SetEnvironmentVariableA("HALO_THEATER_AUTO_RECORD", NULL);
		}
		SetEnvironmentVariableA("HALO_EXTERNAL_LAUNCHPAD", (ed->bridge_mode != FS_BRIDGE_NONE) ? "1" : NULL);
		{
			DWORD launch_pid = sess->overlay_host_pid ? sess->overlay_host_pid : GetCurrentProcessId();
			char lpid_buf[24];
			snprintf(lpid_buf, sizeof(lpid_buf), "%lu", launch_pid);
			SetEnvironmentVariableA("HALO_SUITE_LAUNCH_PID", lpid_buf);
		}
		SetEnvironmentVariableA("HALO_FABER_IDENTITY_FILE", has_bridge ? id_abs : NULL);
		SetEnvironmentVariableA("HALO_SUITE_HANDOFF_FILE", NULL);
		SetEnvironmentVariableA("HALO_FABERONLINE_HOST_OVERLAY", is_pure_xbox ? NULL : "1");
		if (exclusive_overlay && sess->overlay_host_pid != 0)
		{
			char pid_buf[24];
			snprintf(pid_buf, sizeof(pid_buf), "%lu", sess->overlay_host_pid);
			SetEnvironmentVariableA("HALO_FABERLIVE_OVERLAY", "1");
			SetEnvironmentVariableA("HALO_FABERLIVE_OVERLAY_PID", pid_buf);
		}
		else
		{
			SetEnvironmentVariableA("HALO_FABERLIVE_OVERLAY", NULL);
			SetEnvironmentVariableA("HALO_FABERLIVE_OVERLAY_PID", NULL);
		}
		if (has_bridge)
		{
			char prof_file[600], gt_buf[40], halo_prof[16];
			snprintf(prof_file, sizeof(prof_file), "%s\\Suite\\FaberLive_data\\profile_local.txt", suite_root);
			read_suite_gamertag(suite_root, gt_buf, sizeof(gt_buf));
			fs_faberlive_sanitize_halo_profile_name(gt_buf, halo_prof, sizeof(halo_prof));
			SetEnvironmentVariableA("HALO_FABER_GAMERTAG", gt_buf);
			SetEnvironmentVariableA("HALO_FABER_PROFILE_NAME", halo_prof);
			SetEnvironmentVariableA("HALO_FABER_PROFILE_FILE", prof_file);
		}
		else
		{
			SetEnvironmentVariableA("HALO_FABER_GAMERTAG", NULL);
			SetEnvironmentVariableA("HALO_FABER_PROFILE_NAME", NULL);
			SetEnvironmentVariableA("HALO_FABER_PROFILE_FILE", NULL);
		}
		{
			char spv3_abs[600];
			if (has_bridge && resolve_effective_spv3_dir(suite_root, cfg, maps_abs, spv3_abs, sizeof(spv3_abs)))
			{
				SetEnvironmentVariableA("HALO_SPV34_PATH", spv3_abs);
				SetEnvironmentVariableA("HALO_SPV3_PATH", spv3_abs);
			}
			else
			{
				SetEnvironmentVariableA("HALO_SPV34_PATH", NULL);
				SetEnvironmentVariableA("HALO_SPV3_PATH", NULL);
			}
		}
		/* Disable standalone in-game updaters while managed by FaberOnline */
		if (ed_idx != FS_ED_MANTLECS)
		{
			SetEnvironmentVariableA("HALO_UPDATE_AUTO", "false");
			SetEnvironmentVariableA("HALO_DISABLE_SELF_UPDATE", "1");
		}
		else
		{
			SetEnvironmentVariableA("HALO_UPDATE_AUTO", NULL);
			SetEnvironmentVariableA("HALO_DISABLE_SELF_UPDATE", NULL);
		}
		SetEnvironmentVariableA("HALO_OPENFORGE_STUDIO", (has_bridge && ed_idx == FS_ED_OPENFORGE && strstr(use_args, "--studio")) ? "1" : NULL);
		SetEnvironmentVariableA("HALO_FORGE_MENU", (has_bridge && strstr(use_args, "--forge-menu")) ? "1" : NULL);
		if (!is_pure_xbox && (ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_OPENFORGE || ed_idx == FS_ED_SPV3 || ed_idx == FS_ED_STUBBS || (ed_idx >= FS_ED_FABERH2 && ed_idx <= FS_ED_FABERHR)))
		{
			char cos_abs[600], cos_dir[600], local_app[512];
			snprintf(cos_abs, sizeof(cos_abs), "%s\\Suite\\FaberLive_data\\faberce_cosmetics.txt", suite_root);
			if (GetEnvironmentVariableA("LOCALAPPDATA", local_app, sizeof(local_app)) > 0)
				snprintf(cos_dir, sizeof(cos_dir), "%s\\FaberOnline\\cosmetics_cache", local_app);
			else
				snprintf(cos_dir, sizeof(cos_dir), "%s\\Suite\\HubAssets\\cosmetics", suite_root);
			ensure_dirs_recursive(cos_abs, 1);
			ensure_dirs_recursive(cos_dir, 0);
			SetEnvironmentVariableA("HALO_FABER_COSMETICS_FILE", cos_abs);
			SetEnvironmentVariableA("HALO_FABER_COSMETICS_DIR", cos_dir);
			SetEnvironmentVariableA("HALO_NAMEPLATE_ENABLED", (exclusive_overlay && ed_idx != FS_ED_FABERH3 && ed_idx != FS_ED_FABERODST) ? "false" : "true");
			SetEnvironmentVariableA("HALO_NAMEPLATE_CORNER", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_VISORS", (cfg && !cfg->show_custom_visors) ? "0" : "1");
			SetEnvironmentVariableA("HALO_COSMETICS_ARMOR_FX", (cfg && !cfg->show_armor_fx) ? "0" : "1");
			SetEnvironmentVariableA("HALO_COSMETICS_WSKINS", (cfg && !cfg->show_weapon_skins) ? "0" : "1");
			SetEnvironmentVariableA("HALO_POPULATION_OPT_OUT", (cfg && !cfg->live_population_share) ? "1" : NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_ASKINS", (cfg && !cfg->show_armor_skins) ? "0" : "1");
		}
		else
		{
			SetEnvironmentVariableA("HALO_FABER_COSMETICS_FILE", NULL);
			SetEnvironmentVariableA("HALO_FABER_COSMETICS_DIR", NULL);
			SetEnvironmentVariableA("HALO_NAMEPLATE_ENABLED", NULL);
			SetEnvironmentVariableA("HALO_NAMEPLATE_CORNER", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_VISORS", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_ARMOR_FX", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_WSKINS", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_ASKINS", NULL);
		}
		if (is_pure_xbox)
		{
			SetEnvironmentVariableA("HALO_FABERONLINE_HOST_OVERLAY", NULL);
			SetEnvironmentVariableA("HALO_FABERLIVE_OVERLAY", NULL);
			SetEnvironmentVariableA("HALO_FABERLIVE_OVERLAY_PID", NULL);
			SetEnvironmentVariableA("HALO_FABER_IDENTITY_FILE", NULL);
			SetEnvironmentVariableA("HALO_FABER_GAMERTAG", NULL);
			SetEnvironmentVariableA("HALO_FABER_PROFILE_NAME", NULL);
			SetEnvironmentVariableA("HALO_FABER_PROFILE_FILE", NULL);
			SetEnvironmentVariableA("HALO_FABER_COSMETICS_FILE", NULL);
			SetEnvironmentVariableA("HALO_FABER_COSMETICS_DIR", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_VISORS", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_ARMOR_FX", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_WSKINS", NULL);
			SetEnvironmentVariableA("HALO_COSMETICS_ASKINS", NULL);
			SetEnvironmentVariableA("HALO_FABER_MCC_DIR", NULL);
			SetEnvironmentVariableA("HALO_FABER_WORKSHOP_DIR", NULL);
			SetEnvironmentVariableA("HALO_FABER_HUBS_FILE", NULL);
			SetEnvironmentVariableA("HALO_FABER_RELAY_ADDR", NULL);
			SetEnvironmentVariableA("HALO_FABER_API_URL", NULL);
			SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_URL", NULL);
			SetEnvironmentVariableA("HALO_FABER_PLAYER_ID", NULL);
			SetEnvironmentVariableA("HALO_FABER_XUID", NULL);
			SetEnvironmentVariableA("HALO_NAMEPLATE_ENABLED", "false");
		}
	}
	if (ed_idx == FS_ED_XBOX) SetEnvironmentVariableA("HALO_SUITE_MODE", "xbox");
	else if (ed_idx == FS_ED_FABERCE) SetEnvironmentVariableA("HALO_SUITE_MODE", "faberce");
	else if (ed_idx == FS_ED_OPENFORGE) SetEnvironmentVariableA("HALO_SUITE_MODE", "openforge");
	else if (ed_idx == FS_ED_SPV3) SetEnvironmentVariableA("HALO_SUITE_MODE", "spv3");
	else if (ed_idx == FS_ED_STUBBS) SetEnvironmentVariableA("HALO_SUITE_MODE", "stubbs");
	else if (ed_idx == FS_ED_FABERH2) SetEnvironmentVariableA("HALO_SUITE_MODE", "faberh2");
	else if (ed_idx == FS_ED_FABERH3) SetEnvironmentVariableA("HALO_SUITE_MODE", "faberh3");
	else if (ed_idx == FS_ED_FABERODST) SetEnvironmentVariableA("HALO_SUITE_MODE", "faberodst");
	else if (ed_idx == FS_ED_FABERHR) SetEnvironmentVariableA("HALO_SUITE_MODE", "faberhr");
	else SetEnvironmentVariableA("HALO_SUITE_MODE", NULL);

	if (ed_idx >= FS_ED_FABERH2 && ed_idx <= FS_ED_FABERHR)
	{
		char src_buf[16] = "none", res_dir[640] = "", mcc_dir[640] = "", ws_dir[640] = "", xbox_dir[640] = "";
		char saves_dir[640], hubs_abs[640], gid_buf[16], tok_buf[32];
		int has_xb = 0, has_mc = 0;
		int pure_ng =
			(ed_idx == FS_ED_FABERH2 && cfg && _stricmp(cfg->h2_play_variant, "xbox") == 0) ||
			(ed_idx == FS_ED_FABERH3 && cfg && _stricmp(cfg->h3_play_variant, "xbox360") == 0) ||
			(ed_idx == FS_ED_FABERODST && cfg && _stricmp(cfg->odst_play_variant, "xbox360") == 0);
		const char *xsub = fs_nextgen_xbox_subdir(ed_idx);
		snprintf(xbox_dir, sizeof(xbox_dir), "%s\\%s", maps_abs, xsub ? xsub : "");
		snprintf(saves_dir, sizeof(saves_dir), "%s\\saves", dir);
		ensure_dirs_recursive(saves_dir, 0);
		if (pure_ng)
		{
			SetEnvironmentVariableA("HALO_FABER_CONTENT_SOURCE", "xbox");
			SetEnvironmentVariableA("HALO_FABER_DATA_DIR", xbox_dir);
			SetEnvironmentVariableA("HALO_FABER_XBOX_DIR", xbox_dir);
			SetEnvironmentVariableA("HALO_FABER_MCC_DIR", NULL);
			SetEnvironmentVariableA("HALO_FABER_WORKSHOP_DIR", NULL);
			SetEnvironmentVariableA("HALO_FABER_SAVES_DIR", saves_dir);
			SetEnvironmentVariableA("HALO_FABER_HUBS_FILE", NULL);
			SetEnvironmentVariableA("HALO_FABER_MASTER_GAME_ID", NULL);
			SetEnvironmentVariableA("HALO_FABER_RELAY_ADDR", NULL);
			SetEnvironmentVariableA("HALO_FABER_API_URL", NULL);
			SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_URL", NULL);
			SetEnvironmentVariableA("HALO_FABER_PLAYER_ID", NULL);
			SetEnvironmentVariableA("HALO_FABER_XUID", NULL);
			SetEnvironmentVariableA("HALO_FABER_LAUNCH_TOKEN", NULL);
			SetEnvironmentVariableA("HALO_NAMEPLATE_ENABLED", "false");
		}
		else
		{
			fs_resolve_nextgen_content(ed_idx, suite_root, cfg, src_buf, sizeof(src_buf), res_dir, sizeof(res_dir), &has_xb, &has_mc);
			fs_detect_mcc_game_dir(ed_idx, cfg, mcc_dir, sizeof(mcc_dir));
			fs_detect_steam_workshop_root(cfg, ws_dir, sizeof(ws_dir));
			snprintf(hubs_abs, sizeof(hubs_abs), "%s\\Suite\\FaberLive_data\\suite_hubs.ini", suite_root);
			ensure_dirs_recursive(hubs_abs, 1);
			snprintf(gid_buf, sizeof(gid_buf), "%d", fs_nextgen_master_game_id(ed_idx));
			snprintf(tok_buf, sizeof(tok_buf), "%08lX%08lX", (unsigned long)GetTickCount(), (unsigned long)GetCurrentProcessId());
			SetEnvironmentVariableA("HALO_FABER_CONTENT_SOURCE", src_buf);
			SetEnvironmentVariableA("HALO_FABER_DATA_DIR", res_dir);
			SetEnvironmentVariableA("HALO_FABER_XBOX_DIR", xbox_dir);
			SetEnvironmentVariableA("HALO_FABER_MCC_DIR", mcc_dir);
			if (ed_idx == FS_ED_FABERH2)
			{
				SetEnvironmentVariableA("HALO_MCC_H2_MAPS", mcc_dir[0] ? mcc_dir : NULL);
				SetEnvironmentVariableA("HALO_MCC_ROOT", (cfg && cfg->mcc_root_override[0]) ? cfg->mcc_root_override : NULL);
			}
			SetEnvironmentVariableA("HALO_FABER_WORKSHOP_DIR", ws_dir);
			SetEnvironmentVariableA("HALO_FABER_SAVES_DIR", saves_dir);
			SetEnvironmentVariableA("HALO_FABER_HUBS_FILE", hubs_abs);
			SetEnvironmentVariableA("HALO_FABER_MASTER_GAME_ID", gid_buf);
			SetEnvironmentVariableA("HALO_FABER_RELAY_ADDR", (cfg && cfg->faber_relay_addr[0]) ? cfg->faber_relay_addr : "127.0.0.1:47800");
			SetEnvironmentVariableA("HALO_FABER_API_URL", (cfg && cfg->api_base_url[0]) ? cfg->api_base_url : "https://halostats.cc");
			if (cfg && fs_blam_live_is_safe_url(cfg->blam_live_url))
				SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_URL", cfg->blam_live_url);
			else
				SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_URL", NULL);
			{
				char pid_buf[64], xuid_hex[17];
				read_suite_player_id(id_abs, pid_buf, sizeof(pid_buf));
				if (pid_buf[0])
				{
					fs_derive_xuid_from_player_id(pid_buf, xuid_hex);
					SetEnvironmentVariableA("HALO_FABER_PLAYER_ID", pid_buf);
					SetEnvironmentVariableA("HALO_FABER_XUID", xuid_hex);
				}
				else
				{
					SetEnvironmentVariableA("HALO_FABER_PLAYER_ID", NULL);
					SetEnvironmentVariableA("HALO_FABER_XUID", NULL);
				}
			}
			SetEnvironmentVariableA("HALO_FABER_LAUNCH_TOKEN", tok_buf);
		}
		if (ed_idx == FS_ED_FABERH3 || ed_idx == FS_ED_FABERODST)
		{
			const char *pv = (ed_idx == FS_ED_FABERH3)
				? (cfg ? cfg->h3_play_variant : "faberh3")
				: (cfg ? cfg->odst_play_variant : "faberodst");
			const char *rv = (ed_idx == FS_ED_FABERH3)
				? (cfg ? cfg->h3_x360_res : "640p")
				: (cfg ? cfg->odst_x360_res : "640p");
			int x360_on = (_stricmp(pv, "xbox360") == 0);
			SetEnvironmentVariableA("HALO_XBOX360_MODE", x360_on ? "1" : NULL);
			SetEnvironmentVariableA("HALO_XBOX360_RES", x360_on ? ((_stricmp(rv, "hd") == 0) ? "hd" : "640p") : NULL);
			if (x360_on)
				SetEnvironmentVariableA("HALO_NAMEPLATE_ENABLED", "false");
			if (ed_idx == FS_ED_FABERODST && use_clean_beta)
				SetEnvironmentVariableA("FABERODST_CLEAN_ENGINE", "1");
			else
				SetEnvironmentVariableA("FABERODST_CLEAN_ENGINE", NULL);
		}
		else if (ed_idx == FS_ED_FABERH2)
		{
			int h2_xbox = (cfg && _stricmp(cfg->h2_play_variant, "xbox") == 0);
			SetEnvironmentVariableA("HALO_XBOX_MODE", h2_xbox ? "1" : NULL);
			SetEnvironmentVariableA("HALO_XBOX360_MODE", NULL);
			SetEnvironmentVariableA("HALO_XBOX360_RES", NULL);
			SetEnvironmentVariableA("FABERODST_CLEAN_ENGINE", NULL);
		}
		else
		{
			SetEnvironmentVariableA("HALO_XBOX_MODE", NULL);
			SetEnvironmentVariableA("HALO_XBOX360_MODE", NULL);
			SetEnvironmentVariableA("HALO_XBOX360_RES", NULL);
			SetEnvironmentVariableA("FABERODST_CLEAN_ENGINE", NULL);
		}
	}

	if (use_decomp)
	{
		const char *xsub = fs_nextgen_xbox_subdir(ed_idx);
		char dgame[640], dxex[680], dsaves[640];
		int has_extra_args = (args_opt && args_opt[0]) ? 1 : 0;
		snprintf(dgame, sizeof(dgame), "%s\\%s", maps_abs, xsub ? xsub : "");
		snprintf(dxex, sizeof(dxex), "%s\\default.xex", dgame);
		if (!file_exists_a(dxex))
		{
			snprintf(dgame, sizeof(dgame), "%s\\GAME MAPS\\%s", suite_root, xsub ? xsub : "");
			snprintf(dxex, sizeof(dxex), "%s\\default.xex", dgame);
		}
		snprintf(dsaves, sizeof(dsaves), "%s\\saves", dir);
		ensure_dirs_recursive(dsaves, 0);
		if (!file_exists_a(dxex))
		{
			clear_halo_env_vars();
			if (err_buf && err_sz)
				snprintf(err_buf, err_sz, "Xbox 360 default.xex not found in GAME MAPS\\%s. Use IMPORT .ISO... first.", xsub ? xsub : "");
			return 0;
		}
		SetEnvironmentVariableA("HALO_FABER_XBOX_DIR", dgame);
		if (has_extra_args)
			snprintf(cmd, sizeof(cmd), "\"%s\" --xex \"%s\" --game-dir \"%s\" --save-dir \"%s\" --fullscreen %s",
				exe, dxex, dgame, dsaves, args_opt);
		else
			snprintf(cmd, sizeof(cmd), "\"%s\" --xex \"%s\" --game-dir \"%s\" --save-dir \"%s\" --fullscreen",
				exe, dxex, dgame, dsaves);
	}
	else if (ed_idx == FS_ED_FABERH2 && cfg && _stricmp(cfg->h2_play_variant, "xbox") == 0)
	{
		if (use_args && use_args[0])
			snprintf(cmd, sizeof(cmd), "\"%s\" --xbox-authentic %s", exe, use_args);
		else
			snprintf(cmd, sizeof(cmd), "\"%s\" --xbox-authentic", exe);
	}
	else if (ed_idx == FS_ED_FABERODST && use_clean_beta)
	{
		if (use_args && use_args[0])
			snprintf(cmd, sizeof(cmd), "\"%s\" --engine=clean %s", exe, use_args);
		else
			snprintf(cmd, sizeof(cmd), "\"%s\" --engine=clean", exe);
	}
	else if (use_args && use_args[0])
		snprintf(cmd, sizeof(cmd), "\"%s\" %s", exe, use_args);
	else
		snprintf(cmd, sizeof(cmd), "\"%s\"", exe);

	memset(&si, 0, sizeof(si));
	memset(&pi, 0, sizeof(pi));
	si.cb = sizeof(si);
	if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi))
	{
		clear_halo_env_vars();
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "CreateProcess failed (%lu)", (unsigned long)GetLastError());
		return 0;
	}
	clear_halo_env_vars();

	{
		HANDLE hJob = CreateJobObjectA(NULL, NULL);
		if (hJob)
		{
			if (!AssignProcessToJobObject(hJob, pi.hProcess))
			{
				CloseHandle(hJob);
				hJob = NULL;
			}
		}
		sess->job_handle = (void *)hJob;
	}
	sess->active = 1;
	sess->edition_idx = ed_idx;
	sess->is_external = ed->is_external ? 1 : 0;
	sess->process_handle = (void *)pi.hProcess;
	sess->thread_handle = (void *)pi.hThread;
	sess->pid = (unsigned long)pi.dwProcessId;
	sess->game_hwnd = NULL;
	snprintf(sess->active_args, sizeof(sess->active_args), "%s", (args_opt && args_opt[0]) ? args_opt : "");
	return 1;
}

void fs_derive_xuid_from_player_id(const char *player_id, char out_hex[17])
{
	unsigned long long h = 0xCBF29CE484222325ULL;
	size_t i = 0;
	if (!out_hex) return;
	if (player_id)
	{
		for (i = 0; player_id[i] != '\0'; i++)
		{
			unsigned char c = (unsigned char)player_id[i];
			if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
			h ^= (unsigned long long)c;
			h *= 0x100000001B3ULL;
		}
	}
	h = 0x0009000000000000ULL | (h & 0x0000FFFFFFFFFFFFULL);
	snprintf(out_hex, 17, "%016llX", h);
}

int fs_blam_live_is_valid_session_id(const char *s)
{
	size_t i;
	if (!s) return 0;
	for (i = 0; i < 16; i++)
	{
		unsigned char c = (unsigned char)s[i];
		int ok = ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'));
		if (!ok) return 0;
	}
	return (s[16] == '\0') ? 1 : 0;
}

int fs_blam_live_is_safe_url(const char *url)
{
	if (!url || !url[0] || _stricmp(url, "offline") == 0) return 0;
	if (_strnicmp(url, "https://", 8) == 0) return 1;
	if (_strnicmp(url, "http://127.0.0.1", 16) == 0 ||
		_strnicmp(url, "http://localhost", 16) == 0 ||
		_strnicmp(url, "http://[::1]", 12) == 0)
		return 1;
	return 0;
}

static void read_suite_player_id(const char *id_abs, char *out_pid, size_t cap)
{
	FILE *f;
	char line[256];
	char *colon;
	size_t i, n = 0;
	if (!out_pid || cap == 0) return;
	out_pid[0] = '\0';
	if (!id_abs || !id_abs[0]) return;
	f = fopen(id_abs, "r");
	if (!f) return;
	if (fgets(line, sizeof(line), f))
	{
		colon = strchr(line, ':');
		if (colon) *colon = '\0';
		for (i = 0; line[i] && n + 1 < cap; i++)
		{
			unsigned char c = (unsigned char)line[i];
			if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
			if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
			out_pid[n++] = (char)c;
		}
		out_pid[n] = '\0';
	}
	fclose(f);
}

static void clear_halo_env_vars(void)
{
	static const char *const k_vars[] = {
		"HALO_DATA_ROOT", "HALO_SAVE_ROOT", "HALO_LOG_ROOT", "HALO_CACHE_ROOT",
		"HALO_FORGE_SHARED_ROOT", "HALO_THEATER_SHARED_ROOT", "HALO_THEATER_AUTO_RECORD",
		"HALO_EXTERNAL_LAUNCHPAD", "HALO_SUITE_LAUNCH_PID", "HALO_FABER_IDENTITY_FILE",
		"HALO_SUITE_HANDOFF_FILE", "HALO_FABERLIVE_OVERLAY", "HALO_FABERLIVE_OVERLAY_PID",
		"HALO_FABERONLINE_HOST_OVERLAY",
		"HALO_FABER_GAMERTAG", "HALO_FABER_PROFILE_NAME", "HALO_FABER_PROFILE_FILE",
		"HALO_FABER_PLAYER_ID", "HALO_FABER_XUID", "HALO_FABER_BLAM_LIVE_TICKET", "HALO_FABER_JOIN_SESSION",
		"HALO_SPV34_PATH", "HALO_SPV3_PATH", "HALO_OPENFORGE_STUDIO", "HALO_FORGE_MENU",
		"HALO_FABER_COSMETICS_FILE", "HALO_FABER_COSMETICS_DIR",
		"HALO_NAMEPLATE_ENABLED", "HALO_NAMEPLATE_CORNER", "HALO_SUITE_MODE",
		"HALO_COSMETICS_VISORS", "HALO_COSMETICS_ARMOR_FX",
		"HALO_COSMETICS_WSKINS", "HALO_COSMETICS_ASKINS",
		"HALO_FABER_CONTENT_SOURCE", "HALO_FABER_DATA_DIR", "HALO_FABER_XBOX_DIR",
		"HALO_FABER_MCC_DIR", "HALO_FABER_WORKSHOP_DIR", "HALO_FABER_SAVES_DIR", "HALO_FABER_HUBS_FILE", "HALO_FABER_MASTER_GAME_ID",
		"HALO_FABER_RELAY_ADDR", "HALO_FABER_API_URL", "HALO_FABER_BLAM_LIVE_URL", "HALO_FABER_LAUNCH_TOKEN",
		"HALO_XBOX_MODE", "HALO_XBOX360_MODE", "HALO_XBOX360_RES", "FABERODST_CLEAN_ENGINE",
		"HALO_UPDATE_AUTO", "HALO_DISABLE_SELF_UPDATE",
		"HALO_JOIN_ADDR", "HALO_JOIN_INVITE", "HALO_MAP_LAUNCH"
	};
	int i;
	for (i = 0; i < (int)(sizeof(k_vars) / sizeof(k_vars[0])); i++)
		SetEnvironmentVariableA(k_vars[i], NULL);
}

static HWND find_process_main_hwnd_for_session(const struct fs_game_session *sess)
{
	HWND best;
	if (!sess) return NULL;
	best = find_process_main_hwnd((DWORD)sess->pid);
	if (best) return best;
	if (sess->job_handle)
	{
		unsigned char jbuf[1024];
		DWORD ret_len = 0;
		if (QueryInformationJobObject((HANDLE)sess->job_handle, JobObjectBasicProcessIdList, jbuf, sizeof(jbuf), &ret_len))
		{
			const JOBOBJECT_BASIC_PROCESS_ID_LIST *lst = (const JOBOBJECT_BASIC_PROCESS_ID_LIST *)jbuf;
			DWORD k;
			for (k = 0; k < lst->NumberOfProcessIdsInList; k++)
			{
				HWND cand = find_process_main_hwnd((DWORD)lst->ProcessIdList[k]);
				if (cand) return cand;
			}
		}
	}
	return NULL;
}
#endif

int fs_session_matches_pid(const struct fs_game_session *sess, unsigned long pid)
{
#ifdef _WIN32
	if (!sess || !sess->active || pid == 0)
		return 0;
	if (sess->pid == pid)
		return 1;
	if (sess->job_handle)
	{
		unsigned char jbuf[1024];
		DWORD ret_len = 0;
		if (QueryInformationJobObject((HANDLE)sess->job_handle, JobObjectBasicProcessIdList, jbuf, sizeof(jbuf), &ret_len))
		{
			const JOBOBJECT_BASIC_PROCESS_ID_LIST *lst = (const JOBOBJECT_BASIC_PROCESS_ID_LIST *)jbuf;
			DWORD k;
			for (k = 0; k < lst->NumberOfProcessIdsInList; k++)
			{
				if ((unsigned long)lst->ProcessIdList[k] == pid)
					return 1;
			}
		}
	}
	return 0;
#else
	(void)sess; (void)pid;
	return 0;
#endif
}

int fs_session_start_custom(
	struct fs_game_session *sess,
	const struct fs_custom_game *cg,
	unsigned long overlay_host_pid,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	char cmd[900], dir[512];
	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	HANDLE hJob;

	if (err_buf && err_sz) err_buf[0] = '\0';
	if (!sess || !cg || !cg->exe_path[0])
	{
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "Invalid custom executable configuration.");
		return 0;
	}
	if (!file_exists_a(cg->exe_path))
	{
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "Executable not found: %s", cg->exe_path);
		return 0;
	}

	if (sess->process_handle) CloseHandle((HANDLE)sess->process_handle);
	if (sess->thread_handle) CloseHandle((HANDLE)sess->thread_handle);
	if (sess->job_handle) CloseHandle((HANDLE)sess->job_handle);
	memset(sess, 0, sizeof(*sess));
	sess->edition_idx = -1;
	sess->overlay_host_pid = overlay_host_pid;
	clear_halo_env_vars();

	if (cg->working_dir[0])
		snprintf(dir, sizeof(dir), "%s", cg->working_dir);
	else
	{
		const char *sl = strrchr(cg->exe_path, '\\');
		if (!sl) sl = strrchr(cg->exe_path, '/');
		if (sl && sl > cg->exe_path)
		{
			size_t n = (size_t)(sl - cg->exe_path);
			if (n >= sizeof(dir)) n = sizeof(dir) - 1;
			memcpy(dir, cg->exe_path, n);
			dir[n] = '\0';
		}
		else
			snprintf(dir, sizeof(dir), ".");
	}

	if (cg->launch_args[0])
		snprintf(cmd, sizeof(cmd), "\"%s\" %s", cg->exe_path, cg->launch_args);
	else
		snprintf(cmd, sizeof(cmd), "\"%s\"", cg->exe_path);

	memset(&si, 0, sizeof(si));
	memset(&pi, 0, sizeof(pi));
	si.cb = sizeof(si);
	SetEnvironmentVariableA("HALO_FABERONLINE_HOST_OVERLAY", "1");
	if (!CreateProcessA(cg->exe_path, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi))
	{
		clear_halo_env_vars();
		if (err_buf && err_sz) snprintf(err_buf, err_sz, "CreateProcess failed (%lu)", (unsigned long)GetLastError());
		return 0;
	}
	clear_halo_env_vars();

	hJob = CreateJobObjectA(NULL, NULL);
	if (hJob)
	{
		if (!AssignProcessToJobObject(hJob, pi.hProcess))
		{
			CloseHandle(hJob);
			hJob = NULL;
		}
	}

	sess->active = 1;
	sess->edition_idx = -1;
	sess->is_external = 1;
	sess->is_custom = 1;
	sess->process_handle = (void *)pi.hProcess;
	sess->thread_handle = (void *)pi.hThread;
	sess->job_handle = (void *)hJob;
	sess->pid = (unsigned long)pi.dwProcessId;
	sess->game_hwnd = NULL;
	snprintf(sess->custom_id, sizeof(sess->custom_id), "%s", cg->id);
	snprintf(sess->custom_title, sizeof(sess->custom_title), "%s", cg->name);
	snprintf(sess->active_args, sizeof(sess->active_args), "%s", cg->launch_args);
	return 1;
#else
	(void)sess; (void)cg; (void)overlay_host_pid;
	if (err_buf && err_sz) snprintf(err_buf, err_sz, "Supervisor requires Windows");
	return 0;
#endif
}

int fs_session_start(
	struct fs_game_session *sess,
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg,
	unsigned long overlay_host_pid,
	char *err_buf,
	size_t err_sz)
{
	return fs_session_start_with_join(sess, edition_idx, "", NULL, NULL, suite_root, cfg, overlay_host_pid, err_buf, err_sz);
}

int fs_session_start_with_join(
	struct fs_game_session *sess,
	int edition_idx,
	const char *args_opt,
	const char *join_addr,
	const char *join_invite,
	const char *suite_root,
	const struct fs_config *cfg,
	unsigned long overlay_host_pid,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	if (!sess) return 0;
	if (sess->process_handle) CloseHandle((HANDLE)sess->process_handle);
	if (sess->thread_handle) CloseHandle((HANDLE)sess->thread_handle);
	if (sess->job_handle) CloseHandle((HANDLE)sess->job_handle);
	memset(sess, 0, sizeof(*sess));
	if (err_buf && err_sz) err_buf[0] = '\0';
	sess->edition_idx = -1;
	sess->overlay_host_pid = overlay_host_pid;
	snprintf(sess->handoff_path, sizeof(sess->handoff_path), "%s\\Suite\\FaberLive_data\\handoff.txt", suite_root);
	remove(sess->handoff_path);
	SetEnvironmentVariableA("HALO_JOIN_ADDR", (join_addr && join_addr[0]) ? join_addr : NULL);
	SetEnvironmentVariableA("HALO_JOIN_INVITE", (join_invite && join_invite[0]) ? join_invite : NULL);
	if (join_invite && _strnicmp(join_invite, "blamlive://", 11) == 0 && fs_blam_live_is_valid_session_id(join_invite + 11))
		SetEnvironmentVariableA("HALO_FABER_JOIN_SESSION", join_invite + 11);
	else if (join_invite && fs_blam_live_is_valid_session_id(join_invite))
		SetEnvironmentVariableA("HALO_FABER_JOIN_SESSION", join_invite);
	else
		SetEnvironmentVariableA("HALO_FABER_JOIN_SESSION", NULL);
	{
		const char *mp = args_opt ? strstr(args_opt, "+map ") : NULL;
		if (mp)
		{
			char map_val[96];
			size_t mi = 0;
			mp += 5;
			while (*mp == ' ') mp++;
			while (mp[mi] && mp[mi] != ' ' && mp[mi] != '\t' && mi + 1 < sizeof(map_val))
			{
				map_val[mi] = mp[mi];
				mi++;
			}
			map_val[mi] = '\0';
			SetEnvironmentVariableA("HALO_MAP_LAUNCH", map_val[0] ? map_val : NULL);
		}
		else
		{
			SetEnvironmentVariableA("HALO_MAP_LAUNCH", NULL);
		}
	}
	return session_spawn_edition(sess, edition_idx, (args_opt && args_opt[0]) ? args_opt : "", suite_root, cfg, err_buf, err_sz);
#else
	(void)sess; (void)edition_idx; (void)args_opt; (void)join_addr; (void)join_invite; (void)suite_root; (void)cfg; (void)overlay_host_pid;
	if (err_buf && err_sz) snprintf(err_buf, err_sz, "Supervisor requires Windows");
	return 0;
#endif
}

int fs_session_attach_pid(
	struct fs_game_session *sess,
	unsigned long target_pid,
	int edition_idx,
	const char *custom_title_opt,
	unsigned long overlay_host_pid)
{
#ifdef _WIN32
	HANDLE hproc;
	if (!sess || target_pid == 0)
		return 0;
	hproc = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)target_pid);
	if (!hproc)
		return 0;
	if (WaitForSingleObject(hproc, 0) != WAIT_TIMEOUT)
	{
		CloseHandle(hproc);
		return 0;
	}
	memset(sess, 0, sizeof(*sess));
	sess->active = 1;
	sess->edition_idx = edition_idx;
	sess->is_external = 1;
	sess->is_custom = (edition_idx < 0) ? 1 : 0;
	sess->process_handle = (void *)hproc;
	sess->pid = target_pid;
	sess->overlay_host_pid = overlay_host_pid;
	if (custom_title_opt && custom_title_opt[0])
		snprintf(sess->custom_title, sizeof(sess->custom_title), "%s", custom_title_opt);
	sess->game_hwnd = (void *)find_process_main_hwnd_for_session(sess);
	return 1;
#else
	(void)sess; (void)target_pid; (void)edition_idx; (void)custom_title_opt; (void)overlay_host_pid;
	return 0;
#endif
}

int fs_session_poll(
	struct fs_game_session *sess,
	const char *suite_root,
	const struct fs_config *cfg,
	int *out_switched_ed,
	int *out_exited,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	DWORD wr;
	DWORD exit_code = 0;

	if (out_switched_ed) *out_switched_ed = 0;
	if (out_exited) *out_exited = 0;
	if (!sess || !sess->active || (!sess->process_handle && !sess->job_handle))
	{
		if (out_exited) *out_exited = 1;
		return 0;
	}

	if (sess->process_handle)
	{
		wr = WaitForSingleObject((HANDLE)sess->process_handle, 0);
		if (wr == WAIT_TIMEOUT)
		{
			if (!sess->game_hwnd || !IsWindow((HWND)sess->game_hwnd))
				sess->game_hwnd = (void *)find_process_main_hwnd_for_session(sess);
			return 1;
		}

		GetExitCodeProcess((HANDLE)sess->process_handle, &exit_code);
		if (sess->thread_handle) CloseHandle((HANDLE)sess->thread_handle);
		CloseHandle((HANDLE)sess->process_handle);
		sess->thread_handle = NULL;
		sess->process_handle = NULL;
	}

	if (sess->is_custom && sess->job_handle)
	{
		unsigned char jbuf[1024];
		DWORD ret_len = 0;
		if (QueryInformationJobObject((HANDLE)sess->job_handle, JobObjectBasicProcessIdList, jbuf, sizeof(jbuf), &ret_len))
		{
			const JOBOBJECT_BASIC_PROCESS_ID_LIST *lst = (const JOBOBJECT_BASIC_PROCESS_ID_LIST *)jbuf;
			if (lst->NumberOfProcessIdsInList > 0)
			{
				if (!sess->game_hwnd || !IsWindow((HWND)sess->game_hwnd))
					sess->game_hwnd = (void *)find_process_main_hwnd_for_session(sess);
				return 1;
			}
		}
		CloseHandle((HANDLE)sess->job_handle);
		sess->job_handle = NULL;
	}
	else if (sess->job_handle)
	{
		CloseHandle((HANDLE)sess->job_handle);
		sess->job_handle = NULL;
	}
	sess->game_hwnd = NULL;
	sess->pid = 0;
	(void)exit_code;
	(void)suite_root;
	(void)cfg;
	(void)err_buf;
	(void)err_sz;

	sess->active = 0;
	if (out_exited) *out_exited = 1;
	return 0;
#else
	(void)sess; (void)suite_root; (void)cfg; (void)err_buf; (void)err_sz;
	if (out_switched_ed) *out_switched_ed = 0;
	if (out_exited) *out_exited = 1;
	return 0;
#endif
}

void *fs_session_get_game_hwnd(struct fs_game_session *sess)
{
#ifdef _WIN32
	if (!sess || !sess->active) return NULL;
	if (!sess->game_hwnd || !IsWindow((HWND)sess->game_hwnd) || GetWindowTextLengthA((HWND)sess->game_hwnd) == 0)
		sess->game_hwnd = (void *)find_process_main_hwnd_for_session(sess);
	return sess->game_hwnd;
#else
	(void)sess;
	return NULL;
#endif
}

int fs_session_request_close(struct fs_game_session *sess)
{
#ifdef _WIN32
	HWND hwnd = (HWND)fs_session_get_game_hwnd(sess);
	if (hwnd && IsWindow(hwnd))
	{
		PostMessageA(hwnd, WM_CLOSE, 0, 0);
		return 1;
	}
#else
	(void)sess;
#endif
	return 0;
}

int fs_launch_and_supervise(
	int edition_idx,
	const char *suite_root,
	const struct fs_config *cfg,
	void (*idle_tick_fn)(const char *active_game, const char *detail, int is_external, void *user),
	void *idle_user,
	char *err_buf,
	size_t err_sz)
{
#ifdef _WIN32
	struct fs_game_session sess;
	DWORD last_tick = GetTickCount();

	if (!fs_session_start(&sess, edition_idx, suite_root, cfg, 0, err_buf, err_sz))
		return 0;

	for (;;)
	{
		int switched = 0, exited = 0;
		int running = fs_session_poll(&sess, suite_root, cfg, &switched, &exited, err_buf, err_sz);
		if (!running || exited)
			break;
		if (idle_tick_fn && (switched || (GetTickCount() - last_tick) >= 15000UL))
		{
			const struct fs_edition_desc *ed = fs_editions_get(sess.edition_idx);
			last_tick = GetTickCount();
			if (ed) idle_tick_fn(ed->slug, ed->title, ed->is_external, idle_user);
		}
		Sleep(250);
	}
	return (err_buf && err_buf[0]) ? 0 : 1;
#else
	(void)edition_idx; (void)suite_root; (void)cfg; (void)idle_tick_fn; (void)idle_user;
	if (err_buf && err_sz) snprintf(err_buf, err_sz, "Supervisor requires Windows");
	return 0;
#endif
}
