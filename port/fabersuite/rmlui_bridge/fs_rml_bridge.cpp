#include "fs_rml_bridge.h"
#include "fs_rml_font_stb.h"
#include "fs_rml_render_sdl3.h"
#include "fs_rml_system_sdl3.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/FileInterface.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace {

class FsRmlFileInterface : public Rml::FileInterface {
public:
	explicit FsRmlFileInterface(const std::string& root) : ui_root(root)
	{
		for (char& ch : ui_root)
		{
			if (ch == '\\') ch = '/';
		}
		if (!ui_root.empty() && ui_root.back() != '/')
			ui_root.push_back('/');
	}

	Rml::FileHandle Open(const Rml::String& path) override
	{
		std::string full = ResolvePath(path);
		FILE* fp = std::fopen(full.c_str(), "rb");
		return reinterpret_cast<Rml::FileHandle>(fp);
	}

	void Close(Rml::FileHandle file) override
	{
		if (file)
			std::fclose(reinterpret_cast<FILE*>(file));
	}

	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override
	{
		if (!file) return 0;
		return std::fread(buffer, 1, size, reinterpret_cast<FILE*>(file));
	}

	bool Seek(Rml::FileHandle file, long offset, int origin) override
	{
		if (!file) return false;
		return std::fseek(reinterpret_cast<FILE*>(file), offset, origin) == 0;
	}

	size_t Tell(Rml::FileHandle file) override
	{
		if (!file) return 0;
		long p = std::ftell(reinterpret_cast<FILE*>(file));
		return p > 0 ? static_cast<size_t>(p) : 0;
	}

	std::string ResolvePath(const std::string& p) const
	{
		if (p.size() >= 2 && p[1] == ':')
			return p;
		if (!p.empty() && (p[0] == '/' || p[0] == '\\'))
			return p;
		return ui_root + p;
	}

private:
	std::string ui_root;
};

struct UiGameVM {
	Rml::String slug;
	Rml::String title;
	Rml::String short_title;
	Rml::String hero_path;
	Rml::String poster_path;
	Rml::String poster_decorator;
	Rml::String rank_title;
	Rml::String rank_emblem;
	Rml::String rank_primary;
	Rml::String rank_secondary;
	Rml::String rank_next;
	Rml::String rank_progress_pct;
	Rml::String ach_summary;
	Rml::String ach_pct_label;
	Rml::String ach_pct_width;
	Rml::String latest_ach_title;
	Rml::String latest_ach_desc;
	Rml::String last_played;
	Rml::String playtime;
	Rml::String kd_str;
	Rml::String wins_str;
	Rml::String lobbies_online;
	Rml::String play_variant_a;
	Rml::String play_variant_b;
	Rml::String play_variant_c;
	int play_variant_is_b = 0;
	int play_variant_idx = 0;
	int has_variant_toggle = 0;
	int has_variant_c = 0;
	int has_rank = 0;
	int installed = 0;
	Rml::String install_status;
	int lobby_count = 0;
	int unlocked_overflow = 0;
	int locked_overflow = 0;
};

struct UiClipVM {
	Rml::String title;
	Rml::String game_slug;
	Rml::String map_name;
	Rml::String mode_name;
	Rml::String duration_label;
	Rml::String file_path;
};

struct UiAchTileVM {
	Rml::String icon_path;
};

struct UiArmorSlotVM {
	Rml::String key;
	Rml::String label;
	Rml::String value;
};

struct UiLobbyVM {
	Rml::String map_name;
	Rml::String mode_name;
	Rml::String game_label;
	Rml::String host_name;
	Rml::String players_label;
	Rml::String ping_label;
	Rml::String join_token;
};

struct UiAchDetailVM {
	Rml::String title;
	Rml::String desc;
	Rml::String icon_path;
	Rml::String gs_label;
	Rml::String unlocked_label;
	int unlocked = 0;
};

struct UiLeaderboardVM {
	Rml::String pos_label;
	Rml::String gamertag;
	Rml::String service_tag;
	Rml::String rank_title;
	Rml::String emblem_path;
	Rml::String metric_primary;
	Rml::String metric_secondary;
	int is_self = 0;
};

struct UiSeasonItemVM {
	int item_id = 0;
	int kind = 0;
	Rml::String name;
	Rml::String category;
	Rml::String requirement;
	Rml::String cost_label;
	Rml::String status_label;
	int unlocked = 0;
	int equipped = 0;
};

struct UiCommunityPostVM {
	int post_id = 0;
	Rml::String author;
	Rml::String game_label;
	Rml::String title;
	Rml::String caption;
	Rml::String media_decorator;
	Rml::String likes_label;
	Rml::String when_label;
	int liked = 0;
};

struct UiWorkshopItemVM {
	int item_id = 0;
	Rml::String title;
	Rml::String author;
	Rml::String game_label;
	Rml::String category;
	Rml::String summary;
	Rml::String status_label;
	int installed = 0;
};

struct UiRibbonVM {
	Rml::String game_id;
	Rml::String short_label;
	Rml::String rank_label;
	Rml::String emblem_path;
};

struct UiFriendVM {
	Rml::String player_id;
	Rml::String gamertag;
	Rml::String activity;
	Rml::String avatar_path;
	int online = 0;
	int joinable = 0;
};

struct UiActivityVM {
	Rml::String when_label;
	Rml::String summary;
	Rml::String icon_path;
};

struct UiThemeVM {
	Rml::String slug;
	Rml::String label;
};

struct UiBgVM {
	Rml::String id;
	Rml::String label;
	Rml::String path;
};

struct UiChatVM {
	Rml::String sender;
	Rml::String body;
};

struct UiPartyVM {
	Rml::String gamertag;
	Rml::String status;
	Rml::String avatar_path;
	int muted = 0;
};

struct FsRmlState {
	bool ready = false;
	SDL_Window* window = nullptr;
	SDL_Renderer* renderer = nullptr;
	std::string ui_root;
	int current_mode = -1;
	std::string current_theme = "classic_blades_dark";
	std::string override_view;
	std::string override_theme;
	int last_w = 0;
	int last_h = 0;
	float last_dp_ratio = 1.0f;
	Uint64 last_stick_ms = 0;

	std::unique_ptr<FsRmlSystemSDL3> sys;
	std::unique_ptr<FsRmlRenderSDL3> ren;
	std::unique_ptr<FsRmlFontStb> font;
	std::unique_ptr<FsRmlFileInterface> files;
	Rml::Context* ctx = nullptr;
	Rml::ElementDocument* doc = nullptr;
	Rml::DataModelHandle model;

	std::deque<fs_ui_command> cmd_queue;

	/* Bound Data Model variables */
	int view_mode = 0;
	int active_tab = 0;
	int selected_game_idx = 0;
	int overlay_tab = 0;
	int settings_open = 0;
	int settings_tab = 0;
	int sr_modal_open = 0;
	int sr_modal_game_idx = 0;
	int ach_modal_open = 0;
	int ach_filter = 0;
	int spartan_subtab = 0;
	int season_cat = 0;
	int community_subtab = 0;
	int leaderboard_scope = 0;
	int lobby_game_filter = 0;
	int is_classic_theme = 1;
	int auto_match_game_theme = 0;
	int live_population_share = 1;
	int ui_sound_enabled = 1;
	int presence_mode = 0;
	int voice_connected = 0;
	int voice_muted = 0;
	int voice_deafened = 0;
	uint64_t last_snap_hash = 0;
	bool has_snap_hash = false;

	Rml::String gamertag = "Spartan";
	Rml::String service_tag = "FBR1";
	Rml::String presence_text = "ONLINE";
	Rml::String avatar_path = "assets/icons/emblem_default.png";
	Rml::String sr_label = "SR 1";
	Rml::String sr_title = "Spartan Recruit";
	Rml::String sr_xp_label = "0 / 1,200 XP";
	Rml::String sr_xp_width = "0%";
	Rml::String sr_crest_path = "assets/ranks/sr/sr_crest.png";
	Rml::String credits_label = "0 CREDITS";
	Rml::String gamerscore_label = "0 G";
	Rml::String vidmasters_label = "0 / 7 Vidmasters";
	Rml::String season_summary_label = "0 Armory Unlocks";
	Rml::String active_theme = "classic_blades_dark";
	Rml::String active_theme_label = "Classic Blades (Dark)";
	Rml::String active_theme_icon = "assets/icons/themes/classic_blades_dark.png";
	int live_menu_available = 0;
	int live_menu_active = 0;
	Rml::String live_menu_icon = "assets/icons/menu_play_off.png";
	int clear_bg = 1;
	Rml::String active_bg_path = "themes/classic_blades_dark/backdrop.png";
	Rml::String active_bg_decorator = "image(themes/classic_blades_dark/backdrop.png cover center center)";
	Rml::String bg_mode = "builtin";
	Rml::String clock_str = "12:00 PM";
	Rml::String voice_status = "Ready";
	Rml::String toast;
	Rml::String friends_online_label = "0 Online";
	Rml::String friends_playing_label = "0 friends playing now";
	Rml::String game_friends_empty_label = "None of your friends have this game installed yet.";
	int sel_installed = 0;
	Rml::String sel_install_status = "Not Installed";
	int theater_modal_open = 0;
	int theater_preview_idx = 0;
	Rml::String armor_preview_path = "assets/icons/emblem_default.png";
	Rml::String nameplate_path;
	Rml::String nameplate_decorator = "none";
	Rml::String nameplate_label = "Default";
	int armor_game = 0;
	int armor_game_installed = 0;
	int armor_game_files_linked = 0;
	int armor_model_state = 0;
	Rml::String armor_model_status;
	Rml::String armor_game_title = "Halo CE";
	Rml::String cos_fg_label = "0";
	Rml::String cos_bg_label = "0";
	Rml::String cos_sec_label = "On";
	Rml::String cos_c1_label = "Steel";
	Rml::String cos_c2_label = "Steel";
	Rml::String cos_c3_label = "Steel";
	Rml::String cos_species_label = "Spartan";
	Rml::String cos_preset_label = "Default";
	Rml::String cos_armor_pri_label = "Steel";
	Rml::String cos_armor_sec_label = "Steel";
	Rml::String cos_armor_visor_label = "Gold";
	Rml::String cos_visor_label = "Standard";

	/* Active game shortcuts for clean RML bindings */
	Rml::String sel_slug = "halo_3";
	Rml::String sel_title = "HALO 3";
	Rml::String sel_hero = "assets/games/halo_3/hero.png";
	Rml::String sel_hero_decorator = "image(assets/games/halo_3/hero.png cover center center)";
	Rml::String sel_poster_decorator = "image(assets/games/halo_3/poster.png cover center center)";
	Rml::String sel_rank_title = "Brigadier Grade 2";
	Rml::String sel_rank_emblem = "assets/ranks/h3/h3_5.png";
	Rml::String sel_rank_primary = "Skill 44 • 1,240 EXP";
	Rml::String sel_rank_next = "General";
	Rml::String sel_rank_pct = "72%";
	Rml::String sel_ach_summary = "9/16";
	Rml::String sel_ach_pct_label = "56.2%";
	Rml::String sel_ach_pct_width = "56%";
	Rml::String sel_ach_unlocked_count = "9";
	Rml::String sel_ach_locked_count = "7";
	Rml::String sel_ach_gs_label = "260 G";
	Rml::String sel_latest_ach_title = "Return";
	Rml::String sel_latest_ach_desc = "Complete the final mission of the Halo 3 campaign.";
	Rml::String sel_last_played = "Yesterday";
	Rml::String sel_playtime = "142.4 hrs";
	Rml::String sel_lobbies_count = "12";
	Rml::String sel_lobbies_online = "12 Lobbies • 96 Online";
	Rml::String sel_variant_a = "Modern";
	Rml::String sel_variant_b = "Classic Xbox";
	Rml::String sel_variant_c = "Decomp";
	int sel_variant_is_b = 0;
	int sel_variant_idx = 0;
	int sel_has_variant = 1;
	int sel_has_variant_c = 0;
	int sel_has_rank = 1;
	Rml::String sel_unl_overflow = "+4";
	Rml::String sel_lck_overflow = "+2";

	/* Running game nameplate scope for in-game overlay */
	Rml::String ov_game_title = "HALO 3";
	int ov_game_has_rank = 1;
	Rml::String ov_game_rank_emblem = "assets/ranks/h3/h3_5.png";
	Rml::String ov_game_rank_title = "Brigadier Grade 2";
	Rml::String ov_game_rank_primary = "Skill 44 • 1,240 EXP";

	/* About-only strings */
	Rml::String about_version;
	Rml::String about_build;
	Rml::String about_renderer;
	Rml::String about_lite_status;
	Rml::String about_ui_engine;
	Rml::String about_credits;
	Rml::String maps_dir_display;
	Rml::String mcc_root_display;

	/* Per-Game Service Record Detail Modal */
	Rml::String sr_modal_title;
	Rml::String sr_modal_emblem;
	Rml::String sr_modal_rank;
	Rml::String sr_modal_primary;
	Rml::String sr_modal_next;
	Rml::String sr_modal_pct = "0%";
	Rml::String sr_modal_kd;
	Rml::String sr_modal_ach;
	Rml::String sr_modal_latest;
	Rml::String sr_modal_latest_desc;
	Rml::String auto_match_label = "Auto-Match Game Theme: OFF";
	Rml::String live_pop_label = "Region Sharing: ON";
	Rml::String ui_sound_label = "UI Sounds: ON";

	std::vector<UiGameVM> games;
	std::vector<UiGameVM> bp_games;
	std::vector<UiRibbonVM> ribbon;
	std::vector<UiRibbonVM> rank_cards;
	std::vector<UiGameVM> rank_games;
	std::vector<UiFriendVM> friends;
	std::vector<UiFriendVM> game_friends;
	std::vector<UiClipVM> clips;
	std::vector<UiAchTileVM> sel_unl_icons;
	std::vector<UiAchTileVM> sel_lck_icons;
	std::vector<UiArmorSlotVM> armor_slots;
	std::vector<UiLobbyVM> lobbies;
	std::vector<UiActivityVM> activity;
	std::vector<UiChatVM> chats;
	std::vector<UiPartyVM> party;
	std::vector<UiThemeVM> themes;
	std::vector<UiBgVM> detected_bgs;
	std::vector<UiAchDetailVM> ach_list;
	std::vector<UiLeaderboardVM> leaderboard;
	std::vector<UiSeasonItemVM> season_items;
	std::vector<UiCommunityPostVM> community_posts;
	std::vector<UiWorkshopItemVM> workshop_items;

	/* Big Picture CSS-styled curved blade state + 240ms horizontal accordion slide */
	Rml::String spine_0_dec = "none";
	Rml::String spine_1_dec = "none";
	Rml::String spine_2_dec = "none";
	Rml::String spine_3_dec = "none";
	Rml::String spine_4_dec = "none";
	Rml::String spine_5_dec = "none";
	int blade_vis[6] = { 1, 0, 0, 0, 0, 0 };
	Rml::String blade_w[6] = { "900dp", "0dp", "0dp", "0dp", "0dp", "0dp" };
	Rml::String bp_inner_w = "900dp";
	bool bp_anim_active = false;
	int bp_anim_from = 0;
	int bp_anim_to = 0;
	int bp_last_tab = -1;
	Uint64 bp_anim_start_ms = 0;
	float bp_avail_dp = 900.0f;
};

FsRmlState g_rml;

static void PushCmd(int type, int int_arg = 0, const char* str_arg = "")
{
	fs_ui_command c;
	std::memset(&c, 0, sizeof(c));
	c.type = type;
	c.int_arg = int_arg;
	if (str_arg && str_arg[0])
		std::snprintf(c.str_arg, sizeof(c.str_arg), "%s", str_arg);
	g_rml.cmd_queue.push_back(c);
}

static Rml::Input::KeyIdentifier TranslateSDLKey(SDL_Keycode key)
{
	switch (key)
	{
	case SDLK_RETURN:
	case SDLK_KP_ENTER: return Rml::Input::KI_RETURN;
	case SDLK_ESCAPE: return Rml::Input::KI_ESCAPE;
	case SDLK_BACKSPACE: return Rml::Input::KI_BACK;
	case SDLK_DELETE: return Rml::Input::KI_DELETE;
	case SDLK_TAB: return Rml::Input::KI_TAB;
	case SDLK_LEFT: return Rml::Input::KI_LEFT;
	case SDLK_RIGHT: return Rml::Input::KI_RIGHT;
	case SDLK_UP: return Rml::Input::KI_UP;
	case SDLK_DOWN: return Rml::Input::KI_DOWN;
	case SDLK_SPACE: return Rml::Input::KI_SPACE;
	default: return Rml::Input::KI_UNKNOWN;
	}
}

static int TranslateModifiers(SDL_Keymod mod)
{
	int out = 0;
	if (mod & SDL_KMOD_CTRL) out |= Rml::Input::KM_CTRL;
	if (mod & SDL_KMOD_SHIFT) out |= Rml::Input::KM_SHIFT;
	if (mod & SDL_KMOD_ALT) out |= Rml::Input::KM_ALT;
	return out;
}

static void RegisterEventHandlers(Rml::DataModelConstructor& ctor)
{
	ctor.BindEventCallback("nav_tab", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_NAV_TAB, args[0].Get<int>());
	});
	ctor.BindEventCallback("select_game", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SELECT_GAME, args[0].Get<int>());
	});
	ctor.BindEventCallback("launch_game", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		int idx = args.empty() ? -1 : args[0].Get<int>();
		PushCmd(FS_UI_CMD_LAUNCH_GAME, idx);
	});
	ctor.BindEventCallback("set_variant", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_PLAY_VARIANT, args[0].Get<int>());
	});
	ctor.BindEventCallback("set_big_picture", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_MODE_BIG_PICTURE, args[0].Get<int>());
	});
	ctor.BindEventCallback("set_theme", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_THEME, 0, args[0].Get<Rml::String>().c_str());
	});
	ctor.BindEventCallback("cycle_theme", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_CYCLE_THEME);
	});
	ctor.BindEventCallback("toggle_live_menu", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_TOGGLE_LIVE_MENU);
	});
	ctor.BindEventCallback("toggle_auto_match", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_SET_AUTO_MATCH_THEME, g_rml.auto_match_game_theme ? 0 : 1);
	});
	ctor.BindEventCallback("set_bg_mode", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_BG_MODE, 0, args[0].Get<Rml::String>().c_str());
	});
	ctor.BindEventCallback("set_bg_path", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_BG_PATH, 0, args[0].Get<Rml::String>().c_str());
	});
	ctor.BindEventCallback("open_settings", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		int tab = args.empty() ? 0 : args[0].Get<int>();
		PushCmd(FS_UI_CMD_OPEN_SETTINGS, tab);
	});
	ctor.BindEventCallback("close_settings", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_CLOSE_SETTINGS);
	});
	ctor.BindEventCallback("open_service_record", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		int gi = args.empty() ? -1 : args[0].Get<int>();
		PushCmd(FS_UI_CMD_OPEN_SERVICE_RECORD, gi);
	});
	ctor.BindEventCallback("close_service_record", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_CLOSE_SERVICE_RECORD);
	});
	ctor.BindEventCallback("open_achievements", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OPEN_ACHIEVEMENTS);
	});
	ctor.BindEventCallback("close_achievements", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_CLOSE_ACHIEVEMENTS);
	});
	ctor.BindEventCallback("set_ach_filter", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_ACH_FILTER, args[0].Get<int>());
	});
	ctor.BindEventCallback("set_spartan_subtab", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_SPARTAN_SUBTAB, args[0].Get<int>());
	});
	ctor.BindEventCallback("set_season_cat", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_SEASON_CAT, args[0].Get<int>());
	});
	ctor.BindEventCallback("unlock_season_item", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		int item_id = args.size() >= 1 ? args[0].Get<int>() : 0;
		char kbuf[16];
		std::snprintf(kbuf, sizeof(kbuf), "%d", args.size() >= 2 ? args[1].Get<int>() : 0);
		PushCmd(FS_UI_CMD_UNLOCK_SEASON_ITEM, item_id, kbuf);
	});
	ctor.BindEventCallback("set_community_subtab", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_COMMUNITY_SUBTAB, args[0].Get<int>());
	});
	ctor.BindEventCallback("open_community_workshop", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_SET_COMMUNITY_SUBTAB, 1);
	});
	ctor.BindEventCallback("like_post", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_LIKE_POST, args[0].Get<int>());
	});
	ctor.BindEventCallback("open_workshop_item", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_OPEN_WORKSHOP_ITEM, args[0].Get<int>());
	});
	ctor.BindEventCallback("set_leaderboard_scope", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_LEADERBOARD_SCOPE, args[0].Get<int>());
	});
	ctor.BindEventCallback("set_lobby_filter", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_LOBBY_FILTER, args[0].Get<int>());
	});
	ctor.BindEventCallback("refresh_lobbies", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_REFRESH_LOBBIES);
	});
	ctor.BindEventCallback("invite_friend", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_INVITE_FRIEND, 0, args[0].Get<Rml::String>().c_str());
	});
	ctor.BindEventCallback("toggle_ui_sound", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_TOGGLE_UI_SOUND);
	});
	ctor.BindEventCallback("toggle_population_share", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_TOGGLE_POPULATION_SHARE);
	});
	ctor.BindEventCallback("set_presence", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_SET_PRESENCE, args[0].Get<int>());
	});
	ctor.BindEventCallback("overlay_tab", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_OVERLAY_TAB, args[0].Get<int>());
	});
	ctor.BindEventCallback("overlay_resume", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OVERLAY_RESUME);
	});
	ctor.BindEventCallback("overlay_return_hub", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OVERLAY_RETURN_HUB);
	});
	ctor.BindEventCallback("toggle_mute", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_VOICE_TOGGLE_MUTE);
	});
	ctor.BindEventCallback("toggle_deafen", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_VOICE_TOGGLE_DEAFEN);
	});
	ctor.BindEventCallback("copy_diagnostics", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_COPY_DIAGNOSTICS);
	});
	ctor.BindEventCallback("open_maps", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OPEN_MAPS);
	});
	ctor.BindEventCallback("open_theater", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OPEN_THEATER_PANEL);
	});
	ctor.BindEventCallback("open_theater_panel", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OPEN_THEATER_PANEL);
	});
	ctor.BindEventCallback("close_theater_panel", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_CLOSE_THEATER_PANEL);
	});
	ctor.BindEventCallback("preview_clip", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty())
			PushCmd(FS_UI_CMD_PREVIEW_CLIP, args.size() >= 2 ? args[1].Get<int>() : 0, args[0].Get<Rml::String>().c_str());
	});
	ctor.BindEventCallback("launch_theater_app", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_LAUNCH_THEATER_APP);
	});
	ctor.BindEventCallback("open_install_setup", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OPEN_INSTALL_SETUP);
	});
	ctor.BindEventCallback("install_game", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty())
			PushCmd(FS_UI_CMD_INSTALL_GAME, args[0].Get<int>());
	});
	ctor.BindEventCallback("rescan_game_assets", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_RESCAN_GAME_ASSETS);
	});
	ctor.BindEventCallback("set_cosmetic_opt", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty())
		{
			int delta = args.size() >= 2 ? args[1].Get<int>() : 1;
			PushCmd(FS_UI_CMD_SET_COSMETIC_OPT, delta, args[0].Get<Rml::String>().c_str());
		}
	});
	ctor.BindEventCallback("set_armor_game", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty())
			PushCmd(FS_UI_CMD_SET_ARMOR_GAME, args[0].Get<int>());
	});
	ctor.BindEventCallback("step_game_armor", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty())
		{
			int delta = args.size() >= 2 ? args[1].Get<int>() : 1;
			PushCmd(FS_UI_CMD_STEP_GAME_ARMOR, delta, args[0].Get<Rml::String>().c_str());
		}
	});
	ctor.BindEventCallback("link_game_files", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		int g = args.empty() ? -1 : args[0].Get<int>();
		PushCmd(FS_UI_CMD_LINK_GAME_FILES, g);
	});
	ctor.BindEventCallback("rotate_armor_model", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		int delta = args.empty() ? 0 : args[0].Get<int>();
		PushCmd(FS_UI_CMD_ROTATE_ARMOR_MODEL, delta);
	});
	ctor.BindEventCallback("open_add_game", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
		PushCmd(FS_UI_CMD_OPEN_ADD_GAME);
	});
	ctor.BindEventCallback("join_lobby", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_JOIN_LOBBY, 0, args[0].Get<Rml::String>().c_str());
	});
	ctor.BindEventCallback("join_friend", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
		if (!args.empty()) PushCmd(FS_UI_CMD_JOIN_FRIEND, 0, args[0].Get<Rml::String>().c_str());
	});
}

static bool RegisterDataModel()
{
	Rml::DataModelConstructor ctor = g_rml.ctx->CreateDataModel("faber");
	if (!ctor)
		return false;

	if (auto s = ctor.RegisterStruct<UiGameVM>())
	{
		s.RegisterMember("slug", &UiGameVM::slug);
		s.RegisterMember("title", &UiGameVM::title);
		s.RegisterMember("short_title", &UiGameVM::short_title);
		s.RegisterMember("hero_path", &UiGameVM::hero_path);
		s.RegisterMember("poster_path", &UiGameVM::poster_path);
		s.RegisterMember("poster_decorator", &UiGameVM::poster_decorator);
		s.RegisterMember("rank_title", &UiGameVM::rank_title);
		s.RegisterMember("rank_emblem", &UiGameVM::rank_emblem);
		s.RegisterMember("rank_primary", &UiGameVM::rank_primary);
		s.RegisterMember("rank_secondary", &UiGameVM::rank_secondary);
		s.RegisterMember("rank_next", &UiGameVM::rank_next);
		s.RegisterMember("rank_progress_pct", &UiGameVM::rank_progress_pct);
		s.RegisterMember("ach_summary", &UiGameVM::ach_summary);
		s.RegisterMember("ach_pct_label", &UiGameVM::ach_pct_label);
		s.RegisterMember("ach_pct_width", &UiGameVM::ach_pct_width);
		s.RegisterMember("latest_ach_title", &UiGameVM::latest_ach_title);
		s.RegisterMember("latest_ach_desc", &UiGameVM::latest_ach_desc);
		s.RegisterMember("last_played", &UiGameVM::last_played);
		s.RegisterMember("playtime", &UiGameVM::playtime);
		s.RegisterMember("kd_str", &UiGameVM::kd_str);
		s.RegisterMember("wins_str", &UiGameVM::wins_str);
		s.RegisterMember("lobbies_online", &UiGameVM::lobbies_online);
		s.RegisterMember("play_variant_a", &UiGameVM::play_variant_a);
		s.RegisterMember("play_variant_b", &UiGameVM::play_variant_b);
		s.RegisterMember("play_variant_c", &UiGameVM::play_variant_c);
		s.RegisterMember("play_variant_is_b", &UiGameVM::play_variant_is_b);
		s.RegisterMember("play_variant_idx", &UiGameVM::play_variant_idx);
		s.RegisterMember("has_variant_toggle", &UiGameVM::has_variant_toggle);
		s.RegisterMember("has_variant_c", &UiGameVM::has_variant_c);
		s.RegisterMember("has_rank", &UiGameVM::has_rank);
		s.RegisterMember("installed", &UiGameVM::installed);
		s.RegisterMember("install_status", &UiGameVM::install_status);
		s.RegisterMember("lobby_count", &UiGameVM::lobby_count);
		s.RegisterMember("unlocked_overflow", &UiGameVM::unlocked_overflow);
		s.RegisterMember("locked_overflow", &UiGameVM::locked_overflow);
	}
	if (auto s = ctor.RegisterStruct<UiClipVM>())
	{
		s.RegisterMember("title", &UiClipVM::title);
		s.RegisterMember("game_slug", &UiClipVM::game_slug);
		s.RegisterMember("map_name", &UiClipVM::map_name);
		s.RegisterMember("mode_name", &UiClipVM::mode_name);
		s.RegisterMember("duration_label", &UiClipVM::duration_label);
		s.RegisterMember("file_path", &UiClipVM::file_path);
	}
	if (auto s = ctor.RegisterStruct<UiAchTileVM>())
	{
		s.RegisterMember("icon_path", &UiAchTileVM::icon_path);
	}
	if (auto s = ctor.RegisterStruct<UiArmorSlotVM>())
	{
		s.RegisterMember("key", &UiArmorSlotVM::key);
		s.RegisterMember("label", &UiArmorSlotVM::label);
		s.RegisterMember("value", &UiArmorSlotVM::value);
	}
	if (auto s = ctor.RegisterStruct<UiRibbonVM>())
	{
		s.RegisterMember("game_id", &UiRibbonVM::game_id);
		s.RegisterMember("short_label", &UiRibbonVM::short_label);
		s.RegisterMember("rank_label", &UiRibbonVM::rank_label);
		s.RegisterMember("emblem_path", &UiRibbonVM::emblem_path);
	}
	if (auto s = ctor.RegisterStruct<UiFriendVM>())
	{
		s.RegisterMember("player_id", &UiFriendVM::player_id);
		s.RegisterMember("gamertag", &UiFriendVM::gamertag);
		s.RegisterMember("activity", &UiFriendVM::activity);
		s.RegisterMember("avatar_path", &UiFriendVM::avatar_path);
		s.RegisterMember("online", &UiFriendVM::online);
		s.RegisterMember("joinable", &UiFriendVM::joinable);
	}
	if (auto s = ctor.RegisterStruct<UiLobbyVM>())
	{
		s.RegisterMember("map_name", &UiLobbyVM::map_name);
		s.RegisterMember("mode_name", &UiLobbyVM::mode_name);
		s.RegisterMember("game_label", &UiLobbyVM::game_label);
		s.RegisterMember("host_name", &UiLobbyVM::host_name);
		s.RegisterMember("players_label", &UiLobbyVM::players_label);
		s.RegisterMember("ping_label", &UiLobbyVM::ping_label);
		s.RegisterMember("join_token", &UiLobbyVM::join_token);
	}
	if (auto s = ctor.RegisterStruct<UiAchDetailVM>())
	{
		s.RegisterMember("title", &UiAchDetailVM::title);
		s.RegisterMember("desc", &UiAchDetailVM::desc);
		s.RegisterMember("icon_path", &UiAchDetailVM::icon_path);
		s.RegisterMember("gs_label", &UiAchDetailVM::gs_label);
		s.RegisterMember("unlocked_label", &UiAchDetailVM::unlocked_label);
		s.RegisterMember("unlocked", &UiAchDetailVM::unlocked);
	}
	if (auto s = ctor.RegisterStruct<UiLeaderboardVM>())
	{
		s.RegisterMember("pos_label", &UiLeaderboardVM::pos_label);
		s.RegisterMember("gamertag", &UiLeaderboardVM::gamertag);
		s.RegisterMember("service_tag", &UiLeaderboardVM::service_tag);
		s.RegisterMember("rank_title", &UiLeaderboardVM::rank_title);
		s.RegisterMember("emblem_path", &UiLeaderboardVM::emblem_path);
		s.RegisterMember("metric_primary", &UiLeaderboardVM::metric_primary);
		s.RegisterMember("metric_secondary", &UiLeaderboardVM::metric_secondary);
		s.RegisterMember("is_self", &UiLeaderboardVM::is_self);
	}
	if (auto s = ctor.RegisterStruct<UiSeasonItemVM>())
	{
		s.RegisterMember("item_id", &UiSeasonItemVM::item_id);
		s.RegisterMember("kind", &UiSeasonItemVM::kind);
		s.RegisterMember("name", &UiSeasonItemVM::name);
		s.RegisterMember("category", &UiSeasonItemVM::category);
		s.RegisterMember("requirement", &UiSeasonItemVM::requirement);
		s.RegisterMember("cost_label", &UiSeasonItemVM::cost_label);
		s.RegisterMember("status_label", &UiSeasonItemVM::status_label);
		s.RegisterMember("unlocked", &UiSeasonItemVM::unlocked);
		s.RegisterMember("equipped", &UiSeasonItemVM::equipped);
	}
	if (auto s = ctor.RegisterStruct<UiCommunityPostVM>())
	{
		s.RegisterMember("post_id", &UiCommunityPostVM::post_id);
		s.RegisterMember("author", &UiCommunityPostVM::author);
		s.RegisterMember("game_label", &UiCommunityPostVM::game_label);
		s.RegisterMember("title", &UiCommunityPostVM::title);
		s.RegisterMember("caption", &UiCommunityPostVM::caption);
		s.RegisterMember("media_decorator", &UiCommunityPostVM::media_decorator);
		s.RegisterMember("likes_label", &UiCommunityPostVM::likes_label);
		s.RegisterMember("when_label", &UiCommunityPostVM::when_label);
		s.RegisterMember("liked", &UiCommunityPostVM::liked);
	}
	if (auto s = ctor.RegisterStruct<UiWorkshopItemVM>())
	{
		s.RegisterMember("item_id", &UiWorkshopItemVM::item_id);
		s.RegisterMember("title", &UiWorkshopItemVM::title);
		s.RegisterMember("author", &UiWorkshopItemVM::author);
		s.RegisterMember("game_label", &UiWorkshopItemVM::game_label);
		s.RegisterMember("category", &UiWorkshopItemVM::category);
		s.RegisterMember("summary", &UiWorkshopItemVM::summary);
		s.RegisterMember("status_label", &UiWorkshopItemVM::status_label);
		s.RegisterMember("installed", &UiWorkshopItemVM::installed);
	}
	if (auto s = ctor.RegisterStruct<UiActivityVM>())
	{
		s.RegisterMember("when_label", &UiActivityVM::when_label);
		s.RegisterMember("summary", &UiActivityVM::summary);
		s.RegisterMember("icon_path", &UiActivityVM::icon_path);
	}
	if (auto s = ctor.RegisterStruct<UiThemeVM>())
	{
		s.RegisterMember("slug", &UiThemeVM::slug);
		s.RegisterMember("label", &UiThemeVM::label);
	}
	if (auto s = ctor.RegisterStruct<UiBgVM>())
	{
		s.RegisterMember("id", &UiBgVM::id);
		s.RegisterMember("label", &UiBgVM::label);
		s.RegisterMember("path", &UiBgVM::path);
	}
	if (auto s = ctor.RegisterStruct<UiChatVM>())
	{
		s.RegisterMember("sender", &UiChatVM::sender);
		s.RegisterMember("body", &UiChatVM::body);
	}
	if (auto s = ctor.RegisterStruct<UiPartyVM>())
	{
		s.RegisterMember("gamertag", &UiPartyVM::gamertag);
		s.RegisterMember("status", &UiPartyVM::status);
		s.RegisterMember("avatar_path", &UiPartyVM::avatar_path);
		s.RegisterMember("muted", &UiPartyVM::muted);
	}

	ctor.RegisterArray<std::vector<UiGameVM>>();
	ctor.RegisterArray<std::vector<UiRibbonVM>>();
	ctor.RegisterArray<std::vector<UiFriendVM>>();
	ctor.RegisterArray<std::vector<UiClipVM>>();
	ctor.RegisterArray<std::vector<UiAchTileVM>>();
	ctor.RegisterArray<std::vector<UiArmorSlotVM>>();
	ctor.RegisterArray<std::vector<UiLobbyVM>>();
	ctor.RegisterArray<std::vector<UiActivityVM>>();
	ctor.RegisterArray<std::vector<UiChatVM>>();
	ctor.RegisterArray<std::vector<UiPartyVM>>();
	ctor.RegisterArray<std::vector<UiThemeVM>>();
	ctor.RegisterArray<std::vector<UiBgVM>>();
	ctor.RegisterArray<std::vector<UiAchDetailVM>>();
	ctor.RegisterArray<std::vector<UiLeaderboardVM>>();
	ctor.RegisterArray<std::vector<UiSeasonItemVM>>();
	ctor.RegisterArray<std::vector<UiCommunityPostVM>>();
	ctor.RegisterArray<std::vector<UiWorkshopItemVM>>();

	ctor.Bind("active_tab", &g_rml.active_tab);
	ctor.Bind("selected_game_idx", &g_rml.selected_game_idx);
	ctor.Bind("overlay_tab", &g_rml.overlay_tab);
	ctor.Bind("settings_open", &g_rml.settings_open);
	ctor.Bind("settings_tab", &g_rml.settings_tab);
	ctor.Bind("sr_modal_open", &g_rml.sr_modal_open);
	ctor.Bind("sr_modal_game_idx", &g_rml.sr_modal_game_idx);
	ctor.Bind("ach_modal_open", &g_rml.ach_modal_open);
	ctor.Bind("ach_filter", &g_rml.ach_filter);
	ctor.Bind("spartan_subtab", &g_rml.spartan_subtab);
	ctor.Bind("season_cat", &g_rml.season_cat);
	ctor.Bind("community_subtab", &g_rml.community_subtab);
	ctor.Bind("leaderboard_scope", &g_rml.leaderboard_scope);
	ctor.Bind("lobby_game_filter", &g_rml.lobby_game_filter);
	ctor.Bind("is_classic_theme", &g_rml.is_classic_theme);
	ctor.Bind("auto_match_game_theme", &g_rml.auto_match_game_theme);
	ctor.Bind("live_population_share", &g_rml.live_population_share);
	ctor.Bind("ui_sound_enabled", &g_rml.ui_sound_enabled);
	ctor.Bind("presence_mode", &g_rml.presence_mode);
	ctor.Bind("auto_match_label", &g_rml.auto_match_label);
	ctor.Bind("live_pop_label", &g_rml.live_pop_label);
	ctor.Bind("ui_sound_label", &g_rml.ui_sound_label);
	ctor.Bind("sr_modal_title", &g_rml.sr_modal_title);
	ctor.Bind("sr_modal_emblem", &g_rml.sr_modal_emblem);
	ctor.Bind("sr_modal_rank", &g_rml.sr_modal_rank);
	ctor.Bind("sr_modal_primary", &g_rml.sr_modal_primary);
	ctor.Bind("sr_modal_next", &g_rml.sr_modal_next);
	ctor.Bind("sr_modal_pct", &g_rml.sr_modal_pct);
	ctor.Bind("sr_modal_kd", &g_rml.sr_modal_kd);
	ctor.Bind("sr_modal_ach", &g_rml.sr_modal_ach);
	ctor.Bind("sr_modal_latest", &g_rml.sr_modal_latest);
	ctor.Bind("sr_modal_latest_desc", &g_rml.sr_modal_latest_desc);
	ctor.Bind("voice_connected", &g_rml.voice_connected);
	ctor.Bind("voice_muted", &g_rml.voice_muted);
	ctor.Bind("voice_deafened", &g_rml.voice_deafened);

	ctor.Bind("gamertag", &g_rml.gamertag);
	ctor.Bind("service_tag", &g_rml.service_tag);
	ctor.Bind("presence_text", &g_rml.presence_text);
	ctor.Bind("avatar_path", &g_rml.avatar_path);
	ctor.Bind("sr_label", &g_rml.sr_label);
	ctor.Bind("sr_title", &g_rml.sr_title);
	ctor.Bind("sr_xp_label", &g_rml.sr_xp_label);
	ctor.Bind("sr_xp_width", &g_rml.sr_xp_width);
	ctor.Bind("sr_crest_path", &g_rml.sr_crest_path);
	ctor.Bind("credits_label", &g_rml.credits_label);
	ctor.Bind("gamerscore_label", &g_rml.gamerscore_label);
	ctor.Bind("vidmasters_label", &g_rml.vidmasters_label);
	ctor.Bind("season_summary_label", &g_rml.season_summary_label);
	ctor.Bind("active_theme", &g_rml.active_theme);
	ctor.Bind("active_theme_label", &g_rml.active_theme_label);
	ctor.Bind("active_theme_icon", &g_rml.active_theme_icon);
	ctor.Bind("live_menu_available", &g_rml.live_menu_available);
	ctor.Bind("live_menu_active", &g_rml.live_menu_active);
	ctor.Bind("live_menu_icon", &g_rml.live_menu_icon);
	ctor.Bind("active_bg_path", &g_rml.active_bg_path);
	ctor.Bind("active_bg_decorator", &g_rml.active_bg_decorator);
	ctor.Bind("bg_mode", &g_rml.bg_mode);
	ctor.Bind("clock_str", &g_rml.clock_str);
	ctor.Bind("voice_status", &g_rml.voice_status);
	ctor.Bind("toast", &g_rml.toast);
	ctor.Bind("friends_online_label", &g_rml.friends_online_label);
	ctor.Bind("friends_playing_label", &g_rml.friends_playing_label);
	ctor.Bind("game_friends_empty_label", &g_rml.game_friends_empty_label);
	ctor.Bind("sel_installed", &g_rml.sel_installed);
	ctor.Bind("sel_install_status", &g_rml.sel_install_status);
	ctor.Bind("theater_modal_open", &g_rml.theater_modal_open);
	ctor.Bind("theater_preview_idx", &g_rml.theater_preview_idx);
	ctor.Bind("armor_preview_path", &g_rml.armor_preview_path);
	ctor.Bind("nameplate_path", &g_rml.nameplate_path);
	ctor.Bind("nameplate_decorator", &g_rml.nameplate_decorator);
	ctor.Bind("nameplate_label", &g_rml.nameplate_label);
	ctor.Bind("armor_game", &g_rml.armor_game);
	ctor.Bind("armor_game_installed", &g_rml.armor_game_installed);
	ctor.Bind("armor_game_files_linked", &g_rml.armor_game_files_linked);
	ctor.Bind("armor_model_state", &g_rml.armor_model_state);
	ctor.Bind("armor_model_status", &g_rml.armor_model_status);
	ctor.Bind("armor_game_title", &g_rml.armor_game_title);
	ctor.Bind("cos_fg_label", &g_rml.cos_fg_label);
	ctor.Bind("cos_bg_label", &g_rml.cos_bg_label);
	ctor.Bind("cos_sec_label", &g_rml.cos_sec_label);
	ctor.Bind("cos_c1_label", &g_rml.cos_c1_label);
	ctor.Bind("cos_c2_label", &g_rml.cos_c2_label);
	ctor.Bind("cos_c3_label", &g_rml.cos_c3_label);
	ctor.Bind("cos_species_label", &g_rml.cos_species_label);
	ctor.Bind("cos_preset_label", &g_rml.cos_preset_label);
	ctor.Bind("cos_armor_pri_label", &g_rml.cos_armor_pri_label);
	ctor.Bind("cos_armor_sec_label", &g_rml.cos_armor_sec_label);
	ctor.Bind("cos_armor_visor_label", &g_rml.cos_armor_visor_label);
	ctor.Bind("cos_visor_label", &g_rml.cos_visor_label);

	ctor.Bind("sel_slug", &g_rml.sel_slug);
	ctor.Bind("sel_title", &g_rml.sel_title);
	ctor.Bind("sel_hero", &g_rml.sel_hero);
	ctor.Bind("sel_hero_decorator", &g_rml.sel_hero_decorator);
	ctor.Bind("sel_poster_decorator", &g_rml.sel_poster_decorator);
	ctor.Bind("sel_rank_title", &g_rml.sel_rank_title);
	ctor.Bind("sel_rank_emblem", &g_rml.sel_rank_emblem);
	ctor.Bind("sel_rank_primary", &g_rml.sel_rank_primary);
	ctor.Bind("sel_rank_next", &g_rml.sel_rank_next);
	ctor.Bind("sel_rank_pct", &g_rml.sel_rank_pct);
	ctor.Bind("sel_ach_summary", &g_rml.sel_ach_summary);
	ctor.Bind("sel_ach_pct_label", &g_rml.sel_ach_pct_label);
	ctor.Bind("sel_ach_pct_width", &g_rml.sel_ach_pct_width);
	ctor.Bind("sel_ach_unlocked_count", &g_rml.sel_ach_unlocked_count);
	ctor.Bind("sel_ach_locked_count", &g_rml.sel_ach_locked_count);
	ctor.Bind("sel_ach_gs_label", &g_rml.sel_ach_gs_label);
	ctor.Bind("ov_game_title", &g_rml.ov_game_title);
	ctor.Bind("ov_game_has_rank", &g_rml.ov_game_has_rank);
	ctor.Bind("ov_game_rank_emblem", &g_rml.ov_game_rank_emblem);
	ctor.Bind("ov_game_rank_title", &g_rml.ov_game_rank_title);
	ctor.Bind("ov_game_rank_primary", &g_rml.ov_game_rank_primary);
	ctor.Bind("sel_latest_ach_title", &g_rml.sel_latest_ach_title);
	ctor.Bind("sel_latest_ach_desc", &g_rml.sel_latest_ach_desc);
	ctor.Bind("sel_last_played", &g_rml.sel_last_played);
	ctor.Bind("sel_playtime", &g_rml.sel_playtime);
	ctor.Bind("sel_lobbies_count", &g_rml.sel_lobbies_count);
	ctor.Bind("sel_lobbies_online", &g_rml.sel_lobbies_online);
	ctor.Bind("sel_variant_a", &g_rml.sel_variant_a);
	ctor.Bind("sel_variant_b", &g_rml.sel_variant_b);
	ctor.Bind("sel_variant_c", &g_rml.sel_variant_c);
	ctor.Bind("sel_variant_is_b", &g_rml.sel_variant_is_b);
	ctor.Bind("sel_variant_idx", &g_rml.sel_variant_idx);
	ctor.Bind("sel_has_variant", &g_rml.sel_has_variant);
	ctor.Bind("sel_has_variant_c", &g_rml.sel_has_variant_c);
	ctor.Bind("sel_has_rank", &g_rml.sel_has_rank);
	ctor.Bind("sel_unl_overflow", &g_rml.sel_unl_overflow);
	ctor.Bind("sel_lck_overflow", &g_rml.sel_lck_overflow);

	ctor.Bind("about_version", &g_rml.about_version);
	ctor.Bind("about_build", &g_rml.about_build);
	ctor.Bind("about_renderer", &g_rml.about_renderer);
	ctor.Bind("about_lite_status", &g_rml.about_lite_status);
	ctor.Bind("about_ui_engine", &g_rml.about_ui_engine);
	ctor.Bind("about_credits", &g_rml.about_credits);
	ctor.Bind("maps_dir_display", &g_rml.maps_dir_display);
	ctor.Bind("mcc_root_display", &g_rml.mcc_root_display);

	ctor.Bind("games", &g_rml.games);
	ctor.Bind("bp_games", &g_rml.bp_games);
	ctor.Bind("ribbon", &g_rml.ribbon);
	ctor.Bind("rank_games", &g_rml.rank_games);
	ctor.Bind("friends", &g_rml.friends);
	ctor.Bind("game_friends", &g_rml.game_friends);
	ctor.Bind("clips", &g_rml.clips);
	ctor.Bind("sel_unl_icons", &g_rml.sel_unl_icons);
	ctor.Bind("sel_lck_icons", &g_rml.sel_lck_icons);
	ctor.Bind("armor_slots", &g_rml.armor_slots);
	ctor.Bind("lobbies", &g_rml.lobbies);
	ctor.Bind("activity", &g_rml.activity);
	ctor.Bind("chats", &g_rml.chats);
	ctor.Bind("party", &g_rml.party);
	ctor.Bind("themes", &g_rml.themes);
	ctor.Bind("detected_bgs", &g_rml.detected_bgs);
	ctor.Bind("ach_list", &g_rml.ach_list);
	ctor.Bind("leaderboard", &g_rml.leaderboard);
	ctor.Bind("season_items", &g_rml.season_items);
	ctor.Bind("community_posts", &g_rml.community_posts);
	ctor.Bind("workshop_items", &g_rml.workshop_items);

	ctor.Bind("spine_0_dec", &g_rml.spine_0_dec);
	ctor.Bind("spine_1_dec", &g_rml.spine_1_dec);
	ctor.Bind("spine_2_dec", &g_rml.spine_2_dec);
	ctor.Bind("spine_3_dec", &g_rml.spine_3_dec);
	ctor.Bind("spine_4_dec", &g_rml.spine_4_dec);
	ctor.Bind("spine_5_dec", &g_rml.spine_5_dec);
	ctor.Bind("blade_vis_0", &g_rml.blade_vis[0]);
	ctor.Bind("blade_vis_1", &g_rml.blade_vis[1]);
	ctor.Bind("blade_vis_2", &g_rml.blade_vis[2]);
	ctor.Bind("blade_vis_3", &g_rml.blade_vis[3]);
	ctor.Bind("blade_vis_4", &g_rml.blade_vis[4]);
	ctor.Bind("blade_vis_5", &g_rml.blade_vis[5]);
	ctor.Bind("blade_w_0", &g_rml.blade_w[0]);
	ctor.Bind("blade_w_1", &g_rml.blade_w[1]);
	ctor.Bind("blade_w_2", &g_rml.blade_w[2]);
	ctor.Bind("blade_w_3", &g_rml.blade_w[3]);
	ctor.Bind("blade_w_4", &g_rml.blade_w[4]);
	ctor.Bind("blade_w_5", &g_rml.blade_w[5]);
	ctor.Bind("bp_inner_w", &g_rml.bp_inner_w);

	RegisterEventHandlers(ctor);
	g_rml.model = ctor.GetModelHandle();
	return static_cast<bool>(g_rml.model);
}

static void ReplaceAll(std::string& s, const std::string& from, const std::string& to)
{
	if (from.empty()) return;
	size_t pos = 0;
	while ((pos = s.find(from, pos)) != std::string::npos)
	{
		s.replace(pos, from.size(), to);
		pos += to.size();
	}
}

static void LoadDocumentForMode(int mode, const std::string& theme)
{
	if (!g_rml.ctx || !g_rml.files)
		return;
	const char* rml_file = "desktop.rml";
	if (mode == FS_RML_MODE_BIG_PICTURE)
		rml_file = "big_picture.rml";
	else if (mode == FS_RML_MODE_OVERLAY)
		rml_file = "ingame_drawer.rml";

	if (g_rml.doc)
	{
		g_rml.doc->Close();
		g_rml.doc = nullptr;
	}

	/* Read RML and rewrite theme.rcss href BEFORE parsing so RmlUi loads the exact active theme stylesheet immediately. */
	std::string rml_text;
	Rml::FileHandle fh = g_rml.files->Open(rml_file);
	if (fh)
	{
		g_rml.files->Seek(fh, 0, SEEK_END);
		size_t sz = g_rml.files->Tell(fh);
		g_rml.files->Seek(fh, 0, SEEK_SET);
		rml_text.resize(sz);
		if (sz > 0)
			g_rml.files->Read(&rml_text[0], sz, fh);
		g_rml.files->Close(fh);
	}
	if (!rml_text.empty())
	{
		std::string target_css = "themes/" + theme + "/theme.rcss";
		ReplaceAll(rml_text, "themes/classic_blades_dark/theme.rcss", target_css);
		ReplaceAll(rml_text, "themes/halo_ce/theme.rcss", target_css);
		g_rml.doc = g_rml.ctx->LoadDocumentFromMemory(rml_text, rml_file);
	}
	else
	{
		g_rml.doc = g_rml.ctx->LoadDocument(rml_file);
	}
	if (g_rml.doc)
	{
		g_rml.doc->SetClass("theme-" + theme, true);
		g_rml.doc->Show();
	}
	g_rml.current_mode = mode;
	g_rml.current_theme = theme;
}

static void ApplyThemeClass(const std::string& theme)
{
	if (!g_rml.doc || g_rml.current_theme == theme)
		return;
	/* Reload document cleanly so RmlUi re-evaluates theme.rcss immediately */
	LoadDocumentForMode(g_rml.current_mode, theme);
}

} // namespace

extern "C" {

int fs_rml_init(SDL_Window* win, SDL_Renderer* ren, const char* ui_root)
{
	if (g_rml.ready)
		return 1;
	if (!win || !ren || !ui_root || !ui_root[0])
		return 0;

	g_rml.window = win;
	g_rml.renderer = ren;
	g_rml.ui_root = ui_root;

	g_rml.sys = std::make_unique<FsRmlSystemSDL3>();
	g_rml.ren = std::make_unique<FsRmlRenderSDL3>(ren);
	g_rml.font = std::make_unique<FsRmlFontStb>();
	g_rml.files = std::make_unique<FsRmlFileInterface>(ui_root);

	Rml::SetSystemInterface(g_rml.sys.get());
	Rml::SetRenderInterface(g_rml.ren.get());
	Rml::SetFontEngineInterface(g_rml.font.get());
	Rml::SetFileInterface(g_rml.files.get());

	if (!Rml::Initialise())
		return 0;

	/* Load bundled fonts with graceful fallback to Windows Segoe UI */
	const std::string f_root = g_rml.ui_root + "/../fonts/";
	bool any_font = false;
	any_font |= g_rml.font->LoadFontFaceAliased(f_root + "Overpass-750.ttf", "FaberSans", Rml::Style::FontWeight::Normal, true);
	any_font |= g_rml.font->LoadFontFaceAliased(f_root + "Overpass-900.ttf", "FaberSans", Rml::Style::FontWeight::Bold, false);
	any_font |= g_rml.font->LoadFontFaceAliased(f_root + "OpenCE-Regular.ttf", "FaberDisplay", Rml::Style::FontWeight::Normal, false);
	if (!any_font)
	{
		any_font |= g_rml.font->LoadFontFaceAliased("C:/Windows/Fonts/segoeui.ttf", "FaberSans", Rml::Style::FontWeight::Normal, true);
		any_font |= g_rml.font->LoadFontFaceAliased("C:/Windows/Fonts/segoeuib.ttf", "FaberSans", Rml::Style::FontWeight::Bold, false);
	}
	else
	{
		g_rml.font->LoadFontFaceAliased("C:/Windows/Fonts/segoeui.ttf", "FaberSans", Rml::Style::FontWeight::Normal, true);
	}

	g_rml.ctx = Rml::CreateContext("main", Rml::Vector2i(1280, 720));
	if (!g_rml.ctx)
	{
		Rml::Shutdown();
		return 0;
	}
	if (!RegisterDataModel())
	{
		Rml::RemoveContext("main");
		g_rml.ctx = nullptr;
		Rml::Shutdown();
		return 0;
	}

	g_rml.ready = true;
	g_rml.current_mode = -1;
	return 1;
}

void fs_rml_shutdown(void)
{
	if (!g_rml.ready)
		return;
	if (g_rml.doc)
	{
		g_rml.doc->Close();
		g_rml.doc = nullptr;
	}
	if (g_rml.ctx)
	{
		Rml::RemoveContext("main");
		g_rml.ctx = nullptr;
	}
	Rml::Shutdown();
	g_rml.files.reset();
	g_rml.font.reset();
	g_rml.ren.reset();
	g_rml.sys.reset();
	g_rml.ready = false;
}

int fs_rml_is_ready(void)
{
	return g_rml.ready ? 1 : 0;
}

void fs_rml_set_mode(int mode)
{
	if (!g_rml.ready)
		return;
	if (mode != g_rml.current_mode)
		LoadDocumentForMode(mode, g_rml.current_theme);
}

void fs_rml_set_theme(const char* theme_slug)
{
	if (!g_rml.ready || !theme_slug || !theme_slug[0])
		return;
	ApplyThemeClass(theme_slug);
}

void fs_rml_set_dump_override(const char* view_name, const char* theme_slug)
{
	g_rml.override_view = view_name ? view_name : "";
	g_rml.override_theme = theme_slug ? theme_slug : "";
}

void fs_rml_set_clear_bg(int clear_bg)
{
	g_rml.clear_bg = clear_bg ? 1 : 0;
}

static uint64_t HashBytes(uint64_t h, const void* data, size_t len)
{
	const unsigned char* p = static_cast<const unsigned char*>(data);
	for (size_t i = 0; i < len; i++)
	{
		h ^= static_cast<uint64_t>(p[i]);
		h *= 1099511628211ULL;
	}
	return h;
}

static int ConvertSdlMouseButton(Uint8 btn)
{
	switch (btn)
	{
	case SDL_BUTTON_LEFT: return 0;
	case SDL_BUTTON_RIGHT: return 1;
	case SDL_BUTTON_MIDDLE: return 2;
	default: return static_cast<int>(btn) - 1;
	}
}

void fs_rml_sync_state(const struct fs_ui_snapshot* snap)
{
	if (!g_rml.ready || !snap)
		return;

	char buf[256];
	int target_mode = snap->view_mode;
	std::string target_theme = snap->active_theme[0] ? snap->active_theme : "classic_blades_dark";

	if (!g_rml.override_theme.empty())
		target_theme = g_rml.override_theme;
	if (!g_rml.override_view.empty())
	{
		if (g_rml.override_view == "big_picture") target_mode = FS_RML_MODE_BIG_PICTURE;
		else if (g_rml.override_view == "overlay") target_mode = FS_RML_MODE_OVERLAY;
		else target_mode = FS_RML_MODE_DESKTOP;
	}

	/* Avoid rebuilding data-for DOM vectors every frame when snapshot state is unchanged (prevents dropped clicks!) */
	uint64_t snap_hash = 14695981039346656037ULL;
	snap_hash = HashBytes(snap_hash, snap, sizeof(*snap));
	snap_hash = HashBytes(snap_hash, &target_mode, sizeof(target_mode));
	snap_hash = HashBytes(snap_hash, target_theme.data(), target_theme.size());
	snap_hash = HashBytes(snap_hash, g_rml.override_view.data(), g_rml.override_view.size());
	if (g_rml.has_snap_hash && snap_hash == g_rml.last_snap_hash &&
		target_mode == g_rml.current_mode && target_theme == g_rml.current_theme && g_rml.doc)
		return;
	g_rml.has_snap_hash = true;
	g_rml.last_snap_hash = snap_hash;

	g_rml.view_mode = target_mode;
	if (g_rml.override_view == "spartan" || g_rml.override_view == "spartan_armory" ||
		g_rml.override_view == "spartan_emblem" || g_rml.override_view == "spartan_armor")
		g_rml.active_tab = FS_UI_TAB_SPARTAN;
	else if (g_rml.override_view == "leaderboard")
		g_rml.active_tab = FS_UI_TAB_LEADERBOARD;
	else if (g_rml.override_view == "community" || g_rml.override_view == "workshop")
		g_rml.active_tab = FS_UI_TAB_COMMUNITY;
	else if (g_rml.override_view == "fireteam")
		g_rml.active_tab = FS_UI_TAB_FIRETEAM;
	else if (g_rml.override_view == "lobbies")
		g_rml.active_tab = FS_UI_TAB_LOBBIES;
	else if (g_rml.override_view == "achievements")
		g_rml.active_tab = FS_UI_TAB_PLAY;
	else
		g_rml.active_tab = snap->active_tab;

	g_rml.selected_game_idx = snap->selected_game_idx;
	g_rml.overlay_tab = snap->overlay_tab;
	g_rml.settings_open = (g_rml.override_view == "settings_about") ? 1 : snap->settings_open;
	g_rml.settings_tab = (g_rml.override_view == "settings_about") ? 4 : snap->settings_tab;
	g_rml.ach_modal_open = (g_rml.override_view == "achievements") ? 1 : snap->ach_modal_open;
	g_rml.ach_filter = snap->ach_filter;
	g_rml.spartan_subtab = (g_rml.override_view == "spartan_armory") ? 1
		: (g_rml.override_view == "spartan_emblem") ? 2
		: (g_rml.override_view == "spartan_armor") ? 3
		: snap->spartan_subtab;
	g_rml.theater_modal_open = snap->theater_modal_open;
	g_rml.theater_preview_idx = snap->theater_preview_idx;
	g_rml.armor_preview_path = snap->armor_preview_path;
	g_rml.nameplate_path = snap->nameplate_path;
	g_rml.nameplate_label = snap->nameplate_label;
	if (snap->nameplate_path[0])
		g_rml.nameplate_decorator = std::string("image(") + snap->nameplate_path + " cover center center)";
	else
		g_rml.nameplate_decorator = "none";
	g_rml.armor_game = snap->armor_game;
	g_rml.armor_game_installed = snap->armor_game_installed;
	g_rml.armor_game_files_linked = snap->armor_game_files_linked;
	g_rml.armor_model_state = snap->armor_model_state;
	g_rml.armor_model_status = snap->armor_model_status;
	g_rml.armor_game_title = snap->armor_game_title;
	g_rml.armor_slots.clear();
	for (int i = 0; i < snap->armor_slot_count && i < FS_UI_MAX_ARMOR_SLOTS; i++)
		g_rml.armor_slots.push_back({snap->armor_slots[i].key, snap->armor_slots[i].label, snap->armor_slots[i].value});
	g_rml.cos_fg_label = snap->cos_fg_label;
	g_rml.cos_bg_label = snap->cos_bg_label;
	g_rml.cos_sec_label = snap->cos_sec ? "On" : "Off";
	g_rml.cos_c1_label = snap->cos_c1_label;
	g_rml.cos_c2_label = snap->cos_c2_label;
	g_rml.cos_c3_label = snap->cos_c3_label;
	g_rml.cos_species_label = snap->cos_armor_species ? "Elite" : "Spartan";
	g_rml.cos_preset_label = snap->cos_preset_label;
	g_rml.cos_armor_pri_label = snap->cos_armor_pri_label;
	g_rml.cos_armor_sec_label = snap->cos_armor_sec_label;
	g_rml.cos_armor_visor_label = snap->cos_armor_visor_label;
	g_rml.cos_visor_label = snap->cos_visor_label;
	g_rml.season_cat = snap->season_cat;
	g_rml.community_subtab = (g_rml.override_view == "workshop") ? 1 : snap->community_subtab;
	g_rml.leaderboard_scope = snap->leaderboard_scope;
	g_rml.lobby_game_filter = snap->lobby_game_filter;
	g_rml.is_classic_theme = (target_theme == "classic_blades_dark" || target_theme == "classic_blades_light") ? 1 : 0;
	g_rml.auto_match_game_theme = snap->auto_match_game_theme;
	g_rml.auto_match_label = snap->auto_match_game_theme ? "Auto-Match Game Theme: ON" : "Auto-Match Game Theme: OFF";
	g_rml.live_population_share = snap->live_population_share;
	g_rml.live_pop_label = snap->live_population_share ? "Region Sharing: ON (~2 deg)" : "Region Sharing: OFF (View Only)";
	g_rml.ui_sound_enabled = snap->ui_sound_enabled;
	g_rml.ui_sound_label = snap->ui_sound_enabled ? "UI Sounds: ON" : "UI Sounds: OFF";
	g_rml.presence_mode = snap->presence_mode;
	g_rml.voice_connected = snap->voice_connected;
	g_rml.voice_muted = snap->voice_muted;
	g_rml.voice_deafened = snap->voice_deafened;

	g_rml.gamertag = snap->gamertag;
	g_rml.service_tag = std::string("[") + snap->service_tag + "]";
	g_rml.presence_text = snap->presence_text;
	g_rml.avatar_path = snap->avatar_path;
	std::snprintf(buf, sizeof(buf), "SR %d", snap->unified_sr);
	g_rml.sr_label = buf;
	g_rml.sr_title = snap->unified_sr_title;
	std::snprintf(buf, sizeof(buf), "%d / %d XP to SR %d", snap->unified_xp, snap->unified_xp_next, snap->unified_sr + 1);
	g_rml.sr_xp_label = buf;
	std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(snap->unified_xp_pct * 100.0f));
	g_rml.sr_xp_width = buf;
	std::snprintf(buf, sizeof(buf), "%d CREDITS", snap->credits);
	g_rml.credits_label = buf;
	std::snprintf(buf, sizeof(buf), "%d G", snap->combined_gamerscore);
	g_rml.gamerscore_label = buf;
	std::snprintf(buf, sizeof(buf), "%d / 7 Vidmasters", snap->vidmasters_done);
	g_rml.vidmasters_label = buf;
	std::snprintf(buf, sizeof(buf), "%d Armory Unlocks", snap->season_unlocked_total);
	g_rml.season_summary_label = buf;
	g_rml.active_theme = target_theme;
	g_rml.active_theme_label = std::string("Theme: ") + fs_ui_theme_display_label(target_theme.c_str());
	if (!g_rml.override_theme.empty() || !snap->active_theme_icon[0])
		g_rml.active_theme_icon = std::string("assets/icons/themes/") + target_theme + ".png";
	else
		g_rml.active_theme_icon = snap->active_theme_icon;
	g_rml.live_menu_available = snap->live_menu_available;
	g_rml.live_menu_active = snap->live_menu_active;
	g_rml.live_menu_icon = snap->live_menu_icon[0] ? snap->live_menu_icon : "assets/icons/menu_play_off.png";
	g_rml.bg_mode = snap->bg_mode;
	if (!g_rml.override_theme.empty())
		g_rml.active_bg_path = "themes/" + target_theme + "/backdrop.png";
	else
		g_rml.active_bg_path = snap->active_bg_path;
	if (snap->live_menu_active)
		g_rml.active_bg_decorator = "none";
	else
		g_rml.active_bg_decorator = "image(" + g_rml.active_bg_path + " cover center center)";
	g_rml.clock_str = snap->clock_str;
	g_rml.voice_status = snap->voice_status;
	g_rml.toast = snap->toast;
	std::snprintf(buf, sizeof(buf), "%d Online", snap->friends_online_count);
	g_rml.friends_online_label = buf;
	std::snprintf(buf, sizeof(buf), "%d friends with this game", snap->game_friend_count);
	g_rml.friends_playing_label = buf;

	g_rml.games.clear();
	g_rml.bp_games.clear();
	g_rml.rank_games.clear();
	for (int i = 0; i < snap->game_count && i < FS_UI_MAX_GAMES; i++)
	{
		const fs_ui_game_entry& g = snap->games[i];
		UiGameVM vm;
		vm.slug = g.slug;
		vm.title = g.title;
		vm.short_title = g.short_title;
		vm.hero_path = g.hero_path;
		vm.poster_path = g.poster_path;
		vm.poster_decorator = std::string("image(") + g.poster_path + " cover center center)";
		vm.rank_title = g.rank.rank_title;
		vm.rank_emblem = g.rank.emblem_path;
		vm.rank_primary = g.rank.primary_stat;
		vm.rank_secondary = g.rank.secondary_stat;
		vm.rank_next = g.rank.next_rank_title;
		std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(g.rank.progress * 100.0f));
		vm.rank_progress_pct = buf;
		int tot = g.rank.ach_total > 0 ? g.rank.ach_total : 1;
		int pct_i = static_cast<int>((static_cast<float>(g.rank.ach_unlocked) * 1000.0f) / static_cast<float>(tot));
		std::snprintf(buf, sizeof(buf), "%d/%d", g.rank.ach_unlocked, g.rank.ach_total);
		vm.ach_summary = buf;
		std::snprintf(buf, sizeof(buf), "%d.%d%%", pct_i / 10, pct_i % 10);
		vm.ach_pct_label = buf;
		std::snprintf(buf, sizeof(buf), "%d%%", pct_i / 10);
		vm.ach_pct_width = buf;
		vm.latest_ach_title = g.latest_ach_title;
		vm.latest_ach_desc = g.latest_ach_desc;
		vm.last_played = g.rank.last_played[0] ? g.rank.last_played : "Recently";
		std::snprintf(buf, sizeof(buf), "%.1f hrs", g.rank.playtime_hours);
		vm.playtime = buf;
		std::snprintf(buf, sizeof(buf), "%.2f K/D • %d Wins • %d/%d Ach.",
			g.rank.kd_ratio, g.rank.wins, g.rank.ach_unlocked, g.rank.ach_total);
		vm.kd_str = buf;
		std::snprintf(buf, sizeof(buf), "%d Lobbies • %d Online", g.lobby_count, g.online_count);
		vm.lobbies_online = buf;
		vm.play_variant_a = g.play_variant_a;
		vm.play_variant_b = g.play_variant_b;
		vm.play_variant_c = g.play_variant_c;
		vm.play_variant_is_b = g.play_variant_is_b;
		vm.play_variant_idx = g.play_variant_idx;
		vm.has_variant_toggle = g.has_variant_toggle;
		vm.has_variant_c = g.has_variant_c;
		vm.has_rank = g.has_rank;
		vm.installed = g.installed;
		vm.install_status = g.install_status;
		vm.lobby_count = g.lobby_count;
		vm.unlocked_overflow = g.unlocked_overflow;
		vm.locked_overflow = g.locked_overflow;
		g_rml.games.push_back(vm);
		if (i < 7)
			g_rml.bp_games.push_back(vm);
		if (g.has_rank)
			g_rml.rank_games.push_back(vm);
	}

	/* All themes now use crisp CSS-styled blade spines (zero stretched PNGs!). */
	g_rml.spine_0_dec = "none";
	g_rml.spine_1_dec = "none";
	g_rml.spine_2_dec = "none";
	g_rml.spine_3_dec = "none";
	g_rml.spine_4_dec = "none";
	g_rml.spine_5_dec = "none";

	/* Update Big Picture accordion blade widths & trigger 240ms slide when tab changes */
	{
		float dp_w = (g_rml.last_w > 0 && g_rml.last_dp_ratio > 0.1f)
			? (static_cast<float>(g_rml.last_w) / g_rml.last_dp_ratio) : 1280.0f;
		float avail = std::max(460.0f, dp_w - 32.0f - (6.0f * 58.0f));
		g_rml.bp_avail_dp = avail;
		char wbuf[32];
		std::snprintf(wbuf, sizeof(wbuf), "%ddp", static_cast<int>(avail));
		g_rml.bp_inner_w = wbuf;
		int cur_tab = g_rml.active_tab;
		if (cur_tab < 0) cur_tab = 0;
		if (cur_tab > 5) cur_tab = 5;
		if (target_mode == FS_RML_MODE_BIG_PICTURE && g_rml.override_view.empty() &&
			g_rml.bp_last_tab >= 0 && g_rml.bp_last_tab != cur_tab)
		{
			g_rml.bp_anim_active = true;
			g_rml.bp_anim_from = g_rml.bp_last_tab;
			g_rml.bp_anim_to = cur_tab;
			g_rml.bp_anim_start_ms = SDL_GetTicks();
			for (int b = 0; b < 6; b++)
			{
				g_rml.blade_vis[b] = (b == g_rml.bp_anim_from || b == g_rml.bp_anim_to) ? 1 : 0;
				g_rml.blade_w[b] = (b == g_rml.bp_anim_from) ? wbuf : "0dp";
			}
		}
		else if (!g_rml.bp_anim_active)
		{
			for (int b = 0; b < 6; b++)
			{
				g_rml.blade_vis[b] = (b == cur_tab) ? 1 : 0;
				g_rml.blade_w[b] = (b == cur_tab) ? wbuf : "0dp";
			}
		}
		g_rml.bp_last_tab = cur_tab;
	}

	if (snap->selected_game_idx >= 0 && snap->selected_game_idx < snap->game_count)
	{
		const fs_ui_game_entry& sg = snap->games[snap->selected_game_idx];
		g_rml.sel_slug = sg.slug;
		g_rml.sel_title = sg.title;
		g_rml.sel_hero = sg.hero_path;
		g_rml.sel_hero_decorator = std::string("image(") + sg.hero_path + " cover center center)";
		g_rml.sel_poster_decorator = std::string("image(") + sg.poster_path + " cover center center)";
		g_rml.sel_rank_title = sg.rank.rank_title;
		g_rml.sel_rank_emblem = sg.rank.emblem_path;
		g_rml.sel_rank_primary = sg.rank.primary_stat;
		g_rml.sel_rank_next = sg.rank.next_rank_title;
		std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(sg.rank.progress * 100.0f));
		g_rml.sel_rank_pct = buf;
		int tot = sg.rank.ach_total > 0 ? sg.rank.ach_total : 1;
		int pct_i = static_cast<int>((static_cast<float>(sg.rank.ach_unlocked) * 1000.0f) / static_cast<float>(tot));
		std::snprintf(buf, sizeof(buf), "%d/%d", sg.rank.ach_unlocked, sg.rank.ach_total);
		g_rml.sel_ach_summary = buf;
		std::snprintf(buf, sizeof(buf), "%d.%d%%", pct_i / 10, pct_i % 10);
		g_rml.sel_ach_pct_label = buf;
		std::snprintf(buf, sizeof(buf), "%d%%", pct_i / 10);
		g_rml.sel_ach_pct_width = buf;
		std::snprintf(buf, sizeof(buf), "%d", snap->selected_ach_unlocked_count);
		g_rml.sel_ach_unlocked_count = buf;
		std::snprintf(buf, sizeof(buf), "%d", snap->selected_ach_locked_count);
		g_rml.sel_ach_locked_count = buf;
		std::snprintf(buf, sizeof(buf), "%d G", snap->selected_ach_gs);
		g_rml.sel_ach_gs_label = buf;
		g_rml.sel_latest_ach_title = sg.latest_ach_title;
		g_rml.sel_latest_ach_desc = sg.latest_ach_desc;
		g_rml.sel_last_played = sg.rank.last_played[0] ? sg.rank.last_played : "Recently";
		std::snprintf(buf, sizeof(buf), "%.1f hrs", sg.rank.playtime_hours);
		g_rml.sel_playtime = buf;
		std::snprintf(buf, sizeof(buf), "%d", sg.lobby_count);
		g_rml.sel_lobbies_count = buf;
		std::snprintf(buf, sizeof(buf), "%d Lobbies • %d Online", sg.lobby_count, sg.online_count);
		g_rml.sel_lobbies_online = buf;
		g_rml.sel_variant_a = sg.play_variant_a;
		g_rml.sel_variant_b = sg.play_variant_b;
		g_rml.sel_variant_c = sg.play_variant_c;
		g_rml.sel_variant_is_b = sg.play_variant_is_b;
		g_rml.sel_variant_idx = sg.play_variant_idx;
		g_rml.sel_has_variant = sg.has_variant_toggle;
		g_rml.sel_has_variant_c = sg.has_variant_c;
		g_rml.sel_has_rank = sg.has_rank;
		g_rml.sel_installed = sg.installed;
		g_rml.sel_install_status = sg.install_status;
		g_rml.game_friends_empty_label = std::string("None of your friends have ") + sg.title + " installed yet.";
		g_rml.sel_unl_icons.clear();
		for (int k = 0; k < 5 && k < sg.unlocked_icon_count; k++)
			g_rml.sel_unl_icons.push_back({sg.unlocked_icons[k].icon_path});
		g_rml.sel_lck_icons.clear();
		for (int k = 0; k < 5 && k < sg.locked_icon_count; k++)
			g_rml.sel_lck_icons.push_back({sg.locked_icons[k].icon_path});
		std::snprintf(buf, sizeof(buf), "+%d", sg.unlocked_overflow);
		g_rml.sel_unl_overflow = buf;
		std::snprintf(buf, sizeof(buf), "+%d", sg.locked_overflow);
		g_rml.sel_lck_overflow = buf;
	}

	g_rml.ribbon.clear();
	for (int i = 0; i < FS_UI_MAX_RIBBON; i++)
	{
		UiRibbonVM r;
		r.game_id = snap->legacy_ribbon[i].game_id;
		r.short_label = snap->legacy_ribbon[i].short_label;
		r.rank_label = snap->legacy_ribbon[i].rank_label;
		r.emblem_path = snap->legacy_ribbon[i].emblem_path;
		g_rml.ribbon.push_back(r);
	}

	g_rml.friends.clear();
	for (int i = 0; i < snap->friend_count && i < 6; i++)
	{
		UiFriendVM f;
		f.player_id = snap->friends[i].player_id;
		f.gamertag = snap->friends[i].gamertag;
		f.activity = snap->friends[i].activity;
		f.avatar_path = snap->friends[i].avatar_path;
		f.online = snap->friends[i].online;
		f.joinable = snap->friends[i].joinable;
		g_rml.friends.push_back(f);
	}

	g_rml.game_friends.clear();
	for (int i = 0; i < snap->game_friend_count && i < 6; i++)
	{
		UiFriendVM f;
		f.player_id = snap->game_friends[i].player_id;
		f.gamertag = snap->game_friends[i].gamertag;
		f.activity = snap->game_friends[i].activity;
		f.avatar_path = snap->game_friends[i].avatar_path;
		f.online = snap->game_friends[i].online;
		f.joinable = snap->game_friends[i].joinable;
		g_rml.game_friends.push_back(f);
	}

	g_rml.clips.clear();
	for (int i = 0; i < snap->clip_count && i < FS_UI_MAX_CLIPS; i++)
	{
		UiClipVM c;
		c.title = snap->clips[i].title;
		c.game_slug = snap->clips[i].game_slug;
		c.map_name = snap->clips[i].map_name;
		c.mode_name = snap->clips[i].mode_name;
		c.duration_label = snap->clips[i].duration_label;
		c.file_path = snap->clips[i].file_path;
		g_rml.clips.push_back(c);
	}

	/* Overlay running-game rank scope (Total SR + THIS game's rank only!) */
	{
		int ogi = snap->overlay_game_idx;
		if (ogi < 0 || ogi >= snap->game_count)
			ogi = snap->selected_game_idx;
		if (ogi >= 0 && ogi < snap->game_count)
		{
			const fs_ui_game_entry& og = snap->games[ogi];
			g_rml.ov_game_title = og.title;
			g_rml.ov_game_has_rank = og.has_rank;
			g_rml.ov_game_rank_emblem = og.rank.emblem_path;
			g_rml.ov_game_rank_title = og.rank.rank_title;
			g_rml.ov_game_rank_primary = og.rank.primary_stat;
		}
	}

	g_rml.lobbies.clear();
	int max_lobbies = (target_mode == FS_RML_MODE_DESKTOP && g_rml.active_tab == FS_UI_TAB_PLAY) ? 2 : 8;
	for (int i = 0; i < snap->lobby_count && i < max_lobbies; i++)
	{
		UiLobbyVM l;
		l.map_name = snap->lobbies[i].map_name;
		l.mode_name = snap->lobbies[i].mode_name;
		l.game_label = snap->lobbies[i].game_slug;
		l.host_name = snap->lobbies[i].host_name;
		std::snprintf(buf, sizeof(buf), "%d/%d", snap->lobbies[i].players_cur, snap->lobbies[i].players_max);
		l.players_label = buf;
		std::snprintf(buf, sizeof(buf), "%d ms", snap->lobbies[i].ping_ms > 0 ? snap->lobbies[i].ping_ms : 32);
		l.ping_label = buf;
		l.join_token = snap->lobbies[i].join_token;
		g_rml.lobbies.push_back(l);
	}

	/* Per-game Achievements modal list (filtered by All / Unlocked / Locked) */
	g_rml.ach_list.clear();
	for (int i = 0; i < snap->selected_ach_count && i < FS_UI_MAX_GAME_ACHS; i++)
	{
		const fs_ui_ach_detail& ad = snap->selected_achs[i];
		if (g_rml.ach_filter == 1 && !ad.unlocked) continue;
		if (g_rml.ach_filter == 2 && ad.unlocked) continue;
		UiAchDetailVM av;
		av.title = ad.title;
		av.desc = ad.desc;
		av.icon_path = ad.icon_path;
		std::snprintf(buf, sizeof(buf), "%d G", ad.gamerscore);
		av.gs_label = buf;
		av.unlocked_label = ad.unlocked_label;
		av.unlocked = ad.unlocked;
		g_rml.ach_list.push_back(av);
	}

	/* Dedicated Leaderboard rows */
	g_rml.leaderboard.clear();
	for (int i = 0; i < snap->leaderboard_count && i < FS_UI_MAX_LEADERBOARD; i++)
	{
		const fs_ui_leaderboard_row& lr = snap->leaderboard[i];
		UiLeaderboardVM lv;
		std::snprintf(buf, sizeof(buf), "#%d", lr.rank_pos);
		lv.pos_label = buf;
		lv.gamertag = lr.gamertag;
		lv.service_tag = lr.service_tag;
		lv.rank_title = lr.rank_title;
		lv.emblem_path = lr.emblem_path;
		lv.metric_primary = lr.metric_primary;
		lv.metric_secondary = lr.metric_secondary;
		lv.is_self = lr.is_self;
		g_rml.leaderboard.push_back(lv);
	}

	/* Dedicated Spartan Season & Armory Unlocks */
	g_rml.season_items.clear();
	for (int i = 0; i < snap->season_item_count && i < FS_UI_MAX_SEASON_ITEMS; i++)
	{
		const fs_ui_season_item& si = snap->season_items[i];
		UiSeasonItemVM sv;
		sv.item_id = si.item_id;
		sv.kind = si.kind;
		sv.name = si.name;
		sv.category = si.category;
		sv.requirement = si.requirement;
		std::snprintf(buf, sizeof(buf), "%d CR", si.cost);
		sv.cost_label = buf;
		sv.status_label = si.equipped ? "EQUIPPED" : (si.unlocked ? "UNLOCKED" : "LOCKED");
		sv.unlocked = si.unlocked;
		sv.equipped = si.equipped;
		g_rml.season_items.push_back(sv);
	}

	/* Community Feed posts */
	g_rml.community_posts.clear();
	for (int i = 0; i < snap->community_post_count && i < FS_UI_MAX_COMMUNITY_POSTS; i++)
	{
		const fs_ui_community_post& cp = snap->community_posts[i];
		UiCommunityPostVM cv;
		cv.post_id = cp.post_id;
		cv.author = cp.author;
		cv.game_label = cp.game_label;
		cv.title = cp.title;
		cv.caption = cp.caption;
		cv.media_decorator = std::string("image(") + cp.media_path + " cover center center)";
		std::snprintf(buf, sizeof(buf), "%s %d", cp.liked ? "Liked" : "Like", cp.likes);
		cv.likes_label = buf;
		cv.when_label = cp.when_label;
		cv.liked = cp.liked;
		g_rml.community_posts.push_back(cv);
	}

	/* Community Workshop items */
	g_rml.workshop_items.clear();
	for (int i = 0; i < snap->workshop_item_count && i < FS_UI_MAX_WORKSHOP_ITEMS; i++)
	{
		const fs_ui_workshop_item& wi = snap->workshop_items[i];
		UiWorkshopItemVM wv;
		wv.item_id = wi.item_id;
		wv.title = wi.title;
		wv.author = wi.author;
		wv.game_label = wi.game_label;
		wv.category = wi.category;
		wv.summary = wi.summary;
		wv.status_label = wi.installed ? "INSTALLED" : "GET PACK";
		wv.installed = wi.installed;
		g_rml.workshop_items.push_back(wv);
	}

	g_rml.activity.clear();
	for (int i = 0; i < snap->activity_count && i < 3; i++)
	{
		UiActivityVM a;
		a.when_label = snap->activity[i].when_label;
		a.summary = snap->activity[i].summary;
		a.icon_path = snap->activity[i].icon_path;
		g_rml.activity.push_back(a);
	}

	g_rml.chats.clear();
	for (int i = 0; i < snap->chat_count && i < 6; i++)
		g_rml.chats.push_back({snap->chats[i].sender, snap->chats[i].body});

	g_rml.party.clear();
	for (int i = 0; i < snap->party_count && i < 6; i++)
		g_rml.party.push_back({snap->party[i].gamertag, snap->party[i].status, snap->party[i].avatar_path, snap->party[i].muted});

	/* Per-Game Service Record Detail Modal */
	static const int k_sr_map[5] = { 0, 2, 3, 4, 5 };
	if (snap->service_record_game >= 0 && snap->service_record_game < 5)
	{
		int gi = k_sr_map[snap->service_record_game];
		const fs_ui_game_entry& mg = snap->games[gi];
		g_rml.sr_modal_open = 1;
		g_rml.sr_modal_game_idx = gi;
		g_rml.sr_modal_title = mg.title;
		g_rml.sr_modal_emblem = mg.rank.emblem_path;
		g_rml.sr_modal_rank = mg.rank.rank_title;
		g_rml.sr_modal_primary = mg.rank.primary_stat;
		g_rml.sr_modal_next = std::string("Next: ") + mg.rank.next_rank_title;
		std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(mg.rank.progress * 100.0f));
		g_rml.sr_modal_pct = buf;
		std::snprintf(buf, sizeof(buf), "%.2f K/D • %d Wins • %.1f hrs", mg.rank.kd_ratio, mg.rank.wins, mg.rank.playtime_hours);
		g_rml.sr_modal_kd = buf;
		std::snprintf(buf, sizeof(buf), "%d / %d Unlocked", mg.rank.ach_unlocked, mg.rank.ach_total);
		g_rml.sr_modal_ach = buf;
		g_rml.sr_modal_latest = mg.latest_ach_title;
		g_rml.sr_modal_latest_desc = mg.latest_ach_desc;
	}
	else
	{
		g_rml.sr_modal_open = 0;
	}

	g_rml.themes.clear();
	for (int i = 0; i < snap->theme_count; i++)
		g_rml.themes.push_back({snap->themes[i].slug, snap->themes[i].label});

	g_rml.detected_bgs.clear();
	for (int i = 0; i < snap->detected_bg_count; i++)
		g_rml.detected_bgs.push_back({snap->detected_bgs[i].id, snap->detected_bgs[i].label, snap->detected_bgs[i].path});

	g_rml.about_version = snap->about_version;
	g_rml.about_build = snap->about_build;
	g_rml.about_renderer = snap->about_renderer;
	g_rml.about_lite_status = snap->about_lite_status;
	g_rml.about_ui_engine = snap->about_ui_engine;
	g_rml.about_credits = snap->about_credits;
	g_rml.maps_dir_display = snap->maps_dir_display;
	g_rml.mcc_root_display = snap->mcc_root_display;

	if (target_mode != g_rml.current_mode || target_theme != g_rml.current_theme)
		LoadDocumentForMode(target_mode, target_theme);

	g_rml.model.DirtyAllVariables();
}

static void GetMousePixelCoords(float lx, float ly, int& px, int& py)
{
	float sx = 1.0f, sy = 1.0f;
	if (g_rml.window)
	{
		int lw = 0, lh = 0, pw = 0, ph = 0;
		SDL_GetWindowSize(g_rml.window, &lw, &lh);
		SDL_GetWindowSizeInPixels(g_rml.window, &pw, &ph);
		if (lw > 0 && pw > 0) sx = static_cast<float>(pw) / static_cast<float>(lw);
		if (lh > 0 && ph > 0) sy = static_cast<float>(ph) / static_cast<float>(lh);
	}
	px = static_cast<int>(lx * sx);
	py = static_cast<int>(ly * sy);
}

int fs_rml_process_sdl_event(const SDL_Event* ev)
{
	if (!g_rml.ready || !g_rml.ctx || !ev)
		return 0;

	switch (ev->type)
	{
	case SDL_EVENT_MOUSE_MOTION:
	{
		int mx = 0, my = 0;
		GetMousePixelCoords(ev->motion.x, ev->motion.y, mx, my);
		return g_rml.ctx->ProcessMouseMove(mx, my, TranslateModifiers(SDL_GetModState())) ? 0 : 1;
	}
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	{
		int mx = 0, my = 0;
		GetMousePixelCoords(ev->button.x, ev->button.y, mx, my);
		g_rml.ctx->ProcessMouseMove(mx, my, TranslateModifiers(SDL_GetModState()));
		return g_rml.ctx->ProcessMouseButtonDown(ConvertSdlMouseButton(ev->button.button), TranslateModifiers(SDL_GetModState())) ? 0 : 1;
	}
	case SDL_EVENT_MOUSE_BUTTON_UP:
	{
		int mx = 0, my = 0;
		GetMousePixelCoords(ev->button.x, ev->button.y, mx, my);
		g_rml.ctx->ProcessMouseMove(mx, my, TranslateModifiers(SDL_GetModState()));
		return g_rml.ctx->ProcessMouseButtonUp(ConvertSdlMouseButton(ev->button.button), TranslateModifiers(SDL_GetModState())) ? 0 : 1;
	}
	case SDL_EVENT_MOUSE_WHEEL:
		return g_rml.ctx->ProcessMouseWheel(Rml::Vector2f(-ev->wheel.x, -ev->wheel.y), TranslateModifiers(SDL_GetModState())) ? 0 : 1;
	case SDL_EVENT_TEXT_INPUT:
		return g_rml.ctx->ProcessTextInput(Rml::String(ev->text.text)) ? 0 : 1;
	case SDL_EVENT_KEY_DOWN:
		if (ev->key.key == SDLK_ESCAPE)
		{
			if (g_rml.theater_modal_open) { PushCmd(FS_UI_CMD_CLOSE_THEATER_PANEL); return 1; }
			if (g_rml.ach_modal_open) { PushCmd(FS_UI_CMD_CLOSE_ACHIEVEMENTS); return 1; }
			if (g_rml.sr_modal_open) { PushCmd(FS_UI_CMD_CLOSE_SERVICE_RECORD); return 1; }
			if (g_rml.settings_open) { PushCmd(FS_UI_CMD_CLOSE_SETTINGS); return 1; }
			if (g_rml.current_mode == FS_RML_MODE_OVERLAY) { PushCmd(FS_UI_CMD_OVERLAY_RESUME); return 1; }
			if (g_rml.current_mode == FS_RML_MODE_BIG_PICTURE) { PushCmd(FS_UI_CMD_SET_MODE_BIG_PICTURE, 0); return 1; }
		}
		if (ev->key.key == SDLK_F4 && (ev->key.mod & SDL_KMOD_ALT))
			return 0;
		if (ev->key.key == SDLK_T && !(ev->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)))
		{
			PushCmd(FS_UI_CMD_CYCLE_THEME);
			return 1;
		}
		if (g_rml.current_mode == FS_RML_MODE_BIG_PICTURE)
		{
			if (ev->key.key == SDLK_LEFT) { PushCmd(FS_UI_CMD_SELECT_GAME, (g_rml.selected_game_idx + 6) % 7); return 1; }
			if (ev->key.key == SDLK_RIGHT) { PushCmd(FS_UI_CMD_SELECT_GAME, (g_rml.selected_game_idx + 1) % 7); return 1; }
			if (ev->key.key == SDLK_RETURN) { PushCmd(FS_UI_CMD_LAUNCH_GAME, g_rml.selected_game_idx); return 1; }
		}
		return g_rml.ctx->ProcessKeyDown(TranslateSDLKey(ev->key.key), TranslateModifiers(ev->key.mod)) ? 0 : 1;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		if (ev->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX && (ev->gaxis.value > 18000 || ev->gaxis.value < -18000))
		{
			Uint64 now = SDL_GetTicks();
			if (now - g_rml.last_stick_ms >= 180)
			{
				g_rml.last_stick_ms = now;
				if (g_rml.current_mode == FS_RML_MODE_BIG_PICTURE)
					PushCmd(FS_UI_CMD_SELECT_GAME, ev->gaxis.value < 0 ? (g_rml.selected_game_idx + 6) % 7 : (g_rml.selected_game_idx + 1) % 7);
				return 1;
			}
		}
		break;
	case SDL_EVENT_KEY_UP:
		return g_rml.ctx->ProcessKeyUp(TranslateSDLKey(ev->key.key), TranslateModifiers(ev->key.mod)) ? 0 : 1;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
		{
			if (g_rml.current_mode == FS_RML_MODE_OVERLAY)
				PushCmd(FS_UI_CMD_OVERLAY_TAB, (g_rml.overlay_tab + 5) % 6);
			else
				PushCmd(FS_UI_CMD_NAV_TAB, (g_rml.active_tab + 5) % 6);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
		{
			if (g_rml.current_mode == FS_RML_MODE_OVERLAY)
				PushCmd(FS_UI_CMD_OVERLAY_TAB, (g_rml.overlay_tab + 1) % 6);
			else
				PushCmd(FS_UI_CMD_NAV_TAB, (g_rml.active_tab + 1) % 6);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_LEFT)
		{
			PushCmd(FS_UI_CMD_SELECT_GAME, (g_rml.selected_game_idx + 6) % 7);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
		{
			PushCmd(FS_UI_CMD_SELECT_GAME, (g_rml.selected_game_idx + 1) % 7);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH)
		{
			PushCmd(FS_UI_CMD_LAUNCH_GAME, g_rml.selected_game_idx);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_NORTH)
		{
			int count = g_rml.sel_has_variant_c ? 3 : 2;
			PushCmd(FS_UI_CMD_SET_PLAY_VARIANT, (g_rml.sel_variant_idx + 1) % count);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_WEST)
		{
			PushCmd(FS_UI_CMD_NAV_TAB, FS_UI_TAB_LOBBIES);
			return 1;
		}
		if (ev->gbutton.button == SDL_GAMEPAD_BUTTON_EAST)
		{
			if (g_rml.current_mode == FS_RML_MODE_OVERLAY)
				PushCmd(FS_UI_CMD_OVERLAY_RESUME);
			else if (g_rml.current_mode == FS_RML_MODE_BIG_PICTURE)
				PushCmd(FS_UI_CMD_SET_MODE_BIG_PICTURE, 0);
			return 1;
		}
		break;
	default:
		break;
	}
	return 0;
}

void fs_rml_update_and_render(int win_w, int win_h, float dpi_scale)
{
	if (!g_rml.ready || !g_rml.ctx || !g_rml.ren)
		return;
	if (win_w < 64) win_w = 64;
	if (win_h < 64) win_h = 64;
	if (dpi_scale <= 0.1f) dpi_scale = 1.0f;

	float prop_ratio = (g_rml.current_mode == FS_RML_MODE_OVERLAY) ? dpi_scale : std::max(dpi_scale, static_cast<float>(win_h) / 720.0f);
	if (prop_ratio < 0.85f) prop_ratio = 0.85f;
	if (prop_ratio > 2.5f) prop_ratio = 2.5f;
	if (win_w != g_rml.last_w || win_h != g_rml.last_h || std::abs(prop_ratio - g_rml.last_dp_ratio) > 0.01f)
	{
		g_rml.last_w = win_w;
		g_rml.last_h = win_h;
		g_rml.last_dp_ratio = prop_ratio;
		g_rml.ctx->SetDimensions(Rml::Vector2i(win_w, win_h));
		g_rml.ctx->SetDensityIndependentPixelRatio(prop_ratio);
		float avail = std::max(460.0f, (static_cast<float>(win_w) / prop_ratio) - 32.0f - (6.0f * 58.0f));
		g_rml.bp_avail_dp = avail;
		char wbuf[32];
		std::snprintf(wbuf, sizeof(wbuf), "%ddp", static_cast<int>(avail));
		g_rml.bp_inner_w = wbuf;
		if (g_rml.model)
		{
			g_rml.model.DirtyVariable("bp_inner_w");
			if (!g_rml.bp_anim_active)
			{
				for (int b = 0; b < 6; b++)
				{
					g_rml.blade_w[b] = (b == g_rml.active_tab) ? wbuf : "0dp";
					g_rml.model.DirtyVariable("blade_w_" + std::to_string(b));
				}
			}
		}
	}

	if (g_rml.bp_anim_active && g_rml.model)
	{
		Uint64 elapsed = SDL_GetTicks() - g_rml.bp_anim_start_ms;
		float t = static_cast<float>(elapsed) / 240.0f;
		if (t >= 1.0f)
		{
			t = 1.0f;
			g_rml.bp_anim_active = false;
		}
		float inv = 1.0f - t;
		float ease = 1.0f - (inv * inv * inv);
		int to_w = static_cast<int>(g_rml.bp_avail_dp * ease);
		int from_w = static_cast<int>(g_rml.bp_avail_dp * (1.0f - ease));
		char bbuf[32];
		for (int b = 0; b < 6; b++)
		{
			if (b == g_rml.bp_anim_to)
			{
				std::snprintf(bbuf, sizeof(bbuf), "%ddp", to_w);
				g_rml.blade_w[b] = bbuf;
				g_rml.blade_vis[b] = 1;
				g_rml.model.DirtyVariable("blade_w_" + std::to_string(b));
				g_rml.model.DirtyVariable("blade_vis_" + std::to_string(b));
			}
			else if (b == g_rml.bp_anim_from)
			{
				std::snprintf(bbuf, sizeof(bbuf), "%ddp", g_rml.bp_anim_active ? from_w : 0);
				g_rml.blade_w[b] = bbuf;
				g_rml.blade_vis[b] = g_rml.bp_anim_active ? 1 : 0;
				g_rml.model.DirtyVariable("blade_w_" + std::to_string(b));
				g_rml.model.DirtyVariable("blade_vis_" + std::to_string(b));
			}
		}
	}

	g_rml.ctx->Update();
	g_rml.ren->BeginFrame(g_rml.clear_bg != 0);
	g_rml.ctx->Render();
	g_rml.ren->EndFrame();
}

int fs_rml_poll_command(struct fs_ui_command* out_cmd)
{
	if (!out_cmd || g_rml.cmd_queue.empty())
		return 0;
	*out_cmd = g_rml.cmd_queue.front();
	g_rml.cmd_queue.pop_front();
	return 1;
}

} // extern "C"
