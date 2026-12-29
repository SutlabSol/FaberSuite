#include "fs_backend_api.h"
#include "fs_app_internal.h"
#include "fs_bg_extractor.h"
#include "fs_menu_scene.h"
#include "fs_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <shellapi.h>
#endif

static const struct fs_ui_theme_option k_themes[FS_UI_MAX_THEMES] = {
	{ "classic_blades_dark",  "Classic Blades (Dark)",  0, 0 },
	{ "classic_blades_light", "Classic Blades (Light)", 1, 0 },
	{ "halo_ce",              "Halo CE",                0, 1 },
	{ "halo_2",               "Halo 2",                 0, 1 },
	{ "halo_3",               "Halo 3",                 0, 1 },
	{ "odst",                 "ODST",                   0, 1 },
	{ "reach",                "Reach",                  0, 1 }
};

struct fs_ach_catalog_def
{
	const char *key;
	const char *title;
	const char *desc;
	int gs;
	int icon_idx;
};

/* Strictly per-game authentic achievement catalogs (mirrored from web/faberlive/functions/_lib/mcc_catalog.js) */
static const struct fs_ach_catalog_def k_ach_ce[] = {
	{ "ce_poa",          "The Autumn Leaves",          "Complete The Pillar of Autumn on any difficulty.",               10, 0 },
	{ "ce_halo",         "Installation 04",            "Complete Halo on any difficulty.",                               20, 1 },
	{ "ce_tnr",          "Truth and Reconciliation",   "Complete Truth and Reconciliation on any difficulty.",           20, 2 },
	{ "ce_carto",        "Silent Cartographer",        "Complete The Silent Cartographer on any difficulty.",            20, 3 },
	{ "ce_aotcr",        "Assault on the Control Room","Complete Assault on the Control Room on any difficulty.",        20, 4 },
	{ "ce_343gs",        "343 Guilty Spark",           "Complete 343 Guilty Spark on any difficulty.",                   20, 5 },
	{ "ce_library",      "The Library",                "Complete The Library on any difficulty.",                        20, 0 },
	{ "ce_two_betray",   "Double Trouble",             "Complete Two Betrayals on any difficulty.",                      20, 1 },
	{ "ce_keyes",        "Captain's Orders",           "Complete Keyes on any difficulty.",                              20, 2 },
	{ "ce_maw",          "Dust & Echoes",              "Complete The Maw on any difficulty.",                            30, 3 },
	{ "ce_normal",       "Birth of a Spartan",         "Complete the Halo CE campaign on Normal difficulty.",            30, 4 },
	{ "ce_heroic",       "Heroes Never Die",           "Complete the Halo CE campaign on Heroic difficulty.",            50, 5 },
	{ "ce_legendary",    "Living Legend",              "Complete the Halo CE campaign on Legendary difficulty.",        100, 0 },
	{ "ce_clean_lap",    "Clean Lap",                  "On The Maw complete the Warthog run without being ejected.",     25, 1 },
	{ "ce_bad_gas",      "Bad Gas",                    "Destroy 100 Grunt backpacks in Halo CE.",                        15, 2 },
	{ "ce_bg_vet",       "Blood Gulch Veteran",        "Win 25 multiplayer matches in FaberCE.",                         40, 3 }
};

static const struct fs_ach_catalog_def k_ach_h2[] = {
	{ "h2_armory",       "Back in the Fight",          "Complete The Armory.",                                           10, 0 },
	{ "h2_cairo",        "Cairo Station",              "Complete Cairo Station on any difficulty.",                      20, 1 },
	{ "h2_outskirts",    "Outskirts",                  "Complete Outskirts on any difficulty.",                          20, 2 },
	{ "h2_metropolis",   "Metropolis",                 "Complete Metropolis on any difficulty.",                         20, 3 },
	{ "h2_arbiter",      "The Arbiter",                "Complete The Arbiter on any difficulty.",                        20, 4 },
	{ "h2_delta_halo",   "Delta Halo",                 "Complete Delta Halo on any difficulty.",                         20, 5 },
	{ "h2_regret",       "Regret",                     "Complete Regret on any difficulty.",                             20, 0 },
	{ "h2_gravemind",    "Gravemind",                  "Complete Gravemind on any difficulty.",                          20, 1 },
	{ "h2_great_jour",   "The Great Journey",          "Complete The Great Journey on any difficulty.",                  30, 2 },
	{ "h2_legendary",    "Legend",                     "Complete every Halo 2 mission on Legendary.",                    80, 3 },
	{ "h2_monopolized",  "Monopolized",                "Beat Halo 2 on Legendary in under 3 hours cumulative time.",     50, 4 },
	{ "h2_scarab_gun",   "Scarab Gun Hunter",          "Locate and fire the secret Scarab Gun in Metropolis.",           30, 5 },
	{ "h2_skill_20",     "Up and Coming",              "Reach Skill Level 20 in any ranked Halo 2 playlist.",            25, 0 },
	{ "h2_skill_40",     "Flaming Ninja",              "Reach Skill Level 40+ in any ranked Halo 2 playlist.",           50, 1 },
	{ "h2_bxr",          "BXR Purist",                 "Win 10 Team Hardcore games on Lockout, Midship, or Sanctuary.",  30, 2 },
	{ "h2_wins_100",     "King of the Lockout",        "Win 100 Halo 2 matchmaking or dedicated matches.",               50, 3 }
};

static const struct fs_ach_catalog_def k_ach_h3[] = {
	{ "h3_sierra",       "Landfall",                   "Complete the first mission of the Halo 3 campaign.",             20, 0 },
	{ "h3_crows_nest",   "Holdout",                    "Complete the second mission of the Halo 3 campaign.",            20, 1 },
	{ "h3_tsavo",        "The Road",                   "Complete the third mission of the Halo 3 campaign.",             20, 2 },
	{ "h3_storm",        "Assault",                    "Complete the fourth mission of the Halo 3 campaign.",            30, 3 },
	{ "h3_floodgate",    "Cleansing",                  "Complete the fifth mission of the Halo 3 campaign.",             30, 4 },
	{ "h3_ark",          "Refuge",                     "Complete the sixth mission of the Halo 3 campaign.",             30, 5 },
	{ "h3_covenant",     "Last Stand",                 "Complete the seventh mission of the Halo 3 campaign.",           40, 0 },
	{ "h3_cortana",      "The Key",                    "Complete the eighth mission of the Halo 3 campaign.",            40, 1 },
	{ "h3_halo",         "Return",                     "Complete the final mission of the Halo 3 campaign.",             50, 2 },
	{ "h3_legendary",    "Campaign Complete: Legendary","Completed the Campaign on Legendary difficulty.",              125, 3 },
	{ "h3_marathon",     "Marathon Man",               "Accessed all Terminals in the Halo 3 Campaign.",                 40, 4 },
	{ "h3_graduate",     "Graduate",                   "Graduated from basic training in Halo 3 multiplayer.",           10, 5 },
	{ "h3_unsc_spartan", "UNSC Spartan",               "Promoted to Sergeant in Halo 3.",                                15, 0 },
	{ "h3_officer",      "Spartan Officer",            "Earned the rank of Spartan Officer in Halo 3.",                  25, 1 },
	{ "h3_overkill",     "Overkill",                   "Kill 4 enemies within 4 seconds in a ranked FFA playlist.",       5, 2 },
	{ "h3_vid_annual",   "Vidmaster: Annual",          "4-player Ghost run on Halo (Legendary, Iron skull active).",       0, 3 }
};

static const struct fs_ach_catalog_def k_ach_odst[] = {
	{ "odst_heal_up",    "Heal Up",                    "Found the first Medical Kiosk and healed yourself.",              5, 0 },
	{ "odst_tourist",    "Tourist",                    "Accessed and downloaded the city map to your VISR.",              5, 1 },
	{ "odst_dark",       "Dark Times",                 "Killed 5 enemies while using VISR mode.",                         5, 2 },
	{ "odst_tayari",     "Tayari Plaza",               "Completed Tayari Plaza and unlocked Buck in Firefight.",         30, 3 },
	{ "odst_uplift",     "Uplift Reserve",             "Completed Uplift Reserve and unlocked Dutch in Firefight.",      30, 4 },
	{ "odst_kizingo",    "Kizingo Boulevard",          "Completed Kizingo Blvd. and unlocked Mickey in Firefight.",      30, 5 },
	{ "odst_alpha",      "ONI Alpha Site",             "Completed ONI Alpha Site and unlocked Alpha Site Firefight.",    30, 0 },
	{ "odst_nmpd",       "NMPD HQ",                    "Completed NMPD HQ and unlocked Romeo in Firefight.",             30, 1 },
	{ "odst_data_hive",  "Data Hive",                  "Completed Data Hive and unlocked Chasm Ten Firefight.",          50, 2 },
	{ "odst_coastal",    "Coastal Highway",            "Completed Coastal Highway and unlocked Last Exit Firefight.",    50, 3 },
	{ "odst_good_sam",   "Good Samaritan",             "Killed no Engineers in the city at night during campaign.",      20, 4 },
	{ "odst_audiophile", "Audiophile",                 "Found all 30 Audio Logs across New Mombasa.",                    75, 5 },
	{ "odst_ff_crater",  "Firefight: Crater",          "Scored over 200,000 points in Firefight on Crater.",             10, 0 },
	{ "odst_ff_alpha",   "Firefight: Alpha Site",      "Scored over 200,000 points in Firefight on Alpha Site.",         10, 1 },
	{ "odst_vid_class",  "Vidmaster: Classic",         "Any level solo Legendary, no shots fired or grenades thrown.",   25, 2 },
	{ "odst_vid_endure", "Vidmaster: Endure",          "Firefight: passed 4th Set on 4-player Heroic co-op.",            25, 3 }
};

static const struct fs_ach_catalog_def k_ach_reach[] = {
	{ "hr_winter",       "Winter Contingency",         "Complete Winter Contingency on any difficulty.",                 25, 0 },
	{ "hr_oni",          "ONI: Sword Base",            "Complete ONI: Sword Base on any difficulty.",                    25, 1 },
	{ "hr_tip",          "Tip of the Spear",           "Complete Tip of the Spear on any difficulty.",                   25, 2 },
	{ "hr_long_night",   "Long Night of Solace",       "Complete Long Night of Solace on any difficulty.",               30, 3 },
	{ "hr_exodus",       "Exodus",                     "Complete Exodus on any difficulty.",                             25, 4 },
	{ "hr_new_alex",     "New Alexandria",             "Complete New Alexandria on any difficulty.",                     25, 5 },
	{ "hr_pillar",       "The Pillar of Autumn",       "Complete The Pillar of Autumn on any difficulty.",               30, 0 },
	{ "hr_monument",     "A Monument to All Your Sins","Complete every Halo: Reach mission on Legendary, solo.",         90, 1 },
	{ "hr_hear_beg",     "If They Came to Hear Me Beg","Assassinate an Elite to survive a fatal fall.",                  40, 2 },
	{ "hr_ff_100k",      "Crowdsourcing",              "Score 100,000 points in a Reach Firefight match.",               30, 3 },
	{ "hr_ff_1m",        "Heat in the Pipe",           "Score 1,000,000 points in a Reach Firefight match.",             70, 4 },
	{ "hr_cr_1m",        "Lieutenant Colonel",         "Earn 1,000,000 lifetime Credits (cR).",                          40, 5 },
	{ "hr_onyx_comm",    "Onyx Standard",              "Promote any Commendation to Onyx tier.",                         50, 0 },
	{ "hr_big_leagues",  "Ready for the Big Leagues",  "Place in Onyx Division in an Arena season.",                     60, 1 },
	{ "hr_invasion",     "Skunked!",                   "Win 10 Invasion 6v6 matches.",                                   40, 2 },
	{ "hr_forge_world",  "Forge World Architect",      "Save or playtest a custom map on Forge World.",                  50, 3 }
};

static const struct fs_ach_catalog_def k_ach_openforge[] = {
	{ "of_lightmap",     "First Lightmap Bake",        "Bake a custom lightmap inside OpenForge Studio.",                20, 0 },
	{ "of_skybox",       "Custom Skybox Architect",    "Author and preview a custom skybox environment.",                25, 1 },
	{ "of_daynight",     "Day & Night Cycle",          "Configure dynamic sun and dusk lighting in a map.",              25, 2 },
	{ "of_bsp",          "BSP Geometry Export",        "Export validated map BSP geometry without errors.",              30, 3 },
	{ "of_signed",       "Map Package Signed",         "Build and sign a distributable map package archive.",            35, 4 },
	{ "of_workshop",     "Workshop Contributor",       "Publish a custom map or asset pack to Community Workshop.",      50, 5 }
};

static const struct fs_ach_catalog_def k_ach_theater[] = {
	{ "th_first",        "First Replay Loaded",        "Open a saved match replay film inside FaberTheater.",            15, 0 },
	{ "th_freecam",      "Free-Cam Director",          "Capture a scene using detached free-camera controls.",           20, 1 },
	{ "th_slowmo",       "Slow-Mo Showcase",           "Inspect a medal moment at 0.25x playback speed.",                20, 2 },
	{ "th_export",       "Clip Exporter",              "Export an MP4 highlight clip from Theater Viewer.",              30, 3 },
	{ "th_archive",      "Multi-Game Archivist",       "Browse films from two or more FaberSuite titles.",               40, 4 }
};

static const struct fs_ach_catalog_def k_ach_stubbs[] = {
	{ "st_punchbowl",    "Punchbowl Arrival",          "Begin your rampage across retro-future Punchbowl.",              15, 0 },
	{ "st_feast",        "Brain Feast",                "Convert 25 citizens into zombie allies.",                        20, 1 },
	{ "st_bowling",      "Bowling Alley Strike",       "Clear a squad with a single rolling head explosion.",            25, 2 },
	{ "st_hand",         "Hand Control",               "Possess an enemy trooper with Stubbs' severed hand.",            25, 3 },
	{ "st_rebel",        "Rebel Without a Pulse",      "Complete the Stubbs campaign storyline.",                        50, 4 }
};

static const struct fs_ach_catalog_def *get_ach_catalog(int game_idx, int *out_count)
{
	switch (game_idx)
	{
	case 0: *out_count = (int)(sizeof(k_ach_ce) / sizeof(k_ach_ce[0])); return k_ach_ce;
	case 1: *out_count = (int)(sizeof(k_ach_ce) / sizeof(k_ach_ce[0])); return k_ach_ce;
	case 2: *out_count = (int)(sizeof(k_ach_openforge) / sizeof(k_ach_openforge[0])); return k_ach_openforge;
	case 3: *out_count = (int)(sizeof(k_ach_h2) / sizeof(k_ach_h2[0])); return k_ach_h2;
	case 4: *out_count = (int)(sizeof(k_ach_h3) / sizeof(k_ach_h3[0])); return k_ach_h3;
	case 5: *out_count = (int)(sizeof(k_ach_odst) / sizeof(k_ach_odst[0])); return k_ach_odst;
	case 6: *out_count = (int)(sizeof(k_ach_reach) / sizeof(k_ach_reach[0])); return k_ach_reach;
	case 7: *out_count = (int)(sizeof(k_ach_theater) / sizeof(k_ach_theater[0])); return k_ach_theater;
	case 8: *out_count = (int)(sizeof(k_ach_stubbs) / sizeof(k_ach_stubbs[0])); return k_ach_stubbs;
	default: *out_count = (int)(sizeof(k_ach_ce) / sizeof(k_ach_ce[0])); return k_ach_ce;
	}
}

int fs_ui_is_valid_theme_slug(const char *slug)
{
	int i;
	if (!slug || !slug[0])
		return 0;
	for (i = 0; i < FS_UI_MAX_THEMES; i++)
	{
		if (strcmp(slug, k_themes[i].slug) == 0)
			return 1;
	}
	return 0;
}

const char *fs_ui_theme_display_label(const char *slug)
{
	int i;
	if (!slug || !slug[0])
		return k_themes[0].label;
	for (i = 0; i < FS_UI_MAX_THEMES; i++)
	{
		if (strcmp(slug, k_themes[i].slug) == 0)
			return k_themes[i].label;
	}
	return k_themes[0].label;
}

const char *fs_ui_theme_for_game_slug(const char *game_slug)
{
	if (!game_slug || !game_slug[0])
		return "halo_3";
	if (strcmp(game_slug, "halo_ce") == 0 || strcmp(game_slug, "faberce") == 0 || strcmp(game_slug, "spv3") == 0 || strcmp(game_slug, "openforge") == 0)
		return "halo_ce";
	if (strcmp(game_slug, "halo_2") == 0 || strcmp(game_slug, "faberh2") == 0)
		return "halo_2";
	if (strcmp(game_slug, "halo_3") == 0 || strcmp(game_slug, "faberh3") == 0 || strcmp(game_slug, "theater") == 0)
		return "halo_3";
	if (strcmp(game_slug, "odst") == 0 || strcmp(game_slug, "faberodst") == 0)
		return "odst";
	if (strcmp(game_slug, "reach") == 0 || strcmp(game_slug, "faberhr") == 0)
		return "reach";
	return "classic_blades_dark";
}

static float clamp01(float v)
{
	if (v < 0.0f) return 0.0f;
	if (v > 1.0f) return 1.0f;
	return v;
}

void fs_rank_compute_ce(int xp, int wins, struct fs_game_rank_info *out)
{
	static const int k_thr[] = { 0, 150, 400, 800, 1400, 2200, 3200, 4600, 6400, 8600, 11500, 15000 };
	static const char *const k_names[] = {
		"Recruit", "Private", "Corporal", "Sergeant", "Staff Sgt", "Lieutenant",
		"Captain", "Major", "Commander", "Colonel", "Brigadier", "Fleet Admiral"
	};
	int tier = 0, i, next_xp, base_xp;
	if (!out) return;
	memset(out, 0, sizeof(*out));
	if (xp < 0) xp = 0;
	for (i = 0; i < 12; i++)
	{
		if (xp >= k_thr[i]) tier = i;
	}
	base_xp = k_thr[tier];
	next_xp = (tier < 11) ? k_thr[tier + 1] : (base_xp + 5000);
	snprintf(out->game_id, sizeof(out->game_id), "ce");
	snprintf(out->rank_slug, sizeof(out->rank_slug), "ce_t%d", tier);
	snprintf(out->rank_title, sizeof(out->rank_title), "%s", k_names[tier]);
	snprintf(out->short_rank, sizeof(out->short_rank), "%s", k_names[tier]);
	snprintf(out->next_rank_title, sizeof(out->next_rank_title), "%s", (tier < 11) ? k_names[tier + 1] : "Max Rank");
	snprintf(out->emblem_path, sizeof(out->emblem_path), "assets/ranks/ce/ce_%d.png", tier);
	out->numeric_level = tier + 1;
	out->exp_or_cr = xp;
	out->wins = wins;
	out->progress = (tier < 11) ? clamp01((float)(xp - base_xp) / (float)(next_xp - base_xp)) : 1.0f;
	snprintf(out->primary_stat, sizeof(out->primary_stat), "Level %d • %d XP", out->numeric_level, xp);
	snprintf(out->secondary_stat, sizeof(out->secondary_stat), "%d Wins", wins);
	snprintf(out->progress_label, sizeof(out->progress_label), "%d / %d XP", xp, next_xp);
}

void fs_rank_compute_h2(int skill, int highest_skill, struct fs_game_rank_info *out)
{
	const char *tier_name;
	if (!out) return;
	memset(out, 0, sizeof(*out));
	if (skill < 1) skill = 1;
	if (skill > 50) skill = 50;
	if (highest_skill < skill) highest_skill = skill;
	if (highest_skill > 50) highest_skill = 50;
	if (skill >= 50) tier_name = "Level 50";
	else if (skill >= 44) tier_name = "Iconic";
	else tier_name = "Skill";
	snprintf(out->game_id, sizeof(out->game_id), "h2");
	snprintf(out->rank_slug, sizeof(out->rank_slug), "h2_%02d", skill);
	snprintf(out->rank_title, sizeof(out->rank_title), "Level %d", skill);
	snprintf(out->short_rank, sizeof(out->short_rank), "%d", skill);
	if (skill < 50)
		snprintf(out->next_rank_title, sizeof(out->next_rank_title), "Level %d", skill + 1);
	else
		snprintf(out->next_rank_title, sizeof(out->next_rank_title), "Max Skill");
	snprintf(out->emblem_path, sizeof(out->emblem_path), "assets/ranks/h2/h2_%02d.png", skill);
	out->numeric_level = skill;
	out->skill_high = highest_skill;
	out->progress = clamp01((float)skill / 50.0f);
	snprintf(out->primary_stat, sizeof(out->primary_stat), "High Skill %d", highest_skill);
	snprintf(out->secondary_stat, sizeof(out->secondary_stat), "%s Tier", tier_name);
	snprintf(out->progress_label, sizeof(out->progress_label), "Level %d / 50", skill);
}

void fs_rank_compute_h3(int skill, int exp, struct fs_game_rank_info *out)
{
	const char *title = "Recruit";
	const char *short_t = "Recruit";
	const char *next_t = "Apprentice";
	const char *sprite = "h3_0";
	float prog = 0.25f;
	if (!out) return;
	memset(out, 0, sizeof(*out));
	if (skill < 1) skill = 1;
	if (skill > 50) skill = 50;
	if (exp < 0) exp = 0;
	if (skill >= 50 && exp >= 1000) { title = "General"; short_t = "General"; next_t = "5-Star"; sprite = "h3_6"; prog = 1.0f; }
	else if (skill >= 45 && exp >= 500) { title = "Brigadier Grade 2"; short_t = "Brigadier G2"; next_t = "General"; sprite = "h3_5"; prog = 0.72f; }
	else if (skill >= 40) { title = "Colonel"; short_t = "Colonel"; next_t = "Brigadier"; sprite = "h3_4"; prog = 0.55f; }
	else if (skill >= 30) { title = "Commander"; short_t = "Commander"; next_t = "Colonel"; sprite = "h3_3"; prog = 0.45f; }
	else if (skill >= 20) { title = "Major"; short_t = "Major"; next_t = "Commander"; sprite = "h3_2"; prog = 0.40f; }
	else if (skill >= 10) { title = "Sergeant"; short_t = "Sergeant"; next_t = "Major"; sprite = "h3_1"; prog = 0.35f; }
	else { prog = clamp01((float)exp / 100.0f); }

	snprintf(out->game_id, sizeof(out->game_id), "h3");
	snprintf(out->rank_slug, sizeof(out->rank_slug), "%s", sprite);
	snprintf(out->rank_title, sizeof(out->rank_title), "%s", title);
	snprintf(out->short_rank, sizeof(out->short_rank), "%s", short_t);
	snprintf(out->next_rank_title, sizeof(out->next_rank_title), "%s", next_t);
	snprintf(out->emblem_path, sizeof(out->emblem_path), "assets/ranks/h3/%s.png", sprite);
	out->numeric_level = skill;
	out->skill_high = skill;
	out->exp_or_cr = exp;
	out->progress = prog;
	snprintf(out->primary_stat, sizeof(out->primary_stat), "Skill %d • %d EXP", skill, exp);
	snprintf(out->secondary_stat, sizeof(out->secondary_stat), "Global Rank");
	snprintf(out->progress_label, sizeof(out->progress_label), "%d EXP", exp);
}

void fs_rank_compute_odst(int ff_high_score, int vidmasters, struct fs_game_rank_info *out)
{
	int tier = 1;
	const char *title = "Rookie";
	const char *short_t = "Tier 1";
	const char *next_t = "Recon Tier 2";
	float prog = 0.2f;
	if (!out) return;
	memset(out, 0, sizeof(*out));
	if (ff_high_score < 0) ff_high_score = 0;
	if (vidmasters < 0) vidmasters = 0;
	if (ff_high_score >= 2000000 || vidmasters >= 7) { tier = 5; title = "Endure Legend"; short_t = "Legend"; next_t = "Max Tier"; prog = 1.0f; }
	else if (ff_high_score >= 1000000 || vidmasters >= 4) { tier = 4; title = "Recon Tier 4"; short_t = "Tier 4"; next_t = "Endure Legend"; prog = 0.78f; }
	else if (ff_high_score >= 500000) { tier = 3; title = "Recon Tier 3"; short_t = "Tier 3"; next_t = "Recon Tier 4"; prog = 0.56f; }
	else if (ff_high_score >= 200000) { tier = 2; title = "Recon Tier 2"; short_t = "Tier 2"; next_t = "Recon Tier 3"; prog = 0.35f; }
	else { prog = clamp01((float)ff_high_score / 200000.0f); }
	snprintf(out->game_id, sizeof(out->game_id), "odst");
	snprintf(out->rank_slug, sizeof(out->rank_slug), "odst_%d", tier);
	snprintf(out->rank_title, sizeof(out->rank_title), "%s", title);
	snprintf(out->short_rank, sizeof(out->short_rank), "%s", short_t);
	snprintf(out->next_rank_title, sizeof(out->next_rank_title), "%s", next_t);
	snprintf(out->emblem_path, sizeof(out->emblem_path), "assets/ranks/odst/odst_%d.png", tier);
	out->numeric_level = tier;
	out->exp_or_cr = ff_high_score;
	out->progress = prog;
	if (ff_high_score >= 1000000)
		snprintf(out->primary_stat, sizeof(out->primary_stat), "%.1fM High Score", (double)ff_high_score / 1000000.0);
	else
		snprintf(out->primary_stat, sizeof(out->primary_stat), "%d High Score", ff_high_score);
	snprintf(out->secondary_stat, sizeof(out->secondary_stat), "%d Vidmasters", vidmasters);
	snprintf(out->progress_label, sizeof(out->progress_label), "Tier %d / 5", tier);
}

void fs_rank_compute_reach(int cr_total, struct fs_game_rank_info *out)
{
	static const int k_cr[] = { 0, 7500, 20000, 45000, 120000, 300000, 600000, 1200000, 2400000, 20000000 };
	static const char *const k_names[] = {
		"Recruit", "Private", "Corporal", "Sergeant", "Warrant Officer",
		"Captain", "Lt. Colonel", "Commander", "General", "Inheritor"
	};
	int tier = 0, i, base_cr, next_cr;
	if (!out) return;
	memset(out, 0, sizeof(*out));
	if (cr_total < 0) cr_total = 0;
	for (i = 0; i < 10; i++)
	{
		if (cr_total >= k_cr[i]) tier = i;
	}
	base_cr = k_cr[tier];
	next_cr = (tier < 9) ? k_cr[tier + 1] : base_cr;
	snprintf(out->game_id, sizeof(out->game_id), "reach");
	snprintf(out->rank_slug, sizeof(out->rank_slug), "reach_%d", tier);
	snprintf(out->rank_title, sizeof(out->rank_title), "%s", k_names[tier]);
	snprintf(out->short_rank, sizeof(out->short_rank), "%s", k_names[tier]);
	snprintf(out->next_rank_title, sizeof(out->next_rank_title), "%s", (tier < 9) ? k_names[tier + 1] : "Max Rank");
	snprintf(out->emblem_path, sizeof(out->emblem_path), "assets/ranks/reach/reach_%d.png", tier);
	out->numeric_level = tier + 1;
	out->exp_or_cr = cr_total;
	out->progress = (tier < 9) ? clamp01((float)(cr_total - base_cr) / (float)(next_cr - base_cr)) : 1.0f;
	snprintf(out->primary_stat, sizeof(out->primary_stat), "%d cR", cr_total);
	snprintf(out->secondary_stat, sizeof(out->secondary_stat), "Reach Armory");
	snprintf(out->progress_label, sizeof(out->progress_label), "%d / %d cR", cr_total, next_cr);
}

void fs_rank_compute_unified(int total_xp, int total_ach, int *out_sr, char *out_title, size_t title_cap,
	int *out_cur_xp, int *out_next_xp, int *out_credits)
{
	int combined, sr, base_xp, next_xp;
	const char *title = "Spartan Recruit";
	if (total_xp < 0) total_xp = 0;
	if (total_ach < 0) total_ach = 0;
	combined = total_xp + total_ach * 250;
	sr = 1 + (combined / 1200);
	if (sr > 152) sr = 152;
	base_xp = (sr - 1) * 1200;
	next_xp = sr * 1200;
	if (sr >= 100) title = "Legend";
	else if (sr >= 70) title = "Colonel";
	else if (sr >= 40) title = "Commander";
	else if (sr >= 25) title = "Captain";
	else if (sr >= 10) title = "Lieutenant";
	if (out_sr) *out_sr = sr;
	if (out_title && title_cap > 0) snprintf(out_title, title_cap, "%s", title);
	if (out_cur_xp) *out_cur_xp = combined - base_xp;
	if (out_next_xp) *out_next_xp = next_xp - base_xp;
	if (out_credits) *out_credits = sr * 100 + total_ach * 15;
}

static void seed_game_descriptor(struct fs_ui_game_entry *g, int idx, const char *slug, const char *title,
	const char *short_title, int edition_id, const char *var_a, const char *var_b, int var_is_b, int has_rank)
{
	int k;
	memset(g, 0, sizeof(*g));
	snprintf(g->slug, sizeof(g->slug), "%s", slug);
	snprintf(g->title, sizeof(g->title), "%s", title);
	snprintf(g->short_title, sizeof(g->short_title), "%s", short_title);
	snprintf(g->theme_slug, sizeof(g->theme_slug), "%s", fs_ui_theme_for_game_slug(slug));
	snprintf(g->hero_path, sizeof(g->hero_path), "assets/games/%s/hero.png", slug);
	snprintf(g->poster_path, sizeof(g->poster_path), "assets/games/%s/poster.png", slug);
	snprintf(g->play_variant_a, sizeof(g->play_variant_a), "%s", var_a ? var_a : "");
	snprintf(g->play_variant_b, sizeof(g->play_variant_b), "%s", var_b ? var_b : "");
	g->has_variant_toggle = (var_a && var_b && var_b[0]) ? 1 : 0;
	g->play_variant_is_b = var_is_b ? 1 : 0;
	g->play_variant_idx = var_is_b ? 1 : 0;
	g->has_variant_c = 0;
	g->play_variant_c[0] = '\0';
	g->edition_id = edition_id;
	g->has_rank = has_rank;
	for (k = 0; k < 6; k++)
	{
		snprintf(g->unlocked_icons[k].icon_path, sizeof(g->unlocked_icons[k].icon_path),
			"assets/icons/ach_unlocked_%d.png", (k + idx) % 6);
		g->unlocked_icons[k].unlocked = 1;
		snprintf(g->locked_icons[k].icon_path, sizeof(g->locked_icons[k].icon_path),
			"assets/icons/ach_locked_%d.png", (k + idx) % 6);
		g->locked_icons[k].unlocked = 0;
	}
	g->unlocked_icon_count = 6;
	g->locked_icon_count = 6;
}

static int find_edition_for_slug(const char *slug)
{
	if (!slug) return FS_ED_FABERCE;
	if (strcmp(slug, "halo_ce") == 0) return FS_ED_FABERCE;
	if (strcmp(slug, "spv3") == 0) return FS_ED_SPV3;
	if (strcmp(slug, "openforge") == 0) return FS_ED_OPENFORGE;
	if (strcmp(slug, "halo_2") == 0) return FS_ED_FABERH2;
	if (strcmp(slug, "halo_3") == 0) return FS_ED_FABERH3;
	if (strcmp(slug, "odst") == 0) return FS_ED_FABERODST;
	if (strcmp(slug, "reach") == 0) return FS_ED_FABERHR;
	if (strcmp(slug, "theater") == 0) return FS_ED_FABERTHEATER;
	if (strcmp(slug, "stubbs") == 0) return FS_ED_STUBBS;
	return FS_ED_FABERCE;
}

static int game_idx_from_edition(int ed_idx)
{
	switch (ed_idx)
	{
	case FS_ED_FABERCE: return 0;
	case FS_ED_SPV3: return 1;
	case FS_ED_OPENFORGE: return 2;
	case FS_ED_FABERH2: return 3;
	case FS_ED_FABERH3: return 4;
	case FS_ED_FABERODST: return 5;
	case FS_ED_FABERHR: return 6;
	case FS_ED_FABERTHEATER: return 7;
	case FS_ED_STUBBS: return 8;
	default: return 0;
	}
}

static int lobby_matches_filter(const char *slug, int filter_idx)
{
	if (filter_idx <= 0)
		return 1;
	if (!slug || !slug[0])
		return 0;
	switch (filter_idx)
	{
	case 1: return (strstr(slug, "ce") != NULL || strstr(slug, "halo_ce") != NULL);
	case 2: return (strstr(slug, "h2") != NULL || strstr(slug, "halo_2") != NULL);
	case 3: return (strstr(slug, "h3") != NULL || strstr(slug, "halo_3") != NULL);
	case 4: return (strstr(slug, "odst") != NULL);
	case 5: return (strstr(slug, "hr") != NULL || strstr(slug, "reach") != NULL);
	default: return 1;
	}
}

static void populate_clock(char *out, size_t cap)
{
	time_t t = time(NULL);
	struct tm *tmv = localtime(&t);
	if (tmv)
		strftime(out, cap, "%I:%M %p", tmv);
	else
		snprintf(out, cap, "--:--");
	if (out[0] == '0')
		memmove(out, out + 1, strlen(out));
}

static int fs_game_idx_to_edition(int game_idx)
{
	switch (game_idx)
	{
	case 0: return FS_ED_FABERCE;
	case 1: return FS_ED_SPV3;
	case 2: return FS_ED_OPENFORGE;
	case 3: return FS_ED_FABERH2;
	case 4: return FS_ED_FABERH3;
	case 5: return FS_ED_FABERODST;
	case 6: return FS_ED_FABERHR;
	case 7: return FS_ED_FABERTHEATER;
	case 8: return FS_ED_STUBBS;
	default: return FS_ED_FABERCE;
	}
}

static const char *canonical_game_token_for_idx(int game_idx)
{
	switch (game_idx)
	{
	case 0: return "faberce";
	case 1: return "spv3";
	case 2: return "openforge";
	case 3: return "faberh2";
	case 4: return "faberh3";
	case 5: return "faberodst";
	case 6: return "faberhr";
	case 7: return "fabertheater";
	case 8: return "stubbs";
	default: return "faberce";
	}
}

static int csv_has_game_alias(const char *csv, const char *alias)
{
	const char *p;
	size_t alen;
	if (!csv || !csv[0] || !alias || !alias[0])
		return 0;
	alen = strlen(alias);
	p = csv;
	while (*p)
	{
		const char *end;
		size_t tlen;
		while (*p == ',' || *p == ' ' || *p == '\t')
			p++;
		if (!*p)
			break;
		end = p;
		while (*end && *end != ',' && *end != ' ' && *end != '\t')
			end++;
		tlen = (size_t)(end - p);
		if (tlen == alen && _strnicmp(p, alias, alen) == 0)
			return 1;
		p = end;
	}
	return 0;
}

static int friend_has_game_installed_or_active(const struct fs_friend_entry *src, int game_idx, const char *sel_slug)
{
	const char *canon = canonical_game_token_for_idx(game_idx);
	if (csv_has_game_alias(src->installed_games, canon) ||
		csv_has_game_alias(src->installed_games, sel_slug))
		return 1;
	if (game_idx == 0 && (csv_has_game_alias(src->installed_games, "ce") || csv_has_game_alias(src->installed_games, "halo_ce")))
		return 1;
	if (game_idx == 2 && (csv_has_game_alias(src->installed_games, "h2") || csv_has_game_alias(src->installed_games, "halo_2")))
		return 1;
	if (game_idx == 3 && (csv_has_game_alias(src->installed_games, "h3") || csv_has_game_alias(src->installed_games, "halo_3")))
		return 1;
	if (game_idx == 4 && csv_has_game_alias(src->installed_games, "odst"))
		return 1;
	if (game_idx == 5 && (csv_has_game_alias(src->installed_games, "hr") || csv_has_game_alias(src->installed_games, "reach")))
		return 1;
	if (src->active_game[0])
	{
		if (_stricmp(src->active_game, canon) == 0 || _stricmp(src->active_game, sel_slug) == 0)
			return 1;
		if (game_idx == 0 && (strstr(src->active_game, "ce") != NULL)) return 1;
		if (game_idx == 2 && (strstr(src->active_game, "h2") != NULL || strstr(src->active_game, "halo_2") != NULL)) return 1;
		if (game_idx == 3 && (strstr(src->active_game, "h3") != NULL || strstr(src->active_game, "halo_3") != NULL)) return 1;
		if (game_idx == 4 && (strstr(src->active_game, "odst") != NULL)) return 1;
		if (game_idx == 5 && (strstr(src->active_game, "hr") != NULL || strstr(src->active_game, "reach") != NULL)) return 1;
	}
	return 0;
}

static void populate_installed_games_csv(struct fs_app *app)
{
	int i;
	size_t used = 0;
	if (!app)
		return;
	app->live.installed_games_csv[0] = '\0';
	for (i = 0; i < FS_UI_MAX_GAMES; i++)
	{
		int ed = fs_game_idx_to_edition(i);
		const char *tok = canonical_game_token_for_idx(i);
		if (ed >= 0 && ed < FS_EDITION_COUNT && app->rt[ed].installed)
		{
			size_t tlen = strlen(tok);
			if (used + tlen + 2 < sizeof(app->live.installed_games_csv))
			{
				if (used > 0)
					app->live.installed_games_csv[used++] = ',';
				memcpy(app->live.installed_games_csv + used, tok, tlen);
				used += tlen;
				app->live.installed_games_csv[used] = '\0';
			}
		}
	}
}

static void scan_clips_in_dir(struct fs_ui_snapshot *out, const char *dir, const char *default_game)
{
#ifdef _WIN32
	char pattern[640];
	WIN32_FIND_DATAA fd;
	HANDLE hf;
	if (!out || !dir || !dir[0] || out->clip_count >= FS_UI_MAX_CLIPS)
		return;
	snprintf(pattern, sizeof(pattern), "%s\\*", dir);
	hf = FindFirstFileA(pattern, &fd);
	if (hf == INVALID_HANDLE_VALUE)
		return;
	do
	{
		const char *ext;
		int match = 0;
		struct fs_ui_clip_entry *c;
		const char *dot;
		size_t blen;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		if (out->clip_count >= FS_UI_MAX_CLIPS)
			break;
		ext = strrchr(fd.cFileName, '.');
		if (!ext)
			continue;
		if (_stricmp(ext, ".ocreplay") == 0 ||
			_stricmp(ext, ".h2replay") == 0 ||
			_stricmp(ext, ".film") == 0 ||
			_stricmp(ext, ".ftproj") == 0 ||
			_stricmp(ext, ".mp4") == 0)
			match = 1;
		if (!match)
			continue;
		c = &out->clips[out->clip_count++];
		memset(c, 0, sizeof(*c));
		snprintf(c->clip_id, sizeof(c->clip_id), "clip_%d", out->clip_count - 1);
		dot = ext;
		blen = (size_t)(dot - fd.cFileName);
		if (blen >= sizeof(c->title))
			blen = sizeof(c->title) - 1;
		memcpy(c->title, fd.cFileName, blen);
		c->title[blen] = '\0';
		snprintf(c->game_slug, sizeof(c->game_slug), "%s",
			(_stricmp(ext, ".ocreplay") == 0) ? "Halo CE" :
			(_stricmp(ext, ".h2replay") == 0) ? "Halo 2" :
			(_stricmp(ext, ".film") == 0) ? "Theater Film" :
			(_stricmp(ext, ".ftproj") == 0) ? "Theater Project" : default_game);
		snprintf(c->map_name, sizeof(c->map_name), "%s", ext + 1);
		snprintf(c->mode_name, sizeof(c->mode_name), "%s", "Local Replay");
		snprintf(c->when_label, sizeof(c->when_label), "%s", "Local");
		snprintf(c->file_path, sizeof(c->file_path), "%s\\%s", dir, fd.cFileName);
		snprintf(c->duration_label, sizeof(c->duration_label), "%lu KB",
			(unsigned long)((fd.nFileSizeLow / 1024u) > 0 ? (fd.nFileSizeLow / 1024u) : 1u));
		c->is_local = 1;
	} while (FindNextFileA(hf, &fd));
	FindClose(hf);
#else
	(void)out;
	(void)dir;
	(void)default_game;
#endif
}

static void build_theater_clips(struct fs_app *app, struct fs_ui_snapshot *out)
{
	char d[640];
	out->clip_count = 0;
	if (!app || !app->suite_root[0])
		return;
	snprintf(d, sizeof(d), "%s\\External\\FaberCE\\replays", app->suite_root);
	scan_clips_in_dir(out, d, "Halo CE");
	snprintf(d, sizeof(d), "%s\\Suite\\FaberH2\\replays", app->suite_root);
	scan_clips_in_dir(out, d, "Halo 2");
	snprintf(d, sizeof(d), "%s\\Suite\\FaberTheater\\exports", app->suite_root);
	scan_clips_in_dir(out, d, "Clip");
	snprintf(d, sizeof(d), "%s\\GAME MAPS\\replays", app->suite_root);
	scan_clips_in_dir(out, d, "Replay");
	snprintf(d, sizeof(d), "%s\\replays", app->suite_root);
	scan_clips_in_dir(out, d, "Replay");
}

static int fs_wrap_range(int v, int delta, int count)
{
	if (count <= 0)
		return 0;
	v = (v + delta) % count;
	if (v < 0)
		v += count;
	return v;
}

static int armor_game_to_edition(int g)
{
	switch (g)
	{
	case 0: return FS_ED_FABERCE;
	case 1: return FS_ED_FABERH2;
	case 2: return FS_ED_FABERH3;
	case 3: return FS_ED_FABERODST;
	case 4: return FS_ED_FABERHR;
	default: return FS_ED_FABERCE;
	}
}

static int edition_to_armor_game(int ed)
{
	switch (ed)
	{
	case FS_ED_FABERCE: return 0;
	case FS_ED_FABERH2: return 1;
	case FS_ED_FABERH3: return 2;
	case FS_ED_FABERODST: return 3;
	case FS_ED_FABERHR: return 4;
	default: return 0;
	}
}

static const char *armor_game_slug(int g)
{
	switch (g)
	{
	case 0: return "halo_ce";
	case 1: return "halo_2";
	case 2: return "halo_3";
	case 3: return "odst";
	case 4: return "reach";
	default: return "halo_ce";
	}
}

static const char *armor_game_title_str(int g)
{
	switch (g)
	{
	case 0: return "Halo CE";
	case 1: return "Halo 2";
	case 2: return "Halo 3";
	case 3: return "Halo 3: ODST";
	case 4: return "Halo: Reach";
	default: return "Halo CE";
	}
}

static const char *const k_ce_variants[] = { "Mark V Classic", "SPV3 Mark V", "CE Anniversary" };
static const char *const k_species_opts[] = { "Spartan", "Elite" };
static const char *const k_toggle_opts[] = { "On", "Off" };
static const char *const k_h2_pri[] = { "#2563eb", "#475569", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#7c3aed", "#e2e8f0" };
static const char *const k_h2_sec[] = { "#e2e8f0", "#f5b041", "#38bdf8", "#dc2626", "#475569", "#0f172a" };
static const char *const k_visor_hex[] = { "#f5b041", "#cbd5e1", "#38bdf8", "#1e293b" };
static const char *const k_h3_helmet[] = { "Mark VI", "Recon", "Hayabusa", "EOD", "EVA", "Rogue", "Security", "ODST" };
static const char *const k_h3_chest[] = { "Mark VI", "Katana", "CQB", "Scout", "Hayabusa", "EOD" };
static const char *const k_h3_shoulder[] = { "Mark VI", "Hayabusa", "EVA", "Security", "CQB" };
static const char *const k_h3_pri[] = { "#475569", "#2563eb", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#0f172a", "#e2e8f0" };
static const char *const k_h3_sec[] = { "#38bdf8", "#f5b041", "#e2e8f0", "#dc2626", "#475569", "#0f172a" };
static const char *const k_odst_chars[] = { "The Rookie", "Buck", "Dare", "Dutch", "Mickey", "Romeo", "Johnson" };
static const char *const k_odst_pri[] = { "#475569", "#0f172a", "#4d7c0f", "#2563eb", "#dc2626", "#d97706" };
static const char *const k_odst_trim[] = { "#f5c430", "#38bdf8", "#e2e8f0", "#dc2626", "#475569" };
static const char *const k_odst_visor[] = { "#38bdf8", "#f5b041", "#cbd5e1", "#1e293b" };
static const char *const k_odst_visr[] = { "Amber (Classic)", "Tactical Cyan", "Crimson", "Emerald", "Silver" };
static const char *const k_hr_helmet[] = { "Mark V [B]", "Recon", "Gungnir", "EVA [C]", "Emile", "Carter", "ODST" };
static const char *const k_hr_attach[] = { "None", "UA/HUL[3]", "CNM", "TAC/RS/WP", "UA/FC-I[2]" };
static const char *const k_hr_chest[] = { "Default", "Tactical/Patrol", "HP/Halo", "UA/Base Security", "Collar/Grenadier" };
static const char *const k_hr_lsh[] = { "Default", "FJ/PARA", "Security", "Sniper", "Commando" };
static const char *const k_hr_rsh[] = { "Default", "FJ/PARA", "Security", "Kukri", "Operator" };
static const char *const k_hr_visor[] = { "Gold", "Silver", "Blue", "Black" };
static const char *const k_hr_fx[] = { "None", "Blue Flames", "Inclement Weather", "Grunt Birthday Party", "Pestilence", "Hearts" };
static const char *const k_hr_voice[] = { "Noble Six", "Carter", "Kat", "Jun", "Emile", "Jorge", "Buck", "Cortana" };
static const char *const k_hr_pri[] = { "#0f172a", "#475569", "#2563eb", "#4d7c0f", "#38bdf8", "#dc2626", "#f5b041", "#e2e8f0" };
static const char *const k_hr_sec[] = { "#78c6e0", "#f5b041", "#38bdf8", "#e2e8f0", "#dc2626", "#475569" };

static void cycle_str_field(char *field, size_t cap, const char *const *opts, int count, int delta)
{
	int i, cur = 0;
	if (!field || cap == 0 || !opts || count <= 0)
		return;
	for (i = 0; i < count; i++)
	{
		if (_stricmp(field, opts[i]) == 0)
		{
			cur = i;
			break;
		}
	}
	cur = fs_wrap_range(cur, delta, count);
	snprintf(field, cap, "%s", opts[cur]);
}

static void add_armor_slot(struct fs_ui_snapshot *out, const char *key, const char *label, const char *val)
{
	struct fs_ui_armor_slot *s;
	if (!out || out->armor_slot_count >= FS_UI_MAX_ARMOR_SLOTS)
		return;
	s = &out->armor_slots[out->armor_slot_count++];
	snprintf(s->key, sizeof(s->key), "%s", key ? key : "");
	snprintf(s->label, sizeof(s->label), "%s", label ? label : "");
	snprintf(s->value, sizeof(s->value), "%s", (val && val[0]) ? val : "Default");
}

static int is_game_files_linked(const struct fs_app *app, int g)
{
	if (!app) return 0;
	switch (g)
	{
	case 0:
		return (app->setup.xbox_maps_count + app->setup.custom_maps_count + app->setup.mcc_maps_count) > 0;
	case 1:
		return (app->setup.h2_xbox_ready || app->setup.h2_mcc_ready) ? 1 : 0;
	case 2:
		return (app->setup.h3_xbox_ready || app->setup.h3_mcc_ready) ? 1 : 0;
	case 3:
		return (app->setup.odst_xbox_ready || app->setup.odst_mcc_ready) ? 1 : 0;
	case 4:
		return (app->setup.hr_xbox_ready || app->setup.hr_mcc_ready) ? 1 : 0;
	default:
		return 0;
	}
}

static int parse_hex_rgb(const char *hex, unsigned char *r, unsigned char *g, unsigned char *b)
{
	unsigned int rv = 0, gv = 0, bv = 0;
	if (!hex || hex[0] != '#' || strlen(hex) < 7)
		return 0;
	if (sscanf(hex + 1, "%02x%02x%02x", &rv, &gv, &bv) == 3)
	{
		*r = (unsigned char)rv;
		*g = (unsigned char)gv;
		*b = (unsigned char)bv;
		return 1;
	}
	return 0;
}

static void build_game_armor_slots(struct fs_app *app, struct fs_ui_snapshot *out, int g)
{
	const struct fs_faberce_cosmetics *c = &app->live.cosmetics;
	const struct fs_hub_game_armor *a;
	const struct fs_visor_style_desc *vd;
	int ed;

	if (g < 0 || g >= 5) g = 0;
	ed = armor_game_to_edition(g);
	out->armor_game = g;
	out->armor_game_installed = (ed >= 0 && ed < FS_EDITION_COUNT && app->rt[ed].installed) ? 1 : 0;
	snprintf(out->armor_game_title, sizeof(out->armor_game_title), "%s", armor_game_title_str(g));
	out->armor_slot_count = 0;
	a = &app->live.hubs.games[g].armor;

	switch (g)
	{
	case 0:
		vd = fs_cosmetics_visor_get(c->visor_style);
		add_armor_slot(out, "variant", "Armor Variant", a->variant[0] ? a->variant : k_ce_variants[0]);
		add_armor_slot(out, "species", "Species", c->armor_species ? "Elite" : "Spartan");
		add_armor_slot(out, "preset", "Armor Preset",
			c->armor_species ? fs_cosmetics_elite_preset_name(c->elite_preset) : fs_cosmetics_spartan_preset_name(c->spartan_preset));
		add_armor_slot(out, "primary", "Primary Color", fs_cosmetics_color_name(c->armor_primary));
		add_armor_slot(out, "secondary", "Secondary Color", fs_cosmetics_color_name(c->armor_secondary));
		add_armor_slot(out, "visor_style", "Visor Style", vd ? vd->name : "Standard");
		add_armor_slot(out, "visor", "Visor Color", fs_cosmetics_color_name(c->armor_visor));
		break;
	case 1:
		add_armor_slot(out, "species", "Species", a->species[0] ? a->species : "Spartan");
		add_armor_slot(out, "primary", "Primary Color", a->primary_hex[0] ? a->primary_hex : k_h2_pri[0]);
		add_armor_slot(out, "secondary", "Secondary Color", a->secondary_hex[0] ? a->secondary_hex : k_h2_sec[0]);
		add_armor_slot(out, "visor", "Visor Color", a->visor[0] ? a->visor : k_visor_hex[0]);
		break;
	case 2:
		add_armor_slot(out, "species", "Species", a->species[0] ? a->species : "Spartan");
		add_armor_slot(out, "helmet", "Helmet", a->helmet[0] ? a->helmet : k_h3_helmet[0]);
		add_armor_slot(out, "chest", "Chest", a->chest[0] ? a->chest : k_h3_chest[0]);
		add_armor_slot(out, "left_shoulder", "Left Shoulder", a->left_shoulder[0] ? a->left_shoulder : k_h3_shoulder[0]);
		add_armor_slot(out, "right_shoulder", "Right Shoulder", a->right_shoulder[0] ? a->right_shoulder : k_h3_shoulder[0]);
		add_armor_slot(out, "primary", "Primary Color", a->primary_hex[0] ? a->primary_hex : k_h3_pri[0]);
		add_armor_slot(out, "secondary", "Secondary Color", a->secondary_hex[0] ? a->secondary_hex : k_h3_sec[0]);
		add_armor_slot(out, "visor", "Visor Color", a->visor[0] ? a->visor : k_visor_hex[0]);
		break;
	case 3:
		add_armor_slot(out, "character", "Character", a->character[0] ? a->character : k_odst_chars[0]);
		add_armor_slot(out, "helmet_toggle", "Helmet", a->helmet_toggle[0] ? a->helmet_toggle : "On");
		add_armor_slot(out, "primary", "Armor Color", a->primary_hex[0] ? a->primary_hex : k_odst_pri[0]);
		add_armor_slot(out, "trim", "Trim Color", a->trim_hex[0] ? a->trim_hex : k_odst_trim[0]);
		add_armor_slot(out, "visor", "Visor Tint", a->visor[0] ? a->visor : k_odst_visor[0]);
		add_armor_slot(out, "visr_color", "VISR Mode Color", a->visr_color[0] ? a->visr_color : k_odst_visr[0]);
		break;
	case 4:
		add_armor_slot(out, "species", "Species", a->species[0] ? a->species : "Spartan");
		add_armor_slot(out, "helmet", "Helmet", a->helmet[0] ? a->helmet : k_hr_helmet[0]);
		add_armor_slot(out, "attachment", "Attachment", a->attachment[0] ? a->attachment : k_hr_attach[0]);
		add_armor_slot(out, "chest", "Chest", a->chest[0] ? a->chest : k_hr_chest[0]);
		add_armor_slot(out, "left_shoulder", "Left Shoulder", a->left_shoulder[0] ? a->left_shoulder : k_hr_lsh[0]);
		add_armor_slot(out, "right_shoulder", "Right Shoulder", a->right_shoulder[0] ? a->right_shoulder : k_hr_rsh[0]);
		add_armor_slot(out, "visor", "Visor Color", a->visor[0] ? a->visor : k_hr_visor[0]);
		add_armor_slot(out, "effect", "Armor Effect", a->effect[0] ? a->effect : k_hr_fx[0]);
		add_armor_slot(out, "voice", "Firefight Voice", a->voice[0] ? a->voice : k_hr_voice[0]);
		add_armor_slot(out, "primary", "Primary Color", a->primary_hex[0] ? a->primary_hex : k_hr_pri[0]);
		add_armor_slot(out, "secondary", "Secondary Color", a->secondary_hex[0] ? a->secondary_hex : k_hr_sec[0]);
		break;
	default:
		break;
	}
}

static void build_selected_game_achievements(struct fs_ui_snapshot *out, int sel_idx)
{
	int cat_n = 0;
	const struct fs_ach_catalog_def *cat = get_ach_catalog(sel_idx, &cat_n);
	int unl_target = out->games[sel_idx].rank.ach_unlocked;
	int i;
	int unl_cnt = 0;
	int lck_cnt = 0;
	int gs_total = 0;
	int last_unl = -1;
	const char *gslug = out->games[sel_idx].slug;

	if (cat_n > FS_UI_MAX_GAME_ACHS)
		cat_n = FS_UI_MAX_GAME_ACHS;
	if (unl_target < 0) unl_target = 0;
	if (unl_target > cat_n) unl_target = cat_n;

	out->selected_ach_count = cat_n;
	for (i = 0; i < cat_n; i++)
	{
		struct fs_ui_ach_detail *d = &out->selected_achs[i];
		int is_unl = (i < unl_target) ? 1 : 0;
		char real_path[256];
		snprintf(d->key, sizeof(d->key), "%s", cat[i].key);
		snprintf(d->title, sizeof(d->title), "%s", cat[i].title);
		snprintf(d->desc, sizeof(d->desc), "%s", cat[i].desc);
		if (fs_game_assets_resolve_ach_icon(gslug, cat[i].key, i, is_unl, real_path, sizeof(real_path)))
			snprintf(d->icon_path, sizeof(d->icon_path), "%s", real_path);
		else
			snprintf(d->icon_path, sizeof(d->icon_path),
				is_unl ? "assets/icons/ach_unlocked_%d.png" : "assets/icons/ach_locked_%d.png",
				cat[i].icon_idx % 6);
		d->gamerscore = cat[i].gs;
		d->unlocked = is_unl;
		snprintf(d->unlocked_label, sizeof(d->unlocked_label), "%s", is_unl ? "Unlocked" : "Locked");
		if (is_unl)
		{
			unl_cnt++;
			gs_total += cat[i].gs;
			last_unl = i;
		}
		else
		{
			lck_cnt++;
		}
	}
	out->selected_ach_unlocked_count = unl_cnt;
	out->selected_ach_locked_count = lck_cnt;
	out->selected_ach_gs = gs_total;

	/* Strictly sync latest achievement title/desc + Activity feed to THIS game only */
	if (last_unl >= 0)
	{
		snprintf(out->games[sel_idx].latest_ach_title, sizeof(out->games[sel_idx].latest_ach_title), "%s", cat[last_unl].title);
		snprintf(out->games[sel_idx].latest_ach_desc, sizeof(out->games[sel_idx].latest_ach_desc), "%s", cat[last_unl].desc);
	}
	else if (cat_n > 0)
	{
		snprintf(out->games[sel_idx].latest_ach_title, sizeof(out->games[sel_idx].latest_ach_title), "%s", cat[0].title);
		snprintf(out->games[sel_idx].latest_ach_desc, sizeof(out->games[sel_idx].latest_ach_desc), "%s", cat[0].desc);
	}

	out->activity_count = 0;
	for (i = 0; i < 3 && i < cat_n; i++)
	{
		int idx = (last_unl >= 0) ? (last_unl - i) : i;
		if (idx < 0 || idx >= cat_n)
			break;
		snprintf(out->activity[out->activity_count].when_label, sizeof(out->activity[out->activity_count].when_label),
			(i == 0 && last_unl >= 0) ? "LATEST" : (last_unl >= 0 ? "UNLOCKED" : "TARGET"));
		snprintf(out->activity[out->activity_count].summary, sizeof(out->activity[out->activity_count].summary),
			"%s", cat[idx].title);
		snprintf(out->activity[out->activity_count].icon_path, sizeof(out->activity[out->activity_count].icon_path),
			"%s", out->selected_achs[idx].icon_path);
		out->activity_count++;
	}
}

static void build_leaderboard(struct fs_app *app, struct fs_ui_snapshot *out)
{
	int scope = app->v6_leaderboard_scope;
	struct fs_ui_leaderboard_row *me;

	out->leaderboard_count = 0;
	if (!app->live.account_signed_in && !app->live.stats.loaded)
		return;

	me = &out->leaderboard[out->leaderboard_count++];
	memset(me, 0, sizeof(*me));
	me->rank_pos = 1;
	snprintf(me->gamertag, sizeof(me->gamertag), "%s", out->gamertag);
	snprintf(me->service_tag, sizeof(me->service_tag), "[%s]", out->service_tag);
	me->is_self = 1;
	if (scope == 1)
	{
		const struct fs_game_rank_info *srk = &out->games[0].rank;
		snprintf(me->rank_title, sizeof(me->rank_title), "%s", srk->rank_title);
		snprintf(me->emblem_path, sizeof(me->emblem_path), "%s", srk->emblem_path);
		snprintf(me->metric_primary, sizeof(me->metric_primary), "%d XP", srk->exp_or_cr);
		snprintf(me->metric_secondary, sizeof(me->metric_secondary), "%d Wins", srk->wins);
	}
	else if (scope == 2)
	{
		const struct fs_game_rank_info *srk = &out->games[2].rank;
		snprintf(me->rank_title, sizeof(me->rank_title), "%s", srk->rank_title);
		snprintf(me->emblem_path, sizeof(me->emblem_path), "%s", srk->emblem_path);
		snprintf(me->metric_primary, sizeof(me->metric_primary), "Skill %d", srk->numeric_level);
		snprintf(me->metric_secondary, sizeof(me->metric_secondary), "High %d", srk->skill_high);
	}
	else if (scope == 3)
	{
		const struct fs_game_rank_info *srk = &out->games[3].rank;
		snprintf(me->rank_title, sizeof(me->rank_title), "%s", srk->rank_title);
		snprintf(me->emblem_path, sizeof(me->emblem_path), "%s", srk->emblem_path);
		snprintf(me->metric_primary, sizeof(me->metric_primary), "Skill %d • %d EXP", srk->numeric_level, srk->exp_or_cr);
		snprintf(me->metric_secondary, sizeof(me->metric_secondary), "Global Rank");
	}
	else if (scope == 4)
	{
		const struct fs_game_rank_info *srk = &out->games[4].rank;
		snprintf(me->rank_title, sizeof(me->rank_title), "%s", srk->rank_title);
		snprintf(me->emblem_path, sizeof(me->emblem_path), "%s", srk->emblem_path);
		snprintf(me->metric_primary, sizeof(me->metric_primary), "%d pts", srk->exp_or_cr);
		snprintf(me->metric_secondary, sizeof(me->metric_secondary), "%d Vidmasters", out->vidmasters_done);
	}
	else if (scope == 5)
	{
		const struct fs_game_rank_info *srk = &out->games[5].rank;
		snprintf(me->rank_title, sizeof(me->rank_title), "%s", srk->rank_title);
		snprintf(me->emblem_path, sizeof(me->emblem_path), "%s", srk->emblem_path);
		snprintf(me->metric_primary, sizeof(me->metric_primary), "%d cR", srk->exp_or_cr);
		snprintf(me->metric_secondary, sizeof(me->metric_secondary), "Reach Armory");
	}
	else
	{
		snprintf(me->rank_title, sizeof(me->rank_title), "SR %d", out->unified_sr);
		snprintf(me->emblem_path, sizeof(me->emblem_path), "assets/ranks/sr/sr_crest.png");
		snprintf(me->metric_primary, sizeof(me->metric_primary), "SR %d", out->unified_sr);
		snprintf(me->metric_secondary, sizeof(me->metric_secondary), "%d G", out->combined_gamerscore);
	}
}

static void build_season_armory(struct fs_app *app, struct fs_ui_snapshot *out)
{
	struct armory_def
	{
		int item_id;
		int kind;
		const char *name;
		const char *category;
		const char *req;
		int cost;
	};
	static const struct armory_def k_items[12] = {
		{ 12, 0, "Faber Vanguard",    "Nameplates", "Reach SR 10 or unlock with Credits",     250 },
		{ 24, 0, "Halo Ring Classic", "Nameplates", "Complete any CE campaign mission",       400 },
		{ 38, 0, "Lockout Champion",  "Nameplates", "Reach Halo 2 Skill 30+",                 600 },
		{ 45, 0, "Recon Veteran",     "Nameplates", "Complete Vidmaster challenges",          900 },
		{  3, 1, "BXR Crosshair",     "Emblems",    "Standard Armory unlock",                 200 },
		{  8, 1, "ONI Directive",     "Emblems",    "Standard Armory unlock",                 300 },
		{ 14, 1, "Noble Crest",       "Emblems",    "Standard Armory unlock",                 450 },
		{  1, 2, "VISR Amber",        "Visors",     "Reach ODST Recon Tier 2",                350 },
		{  2, 2, "Cobalt Frost",      "Visors",     "Season Armory unlock",                   500 },
		{  4, 2, "Gold Legendary",    "Visors",     "Season Armory unlock",                   800 },
		{  1, 3, "Blue Flames",       "Armor FX",   "Legacy Spartan Edition unlock",         1200 },
		{  2, 3, "Inclement Weather", "Armor FX",   "Season Tier 50 Armory unlock",          1500 }
	};
	int cat = app->v6_season_cat;
	int i;
	int total_unl = 0;

	out->season_item_count = 0;
	for (i = 0; i < 12; i++)
	{
		int is_unl = 0;
		int is_eq = 0;
		if (k_items[i].kind == 0)
		{
			int byte_i = k_items[i].item_id / 8;
			int bit_i = k_items[i].item_id % 8;
			if (byte_i >= 0 && byte_i < 64 && (app->live.seasons.unlocked_mask[byte_i] & (1u << bit_i)))
				is_unl = 1;
			if (app->live.cosmetics.nameplate == k_items[i].item_id)
				is_eq = 1;
		}
		else if (k_items[i].kind == 1)
		{
			is_unl = fs_faberlive_emblem_fg_is_unlocked(&app->live, k_items[i].item_id);
			if (app->live.cosmetics.fg == k_items[i].item_id)
				is_eq = 1;
		}
		else if (k_items[i].kind == 2)
		{
			is_unl = fs_faberlive_visor_is_unlocked(&app->live, k_items[i].item_id);
			if (app->live.cosmetics.visor_style == k_items[i].item_id)
				is_eq = 1;
		}
		else if (k_items[i].kind == 3)
		{
			is_unl = fs_faberlive_armor_fx_is_unlocked(&app->live, k_items[i].item_id);
			if (app->live.cosmetics.armor_fx == k_items[i].item_id)
				is_eq = 1;
		}
		if (is_unl)
			total_unl++;
		if (cat > 0 && (k_items[i].kind + 1) != cat)
			continue;
		if (out->season_item_count < FS_UI_MAX_SEASON_ITEMS)
		{
			struct fs_ui_season_item *dst = &out->season_items[out->season_item_count++];
			dst->item_id = k_items[i].item_id;
			dst->kind = k_items[i].kind;
			snprintf(dst->name, sizeof(dst->name), "%s", k_items[i].name);
			snprintf(dst->category, sizeof(dst->category), "%s", k_items[i].category);
			snprintf(dst->requirement, sizeof(dst->requirement), "%s", k_items[i].req);
			dst->cost = k_items[i].cost;
			dst->unlocked = is_unl;
			dst->equipped = is_eq;
		}
	}
	out->season_unlocked_total = app->live.seasons.loaded ? app->live.seasons.unlocked_count : total_unl;
}

static void build_community_and_workshop(struct fs_app *app, struct fs_ui_snapshot *out)
{
	int i;

	out->community_post_count = 0;
	out->workshop_item_count = 0;
	if (app->packs.catalog_count > 0)
	{
		int max_p = app->packs.catalog_count;
		if (max_p > FS_UI_MAX_WORKSHOP_ITEMS) max_p = FS_UI_MAX_WORKSHOP_ITEMS;
		for (i = 0; i < max_p; i++)
		{
			struct fs_ui_workshop_item *w = &out->workshop_items[out->workshop_item_count++];
			w->item_id = i;
			snprintf(w->title, sizeof(w->title), "%s", app->packs.catalog[i].title[0] ? app->packs.catalog[i].title : app->packs.catalog[i].pack_id);
			snprintf(w->author, sizeof(w->author), "%s", app->packs.catalog[i].author_name[0] ? app->packs.catalog[i].author_name : "Community");
			snprintf(w->game_label, sizeof(w->game_label), "%s", "HALO CE");
			snprintf(w->category, sizeof(w->category), "%s", app->packs.catalog[i].category[0] ? app->packs.catalog[i].category : "Mod Pack");
			snprintf(w->summary, sizeof(w->summary), "%s", app->packs.catalog[i].description[0] ? app->packs.catalog[i].description : "Community Forge & map package.");
			w->installed = app->packs.catalog[i].installed ? 1 : 0;
		}
	}
}

void fs_backend_build_snapshot(struct fs_app *app, struct fs_ui_snapshot *out)
{
	int i;
	int total_xp = 0;
	int total_ach = 0;
	int base_credits = 0;
	const char *sel_slug;
	struct fs_bg_item bg_items[FS_UI_MAX_DETECTED_BGS];
	int bg_n;
	if (!app || !out)
		return;
	memset(out, 0, sizeof(*out));

	if (!app->v6_game_assets_scanned)
	{
		app->v6_game_assets_scanned = 1;
		fs_game_assets_scan_installed(app, 0);
	}
	populate_installed_games_csv(app);

	out->view_mode = app->overlay_mode ? FS_RML_MODE_OVERLAY : (app->big_picture_mode ? FS_RML_MODE_BIG_PICTURE : FS_RML_MODE_DESKTOP);
	out->active_tab = app->hub_panel;
	if (out->active_tab < 0 || out->active_tab > FS_UI_TAB_FIRETEAM)
		out->active_tab = FS_UI_TAB_PLAY;
	out->selected_game_idx = app->selected_list_idx;
	if (out->selected_game_idx < 0 || out->selected_game_idx >= FS_UI_MAX_GAMES)
		out->selected_game_idx = 0;
	out->overlay_tab = app->live_ui.active_tab % 6;
	out->overlay_game_idx = app->overlay_mode ? game_idx_from_edition(app->overlay_ed_idx) : out->selected_game_idx;
	if (out->overlay_game_idx < 0 || out->overlay_game_idx >= FS_UI_MAX_GAMES)
		out->overlay_game_idx = out->selected_game_idx;

	out->settings_open = (app->active_drawer == 2) ? 1 : 0;
	out->settings_tab = app->setup.view_mode;
	if (out->settings_tab < 0 || out->settings_tab > 4)
		out->settings_tab = 0;
	out->service_record_game = app->v6_sr_modal_game;
	out->ach_modal_open = app->v6_ach_modal_open ? 1 : 0;
	out->ach_filter = app->v6_ach_filter;
	out->spartan_subtab = app->v6_spartan_subtab;
	out->season_cat = app->v6_season_cat;
	out->community_subtab = app->v6_community_subtab;
	out->leaderboard_scope = app->v6_leaderboard_scope;
	out->lobby_game_filter = app->v6_lobby_game_filter;
	out->theater_modal_open = app->v6_theater_modal_open ? 1 : 0;
	out->theater_preview_idx = app->v6_theater_preview_idx;
	out->big_picture_mode = app->big_picture_mode ? 1 : 0;
	out->auto_match_game_theme = app->cfg.ui_auto_match_game_theme ? 1 : 0;
	out->live_population_share = app->cfg.live_population_share ? 1 : 0;
	out->ui_sound_enabled = app->cfg.ui_sound_enabled ? 1 : 0;
	out->presence_mode = app->live.presence_mode;

	/* Identity & real configured emblem avatar */
	snprintf(out->gamertag, sizeof(out->gamertag), "%s",
		app->live.gamertag[0] ? app->live.gamertag : "Spartan");
	snprintf(out->service_tag, sizeof(out->service_tag), "%s",
		app->live.hubs.global_service_tag[0] ? app->live.hubs.global_service_tag : "FBR1");
	out->online = (app->live.presence_mode != FS_PRES_OFFLINE) ? 1 : 0;
	snprintf(out->presence_text, sizeof(out->presence_text), "%s",
		out->online ? "ONLINE" : "OFFLINE");
	if (!fs_cosmetics_export_emblem_png(&app->cosmetics,
			app->live.cosmetics.fg, app->live.cosmetics.bg, app->live.cosmetics.secondary_layer,
			app->live.cosmetics.primary_color, app->live.cosmetics.secondary_color, app->live.cosmetics.background_color,
			out->avatar_path, sizeof(out->avatar_path)))
		snprintf(out->avatar_path, sizeof(out->avatar_path), "assets/icons/emblem_default.png");
	if (!fs_cosmetics_export_nameplate_png(&app->cosmetics, app->live.cosmetics.nameplate,
			out->nameplate_path, sizeof(out->nameplate_path)))
		out->nameplate_path[0] = '\0';
	snprintf(out->nameplate_label, sizeof(out->nameplate_label), "%s",
		fs_cosmetics_nameplate_name(app->live.cosmetics.nameplate));

	/* Armor & Emblem Editor live state */
	{
		const struct fs_faberce_cosmetics *c = &app->live.cosmetics;
		const struct fs_visor_style_desc *vd = fs_cosmetics_visor_get(c->visor_style);
		int eff_ag = app->overlay_mode ? edition_to_armor_game(app->overlay_ed_idx) : app->v6_armor_game;
		if (eff_ag < 0 || eff_ag >= 5) eff_ag = 0;
		out->cos_fg = c->fg;
		out->cos_bg = c->bg;
		out->cos_sec = c->secondary_layer;
		out->cos_c1 = c->primary_color;
		out->cos_c2 = c->secondary_color;
		out->cos_c3 = c->background_color;
		out->cos_armor_species = c->armor_species;
		out->cos_spartan_preset = c->spartan_preset;
		out->cos_elite_preset = c->elite_preset;
		out->cos_armor_pri = c->armor_primary;
		out->cos_armor_sec = c->armor_secondary;
		out->cos_armor_visor = c->armor_visor;
		out->cos_visor_style = c->visor_style;
		snprintf(out->cos_fg_label, sizeof(out->cos_fg_label), "%s", fs_cosmetics_fg_name(c->fg));
		snprintf(out->cos_bg_label, sizeof(out->cos_bg_label), "%s", fs_cosmetics_bg_name(c->bg));
		snprintf(out->cos_c1_label, sizeof(out->cos_c1_label), "%s", fs_cosmetics_color_name(c->primary_color));
		snprintf(out->cos_c2_label, sizeof(out->cos_c2_label), "%s", fs_cosmetics_color_name(c->secondary_color));
		snprintf(out->cos_c3_label, sizeof(out->cos_c3_label), "%s", fs_cosmetics_color_name(c->background_color));
		snprintf(out->cos_preset_label, sizeof(out->cos_preset_label), "%s",
			c->armor_species ? fs_cosmetics_elite_preset_name(c->elite_preset) : fs_cosmetics_spartan_preset_name(c->spartan_preset));
		snprintf(out->cos_visor_label, sizeof(out->cos_visor_label), "%s", vd ? vd->name : "Standard");
		snprintf(out->cos_armor_pri_label, sizeof(out->cos_armor_pri_label), "%s", fs_cosmetics_color_name(c->armor_primary));
		snprintf(out->cos_armor_sec_label, sizeof(out->cos_armor_sec_label), "%s", fs_cosmetics_color_name(c->armor_secondary));
		snprintf(out->cos_armor_visor_label, sizeof(out->cos_armor_visor_label), "%s", fs_cosmetics_color_name(c->armor_visor));
		build_game_armor_slots(app, out, eff_ag);
	}

	/* Themes roster */
	out->theme_count = FS_UI_MAX_THEMES;
	memcpy(out->themes, k_themes, sizeof(k_themes));
	snprintf(out->active_theme, sizeof(out->active_theme), "%s",
		fs_ui_is_valid_theme_slug(app->cfg.ui_theme) ? app->cfg.ui_theme : "classic_blades_dark");
	snprintf(out->active_theme_label, sizeof(out->active_theme_label), "%s",
		fs_ui_theme_display_label(out->active_theme));
	snprintf(out->bg_mode, sizeof(out->bg_mode), "%s",
		app->cfg.ui_bg_mode[0] ? app->cfg.ui_bg_mode : "builtin");

	/* Games roster (9 titles including SPV3.4) */
	out->game_count = FS_UI_MAX_GAMES;
	seed_game_descriptor(&out->games[0], 0, "halo_ce",   "HALO CE",       "Halo CE",   FS_ED_FABERCE,      "Modern", "Classic Xbox", (_stricmp(app->cfg.ce_play_variant, "xbox") == 0), 1);
	seed_game_descriptor(&out->games[1], 1, "spv3",      "SPV3.4",        "SPV3.4",    FS_ED_SPV3,         "Play",   "",             0, 0);
	seed_game_descriptor(&out->games[2], 2, "openforge", "OPENFORGE",     "OpenForge", FS_ED_OPENFORGE,    "Studio", "",             0, 0);
	seed_game_descriptor(&out->games[3], 3, "halo_2",    "HALO 2",        "Halo 2",    FS_ED_FABERH2,      "Modern", "Classic Xbox", (_stricmp(app->cfg.h2_play_variant, "xbox") == 0), 1);
	seed_game_descriptor(&out->games[4], 4, "halo_3",    "HALO 3",        "Halo 3",    FS_ED_FABERH3,      "Modern", "Classic Xbox", (_stricmp(app->cfg.h3_play_variant, "xbox360") == 0), 1);
	seed_game_descriptor(&out->games[5], 5, "odst",      "HALO 3: ODST",  "ODST",      FS_ED_FABERODST,    "Modern", "Classic Xbox", (_stricmp(app->cfg.odst_play_variant, "xbox360") == 0), 1);
	seed_game_descriptor(&out->games[6], 6, "reach",     "HALO: REACH",   "Reach",     FS_ED_FABERHR,      "Modern", "Classic Xbox", (_stricmp(app->cfg.hr_play_variant, "xbox360") == 0), 1);
	seed_game_descriptor(&out->games[7], 7, "theater",   "THEATER",       "Theater",   FS_ED_FABERTHEATER, "Viewer", "",             0, 0);
	seed_game_descriptor(&out->games[8], 8, "stubbs",    "STUBBS",        "Stubbs",    FS_ED_STUBBS,       "Play",   "",             0, 0);
	{
		static const int k_decomp_slots[3] = { 4, 5, 6 };
		static const int k_decomp_eds[3] = { FS_ED_FABERH3, FS_ED_FABERODST, FS_ED_FABERHR };
		int di;
		for (di = 0; di < 3; di++)
		{
			struct fs_ui_game_entry *dg = &out->games[k_decomp_slots[di]];
			const char *pv = (di == 0) ? app->cfg.h3_play_variant : ((di == 1) ? app->cfg.odst_play_variant : app->cfg.hr_play_variant);
			if (fs_edition_decomp_available(k_decomp_eds[di], app->suite_root, NULL, 0))
			{
				snprintf(dg->play_variant_c, sizeof(dg->play_variant_c), "Decomp");
				dg->has_variant_c = 1;
			}
			if (_stricmp(pv, "decomp") == 0 && dg->has_variant_c)
				dg->play_variant_idx = 2;
			else if (_stricmp(pv, "xbox360") == 0)
				dg->play_variant_idx = 1;
			else
				dg->play_variant_idx = 0;
			dg->play_variant_is_b = (dg->play_variant_idx == 1) ? 1 : 0;
		}
	}

	/* Real telemetry -> native per-game ranks (zero fake numbers) */
	{
		int ce_xp = app->live.stats.games[0].career_xp;
		int ce_ach = app->live.hubs.games[0].ach_unlocked;
		int h2_ach = app->live.hubs.games[1].ach_unlocked;
		int h3_ach = app->live.hubs.games[2].ach_unlocked;
		int od_ach = app->live.hubs.games[3].ach_unlocked;
		int hr_ach = app->live.hubs.games[4].ach_unlocked;
		int matches = app->live.stats.total_matches;
		int wins = app->live.stats.ranked_wins;
		int xp_all = app->live.stats.career_xp;
		float hrs_real = (float)app->live.stats.total_seconds / 3600.0f;
		int cat_n = 0;

		fs_rank_compute_ce(ce_xp, wins > 0 ? wins : 0, &out->games[0].rank);
		get_ach_catalog(0, &cat_n);
		out->games[0].rank.ach_unlocked = (ce_ach > cat_n) ? cat_n : ce_ach;
		out->games[0].rank.ach_total = cat_n;
		out->games[0].rank.kd_ratio = 0.0f;
		out->games[0].rank.playtime_hours = hrs_real;
		snprintf(out->games[0].rank.last_played, sizeof(out->games[0].rank.last_played),
			"%s", (matches > 0 || hrs_real > 0.0f) ? "Recorded" : "Not played yet");

		get_ach_catalog(1, &cat_n);
		out->games[1].rank.ach_unlocked = 0;
		out->games[1].rank.ach_total = cat_n;
		snprintf(out->games[1].rank.last_played, sizeof(out->games[1].rank.last_played), "Not played yet");

		get_ach_catalog(2, &cat_n);
		out->games[2].rank.ach_unlocked = 0;
		out->games[2].rank.ach_total = cat_n;
		snprintf(out->games[2].rank.last_played, sizeof(out->games[2].rank.last_played), "Not played yet");

		fs_rank_compute_h2(1, 1, &out->games[3].rank);
		get_ach_catalog(3, &cat_n);
		out->games[3].rank.ach_unlocked = (h2_ach > cat_n) ? cat_n : h2_ach;
		out->games[3].rank.ach_total = cat_n;
		out->games[3].rank.kd_ratio = 0.0f;
		out->games[3].rank.wins = 0;
		out->games[3].rank.playtime_hours = 0.0f;
		snprintf(out->games[3].rank.last_played, sizeof(out->games[3].rank.last_played),
			"%s", (h2_ach > 0) ? "Recorded" : "Not played yet");

		fs_rank_compute_h3(1, 0, &out->games[4].rank);
		get_ach_catalog(4, &cat_n);
		out->games[4].rank.ach_unlocked = (h3_ach > cat_n) ? cat_n : h3_ach;
		out->games[4].rank.ach_total = cat_n;
		out->games[4].rank.kd_ratio = 0.0f;
		out->games[4].rank.wins = 0;
		out->games[4].rank.playtime_hours = 0.0f;
		snprintf(out->games[4].rank.last_played, sizeof(out->games[4].rank.last_played),
			"%s", (h3_ach > 0) ? "Recorded" : "Not played yet");

		fs_rank_compute_odst(0, app->live.hubs.vidmasters_done, &out->games[5].rank);
		get_ach_catalog(5, &cat_n);
		out->games[5].rank.ach_unlocked = (od_ach > cat_n) ? cat_n : od_ach;
		out->games[5].rank.ach_total = cat_n;
		out->games[5].rank.playtime_hours = 0.0f;
		snprintf(out->games[5].rank.last_played, sizeof(out->games[5].rank.last_played),
			"%s", (od_ach > 0) ? "Recorded" : "Not played yet");

		fs_rank_compute_reach(0, &out->games[6].rank);
		get_ach_catalog(6, &cat_n);
		out->games[6].rank.ach_unlocked = (hr_ach > cat_n) ? cat_n : hr_ach;
		out->games[6].rank.ach_total = cat_n;
		out->games[6].rank.kd_ratio = 0.0f;
		out->games[6].rank.wins = 0;
		out->games[6].rank.playtime_hours = 0.0f;
		snprintf(out->games[6].rank.last_played, sizeof(out->games[6].rank.last_played),
			"%s", (hr_ach > 0) ? "Recorded" : "Not played yet");

		get_ach_catalog(7, &cat_n);
		out->games[7].rank.ach_unlocked = 0;
		out->games[7].rank.ach_total = cat_n;
		snprintf(out->games[7].rank.last_played, sizeof(out->games[7].rank.last_played), "Not played yet");

		get_ach_catalog(8, &cat_n);
		out->games[8].rank.ach_unlocked = 0;
		out->games[8].rank.ach_total = cat_n;
		snprintf(out->games[8].rank.last_played, sizeof(out->games[8].rank.last_played), "Not played yet");

		total_xp = xp_all;
		total_ach = ce_ach + h2_ach + h3_ach + od_ach + hr_ach;
		fs_rank_compute_unified(total_xp, total_ach, &out->unified_sr, out->unified_sr_title, sizeof(out->unified_sr_title),
			&out->unified_xp, &out->unified_xp_next, &base_credits);
		out->unified_xp_pct = (out->unified_xp_next > 0) ? clamp01((float)out->unified_xp / (float)out->unified_xp_next) : 0.0f;
		out->credits = app->live.seasons.loaded ? app->live.seasons.credits_balance : base_credits;
		out->combined_gamerscore = app->live.hubs.loaded ? app->live.hubs.combined_gamerscore : (total_ach * 20);
		out->vidmasters_done = app->live.hubs.vidmasters_done;
		out->recon_unlocked = app->live.hubs.recon_unlocked;

		/* Populate install state, BYOD real rank/ach icon overrides, overflow counters */
		for (i = 0; i < out->game_count; i++)
		{
			struct fs_ui_game_entry *g = &out->games[i];
			int ed = fs_game_idx_to_edition(i);
			int tot = g->rank.ach_total > 0 ? g->rank.ach_total : 6;
			int unl = g->rank.ach_unlocked;
			int k;
			char real_path[256];
			const struct fs_ach_catalog_def *gcat = get_ach_catalog(i, &cat_n);
			g->installed = (ed >= 0 && ed < FS_EDITION_COUNT && app->rt[ed].installed) ? 1 : 0;
			if (g->installed && g->play_variant_idx == 2 && app->rt[ed].status_label[0])
				snprintf(g->install_status, sizeof(g->install_status), "%s", app->rt[ed].status_label);
			else if (g->installed && !app->rt[ed].data_ready)
				snprintf(g->install_status, sizeof(g->install_status), "Setup Maps");
			else
				snprintf(g->install_status, sizeof(g->install_status), "%s",
					g->installed ? "Installed" : "Not Installed");
			if (g->has_rank &&
				fs_game_assets_resolve_rank_icon(g->slug, g->rank.rank_slug, g->rank.numeric_level, real_path, sizeof(real_path)))
				snprintf(g->rank.emblem_path, sizeof(g->rank.emblem_path), "%s", real_path);
			for (k = 0; k < g->unlocked_icon_count && k < FS_UI_MAX_ACH_ICONS; k++)
			{
				const char *ak = (gcat && k < cat_n) ? gcat[k].key : NULL;
				if (fs_game_assets_resolve_ach_icon(g->slug, ak, k, 1, real_path, sizeof(real_path)))
					snprintf(g->unlocked_icons[k].icon_path, sizeof(g->unlocked_icons[k].icon_path), "%s", real_path);
			}
			for (k = 0; k < g->locked_icon_count && k < FS_UI_MAX_ACH_ICONS; k++)
			{
				const char *ak = (gcat && k < cat_n) ? gcat[k].key : NULL;
				if (fs_game_assets_resolve_ach_icon(g->slug, ak, k, 0, real_path, sizeof(real_path)))
					snprintf(g->locked_icons[k].icon_path, sizeof(g->locked_icons[k].icon_path), "%s", real_path);
			}
			if (unl > tot) unl = tot;
			g->unlocked_overflow = (unl > 5) ? (unl - 5) : 0;
			g->locked_overflow = ((tot - unl) > 5) ? ((tot - unl) - 5) : 0;
			if (gcat && cat_n > 0)
			{
				int li = (unl > 0) ? (unl - 1) : 0;
				if (li >= cat_n) li = cat_n - 1;
				snprintf(g->latest_ach_title, sizeof(g->latest_ach_title), "%s", gcat[li].title);
				snprintf(g->latest_ach_desc, sizeof(g->latest_ach_desc), "%s", gcat[li].desc);
			}
			{
				int hub_g = (ed == FS_ED_FABERCE) ? 0
					: (ed == FS_ED_FABERH2) ? 1
					: (ed == FS_ED_FABERH3) ? 2
					: (ed == FS_ED_FABERODST) ? 3
					: (ed == FS_ED_FABERHR) ? 4 : -1;
				if (hub_g >= 0 && hub_g < FS_HUB_GAME_COUNT)
				{
					g->lobby_count = app->live.hubs.games[hub_g].lobby_count;
					g->online_count = app->live.hubs.games[hub_g].online_count;
				}
			}
		}
	}

	/* MW3-style 5-slot cross-game Legacy Rank Ribbon (used on Hub & SPARTAN profile, NOT in-game overlay!) */
	{
		static const int k_ribbon_game_idx[FS_UI_MAX_RIBBON] = { 0, 3, 4, 5, 6 };
		static const char *const k_ribbon_labels[FS_UI_MAX_RIBBON] = { "CE", "H2", "H3", "ODST", "REACH" };
		for (i = 0; i < FS_UI_MAX_RIBBON; i++)
		{
			const struct fs_game_rank_info *rk = &out->games[k_ribbon_game_idx[i]].rank;
			snprintf(out->legacy_ribbon[i].game_id, sizeof(out->legacy_ribbon[i].game_id), "%s", rk->game_id);
			snprintf(out->legacy_ribbon[i].short_label, sizeof(out->legacy_ribbon[i].short_label), "%s", k_ribbon_labels[i]);
			snprintf(out->legacy_ribbon[i].rank_label, sizeof(out->legacy_ribbon[i].rank_label), "%s", rk->short_rank);
			snprintf(out->legacy_ribbon[i].emblem_path, sizeof(out->legacy_ribbon[i].emblem_path), "%s", rk->emblem_path);
		}
	}

	if (out->auto_match_game_theme && !app->overlay_mode)
	{
		snprintf(out->active_theme, sizeof(out->active_theme), "%s", out->games[out->selected_game_idx].theme_slug);
		snprintf(out->active_theme_label, sizeof(out->active_theme_label), "%s", fs_ui_theme_display_label(out->active_theme));
	}
	snprintf(out->active_theme_icon, sizeof(out->active_theme_icon), "assets/icons/themes/%s.png",
		fs_ui_is_valid_theme_slug(out->active_theme) ? out->active_theme : "classic_blades_dark");
	out->live_menu_available = (!app->overlay_mode && fs_menu_scene_is_available(out->active_theme)) ? 1 : 0;
	if (!out->live_menu_available && app->v6_live_menu_ambience)
	{
		app->v6_live_menu_ambience = 0;
		fs_menu_scene_set_active(out->active_theme, 0, &app->audio);
	}
	out->live_menu_active = (app->v6_live_menu_ambience && out->live_menu_available) ? 1 : 0;
	snprintf(out->live_menu_icon, sizeof(out->live_menu_icon), "assets/icons/%s",
		out->live_menu_active ? "menu_play_on.png" : "menu_play_off.png");

	sel_slug = out->games[out->selected_game_idx].slug;

	/* Strictly gate armor & 3D preview behind actual linked retail game files */
	{
		int g = out->armor_game;
		int linked;
		if (!app->setup.map_counts_valid)
			fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		linked = is_game_files_linked(app, g);
		out->armor_game_files_linked = linked;
		if (!linked)
		{
			out->armor_model_state = 0;
			out->armor_preview_path[0] = '\0';
			snprintf(out->armor_model_status, sizeof(out->armor_model_status),
				"Link %s game files to unlock armor & 3D model.", out->armor_game_title);
		}
		else
		{
			const struct fs_faberce_cosmetics *c = &app->live.cosmetics;
			const struct fs_hub_game_armor *a = &app->live.hubs.games[g].armor;
			int is_elite = 0;
			int preset = 0;
			unsigned char pr = 92, pg = 118, pb = 78;
			unsigned char sr = 72, sg = 82, sb = 96;
			unsigned char vr = 235, vg = 186, vb = 58;
			int visor_style = 0;
			int armor_skin = 0;
			const char *gslug = armor_game_slug(g);
			float yaw = (float)(app->v6_armor_yaw_deg ? app->v6_armor_yaw_deg : 28);

			if (g == 0)
			{
				is_elite = c->armor_species ? 1 : 0;
				preset = is_elite ? c->elite_preset : c->spartan_preset;
				fs_cosmetics_color_rgb(c->armor_primary, &pr, &pg, &pb);
				fs_cosmetics_color_rgb(c->armor_secondary, &sr, &sg, &sb);
				fs_cosmetics_color_rgb(c->armor_visor, &vr, &vg, &vb);
				visor_style = c->visor_style;
				armor_skin = c->armor_skin;
			}
			else
			{
				is_elite = (a->species[0] && _stricmp(a->species, "Elite") == 0) ? 1 : 0;
				parse_hex_rgb(a->primary_hex, &pr, &pg, &pb);
				if (a->secondary_hex[0])
					parse_hex_rgb(a->secondary_hex, &sr, &sg, &sb);
				else if (a->trim_hex[0])
					parse_hex_rgb(a->trim_hex, &sr, &sg, &sb);
				if (a->visor[0] && a->visor[0] == '#')
					parse_hex_rgb(a->visor, &vr, &vg, &vb);
				else if (_stricmp(a->visor, "Silver") == 0) { vr = 203; vg = 213; vb = 225; }
				else if (_stricmp(a->visor, "Blue") == 0) { vr = 56; vg = 189; vb = 248; }
				else if (_stricmp(a->visor, "Black") == 0) { vr = 30; vg = 41; vb = 59; }
			}

			if (fs_game_assets_resolve_armor_preview(gslug, preset, out->armor_preview_path, sizeof(out->armor_preview_path)))
			{
				out->armor_model_state = 2;
				snprintf(out->armor_model_status, sizeof(out->armor_model_status),
					"Linked %s armor preview loaded from local cache.", out->armor_game_title);
			}
			else if (fs_model3d_render_preview_png(gslug, is_elite, preset, pr, pg, pb, sr, sg, sb, vr, vg, vb,
				visor_style, armor_skin, yaw, out->armor_preview_path, sizeof(out->armor_preview_path)))
			{
				out->armor_model_state = 2;
				if (g == 0)
					snprintf(out->armor_model_status, sizeof(out->armor_model_status),
						"3D Model · Built from linked Halo CE .map cache");
				else
					snprintf(out->armor_model_status, sizeof(out->armor_model_status),
						"Linked %s files active · Live 3D armor tint preview", out->armor_game_title);
			}
			else
			{
				int ms = fs_model3d_get_state(is_elite, preset);
				out->armor_preview_path[0] = '\0';
				if (ms == 1 || ms == 0)
				{
					out->armor_model_state = 1;
					snprintf(out->armor_model_status, sizeof(out->armor_model_status),
						"Building 3D asset cache from linked game files...");
				}
				else
				{
					out->armor_model_state = 3;
					snprintf(out->armor_model_status, sizeof(out->armor_model_status),
						"Linked game files ready — rescan to extract 3D assets.");
				}
			}
		}
	}

	/* Strictly per-game achievements & activity for currently selected game */
	build_selected_game_achievements(out, out->selected_game_idx);

	/* Friends (real emblems + installed-game filter for game_friends[]) */
	{
		int fmax = app->live.friend_count;
		if (fmax > FS_UI_MAX_FRIENDS) fmax = FS_UI_MAX_FRIENDS;
		for (i = 0; i < fmax; i++)
		{
			const struct fs_friend_entry *src = &app->live.friends[i];
			struct fs_ui_friend_entry *dst = &out->friends[out->friend_count++];
			snprintf(dst->player_id, sizeof(dst->player_id), "%s", src->player_id);
			snprintf(dst->gamertag, sizeof(dst->gamertag), "%s", src->gamertag);
			snprintf(dst->activity, sizeof(dst->activity), "%s", src->game_detail[0] ? src->game_detail : (src->activity[0] ? src->activity : "Online"));
			snprintf(dst->game_slug, sizeof(dst->game_slug), "%s", src->active_game);
			if (src->has_emblem)
			{
				if (!fs_cosmetics_export_emblem_png(&app->cosmetics,
						src->emblem_fg, src->emblem_bg, src->emblem_toggle,
						src->emblem_c1, src->emblem_c2, src->emblem_c3,
						dst->avatar_path, sizeof(dst->avatar_path)))
					snprintf(dst->avatar_path, sizeof(dst->avatar_path), "assets/icons/emblem_default.png");
			}
			else
			{
				snprintf(dst->avatar_path, sizeof(dst->avatar_path), "assets/icons/emblem_default.png");
			}
			dst->online = src->online;
			dst->joinable = src->joinable;
			dst->playing_selected = friend_has_game_installed_or_active(src, out->selected_game_idx, sel_slug);
			if (dst->online) out->friends_online_count++;
			if (dst->playing_selected && out->game_friend_count < FS_UI_MAX_FRIENDS)
				out->game_friends[out->game_friend_count++] = *dst;
		}
	}

	/* Lobbies (filtered by v6_lobby_game_filter; zero fake rows) */
	{
		int lmax = app->social_v4.lobby_count;
		if (lmax > FS_UI_MAX_LOBBIES) lmax = FS_UI_MAX_LOBBIES;
		for (i = 0; i < lmax; i++)
		{
			const struct fs_lobby_entry *src = &app->social_v4.lobbies[i];
			if (!lobby_matches_filter(src->edition, app->v6_lobby_game_filter))
				continue;
			if (out->lobby_count < FS_UI_MAX_LOBBIES)
			{
				struct fs_ui_lobby_entry *dst = &out->lobbies[out->lobby_count++];
				snprintf(dst->lobby_id, sizeof(dst->lobby_id), "%s", src->lobby_id);
				snprintf(dst->map_name, sizeof(dst->map_name), "%s", src->map_name[0] ? src->map_name : "Unknown Map");
				snprintf(dst->mode_name, sizeof(dst->mode_name), "%s", src->gametype[0] ? src->gametype : "Slayer");
				snprintf(dst->game_slug, sizeof(dst->game_slug), "%s", src->edition);
				snprintf(dst->host_name, sizeof(dst->host_name), "%s", src->host_gamertag);
				dst->players_cur = src->players;
				dst->players_max = src->max_players > 0 ? src->max_players : 16;
				dst->ping_ms = src->ping_ms;
				snprintf(dst->join_token, sizeof(dst->join_token), "%s", src->connect_token);
			}
		}
	}

	/* Voice */
	out->voice_connected = app->social_v4.party_member_count;
	out->voice_muted = app->voice.mic_muted ? 1 : 0;
	out->voice_deafened = (app->voice.master_volume <= 0.001f) ? 1 : 0;
	snprintf(out->voice_status, sizeof(out->voice_status), "%s",
		out->voice_deafened ? "Deafened" : (out->voice_muted ? "Muted" : "Ready"));

	/* Overlay Party Members */
	{
		int pm = app->social_v4.party_member_count;
		if (pm > 6) pm = 6;
		for (i = 0; i < pm; i++)
		{
			const struct fs_party_member *src = &app->social_v4.party_members[i];
			struct fs_ui_party_entry *dst = &out->party[out->party_count++];
			snprintf(dst->gamertag, sizeof(dst->gamertag), "%s", src->gamertag);
			snprintf(dst->status, sizeof(dst->status), "%s", src->ready ? "Ready" : "In Party");
			snprintf(dst->avatar_path, sizeof(dst->avatar_path), "assets/icons/emblem_default.png");
			dst->muted = src->voice_muted ? 1 : 0;
		}
		if (out->party_count == 0)
		{
			struct fs_ui_party_entry *dst = &out->party[out->party_count++];
			snprintf(dst->gamertag, sizeof(dst->gamertag), "%s", out->gamertag);
			snprintf(dst->status, sizeof(dst->status), "Party Leader");
			snprintf(dst->avatar_path, sizeof(dst->avatar_path), "%s", out->avatar_path);
			dst->muted = out->voice_muted;
		}
	}

	/* Overlay Chat Messages (zero fake messages) */
	{
		int mc = app->live.message_count;
		int start = (mc > 6) ? (mc - 6) : 0;
		for (i = start; i < mc; i++)
		{
			const struct fs_chat_entry *src = &app->live.messages[i];
			struct fs_ui_chat_entry *dst = &out->chats[out->chat_count++];
			snprintf(dst->sender, sizeof(dst->sender), "%s", src->sender_name[0] ? src->sender_name : "Spartan");
			snprintf(dst->body, sizeof(dst->body), "%s", src->body);
		}
	}

	/* Dedicated Tabs Data & Local Theater Clips */
	build_leaderboard(app, out);
	build_season_armory(app, out);
	build_community_and_workshop(app, out);
	build_theater_clips(app, out);

	/* Background picker & local BYOD scanner */
	bg_n = fs_bg_scan_local(app->suite_root, app->cfg.mcc_root_override, bg_items, FS_UI_MAX_DETECTED_BGS);
	out->detected_bg_count = bg_n;
	for (i = 0; i < bg_n; i++)
	{
		snprintf(out->detected_bgs[i].id, sizeof(out->detected_bgs[i].id), "%s", bg_items[i].id);
		snprintf(out->detected_bgs[i].label, sizeof(out->detected_bgs[i].label), "%s", bg_items[i].label);
		snprintf(out->detected_bgs[i].path, sizeof(out->detected_bgs[i].path), "%s", bg_items[i].path);
	}
	if ((strcmp(out->bg_mode, "custom") == 0 || strcmp(out->bg_mode, "game") == 0) &&
		app->cfg.ui_bg_custom_path[0] && fs_plat_file_exists(app->cfg.ui_bg_custom_path))
		snprintf(out->active_bg_path, sizeof(out->active_bg_path), "%s", app->cfg.ui_bg_custom_path);
	else
		snprintf(out->active_bg_path, sizeof(out->active_bg_path), "themes/%s/backdrop.png", out->active_theme);

	populate_clock(out->clock_str, sizeof(out->clock_str));

	/* About-only metadata (ONLY displayed inside Settings -> About) */
	snprintf(out->about_version, sizeof(out->about_version), "v%s", FABERONLINE_VERSION_STRING);
	snprintf(out->about_build, sizeof(out->about_build), "Windows x86 • FaberSuite Hub");
	snprintf(out->about_renderer, sizeof(out->about_renderer), "SDL3 Hardware Renderer");
	snprintf(out->about_lite_status, sizeof(out->about_lite_status), "FaberOnlineLite ABI 1U Ready");
	snprintf(out->about_ui_engine, sizeof(out->about_ui_engine), "RmlUi 6.1 (MIT) + stb_truetype");
	snprintf(out->about_credits, sizeof(out->about_credits),
		"FaberSuite / OpenCE / OpenForge • RmlUi (MIT) • SDL3 (zlib) • stb_truetype");
	{
		const char *mval = app->cfg.maps_dir[0] ? app->cfg.maps_dir : "GAME MAPS";
		if ((mval[0] && mval[1] == ':') || mval[0] == '\\' || mval[0] == '/')
			snprintf(out->maps_dir_display, sizeof(out->maps_dir_display), "%s", mval);
		else
			snprintf(out->maps_dir_display, sizeof(out->maps_dir_display), "%s\\%s", app->suite_root, mval);
		if (app->cfg.mcc_root_override[0])
			snprintf(out->mcc_root_display, sizeof(out->mcc_root_display), "%s", app->cfg.mcc_root_override);
		else if (app->setup.mcc_root_path[0])
			snprintf(out->mcc_root_display, sizeof(out->mcc_root_display), "%s (auto)", app->setup.mcc_root_path);
		else
			snprintf(out->mcc_root_display, sizeof(out->mcc_root_display), "Auto-detect / Not Linked");
	}

	if (app->toast[0] && fs_now_ms() < app->toast_until_ms)
		snprintf(out->toast, sizeof(out->toast), "%s", app->toast);
}

void fs_backend_execute_command(struct fs_app *app, const struct fs_ui_command *cmd)
{
	if (!app || !cmd || cmd->type == FS_UI_CMD_NONE)
		return;
	switch (cmd->type)
	{
	case FS_UI_CMD_NAV_TAB:
		if (cmd->int_arg >= FS_UI_TAB_PLAY && cmd->int_arg <= FS_UI_TAB_FIRETEAM)
			fs_switch_hub_panel(app, cmd->int_arg);
		break;
	case FS_UI_CMD_SELECT_GAME:
		if (cmd->int_arg >= 0 && cmd->int_arg < FS_UI_MAX_GAMES)
		{
			app->selected_list_idx = cmd->int_arg;
			fs_audio_play(&app->audio, FS_SFX_HOVER);
		}
		break;
	case FS_UI_CMD_LAUNCH_GAME:
	{
		static const char *const k_slugs[FS_UI_MAX_GAMES] = {
			"halo_ce", "spv3", "openforge", "halo_2", "halo_3", "odst", "reach", "theater", "stubbs"
		};
		int idx = cmd->int_arg;
		int ed;
		if (idx < 0 || idx >= FS_UI_MAX_GAMES)
			idx = app->selected_list_idx;
		ed = find_edition_for_slug(k_slugs[idx]);
		if (ed >= 0 && ed < FS_EDITION_COUNT && !app->rt[ed].installed)
		{
			if (app->big_picture_mode)
				fs_set_big_picture_mode(app, 0, 0);
			app->active_drawer = 2;
			app->setup.view_mode = 3;
			fs_show_toast(app, "Install or link this game first.");
			break;
		}
		fs_audio_play(&app->audio, FS_SFX_LAUNCH);
		launch_edition_by_id_with_join(app, ed, "");
		break;
	}
	case FS_UI_CMD_SET_PLAY_VARIANT:
	{
		int ed = fs_game_idx_to_edition(app->selected_list_idx);
		int mode_idx = cmd->int_arg;
		if (ed >= 0 && ed < FS_EDITION_COUNT && !app->rt[ed].installed)
		{
			fs_show_toast(app, "Install this game first to configure mode options.");
			break;
		}
		switch (app->selected_list_idx)
		{
		case 0: snprintf(app->cfg.ce_play_variant, sizeof(app->cfg.ce_play_variant), "%s", (mode_idx == 1) ? "xbox" : "faberce"); break;
		case 3: snprintf(app->cfg.h2_play_variant, sizeof(app->cfg.h2_play_variant), "%s", (mode_idx == 1) ? "xbox" : "faberh2"); break;
		case 4: snprintf(app->cfg.h3_play_variant, sizeof(app->cfg.h3_play_variant), "%s", (mode_idx == 2) ? "decomp" : ((mode_idx == 1) ? "xbox360" : "faberh3")); break;
		case 5: snprintf(app->cfg.odst_play_variant, sizeof(app->cfg.odst_play_variant), "%s", (mode_idx == 2) ? "decomp" : ((mode_idx == 1) ? "xbox360" : "faberodst")); break;
		case 6: snprintf(app->cfg.hr_play_variant, sizeof(app->cfg.hr_play_variant), "%s", (mode_idx == 2) ? "decomp" : ((mode_idx == 1) ? "xbox360" : "faberhr")); break;
		default: break;
		}
		fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
		fs_config_save(&app->cfg, app->toml_path);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_SET_MODE_BIG_PICTURE:
		fs_set_big_picture_mode(app, cmd->int_arg ? 1 : 0, 1);
		break;
	case FS_UI_CMD_SET_THEME:
		if (fs_ui_is_valid_theme_slug(cmd->str_arg))
		{
			snprintf(app->cfg.ui_theme, sizeof(app->cfg.ui_theme), "%s", cmd->str_arg);
			app->cfg.ui_auto_match_game_theme = 0;
			if (!fs_menu_scene_is_available(app->cfg.ui_theme))
				app->v6_live_menu_ambience = 0;
			fs_menu_scene_set_active(app->cfg.ui_theme, app->v6_live_menu_ambience, &app->audio);
			fs_config_save(&app->cfg, app->toml_path);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		break;
	case FS_UI_CMD_CYCLE_THEME:
	{
		int i, next = 0;
		for (i = 0; i < FS_UI_MAX_THEMES; i++)
		{
			if (strcmp(app->cfg.ui_theme, k_themes[i].slug) == 0)
			{
				next = (i + 1) % FS_UI_MAX_THEMES;
				break;
			}
		}
		snprintf(app->cfg.ui_theme, sizeof(app->cfg.ui_theme), "%s", k_themes[next].slug);
		app->cfg.ui_auto_match_game_theme = 0;
		if (!fs_menu_scene_is_available(app->cfg.ui_theme))
			app->v6_live_menu_ambience = 0;
		fs_menu_scene_set_active(app->cfg.ui_theme, app->v6_live_menu_ambience, &app->audio);
		fs_config_save(&app->cfg, app->toml_path);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_TOGGLE_LIVE_MENU:
	{
		const char *theme = app->cfg.ui_theme;
		if (app->cfg.ui_auto_match_game_theme && !app->overlay_mode)
		{
			static const char *const k_gslugs[FS_UI_MAX_GAMES] = {
				"halo_ce", "spv3", "openforge", "halo_2", "halo_3", "odst", "reach", "theater", "stubbs"
			};
			int gi = app->selected_list_idx;
			if (gi >= 0 && gi < FS_UI_MAX_GAMES)
				theme = fs_ui_theme_for_game_slug(k_gslugs[gi]);
		}
		if (!fs_menu_scene_is_available(theme))
		{
			app->v6_live_menu_ambience = 0;
			fs_menu_scene_set_active(theme, 0, &app->audio);
			if (strcmp(theme, "halo_ce") == 0)
				fs_show_toast(app, "Link Halo CE game files (ui.map) to enable live menu.");
			else
				fs_show_toast(app, "Live menu background & music is currently available for Halo CE.");
			fs_audio_play(&app->audio, FS_SFX_BACK);
		}
		else
		{
			app->v6_live_menu_ambience = !app->v6_live_menu_ambience;
			fs_menu_scene_set_active(theme, app->v6_live_menu_ambience, &app->audio);
			fs_show_toast(app, app->v6_live_menu_ambience
				? "Halo CE live menu & music enabled."
				: "Live menu & music paused.");
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		break;
	}
	case FS_UI_CMD_SET_AUTO_MATCH_THEME:
		app->cfg.ui_auto_match_game_theme = cmd->int_arg ? 1 : 0;
		fs_config_save(&app->cfg, app->toml_path);
		break;
	case FS_UI_CMD_SET_BG_MODE:
		snprintf(app->cfg.ui_bg_mode, sizeof(app->cfg.ui_bg_mode), "%s",
			cmd->str_arg[0] ? cmd->str_arg : "builtin");
		fs_config_save(&app->cfg, app->toml_path);
		break;
	case FS_UI_CMD_SET_BG_PATH:
		snprintf(app->cfg.ui_bg_custom_path, sizeof(app->cfg.ui_bg_custom_path), "%s", cmd->str_arg);
		snprintf(app->cfg.ui_bg_mode, sizeof(app->cfg.ui_bg_mode), "%s", cmd->str_arg[0] ? "custom" : "builtin");
		fs_config_save(&app->cfg, app->toml_path);
		break;
	case FS_UI_CMD_OPEN_SETTINGS:
		app->active_drawer = 2;
		if (cmd->int_arg >= 0 && cmd->int_arg <= 4)
			app->setup.view_mode = cmd->int_arg;
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_CLOSE_SETTINGS:
		app->active_drawer = 0;
		fs_audio_play(&app->audio, FS_SFX_BACK);
		break;
	case FS_UI_CMD_OPEN_SERVICE_RECORD:
		if (cmd->int_arg >= 0 && cmd->int_arg < 5)
		{
			static const int k_sr_game_idx[5] = { 0, 3, 4, 5, 6 };
			int ed = fs_game_idx_to_edition(k_sr_game_idx[cmd->int_arg]);
			if (!app->rt[ed].installed)
			{
				fs_show_toast(app, "Install this game first to view its Service Record.");
				break;
			}
			app->v6_sr_modal_game = cmd->int_arg;
		}
		else
		{
			int ed = fs_game_idx_to_edition(app->selected_list_idx);
			int map_idx = -1;
			if (!app->rt[ed].installed)
			{
				fs_show_toast(app, "Install this game first to view its Service Record.");
				break;
			}
			if (app->selected_list_idx == 0) map_idx = 0;
			else if (app->selected_list_idx == 3) map_idx = 1;
			else if (app->selected_list_idx == 4) map_idx = 2;
			else if (app->selected_list_idx == 5) map_idx = 3;
			else if (app->selected_list_idx == 6) map_idx = 4;
			if (map_idx >= 0)
				app->v6_sr_modal_game = map_idx;
			else
				fs_switch_hub_panel(app, FS_UI_TAB_SPARTAN);
		}
		fs_faberlive_refresh_stats_async(&app->live);
		fs_faberlive_hubs_sync_async(&app->live);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_CLOSE_SERVICE_RECORD:
		app->v6_sr_modal_game = -1;
		fs_audio_play(&app->audio, FS_SFX_BACK);
		break;
	case FS_UI_CMD_OPEN_ACHIEVEMENTS:
	{
		int ed = fs_game_idx_to_edition(app->selected_list_idx);
		if (!app->rt[ed].installed)
		{
			fs_show_toast(app, "Install this game first to view achievements.");
			break;
		}
		app->v6_ach_modal_open = 1;
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_CLOSE_ACHIEVEMENTS:
		app->v6_ach_modal_open = 0;
		fs_audio_play(&app->audio, FS_SFX_BACK);
		break;
	case FS_UI_CMD_SET_ACH_FILTER:
		if (cmd->int_arg >= 0 && cmd->int_arg <= 2)
		{
			app->v6_ach_filter = cmd->int_arg;
			fs_audio_play(&app->audio, FS_SFX_HOVER);
		}
		break;
	case FS_UI_CMD_SET_SPARTAN_SUBTAB:
		if (cmd->int_arg < 0) app->v6_spartan_subtab = 0;
		else if (cmd->int_arg > 3) app->v6_spartan_subtab = 3;
		else app->v6_spartan_subtab = cmd->int_arg;
		if (app->hub_panel != FS_UI_TAB_SPARTAN)
			fs_switch_hub_panel(app, FS_UI_TAB_SPARTAN);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_SET_SEASON_CAT:
		if (cmd->int_arg >= 0 && cmd->int_arg <= 4)
		{
			app->v6_season_cat = cmd->int_arg;
			fs_audio_play(&app->audio, FS_SFX_HOVER);
		}
		break;
	case FS_UI_CMD_UNLOCK_SEASON_ITEM:
	{
		int kind = 0;
		if (cmd->str_arg[0])
			kind = atoi(cmd->str_arg);
		if (app->live.account_signed_in)
		{
			fs_faberlive_season_unlock_item_async(&app->live, kind, cmd->int_arg);
			fs_show_toast(app, "Unlock request sent to FaberLive Armory.");
		}
		else
		{
			fs_show_toast(app, "Sign in to FaberLive to unlock Armory items.");
		}
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_SET_COMMUNITY_SUBTAB:
		app->v6_community_subtab = cmd->int_arg ? 1 : 0;
		if (app->hub_panel != FS_UI_TAB_COMMUNITY)
			fs_switch_hub_panel(app, FS_UI_TAB_COMMUNITY);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_LIKE_POST:
		if (cmd->int_arg >= 0 && cmd->int_arg < 8)
		{
			app->v6_liked_post_mask ^= (1 << cmd->int_arg);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		break;
	case FS_UI_CMD_OPEN_WORKSHOP_ITEM:
		fs_show_toast(app, "Workshop item queued — open OpenForge to inspect.");
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_SET_LEADERBOARD_SCOPE:
		if (cmd->int_arg >= 0 && cmd->int_arg <= 5)
		{
			app->v6_leaderboard_scope = cmd->int_arg;
			fs_audio_play(&app->audio, FS_SFX_HOVER);
		}
		break;
	case FS_UI_CMD_SET_LOBBY_FILTER:
		if (cmd->int_arg >= 0 && cmd->int_arg <= 5)
		{
			app->v6_lobby_game_filter = cmd->int_arg;
			fs_audio_play(&app->audio, FS_SFX_HOVER);
		}
		break;
	case FS_UI_CMD_REFRESH_LOBBIES:
		fs_show_toast(app, "Refreshing live lobbies...");
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_JOIN_LOBBY:
		if (cmd->str_arg[0])
		{
			static const char *const k_slugs[FS_UI_MAX_GAMES] = {
				"faberce", "spv3", "openforge", "faberh2", "faberh3", "faberodst", "faberhr", "fabertheater", "stubbs"
			};
			const char *gs = (app->selected_list_idx >= 0 && app->selected_list_idx < FS_UI_MAX_GAMES) ? k_slugs[app->selected_list_idx] : "faberce";
			fs_launch_join_target(app, gs, cmd->str_arg);
		}
		else
		{
			fs_show_toast(app, "Lobby is a preview — connect online to join.");
		}
		break;
	case FS_UI_CMD_JOIN_FRIEND:
	{
		int fi, found = 0;
		for (fi = 0; fi < app->live.friend_count; fi++)
		{
			if (strcmp(app->live.friends[fi].player_id, cmd->str_arg) == 0)
			{
				found = 1;
				if (app->live.friends[fi].joinable && app->live.friends[fi].join_address[0])
					fs_launch_join_target(app, app->live.friends[fi].active_game, app->live.friends[fi].join_address);
				else
					fs_show_toast(app, "No joinable session for that friend right now.");
				break;
			}
		}
		if (!found)
			fs_show_toast(app, "Friend session not available offline.");
		break;
	}
	case FS_UI_CMD_INVITE_FRIEND:
	{
		int fi, sent = 0;
		const struct fs_edition_desc *ed = fs_editions_get(app->overlay_ed_idx >= 0 ? app->overlay_ed_idx : FS_ED_FABERCE);
		for (fi = 0; fi < app->live.friend_count; fi++)
		{
			if (strcmp(app->live.friends[fi].player_id, cmd->str_arg) == 0)
			{
				char msg[128];
				fs_faberlive_send_invite(&app->live, cmd->str_arg, ed ? ed->slug : "faberce", ed ? ed->title : "Halo", "");
				snprintf(msg, sizeof(msg), "Invite sent to %s.", app->live.friends[fi].gamertag);
				fs_show_toast(app, msg);
				sent = 1;
				break;
			}
		}
		if (!sent)
			fs_show_toast(app, "Invite queued.");
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_TOGGLE_UI_SOUND:
		app->cfg.ui_sound_enabled ^= 1;
		fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
		fs_config_save(&app->cfg, app->toml_path);
		fs_show_toast(app, app->cfg.ui_sound_enabled ? "UI sounds enabled." : "UI sounds disabled.");
		break;
	case FS_UI_CMD_TOGGLE_POPULATION_SHARE:
		app->cfg.live_population_share ^= 1;
		fs_config_save(&app->cfg, app->toml_path);
		fs_show_toast(app, app->cfg.live_population_share
			? "Live Population region sharing enabled (~2 deg anonymous dot)."
			: "Live Population region sharing disabled (view-only mode).");
		break;
	case FS_UI_CMD_SET_PRESENCE:
		app->live.presence_mode = cmd->int_arg;
		if (app->live.presence_mode < 0 || app->live.presence_mode > 2)
			app->live.presence_mode = 0;
		fs_show_toast(app, app->live.presence_mode == 0 ? "Status: Online" : (app->live.presence_mode == 1 ? "Status: Away" : "Status: Appear Offline"));
		break;
	case FS_UI_CMD_OVERLAY_TAB:
		app->live_ui.active_tab = cmd->int_arg % 6;
		fs_audio_play(&app->audio, FS_SFX_HOVER);
		break;
	case FS_UI_CMD_OVERLAY_RESUME:
		overlay_hide(app);
		break;
	case FS_UI_CMD_OVERLAY_RETURN_HUB:
		overlay_exit_to_hub(app, 1, "");
		break;
	case FS_UI_CMD_VOICE_TOGGLE_MUTE:
		app->voice.mic_muted ^= 1;
		fs_show_toast(app, app->voice.mic_muted ? "Microphone muted." : "Microphone active.");
		break;
	case FS_UI_CMD_VOICE_TOGGLE_DEAFEN:
		if (app->voice.master_volume <= 0.001f)
		{
			app->voice.master_volume = (float)app->cfg.voice_volume / 100.0f;
			if (app->voice.master_volume <= 0.01f) app->voice.master_volume = 0.85f;
			fs_show_toast(app, "Voice audio active.");
		}
		else
		{
			app->voice.master_volume = 0.0f;
			fs_show_toast(app, "Voice audio deafened.");
		}
		break;
	case FS_UI_CMD_COPY_DIAGNOSTICS:
	{
		char diag[512];
		snprintf(diag, sizeof(diag),
			"FaberOnline v%s | Theme=%s | UI=RmlUi 6.1 (SDL3) | ABI=1U | Suite=%s",
			FABERONLINE_VERSION_STRING, app->cfg.ui_theme, app->suite_root);
		fs_plat_copy_to_clipboard(diag);
		fs_show_toast(app, "Diagnostics copied to clipboard.");
		break;
	}
	case FS_UI_CMD_OPEN_THEATER:
	case FS_UI_CMD_OPEN_THEATER_PANEL:
		app->v6_theater_modal_open = 1;
		app->v6_theater_preview_idx = 0;
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_CLOSE_THEATER_PANEL:
		app->v6_theater_modal_open = 0;
		fs_audio_play(&app->audio, FS_SFX_BACK);
		break;
	case FS_UI_CMD_PREVIEW_CLIP:
	{
		const char *path = cmd->str_arg;
		app->v6_theater_preview_idx = cmd->int_arg;
		if (path && path[0])
		{
			const char *ext = strrchr(path, '.');
#ifdef _WIN32
			if (ext && _stricmp(ext, ".ocreplay") == 0)
			{
				char exe[640], args[768];
				snprintf(exe, sizeof(exe), "%s\\External\\FaberCE\\FaberCE.exe", app->suite_root);
				snprintf(args, sizeof(args), "--theater-play \"%s\"", path);
				ShellExecuteA(NULL, "open", exe, args, NULL, SW_SHOWNORMAL);
			}
			else if (ext && _stricmp(ext, ".mp4") == 0)
			{
				ShellExecuteA(NULL, "open", path, NULL, NULL, SW_SHOWNORMAL);
			}
			else
			{
				char exe[640], args[768];
				snprintf(exe, sizeof(exe), "%s\\Suite\\FaberTheater\\FaberTheater.exe", app->suite_root);
				snprintf(args, sizeof(args), "--open \"%s\"", path);
				ShellExecuteA(NULL, "open", exe, args, NULL, SW_SHOWNORMAL);
			}
#else
			(void)ext;
#endif
			fs_show_toast(app, "Opening clip preview...");
		}
		else
		{
			fs_show_toast(app, "No clip file found at that path.");
		}
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_LAUNCH_THEATER_APP:
		app->v6_theater_modal_open = 0;
		launch_edition_by_id_with_join(app, FS_ED_FABERTHEATER, "");
		break;
	case FS_UI_CMD_OPEN_INSTALL_SETUP:
		if (app->big_picture_mode)
			fs_set_big_picture_mode(app, 0, 0);
		app->active_drawer = 2;
		app->setup.view_mode = 3;
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	case FS_UI_CMD_INSTALL_GAME:
	{
		int ed = fs_game_idx_to_edition(cmd->int_arg);
		fs_downloads_queue_edition(&app->downloads, ed, 0);
		fs_show_toast(app, "Queued game install in Downloads.");
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_RESCAN_GAME_ASSETS:
	{
		char mabs[600];
		const char *mval = app->cfg.maps_dir[0] ? app->cfg.maps_dir : "GAME MAPS";
		if ((mval[0] && mval[1] == ':') || mval[0] == '\\' || mval[0] == '/')
			snprintf(mabs, sizeof(mabs), "%s", mval);
		else
			snprintf(mabs, sizeof(mabs), "%s\\%s", app->suite_root, mval);
		fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		populate_installed_games_csv(app);
		fs_game_assets_scan_installed(app, 1);
		fs_model3d_set_data_root(mabs);
		fs_menu_scene_set_roots(mabs, app->suite_root,
			app->cfg.mcc_root_override[0] ? app->cfg.mcc_root_override : app->setup.mcc_root_path);
		fs_show_toast(app, "Rescanned installed games & local asset cache.");
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_SET_COSMETIC_OPT:
	{
		struct fs_faberce_cosmetics *c = &app->live.cosmetics;
		const char *key = cmd->str_arg;
		int d = cmd->int_arg ? cmd->int_arg : 1;
		char dummy[192];
		if (!key || !key[0])
			break;
		if (strcmp(key, "fg") == 0)
			c->fg = fs_wrap_range(c->fg, d, FS_EMBLEM_FG_COUNT);
		else if (strcmp(key, "bg") == 0)
			c->bg = fs_wrap_range(c->bg, d, FS_EMBLEM_BG_COUNT);
		else if (strcmp(key, "sec") == 0)
			c->secondary_layer = c->secondary_layer ? 0 : 1;
		else if (strcmp(key, "c1") == 0)
			c->primary_color = fs_wrap_range(c->primary_color, d, FS_HALO_COLOR_COUNT);
		else if (strcmp(key, "c2") == 0)
			c->secondary_color = fs_wrap_range(c->secondary_color, d, FS_HALO_COLOR_COUNT);
		else if (strcmp(key, "c3") == 0)
			c->background_color = fs_wrap_range(c->background_color, d, FS_HALO_COLOR_COUNT);
		else if (strcmp(key, "species") == 0)
			c->armor_species = c->armor_species ? 0 : 1;
		else if (strcmp(key, "preset") == 0)
		{
			if (c->armor_species)
			{
				c->elite_preset = fs_wrap_range(c->elite_preset, d, 5);
				fs_cosmetics_apply_elite_preset(c, c->elite_preset);
			}
			else
			{
				c->spartan_preset = fs_wrap_range(c->spartan_preset, d, 5);
				fs_cosmetics_apply_spartan_preset(c, c->spartan_preset);
			}
		}
		else if (strcmp(key, "armor_pri") == 0)
			c->armor_primary = fs_wrap_range(c->armor_primary, d, FS_HALO_COLOR_COUNT);
		else if (strcmp(key, "armor_sec") == 0)
			c->armor_secondary = fs_wrap_range(c->armor_secondary, d, FS_HALO_COLOR_COUNT);
		else if (strcmp(key, "armor_visor") == 0)
			c->armor_visor = fs_wrap_range(c->armor_visor, d, FS_HALO_COLOR_COUNT);
		else if (strcmp(key, "visor_style") == 0)
			c->visor_style = fs_wrap_range(c->visor_style, d, FS_VISOR_STYLE_COUNT);
		else if (strcmp(key, "nameplate") == 0)
		{
			c->nameplate = fs_wrap_range(c->nameplate, d, FS_NAMEPLATE_COUNT);
			fs_cosmetics_export_nameplate_png(&app->cosmetics, c->nameplate, dummy, sizeof(dummy));
		}
		c->dirty_local = 1;
		fs_faberlive_cosmetics_save(&app->live);
		fs_cosmetics_export_emblem_png(&app->cosmetics, c->fg, c->bg, c->secondary_layer,
			c->primary_color, c->secondary_color, c->background_color, dummy, sizeof(dummy));
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_SET_ARMOR_GAME:
		if (cmd->int_arg >= 0 && cmd->int_arg < 5)
		{
			app->v6_armor_game = cmd->int_arg;
			fs_audio_play(&app->audio, FS_SFX_HOVER);
		}
		break;
	case FS_UI_CMD_STEP_GAME_ARMOR:
	{
		int g = app->overlay_mode ? edition_to_armor_game(app->overlay_ed_idx) : app->v6_armor_game;
		const char *key = cmd->str_arg;
		int d = cmd->int_arg ? cmd->int_arg : 1;
		struct fs_hub_game_armor *a;
		struct fs_faberce_cosmetics *c = &app->live.cosmetics;
		if (g < 0 || g >= 5 || !key || !key[0])
			break;
		if (!is_game_files_linked(app, g))
		{
			fs_show_toast(app, "Link this game's files first to customize armor.");
			break;
		}
		a = &app->live.hubs.games[g].armor;
		if (g == 0)
		{
			if (strcmp(key, "variant") == 0)
				cycle_str_field(a->variant, sizeof(a->variant), k_ce_variants, 3, d);
			else if (strcmp(key, "species") == 0)
				c->armor_species = c->armor_species ? 0 : 1;
			else if (strcmp(key, "preset") == 0)
			{
				if (c->armor_species)
				{
					c->elite_preset = fs_wrap_range(c->elite_preset, d, 5);
					fs_cosmetics_apply_elite_preset(c, c->elite_preset);
				}
				else
				{
					c->spartan_preset = fs_wrap_range(c->spartan_preset, d, 5);
					fs_cosmetics_apply_spartan_preset(c, c->spartan_preset);
				}
			}
			else if (strcmp(key, "primary") == 0)
				c->armor_primary = fs_wrap_range(c->armor_primary, d, FS_HALO_COLOR_COUNT);
			else if (strcmp(key, "secondary") == 0)
				c->armor_secondary = fs_wrap_range(c->armor_secondary, d, FS_HALO_COLOR_COUNT);
			else if (strcmp(key, "visor_style") == 0)
				c->visor_style = fs_wrap_range(c->visor_style, d, FS_VISOR_STYLE_COUNT);
			else if (strcmp(key, "visor") == 0)
				c->armor_visor = fs_wrap_range(c->armor_visor, d, FS_HALO_COLOR_COUNT);
			c->dirty_local = 1;
			fs_faberlive_cosmetics_save(&app->live);
		}
		else if (g == 1)
		{
			if (strcmp(key, "species") == 0) cycle_str_field(a->species, sizeof(a->species), k_species_opts, 2, d);
			else if (strcmp(key, "primary") == 0) cycle_str_field(a->primary_hex, sizeof(a->primary_hex), k_h2_pri, 8, d);
			else if (strcmp(key, "secondary") == 0) cycle_str_field(a->secondary_hex, sizeof(a->secondary_hex), k_h2_sec, 6, d);
			else if (strcmp(key, "visor") == 0) cycle_str_field(a->visor, sizeof(a->visor), k_visor_hex, 4, d);
		}
		else if (g == 2)
		{
			if (strcmp(key, "species") == 0) cycle_str_field(a->species, sizeof(a->species), k_species_opts, 2, d);
			else if (strcmp(key, "helmet") == 0) cycle_str_field(a->helmet, sizeof(a->helmet), k_h3_helmet, 8, d);
			else if (strcmp(key, "chest") == 0) cycle_str_field(a->chest, sizeof(a->chest), k_h3_chest, 6, d);
			else if (strcmp(key, "left_shoulder") == 0) cycle_str_field(a->left_shoulder, sizeof(a->left_shoulder), k_h3_shoulder, 5, d);
			else if (strcmp(key, "right_shoulder") == 0) cycle_str_field(a->right_shoulder, sizeof(a->right_shoulder), k_h3_shoulder, 5, d);
			else if (strcmp(key, "primary") == 0) cycle_str_field(a->primary_hex, sizeof(a->primary_hex), k_h3_pri, 8, d);
			else if (strcmp(key, "secondary") == 0) cycle_str_field(a->secondary_hex, sizeof(a->secondary_hex), k_h3_sec, 6, d);
			else if (strcmp(key, "visor") == 0) cycle_str_field(a->visor, sizeof(a->visor), k_visor_hex, 4, d);
		}
		else if (g == 3)
		{
			if (strcmp(key, "character") == 0) cycle_str_field(a->character, sizeof(a->character), k_odst_chars, 7, d);
			else if (strcmp(key, "helmet_toggle") == 0) cycle_str_field(a->helmet_toggle, sizeof(a->helmet_toggle), k_toggle_opts, 2, d);
			else if (strcmp(key, "primary") == 0) cycle_str_field(a->primary_hex, sizeof(a->primary_hex), k_odst_pri, 6, d);
			else if (strcmp(key, "trim") == 0) cycle_str_field(a->trim_hex, sizeof(a->trim_hex), k_odst_trim, 5, d);
			else if (strcmp(key, "visor") == 0) cycle_str_field(a->visor, sizeof(a->visor), k_odst_visor, 4, d);
			else if (strcmp(key, "visr_color") == 0) cycle_str_field(a->visr_color, sizeof(a->visr_color), k_odst_visr, 5, d);
		}
		else if (g == 4)
		{
			if (strcmp(key, "species") == 0) cycle_str_field(a->species, sizeof(a->species), k_species_opts, 2, d);
			else if (strcmp(key, "helmet") == 0) cycle_str_field(a->helmet, sizeof(a->helmet), k_hr_helmet, 7, d);
			else if (strcmp(key, "attachment") == 0) cycle_str_field(a->attachment, sizeof(a->attachment), k_hr_attach, 5, d);
			else if (strcmp(key, "chest") == 0) cycle_str_field(a->chest, sizeof(a->chest), k_hr_chest, 5, d);
			else if (strcmp(key, "left_shoulder") == 0) cycle_str_field(a->left_shoulder, sizeof(a->left_shoulder), k_hr_lsh, 5, d);
			else if (strcmp(key, "right_shoulder") == 0) cycle_str_field(a->right_shoulder, sizeof(a->right_shoulder), k_hr_rsh, 5, d);
			else if (strcmp(key, "visor") == 0) cycle_str_field(a->visor, sizeof(a->visor), k_hr_visor, 4, d);
			else if (strcmp(key, "effect") == 0) cycle_str_field(a->effect, sizeof(a->effect), k_hr_fx, 6, d);
			else if (strcmp(key, "voice") == 0) cycle_str_field(a->voice, sizeof(a->voice), k_hr_voice, 8, d);
			else if (strcmp(key, "primary") == 0) cycle_str_field(a->primary_hex, sizeof(a->primary_hex), k_hr_pri, 8, d);
			else if (strcmp(key, "secondary") == 0) cycle_str_field(a->secondary_hex, sizeof(a->secondary_hex), k_hr_sec, 6, d);
		}
		fs_faberlive_hubs_save_armor_async(&app->live, g);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_LINK_GAME_FILES:
	{
		int arg = cmd->int_arg;
		int force_maps = (arg == 100);
		int force_mcc = (arg == 101);
		char picked[512] = "";
		const char *title = force_maps
			? "Select Shared GAME MAPS Folder (containing maps / spv34_maps / halo3_xbox360)"
			: force_mcc
			? "Select Halo: The Master Chief Collection Install Root"
			: ((arg == 0)
				? "Select Halo CE / GAME MAPS Folder"
				: "Select Halo: MCC Install Root or Game Maps Folder");
		if (fs_pick_folder_dialog(title, picked, sizeof(picked)))
		{
			char norm_mcc[512], norm_maps[512], h1m[600], mabs[600], msg[384];
			int is_mcc = 0;
			int i;
			snprintf(norm_mcc, sizeof(norm_mcc), "%s", picked);
			snprintf(norm_maps, sizeof(norm_maps), "%s", picked);
			/* Trim trailing separators */
			{
				size_t ln = strlen(norm_mcc);
				while (ln > 3 && (norm_mcc[ln - 1] == '\\' || norm_mcc[ln - 1] == '/'))
					norm_mcc[--ln] = '\0';
				ln = strlen(norm_maps);
				while (ln > 3 && (norm_maps[ln - 1] == '\\' || norm_maps[ln - 1] == '/'))
					norm_maps[--ln] = '\0';
			}
			/* Auto-detect MCC root by checking sibling halo1/halo2/halo3/halo3odst/haloreach folders */
			if (!force_maps)
			{
				static const char *const k_mcc_dirs[] = { "halo1", "halo2", "halo3", "halo3odst", "haloreach", NULL };
				int step;
				for (step = 0; step < 3 && !is_mcc; step++)
				{
					for (i = 0; k_mcc_dirs[i]; i++)
					{
						char probe[600];
						snprintf(probe, sizeof(probe), "%s\\%s", norm_mcc, k_mcc_dirs[i]);
						if (fs_plat_dir_exists(probe)) { is_mcc = 1; break; }
					}
					if (!is_mcc)
					{
						char *sl = strrchr(norm_mcc, '\\');
						char *sl2 = strrchr(norm_mcc, '/');
						if (sl2 && (!sl || sl2 > sl)) sl = sl2;
						if (!sl || sl == norm_mcc || (sl == norm_mcc + 2 && norm_mcc[1] == ':')) break;
						*sl = '\0';
					}
				}
			}
			if (force_mcc || (!force_maps && is_mcc))
			{
				const char *save_mcc = is_mcc ? norm_mcc : picked;
				snprintf(app->cfg.mcc_root_override, sizeof(app->cfg.mcc_root_override), "%s", save_mcc);
				snprintf(h1m, sizeof(h1m), "%s\\halo1\\maps", save_mcc);
				fs_model3d_add_fallback_root(h1m);
				fs_model3d_add_fallback_root(save_mcc);
				snprintf(msg, sizeof(msg), "MCC Root set: %s", save_mcc);
			}
			else
			{
				static const char *const k_mkids[] = {
					"maps", "custom_maps", "mcc_maps", "stubbs_maps", "yelo_maps",
					"spv34_maps", "spv3_maps", "halo2_xbox", "halo3_xbox360",
					"halo3_odst_xbox360", "halo_reach_xbox360", NULL
				};
				char parent[512], *sl, *sl2;
				snprintf(parent, sizeof(parent), "%s", norm_maps);
				sl = strrchr(parent, '\\');
				sl2 = strrchr(parent, '/');
				if (sl2 && (!sl || sl2 > sl)) sl = sl2;
				if (sl && sl != parent && !(sl == parent + 2 && parent[1] == ':'))
				{
					for (i = 0; k_mkids[i]; i++)
					{
						if (_stricmp(sl + 1, k_mkids[i]) == 0)
						{
							*sl = '\0';
							if (fs_plat_dir_exists(parent))
								snprintf(norm_maps, sizeof(norm_maps), "%s", parent);
							break;
						}
					}
				}
				snprintf(app->cfg.maps_dir, sizeof(app->cfg.maps_dir), "%s", norm_maps);
				fs_model3d_set_data_root(norm_maps);
				snprintf(msg, sizeof(msg), "GAME MAPS set: %s", norm_maps);
			}
			fs_config_save(&app->cfg, app->toml_path);
			fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
			fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
			populate_installed_games_csv(app);
			fs_game_assets_scan_installed(app, 1);
			{
				const char *mval = app->cfg.maps_dir[0] ? app->cfg.maps_dir : "GAME MAPS";
				if ((mval[0] && mval[1] == ':') || mval[0] == '\\' || mval[0] == '/')
					snprintf(mabs, sizeof(mabs), "%s", mval);
				else
					snprintf(mabs, sizeof(mabs), "%s\\%s", app->suite_root, mval);
			}
			fs_menu_scene_set_roots(mabs, app->suite_root,
				app->cfg.mcc_root_override[0] ? app->cfg.mcc_root_override : app->setup.mcc_root_path);
			fs_model3d_retry();
			fs_show_toast(app, msg);
		}
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		break;
	}
	case FS_UI_CMD_ROTATE_ARMOR_MODEL:
		if (cmd->int_arg == 0)
			app->v6_armor_yaw_deg = 28;
		else
		{
			int cur = app->v6_armor_yaw_deg ? app->v6_armor_yaw_deg : 28;
			cur = (cur + cmd->int_arg) % 360;
			if (cur < 0) cur += 360;
			app->v6_armor_yaw_deg = cur;
		}
		fs_audio_play(&app->audio, FS_SFX_HOVER);
		break;
	case FS_UI_CMD_OPEN_MAPS:
		app->v6_community_subtab = 1;
		fs_switch_hub_panel(app, FS_UI_TAB_COMMUNITY);
		break;
	case FS_UI_CMD_OPEN_ADD_GAME:
		app->cg_modal_open = 1;
		app->cg_edit_idx = -1;
		break;
	case FS_UI_CMD_QUIT_APP:
		break;
	default:
		break;
	}
}
