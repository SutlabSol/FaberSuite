/*
CONFLUENCE_PRE.C

Stubbs-only pre-engine check for FaberSuite (legacy 3-card launcher removed).
*/

#include "confluence_pre.h"
#include "platform.h"

#include <stdio.h>
#include <io.h>

static int cp_has_maps_dir(const char *destination)
{
	static const char *const required[] = { "bitmaps.map", "sounds.map", "ui.map" };
	char probe[1100];
	int i;

	if (!destination || !destination[0])
		return 0;
	for (i = 0; i < 3; i++)
	{
		FILE *f;
		snprintf(probe, sizeof(probe), "%s/maps/%s", destination, required[i]);
		f = fopen(probe, "rb");
		if (!f)
			return 0;
		fclose(f);
	}
	return 1;
}

int confluence_pre_run(const char *destination)
{
	if (destination && destination[0])
	{
		char probe[512];
		snprintf(probe, sizeof(probe), "%s/stubbs_maps", destination);
		if (cp_has_maps_dir(destination) || _access(probe, 0) == 0)
			return 1;
	}
	platform_log("Place Stubbs maps in GAME MAPS\\stubbs_maps via FaberSuite Content Setup");
	return 0;
}
