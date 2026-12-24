/*
LAUNCHPAD_MODE.C

Manages whether OpenCE is currently displaying the Launchpad root screen
or running one of the three titles (Original Xbox, OpenCE, Halo SPV3).
*/

#include "cseries.h"
#include "game/game.h"
#include "main/main.h"
#include "networking/network_game_globals.h"
#include "cache_subengine.h"
#include "launchpad_mode.h"
#include "spv3_coop.h"

#include <stdlib.h>
#include <string.h>

extern int halo_server_mode(void);
extern char const *config_string(char const *name);
extern boolean main_menu_is_active(void);
extern void main_menu_unload(void);
extern void main_goto_main_menu(void);

static boolean lp_initialized = FALSE;
static boolean lp_at_screen = FALSE;
static enum launchpad_title lp_active = _launchpad_title_opence;

void launchpad_mode_initialize(void)
{
	char const *menu_open;
	char const *net_test;
	char const *startup;
	int pre_title;

	char const *suite_mode;
	char const *ext_lp;

	if (lp_initialized)
		return;
	lp_initialized = TRUE;
	lp_at_screen = FALSE;
	lp_active = _launchpad_title_opence;

	if (halo_server_mode())
		return;

	suite_mode = getenv("HALO_SUITE_MODE");
	if (suite_mode && suite_mode[0])
	{
		if (!strcmp(suite_mode, "xbox"))
			lp_active = _launchpad_title_xbox;
		else if (!strcmp(suite_mode, "spv3") || !strcmp(suite_mode, "spv34"))
			lp_active = _launchpad_title_spv3;
		else
			lp_active = _launchpad_title_opence;
		lp_at_screen = FALSE;
		return;
	}

	ext_lp = getenv("HALO_EXTERNAL_LAUNCHPAD");
	if (ext_lp && !strcmp(ext_lp, "1"))
	{
		lp_active = _launchpad_title_opence;
		lp_at_screen = FALSE;
		return;
	}

	menu_open = config_string("debug.menu_open");
	net_test = config_string("debug.network_test");
	if ((menu_open && menu_open[0]) || (net_test && net_test[0]))
		return;

	pre_title = launchpad_pre_initial_title();
	if (pre_title == _launchpad_title_xbox ||
		pre_title == _launchpad_title_opence ||
		pre_title == _launchpad_title_spv3)
	{
		lp_active = (enum launchpad_title)pre_title;
		lp_at_screen = FALSE;
		return;
	}

	/* FaberCE launches directly into its selected mode (never displays the legacy 3-card launchpad). */
	lp_active = _launchpad_title_opence;
	lp_at_screen = FALSE;
	return;
}

boolean launchpad_is_at_screen(void)
{
	launchpad_mode_initialize();
	return lp_at_screen;
}

boolean launchpad_spv3_full_ui_active(void)
{
	launchpad_mode_initialize();
	return !lp_at_screen && lp_active == _launchpad_title_spv3;
}

int launchpad_is_spv3_theme_active(void)
{
	launchpad_mode_initialize();
	if (lp_at_screen)
		return 0;
	if (main_menu_is_active() && lp_active != _launchpad_title_spv3)
		return 0;
	return cache_subengine_is_spv3() ? 1 : 0;
}

enum launchpad_title launchpad_active_title(void)
{
	launchpad_mode_initialize();
	return lp_active;
}

static void launchpad_teardown_network(void)
{
	if (game_connection() != _game_connection_local)
		game_connection_set(_game_connection_local);
	if (global_network_game_client_get())
		dispose_global_network_game_client();
	if (global_network_game_server_get())
		dispose_global_network_game_server();
}

void launchpad_select_title(enum launchpad_title title)
{
	launchpad_mode_initialize();
	launchpad_teardown_network();
	if (title != _launchpad_title_xbox &&
		title != _launchpad_title_opence &&
		title != _launchpad_title_spv3)
	{
		title = _launchpad_title_opence;
	}
	lp_active = title;
	lp_at_screen = FALSE;
	cache_subengine_on_mode_switch();
	if (main_menu_is_active())
		main_menu_unload();
	main_goto_main_menu();
}

void launchpad_return_to_screen(void)
{
	extern void faber_guide_close(void);
	launchpad_mode_initialize();
	if (halo_server_mode())
		return;
	faber_guide_close();
	launchpad_teardown_network();
	cache_subengine_on_mode_switch();
	if (main_menu_is_active())
		main_menu_unload();
	exit(0);
}
