/*
CONFLUENCE_MAPS.C

Catalogs installed SPV3 and Stubbs maps for mode-scoped Co-op and Competitive
menus without modifying Custom Edition map lists or vanilla .map/.yelo caches.
*/

#include "cseries.h"
#include "text/unicode.h"

#include "custom_edition_cache.h"
#include "confluence_modes.h"
#include "confluence_maps.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void platform_translate_data_path(const char *xbox_path, char *host_path, unsigned long host_path_size);
extern int platform_enum_host_files(const char *host_dir, void (*callback)(const char *name, void *context), void *context);

enum
{
	CONFLUENCE_MAX_ENTRIES = 64,
};

struct confluence_map_entry
{
	char level_name[128];
	wchar_t display_name[64];
	wchar_t description[192];
	short sort_weight;
	short display_index;
};

struct confluence_map_metadata
{
	char const *stem;
	short weight;
	wchar_t const *title;
	wchar_t const *desc;
};

static const struct confluence_map_metadata stubbs_coop_meta[] =
{
	{ "a10_plaza", 10, L"Welcome to Punchbowl", L"Chapter 1 Co-op\r\nPunchbowl Plaza\r\n\r\nZombie Powers" },
	{ "a30_greenhouse", 20, L"Greenhouse Labs", L"Chapter 2 Co-op\r\nGreenhouse Labs\r\n\r\nZombie Powers" },
	{ "a40_police_station", 30, L"Police Station", L"Chapter 3 Co-op\r\nPolice Station\r\n\r\nPossession Ready" },
	{ "a45_dance", 40, L"The Punchbowl Shuffle", L"Chapter 4 Co-op\r\nPlayable Dance Battle\r\n\r\n2-128 Players" },
	{ "a50_maul", 50, L"Shopping Maul", L"Chapter 5 Co-op\r\nMall Battle\r\n\r\nZombie Powers" },
	{ "a60_maulfight", 60, L"Punchbowl Coliseum", L"Chapter 6 Co-op\r\nBoss Showdown\r\n\r\nZombie Powers" },
	{ "b10_farm_house", 70, L"The Pain & The Plow", L"Chapter 7 Co-op\r\nFarmstead Siege\r\n\r\nVehicles & Hordes" },
	{ "b30_dam", 80, L"Good Intentions", L"Chapter 8 Co-op\r\nPunchbowl Dam\r\n\r\nZombie Powers" },
	{ "c10_offender", 90, L"The Sacking of Punchbowl", L"Chapter 9 Co-op\r\nMain Street\r\n\r\nZombie Powers" },
	{ "c30_lab", 100, L"The Gut Wrencher", L"Chapter 10 Co-op\r\nDr. Wye's Lab\r\n\r\nZombie Powers" },
	{ "c40_cityhall", 110, L"City Hall Showdown", L"Chapter 11 Co-op\r\nCity Hall Steps\r\n\r\nZombie Powers" },
	{ "c50_end", 120, L"His Own Medicine", L"Chapter 12 Co-op\r\nCampaign Finale\r\n\r\n2-128 Players" },
};

static const struct confluence_map_metadata stubbs_versus_meta[] =
{
	{ "a10_plaza", 10, L"Punchbowl Plaza", L"Large Sandbox\r\nIdeal for Hordes\r\n& Vehicles\r\n2-128 Players" },
	{ "a50_maul", 20, L"Shopping Maul", L"Mall CQB Arena\r\nHovertrucks &\r\nTight Corridors\r\n2-128 Players" },
	{ "b10_farm_house", 30, L"Punchbowl Farm", L"Open Farmstead\r\nTanks, Tractors\r\n& Zombie Hordes\r\n2-128 Players" },
	{ "b30_dam", 40, L"Punchbowl Dam", L"Wide Industrial\r\nCourtyard & High\r\nCatwalk Routes\r\n2-128 Players" },
	{ "c40_cityhall", 50, L"City Hall Steps", L"Urban Square\r\nCars & Riot Gear\r\nOpen Combat\r\n2-128 Players" },
	{ "a30_greenhouse", 60, L"Greenhouse Labs", L"Vertical Gardens\r\nGlass Walkways &\r\nAmbush Lanes\r\n2-128 Players" },
	{ "a40_police_station", 70, L"Police Station", L"Multi-Floor HQ\r\nPolice Cruisers\r\n& Cellblock CQB\r\n2-128 Players" },
	{ "a60_maulfight", 80, L"The Coliseum", L"Open Bowl Arena\r\nFast-Paced\r\nTeam Showdown\r\n2-128 Players" },
	{ "c10_offender", 90, L"Main Street Riot", L"Main Boulevard\r\nVehicle Convoy\r\nUrban Combat\r\n2-128 Players" },
	{ "c30_lab", 100, L"Dr. Wye's Lab", L"Sci-Fi Facility\r\nLasers & Tight\r\nZombie Corridors\r\n2-128 Players" },
	{ "c50_end", 110, L"Rooftop Finale", L"Compact Rooftop\r\nHigh-Altitude\r\nShowdown Arena\r\n2-128 Players" },
};

static struct
{
	struct confluence_map_entry entries[CONFLUENCE_LIST_COUNT][CONFLUENCE_MAX_ENTRIES];
	short counts[CONFLUENCE_LIST_COUNT];
	boolean scanned;
} confluence_maps;

static const struct confluence_map_metadata *find_meta(
	const struct confluence_map_metadata *table,
	size_t count,
	char const *stem)
{
	size_t i;

	for (i = 0; i < count; i++)
	{
		if (!_stricmp(table[i].stem, stem))
			return &table[i];
	}
	return NULL;
}

static short base_for_list(enum confluence_map_list_kind kind)
{
	switch (kind)
	{
	case _confluence_list_spv3_campaign: return CONFLUENCE_SPV3_CAMPAIGN_DISPLAY_BASE;
	case _confluence_list_spv3_firefight: return CONFLUENCE_SPV3_FIREFIGHT_DISPLAY_BASE;
	case _confluence_list_stubbs_coop: return CONFLUENCE_STUBBS_COOP_DISPLAY_BASE;
	case _confluence_list_stubbs_versus: return CONFLUENCE_STUBBS_VERSUS_DISPLAY_BASE;
	default: return 0;
	}
}

static void add_entry(
	enum confluence_map_list_kind kind,
	char const *prefix,
	char const *stem,
	struct confluence_map_metadata const *meta)
{
	short idx;
	struct confluence_map_entry *e;
	short base = base_for_list(kind);

	if (confluence_maps.counts[kind] >= CONFLUENCE_MAX_ENTRIES)
		return;
	idx = confluence_maps.counts[kind]++;
	e = &confluence_maps.entries[kind][idx];
	snprintf(e->level_name, sizeof(e->level_name), "%s%s", prefix, stem);
	if (meta)
	{
		ustrncpy(e->display_name, meta->title, NUMBEROF(e->display_name) - 1);
		ustrncpy(e->description, meta->desc, NUMBEROF(e->description) - 1);
		e->sort_weight = meta->weight;
	}
	else
	{
		size_t k;
		for (k = 0; stem[k] && k < NUMBEROF(e->display_name) - 1; k++)
			e->display_name[k] = (wchar_t)(unsigned char)(stem[k] == '_' ? ' ' : stem[k]);
		e->display_name[k] = 0;
		ustrncpy(e->description, L"Custom Scenario Map", NUMBEROF(e->description) - 1);
		e->sort_weight = 999;
	}
	e->display_name[NUMBEROF(e->display_name) - 1] = 0;
	e->description[NUMBEROF(e->description) - 1] = 0;
	e->display_index = (short)(base + idx);
}

static int compare_map_entry(const void *a, const void *b)
{
	const struct confluence_map_entry *ea = (const struct confluence_map_entry *)a;
	const struct confluence_map_entry *eb = (const struct confluence_map_entry *)b;

	if (ea->sort_weight != eb->sort_weight)
		return ea->sort_weight - eb->sort_weight;
	return _stricmp(ea->level_name, eb->level_name);
}

static void stubbs_enum_cb(const char *filename, void *context)
{
	size_t len;
	char stem[96];
	const struct confluence_map_metadata *meta_coop;
	const struct confluence_map_metadata *meta_vs;

	(void)context;
	if (!filename)
		return;
	if (!_stricmp(filename, "ui.map") || !_stricmp(filename, "bitmaps.map") ||
		!_stricmp(filename, "sounds.map") || !_stricmp(filename, "loc.map"))
	{
		return;
	}
	len = strlen(filename);
	if (len <= 4 || _stricmp(filename + len - 4, ".map") != 0 || len - 4 >= sizeof(stem))
		return;
	memcpy(stem, filename, len - 4);
	stem[len - 4] = 0;
	meta_coop = find_meta(stubbs_coop_meta, NUMBEROF(stubbs_coop_meta), stem);
	add_entry(_confluence_list_stubbs_coop, STUBBS_LEVEL_NAME_PREFIX, stem, meta_coop);
	if (_stricmp(stem, "a45_dance") != 0)
	{
		meta_vs = find_meta(stubbs_versus_meta, NUMBEROF(stubbs_versus_meta), stem);
		add_entry(_confluence_list_stubbs_versus, STUBBS_LEVEL_NAME_PREFIX, stem, meta_vs);
	}
}

void confluence_maps_scan(void)
{
	char host_dir[512];
	short k, i;

	memset(&confluence_maps, 0, sizeof(confluence_maps));
	platform_translate_data_path("d:\\stubbs_maps", host_dir, sizeof(host_dir));
	if (host_dir[0])
		platform_enum_host_files(host_dir, stubbs_enum_cb, NULL);

	for (k = 0; k < CONFLUENCE_LIST_COUNT; k++)
	{
		short base = base_for_list((enum confluence_map_list_kind)k);

		if (confluence_maps.counts[k] > 1)
			qsort(confluence_maps.entries[k], (size_t)confluence_maps.counts[k], sizeof(struct confluence_map_entry), compare_map_entry);
		for (i = 0; i < confluence_maps.counts[k]; i++)
			confluence_maps.entries[k][i].display_index = (short)(base + i);
	}
	confluence_maps.scanned = TRUE;
}

static struct confluence_map_entry *entry_for_display_index(short display_index)
{
	short k;

	if (!confluence_maps.scanned)
		confluence_maps_scan();
	for (k = 0; k < CONFLUENCE_LIST_COUNT; k++)
	{
		short base = base_for_list((enum confluence_map_list_kind)k);
		short idx = (short)(display_index - base);

		if (idx >= 0 && idx < confluence_maps.counts[k])
			return &confluence_maps.entries[k][idx];
	}
	return NULL;
}

short confluence_maps_count(enum confluence_map_list_kind list_kind)
{
	if (!confluence_maps.scanned)
		confluence_maps_scan();
	if (list_kind < 0 || list_kind >= CONFLUENCE_LIST_COUNT)
		return 0;
	return confluence_maps.counts[list_kind];
}

short confluence_maps_display_index(enum confluence_map_list_kind list_kind, short entry)
{
	if (!confluence_maps.scanned)
		confluence_maps_scan();
	if (list_kind < 0 || list_kind >= CONFLUENCE_LIST_COUNT)
		return NONE;
	if (entry < 0 || entry >= confluence_maps.counts[list_kind])
		return NONE;
	return confluence_maps.entries[list_kind][entry].display_index;
}

boolean confluence_maps_is_display_index(short display_index)
{
	return entry_for_display_index(display_index) != NULL;
}

short confluence_maps_find_display_index(char const *level_name)
{
	short k, i;

	if (!level_name || !level_name[0])
		return NONE;
	if (!confluence_maps.scanned)
		confluence_maps_scan();
	for (k = 0; k < CONFLUENCE_LIST_COUNT; k++)
	{
		for (i = 0; i < confluence_maps.counts[k]; i++)
		{
			if (!_stricmp(confluence_maps.entries[k][i].level_name, level_name))
				return confluence_maps.entries[k][i].display_index;
		}
	}
	return NONE;
}

char const *confluence_maps_level_name(short display_index)
{
	struct confluence_map_entry *e = entry_for_display_index(display_index);

	return e ? e->level_name : NULL;
}

wchar_t *confluence_maps_name(short display_index)
{
	struct confluence_map_entry *e = entry_for_display_index(display_index);

	return e ? e->display_name : NULL;
}

wchar_t *confluence_maps_description(short display_index)
{
	struct confluence_map_entry *e = entry_for_display_index(display_index);

	return e ? e->description : NULL;
}

boolean confluence_maps_is_campaign_display_index(short display_index)
{
	if (display_index >= CONFLUENCE_STUBBS_COOP_DISPLAY_BASE &&
		display_index < CONFLUENCE_STUBBS_COOP_DISPLAY_BASE + CONFLUENCE_MAPS_PER_LIST)
		return TRUE;
	return FALSE;
}

short confluence_maps_preview_frame(short display_index)
{
	if (display_index >= CONFLUENCE_STUBBS_COOP_DISPLAY_BASE &&
		display_index < CONFLUENCE_STUBBS_COOP_DISPLAY_BASE + CONFLUENCE_MAPS_PER_LIST)
		return 1;
	return 0;
}
