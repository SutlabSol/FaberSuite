#include "fs_cosmetics.h"
#include "fs_art.h"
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
	"Seventh Column", "Marathon", "Gas Mask", "Bullseye", "Surge", "Da Bomb", "Frown", "Phoenix",
	"Starburst", "Sergeant", "Smiley", "Buzzsaw", "Asterisk", "Honeycomb", "Tri-Junction", "Demon Mask",
	"Vortex", "Double Chevron", "Number 0", "Number 1", "Number 2", "Number 3", "Number 4", "Number 5",
	"Number 6", "Number 7", "Number 8", "Number 9", "Capsule", "Inverted Triad", "Club", "Diamond",
	"Crescent", "Rebreather", "Pinwheel", "Hawk Swords", "Heart", "Kiss", "Mark of Shame", "Spade",
	"Target Ring", "Trident", "Anvil", "Plasma Grenade", "Lightning", "V-Wings", "Military Star",
	"Recruit", "Tomcat", "Triad", "Bear Claw", "Wasp", "Campfire", "Active Rooster", "Cup of Death",
	"Bulltrue", "Leo", "Drone", "Atomic", "Grunt", "Dog Tags", "Yin Yang", "No Camping",
	"Radioactive", "Crosshairs", "Anchor", "Runes", "Cone'd", "Flaming Ninja", "Stuck", "Halt",
	"Black Widow", "Flaming Horns", "Wolf", "Valkyrie", "Spartan Helmet", "Pirate", "Snake", "Headshot",
	"Skull King", "Spartan Swords", "Horse", "Crossed Swords", "Helmet", "Jolly Roger", "Spartan League", "Rank Up",
	"Wetworks", "Stealth", "Arrow on Target", "Killer Bee", "Operator", "Winged", "Anchored", "Hog Tire",
	"Pioneer", "Arrowhead", "Compass", "Missile", "Pathfinder", "Lens", "Grid", "Recon Bot",
	"Engineer", "Screw", "Wrench", "Network", "Rogue", "Muzzled", "Patch", "Avian",
	"Tracker", "Planetary", "The Trail", "Celestial", "Stalker", "Foxed", "Evil Stare", "The Eye",
	"Mastery", "Projectile", "Energy", "Hardlight", "Splatter", "Covenant", "Promethean", "Vehicular",
	"117", "Ordnance", "The Slayer", "Kingslayer", "Flag", "Extracted", "The Hill", "Baller",
	"Infected", "Dominated", "On Your Shield", "Raider", "Raider Distort", "Wiseguy", "1K Club", "LASO",
	"Overachiever", "ONI", "Guilty", "Flying Colors", "Corbulo", "Prime", "Unicorn", "Falcon",
	"Bonebreaker", "Assassin", "Bulletproof", "Spartan", "Mjolnir", "Shark", "Manta Ray", "Hyena",
	"Panther", "Eagle", "Rhino", "Tyrannosaur", "Viper"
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
	char dirs[4][600];
	int i;
	reset_pack_registry();
	if (suite_root && suite_root[0])
	{
		snprintf(dirs[0], sizeof(dirs[0]), "%s\\Suite\\FaberCE\\Faber_data\\cosmetics\\packs", suite_root);
		snprintf(dirs[1], sizeof(dirs[1]), "%s\\Faber_data\\cosmetics\\packs", suite_root);
	}
	else
	{
		snprintf(dirs[0], sizeof(dirs[0]), "Suite\\FaberCE\\Faber_data\\cosmetics\\packs");
		snprintf(dirs[1], sizeof(dirs[1]), "Faber_data\\cosmetics\\packs");
	}
	snprintf(dirs[2], sizeof(dirs[2]), "Suite\\FaberCE\\Faber_data\\cosmetics\\packs");
	snprintf(dirs[3], sizeof(dirs[3]), "Faber_data\\cosmetics\\packs");
	for (i = 0; i < 4; i++) scan_packs_in_dir(dirs[i]);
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

int fs_cosmetics_init(struct fs_cosmetics_ctx *ctx, SDL_Renderer *renderer, const char *suite_root)
{
	if (!ctx || !renderer) return 0;
	memset(ctx, 0, sizeof(*ctx));
	ctx->renderer = renderer;
	snprintf(ctx->suite_root, sizeof(ctx->suite_root), "%s", suite_root ? suite_root : ".");
	snprintf(ctx->api_base_url, sizeof(ctx->api_base_url), "https://halostats.cc");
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

	/* Check per-user on-demand cosmetics cache first, then staged/web PNG fallbacks */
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
