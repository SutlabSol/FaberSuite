#include "fs_cosmetics.h"
#include "fs_art.h"
#include "fs_version.h"
#include "zlib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static int clamp_c(int v, int lo, int hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static const unsigned char k_halo_colors[FS_HALO_COLOR_COUNT][3] = {
	{236, 236, 236}, /* 0: White */
	{ 38,  38,  42}, /* 1: Black */
	{214,  43,  43}, /* 2: Red */
	{ 36,  94, 224}, /* 3: Blue */
	{126, 132, 140}, /* 4: Gray */
	{240, 200,  41}, /* 5: Yellow */
	{ 51, 166,  60}, /* 6: Green */
	{242, 120, 176}, /* 7: Pink */
	{133,  60, 196}, /* 8: Purple */
	{ 41, 212, 230}, /* 9: Cyan */
	{ 31,  66, 166}, /* 10: Cobalt */
	{240, 128,  31}, /* 11: Orange */
	{ 31, 150, 140}, /* 12: Teal */
	{ 94, 128,  73}, /* 13: Sage */
	{117,  78,  48}, /* 14: Brown */
	{199, 176, 128}, /* 15: Tan */
	{130,  28,  38}, /* 16: Maroon */
	{240, 115, 107}  /* 17: Salmon */
};

static const char *const k_color_names[FS_HALO_COLOR_COUNT] = {
	"White", "Black", "Red", "Blue", "Gray", "Yellow",
	"Green", "Pink", "Purple", "Cyan", "Cobalt", "Orange",
	"Teal", "Sage", "Brown", "Tan", "Maroon", "Salmon"
};

static const char *const k_fg_names[FS_EMBLEM_FG_COUNT] = {
	"Wolf", "Falcon", "Anvil", "Orbital Compass", "Crossed Sabers", "Sentinel Eye",
	"Crown", "Nova Star", "Dragon", "Lion", "Owl", "Shark",
	"Scorpion", "Lightning", "Anchor", "Rocket", "Shield Crest", "Atomic",
	"Cyber Skull", "Ace of Spades", "Prism Diamond", "Trident", "Winged Blade", "Hex Star",
	"Wolf (Ring)", "Falcon (Ring)", "Anvil (Ring)", "Orbital Compass (Ring)", "Crossed Sabers (Ring)", "Sentinel Eye (Ring)",
	"Crown (Ring)", "Nova Star (Ring)", "Dragon (Ring)", "Lion (Ring)", "Owl (Ring)", "Shark (Ring)",
	"Scorpion (Ring)", "Lightning (Ring)", "Anchor (Ring)", "Rocket (Ring)", "Shield Crest (Ring)", "Atomic (Ring)",
	"Cyber Skull (Ring)", "Ace of Spades (Ring)", "Prism Diamond (Ring)", "Trident (Ring)", "Winged Blade (Ring)", "Hex Star (Ring)",
	"Wolf (Hex)", "Falcon (Hex)", "Anvil (Hex)", "Orbital Compass (Hex)", "Crossed Sabers (Hex)", "Sentinel Eye (Hex)",
	"Crown (Hex)", "Nova Star (Hex)", "Dragon (Hex)", "Lion (Hex)", "Owl (Hex)", "Shark (Hex)",
	"Scorpion (Hex)", "Lightning (Hex)", "Anchor (Hex)", "Rocket (Hex)", "Shield Crest (Hex)", "Atomic (Hex)",
	"Cyber Skull (Hex)", "Ace of Spades (Hex)", "Prism Diamond (Hex)", "Trident (Hex)", "Winged Blade (Hex)", "Hex Star (Hex)",
	"Wolf (Octa)", "Falcon (Octa)", "Anvil (Octa)", "Orbital Compass (Octa)", "Crossed Sabers (Octa)", "Sentinel Eye (Octa)",
	"Crown (Octa)", "Nova Star (Octa)", "Dragon (Octa)", "Lion (Octa)", "Owl (Octa)", "Shark (Octa)",
	"Scorpion (Octa)", "Lightning (Octa)", "Anchor (Octa)", "Rocket (Octa)", "Shield Crest (Octa)", "Atomic (Octa)",
	"Cyber Skull (Octa)", "Ace of Spades (Octa)", "Prism Diamond (Octa)", "Trident (Octa)", "Winged Blade (Octa)", "Hex Star (Octa)",
	"Wolf (Arc)", "Falcon (Arc)", "Anvil (Arc)", "Orbital Compass (Arc)", "Crossed Sabers (Arc)", "Sentinel Eye (Arc)",
	"Crown (Arc)", "Nova Star (Arc)", "Dragon (Arc)", "Lion (Arc)", "Owl (Arc)", "Shark (Arc)",
	"Scorpion (Arc)", "Lightning (Arc)", "Anchor (Arc)", "Rocket (Arc)", "Shield Crest (Arc)", "Atomic (Arc)",
	"Cyber Skull (Arc)", "Ace of Spades (Arc)", "Prism Diamond (Arc)", "Trident (Arc)", "Winged Blade (Arc)", "Hex Star (Arc)",
	"Wolf (Wings)", "Falcon (Wings)", "Anvil (Wings)", "Orbital Compass (Wings)", "Crossed Sabers (Wings)", "Sentinel Eye (Wings)",
	"Crown (Wings)", "Nova Star (Wings)", "Dragon (Wings)", "Lion (Wings)", "Owl (Wings)", "Shark (Wings)",
	"Scorpion (Wings)", "Lightning (Wings)", "Anchor (Wings)", "Rocket (Wings)", "Shield Crest (Wings)", "Atomic (Wings)",
	"Cyber Skull (Wings)", "Ace of Spades (Wings)", "Prism Diamond (Wings)", "Trident (Wings)", "Winged Blade (Wings)", "Hex Star (Wings)",
	"Wolf (Crest)", "Falcon (Crest)", "Anvil (Crest)", "Orbital Compass (Crest)", "Crossed Sabers (Crest)", "Sentinel Eye (Crest)",
	"Crown (Crest)", "Nova Star (Crest)", "Dragon (Crest)", "Lion (Crest)", "Owl (Crest)", "Shark (Crest)",
	"Scorpion (Crest)", "Lightning (Crest)", "Anchor (Crest)", "Rocket (Crest)", "Shield Crest (Crest)", "Atomic (Crest)",
	"Cyber Skull (Crest)", "Ace of Spades (Crest)",
	"Spartan Visor", "Energy Blade", "Orbital Ring", "Drop Pod", "Warthog Wheel", "Plasma Core", "Biohazard", "Radiation",
	"Crosshairs", "Flaming Skull", "Valkyrie Helm", "Twin Axes", "Phoenix Rising", "Cobra Strike", "Bear Claw", "Hornet",
	"Spartan Spear", "Killstreak Star", "Flag Runner", "Crown Skull", "Forerunner Glyph", "Sentinel Beam", "Flood Spore", "Aegis Gate",
	"Slipspace Portal", "Supernova", "Tactical Compass", "Winged Chevron", "Iron Fist", "Manta", "Juggernaut", "Reclaimer Crest"
};

static const char *const k_bg_names[FS_EMBLEM_BG_COUNT] = {
	"None", "Circle", "Shield", "Diamond", "Hexagon", "Octagon", "Cross", "Square",
	"Star", "Banner", "Chevron", "Oval", "Cog Gear", "Winged Crest", "Forerunner Ring", "Mythic Laurel"
};

static const char *const k_np_names[FS_NAMEPLATE_COUNT] = {
	"UNSC Standard", "Pillar of Autumn", "ODST Drop Pod", "Golden Warthog",
	"Covenant Empire", "Halo Ring", "Forerunner Glyph", "Firefight Veteran",
	"Legendary Shield", "Reclaimer", "[ANIM] Legendary Champion", "[ANIM] Firefight Immortal",
	"[ANIM] Mythic Skullmaster", "[ANIM] Slipspace Rupture", "[ANIM] Master Reclaimer", "[ANIM] Inheritor",
	"M6D Magnum (Bronze)", "M6D Magnum (Silver)", "M6D Magnum (Gold)", "[ANIM] M6D Magnum (Platinum)",
	"MA5B Assault Rifle (Bronze)", "MA5B Assault Rifle (Silver)", "MA5B Assault Rifle (Gold)", "[ANIM] MA5B Assault Rifle (Platinum)",
	"M90 Shotgun (Bronze)", "M90 Shotgun (Silver)", "M90 Shotgun (Gold)", "[ANIM] M90 Shotgun (Platinum)",
	"S2 AM Sniper (Bronze)", "S2 AM Sniper (Silver)", "S2 AM Sniper (Gold)", "[ANIM] S2 AM Sniper (Platinum)",
	"M19 Rocket (Bronze)", "M19 Rocket (Silver)", "M19 Rocket (Gold)", "[ANIM] M19 Rocket (Platinum)",
	"Plasma Pistol (Bronze)", "Plasma Pistol (Silver)", "Plasma Pistol (Gold)", "[ANIM] Plasma Pistol (Platinum)",
	"Plasma Rifle (Bronze)", "Plasma Rifle (Silver)", "Plasma Rifle (Gold)", "[ANIM] Plasma Rifle (Platinum)",
	"Needler (Bronze)", "Needler (Silver)", "Needler (Gold)", "[ANIM] Needler (Platinum)",
	"Flamethrower (Bronze)", "Flamethrower (Silver)", "Flamethrower (Gold)", "[ANIM] Flamethrower (Platinum)",
	"Fuel Rod Gun (Bronze)", "Fuel Rod Gun (Silver)", "Fuel Rod Gun (Gold)", "[ANIM] Fuel Rod Gun (Platinum)",
	"[EVENT] Winter Contingency", "[EVENT] The Yappening", "[EVENT] Outbreak Night", "[EVENT] Halo Anniversary Gold",
	"Flag: Australia", "Flag: New Zealand", "Flag: United States", "Flag: United Kingdom",
	"Flag: Canada", "Flag: Japan", "Flag: Germany", "Flag: France",
	"Flag: Brazil", "Flag: Mexico", "Flag: Sweden", "Flag: South Korea",
	"Flag: Ireland", "Flag: Scotland", "Flag: Spain", "Flag: Italy",
	"Flag: Netherlands", "Flag: Poland", "Flag: Norway", "Flag: Finland",
	"Flag: Argentina", "Flag: Chile", "Flag: Philippines", "Flag: South Africa"
};

static const char *const k_country_names[FS_COUNTRY_COUNT] = {
	"Australia", "New Zealand", "United States", "United Kingdom",
	"Canada", "Japan", "Germany", "France",
	"Brazil", "Mexico", "Sweden", "South Korea",
	"Ireland", "Scotland", "Spain", "Italy",
	"Netherlands", "Poland", "Norway", "Finland",
	"Argentina", "Chile", "Philippines", "South Africa"
};

static const char *const k_corner_names[4] = {
	"TOP RIGHT", "TOP LEFT", "BOTTOM LEFT", "BOTTOM RIGHT"
};

static const char *const k_spartan_presets[5] = {
	"MK-V STANDARD", "ODST DROP POD", "CQB BREACHER", "RECON STEALTH", "LEGENDARY CMDR"
};

static const char *const k_elite_presets[5] = {
	"ELITE MINOR", "ELITE MAJOR", "COMMANDER / ZEALOT", "SPEC-OPS STEALTH", "CUSTOM MODULAR"
};

static struct fs_cosmetic_pack s_packs[FS_MAX_COSMETIC_PACKS];
static int s_pack_count = 0;
static struct fs_pack_nameplate s_pack_nps[FS_MAX_PACK_NAMEPLATES];
static int s_pack_np_count = 0;
static int s_pack_id_map[FS_NAMEPLATE_MAX_ID + 1]; /* -1 if none, else index in s_pack_nps */
static int s_packs_initialized = 0;

static void reset_pack_registry(void)
{
	int i;
	s_pack_count = 0;
	s_pack_np_count = 0;
	for (i = 0; i <= FS_NAMEPLATE_MAX_ID; i++) s_pack_id_map[i] = -1;
	s_packs_initialized = 1;
}

static int find_pack_by_id(const char *pack_id)
{
	int i;
	for (i = 0; i < s_pack_count; i++)
	{
		if (strcmp(s_packs[i].pack_id, pack_id) == 0) return i;
	}
	return -1;
}

static void parse_pack_manifest_dir(const char *pack_dir, const char *folder_name)
{
	char man_path[640], line[384];
	FILE *fp;
	struct fs_cosmetic_pack pk;
	int pk_idx = -1;

	if (!pack_dir || !folder_name) return;
	snprintf(man_path, sizeof(man_path), "%s\\manifest.txt", pack_dir);
	fp = fopen(man_path, "r");
	if (!fp) return;

	memset(&pk, 0, sizeof(pk));
	snprintf(pk.pack_id, sizeof(pk.pack_id), "%s", folder_name);
	snprintf(pk.pack_name, sizeof(pk.pack_name), "%s", folder_name);
	pk.season_num = 1;
	snprintf(pk.season_title, sizeof(pk.season_title), "Season 1");
	pk.first_item = s_pack_np_count;

	while (fgets(line, sizeof(line), fp))
	{
		size_t ln = strlen(line);
		while (ln > 0 && (line[ln - 1] == '\r' || line[ln - 1] == '\n')) line[--ln] = '\0';
		if (strncmp(line, "PACK_ID:", 8) == 0 && line[8])
			snprintf(pk.pack_id, sizeof(pk.pack_id), "%s", line + 8);
		else if (strncmp(line, "PACK_NAME:", 10) == 0 && line[10])
			snprintf(pk.pack_name, sizeof(pk.pack_name), "%s", line + 10);
		else if (strncmp(line, "SEASON:", 7) == 0)
			pk.season_num = atoi(line + 7);
		else if (strncmp(line, "SEASON_TITLE:", 13) == 0 && line[13])
			snprintf(pk.season_title, sizeof(pk.season_title), "%s", line + 13);
		else if (strncmp(line, "ITEM:", 5) == 0)
		{
			char *p = line + 5;
			char *toks[7];
			int nt = 0;
			if (pk_idx < 0)
			{
				if (find_pack_by_id(pk.pack_id) >= 0 || s_pack_count >= FS_MAX_COSMETIC_PACKS)
				{
					fclose(fp);
					return;
				}
				pk_idx = s_pack_count++;
				s_packs[pk_idx] = pk;
				s_packs[pk_idx].first_item = s_pack_np_count;
				s_packs[pk_idx].item_count = 0;
			}
			toks[nt++] = p;
			while (*p && nt < 7)
			{
				if (*p == '|') { *p = '\0'; toks[nt++] = p + 1; }
				p++;
			}
			if (nt >= 7 && s_pack_np_count < FS_MAX_PACK_NAMEPLATES)
			{
				int id = atoi(toks[0]);
				if (id >= FS_NAMEPLATE_STOCK_COUNT && id <= FS_NAMEPLATE_MAX_ID && s_pack_id_map[id] < 0)
				{
					int slot = s_pack_np_count++;
					struct fs_pack_nameplate *it = &s_pack_nps[slot];
					memset(it, 0, sizeof(*it));
					it->id = id;
					it->pack_idx = pk_idx;
					snprintf(it->slug, sizeof(it->slug), "%s", toks[1]);
					snprintf(it->name, sizeof(it->name), "%s", toks[2]);
					snprintf(it->category, sizeof(it->category), "%s", toks[3]);
					it->tier = atoi(toks[4]);
					it->cost_cr = atoi(toks[5]);
					snprintf(it->file_path, sizeof(it->file_path), "%s\\%s", pack_dir, toks[6]);
					s_pack_id_map[id] = slot;
					s_packs[pk_idx].item_count++;
				}
			}
		}
	}
	fclose(fp);
}

static void scan_packs_in_dir(const char *packs_dir)
{
#ifdef _WIN32
	char pat[640], sub[640];
	WIN32_FIND_DATAA fd;
	HANDLE h;
	if (!packs_dir || !packs_dir[0]) return;
	snprintf(pat, sizeof(pat), "%s\\*", packs_dir);
	h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do
	{
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
			fd.cFileName[0] != '.' && fd.cFileName[0] != '\0')
		{
			snprintf(sub, sizeof(sub), "%s\\%s", packs_dir, fd.cFileName);
			parse_pack_manifest_dir(sub, fd.cFileName);
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
#else
	(void)packs_dir;
#endif
}

int fs_cosmetics_scan_packs(const char *suite_root)
{
	char dirs[6][600];
	int i;
	reset_pack_registry();
	if (suite_root && suite_root[0])
	{
		snprintf(dirs[0], sizeof(dirs[0]), "%s\\Suite\\HubAssets\\cosmetics\\packs", suite_root);
		snprintf(dirs[1], sizeof(dirs[1]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\packs", suite_root);
		snprintf(dirs[2], sizeof(dirs[2]), "%s\\Faber_data\\cosmetics\\packs", suite_root);
	}
	else
	{
		dirs[0][0] = '\0';
		dirs[1][0] = '\0';
		dirs[2][0] = '\0';
	}
	snprintf(dirs[3], sizeof(dirs[3]), "Suite\\HubAssets\\cosmetics\\packs");
	snprintf(dirs[4], sizeof(dirs[4]), "Suite\\FaberCE\\Faber_data\\cosmetics\\packs");
	snprintf(dirs[5], sizeof(dirs[5]), "Faber_data\\cosmetics\\packs");
	for (i = 0; i < 6; i++) scan_packs_in_dir(dirs[i]);
	return s_pack_np_count;
}

int fs_cosmetics_pack_count(void) { return s_packs_initialized ? s_pack_count : 0; }
const struct fs_cosmetic_pack *fs_cosmetics_pack_get(int pack_idx)
{
	if (!s_packs_initialized || pack_idx < 0 || pack_idx >= s_pack_count) return NULL;
	return &s_packs[pack_idx];
}
int fs_cosmetics_pack_np_count(void) { return s_packs_initialized ? s_pack_np_count : 0; }
const struct fs_pack_nameplate *fs_cosmetics_pack_np_get(int idx)
{
	if (!s_packs_initialized || idx < 0 || idx >= s_pack_np_count) return NULL;
	return &s_pack_nps[idx];
}
const struct fs_pack_nameplate *fs_cosmetics_find_pack_np(int np_id)
{
	int slot;
	if (!s_packs_initialized || np_id < FS_NAMEPLATE_STOCK_COUNT || np_id > FS_NAMEPLATE_MAX_ID) return NULL;
	slot = s_pack_id_map[np_id];
	return (slot >= 0 && slot < s_pack_np_count) ? &s_pack_nps[slot] : NULL;
}

static unsigned char *load_cosmetic_rgba(const char *suite_root, const char *filename, int *out_w, int *out_h)
{
	char paths[6][600], cache_dir[600];
	int i, n = 0;
	if (fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		snprintf(paths[n++], sizeof(paths[0]), "%s\\%s", cache_dir, filename);
	if (suite_root && suite_root[0])
	{
		snprintf(paths[n++], sizeof(paths[0]), "%s\\Suite\\HubAssets\\cosmetics\\%s", suite_root, filename);
		snprintf(paths[n++], sizeof(paths[0]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\%s", suite_root, filename);
		snprintf(paths[n++], sizeof(paths[0]), "%s\\Faber_data\\cosmetics\\%s", suite_root, filename);
		snprintf(paths[n++], sizeof(paths[0]), "%s\\web\\faberlive\\%s", suite_root, filename);
	}
	else
	{
		snprintf(paths[n++], sizeof(paths[0]), "Suite\\HubAssets\\cosmetics\\%s", filename);
		snprintf(paths[n++], sizeof(paths[0]), "web\\faberlive\\%s", filename);
	}
	for (i = 0; i < n; i++)
	{
		unsigned char *buf = fs_art_load_image_rgba(paths[i], out_w, out_h);
		if (buf) return buf;
	}
	return NULL;
}

int fs_cosmetics_resolve_cache_dir(char *out_dir, size_t cap)
{
	if (!out_dir || cap == 0) return 0;
#ifdef _WIN32
	{
		char local_app[512], base[600];
		if (GetEnvironmentVariableA("LOCALAPPDATA", local_app, sizeof(local_app)) > 0)
		{
			snprintf(base, sizeof(base), "%s\\FaberOnline", local_app);
			CreateDirectoryA(base, NULL);
			snprintf(out_dir, cap, "%s\\cosmetics_cache", base);
			CreateDirectoryA(out_dir, NULL);
			return 1;
		}
	}
#endif
	snprintf(out_dir, cap, "cosmetics_cache");
	return 1;
}

static int is_valid_png_file(const char *path)
{
	static const unsigned char k_sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	unsigned char hdr[8];
	FILE *fp;
	size_t nr;
	if (!path || !path[0]) return 0;
	fp = fopen(path, "rb");
	if (!fp) return 0;
	nr = fread(hdr, 1, sizeof(hdr), fp);
	fclose(fp);
	return (nr == sizeof(hdr) && memcmp(hdr, k_sig, sizeof(hdr)) == 0) ? 1 : 0;
}

void fs_cosmetics_request_remote_np(struct fs_cosmetics_ctx *ctx, const char *api_base_url, int np_id, int signed_in)
{
	char cache_dir[600], local[600], tmp[600], url[320];
	if (!signed_in || np_id < 0 || np_id > FS_NAMEPLATE_MAX_ID)
		return;
	if (!fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		return;
	snprintf(local, sizeof(local), "%s\\np_%02d.png", cache_dir, np_id);
	if (is_valid_png_file(local))
	{
		if (ctx)
		{
			ctx->np_dl_state[np_id] = 2;
#ifdef _WIN32
			InterlockedIncrement(&ctx->np_ready_gen);
#endif
		}
		return;
	}
#ifdef _WIN32
	if (GetFileAttributesA(local) != INVALID_FILE_ATTRIBUTES)
		DeleteFileA(local);
#endif
	{
		extern int fs_updater_download_to_file(const char *url, const char *dest_path, char *err_buf, size_t err_sz);
		char err[96];
		snprintf(tmp, sizeof(tmp), "%s.part", local);
		snprintf(url, sizeof(url), "%s/nameplates/np_%02d.png",
			(api_base_url && api_base_url[0]) ? api_base_url : "https://halostats.cc", np_id);
		if (fs_updater_download_to_file(url, tmp, err, sizeof(err)) && is_valid_png_file(tmp))
		{
#ifdef _WIN32
			MoveFileExA(tmp, local, MOVEFILE_REPLACE_EXISTING);
			if (ctx)
			{
				ctx->np_dl_state[np_id] = 2;
				InterlockedIncrement(&ctx->np_ready_gen);
			}
#else
			rename(tmp, local);
			if (ctx) ctx->np_dl_state[np_id] = 2;
#endif
		}
		else
		{
			remove(tmp);
			if (ctx) ctx->np_dl_state[np_id] = 3;
		}
	}
}

void fs_cosmetics_ensure_emblem_atlases(struct fs_cosmetics_ctx *ctx, const char *api_base_url, int signed_in)
{
	static const char *const k_atlases[2] = { "emblems_fg_atlas.png", "emblems_bg_atlas.png" };
	char cache_dir[600], local[600], tmp[600], url[320], err[96];
	int i;
	if (!signed_in) return;
	if (!fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		return;
	for (i = 0; i < 2; i++)
	{
		snprintf(local, sizeof(local), "%s\\%s", cache_dir, k_atlases[i]);
		if (!is_valid_png_file(local))
		{
			extern int fs_updater_download_to_file(const char *url, const char *dest_path, char *err_buf, size_t err_sz);
			remove(local);
			snprintf(tmp, sizeof(tmp), "%s.part", local);
			snprintf(url, sizeof(url), "%s/%s",
				(api_base_url && api_base_url[0]) ? api_base_url : "https://halostats.cc", k_atlases[i]);
			if (fs_updater_download_to_file(url, tmp, err, sizeof(err)) && is_valid_png_file(tmp))
			{
#ifdef _WIN32
				MoveFileExA(tmp, local, MOVEFILE_REPLACE_EXISTING);
#else
				rename(tmp, local);
#endif
			}
			else
			{
				remove(tmp);
			}
		}
	}
	if (ctx)
	{
		if (!ctx->fg_atlas) ctx->fg_atlas = load_cosmetic_rgba(ctx->suite_root, "emblems_fg_atlas.png", &ctx->fg_w, &ctx->fg_h);
		if (!ctx->bg_atlas) ctx->bg_atlas = load_cosmetic_rgba(ctx->suite_root, "emblems_bg_atlas.png", &ctx->bg_w, &ctx->bg_h);
	}
}

#ifdef _WIN32
static DWORD WINAPI cosmetics_dl_worker(LPVOID param)
{
	struct fs_cosmetics_ctx *ctx = (struct fs_cosmetics_ctx *)param;
	CRITICAL_SECTION *cs = (CRITICAL_SECTION *)ctx->dl_lock;
	while (!ctx->dl_stop)
	{
		int np_id = -1;
		if (cs) EnterCriticalSection(cs);
		if (ctx->dl_q_head != ctx->dl_q_tail)
		{
			np_id = ctx->dl_queue[ctx->dl_q_head];
			ctx->dl_q_head = (ctx->dl_q_head + 1) % 64;
		}
		if (cs) LeaveCriticalSection(cs);
		if (np_id < 0)
		{
			WaitForSingleObject((HANDLE)ctx->dl_ev, 500);
			continue;
		}
		if (ctx->dl_stop) break;
		fs_cosmetics_request_remote_np(ctx, ctx->api_base_url, np_id, 1);
	}
	return 0;
}

static void cosmetics_enqueue_remote_np(struct fs_cosmetics_ctx *ctx, int np_id)
{
	CRITICAL_SECTION *cs;
	int next_tail;
	if (!ctx || !ctx->allow_remote_fetch || !ctx->dl_thread || !ctx->dl_lock) return;
	if (np_id < 0 || np_id > FS_NAMEPLATE_MAX_ID) return;
	if (ctx->np_dl_state[np_id] != 0) return;
	cs = (CRITICAL_SECTION *)ctx->dl_lock;
	EnterCriticalSection(cs);
	if (ctx->np_dl_state[np_id] == 0)
	{
		next_tail = (ctx->dl_q_tail + 1) % 64;
		if (next_tail != ctx->dl_q_head)
		{
			ctx->np_dl_state[np_id] = 1;
			ctx->dl_queue[ctx->dl_q_tail] = np_id;
			ctx->dl_q_tail = next_tail;
			if (ctx->dl_ev) SetEvent((HANDLE)ctx->dl_ev);
		}
	}
	LeaveCriticalSection(cs);
}
#endif

void fs_cosmetics_set_api_url(struct fs_cosmetics_ctx *ctx, const char *api_base_url, int allow_remote_fetch)
{
	if (!ctx) return;
	snprintf(ctx->api_base_url, sizeof(ctx->api_base_url), "%s",
		(api_base_url && api_base_url[0]) ? api_base_url : "https://halostats.cc");
	ctx->allow_remote_fetch = allow_remote_fetch ? 1 : 0;
#ifdef _WIN32
	if (ctx->allow_remote_fetch && !ctx->dl_thread)
	{
		CRITICAL_SECTION *cs = (CRITICAL_SECTION *)calloc(1, sizeof(CRITICAL_SECTION));
		if (cs)
		{
			InitializeCriticalSection(cs);
			ctx->dl_lock = cs;
			ctx->dl_ev = (void *)CreateEventA(NULL, FALSE, FALSE, NULL);
			ctx->dl_stop = 0;
			ctx->dl_thread = (void *)CreateThread(NULL, 0, cosmetics_dl_worker, ctx, 0, NULL);
		}
	}
#endif
}

static void fs_cosmetics_purge_stale_cache(void)
{
	char cache_dir[600], ver_path[620], cur_ver[32] = "";
	FILE *fp;
	if (!fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		return;
	snprintf(ver_path, sizeof(ver_path), "%s\\cache_version.txt", cache_dir);
	fp = fopen(ver_path, "r");
	if (fp)
	{
		if (fgets(cur_ver, sizeof(cur_ver), fp))
		{
			size_t ln = strlen(cur_ver);
			while (ln > 0 && (cur_ver[ln - 1] == '\r' || cur_ver[ln - 1] == '\n'))
				cur_ver[--ln] = '\0';
		}
		fclose(fp);
	}
	if (strcmp(cur_ver, FABERONLINE_VERSION_STRING) == 0)
		return;
#ifdef _WIN32
	{
		char pat[620], delp[640];
		WIN32_FIND_DATAA fd;
		HANDLE hf;
		snprintf(pat, sizeof(pat), "%s\\*.png", cache_dir);
		hf = FindFirstFileA(pat, &fd);
		if (hf != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				{
					snprintf(delp, sizeof(delp), "%s\\%s", cache_dir, fd.cFileName);
					DeleteFileA(delp);
				}
			} while (FindNextFileA(hf, &fd));
			FindClose(hf);
		}
	}
#endif
	fp = fopen(ver_path, "w");
	if (fp)
	{
		fprintf(fp, "%s\n", FABERONLINE_VERSION_STRING);
		fclose(fp);
	}
}

int fs_cosmetics_init(struct fs_cosmetics_ctx *ctx, SDL_Renderer *renderer, const char *suite_root)
{
	if (!ctx || !renderer) return 0;
	memset(ctx, 0, sizeof(*ctx));
	ctx->renderer = renderer;
	snprintf(ctx->suite_root, sizeof(ctx->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(ctx->api_base_url, sizeof(ctx->api_base_url), "https://halostats.cc");
	fs_cosmetics_purge_stale_cache();
	fs_cosmetics_scan_packs(ctx->suite_root);
	ctx->fg_atlas = load_cosmetic_rgba(ctx->suite_root, "emblems_fg_atlas.png", &ctx->fg_w, &ctx->fg_h);
	ctx->bg_atlas = load_cosmetic_rgba(ctx->suite_root, "emblems_bg_atlas.png", &ctx->bg_w, &ctx->bg_h);
	return 1;
}

void fs_cosmetics_shutdown(struct fs_cosmetics_ctx *ctx)
{
	int i;
	if (!ctx) return;
#ifdef _WIN32
	if (ctx->dl_thread)
	{
		InterlockedExchange(&ctx->dl_stop, 1);
		if (ctx->dl_ev) SetEvent((HANDLE)ctx->dl_ev);
		WaitForSingleObject((HANDLE)ctx->dl_thread, 3000);
		CloseHandle((HANDLE)ctx->dl_thread);
		ctx->dl_thread = NULL;
	}
	if (ctx->dl_ev) { CloseHandle((HANDLE)ctx->dl_ev); ctx->dl_ev = NULL; }
	if (ctx->dl_lock)
	{
		DeleteCriticalSection((CRITICAL_SECTION *)ctx->dl_lock);
		free(ctx->dl_lock);
		ctx->dl_lock = NULL;
	}
#endif
	for (i = 0; i < FS_EM_CACHE_CAP; i++)
	{
		if (ctx->em_cache[i].tex) SDL_DestroyTexture(ctx->em_cache[i].tex);
		ctx->em_cache[i].tex = NULL;
	}
	for (i = 0; i < FS_NP_CACHE_CAP; i++)
	{
		if (ctx->np_cache[i].tex) SDL_DestroyTexture(ctx->np_cache[i].tex);
		ctx->np_cache[i].tex = NULL;
	}
	free(ctx->fg_atlas);
	free(ctx->bg_atlas);
	ctx->fg_atlas = NULL;
	ctx->bg_atlas = NULL;
}

void fs_cosmetics_begin_frame(struct fs_cosmetics_ctx *ctx)
{
	if (ctx) ctx->frame_tick++;
}

static SDL_Texture *build_emblem_texture(struct fs_cosmetics_ctx *ctx, int fg, int bg, int sec, int c1, int c2, int c3)
{
	const int T = 64;
	unsigned int *pix;
	SDL_Texture *tex;
	int fg_tx = (fg % 16) * T, fg_ty = (fg / 16) * T;
	int bg_tx = (bg % 4) * T, bg_ty = (bg / 4) * T;
	int have_fg = (ctx->fg_atlas && ctx->fg_w >= fg_tx + T && ctx->fg_h >= fg_ty + T);
	int have_bg = (bg > 0 && ctx->bg_atlas && ctx->bg_w >= bg_tx + T && ctx->bg_h >= bg_ty + T);
	float pri_r = (float)k_halo_colors[c1][0], pri_g = (float)k_halo_colors[c1][1], pri_b = (float)k_halo_colors[c1][2];
	float sec_r = sec ? (float)k_halo_colors[c2][0] : pri_r;
	float sec_g = sec ? (float)k_halo_colors[c2][1] : pri_g;
	float sec_b = sec ? (float)k_halo_colors[c2][2] : pri_b;
	float bg_r = (float)k_halo_colors[c3][0], bg_g = (float)k_halo_colors[c3][1], bg_b = (float)k_halo_colors[c3][2];
	int py, px;

	pix = (unsigned int *)calloc((size_t)(T * T), sizeof(unsigned int));
	if (!pix) return NULL;

	for (py = 0; py < T; py++)
	{
		for (px = 0; px < T; px++)
		{
			float out_r = 0.0f, out_g = 0.0f, out_b = 0.0f, out_a = 0.0f;

			if (have_bg)
			{
				size_t bi = ((size_t)(bg_ty + py) * (size_t)ctx->bg_w + (size_t)(bg_tx + px)) * 4u;
				unsigned char ba = ctx->bg_atlas[bi];
				unsigned char blum = ctx->bg_atlas[bi + 1];
				if (ba > 0)
				{
					float af = (float)ba / 255.0f;
					if (blum <= 24) { out_r = 6.0f; out_g = 10.0f; out_b = 18.0f; }
					else if (blum <= 165)
					{
						float sh = (float)blum / 148.0f;
						out_r = bg_r * sh; out_g = bg_g * sh; out_b = bg_b * sh;
						if (out_r > 255.0f) out_r = 255.0f;
						if (out_g > 255.0f) out_g = 255.0f;
						if (out_b > 255.0f) out_b = 255.0f;
					}
					else
					{
						float st = (float)(blum - 165) / 90.0f;
						float br = bg_r * 1.12f, bgc = bg_g * 1.12f, bb = bg_b * 1.12f;
						if (br > 255.0f) br = 255.0f;
						if (bgc > 255.0f) bgc = 255.0f;
						if (bb > 255.0f) bb = 255.0f;
						out_r = br + (255.0f - br) * st * 0.85f;
						out_g = bgc + (255.0f - bgc) * st * 0.85f;
						out_b = bb + (255.0f - bb) * st * 0.85f;
					}
					out_a = af;
				}
			}

			if (have_fg)
			{
				size_t fi;
				unsigned char b0, lum, cls, a6;
				if (px >= 1 && py >= 2)
				{
					size_t si = ((size_t)(fg_ty + py - 2) * (size_t)ctx->fg_w + (size_t)(fg_tx + px - 1)) * 4u;
					unsigned char sb0 = ctx->fg_atlas[si];
					unsigned char scls = (unsigned char)(sb0 >> 6);
					unsigned char sa6 = (unsigned char)(sb0 & 63);
					if (scls != 0 && (sec || scls != 2) && sa6 > 0)
					{
						float sh_a = ((float)sa6 / 63.0f) * 0.55f;
						out_r *= (1.0f - sh_a);
						out_g *= (1.0f - sh_a);
						out_b *= (1.0f - sh_a);
						if (!have_bg && out_a < sh_a)
						{
							out_a = sh_a;
							out_r = 4.0f; out_g = 8.0f; out_b = 16.0f;
						}
					}
				}
				fi = ((size_t)(fg_ty + py) * (size_t)ctx->fg_w + (size_t)(fg_tx + px)) * 4u;
				b0 = ctx->fg_atlas[fi];
				lum = ctx->fg_atlas[fi + 1];
				cls = (unsigned char)(b0 >> 6);
				a6 = (unsigned char)(b0 & 63);
				if (cls != 0 && (sec || cls != 2) && a6 > 0)
				{
					float fa = (float)a6 / 63.0f;
					float flum = (float)lum / 255.0f;
					float fr, fg_c, fb, comb_a;
					if (cls == 3) { fr = 8.0f; fg_c = 12.0f; fb = 20.0f; }
					else if (cls == 2)
					{
						float sh = 0.28f + 0.72f * flum;
						float sp = (flum > 0.88f) ? (flum - 0.88f) * 1.4f * 255.0f : 0.0f;
						fr = sec_r * sh + sp; fg_c = sec_g * sh + sp; fb = sec_b * sh + sp;
					}
					else
					{
						float sh = 0.22f + 0.78f * flum;
						float sp = (flum > 0.90f) ? (flum - 0.90f) * 1.6f * 255.0f : 0.0f;
						fr = pri_r * sh + sp; fg_c = pri_g * sh + sp; fb = pri_b * sh + sp;
					}
					if (fr > 255.0f) fr = 255.0f;
					if (fg_c > 255.0f) fg_c = 255.0f;
					if (fb > 255.0f) fb = 255.0f;
					comb_a = fa + out_a * (1.0f - fa);
					if (comb_a > 0.001f)
					{
						out_r = (fr * fa + out_r * out_a * (1.0f - fa)) / comb_a;
						out_g = (fg_c * fa + out_g * out_a * (1.0f - fa)) / comb_a;
						out_b = (fb * fa + out_b * out_a * (1.0f - fa)) / comb_a;
					}
					out_a = comb_a;
				}
			}

			if (out_a > 0.01f)
			{
				unsigned int ur = (unsigned int)clamp_c((int)(out_r + 0.5f), 0, 255);
				unsigned int ug = (unsigned int)clamp_c((int)(out_g + 0.5f), 0, 255);
				unsigned int ub = (unsigned int)clamp_c((int)(out_b + 0.5f), 0, 255);
				unsigned int ua = (unsigned int)clamp_c((int)(out_a * 255.0f + 0.5f), 0, 255);
				pix[py * T + px] = ur | (ug << 8) | (ub << 16) | (ua << 24);
			}
		}
	}

	tex = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, T, T);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, T * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

static void fs_png_put_be32(unsigned char *p, unsigned long v)
{
	p[0] = (unsigned char)((v >> 24) & 0xFFu);
	p[1] = (unsigned char)((v >> 16) & 0xFFu);
	p[2] = (unsigned char)((v >> 8) & 0xFFu);
	p[3] = (unsigned char)(v & 0xFFu);
}

static int fs_png_write_chunk(FILE *f, const char tag[4], const unsigned char *data, unsigned long len)
{
	unsigned char hdr[8];
	unsigned char crc_b[4];
	uLong crc;
	fs_png_put_be32(hdr, len);
	memcpy(hdr + 4, tag, 4);
	if (fwrite(hdr, 1, 8, f) != 8) return 0;
	if (len > 0 && fwrite(data, 1, (size_t)len, f) != (size_t)len) return 0;
	crc = crc32(0L, Z_NULL, 0);
	crc = crc32(crc, (const Bytef *)tag, 4u);
	if (len > 0) crc = crc32(crc, (const Bytef *)data, (uInt)len);
	fs_png_put_be32(crc_b, (unsigned long)crc);
	return fwrite(crc_b, 1, 4, f) == 4;
}

static int fs_write_rgba_png(const char *path, const unsigned char *rgba, int w, int h)
{
	static const unsigned char k_sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	unsigned char ihdr[13];
	size_t stride, raw_len;
	unsigned char *raw;
	uLongf zcap;
	unsigned char *zbuf;
	char tmp[640];
	FILE *f;
	int y, ok = 0;

	if (!path || !rgba || w <= 0 || h <= 0)
		return 0;
	stride = (size_t)w * 4u;
	raw_len = (stride + 1u) * (size_t)h;
	raw = (unsigned char *)malloc(raw_len);
	if (!raw)
		return 0;
	for (y = 0; y < h; y++)
	{
		raw[(size_t)y * (stride + 1u)] = 0u;
		memcpy(raw + (size_t)y * (stride + 1u) + 1u, rgba + (size_t)y * stride, stride);
	}
	zcap = (uLongf)(raw_len + (raw_len >> 12) + (raw_len >> 14) + (raw_len >> 25) + 64u);
	zbuf = (unsigned char *)malloc((size_t)zcap);
	if (!zbuf)
	{
		free(raw);
		return 0;
	}
	{
		z_stream zs;
		int zok = 0;
		memset(&zs, 0, sizeof(zs));
		if (deflateInit(&zs, 6) == Z_OK)
		{
			zs.next_in = raw;
			zs.avail_in = (uInt)raw_len;
			zs.next_out = zbuf;
			zs.avail_out = (uInt)zcap;
			if (deflate(&zs, Z_FINISH) == Z_STREAM_END)
			{
				zcap = (uLongf)zs.total_out;
				zok = 1;
			}
			deflateEnd(&zs);
		}
		if (zok)
		{
			snprintf(tmp, sizeof(tmp), "%s.tmp", path);
			f = fopen(tmp, "wb");
			if (f)
			{
				fs_png_put_be32(ihdr, (unsigned long)w);
				fs_png_put_be32(ihdr + 4, (unsigned long)h);
				ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
				ok = (fwrite(k_sig, 1, 8, f) == 8) &&
					fs_png_write_chunk(f, "IHDR", ihdr, 13u) &&
					fs_png_write_chunk(f, "IDAT", zbuf, (unsigned long)zcap) &&
					fs_png_write_chunk(f, "IEND", NULL, 0u);
				fclose(f);
				if (ok)
				{
#ifdef _WIN32
					if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
						{ remove(tmp); ok = 0; }
#else
					if (rename(tmp, path) != 0)
						{ remove(tmp); ok = 0; }
#endif
				}
				else
				{
					remove(tmp);
				}
			}
		}
	}
	free(zbuf);
	free(raw);
	return ok;
}

static void fs_norm_slashes(char *p)
{
	if (!p) return;
	for (; *p; p++)
	{
		if (*p == '\\')
			*p = '/';
	}
}

int fs_cosmetics_export_emblem_png(
	struct fs_cosmetics_ctx *ctx,
	int fg, int bg, int sec,
	int c1, int c2, int c3,
	char *out_path, size_t out_cap)
{
	const int T = 64;
	char cache_dir[512];
	char file_path[640];
	unsigned char *rgba;
	int fg_tx, fg_ty, bg_tx, bg_ty, have_fg, have_bg;
	float pri_r, pri_g, pri_b, sec_r, sec_g, sec_b, bg_r, bg_g, bg_b;
	int py, px;

	if (!out_path || out_cap == 0)
		return 0;
	fg = clamp_c(fg, 0, FS_EMBLEM_FG_COUNT - 1);
	bg = clamp_c(bg, 0, FS_EMBLEM_BG_COUNT - 1);
	sec = sec ? 1 : 0;
	c1 = clamp_c(c1, 0, FS_HALO_COLOR_COUNT - 1);
	c2 = clamp_c(c2, 0, FS_HALO_COLOR_COUNT - 1);
	c3 = clamp_c(c3, 0, FS_HALO_COLOR_COUNT - 1);

	if (!fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		return 0;
	snprintf(file_path, sizeof(file_path), "%s\\emblems", cache_dir);
#ifdef _WIN32
	CreateDirectoryA(cache_dir, NULL);
	CreateDirectoryA(file_path, NULL);
#endif
	snprintf(file_path, sizeof(file_path), "%s\\emblems\\em_%d_%d_%d_%d_%d_%d.png",
		cache_dir, fg, bg, sec, c1, c2, c3);
	if (is_valid_png_file(file_path))
	{
		snprintf(out_path, out_cap, "%s", file_path);
		fs_norm_slashes(out_path);
		return 1;
	}

	rgba = (unsigned char *)calloc((size_t)(T * T * 4), 1u);
	if (!rgba)
		return 0;
	fg_tx = (fg % 16) * T; fg_ty = (fg / 16) * T;
	bg_tx = (bg % 4) * T; bg_ty = (bg / 4) * T;
	have_fg = (ctx && ctx->fg_atlas && ctx->fg_w >= fg_tx + T && ctx->fg_h >= fg_ty + T);
	have_bg = (ctx && bg > 0 && ctx->bg_atlas && ctx->bg_w >= bg_tx + T && ctx->bg_h >= bg_ty + T);
	pri_r = (float)k_halo_colors[c1][0]; pri_g = (float)k_halo_colors[c1][1]; pri_b = (float)k_halo_colors[c1][2];
	sec_r = sec ? (float)k_halo_colors[c2][0] : pri_r;
	sec_g = sec ? (float)k_halo_colors[c2][1] : pri_g;
	sec_b = sec ? (float)k_halo_colors[c2][2] : pri_b;
	bg_r = (float)k_halo_colors[c3][0]; bg_g = (float)k_halo_colors[c3][1]; bg_b = (float)k_halo_colors[c3][2];

	for (py = 0; py < T; py++)
	{
		for (px = 0; px < T; px++)
		{
			float out_r = 0.0f, out_g = 0.0f, out_b = 0.0f, out_a = 0.0f;
			if (have_bg)
			{
				size_t bi = ((size_t)(bg_ty + py) * (size_t)ctx->bg_w + (size_t)(bg_tx + px)) * 4u;
				unsigned char ba = ctx->bg_atlas[bi];
				unsigned char blum = ctx->bg_atlas[bi + 1];
				if (ba > 0)
				{
					float af = (float)ba / 255.0f;
					float sh = (blum <= 24) ? 0.12f : ((float)blum / 148.0f);
					out_r = bg_r * sh; out_g = bg_g * sh; out_b = bg_b * sh;
					if (out_r > 255.0f) out_r = 255.0f;
					if (out_g > 255.0f) out_g = 255.0f;
					if (out_b > 255.0f) out_b = 255.0f;
					out_a = af;
				}
			}
			else
			{
				/* Clean color-matched geometric badge when atlases haven't loaded yet */
				float u = ((float)px + 0.5f) / (float)T * 2.0f - 1.0f;
				float v = ((float)py + 0.5f) / (float)T * 2.0f - 1.0f;
				float au = u < 0 ? -u : u;
				float av = v < 0 ? -v : v;
				float hex = (au * 0.866f + av * 0.5f > av) ? (au * 0.866f + av * 0.5f) : av;
				if (hex <= 0.86f)
				{
					out_r = bg_r * 0.72f + 16.0f;
					out_g = bg_g * 0.72f + 18.0f;
					out_b = bg_b * 0.72f + 22.0f;
					out_a = 0.96f;
				}
				if (hex <= 0.86f && hex >= 0.76f)
				{
					out_r = pri_r; out_g = pri_g; out_b = pri_b; out_a = 1.0f;
				}
				if (au + av <= 0.44f && au + av >= 0.24f)
				{
					out_r = pri_r; out_g = pri_g; out_b = pri_b; out_a = 1.0f;
				}
				else if (au + av < 0.24f)
				{
					out_r = sec_r; out_g = sec_g; out_b = sec_b; out_a = 1.0f;
				}
			}

			if (have_fg)
			{
				size_t fi = ((size_t)(fg_ty + py) * (size_t)ctx->fg_w + (size_t)(fg_tx + px)) * 4u;
				unsigned char b0 = ctx->fg_atlas[fi];
				unsigned char lum = ctx->fg_atlas[fi + 1];
				unsigned char cls = (unsigned char)(b0 >> 6);
				unsigned char a6 = (unsigned char)(b0 & 63);
				if (cls != 0 && (sec || cls != 2) && a6 > 0)
				{
					float fa = (float)a6 / 63.0f;
					float flum = (float)lum / 255.0f;
					float fr = (cls == 3) ? 10.0f : ((cls == 2 ? sec_r : pri_r) * (0.28f + 0.72f * flum));
					float fg_c = (cls == 3) ? 14.0f : ((cls == 2 ? sec_g : pri_g) * (0.28f + 0.72f * flum));
					float fb = (cls == 3) ? 20.0f : ((cls == 2 ? sec_b : pri_b) * (0.28f + 0.72f * flum));
					float comb_a = fa + out_a * (1.0f - fa);
					if (comb_a > 0.001f)
					{
						out_r = (fr * fa + out_r * out_a * (1.0f - fa)) / comb_a;
						out_g = (fg_c * fa + out_g * out_a * (1.0f - fa)) / comb_a;
						out_b = (fb * fa + out_b * out_a * (1.0f - fa)) / comb_a;
					}
					out_a = comb_a;
				}
			}

			if (out_a > 0.01f)
			{
				size_t oi = ((size_t)py * (size_t)T + (size_t)px) * 4u;
				rgba[oi + 0] = (unsigned char)clamp_c((int)(out_r + 0.5f), 0, 255);
				rgba[oi + 1] = (unsigned char)clamp_c((int)(out_g + 0.5f), 0, 255);
				rgba[oi + 2] = (unsigned char)clamp_c((int)(out_b + 0.5f), 0, 255);
				rgba[oi + 3] = (unsigned char)clamp_c((int)(out_a * 255.0f + 0.5f), 0, 255);
			}
		}
	}

	if (fs_write_rgba_png(file_path, rgba, T, T))
	{
		free(rgba);
		snprintf(out_path, out_cap, "%s", file_path);
		fs_norm_slashes(out_path);
		return 1;
	}
	free(rgba);
	return 0;
}

static int try_load_fnp(const char *path, unsigned char **out_rgba, int *out_w, int *out_h);

int fs_cosmetics_export_nameplate_png(
	struct fs_cosmetics_ctx *ctx,
	int np_id,
	char *out_path, size_t out_cap)
{
	char cache_dir[512];
	char np_dir[640];
	char cand[6][640];
	int i, ncand = 0;
	unsigned char *rgba = NULL;
	int w = 0, h = 0;
	const int W = 256, H = 64;
	static const unsigned char tier_cols[4][2][3] = {
		{ {36, 22, 12}, {214, 138, 74} },
		{ {24, 32, 44}, {184, 200, 216} },
		{ {42, 32, 8},  {240, 190, 56} },
		{ {14, 28, 44}, {140, 238, 255} }
	};
	int tier;

	if (!out_path || out_cap == 0)
		return 0;
	np_id = clamp_c(np_id, 0, FS_NAMEPLATE_MAX_ID);
	if (!fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		return 0;

	/* 1. Check per-user cosmetics_cache PNG */
	snprintf(cand[ncand], sizeof(cand[0]), "%s\\np_%02d.png", cache_dir, np_id);
	if (is_valid_png_file(cand[ncand]))
	{
		snprintf(out_path, out_cap, "%s", cand[ncand]);
		fs_norm_slashes(out_path);
		return 1;
	}
	/* 2. Check local web PNG assets */
	ncand = 0;
	if (ctx && ctx->suite_root[0])
	{
		snprintf(cand[ncand++], sizeof(cand[0]), "%s\\web\\faberlive\\nameplates\\np_%02d.png", ctx->suite_root, np_id);
		snprintf(cand[ncand++], sizeof(cand[0]), "%s\\..\\..\\web\\faberlive\\nameplates\\np_%02d.png", ctx->suite_root, np_id);
	}
	snprintf(cand[ncand++], sizeof(cand[0]), "web\\faberlive\\nameplates\\np_%02d.png", np_id);
	for (i = 0; i < ncand; i++)
	{
		if (is_valid_png_file(cand[i]))
		{
			snprintf(out_path, out_cap, "%s", cand[i]);
			fs_norm_slashes(out_path);
			return 1;
		}
	}

	/* Ensure cache/nameplates output dir */
	snprintf(np_dir, sizeof(np_dir), "%s\\nameplates", cache_dir);
#ifdef _WIN32
	CreateDirectoryA(cache_dir, NULL);
	CreateDirectoryA(np_dir, NULL);
#endif
	snprintf(cand[0], sizeof(cand[0]), "%s\\np_%03d.png", np_dir, np_id);
	if (is_valid_png_file(cand[0]))
	{
		snprintf(out_path, out_cap, "%s", cand[0]);
		fs_norm_slashes(out_path);
		return 1;
	}

	/* 3. Decode stock or pack .fnp into PNG cache */
	ncand = 1;
	if (np_id >= FS_NAMEPLATE_STOCK_COUNT)
	{
		const struct fs_pack_nameplate *pn = fs_cosmetics_find_pack_np(np_id);
		if (pn && pn->file_path[0])
			snprintf(cand[ncand++], sizeof(cand[0]), "%s", pn->file_path);
		if (ctx && ctx->suite_root[0])
			snprintf(cand[ncand++], sizeof(cand[0]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\packs\\s1_ce_archives\\np_%d.fnp", ctx->suite_root, np_id);
		snprintf(cand[ncand++], sizeof(cand[0]), "Faber_data\\cosmetics\\packs\\s1_ce_archives\\np_%d.fnp", np_id);
	}
	else
	{
		if (ctx && ctx->suite_root[0])
		{
			snprintf(cand[ncand++], sizeof(cand[0]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", ctx->suite_root, np_id);
			snprintf(cand[ncand++], sizeof(cand[0]), "%s\\Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", ctx->suite_root, np_id);
		}
		snprintf(cand[ncand++], sizeof(cand[0]), "Suite\\FaberCE\\Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", np_id);
		snprintf(cand[ncand++], sizeof(cand[0]), "Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", np_id);
	}
	for (i = 1; i < ncand; i++)
	{
		if (try_load_fnp(cand[i], &rgba, &w, &h))
		{
			int ok = fs_write_rgba_png(cand[0], rgba, w, h);
			free(rgba);
			if (ok)
			{
				snprintf(out_path, out_cap, "%s", cand[0]);
				fs_norm_slashes(out_path);
				return 1;
			}
		}
	}

	/* 4. Queue remote download if allowed, and immediately emit metallic banner fallback PNG */
#ifdef _WIN32
	if (ctx && ctx->allow_remote_fetch)
		cosmetics_enqueue_remote_np(ctx, np_id);
#endif
	snprintf(cand[0], sizeof(cand[0]), "%s\\np_syn_%03d.png", np_dir, np_id);
	if (is_valid_png_file(cand[0]))
	{
		snprintf(out_path, out_cap, "%s", cand[0]);
		fs_norm_slashes(out_path);
		return 1;
	}
	rgba = (unsigned char *)malloc((size_t)(W * H * 4));
	if (!rgba)
		return 0;
	tier = (np_id >= 16 && np_id < 56) ? ((np_id - 16) % 4) : (np_id % 4);
	{
		int y, x;
		for (y = 0; y < H; y++)
		{
			float fy = (float)y / (float)(H - 1);
			for (x = 0; x < W; x++)
			{
				float fx = (float)x / (float)(W - 1);
				float sheen = 0.25f + 0.55f * fx + 0.20f * (1.0f - (fy > 0.5f ? (fy - 0.5f) * 2.0f : (0.5f - fy) * 2.0f));
				float scan = ((y % 3) == 0) ? 0.84f : 1.0f;
				int border = (x < 2 || x >= W - 2 || y < 2 || y >= H - 2);
				float rr, gg, bb;
				size_t oi = ((size_t)y * (size_t)W + (size_t)x) * 4u;
				if (border)
				{
					rr = (float)tier_cols[tier][1][0];
					gg = (float)tier_cols[tier][1][1];
					bb = (float)tier_cols[tier][1][2];
				}
				else
				{
					rr = ((float)tier_cols[tier][0][0] * (1.0f - sheen * 0.45f) + (float)tier_cols[tier][1][0] * (sheen * 0.45f)) * scan;
					gg = ((float)tier_cols[tier][0][1] * (1.0f - sheen * 0.45f) + (float)tier_cols[tier][1][1] * (sheen * 0.45f)) * scan;
					bb = ((float)tier_cols[tier][0][2] * (1.0f - sheen * 0.45f) + (float)tier_cols[tier][1][2] * (sheen * 0.45f)) * scan;
					if ((np_id % 4) == 3 && x > 140 && x < 236 && ((x + y * 2) % 24) < 3)
					{
						rr = rr * 0.7f + 76.0f;
						gg = gg * 0.7f + 76.0f;
						bb = bb * 0.7f + 76.0f;
					}
				}
				rgba[oi + 0] = (unsigned char)clamp_c((int)rr, 0, 255);
				rgba[oi + 1] = (unsigned char)clamp_c((int)gg, 0, 255);
				rgba[oi + 2] = (unsigned char)clamp_c((int)bb, 0, 255);
				rgba[oi + 3] = 255u;
			}
		}
	}
	if (fs_write_rgba_png(cand[0], rgba, W, H))
	{
		free(rgba);
		snprintf(out_path, out_cap, "%s", cand[0]);
		fs_norm_slashes(out_path);
		return 1;
	}
	free(rgba);
	return 0;
}

void fs_cosmetics_draw_emblem(
	struct fs_cosmetics_ctx *ctx,
	int fg, int bg, int sec,
	int c1, int c2, int c3,
	float x, float y, float size,
	unsigned char alpha)
{
	unsigned long long key;
	int i, empty = -1, lru = 0;
	unsigned long oldest = 0xFFFFFFFFUL;
	SDL_Texture *tex = NULL;
	SDL_FRect dst;

	if (!ctx || !ctx->renderer) return;
	fg = clamp_c(fg, 0, FS_EMBLEM_FG_COUNT - 1);
	bg = clamp_c(bg, 0, FS_EMBLEM_BG_COUNT - 1);
	sec = sec ? 1 : 0;
	c1 = clamp_c(c1, 0, FS_HALO_COLOR_COUNT - 1);
	c2 = clamp_c(c2, 0, FS_HALO_COLOR_COUNT - 1);
	c3 = clamp_c(c3, 0, FS_HALO_COLOR_COUNT - 1);

	key = 0x400000000000ULL | ((unsigned long long)fg << 36) | ((unsigned long long)bg << 30) |
		((unsigned long long)sec << 28) | ((unsigned long long)c1 << 16) | ((unsigned long long)c2 << 8) | (unsigned long long)c3;

	for (i = 0; i < FS_EM_CACHE_CAP; i++)
	{
		if (ctx->em_cache[i].tex && ctx->em_cache[i].key == key)
		{
			ctx->em_cache[i].last_used = ctx->frame_tick;
			tex = ctx->em_cache[i].tex;
			break;
		}
		if (!ctx->em_cache[i].tex && empty < 0) empty = i;
		if (ctx->em_cache[i].tex && ctx->em_cache[i].last_used < oldest)
		{
			oldest = ctx->em_cache[i].last_used;
			lru = i;
		}
	}

	if (!tex)
	{
		tex = build_emblem_texture(ctx, fg, bg, sec, c1, c2, c3);
		if (tex)
		{
			int slot = (empty >= 0) ? empty : lru;
			if (ctx->em_cache[slot].tex) SDL_DestroyTexture(ctx->em_cache[slot].tex);
			ctx->em_cache[slot].key = key;
			ctx->em_cache[slot].tex = tex;
			ctx->em_cache[slot].last_used = ctx->frame_tick;
		}
	}

	if (tex)
	{
		dst.x = x; dst.y = y; dst.w = size; dst.h = size;
		SDL_SetTextureAlphaMod(tex, alpha);
		SDL_RenderTexture(ctx->renderer, tex, NULL, &dst);
	}
}

static int try_load_fnp(const char *path, unsigned char **out_rgba, int *out_w, int *out_h)
{
	FILE *fp;
	unsigned char hdr[16];
	unsigned short w, h;
	unsigned long comp_sz, raw_sz, i;
	unsigned char *comp, *raw;
	z_stream strm;
	int rc;

	fp = fopen(path, "rb");
	if (!fp) return 0;
	if (fread(hdr, 1, 16, fp) != 16 || memcmp(hdr, "FNP1", 4) != 0) { fclose(fp); return 0; }
	w = (unsigned short)hdr[4] | ((unsigned short)hdr[5] << 8);
	h = (unsigned short)hdr[6] | ((unsigned short)hdr[7] << 8);
	comp_sz = (unsigned long)hdr[8] | ((unsigned long)hdr[9] << 8) |
		((unsigned long)hdr[10] << 16) | ((unsigned long)hdr[11] << 24);
	raw_sz = (unsigned long)hdr[12] | ((unsigned long)hdr[13] << 8) |
		((unsigned long)hdr[14] << 16) | ((unsigned long)hdr[15] << 24);
	if (w == 0 || h == 0 || raw_sz != (unsigned long)w * (unsigned long)h * 4UL ||
		comp_sz == 0 || comp_sz > (2UL * 1024UL * 1024UL))
	{
		fclose(fp);
		return 0;
	}
	comp = (unsigned char *)malloc(comp_sz);
	raw = (unsigned char *)malloc(raw_sz);
	if (!comp || !raw) { free(comp); free(raw); fclose(fp); return 0; }
	if (fread(comp, 1, comp_sz, fp) != comp_sz) { free(comp); free(raw); fclose(fp); return 0; }
	fclose(fp);

	memset(&strm, 0, sizeof(strm));
	strm.next_in = comp;
	strm.avail_in = (uInt)comp_sz;
	strm.next_out = raw;
	strm.avail_out = (uInt)raw_sz;
	if (inflateInit(&strm) != Z_OK) { free(comp); free(raw); return 0; }
	rc = inflate(&strm, Z_FINISH);
	inflateEnd(&strm);
	free(comp);
	if (rc != Z_STREAM_END && !(rc == Z_OK && strm.total_out == raw_sz))
	{
		free(raw);
		return 0;
	}

	/* .fnp stores little-endian ARGB pixel32 ([B,G,R,A]); swap B/R -> [R,G,B,A] for RGBA32 */
	for (i = 0; i < raw_sz; i += 4)
	{
		unsigned char b = raw[i];
		raw[i] = raw[i + 2];
		raw[i + 2] = b;
	}
	*out_rgba = raw;
	*out_w = (int)w;
	*out_h = (int)h;
	return 1;
}

static SDL_Texture *build_synthetic_nameplate(struct fs_cosmetics_ctx *ctx, int np_id)
{
	const int W = 256, H = 64;
	static const unsigned char tier_cols[4][2][3] = {
		{ {36, 22, 12}, {214, 138, 74} },   /* Bronze */
		{ {24, 32, 44}, {184, 200, 216} },  /* Silver */
		{ {42, 32, 8},  {240, 190, 56} },   /* Gold */
		{ {14, 28, 44}, {140, 238, 255} }   /* Platinum */
	};
	int tier = (np_id >= 16 && np_id < 56) ? ((np_id - 16) % 4) : (np_id % 4);
	unsigned int *pix = (unsigned int *)malloc((size_t)(W * H) * 4u);
	SDL_Texture *tex;
	int y, x;
	if (!pix) return NULL;
	for (y = 0; y < H; y++)
	{
		float fy = (float)y / (float)(H - 1);
		for (x = 0; x < W; x++)
		{
			float fx = (float)x / (float)(W - 1);
			float sheen = 0.25f + 0.55f * fx + 0.20f * (1.0f - (fy > 0.5f ? (fy - 0.5f) * 2.0f : (0.5f - fy) * 2.0f));
			float scan = ((y % 3) == 0) ? 0.84f : 1.0f;
			int border = (x < 2 || x >= W - 2 || y < 2 || y >= H - 2);
			float rr, gg, bb;
			if (border)
			{
				rr = tier_cols[tier][1][0]; gg = tier_cols[tier][1][1]; bb = tier_cols[tier][1][2];
			}
			else
			{
				rr = (tier_cols[tier][0][0] * (1.0f - sheen * 0.45f) + tier_cols[tier][1][0] * (sheen * 0.45f)) * scan;
				gg = (tier_cols[tier][0][1] * (1.0f - sheen * 0.45f) + tier_cols[tier][1][1] * (sheen * 0.45f)) * scan;
				bb = (tier_cols[tier][0][2] * (1.0f - sheen * 0.45f) + tier_cols[tier][1][2] * (sheen * 0.45f)) * scan;
				if ((np_id % 4) == 3 && x > 140 && x < 236 && ((x + y * 2) % 24) < 3)
				{
					rr = rr * 0.7f + 76.0f; gg = gg * 0.7f + 76.0f; bb = bb * 0.7f + 76.0f;
				}
			}
			{
				unsigned int ur = (unsigned int)clamp_c((int)rr, 0, 255);
				unsigned int ug = (unsigned int)clamp_c((int)gg, 0, 255);
				unsigned int ub = (unsigned int)clamp_c((int)bb, 0, 255);
				pix[y * W + x] = ur | (ug << 8) | (ub << 16) | (0xFFU << 24);
			}
		}
	}
	tex = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, W, H);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, pix, W * 4);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
	}
	free(pix);
	return tex;
}

static SDL_Texture *build_nameplate_texture(struct fs_cosmetics_ctx *ctx, int np_id, int *out_is_synthetic)
{
	char paths[6][640];
	unsigned char *rgba = NULL;
	int w = 0, h = 0, i, npaths = 0;
	SDL_Texture *tex = NULL;
	if (out_is_synthetic) *out_is_synthetic = 0;

	/* Check per-user on-demand cosmetics cache and local web PNGs first so updated art always renders */
	{
		char cache_dir[600];
		int pn = 0;
		if (fs_cosmetics_resolve_cache_dir(cache_dir, sizeof(cache_dir)))
		{
			snprintf(paths[pn], sizeof(paths[0]), "%s\\np_%02d.png", cache_dir, np_id);
			if (is_valid_png_file(paths[pn]))
				pn++;
			else
				remove(paths[pn]);
		}
		snprintf(paths[pn++], sizeof(paths[0]), "%s\\web\\faberlive\\nameplates\\np_%02d.png", ctx->suite_root, np_id);
		snprintf(paths[pn++], sizeof(paths[0]), "%s\\..\\..\\web\\faberlive\\nameplates\\np_%02d.png", ctx->suite_root, np_id);
		snprintf(paths[pn++], sizeof(paths[0]), "web\\faberlive\\nameplates\\np_%02d.png", np_id);
		for (i = 0; i < pn; i++)
		{
			rgba = fs_art_load_image_rgba(paths[i], &w, &h);
			if (rgba && w > 0 && h > 0)
			{
				tex = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
				if (tex)
				{
					SDL_UpdateTexture(tex, NULL, rgba, w * 4);
					SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
					SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
				}
				free(rgba);
				if (tex) return tex;
			}
			free(rgba);
			rgba = NULL;
		}
	}

	if (np_id >= FS_NAMEPLATE_STOCK_COUNT)
	{
		const struct fs_pack_nameplate *pn = fs_cosmetics_find_pack_np(np_id);
		if (pn && pn->file_path[0])
		{
			snprintf(paths[npaths++], sizeof(paths[0]), "%s", pn->file_path);
		}
		snprintf(paths[npaths++], sizeof(paths[0]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\packs\\s1_ce_archives\\np_%d.fnp", ctx->suite_root, np_id);
		snprintf(paths[npaths++], sizeof(paths[0]), "Faber_data\\cosmetics\\packs\\s1_ce_archives\\np_%d.fnp", np_id);
	}
	else
	{
		snprintf(paths[npaths++], sizeof(paths[0]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", ctx->suite_root, np_id);
		snprintf(paths[npaths++], sizeof(paths[0]), "%s\\Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", ctx->suite_root, np_id);
		snprintf(paths[npaths++], sizeof(paths[0]), "Suite\\FaberCE\\Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", np_id);
		snprintf(paths[npaths++], sizeof(paths[0]), "Faber_data\\cosmetics\\nameplates\\np_%02d.fnp", np_id);
	}

	for (i = 0; i < npaths; i++)
	{
		if (try_load_fnp(paths[i], &rgba, &w, &h))
		{
			tex = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
			if (tex)
			{
				SDL_UpdateTexture(tex, NULL, rgba, w * 4);
				SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
				SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
			}
			free(rgba);
			if (tex) return tex;
		}
	}

	if (out_is_synthetic) *out_is_synthetic = 1;
#ifdef _WIN32
	cosmetics_enqueue_remote_np(ctx, np_id);
#endif
	return build_synthetic_nameplate(ctx, np_id);
}

void fs_cosmetics_draw_nameplate(
	struct fs_cosmetics_ctx *ctx,
	int np_id,
	float x, float y, float w, float h,
	unsigned char alpha)
{
	int i, empty = -1, lru = 0, is_syn = 0;
	unsigned long oldest = 0xFFFFFFFFUL;
	SDL_Texture *tex = NULL;
	SDL_FRect dst;

	if (!ctx || !ctx->renderer) return;
	np_id = clamp_c(np_id, 0, FS_NAMEPLATE_MAX_ID);

	for (i = 0; i < FS_NP_CACHE_CAP; i++)
	{
		if (ctx->np_cache[i].tex && ctx->np_cache[i].id == np_id)
		{
			if (ctx->np_cache[i].is_synthetic && ctx->np_dl_state[np_id] == 2)
			{
				SDL_DestroyTexture(ctx->np_cache[i].tex);
				ctx->np_cache[i].tex = NULL;
				ctx->np_cache[i].is_synthetic = 0;
				if (empty < 0) empty = i;
				break;
			}
			ctx->np_cache[i].last_used = ctx->frame_tick;
			tex = ctx->np_cache[i].tex;
			break;
		}
		if (!ctx->np_cache[i].tex && empty < 0) empty = i;
		if (ctx->np_cache[i].tex && ctx->np_cache[i].last_used < oldest)
		{
			oldest = ctx->np_cache[i].last_used;
			lru = i;
		}
	}

	if (!tex)
	{
		tex = build_nameplate_texture(ctx, np_id, &is_syn);
		if (tex)
		{
			int slot = (empty >= 0) ? empty : lru;
			if (ctx->np_cache[slot].tex) SDL_DestroyTexture(ctx->np_cache[slot].tex);
			ctx->np_cache[slot].id = np_id;
			ctx->np_cache[slot].tex = tex;
			ctx->np_cache[slot].last_used = ctx->frame_tick;
			ctx->np_cache[slot].is_synthetic = is_syn;
		}
	}

	if (tex)
	{
		dst.x = x; dst.y = y; dst.w = w; dst.h = h;
		SDL_SetTextureAlphaMod(tex, alpha);
		SDL_RenderTexture(ctx->renderer, tex, NULL, &dst);
	}
}

void fs_cosmetics_draw_nameplate_rounded(
	struct fs_cosmetics_ctx *ctx,
	struct fs_art_ctx *art,
	int np_id,
	float x, float y, float w, float h,
	float radius, int top_only,
	unsigned char alpha)
{
	int i, empty = -1, lru = 0, is_syn = 0;
	unsigned long oldest = 0xFFFFFFFFUL;
	SDL_Texture *tex = NULL;

	if (!ctx || !ctx->renderer) return;
	if (!art)
	{
		fs_cosmetics_draw_nameplate(ctx, np_id, x, y, w, h, alpha);
		return;
	}
	np_id = clamp_c(np_id, 0, FS_NAMEPLATE_MAX_ID);

	for (i = 0; i < FS_NP_CACHE_CAP; i++)
	{
		if (ctx->np_cache[i].tex && ctx->np_cache[i].id == np_id)
		{
			if (ctx->np_cache[i].is_synthetic && ctx->np_dl_state[np_id] == 2)
			{
				SDL_DestroyTexture(ctx->np_cache[i].tex);
				ctx->np_cache[i].tex = NULL;
				ctx->np_cache[i].is_synthetic = 0;
				if (empty < 0) empty = i;
				break;
			}
			ctx->np_cache[i].last_used = ctx->frame_tick;
			tex = ctx->np_cache[i].tex;
			break;
		}
		if (!ctx->np_cache[i].tex && empty < 0) empty = i;
		if (ctx->np_cache[i].tex && ctx->np_cache[i].last_used < oldest)
		{
			oldest = ctx->np_cache[i].last_used;
			lru = i;
		}
	}

	if (!tex)
	{
		tex = build_nameplate_texture(ctx, np_id, &is_syn);
		if (tex)
		{
			int slot = (empty >= 0) ? empty : lru;
			if (ctx->np_cache[slot].tex) SDL_DestroyTexture(ctx->np_cache[slot].tex);
			ctx->np_cache[slot].id = np_id;
			ctx->np_cache[slot].tex = tex;
			ctx->np_cache[slot].last_used = ctx->frame_tick;
			ctx->np_cache[slot].is_synthetic = is_syn;
		}
	}

	if (tex)
	{
		if (top_only)
			fs_art_draw_rounded_top_texture(art, tex, x, y, w, h, radius, 255, 255, 255, alpha);
		else
			fs_art_draw_cover_texture(art, tex, x, y, w, h, radius, 255, 255, 255, alpha);
	}
}

void fs_cosmetics_color_rgb(int color_idx, unsigned char *r, unsigned char *g, unsigned char *b)
{
	int c = clamp_c(color_idx, 0, FS_HALO_COLOR_COUNT - 1);
	if (r) *r = k_halo_colors[c][0];
	if (g) *g = k_halo_colors[c][1];
	if (b) *b = k_halo_colors[c][2];
}

const char *fs_cosmetics_color_name(int color_idx) { return k_color_names[clamp_c(color_idx, 0, FS_HALO_COLOR_COUNT - 1)]; }
const char *fs_cosmetics_fg_name(int fg) { return k_fg_names[clamp_c(fg, 0, FS_EMBLEM_FG_COUNT - 1)]; }
const char *fs_cosmetics_bg_name(int bg) { return k_bg_names[clamp_c(bg, 0, FS_EMBLEM_BG_COUNT - 1)]; }
const char *fs_cosmetics_nameplate_name(int np_id)
{
	if (np_id >= FS_NAMEPLATE_STOCK_COUNT)
	{
		const struct fs_pack_nameplate *pn = fs_cosmetics_find_pack_np(np_id);
		if (pn && pn->name[0]) return pn->name;
		return "Seasonal Nameplate";
	}
	return k_np_names[clamp_c(np_id, 0, FS_NAMEPLATE_COUNT - 1)];
}
const char *fs_cosmetics_country_name(int country_idx) { return k_country_names[clamp_c(country_idx, 0, FS_COUNTRY_COUNT - 1)]; }
const char *fs_cosmetics_corner_name(int corner_idx) { return k_corner_names[clamp_c(corner_idx, 0, 3)]; }
const char *fs_cosmetics_spartan_preset_name(int preset_idx) { return k_spartan_presets[clamp_c(preset_idx, 0, 4)]; }
const char *fs_cosmetics_elite_preset_name(int preset_idx) { return k_elite_presets[clamp_c(preset_idx, 0, 4)]; }

const char *fs_cosmetics_armor_slot_name(int species, int slot_idx)
{
	static const char *const s_spartan[8] = {
		"01. HELMET", "02. CHEST", "03. L. SHOULDER", "04. R. SHOULDER",
		"05. FOREARMS", "06. LEGS", "07. VISOR", "08. UTILITY"
	};
	static const char *const s_elite[4] = {
		"01. ARMS", "02. HELMET / MANDIBLES", "03. LEGS", "04. CHEST / TORSO"
	};
	if (species == 1) return s_elite[clamp_c(slot_idx, 0, 3)];
	return s_spartan[clamp_c(slot_idx, 0, 7)];
}

void fs_cosmetics_apply_spartan_preset(struct fs_faberce_cosmetics *c, int preset)
{
	int i;
	if (!c) return;
	c->armor_species = 0;
	c->spartan_preset = clamp_c(preset, 0, 4);
	switch (c->spartan_preset)
	{
	case 1: for (i = 0; i < 8; i++) c->armor_regions[i] = 1; c->armor_primary = 4; c->armor_secondary = 1; c->armor_visor = 9; break;
	case 2: for (i = 0; i < 8; i++) c->armor_regions[i] = 2; c->armor_primary = 2; c->armor_secondary = 0; c->armor_visor = 5; break;
	case 3: for (i = 0; i < 8; i++) c->armor_regions[i] = 3; c->armor_primary = 13; c->armor_secondary = 11; c->armor_visor = 11; break;
	case 4: for (i = 0; i < 8; i++) c->armor_regions[i] = 3; c->armor_primary = 10; c->armor_secondary = 5; c->armor_visor = 5; break;
	default: for (i = 0; i < 8; i++) c->armor_regions[i] = 0; c->armor_primary = 6; c->armor_secondary = 5; c->armor_visor = 5; break;
	}
}

void fs_cosmetics_apply_elite_preset(struct fs_faberce_cosmetics *c, int preset)
{
	int i;
	if (!c) return;
	c->armor_species = 1;
	c->elite_preset = clamp_c(preset, 0, 4);
	switch (c->elite_preset)
	{
	case 1: c->armor_regions[0] = 1; c->armor_regions[1] = 0; c->armor_regions[2] = 0; c->armor_regions[3] = 0; c->armor_primary = 2; c->armor_secondary = 5; c->armor_visor = 9; break;
	case 2: c->armor_regions[0] = 1; c->armor_regions[1] = 1; c->armor_regions[2] = 1; c->armor_regions[3] = 0; c->armor_primary = 5; c->armor_secondary = 0; c->armor_visor = 9; break;
	case 3: c->armor_regions[0] = 0; c->armor_regions[1] = 0; c->armor_regions[2] = 0; c->armor_regions[3] = 0; c->armor_primary = 1; c->armor_secondary = 8; c->armor_visor = 8; break;
	case 4: c->armor_primary = 9; c->armor_secondary = 11; c->armor_visor = 5; break;
	default: for (i = 0; i < 4; i++) c->armor_regions[i] = 0; c->armor_primary = 10; c->armor_secondary = 9; c->armor_visor = 9; break;
	}
}

static const struct fs_visor_style_desc k_visor_styles[FS_VISOR_STYLE_COUNT] = {
	{  0, "Standard Gold",        250, 204,  21, 133,  77,  14,  5, 0,   0 },
	{  1, "UNSC Chrome",          226, 232, 240,  71,  85, 105,  0, 0,   0 },
	{  2, "Field Olive",          132, 169, 108,  54,  77,  41, 13, 0,   0 },
	{  3, "Cobalt MK-V",           59, 130, 246,  30,  58, 138, 10, 0,   0 },
	{  4, "Midnight Obsidian",     71,  85, 105,   9,  13,  22,  1, 1,  50 },
	{  5, "Crimson Stalker",      239,  68,  68, 127,  29,  29,  2, 1,  50 },
	{  6, "Emerald Cartographer",  34, 197,  94,  20,  83,  45,  6, 2,  75 },
	{  7, "Slipspace Cyan",        34, 211, 238,  14, 116, 144,  9, 2,  75 },
	{  8, "Covenant Violet",      168,  85, 247,  76,  29, 149,  8, 2,  75 },
	{  9, "Blood Gulch Copper",   251, 146,  60, 124,  45,  18, 14, 3, 100 },
	{ 10, "Arctic Platinum",      248, 250, 252, 100, 116, 139,  0, 3, 100 },
	{ 11, "Flood Necrotic",       163, 230,  53,  54,  83,  20, 13, 3, 100 },
	{ 12, "Cortana Hologram",      96, 165, 250,  29,  78, 216,  3, 4, 150 },
	{ 13, "Solar Flare",          253, 224,  71, 234,  88,  12,  5, 4, 150 },
	{ 14, "Forerunner Hardlight", 103, 232, 249,  99, 102, 241,  9, 5, 200 },
	{ 15, "Mythic Prism",         244, 114, 182,  56, 189, 248,  7, 5, 200 }
};

const struct fs_visor_style_desc *fs_cosmetics_visor_get(int visor_id)
{
	return &k_visor_styles[clamp_c(visor_id, 0, FS_VISOR_STYLE_COUNT - 1)];
}

static const struct fs_armor_fx_desc k_armor_fx[FS_ARMOR_FX_COUNT] = {
	{  0, "None (Standard)",     "none",  FS_FX_NONE,      100, 116, 139,  30,  41,  59, 0,   0, "Clean stock MJOLNIR with no particle emitter" },
	{  1, "Shield Shimmer",      "spine", FS_FX_AURA,       56, 189, 248,   3, 105, 161, 0,   0, "Subtle CE energy-shield hex ripple" },
	{  2, "Cryo Mist",           "head",  FS_FX_MIST,      186, 230, 253,   2, 132, 199, 0,   0, "Pillar of Autumn cryo-bay frost wisps" },
	{  3, "Overcharge Sparks",   "spine", FS_FX_SPARKS,    250, 204,  21, 180,  83,   9, 0,   0, "Occasional amber fusion-pack sparks" },
	{  4, "Covenant Plasma",     "head",  FS_FX_FLAME,     168,  85, 247,  76,  29, 149, 1,  50, "Swirling violet plasma exhaust" },
	{  5, "Sentinel Pulse",      "spine", FS_FX_RING,       34, 197,  94,  20,  83,  45, 1,  50, "Pulsing emerald Forerunner scan rings" },
	{  6, "Canyon Embers",       "spine", FS_FX_SPARKS,    251, 146,  60, 154,  52,  18, 2,  75, "Rising Blood Gulch cinder sparks" },
	{  7, "Sidewinder Flurry",   "aura",  FS_FX_MIST,      224, 242, 254,  14, 165, 233, 2,  75, "Swirling arctic ice crystals" },
	{  8, "Flood Pestilence",    "spine", FS_FX_SPORE,     163, 230,  53,  54,  83,  20, 2,  75, "Drifting necrotic Flood spore cloud" },
	{  9, "Grunt Birthday",      "head",  FS_FX_CONFETTI,  244, 114, 182, 253, 224,  71, 3, 100, "Festive multicolor confetti & stars" },
	{ 10, "Solar Flame",         "head",  FS_FX_FLAME,     251, 146,  60, 220,  38,  38, 3, 100, "Classic roaring amber-crimson helmet flames" },
	{ 11, "Cartographer Halo",   "head",  FS_FX_RING,      103, 232, 249,  37,  99, 235, 3, 100, "Orbiting cyan holographic Installation 04 ring" },
	{ 12, "Slipspace Lightning", "spine", FS_FX_LIGHTNING,  56, 189, 248,  99, 102, 241, 4, 150, "Crackling electric-blue slipspace arcs" },
	{ 13, "Blue Flame",          "head",  FS_FX_FLAME,      96, 165, 250,  29,  78, 216, 4, 150, "Iconic incandescent blue helmet flames" },
	{ 14, "Hardlight Crown",     "head",  FS_FX_RING,      103, 232, 249, 129, 140, 248, 5, 200, "Floating Forerunner hardlight glyph halo" },
	{ 15, "Mythic Supernova",    "aura",  FS_FX_LIGHTNING, 244, 114, 182,  56, 189, 248, 5, 200, "Prismatic plasma arcs + radiant orbital motes" }
};

const struct fs_armor_fx_desc *fs_cosmetics_armor_fx_get(int fx_id)
{
	return &k_armor_fx[clamp_c(fx_id, 0, FS_ARMOR_FX_COUNT - 1)];
}

static const struct fs_skin_desc k_weapon_skins[FS_WEAPON_SKIN_COUNT] = {
	{  0, "Standard Issue",       FS_SKIN_PAT_STOCK,   148, 163, 184,  51,  65,  85, 203, 213, 225, 0,   0, "Factory UNSC & Covenant armory finish" },
	{  1, "UNSC Field Olive",     FS_SKIN_PAT_MATTE,   132, 169, 108,  54,  77,  41, 163, 190, 140, 0,   0, "Matte tactical olive drab field coat" },
	{  2, "Canyon Desert Tan",    FS_SKIN_PAT_CAMO,    214, 180, 124, 120,  88,  48, 238, 214, 168, 0,   0, "Arid Blood Gulch sand-camo wrap" },
	{  3, "ODST Matte Carbon",    FS_SKIN_PAT_MATTE,   100, 116, 139,  15,  23,  42, 148, 163, 184, 0,   0, "Low-glare orbital drop trooper slate" },
	{  4, "Pillar Alloy",         FS_SKIN_PAT_ALLOY,   203, 213, 225,  71,  85, 105, 248, 250, 252, 1,  50, "Brushed Autumn titanium alloy plating" },
	{  5, "Gulch Rust",           FS_SKIN_PAT_CAMO,    234,  88,  12, 124,  45,  18, 251, 146,  60, 1,  50, "Weathered red-clay outpost patina" },
	{  6, "AOTCR Snow Tiger",     FS_SKIN_PAT_STRIPE,  226, 232, 240,  56, 189, 248, 240, 249, 255, 2,  75, "Ice-canyon winter stripe camouflage" },
	{  7, "Truth & Recon Purple", FS_SKIN_PAT_ALLOY,   168,  85, 247,  59,   7, 100, 216, 180, 254, 2,  75, "Iridescent Covenant cruiser nanolaminate" },
	{  8, "Cartographer Azure",   FS_SKIN_PAT_CIRCUIT,  56, 189, 248,  12,  74, 110, 125, 211, 252, 2,  75, "Silent Cartographer coastal glyph etch" },
	{  9, "Flood Corruption",     FS_SKIN_PAT_HAZARD,  163, 230,  53,  54,  83,  20, 190, 242, 100, 3, 100, "Bioluminescent parasite warning pattern" },
	{ 10, "Maw Reactor Hazard",   FS_SKIN_PAT_HAZARD,  239,  68,  68, 127,  29,  29, 250, 204,  21, 3, 100, "High-temp fusion reactor hazard striping" },
	{ 11, "Sangheili Gold",       FS_SKIN_PAT_ALLOY,   250, 204,  21, 133,  77,  14, 254, 240, 138, 3, 100, "Ceremonial Zealot gilded specular alloy" },
	{ 12, "Sentinel Forge",       FS_SKIN_PAT_CIRCUIT, 245, 158,  11,  69,  26,   3, 103, 232, 249, 4, 150, "343 Foundry bronze with cyan trace lines" },
	{ 13, "Spec-Ops Obsidian",    FS_SKIN_PAT_MATTE,    99, 102, 241,  17,  24,  39, 165, 180, 252, 4, 150, "Deep-indigo stealth Spec-Ops composite" },
	{ 14, "Hardlight Circuit",    FS_SKIN_PAT_CIRCUIT, 103, 232, 249,  49,  46, 129, 224, 242, 254, 5, 200, "Pulse-etched Forerunner hardlight matrix" },
	{ 15, "Mythic Reclaimer",     FS_SKIN_PAT_MYTHIC,  244, 114, 182,  14, 116, 144, 253, 224,  71, 5, 200, "Prismatic chromatic-shift Reclaimer coat" }
};

static const struct fs_skin_desc k_armor_skins[FS_ARMOR_SKIN_COUNT] = {
	{  0, "Standard MJOLNIR",     FS_SKIN_PAT_STOCK,   148, 163, 184,  51,  65,  85, 203, 213, 225, 0,   0, "Unmodified MJOLNIR Mk.V / Sangheili plate" },
	{  1, "Mk.V Olive Coating",   FS_SKIN_PAT_MATTE,   101, 138,  76,  38,  56,  28, 163, 190, 140, 0,   0, "Standard Reach-issued olive battleplate" },
	{  2, "Sidewinder Arctic",    FS_SKIN_PAT_CAMO,    226, 232, 240, 100, 116, 139, 255, 255, 255, 0,   0, "Sub-zero glacial recon armor coating" },
	{  3, "UNSC Naval Cobalt",    FS_SKIN_PAT_ALLOY,    59, 130, 246,  30,  58, 138, 147, 197, 253, 0,   0, "Fleet security brushed cobalt finish" },
	{  4, "Pillar Titanium",      FS_SKIN_PAT_ALLOY,   203, 213, 225,  51,  65,  85, 248, 250, 252, 1,  50, "Polished titanium-A ceremonial plating" },
	{  5, "Blood Gulch Ochre",    FS_SKIN_PAT_CAMO,    217, 119,   6, 120,  53,  15, 253, 186, 116, 1,  50, "Sun-baked sandstone tactical coating" },
	{  6, "AOTCR Snow Tiger",     FS_SKIN_PAT_STRIPE,  186, 230, 253,  30,  64, 175, 240, 249, 255, 2,  75, "Glacial tiger-stripe assault armor coat" },
	{  7, "Truth & Recon Alloy",  FS_SKIN_PAT_ALLOY,   168,  85, 247,  76,  29, 149, 233, 213, 255, 2,  75, "Captured Covenant violet nanolaminate" },
	{  8, "343 Swamp Recon",      FS_SKIN_PAT_CAMO,     34, 197,  94,  20,  83,  45, 134, 239, 172, 2,  75, "Wetland containment emerald-drab wrap" },
	{  9, "Flood Corruption",     FS_SKIN_PAT_HAZARD,  163, 230,  53,  63,  98,  18, 217, 249, 157, 3, 100, "Quarantine-breach necrotic hazard finish" },
	{ 10, "Crimson Valkyrie",     FS_SKIN_PAT_STRIPE,  239,  68,  68, 127,  29,  29, 252, 165, 165, 3, 100, "Crimson shock-trooper stripe livery" },
	{ 11, "Helljumper Stealth",   FS_SKIN_PAT_MATTE,    71,  85, 105,   9,  13,  22, 148, 163, 184, 3, 100, "Radar-absorbent matte obsidian stealth" },
	{ 12, "Sentinel Gilded",      FS_SKIN_PAT_ALLOY,   250, 204,  21, 113,  63,  18, 254, 249, 195, 4, 150, "Installation monitor gold-anodized plate" },
	{ 13, "Rampant Hologram",     FS_SKIN_PAT_CIRCUIT,  96, 165, 250,  30,  58, 138, 191, 219, 254, 4, 150, "Shimmering AI-matrix cobalt weave" },
	{ 14, "Hardlight Circuit",    FS_SKIN_PAT_CIRCUIT, 103, 232, 249,  49,  46, 129, 224, 242, 254, 5, 200, "Luminous Forerunner foundry circuit coat" },
	{ 15, "Mythic Ascendant",     FS_SKIN_PAT_MYTHIC,  244, 114, 182,  56, 189, 248, 253, 224,  71, 5, 200, "Prismatic Reclaimer iridescent overdrive" }
};

const struct fs_skin_desc *fs_cosmetics_weapon_skin_get(int skin_id)
{
	return &k_weapon_skins[clamp_c(skin_id, 0, FS_WEAPON_SKIN_COUNT - 1)];
}

const struct fs_skin_desc *fs_cosmetics_armor_skin_get(int skin_id)
{
	return &k_armor_skins[clamp_c(skin_id, 0, FS_ARMOR_SKIN_COUNT - 1)];
}

int fs_cosmetics_s2_emblem_tier(int fg)
{
	int rel;
	if (fg < FS_EMBLEM_STOCK_COUNT || fg >= FS_EMBLEM_FG_COUNT) return 0;
	rel = fg - FS_EMBLEM_STOCK_COUNT;
	if (rel < 8) return 1;
	if (rel < 16) return 2;
	if (rel < 24) return 3;
	if (rel < 28) return 4;
	return 5;
}

int fs_cosmetics_s2_emblem_cost(int fg)
{
	static const int k_tier_cost[6] = { 0, 50, 75, 100, 150, 200 };
	int tier = fs_cosmetics_s2_emblem_tier(fg);
	return k_tier_cost[clamp_c(tier, 0, 5)];
}
