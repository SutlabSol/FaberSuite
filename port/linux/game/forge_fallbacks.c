/*
FORGE_FALLBACKS.C

What the game and the port's game units ask of Forge (port/forge) on the
builds that do not compile it. Forge is built into the Windows build only
(tools/windows_build.py); the Linux, Android and web builds still compile
the units that ask after it (bots.c, menu_functions.c, randomizer.c,
ui_widget.c), so this file gives them what Forge's own would: no Forge
session, and no Forge preview picture, so the Tag Injector's own is drawn.
The Windows build compiles this file too, to nothing.
*/

#if !defined(HALO_WINDOWS) || defined(HALO_FABER_NO_FORGE)

/* ---------- definitions */

struct bitmap_data;

/* ---------- globals */

/* port/forge/src/forge_runtime_tags.c's: nonzero while a Forge session is
being played, which these builds never play */
int g_forge_session_enabled = 0;

/* ---------- public code */

/* port/forge/src/forge_runtime_tags.c's: the picture of the tag chosen in
Forge's menus; with none, ui_widget.c draws tag_preview_picture() */
struct bitmap_data *forge_tag_preview_get_bitmap(void)
{
	return (struct bitmap_data *)0;
}

/* port/forge/src/forge_3d_mode.c's: the Faber release string, or NULL elsewhere */
char const *forge_version_string(void)
{
	return (char const *)0;
}

/* port/forge/src/forge_runtime_tags.c's: base cache tag count before injected/loose tags */
unsigned int forge_get_base_map_tag_count(void)
{
	return 0x7FFFFFFFU;
}

int forge_ff_get_map_config_raw(unsigned char *out10, int max_bytes)
{
	(void)out10; (void)max_bytes;
	return 0;
}

int forge_ff_get_trigger_raw(int index, unsigned char *out_active, unsigned char *out_cond, unsigned char *out_act, unsigned char *out_chan, short *out_param)
{
	(void)index; (void)out_active; (void)out_cond; (void)out_act; (void)out_chan; (void)out_param;
	return 0;
}

int forge_ff_get_marker_ext(float x, float y, float z, float *out_radius, unsigned char *out_cond, unsigned char *out_act, unsigned char *out_chan)
{
	(void)x; (void)y; (void)z; (void)out_radius; (void)out_cond; (void)out_act; (void)out_chan;
	return 0;
}

int forge_ff_get_zone_markers(unsigned char ff_type, float *out_xyz3, float *out_radius, unsigned char *out_channel, int max_count)
{
	(void)ff_type; (void)out_xyz3; (void)out_radius; (void)out_channel; (void)max_count;
	return 0;
}

void forge_ui_theme_reload(void)
{
}

#ifdef HALO_FABER_NO_FORGE
#include "cseries/cseries.h"
#include "halo_port_limits.h"
#include "launchpad_mode.h"
#include "spv3_coop.h"

int forge_network_version_is_isolated(void)
{
	if (launchpad_active_title() == _launchpad_title_spv3 || spv3_coop_is_spv3_map(NULL))
		return 1;
	return 0;
}

long forge_get_network_version(void)
{
	if (launchpad_active_title() == _launchpad_title_spv3 || spv3_coop_is_spv3_map(NULL))
		return (long)SPV3_NET_VERSION;
	return (long)HALO_PORT_NETWORK_VERSION;
}

int forge_get_readable_donor_map_path(char const *leaf_map, char *out_buf, unsigned long out_sz)
{
	(void)leaf_map;
	if (out_buf && out_sz > 0)
		out_buf[0] = '\0';
	return 0;
}

int forge_extract_tag_from_donor_map_to_ocetags(
	char const *donor_map_path,
	unsigned long group_tag,
	char const *tag_path,
	char const *label_opt)
{
	(void)donor_map_path;
	(void)group_tag;
	(void)tag_path;
	(void)label_opt;
	return 0;
}

long forge_resolve_engine_tag(unsigned long group_tag, char const *tag_path, char const *fallback_donor)
{
	(void)group_tag;
	(void)tag_path;
	(void)fallback_donor;
	return -1L;
}
#endif /* HALO_FABER_NO_FORGE */

#endif /* !HALO_WINDOWS || HALO_FABER_NO_FORGE */
