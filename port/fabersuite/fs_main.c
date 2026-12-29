#include "fs_app_internal.h"
#include "fs_menu_scene.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <fcntl.h>
#include <shellapi.h>

__attribute__((constructor))
static void fs_win32_dll_startup(void)
{
	char exe[600], probe[600], dll_dir[600];
	char *slash;
	DWORD len = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe) - 1);
	_set_fmode(_O_BINARY);
	if (len == 0 || len >= sizeof(exe)) return;
	exe[len] = '\0';
	slash = strrchr(exe, '\\');
	if (!slash) slash = strrchr(exe, '/');
	if (!slash) return;
	*slash = '\0';
	snprintf(probe, sizeof(probe), "%s\\SDL3.dll", exe);
	if (GetFileAttributesA(probe) == INVALID_FILE_ATTRIBUTES)
	{
		static const char *const k_dll_dirs[] = { "Suite\\HubAssets", "Suite\\FaberCore", "Suite\\FaberCE" };
		int di;
		for (di = 0; di < 3; di++)
		{
			snprintf(dll_dir, sizeof(dll_dir), "%s\\%s", exe, k_dll_dirs[di]);
			snprintf(probe, sizeof(probe), "%s\\SDL3.dll", dll_dir);
			if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
			{
				SetDllDirectoryA(dll_dir);
				break;
			}
		}
	}
}
#endif

int fs_pt_in(float mx, float my, float x, float y, float w, float h)
{
	return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

void fs_show_toast(struct fs_app *app, const char *msg)
{
	snprintf(app->toast, sizeof(app->toast), "%s", msg ? msg : "");
#ifdef _WIN32
	app->toast_until_ms = GetTickCount() + 5000UL;
#else
	app->toast_until_ms = 5000UL;
#endif
}

static void resolve_suite_root(char *out, size_t cap)
{
#ifdef _WIN32
	char exe[600], dir[600];
	char *slash;
	DWORD len = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe) - 1);
	exe[len < sizeof(exe) ? len : sizeof(exe) - 1] = '\0';
	snprintf(dir, sizeof(dir), "%s", exe);
	slash = strrchr(dir, '\\');
	if (slash) *slash = '\0';

	/* If Suite\ subfolder sits next to exe, exe_dir IS the suite root (portable release layout). */
	{
		char probe[600];
		snprintf(probe, sizeof(probe), "%s\\Suite", dir);
		if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
		{
			snprintf(out, cap, "%s", dir);
			return;
		}
		snprintf(probe, sizeof(probe), "%s\\..\\..\\port\\fabersuite", dir);
		if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
		{
			snprintf(out, cap, "%s", dir);
			return;
		}
	}
	snprintf(out, cap, "%s", dir);
#else
	snprintf(out, cap, ".");
#endif
}

static void resolve_suite_rel_path(const char *suite_root, const char *cfg_val, const char *default_rel, char *out, size_t cap)
{
	const char *val = (cfg_val && cfg_val[0]) ? cfg_val : default_rel;
	if (!out || cap == 0) return;
	out[0] = '\0';
	if (!val || !val[0]) return;
	if ((val[0] && val[1] == ':') || val[0] == '\\' || val[0] == '/')
		snprintf(out, cap, "%s", val);
	else if (suite_root && suite_root[0])
		snprintf(out, cap, "%s\\%s", suite_root, val);
	else
		snprintf(out, cap, "%s", val);
}

static void register_model3d_roots(struct fs_app *app, unsigned long attach_pid)
{
	char mroot[600], pbuf[640];
	int i;
	if (!app) return;

	resolve_suite_rel_path(app->suite_root, app->cfg.maps_dir, "GAME MAPS", mroot, sizeof(mroot));
	fs_model3d_set_data_root(mroot);
	fs_menu_scene_set_roots(mroot, app->suite_root,
		app->cfg.mcc_root_override[0] ? app->cfg.mcc_root_override : app->setup.mcc_root_path);

	snprintf(pbuf, sizeof(pbuf), "%s\\GAME MAPS", app->suite_root);
	fs_model3d_add_fallback_root(pbuf);
	fs_model3d_add_fallback_root(app->suite_root);
	snprintf(pbuf, sizeof(pbuf), "%s\\External\\FaberCE", app->suite_root);
	fs_model3d_add_fallback_root(pbuf);
	snprintf(pbuf, sizeof(pbuf), "%s\\External\\OpenForge", app->suite_root);
	fs_model3d_add_fallback_root(pbuf);
	snprintf(pbuf, sizeof(pbuf), "%s\\Suite\\FaberCore", app->suite_root);
	fs_model3d_add_fallback_root(pbuf);
	if (app->cfg.mcc_root_override[0])
	{
		snprintf(pbuf, sizeof(pbuf), "%s\\halo1\\maps", app->cfg.mcc_root_override);
		fs_model3d_add_fallback_root(pbuf);
	}
	if (app->setup.mcc_root_path[0])
	{
		snprintf(pbuf, sizeof(pbuf), "%s\\halo1\\maps", app->setup.mcc_root_path);
		fs_model3d_add_fallback_root(pbuf);
	}

	for (i = 0; i < 9; i++)
	{
		if (app->cfg.linked_exe_path[i][0])
		{
			char *sl;
			snprintf(pbuf, sizeof(pbuf), "%s", app->cfg.linked_exe_path[i]);
			sl = strrchr(pbuf, '\\');
			if (!sl) sl = strrchr(pbuf, '/');
			if (sl)
			{
				*sl = '\0';
				fs_model3d_add_fallback_root(pbuf);
			}
		}
	}

#ifdef _WIN32
	if (attach_pid != 0)
	{
		HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)attach_pid);
		if (hp)
		{
			char proc_path[640] = "";
			DWORD plen = (DWORD)sizeof(proc_path);
			if (QueryFullProcessImageNameA(hp, 0, proc_path, &plen) && plen > 0)
			{
				char *sl = strrchr(proc_path, '\\');
				if (!sl) sl = strrchr(proc_path, '/');
				if (sl)
				{
					*sl = '\0';
					fs_model3d_add_fallback_root(proc_path);
					sl = strrchr(proc_path, '\\');
					if (!sl) sl = strrchr(proc_path, '/');
					if (sl)
					{
						*sl = '\0';
						fs_model3d_add_fallback_root(proc_path);
					}
				}
			}
			CloseHandle(hp);
		}
	}
#else
	(void)attach_pid;
#endif
	fs_model3d_preload();
	fs_model3d_retry();
}

void fs_rebuild_visible_list(struct fs_app *app)
{
	int i, tot;
	app->vis_count = 0;
	for (i = 0; i < FS_EDITION_COUNT; i++)
	{
		if (fs_edition_is_visible(i, &app->cfg))
			app->vis_indices[app->vis_count++] = i;
	}
	if (app->vis_count == 0)
	{
		app->vis_indices[0] = FS_ED_XBOX;
		app->vis_indices[1] = FS_ED_FABERCE;
		app->vis_count = 2;
	}
	tot = app->vis_count + app->custom_games.count;
	if (app->selected_list_idx >= tot)
		app->selected_list_idx = tot - 1;
	if (app->selected_list_idx < 0)
		app->selected_list_idx = 0;
}

static void refresh_open_gamepads(struct fs_app *app)
{
	SDL_JoystickID *ids;
	int count = 0;
	int i;
	for (i = 0; i < app->gamepad_count; i++)
	{
		if (app->gamepads[i])
			SDL_CloseGamepad(app->gamepads[i]);
		app->gamepads[i] = NULL;
	}
	app->gamepad_count = 0;
	ids = SDL_GetGamepads(&count);
	if (!ids)
		return;
	for (i = 0; i < count && app->gamepad_count < 4; i++)
	{
		SDL_Gamepad *gp = SDL_OpenGamepad(ids[i]);
		if (gp)
			app->gamepads[app->gamepad_count++] = gp;
	}
	SDL_free(ids);
}

unsigned long fs_now_ms(void)
{
#ifdef _WIN32
	return (unsigned long)GetTickCount();
#else
	return (unsigned long)SDL_GetTicks();
#endif
}


void fs_switch_hub_panel(struct fs_app *app, int new_panel)
{
	if (new_panel < 0) new_panel = 0;
	if (new_panel >= FS_HUB_PANEL_COUNT) new_panel = FS_HUB_PANEL_COUNT - 1;
	if (app->hub_panel != new_panel)
	{
		int old_panel = app->hub_panel;
		app->play_build_menu_open = 0;
		app->prev_hub_panel = old_panel;
		app->hub_panel = new_panel;
		app->blade_anim_ms = fs_now_ms();
		app->blade_anim_t = (app->cfg.smooth_motion && !app->dump_headless) ? 0.0f : 1.0f;
		app->blade_old_captured = 0;
		if (app->big_picture_mode || app->use_legacy_ui)
			fs_audio_play(&app->audio, (new_panel > old_panel) ? FS_SFX_BLADE_RIGHT : FS_SFX_BLADE_LEFT);
		else
			fs_audio_play(&app->audio, FS_SFX_CLICK);
	}
	if (app->onboarding.open || new_panel == FS_PANEL_SPARTAN || new_panel == FS_PANEL_WORKSHOP || new_panel == FS_PANEL_LOBBIES)
		SDL_StartTextInput(app->window);
	else if (!app->cg_modal_open)
		SDL_StopTextInput(app->window);

	if (new_panel == FS_PANEL_SPARTAN)
	{
		fs_faberlive_poll_async(&app->live);
		fs_faberlive_refresh_stats_async(&app->live);
	}
	else if (new_panel == FS_PANEL_WORKSHOP)
	{
		if (!app->packs.catalog_loaded)
			fs_pack_workshop_refresh_async(&app->packs, &app->live);
		if (!app->theme_ws.catalog_loaded)
			fs_theme_workshop_refresh_async(&app->theme_ws, &app->live);
		fs_fileshare_scan_local(&app->fileshare, &app->cfg);
	}
	else if (new_panel == FS_PANEL_COMMUNITY || new_panel == FS_PANEL_LOBBIES)
	{
		fs_faberlive_poll_async(&app->live);
	}
}

void fs_toggle_drawer(struct fs_app *app, int drawer_id)
{
	int next = (app->active_drawer == drawer_id) ? 0 : drawer_id;
	app->play_build_menu_open = 0;
	app->active_drawer = next;
	app->drawer_anim_ms = fs_now_ms();
	app->drawer_anim_t = (app->cfg.smooth_motion && !app->dump_headless) ? 0.0f : 1.0f;
	fs_audio_play(&app->audio, next ? FS_SFX_CLICK : FS_SFX_BACK);
	if (next == 2)
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
}

static void update_hub_animations(struct fs_app *app)
{
	unsigned long now = fs_now_ms();
	int anim_on = (app->cfg.smooth_motion && !app->dump_headless) ? 1 : 0;
	if (!anim_on)
	{
		app->blade_anim_t = 1.0f;
		app->drawer_anim_t = app->active_drawer ? 1.0f : 0.0f;
		app->live_ui.guide_sub_anim_t = app->live_ui.guide_sub_open ? 1.0f : 0.0f;
		app->rail_anim_t = 0.0f;
		return;
	}
	{
		float bt = (float)(now - app->blade_anim_ms) / 240.0f;
		float dt = (float)(now - app->drawer_anim_ms) / 150.0f;
		float st = (float)(now - app->live_ui.guide_sub_anim_ms) / 280.0f;
		if (bt > 1.0f) bt = 1.0f;
		if (bt < 0.0f) bt = 0.0f;
		app->blade_anim_t = 1.0f - (1.0f - bt) * (1.0f - bt) * (1.0f - bt);
		if (dt > 1.0f) dt = 1.0f;
		if (dt < 0.0f) dt = 0.0f;
		dt = 1.0f - (1.0f - dt) * (1.0f - dt) * (1.0f - dt);
		app->drawer_anim_t = app->active_drawer ? dt : (1.0f - dt);
		if (st > 1.0f) st = 1.0f;
		if (st < 0.0f) st = 0.0f;
		st = 1.0f - (1.0f - st) * (1.0f - st) * (1.0f - st);
		app->live_ui.guide_sub_anim_t = app->live_ui.guide_sub_open ? st : (1.0f - st);
		app->rail_anim_t = 0.0f;
	}
}

static void launch_edition_full(struct fs_app *app, int ed_idx, const char *args_opt, const char *join_token)
{
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	char err[256] = "";
	unsigned long host_pid = 0;
	int has_bridge, is_untracked;

	if (!ed) return;
	if (fs_edition_is_wip(ed_idx))
	{
		fs_show_toast(app, "Work in progress - not available yet.");
		return;
	}
	if (app->v6_live_menu_ambience)
	{
		app->v6_live_menu_ambience = 0;
		fs_menu_scene_set_active("", 0, &app->audio);
	}
	has_bridge = (ed->bridge_mode != FS_BRIDGE_NONE) ? 1 : 0;
	is_untracked = (!has_bridge) ? 1 : 0;
	if (!app->rt[ed_idx].installed && !app->rt[ed_idx].exe_present)
	{
		if (ed_idx == FS_ED_MANTLECS || (ed->github_repo && ed->github_repo[0]))
		{
			int is_beta = (ed_idx == FS_ED_MANTLECS && _stricmp(app->cfg.mantlecs_channel, "beta") == 0);
			fs_downloads_queue_edition(&app->downloads, ed_idx, is_beta);
			app->active_drawer = 1;
			app->drawer_anim_ms = fs_now_ms();
			fs_show_toast(app, "Queued download in Downloads Drawer.");
			return;
		}
		fs_show_toast(app, "Edition not installed yet - configure in Settings Drawer.");
		app->active_drawer = 2;
		app->drawer_anim_ms = fs_now_ms();
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}
	if (!app->rt[ed_idx].data_ready)
	{
		if (ed_idx == FS_ED_SPV3)
		{
			fs_show_toast(app, "Missing SPV3.4 maps - acquire or import in Downloads Drawer.");
			app->active_drawer = 1;
		}
		else if (ed_idx == FS_ED_STUBBS)
		{
			fs_show_toast(app, "Missing Stubbs maps - use IMPORT STUBBS .ISO in Settings Drawer.");
			app->active_drawer = 2;
		}
		else
		{
			fs_show_toast(app, "Missing maps\\ui.map - import in Settings Drawer.");
			app->active_drawer = 2;
		}
		app->drawer_anim_ms = fs_now_ms();
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		return;
	}

	if (fs_faberlive_guide_is_open())
		fs_guide_close(app);
	if (app->live.cosmetics.dirty_local)
		fs_faberlive_cosmetics_save(&app->live);
	fs_faberlive_cloud_wait_idle(&app->live, 4000);
	fs_faberlive_set_presence(&app->live, ed->slug, ed->title, is_untracked);
	fs_discord_set_activity(&app->discord, ed->title,
		(join_token && join_token[0]) ? "In Multiplayer Lobby" : "In-Game Session", 1, 16);
	fs_audio_play(&app->audio, FS_SFX_LAUNCH);

#ifdef _WIN32
	host_pid = has_bridge ? app->overlay_host_pid : 0UL;
#endif
	{
		const char *j_addr = NULL, *j_inv = NULL;
		const char *mp = args_opt ? strstr(args_opt, "+map ") : NULL;
		if (join_token && join_token[0])
		{
			if (_strnicmp(join_token, "blamlive://", 11) == 0)
			{
				if (!fs_blam_live_is_valid_session_id(join_token + 11))
				{
					fs_show_toast(app, "Invalid BlamLive join token rejected.");
					return;
				}
				j_inv = join_token;
			}
			else if (strstr(join_token, "://") != NULL || strchr(join_token, '/') != NULL ||
				strchr(join_token, '#') != NULL || strchr(join_token, '?') != NULL)
				j_inv = join_token;
			else if (strchr(join_token, ':') || strchr(join_token, '.'))
				j_addr = join_token;
			else
				j_inv = join_token;
		}
#ifdef _WIN32
		if (ed_idx >= FS_ED_FABERH2 && ed_idx <= FS_ED_FABERHR && fs_blam_live_is_safe_url(app->cfg.blam_live_url))
		{
			char bl_ticket[512];
			if (fs_faberlive_mint_blam_live_ticket(&app->live, bl_ticket, sizeof(bl_ticket)))
				SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_TICKET", bl_ticket);
			else
				SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_TICKET", NULL);
		}
		else
		{
			SetEnvironmentVariableA("HALO_FABER_BLAM_LIVE_TICKET", NULL);
		}
#endif
		app->pre_session_xp = app->live.stats.career_xp;
		app->pre_session_cr = app->live.seasons.credits_balance;
		app->pre_session_matches = app->live.stats.total_matches;
		app->pre_session_medals = app->live.stats.total_medals;
		app->pre_session_start_ms = fs_now_ms();
		app->last_launched_map[0] = '\0';
		if (mp)
		{
			size_t mi = 0;
			mp += 5;
			while (*mp == ' ') mp++;
			while (mp[mi] && mp[mi] != ' ' && mp[mi] != '\t' && mi + 1 < sizeof(app->last_launched_map))
			{
				app->last_launched_map[mi] = mp[mi];
				mi++;
			}
			app->last_launched_map[mi] = '\0';
		}
		if (!fs_session_start_with_join(&app->session, ed_idx, args_opt, j_addr, j_inv, app->suite_root, &app->cfg, host_pid, err, sizeof(err)))
		{
			app->pre_session_start_ms = 0;
			app->last_launched_map[0] = '\0';
			fs_faberlive_set_presence(&app->live, "faberonline", "In FaberOnline Hub", 0);
			fs_discord_set_activity(&app->discord, "In FaberOnline Hub", "Browsing Lobbies & Workshop", 1, 16);
			if (err[0]) fs_show_toast(app, err);
			return;
		}
	}

	app->overlay_mode = 1;
	app->overlay_visible = 0;
	app->overlay_ed_idx = ed_idx;
	app->active_drawer = 0;
	app->live.suppress_auto_heartbeat = (ed_idx == FS_ED_FABERCE || ed_idx == FS_ED_OPENFORGE || ed_idx == FS_ED_SPV3) ? 1 : 0;
	app->live_ui.overlay_active = 1;
	app->live_ui.overlay_ed_idx = ed_idx;
	app->live_ui.overlay_is_external = is_untracked;
	snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ed->title);
#ifdef _WIN32
	if (app->ev_overlay_toggle) ResetEvent(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) ResetEvent(app->ev_overlay_guide);
	if (app->ev_overlay_service_record) ResetEvent(app->ev_overlay_service_record);
	if (app->ev_overlay_emblem) ResetEvent(app->ev_overlay_emblem);
	if (app->ev_legacy_toggle) ResetEvent(app->ev_legacy_toggle);
	if (app->ev_legacy_guide) ResetEvent(app->ev_legacy_guide);
#endif
	SDL_StopTextInput(app->window);
	overlay_capture_hub_window_state(app);
	app->ov_style_applied = 0;
	SDL_HideWindow(app->window);
}

void launch_edition_by_id_with_join(struct fs_app *app, int ed_idx, const char *join_token)
{
	launch_edition_full(app, ed_idx, "", join_token);
}

static void launch_edition_by_id(struct fs_app *app, int ed_idx)
{
	launch_edition_full(app, ed_idx, "", NULL);
}

static void apply_active_hub_theme(struct fs_app *app)
{
	const struct fs_overlay_theme_entry *ov;
	if (!app) return;
	if (!app->overlay_mode && app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 4)
	{
		fs_art_apply_custom_palette(&app->art, &app->theme_studio.draft.palette);
		fs_art_restore_fonts(&app->art);
		return;
	}
	ov = fs_overlay_theme_active(&app->ov_themes);
	if (ov)
	{
		fs_art_apply_custom_palette(&app->art, &ov->palette);
		fs_art_override_fonts(&app->art, app->ov_themes.active_font_info, app->ov_themes.active_font_ready);
	}
	else
	{
		fs_art_set_theme(&app->art, FS_THEME_HALO_CE);
		fs_art_restore_fonts(&app->art);
	}
}

static int is_classic_360_theme_active(const struct fs_app *app)
{
	const struct fs_overlay_theme_entry *ov;
	if (!app) return 1;
	if (!app->overlay_mode && app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 4)
		return 0;
	ov = fs_overlay_theme_active(&app->ov_themes);
	if (!ov) return 1;
	return (_stricmp(ov->folder, "Xbox_360_Classic") == 0) ? 1 : 0;
}

static unsigned char fs_mix_u8_local(unsigned char a, unsigned char b, float t)
{
	float v = (float)a + ((float)b - (float)a) * t;
	if (v < 0.0f) v = 0.0f;
	if (v > 255.0f) v = 255.0f;
	return (unsigned char)(v + 0.5f);
}

static void draw_blade_dome_backdrop(
	struct fs_app *app,
	const struct fs_theme_palette *T,
	float x, float y, float w, float h, float rad,
	int page_idx, int is_welcome)
{
	unsigned char base_r, base_g, base_b;
	unsigned char mid_r, mid_g, mid_b;
	unsigned char glow_r, glow_g, glow_b;
	unsigned char rim_r, rim_g, rim_b;
	int classic = is_classic_360_theme_active(app);

	if (classic)
	{
		if (is_welcome)
		{
			base_r = 22;  base_g = 59;  base_b = 5;
			mid_r  = 63;  mid_g  = 145; mid_b  = 12;
			glow_r = 158; glow_g = 230; glow_b = 46;
		}
		else if (page_idx == FS_PANEL_COMMUNITY)
		{
			base_r = 9;   base_g = 50;  base_b = 82;
			mid_r  = 2;   mid_g  = 119; mid_b  = 189;
			glow_r = 72;  glow_g = 201; glow_b = 255;
		}
		else if (page_idx == FS_PANEL_PLAY)
		{
			base_r = 25;  base_g = 68;  base_b = 5;
			mid_r  = 69;  mid_g  = 153; mid_b  = 12;
			glow_r = 158; glow_g = 230; glow_b = 50;
		}
		else if (page_idx == FS_PANEL_LOBBIES)
		{
			base_r = 92;  base_g = 38;  base_b = 6;
			mid_r  = 217; mid_g  = 119; mid_b  = 6;
			glow_r = 252; glow_g = 198; glow_b = 48;
		}
		else if (page_idx == FS_PANEL_WORKSHOP)
		{
			base_r = 13;  base_g = 59;  base_b = 56;
			mid_r  = 15;  mid_g  = 118; mid_b  = 110;
			glow_r = 52;  glow_g = 224; glow_b = 203;
		}
		else if (page_idx == FS_PANEL_FIRETEAM)
		{
			base_r = 6;   base_g = 58;  base_b = 46;
			mid_r  = 13;  mid_g  = 132; mid_b  = 104;
			glow_r = 52;  glow_g = 211; glow_b = 153;
		}
		else
		{
			base_r = 62;  base_g = 24;  base_b = 4;
			mid_r  = 180; mid_g  = 83;  mid_b  = 9;
			glow_r = 252; glow_g = 216; glow_b = 86;
		}
		rim_r = 244; rim_g = 248; rim_b = 252;
	}
	else
	{
		base_r = T->bg_r;
		base_g = T->bg_g;
		base_b = T->bg_b;
		mid_r  = T->surf_r;
		mid_g  = T->surf_g;
		mid_b  = T->surf_b;
		glow_r = T->pri_r;
		glow_g = T->pri_g;
		glow_b = T->pri_b;
		rim_r  = T->border_r;
		rim_g  = T->border_g;
		rim_b  = T->border_b;
	}

	/* Full-bleed Xbox 360 Blades active canvas — curved spines overlap seamlessly on top */
	fs_art_draw_vgrad2(&app->art, x - 24.0f, y, w + 48.0f, h,
		classic ? mid_r : fs_mix_u8_local(mid_r, base_r, 0.25f),
		classic ? mid_g : fs_mix_u8_local(mid_g, base_g, 0.25f),
		classic ? mid_b : fs_mix_u8_local(mid_b, base_b, 0.25f), 255,
		base_r, base_g, base_b, 255);
	{
		SDL_Rect dclip = { (int)(x > 0.0f ? x - 24.0f : 0.0f), (int)y, (int)(w + 48.0f), (int)h };
		if (dclip.w > 0 && dclip.h > 0)
		{
			SDL_SetRenderClipRect(app->renderer, &dclip);
			fs_art_draw_radial_glow(&app->art, x + w * 0.52f, y + h * 0.30f, w * 0.62f, h * 0.60f,
				glow_r, glow_g, glow_b, classic ? 215 : 96);
			fs_art_draw_radial_glow(&app->art, x + w * 0.24f, y + h * 0.14f, w * 0.44f, h * 0.34f,
				255, 255, 255, classic ? 62 : 24);
			SDL_SetRenderClipRect(app->renderer, NULL);
		}
	}
	fs_art_draw_vgrad(&app->art, x - 24.0f, y + h * 0.72f, w + 48.0f, h * 0.28f,
		0, 0, 0, 0, classic ? 92 : 108);
	fs_art_draw_vgrad(&app->art, x - 24.0f, y, w + 48.0f, h * 0.10f,
		255, 255, 255, classic ? 42 : 20, 0);
	/* Crisp upper curved-shoulder chrome header bar inside active blade */
	if (!is_welcome)
	{
		float hdr_h = floorf(38.0f * (h / 620.0f > 0.85f ? h / 620.0f : 0.85f));
		fs_art_draw_vgrad2(&app->art, x - 20.0f, y + 6.0f, w + 40.0f, hdr_h,
			classic ? 236 : fs_mix_u8_local(mid_r, 255, 0.22f),
			classic ? 240 : fs_mix_u8_local(mid_g, 255, 0.22f),
			classic ? 244 : fs_mix_u8_local(mid_b, 255, 0.22f), classic ? 238 : 196,
			classic ? 186 : base_r,
			classic ? 194 : base_g,
			classic ? 202 : base_b, classic ? 225 : 182);
		fs_art_draw_brushed_overlay(&app->art, x - 20.0f, y + 6.0f, w + 40.0f, hdr_h, classic ? 28 : 18);
		fs_art_fill_rect(app->renderer, x - 20.0f, y + 6.0f + hdr_h, w + 40.0f, 1.5f,
			255, 255, 255, classic ? 210 : 120);
		fs_art_draw_vgrad(&app->art, x - 20.0f, y + 8.0f + hdr_h, w + 40.0f, 8.0f, 0, 0, 0, 82, 0);
	}
	(void)rad;
	(void)rim_r; (void)rim_g; (void)rim_b;
}

static int first_active_invite(const struct fs_app *app, struct fs_invite_entry *out_inv)
{
	int found = 0, i;
	if (!app || !out_inv) return 0;
#ifdef _WIN32
	if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
	for (i = 0; i < app->live.invite_count; i++)
	{
		if (!app->live.invites[i].dismissed && app->live.invites[i].from_name[0])
		{
			*out_inv = app->live.invites[i];
			found = 1;
			break;
		}
	}
#ifdef _WIN32
	if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
	return found;
}

static int v4_pack_is_installed_and_enabled(const char *pack_id, int *out_auto_enabled)
{
	int cnt = shared_forge_packs_count();
	int i;
	if (out_auto_enabled) *out_auto_enabled = 0;
	if (!pack_id || !pack_id[0]) return 1;
	for (i = 0; i < cnt; i++)
	{
		const struct shared_forge_pack_info *pi = shared_forge_packs_get(i);
		if (pi && pi->active && _stricmp(pi->id, pack_id) == 0)
		{
			if (!pi->enabled)
			{
				shared_forge_packs_toggle_enabled(i);
				if (out_auto_enabled) *out_auto_enabled = 1;
			}
			return 1;
		}
	}
	return 0;
}

static void v4_join_lobby_entry(struct fs_app *app, const struct fs_lobby_entry *lb)
{
	int ed_idx, k, c, queued_missing = 0, auto_enabled_any = 0;
	if (!app || !lb) return;
	ed_idx = fs_editions_find_by_slug(lb->edition);
	if (ed_idx < 0) ed_idx = FS_ED_FABERCE;

	shared_forge_packs_scan(1);
	for (k = 0; k < lb->required_pack_count && k < 8; k++)
	{
		const char *req_id = lb->required_packs[k];
		int was_disabled = 0;
		int found_cat = 0;
		if (!req_id[0] || v4_pack_is_installed_and_enabled(req_id, &was_disabled))
		{
			if (was_disabled) auto_enabled_any++;
			continue;
		}
		if (!app->packs.catalog_loaded)
		{
			app->social_v4.deferred_join_lobby = *lb;
			app->social_v4.deferred_join_pending = 1;
			fs_pack_workshop_refresh_async(&app->packs, &app->live);
			fs_show_toast(app, "Syncing Workshop catalog to resolve required .ofpack mods...");
			return;
		}
		for (c = 0; c < app->packs.catalog_count; c++)
		{
			if (_stricmp(app->packs.catalog[c].pack_id, req_id) == 0 && app->packs.catalog[c].download_url[0])
			{
				fs_downloads_queue_pack_verified(&app->downloads,
					app->packs.catalog[c].pack_id,
					app->packs.catalog[c].title,
					app->packs.catalog[c].download_url,
					app->packs.catalog[c].sha256);
				queued_missing++;
				found_cat = 1;
				break;
			}
		}
		if (!found_cat)
		{
			char msg[160];
			snprintf(msg, sizeof(msg), "Missing uncataloged pack: %s - ask host or install manually.", req_id);
			fs_show_toast(app, msg);
			return;
		}
	}
	if (auto_enabled_any > 0)
		fs_show_toast(app, "Auto-enabled required local SharedForge .ofpack mod(s).");

	if (queued_missing > 0)
	{
		app->downloads.last_pack_failed = 0;
		app->social_v4.pending_launch_ready = 0;
		app->social_v4.pending_join_pack_count = lb->required_pack_count;
		if (app->social_v4.pending_join_pack_count > 8) app->social_v4.pending_join_pack_count = 8;
		app->social_v4.pending_join_total = app->social_v4.pending_join_pack_count;
		if (app->social_v4.pending_join_pack_count > 0)
			memcpy(app->social_v4.pending_join_packs, lb->required_packs, sizeof(app->social_v4.pending_join_packs));
		snprintf(app->social_v4.pending_join_slug, sizeof(app->social_v4.pending_join_slug), "%s", lb->edition);
		snprintf(app->social_v4.pending_join_token, sizeof(app->social_v4.pending_join_token), "%s", lb->connect_token);
		app->active_drawer = 1;
		app->drawer_anim_ms = fs_now_ms();
		fs_show_toast(app, "Downloading & verifying required .ofpack mods before auto-joining...");
		return;
	}

#ifdef _WIN32
	/* If caller leads a Fireteam, broadcast required_packs & connect_token to squadmates */
	if (app->social_v4.party_id[0] && !app->social_v4.preview_mode)
	{
		const char *apid = fs_faberlive_active_profile_id(&app->live);
		const char *spid = (apid && apid[0]) ? apid : app->live.player_id;
		int is_ldr = (!app->social_v4.party_leader_id[0] || strcmp(app->social_v4.party_leader_id, spid) == 0);
		if (is_ldr)
		{
			char packs_csv[64] = "";
			size_t off = 0;
			int pi;
			for (pi = 0; pi < lb->required_pack_count && pi < 8; pi++)
			{
				if (!lb->required_packs[pi][0]) continue;
				if (off + strlen(lb->required_packs[pi]) + 2 < sizeof(packs_csv))
					off += (size_t)snprintf(packs_csv + off, sizeof(packs_csv) - off, "%s%s", off > 0 ? "," : "", lb->required_packs[pi]);
			}
			if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
			snprintf(app->social_v4.post_p1, sizeof(app->social_v4.post_p1), "%s", lb->edition[0] ? lb->edition : "faberce");
			snprintf(app->social_v4.post_p3, sizeof(app->social_v4.post_p3), "%s", packs_csv);
			snprintf(app->social_v4.post_p4, sizeof(app->social_v4.post_p4), "%s", lb->connect_token);
			if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
			InterlockedExchange(&app->social_v4.req_post_kind, 6);
			if (app->social_v4.ev) SetEvent((HANDLE)app->social_v4.ev);
		}
	}
#endif

	launch_edition_by_id_with_join(app, ed_idx, lb->connect_token);
}

void fs_set_big_picture_mode(struct fs_app *app, int enabled, int save_cfg)
{
	if (!app) return;
	app->big_picture_mode = enabled ? 1 : 0;
	fs_hub_set_big_picture_scale(app->big_picture_mode);
	if (!app->dump_headless && app->window)
	{
		int pw = 0, ph = 0;
		SDL_SetWindowFullscreen(app->window, app->big_picture_mode ? true : false);
		if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
		{
			app->win_w = pw;
			app->win_h = ph;
		}
	}
	if (!app->big_picture_mode && app->cursor_hidden_gp)
	{
		SDL_ShowCursor();
		app->cursor_hidden_gp = 0;
	}
	fs_art_clear_text_cache(&app->art);
	if (save_cfg)
	{
		app->cfg.big_picture_mode = app->big_picture_mode;
		fs_config_save(&app->cfg, app->toml_path);
	}
}

void fs_launch_join_target(struct fs_app *app, const char *game_slug, const char *join_addr)
{
	int ed_idx;
	if (!app) return;
	ed_idx = (game_slug && game_slug[0]) ? fs_editions_find_by_slug(game_slug) : FS_ED_FABERCE;
	if (ed_idx < 0) ed_idx = FS_ED_FABERCE;
	launch_edition_by_id_with_join(app, ed_idx, join_addr ? join_addr : "");
}

static void handle_v4_action(struct fs_app *app, const struct fs_v4_action *act)
{
	if (!app || !act || act->kind == FS_V4_ACT_NONE) return;
	if (act->kind == FS_V4_ACT_OPEN_BLADE)
		fs_switch_hub_panel(app, act->int_arg);
	else if (act->kind == FS_V4_ACT_PLAY_EDITION)
		launch_edition_by_id(app, act->int_arg);
	else if (act->kind == FS_V4_ACT_JOIN_LOBBY && act->int_arg >= 0)
	{
		struct fs_lobby_entry lb_copy;
		int valid = 0;
#ifdef _WIN32
		if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
		if (act->int_arg < app->social_v4.lobby_count)
		{
			lb_copy = app->social_v4.lobbies[act->int_arg];
			valid = 1;
		}
#ifdef _WIN32
		if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
		if (valid)
			v4_join_lobby_entry(app, &lb_copy);
	}
	else if (act->kind == FS_V4_ACT_HOST_LOBBY)
	{
		int ed_idx = fs_editions_find_by_slug(act->slug);
		if (ed_idx < 0) ed_idx = FS_ED_FABERCE;
		launch_edition_by_id(app, ed_idx);
	}
	else if (act->kind == FS_V4_ACT_OPEN_FILESHARE)
	{
		app->workshop_subtab = 1;
		fs_switch_hub_panel(app, FS_PANEL_WORKSHOP);
	}
	else if (act->kind == FS_V4_ACT_LAUNCH_FIRETEAM)
	{
		int ed_idx = fs_editions_find_by_slug(act->slug);
		if (ed_idx < 0) ed_idx = FS_ED_FABERCE;
		fs_audio_play(&app->audio, FS_SFX_INVITE);
		launch_edition_by_id(app, ed_idx);
	}
	else if (act->kind == FS_V4_ACT_OPEN_SEASONS)
	{
		fs_switch_hub_panel(app, FS_PANEL_SPARTAN);
		app->live_ui.active_tab = FS_LIVE_TAB_CUSTOMIZE;
		app->live_ui.custom_subtab = 2;
		app->live_ui.season_cat_tab = 5;
		app->live_ui.season_page = 0;
		fs_audio_play(&app->audio, FS_SFX_BLADE);
	}
	else if (act->kind == FS_V4_ACT_TOGGLE_FIRETEAM)
	{
		fs_switch_hub_panel(app, app->hub_panel == FS_PANEL_FIRETEAM ? FS_PANEL_PLAY : FS_PANEL_FIRETEAM);
	}
	else if (act->kind == FS_V4_ACT_CANCEL_AUTO_JOIN)
	{
		app->social_v4.pending_join_slug[0] = '\0';
		app->social_v4.pending_join_token[0] = '\0';
		app->social_v4.pending_join_pack_count = 0;
		app->social_v4.pending_join_total = 0;
		app->social_v4.deferred_join_pending = 0;
		app->social_v4.pending_launch_ready = 0;
		fs_show_toast(app, "Cancelled pending modded lobby auto-join.");
	}
	else if (act->kind == FS_V4_ACT_TOAST && act->str_arg[0])
		fs_show_toast(app, act->str_arg);
}

static void launch_custom_game(struct fs_app *app, int cg_idx)
{
	const struct fs_custom_game *cg;
	char err[256] = "";
	unsigned long host_pid = 0;

	if (cg_idx < 0 || cg_idx >= app->custom_games.count) return;
	cg = &app->custom_games.items[cg_idx];
	if (fs_faberlive_guide_is_open())
		fs_guide_close(app);
	/* Presence strictly reports "Custom" (no tracking/achievements) */
	fs_faberlive_set_presence(&app->live, "custom", "Custom", 1);
#ifdef _WIN32
	host_pid = app->overlay_host_pid;
#endif
	if (!fs_session_start_custom(&app->session, cg, host_pid, err, sizeof(err)))
	{
		fs_faberlive_set_presence(&app->live, "faberonline", "In FaberOnline Hub", 0);
		if (err[0]) fs_show_toast(app, err);
		return;
	}

	app->overlay_mode = 1;
	app->overlay_visible = 0;
	app->overlay_ed_idx = -1;
	app->live.suppress_auto_heartbeat = 0;
	app->live_ui.overlay_active = 1;
	app->live_ui.overlay_ed_idx = -1;
	app->live_ui.overlay_is_external = 1;
	snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", "Custom");
#ifdef _WIN32
	if (app->ev_overlay_toggle) ResetEvent(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) ResetEvent(app->ev_overlay_guide);
	if (app->ev_overlay_service_record) ResetEvent(app->ev_overlay_service_record);
	if (app->ev_overlay_emblem) ResetEvent(app->ev_overlay_emblem);
	if (app->ev_legacy_toggle) ResetEvent(app->ev_legacy_toggle);
	if (app->ev_legacy_guide) ResetEvent(app->ev_legacy_guide);
#endif
	SDL_StopTextInput(app->window);
	overlay_capture_hub_window_state(app);
	app->ov_style_applied = 0;
	SDL_HideWindow(app->window);
}


void fs_compute_chrome_metrics_ex(const struct fs_app *app, float w, float h, int hub_panel, struct fs_chrome_metrics *M)
{
	fs_compute_chrome_metrics_raw(app ? app->active_drawer : 0, app ? app->drawer_anim_t : 0.0f, w, h, hub_panel, M);
}

static void guide_render_to_logical(struct fs_app *app, const SDL_FRect *rc, int *ox, int *oy, int *ow, int *oh)
{
	int lw = 0, lh = 0;
	if (app->window) SDL_GetWindowSize(app->window, &lw, &lh);
	if (lw > 0 && lh > 0 && app->win_w > 0 && app->win_h > 0)
	{
		*ox = (int)(rc->x * (float)lw / (float)app->win_w + 0.5f);
		*oy = (int)(rc->y * (float)lh / (float)app->win_h + 0.5f);
		*ow = (int)(rc->w * (float)lw / (float)app->win_w + 0.5f);
		*oh = (int)(rc->h * (float)lh / (float)app->win_h + 0.5f);
	}
	else
	{
		*ox = (int)(rc->x + 0.5f);
		*oy = (int)(rc->y + 0.5f);
		*ow = (int)(rc->w + 0.5f);
		*oh = (int)(rc->h + 0.5f);
	}
	if (*ow < 64) *ow = 64;
	if (*oh < 64) *oh = 64;
}

void fs_guide_open_or_sync(struct fs_app *app, int do_open)
{
	struct fs_chrome_metrics M;
	float gw, gh;
	int lx = 0, ly = 0, lw = 0, lh = 0;
#ifdef _WIN32
	if (app->overlay_mode && do_open)
		overlay_expand_for_webview(app);
#endif
	gw = (float)(app->overlay_mode && !app->dump_headless && app->ov_mon_w > 0 ? app->ov_mon_w : app->win_w);
	gh = (float)(app->overlay_mode && !app->dump_headless && app->ov_mon_h > 0 ? app->ov_mon_h : app->win_h);
	fs_compute_chrome_metrics(gw, gh, app->overlay_mode ? 0 : app->hub_panel, &M);
	guide_render_to_logical(app, &M.guide_content, &lx, &ly, &lw, &lh);
	if (do_open)
		fs_faberlive_guide_open(&app->live, app->window, lx, ly, lw, lh);
	else
		fs_faberlive_guide_resize(lx, ly, lw, lh, 1);
}

void fs_guide_close(struct fs_app *app)
{
	if (!app) return;
	fs_faberlive_guide_close(&app->live);
#ifdef _WIN32
	if (app->overlay_mode && app->overlay_visible)
		overlay_update_curved_rgn(app);
#endif
}

static const char *edition_mode_badge(int ed_idx)
{
	switch (ed_idx)
	{
	case FS_ED_XBOX:            return "XBOX 2001";
	case FS_ED_FABERCE:         return "FORGE 0x4631";
	case FS_ED_OPENFORGE:       return "MAP STUDIO";
	case FS_ED_SPV3:            return "SPV3 NET v14";
	case FS_ED_STUBBS:          return "STUBBS NET v12";
	case FS_ED_MANTLECS:        return "MODDING TOOL";
	case FS_ED_FABERTHEATER:    return "THEATER TOOL";
	case FS_ED_FABERH2:         return "SUITE H2";
	case FS_ED_FABERH3:         return "SUITE H3";
	case FS_ED_FABERODST:       return "SUITE ODST";
	case FS_ED_FABERHR:         return "SUITE REACH";
	default:                    return "SUITE";
	}
}

static void cycle_overlay_theme(struct fs_app *app)
{
	char msg[128];
	const struct fs_overlay_theme_entry *th;
	fs_overlay_theme_cycle_next(&app->ov_themes);
	th = fs_overlay_theme_active(&app->ov_themes);
	if (th)
	{
		if (app->overlay_mode)
			snprintf(app->cfg.overlay_theme, sizeof(app->cfg.overlay_theme), "%s", th->folder);
		else
			snprintf(app->cfg.hub_theme, sizeof(app->cfg.hub_theme), "%s", th->folder);
		fs_config_save(&app->cfg, app->toml_path);
		apply_active_hub_theme(app);
		fs_art_clear_text_cache(&app->art);
		snprintf(msg, sizeof(msg), "%s theme set to %s", app->overlay_mode ? "Overlay" : "Hub", th->name);
		fs_show_toast(app, msg);
	}
}

static void open_custom_game_modal(struct fs_app *app, int edit_idx)
{
	app->cg_modal_open = 1;
	app->cg_edit_idx = edit_idx;
	app->cg_focus = 1;
	if (edit_idx >= 0 && edit_idx < app->custom_games.count)
	{
		app->cg_draft = app->custom_games.items[edit_idx];
	}
	else
	{
		memset(&app->cg_draft, 0, sizeof(app->cg_draft));
		snprintf(app->cg_draft.description, sizeof(app->cg_draft.description), "Custom PC Shortcut (Overlay Only)");
		snprintf(app->cg_draft.solid_color, sizeof(app->cg_draft.solid_color), "#1C3B5E");
		app->cg_draft.artwork_mode = FS_CUSTOM_ART_PRESET;
		app->cg_draft.preset_id = 0;
	}
	SDL_StartTextInput(app->window);
}

static void render_card_status_pill(struct fs_app *app, int ed_idx, float x, float y, float cs, unsigned char ar, unsigned char ag, unsigned char ab)
{
	const struct fs_theme_palette *T = fs_art_get_theme(&app->art);
	const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
	const struct fs_edition_runtime *r = &app->rt[ed_idx];
	int ready = (r->exe_present && r->data_ready);
	const char *pill = ready ? "READY" : (!r->exe_present ? ((ed->is_external || (ed->github_repo && ed->github_repo[0])) ? "UNINSTALLED" : "MISSING EXE") : "SETUP MAPS");
	unsigned char pr = ready ? 34 : 245;
	unsigned char pg = ready ? 197 : 166;
	unsigned char pb = ready ? 94 : 35;
	if (fs_edition_is_wip(ed_idx))
	{
		pill = "WIP";
		pr = 245; pg = 166; pb = 35;
	}
	else if ((ed->is_external || (ed->github_repo && ed->github_repo[0])) && !r->exe_present)
	{
		pr = T->mut_r; pg = T->mut_g; pb = T->mut_b;
	}
	else if (r->update_available)
	{
		pill = "UPDATE READY";
		pr = ar; pg = ag; pb = ab;
	}
	fs_art_draw_pill(&app->art, x, y, 114.0f * cs, 22.0f * cs, pill,
		T->chrome_r, T->chrome_g, T->chrome_b, 230, pr, pg, pb, 215, pr, pg, pb, 1, fs_sc_px(10.0f, cs));
}

struct fs_play_grid
{
	int cols;
	int vis_rows;
	int cap;
	float list_w;
	float det_x;
	float det_w;
	float add_btn_h;
	float list_h;
	float col_gap;
	float row_gap;
	float cell_w;
	float cell_h;
	float pad;
};

static void compute_play_grid_layout(const struct fs_chrome_metrics *M, int total_items, struct fs_play_grid *G)
{
	float s = M->s;
	float cw = M->hub_content.w;
	float ch = M->hub_content.h;
	int need_rows;

	memset(G, 0, sizeof(*G));
	G->pad = floorf(7.0f * s);
	G->col_gap = floorf(6.0f * s);
	G->row_gap = floorf(6.0f * s);
	G->add_btn_h = floorf(32.0f * s);
	G->list_h = ch - G->add_btn_h - floorf(8.0f * s);

	G->cols = (cw >= 820.0f * s) ? 2 : 1;
	if (G->cols == 2)
	{
		G->list_w = floorf(cw * 0.39f);
		if (G->list_w < 368.0f * s) G->list_w = floorf(368.0f * s);
		if (G->list_w > 460.0f * s) G->list_w = floorf(460.0f * s);
	}
	else
	{
		G->list_w = floorf(cw * 0.30f);
		if (G->list_w < 210.0f * s) G->list_w = floorf(210.0f * s);
	}
	G->det_x = M->hub_content.x + G->list_w + floorf(12.0f * s);
	G->det_w = cw - G->list_w - floorf(12.0f * s);
	G->cell_w = floorf((G->list_w - G->pad * 2.0f - (float)(G->cols - 1) * G->col_gap) / (float)G->cols);

	/* Fit all primary items vertically with zero scrolling whenever reasonable */
	need_rows = (total_items > 0) ? ((total_items + G->cols - 1) / G->cols) : 1;
	if (need_rows < 5) need_rows = 5;
	G->cell_h = floorf((G->list_h - G->pad * 2.0f - (float)(need_rows - 1) * G->row_gap) / (float)need_rows);
	if (G->cell_h > floorf(60.0f * s)) G->cell_h = floorf(60.0f * s);
	if (G->cell_h < floorf(44.0f * s)) G->cell_h = floorf(44.0f * s);
	G->vis_rows = (int)((G->list_h - G->pad * 2.0f + G->row_gap) / (G->cell_h + G->row_gap));
	if (G->vis_rows < 1) G->vis_rows = 1;
	G->cap = G->vis_rows * G->cols;
}

static int is_halo_unified_row(int ed_idx)
{
	return (ed_idx == FS_ED_FABERCE ||
		ed_idx == FS_ED_FABERH2 ||
		ed_idx == FS_ED_FABERH3 ||
		ed_idx == FS_ED_FABERODST ||
		ed_idx == FS_ED_FABERHR) ? 1 : 0;
}

static int resolve_play_card_ed_idx(const struct fs_app *app, int row_ed_idx)
{
	if (row_ed_idx == FS_ED_FABERCE && app)
	{
		if (_stricmp(app->cfg.ce_play_variant, "xbox") == 0)
			return FS_ED_XBOX;
		if (_stricmp(app->cfg.ce_play_variant, "openforge") == 0)
			return FS_ED_OPENFORGE;
	}
	return row_ed_idx;
}

static int build_play_rows(const struct fs_app *app, struct fs_play_row *out_rows, int max_rows)
{
	static const int k_halo_order[5] = {
		FS_ED_FABERCE, FS_ED_FABERH2, FS_ED_FABERH3, FS_ED_FABERODST, FS_ED_FABERHR
	};
	static const int k_other_order[2] = { FS_ED_SPV3, FS_ED_STUBBS };
	int i, n = 0;

	/* 1. Five unified single-button Halo titles (exact user-requested order) */
	for (i = 0; i < 5 && n < max_rows; i++)
	{
		int ed_idx = k_halo_order[i];
		if (ed_idx == FS_ED_FABERCE || fs_edition_is_visible(ed_idx, &app->cfg))
		{
			out_rows[n].kind = 0;
			out_rows[n].idx = ed_idx;
			n++;
		}
	}

	/* 2. SPV3.4 & Stubbs the Zombie directly below Halo collection */
	for (i = 0; i < 2 && n < max_rows; i++)
	{
		int ed_idx = k_other_order[i];
		if (fs_edition_is_visible(ed_idx, &app->cfg))
		{
			out_rows[n].kind = 0;
			out_rows[n].idx = ed_idx;
			n++;
		}
	}

	/* 3. Tools row: Mantle CS | Faber Theater side-by-side */
	if (n < max_rows && fs_edition_is_visible(FS_ED_MANTLECS, &app->cfg))
	{
		out_rows[n].kind = 0;
		out_rows[n].idx = FS_ED_MANTLECS;
		n++;
	}
	if (n < max_rows && fs_edition_is_visible(FS_ED_FABERTHEATER, &app->cfg))
	{
		out_rows[n].kind = 0;
		out_rows[n].idx = FS_ED_FABERTHEATER;
		n++;
	}

	/* 4. User custom .exe shortcuts */
	for (i = 0; i < app->custom_games.count && n < max_rows; i++)
	{
		out_rows[n].kind = 1;
		out_rows[n].idx = i;
		n++;
	}
	return n;
}

static void compute_play_row_rects(
	const struct fs_chrome_metrics *M,
	const struct fs_play_row *rows,
	int tot,
	struct fs_play_grid *G,
	SDL_FRect *out_rects)
{
	float s = M->s;
	float cx = M->hub_content.x;
	float cy = M->hub_content.y;
	float pad, col_gap, row_gap;
	float inner_w, half_w, cur_y;
	float halo_h, other_h, tool_h, cust_h;
	int i;
	int n_halo = 0, n_other = 0, n_tool = 0, n_cust = 0;
	int other_rows, tool_rows, cust_rows;
	float need_h, avail_h, scale_y;

	compute_play_grid_layout(M, tot, G);
	pad = G->pad;
	col_gap = G->col_gap;
	row_gap = floorf(5.0f * s);
	if (row_gap < 2.0f) row_gap = 2.0f;
	inner_w = G->list_w - pad * 2.0f;
	half_w = floorf((inner_w - col_gap) * 0.5f);

	for (i = 0; i < tot; i++)
	{
		if (rows[i].kind == 0)
		{
			if (is_halo_unified_row(rows[i].idx)) n_halo++;
			else if (rows[i].idx == FS_ED_SPV3 || rows[i].idx == FS_ED_STUBBS) n_other++;
			else if (rows[i].idx == FS_ED_MANTLECS || rows[i].idx == FS_ED_FABERTHEATER) n_tool++;
		}
		else if (rows[i].kind == 1)
		{
			n_cust++;
		}
	}

	other_rows = (n_other + 1) / 2;
	tool_rows = (n_tool + 1) / 2;
	cust_rows = (n_cust + 1) / 2;

	halo_h = floorf(54.0f * s);
	other_h = floorf(48.0f * s);
	tool_h = floorf(46.0f * s);
	cust_h = floorf(42.0f * s);

	avail_h = G->list_h - pad * 2.0f;
	need_h = (float)n_halo * halo_h + (float)other_rows * other_h + (float)tool_rows * tool_h
		+ (float)cust_rows * cust_h;
	{
		int total_rows = n_halo + other_rows + tool_rows + cust_rows;
		float gaps_h = (total_rows > 1) ? (float)(total_rows - 1) * row_gap : 0.0f;
		if (need_h + gaps_h > avail_h && need_h > 1.0f)
		{
			float target_h = avail_h - gaps_h;
			if (target_h < avail_h * 0.5f) target_h = avail_h * 0.5f;
			scale_y = target_h / need_h;
			halo_h = floorf(halo_h * scale_y);
			other_h = floorf(other_h * scale_y);
			tool_h = floorf(tool_h * scale_y);
			cust_h = floorf(cust_h * scale_y);
		}
	}

	cur_y = cy + pad;
	i = 0;
	while (i < tot)
	{
		if (rows[i].kind == 0 && is_halo_unified_row(rows[i].idx))
		{
			out_rects[i].x = cx + pad;
			out_rects[i].y = cur_y;
			out_rects[i].w = inner_w;
			out_rects[i].h = halo_h;
			cur_y += halo_h + row_gap;
			i++;
		}
		else if (rows[i].kind == 0 && (rows[i].idx == FS_ED_SPV3 || rows[i].idx == FS_ED_STUBBS))
		{
			int col = 0;
			while (i < tot && rows[i].kind == 0 && (rows[i].idx == FS_ED_SPV3 || rows[i].idx == FS_ED_STUBBS))
			{
				int two = (col == 1 || (i + 1 < tot && rows[i + 1].kind == 0 && (rows[i + 1].idx == FS_ED_SPV3 || rows[i + 1].idx == FS_ED_STUBBS)));
				out_rects[i].x = cx + pad + (float)col * (half_w + col_gap);
				out_rects[i].y = cur_y;
				out_rects[i].w = two ? half_w : inner_w;
				out_rects[i].h = other_h;
				col++;
				i++;
				if (col == 2) { col = 0; cur_y += other_h + row_gap; }
			}
			if (col > 0) cur_y += other_h + row_gap;
		}
		else if (rows[i].kind == 0 && (rows[i].idx == FS_ED_MANTLECS || rows[i].idx == FS_ED_FABERTHEATER))
		{
			int col = 0;
			while (i < tot && rows[i].kind == 0 && (rows[i].idx == FS_ED_MANTLECS || rows[i].idx == FS_ED_FABERTHEATER))
			{
				int two = (col == 1 || (i + 1 < tot && rows[i + 1].kind == 0 && (rows[i + 1].idx == FS_ED_MANTLECS || rows[i + 1].idx == FS_ED_FABERTHEATER)));
				out_rects[i].x = cx + pad + (float)col * (half_w + col_gap);
				out_rects[i].y = cur_y;
				out_rects[i].w = two ? half_w : inner_w;
				out_rects[i].h = tool_h;
				col++;
				i++;
				if (col == 2) { col = 0; cur_y += tool_h + row_gap; }
			}
			if (col > 0) cur_y += tool_h + row_gap;
		}
		else if (rows[i].kind == 1)
		{
			int col = 0;
			while (i < tot && rows[i].kind == 1)
			{
				int two = (col == 1 || (i + 1 < tot && rows[i + 1].kind == 1));
				out_rects[i].x = cx + pad + (float)col * (half_w + col_gap);
				out_rects[i].y = cur_y;
				out_rects[i].w = two ? half_w : inner_w;
				out_rects[i].h = cust_h;
				col++;
				i++;
				if (col == 2) { col = 0; cur_y += cust_h + row_gap; }
			}
			if (col > 0) cur_y += cust_h + row_gap;
		}
		else
		{
			out_rects[i].x = cx + pad;
			out_rects[i].y = cur_y;
			out_rects[i].w = inner_w;
			out_rects[i].h = tool_h;
			cur_y += tool_h + row_gap;
			i++;
		}
	}
	G->cap = tot;
	G->vis_rows = tot;
	G->cols = 1;
}

static int play_row_is_wip(const struct fs_play_row *row)
{
	return (row && row->kind == 0 && fs_edition_is_wip(row->idx)) ? 1 : 0;
}

static int find_first_selectable_play_row(const struct fs_play_row *rows, int tot)
{
	int i;
	for (i = 0; i < tot; i++)
	{
		if (!play_row_is_wip(&rows[i]))
			return i;
	}
	return 0;
}

static int step_selectable_play_row(const struct fs_play_row *rows, int tot, int cur, int step)
{
	int next = cur + step;
	int dir = (step >= 0) ? 1 : -1;
	if (tot <= 0)
		return 0;
	if (next >= 0 && next < tot && !play_row_is_wip(&rows[next]))
		return next;
	while (next >= 0 && next < tot)
	{
		if (!play_row_is_wip(&rows[next]))
			return next;
		next += dir;
	}
	return cur;
}

static void draw_wireframe_top_btn(
	struct fs_app *app,
	const struct fs_theme_palette *T,
	const SDL_FRect *rc,
	const char *label,
	int active,
	unsigned char ar, unsigned char ag, unsigned char ab,
	float s)
{
	int hov = fs_pt_in(app->mx, app->my, rc->x, rc->y, rc->w, rc->h);
	int px = fs_sc_px(11.0f, s);
	float rad = floorf(8.0f * s);
	int tw;
	float tx, ty, dot_r = 3.0f * s;
	float content_x = rc->x;
	float content_w = rc->w;
	unsigned char top_r = active ? 46 : (hov ? 56 : 38);
	unsigned char top_g = active ? 62 : (hov ? 72 : 50);
	unsigned char top_b = active ? 82 : (hov ? 94 : 68);
	unsigned char bot_r = active ? 28 : (hov ? 36 : 24);
	unsigned char bot_g = active ? 40 : (hov ? 48 : 34);
	unsigned char bot_b = active ? 54 : (hov ? 64 : 48);
	(void)T;

	/* Harmonized dark brushed-slate top-bar glass button with accent dot & rim (no clashing neon blocks!) */
	if (active)
	{
		top_r = fs_mix_u8_local(top_r, ar, 0.22f);
		top_g = fs_mix_u8_local(top_g, ag, 0.22f);
		top_b = fs_mix_u8_local(top_b, ab, 0.22f);
		bot_r = fs_mix_u8_local(bot_r, ar, 0.14f);
		bot_g = fs_mix_u8_local(bot_g, ag, 0.14f);
		bot_b = fs_mix_u8_local(bot_b, ab, 0.14f);
		content_x += 10.0f * s;
		content_w -= 10.0f * s;
	}
	while (px > 10 && fs_art_measure_text(&app->art, FS_FONT_BOLD, px, label) > (int)(content_w - 10.0f * s))
		px--;
	tw = fs_art_measure_text(&app->art, FS_FONT_BOLD, px, label);
	tx = content_x + (content_w - (float)tw) * 0.5f;
	if (tx < content_x + 4.0f * s) tx = content_x + 4.0f * s;
	ty = rc->y + (rc->h - (float)px) * 0.5f - 1.0f * s;

	fs_art_draw_shadow(&app->art, rc->x, rc->y, rc->w, rc->h, 5.0f, rad, 88);
	fs_art_draw_rounded_vgrad(&app->art, rc->x, rc->y, rc->w, rc->h, rad,
		top_r, top_g, top_b, 248, bot_r, bot_g, bot_b, 250);
	fs_art_draw_rounded_top_gloss(&app->art, rc->x + 1.0f, rc->y + 1.0f, rc->w - 2.0f, rc->h - 2.0f, rad > 1.0f ? rad - 1.0f : rad, 0.48f,
		255, 255, 255, hov ? 46 : 26, 0);
	fs_art_draw_rounded_outline(&app->art, rc->x, rc->y, rc->w, rc->h, rad,
		(active || hov) ? ar : 138, (active || hov) ? ag : 162, (active || hov) ? ab : 190,
		(active || hov) ? 235 : 195);

	if (active)
	{
		float dx = tx - 8.0f * s;
		float dy = rc->y + rc->h * 0.5f;
		if (dx < rc->x + 10.0f * s) dx = rc->x + 10.0f * s;
		fs_art_draw_rounded_box(&app->art, dx - dot_r, dy - dot_r, dot_r * 2.0f, dot_r * 2.0f, dot_r, ar, ag, ab, 255);
	}
	fs_art_draw_text(&app->art, FS_FONT_BOLD, label, tx, ty + 1.0f, px, 0, 0, 0, 190, content_w - 6.0f * s);
	fs_art_draw_text(&app->art, FS_FONT_BOLD, label, tx, ty, px, 245, 250, 255, 255, content_w - 6.0f * s);
}

static int resolve_map_launch_edition(const struct fs_app *app)
{
	struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
	int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
	static const int k_pref[3] = { FS_ED_FABERCE, FS_ED_OPENFORGE, FS_ED_XBOX };
	int i;
	if (app->selected_list_idx >= 0 && app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 0)
	{
		int ed_idx = rows[app->selected_list_idx].idx;
		if (ed_idx != FS_ED_MANTLECS && ed_idx != FS_ED_FABERTHEATER && app->rt[ed_idx].exe_present && app->rt[ed_idx].data_ready)
			return ed_idx;
	}
	for (i = 0; i < 3; i++)
	{
		int ed_idx = k_pref[i];
		if (app->rt[ed_idx].exe_present && app->rt[ed_idx].data_ready)
			return ed_idx;
	}
	return FS_ED_FABERCE;
}

static void launch_map_in_edition(struct fs_app *app, const char *map_name, int open_forge)
{
	char args[128];
	int ed_idx;
	if (!map_name || !map_name[0]) return;
	if (open_forge)
	{
		if (app->rt[FS_ED_OPENFORGE].exe_present && app->rt[FS_ED_OPENFORGE].data_ready)
		{
			ed_idx = FS_ED_OPENFORGE;
			snprintf(args, sizeof(args), "+map %s", map_name);
		}
		else
		{
			ed_idx = FS_ED_FABERCE;
			snprintf(args, sizeof(args), "--forge-menu +map %s", map_name);
		}
	}
	else
	{
		ed_idx = resolve_map_launch_edition(app);
		snprintf(args, sizeof(args), "+map %s", map_name);
	}
	fs_audio_play(&app->audio, FS_SFX_LAUNCH);
	launch_edition_full(app, ed_idx, args, NULL);
}

static void execute_palette_item(struct fs_app *app, const struct fs_palette_item *it);

static void dispatch_overlay_nav_action(struct fs_app *app, int act, const char *toast)
{
	if (act == FS_GUIDE_ACT_RESUME)
	{
		overlay_hide(app);
	}
	else if (act == FS_GUIDE_ACT_RETURN_HUB)
	{
		overlay_hide(app);
		fs_show_toast(app, "Press F9 on the game menu or close the game to return to FaberOnline Hub.");
	}
	else if (act == FS_GUIDE_ACT_WEB_GUIDE)
	{
		fs_guide_open_or_sync(app, 1);
	}
	else if (act == FS_GUIDE_ACT_SUB_TOGGLED)
	{
#ifdef _WIN32
		overlay_update_curved_rgn(app);
#endif
		fs_audio_play(&app->audio, app->live_ui.guide_sub_open ? FS_SFX_GUIDE_OPEN : FS_SFX_GUIDE_CLOSE);
	}
	else if (act == FS_GUIDE_ACT_THEME_CHANGED)
	{
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		if (toast && toast[0]) fs_show_toast(app, toast);
	}
	else if (act == FS_GUIDE_ACT_TOAST && toast && toast[0])
	{
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		fs_show_toast(app, toast);
	}
	else
	{
		fs_audio_play(&app->audio, FS_SFX_CLICK);
	}
}

static void handle_gamepad_nav(struct fs_app *app, int btn)
{
	if (!app) return;
	app->gamepad_active = 1;

	if (app->overlay_mode && app->overlay_visible && !fs_faberlive_guide_is_open())
	{
		int cmd = -1;
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP) cmd = FS_NAV_UP;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN) cmd = FS_NAV_DOWN;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT) cmd = FS_NAV_LEFT;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) cmd = FS_NAV_RIGHT;
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH) cmd = FS_NAV_ACCEPT;
		else if (btn == SDL_GAMEPAD_BUTTON_EAST) cmd = FS_NAV_BACK;
		else if (btn == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) cmd = FS_NAV_LB;
		else if (btn == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) cmd = FS_NAV_RB;
		else if (btn == SDL_GAMEPAD_BUTTON_NORTH) cmd = FS_NAV_Y_HUB;
		else if (btn == SDL_GAMEPAD_BUTTON_WEST) cmd = FS_NAV_X_WEB;
		if (cmd >= 0)
		{
			char toast[192] = "";
			int act = fs_live_ui_handle_guide_nav(&app->live_ui, &app->live, &app->ov_themes,
				&app->packs, &app->cfg, app->toml_path, cmd, toast, sizeof(toast));
			dispatch_overlay_nav_action(app, act, toast);
		}
		return;
	}

	if (btn == SDL_GAMEPAD_BUTTON_NORTH)
	{
		if (app->palette.open)
		{
			fs_palette_close(&app->palette);
			SDL_StopTextInput(app->window);
		}
		else if (!app->overlay_mode)
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			fs_palette_open(&app->palette);
			fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
			SDL_StartTextInput(app->window);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_EAST)
	{
		if (app->palette.open) { fs_palette_close(&app->palette); SDL_StopTextInput(app->window); }
		else if (fs_faberlive_guide_is_open()) fs_guide_close(app);
		else if (app->onboarding.open)
		{
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
		}
		else if (app->cg_modal_open) { app->cg_modal_open = 0; app->cg_focus = 0; SDL_StopTextInput(app->window); }
		else if (app->overlay_mode && app->overlay_visible) overlay_hide(app);
		else if (app->active_drawer != 0) fs_toggle_drawer(app, 0);
		else if (app->screen != FS_SCREEN_MAIN) app->screen = FS_SCREEN_MAIN;
		return;
	}
	if (app->overlay_mode)
		return;
	if (app->palette.open)
	{
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP) fs_palette_move_sel(&app->palette, -1);
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN) fs_palette_move_sel(&app->palette, 1);
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH && app->palette.selected_idx >= 0 && app->palette.selected_idx < app->palette.count)
			execute_palette_item(app, &app->palette.items[app->palette.selected_idx]);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_WEST)
	{
		fs_switch_hub_panel(app, app->hub_panel == FS_PANEL_FIRETEAM ? FS_PANEL_PLAY : FS_PANEL_FIRETEAM);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_START)
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		fs_toggle_drawer(app, 2);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_BACK)
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		fs_toggle_drawer(app, 1);
		return;
	}
	if (app->active_drawer == 2)
	{
		if (btn == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
		{
			app->setup.view_mode = (app->setup.view_mode == 0) ? 1 : (app->setup.view_mode == 1 ? 2 : 0);
			fs_audio_play(&app->audio, FS_SFX_BLADE_LEFT);
			return;
		}
		if (btn == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
		{
			app->setup.view_mode = (app->setup.view_mode == 0) ? 2 : (app->setup.view_mode == 2 ? 1 : 0);
			fs_audio_play(&app->audio, FS_SFX_BLADE_RIGHT);
			return;
		}
	}
	if (app->active_drawer == 1 && btn == SDL_GAMEPAD_BUTTON_SOUTH)
	{
		fs_downloads_check_installed_async(&app->downloads, app->rt, (_stricmp(app->cfg.mantlecs_channel, "beta") == 0));
		fs_show_toast(app, "Checking installed updates...");
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
	{
		if (app->hub_panel > 0) fs_switch_hub_panel(app, app->hub_panel - 1);
		else fs_switch_hub_panel(app, FS_HUB_PANEL_COUNT - 1);
		return;
	}
	if (btn == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
	{
		fs_switch_hub_panel(app, (app->hub_panel + 1) % FS_HUB_PANEL_COUNT);
		return;
	}
	if (app->active_drawer == 2 && app->setup.view_mode == 0)
	{
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT && (app->setup.health_focus % 3) > 0) app->setup.health_focus--;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT && (app->setup.health_focus % 3) < 2) app->setup.health_focus++;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP && app->setup.health_focus >= 3) app->setup.health_focus -= 3;
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN && app->setup.health_focus < 3) app->setup.health_focus += 3;
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH)
		{
			int res = fs_setup_activate_health_card(&app->setup, app->setup.health_focus, 0,
				app->suite_root, app->toml_path, &app->cfg, app->rt);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			if (res == 2) { app->active_drawer = 0; open_custom_game_modal(app, -1); }
			else if (res) fs_rebuild_visible_list(app);
		}
		return;
	}
	if (app->hub_panel == FS_PANEL_PLAY)
	{
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		struct fs_play_grid G;
		struct fs_chrome_metrics M;
		fs_compute_chrome_metrics((float)app->win_w, (float)app->win_h, app->hub_panel, &M);
		compute_play_grid_layout(&M, tot, &G);
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP && app->selected_list_idx >= G.cols)
		{
			int nxt = step_selectable_play_row(rows, tot, app->selected_list_idx, -G.cols);
			if (nxt != app->selected_list_idx)
			{
				app->selected_list_idx = nxt;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN && app->selected_list_idx + G.cols < tot)
		{
			int nxt = step_selectable_play_row(rows, tot, app->selected_list_idx, G.cols);
			if (nxt != app->selected_list_idx)
			{
				app->selected_list_idx = nxt;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT && app->selected_list_idx > 0)
		{
			int nxt = step_selectable_play_row(rows, tot, app->selected_list_idx, -1);
			if (nxt != app->selected_list_idx)
			{
				app->selected_list_idx = nxt;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT && app->selected_list_idx + 1 < tot)
		{
			int nxt = step_selectable_play_row(rows, tot, app->selected_list_idx, 1);
			if (nxt != app->selected_list_idx)
			{
				app->selected_list_idx = nxt;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (btn == SDL_GAMEPAD_BUTTON_SOUTH && app->selected_list_idx >= 0 && app->selected_list_idx < tot)
		{
			if (rows[app->selected_list_idx].kind == 0)
				launch_edition_by_id(app, resolve_play_card_ed_idx(app, rows[app->selected_list_idx].idx));
			else if (rows[app->selected_list_idx].kind == 1)
				launch_custom_game(app, rows[app->selected_list_idx].idx);
		}
		return;
	}
	if (app->hub_panel == FS_PANEL_SPARTAN)
	{
		static const int k_sp_tabs[5] = { FS_LIVE_TAB_PROFILE, FS_LIVE_TAB_CUSTOMIZE, FS_LIVE_TAB_STATS, FS_LIVE_TAB_FRIENDS, FS_LIVE_TAB_CHAT };
		int ti = 0, k;
		for (k = 0; k < 5; k++) if (app->live_ui.active_tab == k_sp_tabs[k]) { ti = k; break; }
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT) { app->live_ui.active_tab = k_sp_tabs[(ti + 4) % 5]; fs_audio_play(&app->audio, FS_SFX_BLADE_LEFT); return; }
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) { app->live_ui.active_tab = k_sp_tabs[(ti + 1) % 5]; fs_audio_play(&app->audio, FS_SFX_BLADE_RIGHT); return; }
	}
	if (app->hub_panel == FS_PANEL_FIRETEAM)
	{
		if (btn == SDL_GAMEPAD_BUTTON_SOUTH)
		{
			if (!app->social_v4.party_id[0])
			{
				fs_show_toast(app, "Created Fireteam party!");
#ifdef _WIN32
				if (!app->social_v4.preview_mode)
				{
					if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
					snprintf(app->social_v4.post_p1, sizeof(app->social_v4.post_p1), "faberce");
					if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
					InterlockedExchange(&app->social_v4.req_post_kind, 3);
					if (app->social_v4.ev) SetEvent((HANDLE)app->social_v4.ev);
				}
#endif
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
			return;
		}
		if (btn == SDL_GAMEPAD_BUTTON_WEST && app->social_v4.party_id[0])
		{
			SDL_SetClipboardText(app->social_v4.party_id);
			fs_show_toast(app, "Copied Fireteam invite code!");
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			return;
		}
	}
	if (app->hub_panel == FS_PANEL_WORKSHOP)
	{
		if (btn == SDL_GAMEPAD_BUTTON_DPAD_UP && app->workshop_subtab > 0)
		{
			app->workshop_subtab--;
			fs_audio_play(&app->audio, FS_SFX_BLADE_LEFT);
		}
		else if (btn == SDL_GAMEPAD_BUTTON_DPAD_DOWN && app->workshop_subtab < 4)
		{
			app->workshop_subtab++;
			if (app->workshop_subtab == 2 && app->theme_ws.tab == FS_TW_TAB_SUBMIT)
				app->theme_ws.tab = FS_TW_TAB_COMMUNITY;
			else if (app->workshop_subtab == 3)
				app->theme_ws.tab = FS_TW_TAB_SUBMIT;
			fs_audio_play(&app->audio, FS_SFX_BLADE_RIGHT);
		}
	}
}

static void execute_palette_item(struct fs_app *app, const struct fs_palette_item *it)
{
	char toast_msg[192] = "";
	fs_palette_close(&app->palette);
	SDL_StopTextInput(app->window);
	if (!it) return;
	fs_audio_play(&app->audio, FS_SFX_CLICK);
	if (it->kind == FS_PAL_EDITION)
	{
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		int tot, ri;
		if (fs_edition_is_wip(it->idx))
		{
			fs_show_toast(app, "Work in progress - not available yet.");
			return;
		}
		app->play_subtab = 0;
		fs_switch_hub_panel(app, FS_PANEL_PLAY);
		tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		for (ri = 0; ri < tot; ri++)
		{
			if (rows[ri].kind == 0 && rows[ri].idx == it->idx)
			{
				app->selected_list_idx = ri;
				break;
			}
		}
		if (it->idx >= 0 && it->idx < FS_EDITION_COUNT &&
			app->rt[it->idx].exe_present && app->rt[it->idx].data_ready)
		{
			fs_audio_play(&app->audio, FS_SFX_LAUNCH);
			launch_edition_by_id(app, it->idx);
		}
		else
		{
			fs_show_toast(app, "Selected edition in PLAY.");
		}
	}
	else if (it->kind == FS_PAL_MAP)
	{
		if (it->idx >= 0 && it->idx < app->map_vault.count)
			launch_map_in_edition(app, app->map_vault.items[it->idx].scenario_name, 0);
	}
	else if (it->kind == FS_PAL_LOADOUT)
	{
		if (fs_loadouts_apply(&app->loadouts, it->idx, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			fs_show_toast(app, toast_msg);
		fs_switch_hub_panel(app, FS_PANEL_PLAY);
	}
	else if (it->kind == FS_PAL_LOBBY)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		act.kind = FS_V4_ACT_JOIN_LOBBY;
		act.int_arg = it->idx;
		handle_v4_action(app, &act);
	}
	else if (it->kind == FS_PAL_FRIEND)
	{
		fs_switch_hub_panel(app, FS_PANEL_SPARTAN);
		app->live_ui.active_tab = FS_LIVE_TAB_FRIENDS;
	}
	else if (it->kind == FS_PAL_CMD)
	{
		if (it->idx == FS_PAL_CMD_DOWNLOADS) fs_toggle_drawer(app, 1);
		else if (it->idx == FS_PAL_CMD_HEALTH) fs_toggle_drawer(app, 2);
		else if (it->idx == FS_PAL_CMD_THEME)
		{
			cycle_overlay_theme(app);
		}
		else if (it->idx == FS_PAL_CMD_HOST)
			fs_switch_hub_panel(app, FS_PANEL_LOBBIES);
		else if (it->idx == FS_PAL_CMD_FIRETEAM)
		{
			fs_switch_hub_panel(app, app->hub_panel == FS_PANEL_FIRETEAM ? FS_PANEL_PLAY : FS_PANEL_FIRETEAM);
		}
		else if (it->idx == FS_PAL_CMD_CREDITS)
		{
			app->credits.tab = 0;
			app->credits.scroll = 0;
			app->screen = FS_SCREEN_CREDITS;
		}
		else if (it->idx == FS_PAL_CMD_LICENSES)
		{
			app->credits.tab = 5;
			app->credits.scroll = 0;
			app->screen = FS_SCREEN_CREDITS;
		}
		else if (it->idx == FS_PAL_CMD_GITHUB)
		{
			app->credits.tab = 6;
			app->credits.scroll = 0;
			app->screen = FS_SCREEN_CREDITS;
		}
		else if (it->idx == FS_PAL_CMD_BUG_REPORT)
		{
			fs_bug_report_open(&app->bug_report, FS_ED_FABERCE, 0, NULL, app->suite_root, app->rt, "SDL3", app->cfg.hub_theme);
			app->screen = FS_SCREEN_BUG_REPORT;
			SDL_StartTextInput(app->window);
		}
	}
}

static int ng_import_job_kind(int ed_idx)
{
	switch (ed_idx)
	{
	case FS_ED_FABERH2:   return FS_JOB_H2_ISO;
	case FS_ED_FABERH3:   return FS_JOB_H3_ISO;
	case FS_ED_FABERODST: return FS_JOB_ODST_ISO;
	case FS_ED_FABERHR:   return FS_JOB_HR_ISO;
	default:              return FS_JOB_NONE;
	}
}

struct fs_build_option
{
	const char *label;
	const char *sub;
	const char *variant_val;
	int target_ed_idx;
	int is_clean_beta;
	int is_wip;
	unsigned char ar, ag, ab;
};

static int get_game_build_options(
	const struct fs_app *app,
	int row_ed_idx,
	struct fs_build_option out_opts[3],
	int *out_active_idx)
{
	int count = 0;
	int active = 0;
	int h3_clean_avail = 0;
	int odst_clean_avail = 0;
	int h3_decomp_avail = 0;
	int odst_decomp_avail = 0;
	int hr_decomp_avail = 0;

	if (out_active_idx) *out_active_idx = 0;
	if (!app || !out_opts) return 0;

	switch (row_ed_idx)
	{
	case FS_ED_FABERCE:
		count = 3;
		out_opts[0].label = "FABERCE";
		out_opts[0].sub = "Multiplayer Forge, Firefight & AI";
		out_opts[0].variant_val = "faberce";
		out_opts[0].target_ed_idx = FS_ED_FABERCE;
		out_opts[0].is_clean_beta = 0;
		out_opts[0].is_wip = 0;
		out_opts[0].ar = 245; out_opts[0].ag = 166; out_opts[0].ab = 35;

		out_opts[1].label = "XBOX VERSION";
		out_opts[1].sub = "Authentic 2001 Campaign & Splitscreen";
		out_opts[1].variant_val = "xbox";
		out_opts[1].target_ed_idx = FS_ED_XBOX;
		out_opts[1].is_clean_beta = 0;
		out_opts[1].is_wip = 0;
		out_opts[1].ar = 34; out_opts[1].ag = 197; out_opts[1].ab = 94;

		out_opts[2].label = "OPENFORGE";
		out_opts[2].sub = "Custom Map Studio & .OFPACK Builder";
		out_opts[2].variant_val = "openforge";
		out_opts[2].target_ed_idx = FS_ED_OPENFORGE;
		out_opts[2].is_clean_beta = 0;
		out_opts[2].is_wip = 0;
		out_opts[2].ar = 56; out_opts[2].ag = 189; out_opts[2].ab = 248;

		if (_stricmp(app->cfg.ce_play_variant, "xbox") == 0) active = 1;
		else if (_stricmp(app->cfg.ce_play_variant, "openforge") == 0) active = 2;
		else active = 0;
		break;

	case FS_ED_FABERH2:
		count = 2;
		out_opts[0].label = "FABERH2";
		out_opts[0].sub = "Native Decomp (60 FPS + Interp)";
		out_opts[0].variant_val = "faberh2";
		out_opts[0].target_ed_idx = FS_ED_FABERH2;
		out_opts[0].is_clean_beta = 0;
		out_opts[0].is_wip = 0;
		out_opts[0].ar = 72; out_opts[0].ag = 168; out_opts[0].ab = 255;

		out_opts[1].label = "XBOX VERSION";
		out_opts[1].sub = "Authentic 2004 (30 FPS / Stock FOV)";
		out_opts[1].variant_val = "xbox";
		out_opts[1].target_ed_idx = FS_ED_FABERH2;
		out_opts[1].is_clean_beta = 0;
		out_opts[1].is_wip = 0;
		out_opts[1].ar = 34; out_opts[1].ag = 197; out_opts[1].ab = 94;

		active = (_stricmp(app->cfg.h2_play_variant, "xbox") == 0) ? 1 : 0;
		break;

	case FS_ED_FABERH3:
		h3_clean_avail = fs_edition_clean_beta_available(FS_ED_FABERH3, app->suite_root, NULL, 0);
		h3_decomp_avail = fs_edition_decomp_available(FS_ED_FABERH3, app->suite_root, NULL, 0);
		count = 3;
		out_opts[0].label = "FABERH3";
		out_opts[0].sub = "Enhanced Native Port (Vulkan)";
		out_opts[0].variant_val = "faberh3";
		out_opts[0].target_ed_idx = FS_ED_FABERH3;
		out_opts[0].is_clean_beta = 0;
		out_opts[0].is_wip = 0;
		out_opts[0].ar = 235; out_opts[0].ag = 178; out_opts[0].ab = 52;

		out_opts[1].label = "XBOX 360 VERSION";
		out_opts[1].sub = h3_clean_avail ? "FaberBlam360 Xbox 360 (MIT)" : "Not staged yet";
		out_opts[1].variant_val = "xbox360";
		out_opts[1].target_ed_idx = FS_ED_FABERH3;
		out_opts[1].is_clean_beta = 1;
		out_opts[1].is_wip = h3_clean_avail ? 0 : 1;
		out_opts[1].ar = 26; out_opts[1].ag = 186; out_opts[1].ab = 168;

		out_opts[2].label = "FABERBLAM DECOMP";
		out_opts[2].sub = h3_decomp_avail ? "Clean-Room MIT Native (Vulkan)" : "Not staged yet";
		out_opts[2].variant_val = "decomp";
		out_opts[2].target_ed_idx = FS_ED_FABERH3;
		out_opts[2].is_clean_beta = 0;
		out_opts[2].is_wip = h3_decomp_avail ? 0 : 1;
		out_opts[2].ar = 56; out_opts[2].ag = 217; out_opts[2].ab = 255;

		if (_stricmp(app->cfg.h3_play_variant, "decomp") == 0) active = 2;
		else if (app->cfg.h3_clean_beta || _stricmp(app->cfg.h3_play_variant, "xbox360") == 0) active = 1;
		else active = 0;
		break;

	case FS_ED_FABERODST:
		odst_clean_avail = fs_edition_clean_beta_available(FS_ED_FABERODST, app->suite_root, NULL, 0);
		odst_decomp_avail = fs_edition_decomp_available(FS_ED_FABERODST, app->suite_root, NULL, 0);
		count = 3;
		out_opts[0].label = "FABERODST";
		out_opts[0].sub = "Enhanced Native Port (Vulkan)";
		out_opts[0].variant_val = "faberodst";
		out_opts[0].target_ed_idx = FS_ED_FABERODST;
		out_opts[0].is_clean_beta = 0;
		out_opts[0].is_wip = 0;
		out_opts[0].ar = 245; out_opts[0].ag = 196; out_opts[0].ab = 48;

		out_opts[1].label = "XBOX 360 VERSION";
		out_opts[1].sub = odst_clean_avail ? "FaberBlam360 Xbox 360 (MIT)" : "Not staged yet";
		out_opts[1].variant_val = "xbox360";
		out_opts[1].target_ed_idx = FS_ED_FABERODST;
		out_opts[1].is_clean_beta = 1;
		out_opts[1].is_wip = odst_clean_avail ? 0 : 1;
		out_opts[1].ar = 26; out_opts[1].ag = 186; out_opts[1].ab = 168;

		out_opts[2].label = "FABERBLAM DECOMP";
		out_opts[2].sub = odst_decomp_avail ? "Clean-Room MIT Native (Vulkan)" : "Not staged yet";
		out_opts[2].variant_val = "decomp";
		out_opts[2].target_ed_idx = FS_ED_FABERODST;
		out_opts[2].is_clean_beta = 0;
		out_opts[2].is_wip = odst_decomp_avail ? 0 : 1;
		out_opts[2].ar = 56; out_opts[2].ag = 217; out_opts[2].ab = 255;

		if (_stricmp(app->cfg.odst_play_variant, "decomp") == 0) active = 2;
		else if (app->cfg.odst_clean_beta || _stricmp(app->cfg.odst_play_variant, "xbox360") == 0) active = 1;
		else active = 0;
		break;

	case FS_ED_FABERHR:
		hr_decomp_avail = fs_edition_decomp_available(FS_ED_FABERHR, app->suite_root, NULL, 0);
		count = 2;
		out_opts[0].label = "FABERBLAM DECOMP";
		out_opts[0].sub = hr_decomp_avail ? "Clean-Room MIT Native (Vulkan)" : "Native Decomp - Not Staged";
		out_opts[0].variant_val = "decomp";
		out_opts[0].target_ed_idx = FS_ED_FABERHR;
		out_opts[0].is_clean_beta = 0;
		out_opts[0].is_wip = hr_decomp_avail ? 0 : 1;
		out_opts[0].ar = 56; out_opts[0].ag = 217; out_opts[0].ab = 255;

		out_opts[1].label = "XBOX 360 VERSION";
		out_opts[1].sub = "FaberBlam360 Xbox 360 (MIT)";
		out_opts[1].variant_val = "xbox360";
		out_opts[1].target_ed_idx = FS_ED_FABERHR;
		out_opts[1].is_clean_beta = 1;
		out_opts[1].is_wip = 0;
		out_opts[1].ar = 26; out_opts[1].ag = 186; out_opts[1].ab = 168;

		active = (_stricmp(app->cfg.hr_play_variant, "decomp") == 0 && hr_decomp_avail) ? 0 : 1;
		break;

	default:
		break;
	}
	if (out_active_idx) *out_active_idx = active;
	return count;
}

static void compute_unified_play_split(
	float det_x, float btn_y, float s, int opt_count,
	SDL_FRect *rc_main,
	SDL_FRect *rc_dd,
	SDL_FRect *rc_pop,
	SDL_FRect out_opts[3])
{
	float x = det_x + 20.0f * s;
	float y = btn_y - 2.0f * s;
	float h = 42.0f * s;
	float total_w = floorf(194.0f * s);
	float gap = floorf(3.0f * s);
	float dd_w = floorf(54.0f * s);
	float main_w;
	float opt_h = floorf(44.0f * s);
	float opt_gap = floorf(4.0f * s);
	float pop_w = floorf(296.0f * s);
	float pop_h;
	float pop_x = x;
	float pop_y;
	int i;

	if (opt_count < 1) opt_count = 1;
	if (opt_count > 3) opt_count = 3;
	if (gap < 2.0f) gap = 2.0f;
	main_w = total_w - dd_w - gap;
	pop_h = floorf(28.0f * s) + (float)opt_count * opt_h + (float)(opt_count - 1) * opt_gap + floorf(22.0f * s);
	pop_y = y - pop_h - floorf(6.0f * s);

	if (rc_main) { rc_main->x = x; rc_main->y = y; rc_main->w = main_w; rc_main->h = h; }
	if (rc_dd) { rc_dd->x = x + main_w + gap; rc_dd->y = y; rc_dd->w = dd_w; rc_dd->h = h; }
	if (rc_pop) { rc_pop->x = pop_x; rc_pop->y = pop_y; rc_pop->w = pop_w; rc_pop->h = pop_h; }
	if (out_opts)
	{
		for (i = 0; i < opt_count; i++)
		{
			out_opts[i].x = pop_x + 8.0f * s;
			out_opts[i].y = pop_y + floorf(24.0f * s) + (float)i * (opt_h + opt_gap);
			out_opts[i].w = pop_w - 16.0f * s;
			out_opts[i].h = opt_h;
		}
	}
}

static void compute_h3_odst_play_split(
	float det_x, float btn_y, float s,
	SDL_FRect *rc_main,
	SDL_FRect *rc_dd,
	SDL_FRect *rc_pop,
	SDL_FRect *rc_opt_std,
	SDL_FRect *rc_opt_clean) __attribute__((unused));
static void compute_h3_odst_play_split(
	float det_x, float btn_y, float s,
	SDL_FRect *rc_main,
	SDL_FRect *rc_dd,
	SDL_FRect *rc_pop,
	SDL_FRect *rc_opt_std,
	SDL_FRect *rc_opt_clean)
{
	SDL_FRect opts[3];
	compute_unified_play_split(det_x, btn_y, s, 2, rc_main, rc_dd, rc_pop, opts);
	if (rc_opt_std) *rc_opt_std = opts[0];
	if (rc_opt_clean) *rc_opt_clean = opts[1];
}

static void render_hub_play_panel(struct fs_app *app, const struct fs_chrome_metrics *M, const struct fs_theme_palette *T)
{
	float s = M->s;
	float cx = M->hub_content.x, cy = M->hub_content.y;
	float stage_y = cy;
	float stage_h = M->hub_content.h;
	struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
	SDL_FRect row_rects[FS_EDITION_COUNT + 64 + 4];
	int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
	struct fs_play_grid G;
	float list_w, det_x, det_w, add_btn_h, list_h;
	int i, active_packs = 0, total_packs;
	char mod_pill[48];

	if (tot <= 0) return;
	compute_play_row_rects(M, rows, tot, &G, row_rects);
	list_w = G.list_w;
	det_x = G.det_x;
	det_w = G.det_w;
	add_btn_h = G.add_btn_h;
	list_h = G.list_h;

	if (app->selected_list_idx >= tot) app->selected_list_idx = tot - 1;
	if (app->selected_list_idx < 0) app->selected_list_idx = 0;
	if (tot > 0 && play_row_is_wip(&rows[app->selected_list_idx]))
		app->selected_list_idx = find_first_selectable_play_row(rows, tot);

	/* Left Compact Selector Panel (authentic Blades glass + focus highlight!) */
	{
		int is_360 = is_classic_360_theme_active(app);
		fs_art_draw_glass_panel(&app->art, cx, cy, list_w, list_h, 12.0f * s,
			is_360 ? 12 : T->panel_r, is_360 ? 44 : T->panel_g, is_360 ? 16 : T->panel_b, is_360 ? 156 : 210,
			is_360 ? 176 : T->border_r, is_360 ? 228 : T->border_g, is_360 ? 148 : T->border_b, 145, 0);
	}

	for (i = 0; i < tot; i++)
	{
		const struct fs_play_row *row = &rows[i];
		float rx = row_rects[i].x;
		float ry = row_rects[i].y;
		float rw = row_rects[i].w;
		float rh = row_rects[i].h;
		int is_half = (rw < (list_w - G.pad * 2.0f) * 0.75f);
		float thumb_w = is_half ? floorf(38.0f * s) : floorf(48.0f * s);
		float tx = rx + thumb_w + 9.0f * s;
		float tw = rw - thumb_w - 15.0f * s;
		int sel = (i == app->selected_list_idx);
		int hov = fs_pt_in(app->mx, app->my, rx, ry, rw, rh);
		int is_wip = play_row_is_wip(row);
		int show_wip_badge = 0;
		const char *right_badge = NULL;
		unsigned char ar = T->pri_r, ag = T->pri_g, ab = T->pri_b;
		const char *title = "";
		const char *sub = "";
		char sub_buf[64];
		SDL_Texture *thumb = NULL;
		unsigned char sr = 30, sg = 58, sb = 95;
		int use_solid = 0;

		if (is_wip)
		{
			sel = 0;
			hov = 0;
		}

		if (row->kind == 0)
		{
			int row_ed = row->idx;
			int ed_idx = resolve_play_card_ed_idx(app, row_ed);
			const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
			const struct fs_edition_runtime *r = &app->rt[ed_idx];
			fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
			if (row_ed == FS_ED_FABERCE)
			{
				title = "HALO: COMBAT EVOLVED";
				snprintf(sub_buf, sizeof(sub_buf), "%s  |  3 BUILDS",
					(ed_idx == FS_ED_XBOX) ? "XBOX VERSION" : ((ed_idx == FS_ED_OPENFORGE) ? "OPENFORGE" : "FABERCE"));
				sub = sub_buf;
			}
			else if (row_ed == FS_ED_FABERH2)
			{
				title = "HALO 2";
				snprintf(sub_buf, sizeof(sub_buf), "%s  |  2 BUILDS",
					(_stricmp(app->cfg.h2_play_variant, "xbox") == 0) ? "XBOX 2004" : "FABERH2");
				sub = sub_buf;
			}
			else if (row_ed == FS_ED_FABERH3)
			{
				title = "HALO 3";
				snprintf(sub_buf, sizeof(sub_buf), "%s  |  3 BUILDS",
					(_stricmp(app->cfg.h3_play_variant, "decomp") == 0) ? "DECOMP"
					: ((app->cfg.h3_clean_beta || _stricmp(app->cfg.h3_play_variant, "xbox360") == 0) ? "XBOX 360" : "FABERH3"));
				sub = sub_buf;
			}
			else if (row_ed == FS_ED_FABERODST)
			{
				title = "HALO 3: ODST";
				snprintf(sub_buf, sizeof(sub_buf), "%s  |  3 BUILDS",
					(_stricmp(app->cfg.odst_play_variant, "decomp") == 0) ? "DECOMP"
					: ((app->cfg.odst_clean_beta || _stricmp(app->cfg.odst_play_variant, "xbox360") == 0) ? "XBOX 360" : "FABERODST"));
				sub = sub_buf;
			}
			else if (row_ed == FS_ED_FABERHR)
			{
				int hr_da = fs_edition_decomp_available(FS_ED_FABERHR, app->suite_root, NULL, 0);
				title = "HALO: REACH";
				if (hr_da)
				{
					snprintf(sub_buf, sizeof(sub_buf), "%s  |  2 BUILDS",
						(_stricmp(app->cfg.hr_play_variant, "decomp") == 0) ? "DECOMP" : "XBOX 360");
					sub = sub_buf;
					right_badge = NULL;
				}
				else
				{
					sub = "XBOX 360  |  1 READY";
					right_badge = "1 WIP";
				}
			}
			else if (row_ed == FS_ED_MANTLECS)
			{
				title = ed->title;
				sub = r->exe_present ? "TOOL READY" : "MOD TOOL  |  NOT INSTALLED";
				if (!r->exe_present)
					right_badge = "WIP";
			}
			else if (row_ed == FS_ED_FABERTHEATER)
			{
				title = ed->title;
				sub = r->exe_present ? "THEATER READY" : "CROSS-HALO  |  REPLAYS";
			}
			else
			{
				title = ed->title;
				sub = r->status_label;
			}
			show_wip_badge = (right_badge != NULL) ? 1 : 0;
			thumb = app->art.card_art[ed_idx];
		}
		else if (row->kind == 1)
		{
			int cg_i = row->idx;
			const struct fs_custom_game *cg = &app->custom_games.items[cg_i];
			ar = 245; ag = 166; ab = 35;
			title = cg->name;
			sub = "CUSTOM .EXE";
			if (cg->artwork_mode == FS_CUSTOM_ART_IMAGE)
				thumb = fs_custom_games_get_image_tex(&app->custom_games, cg_i);
			else if (cg->artwork_mode == FS_CUSTOM_ART_PRESET)
				thumb = app->art.preset_tex[cg->preset_id % FS_CUSTOM_PRESET_COUNT];
			else
			{
				use_solid = 1;
				fs_custom_parse_solid_rgb(cg->solid_color, &sr, &sg, &sb);
			}
		}
		else
		{
			continue;
		}

		if (is_wip)
		{
			fs_art_draw_rounded_box(&app->art, rx, ry, rw, rh, 7.0f * s, 12, 16, 22, 155);
			fs_art_draw_rounded_outline(&app->art, rx, ry, rw, rh, 7.0f * s, 80, 92, 108, 120);
		}
		else if (sel)
		{
			fs_art_draw_blades_focus_card(&app->art, rx, ry, rw, rh, 7.0f * s,
				!is_classic_360_theme_active(app),
				is_classic_360_theme_active(app) ? 132 : ar,
				is_classic_360_theme_active(app) ? 232 : ag,
				is_classic_360_theme_active(app) ? 48 : ab, hov);
		}
		else
		{
			int is_360 = is_classic_360_theme_active(app);
			fs_art_draw_rounded_box(&app->art, rx, ry, rw, rh, 7.0f * s,
				hov ? (is_360 ? 34 : 30) : (is_360 ? 16 : 14),
				hov ? (is_360 ? 82 : 44) : (is_360 ? 52 : 24),
				hov ? (is_360 ? 28 : 56) : (is_360 ? 20 : 32),
				hov ? 210 : 168);
			fs_art_draw_rounded_outline(&app->art, rx, ry, rw, rh, 7.0f * s,
				hov ? ar : (is_360 ? 186 : T->border_r), hov ? ag : (is_360 ? 226 : T->border_g), hov ? ab : (is_360 ? 166 : T->border_b), hov ? 228 : 112);
		}
		if (thumb)
			fs_art_draw_cover_texture(&app->art, thumb, rx + 4.0f * s, ry + 4.0f * s, thumb_w, rh - 8.0f * s, 4.0f * s, 255, 255, 255, (is_wip || (row->kind == 0 && row->idx == FS_ED_MANTLECS && !app->rt[FS_ED_MANTLECS].exe_present)) ? 135 : 255);
		else if (use_solid)
			fs_art_draw_rounded_box(&app->art, rx + 4.0f * s, ry + 4.0f * s, thumb_w, rh - 8.0f * s, 4.0f * s, sr, sg, sb, is_wip ? 95 : 255);
		else
			fs_art_draw_rounded_box(&app->art, rx + 4.0f * s, ry + 4.0f * s, thumb_w, rh - 8.0f * s, 4.0f * s, T->surf_r, T->surf_g, T->surf_b, is_wip ? 95 : 255);

		{
			float title_w = show_wip_badge ? (tw - 52.0f * s) : tw;
			float title_sz = is_half ? 9.6f : (rh <= 38.0f * s ? 10.0f : 11.2f);
			float sub_sz = is_half ? 7.8f : (rh <= 38.0f * s ? 8.0f : 8.8f);
			float ty1 = ry + floorf(rh * 0.14f);
			float ty2 = ry + floorf(rh * 0.56f);
			if (is_wip)
			{
				fs_art_draw_text(&app->art, FS_FONT_BOLD, title,
					tx, ty1, fs_sc_px(title_sz, s), 155, 165, 178, 220, title_w);
				fs_art_draw_text(&app->art, FS_FONT_BOLD, sub,
					tx, ty2, fs_sc_px(sub_sz, s), 210, 152, 54, 210, title_w);
			}
			else
			{
				fs_art_draw_text(&app->art, FS_FONT_BOLD, title,
					tx, ty1, fs_sc_px(title_sz, s), sel ? 10 : 255, sel ? 20 : 255, sel ? 12 : 255, 255, title_w);
				fs_art_draw_text(&app->art, FS_FONT_BOLD, sub,
					tx, ty2, fs_sc_px(sub_sz, s), sel ? 28 : ar, sel ? 78 : ag, sel ? 18 : ab, 255, title_w);
			}
			if (show_wip_badge)
			{
				fs_art_draw_pill(&app->art, rx + rw - 52.0f * s, ry + floorf((rh - 18.0f * s) * 0.5f),
					45.0f * s, 18.0f * s, right_badge,
					28, 20, 8, 238, 245, 166, 35, 235, 252, 206, 72, 1, fs_sc_px(8.5f, s));
			}
		}
	}

	fs_art_button(&app->art, cx, cy + list_h + 8.0f * s, list_w, add_btn_h, "+ ADD CUSTOM .EXE",
		fs_pt_in(app->mx, app->my, cx, cy + list_h + 8.0f * s, list_w, add_btn_h), 0, 245, 166, 35, fs_sc_px(10.5f, s));

	shared_forge_packs_scan(0);
	total_packs = shared_forge_packs_count();
	for (i = 0; i < total_packs; i++)
	{
		const struct shared_forge_pack_info *pk = shared_forge_packs_get(i);
		if (pk && pk->active && pk->enabled) active_packs++;
	}
	if (active_packs > 0)
		snprintf(mod_pill, sizeof(mod_pill), "MODS: %d ACTIVE", active_packs);
	else
		snprintf(mod_pill, sizeof(mod_pill), "MODS: VANILLA");

	/* Full-Bleed Right Hero Stage */
	if (rows[app->selected_list_idx].kind == 0)
	{
		int row_ed_idx = rows[app->selected_list_idx].idx;
		int ed_idx = resolve_play_card_ed_idx(app, row_ed_idx);
		int is_unified_halo = is_halo_unified_row(row_ed_idx);
		int is_h3_odst_card = (row_ed_idx == FS_ED_FABERH3 || row_ed_idx == FS_ED_FABERODST);
		struct fs_build_option opts[3];
		int opt_cnt = 0, active_opt = 0;
		int menu_open = 0;
		const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
		const struct fs_edition_runtime *r = &app->rt[ed_idx];
		unsigned char ar, ag, ab;
		SDL_FRect hero_rc = { det_x, stage_y, det_w, stage_h };
		char meta[256];
		char active_pill[96];
		int ready = (r->exe_present && r->data_ready);
		float btn_y = stage_y + stage_h - floorf(54.0f * s);
		float title_base_y;

		if (is_unified_halo)
		{
			opt_cnt = get_game_build_options(app, row_ed_idx, opts, &active_opt);
			menu_open = (app->play_build_menu_open && app->play_build_menu_ed == row_ed_idx && opt_cnt > 1);
		}
		if (menu_open)
			title_base_y = stage_y + floorf(156.0f * s);
		else if (is_h3_odst_card)
			title_base_y = btn_y - floorf(54.0f * s);
		else if (ed_idx == FS_ED_MANTLECS || ed_idx == FS_ED_FABERTHEATER)
			title_base_y = btn_y - floorf(42.0f * s);
		else
			title_base_y = btn_y - floorf(14.0f * s);

		fs_art_edition_accent(ed_idx, &ar, &ag, &ab);
		fs_art_draw_ce_panel(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 240, 1, 1);
		if (app->art.card_art[ed_idx])
		{
			float in_rad = (12.0f * s > 1.5f) ? (12.0f * s - 1.5f) : (12.0f * s);
			fs_art_draw_cover_texture(&app->art, app->art.card_art[ed_idx], hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, 255, 255, 255, 245);
			fs_art_draw_rounded_top_gloss(&app->art, hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, menu_open ? 0.44f : 0.28f, T->bg_r, T->bg_g, T->bg_b, menu_open ? 230 : 145, 10);
			fs_art_draw_rounded_bottom_vignette(&app->art, hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, 0.75f, T->bg_r, T->bg_g, T->bg_b, 20, 246);
			fs_art_draw_rounded_scanlines(&app->art, hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, 4.0f, 35);
		}
		fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, ar, ag, ab, 185);

		if (ed_idx == FS_ED_MANTLECS && app->art.mantlecs_icon)
		{
			float isz = floorf(56.0f * s);
			float ix = hero_rc.x + hero_rc.w - isz - 16.0f * s;
			float iy = hero_rc.y + 46.0f * s;
			fs_art_draw_rounded_box(&app->art, ix - 4.0f * s, iy - 4.0f * s, isz + 8.0f * s, isz + 8.0f * s, (isz + 8.0f * s) * 0.5f, 8, 16, 30, 196);
			fs_art_draw_rounded_outline(&app->art, ix - 4.0f * s, iy - 4.0f * s, isz + 8.0f * s, isz + 8.0f * s, (isz + 8.0f * s) * 0.5f, ar, ag, ab, 210);
			fs_art_draw_cover_texture(&app->art, app->art.mantlecs_icon, ix, iy, isz, isz, isz * 0.5f, 255, 255, 255, 224);
		}

		if (row_ed_idx == FS_ED_MANTLECS && !r->exe_present)
		{
			fs_art_draw_pill(&app->art, hero_rc.x + 16.0f * s, hero_rc.y + 14.0f * s, 146.0f * s, 22.0f * s, "WIP / NOT INSTALLED",
				28, 20, 8, 238, 245, 166, 35, 235, 252, 206, 72, 1, fs_sc_px(9.2f, s));
		}
		else
		{
			render_card_status_pill(app, ed_idx, hero_rc.x + 16.0f * s, hero_rc.y + 14.0f * s, s, ar, ag, ab);
		}
		fs_art_draw_pill(&app->art, hero_rc.x + hero_rc.w - 142.0f * s, hero_rc.y + 14.0f * s, 126.0f * s, 22.0f * s,
			is_unified_halo ? "UNIFIED TITLE" : edition_mode_badge(ed_idx),
			T->chrome_r, T->chrome_g, T->chrome_b, 228, ar, ag, ab, 195, T->sec_r, T->sec_g, T->sec_b, 1, fs_sc_px(9.5f, s));

		if (is_unified_halo && opt_cnt > 0)
		{
			snprintf(active_pill, sizeof(active_pill), "ACTIVE BUILD: %s", opts[active_opt].label);
			fs_art_draw_pill(&app->art, det_x + 20.0f * s, title_base_y - 112.0f * s, 210.0f * s, 20.0f * s, active_pill,
				T->chrome_r, T->chrome_g, T->chrome_b, 232, opts[active_opt].ar, opts[active_opt].ag, opts[active_opt].ab, 225, 248, 252, 255, 1, fs_sc_px(8.8f, s));
		}

		fs_art_draw_text(&app->art, FS_FONT_HALO, (row_ed_idx == FS_ED_FABERCE) ? "HALO: COMBAT EVOLVED" : ed->title,
			det_x + 20.0f * s, title_base_y - 86.0f * s, fs_sc_px(30.0f, s), 255, 255, 255, 255, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, ed->subtitle,
			det_x + 20.0f * s, title_base_y - 48.0f * s, fs_sc_px(13.5f, s), T->txt_r, T->txt_g, T->txt_b, 240, det_w - 40.0f * s);
		snprintf(meta, sizeof(meta), "Version: %s   |   %s",
			r->installed_version[0] ? r->installed_version : FABERSUITE_VERSION_STRING,
			(ed_idx == FS_ED_MANTLECS) ? "Portable .exe Tool (Zero Stat Scoring)"
				: (ed_idx == FS_ED_FABERTHEATER ? "Cross-Halo Theater Vault (Faber-Only Builds)"
				: (ed->bridge_mode == FS_BRIDGE_FABERONLINE ? "FaberOnline Bridge + Cloud Sync"
				: (ed->bridge_mode == FS_BRIDGE_EXCLUSIVE ? (ed_idx == FS_ED_XBOX ? "Exclusive Engine (Display Presence)" : "FaberOnline Exclusive Engine")
				: "External Client (Zero Stat Scoring)"))));
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, meta,
			det_x + 20.0f * s, title_base_y - 24.0f * s, fs_sc_px(11.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, det_w - 40.0f * s);

		if (ed_idx == FS_ED_MANTLECS)
		{
			float bar_y = btn_y - floorf(38.0f * s);
			int is_beta = (_stricmp(app->cfg.mantlecs_channel, "beta") == 0);
			fs_art_pill_button(&app->art, det_x + 20.0f * s, bar_y, 132.0f * s, 28.0f * s, "STABLE PORTABLE",
				fs_pt_in(app->mx, app->my, det_x + 20.0f * s, bar_y, 132.0f * s, 28.0f * s), !is_beta, 52, 211, 153, fs_sc_px(10.0f, s));
			fs_art_pill_button(&app->art, det_x + 158.0f * s, bar_y, 126.0f * s, 28.0f * s, "BETA PORTABLE",
				fs_pt_in(app->mx, app->my, det_x + 158.0f * s, bar_y, 126.0f * s, 28.0f * s), is_beta, 245, 166, 35, fs_sc_px(10.0f, s));

			fs_art_button(&app->art, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s,
				r->installed ? "LAUNCH MANTLE CS" : "DOWNLOAD PORTABLE",
				fs_pt_in(app->mx, app->my, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s), 1, ar, ag, ab, fs_sc_px(12.0f, s));
			fs_art_pill_button(&app->art, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s,
				r->update_available ? "UPDATE IN DL" : (r->is_linked ? "UNLINK .EXE" : "LINK .EXE..."),
				fs_pt_in(app->mx, app->my, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(11.0f, s));
		}
		else if (ed_idx == FS_ED_FABERTHEATER)
		{
			float bar_y = btn_y - floorf(38.0f * s);
			int auto_rec = app->cfg.theater_auto_record ? 1 : 0;
			fs_art_pill_button(&app->art, det_x + 20.0f * s, bar_y, 174.0f * s, 28.0f * s,
				auto_rec ? "AUTO-RECORD: ON" : "AUTO-RECORD: OFF",
				fs_pt_in(app->mx, app->my, det_x + 20.0f * s, bar_y, 174.0f * s, 28.0f * s), auto_rec, 14, 165, 233, fs_sc_px(10.0f, s));
			fs_art_button(&app->art, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s,
				r->installed ? "LAUNCH FABER THEATER" : "INSTALL THEATER",
				fs_pt_in(app->mx, app->my, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s), 1, ar, ag, ab, fs_sc_px(12.0f, s));
			fs_art_pill_button(&app->art, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s,
				r->is_linked ? "UNLINK .EXE" : "LINK .EXE...",
				fs_pt_in(app->mx, app->my, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s), 0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(11.0f, s));
		}
		else if (is_unified_halo)
		{
			SDL_FRect rc_main, rc_dd, rc_pop, rc_opts[3];
			unsigned char br_r, br_g, br_b;
			const char *split_lbl = "PLAY";
			int k;

			if (is_h3_odst_card)
			{
				float var_y = btn_y - floorf(36.0f * s);
				int has_odst_dlc = fs_h3_odst_dlc_installed(app->suite_root);
				int x360_on = (active_opt == 1);
				const char *rv = (row_ed_idx == FS_ED_FABERH3) ? app->cfg.h3_x360_res : app->cfg.odst_x360_res;
				int x360_hd = (_stricmp(rv, "hd") == 0);
				if (x360_on && !menu_open)
				{
					fs_art_pill_button(&app->art, det_x + 20.0f * s, var_y, 148.0f * s, 28.0f * s, "640p PURE (1152x640)",
						fs_pt_in(app->mx, app->my, det_x + 20.0f * s, var_y, 148.0f * s, 28.0f * s), !x360_hd, 245, 166, 35, fs_sc_px(9.0f, s));
					fs_art_pill_button(&app->art, det_x + 174.0f * s, var_y, 128.0f * s, 28.0f * s, "HD 360 (NATIVE)",
						fs_pt_in(app->mx, app->my, det_x + 174.0f * s, var_y, 128.0f * s, 28.0f * s), x360_hd, 245, 166, 35, fs_sc_px(9.0f, s));
				}
				else if (active_opt == 0 && !menu_open)
				{
					fs_art_pill_button(&app->art, det_x + 20.0f * s, var_y, 174.0f * s, 28.0f * s,
						has_odst_dlc ? "ODST DISC 2: OK" : "+ ODST DISC 2 (DLC)",
						fs_pt_in(app->mx, app->my, det_x + 20.0f * s, var_y, 174.0f * s, 28.0f * s),
						has_odst_dlc, has_odst_dlc ? 52 : 245, has_odst_dlc ? 211 : 166, has_odst_dlc ? 153 : 35, fs_sc_px(9.4f, s));
				}
			}

			if (active_opt >= 0 && active_opt < opt_cnt &&
			    opts[active_opt].variant_val && _stricmp(opts[active_opt].variant_val, "decomp") == 0)
			{
				br_r = opts[active_opt].is_wip ? 239 : 56;
				br_g = opts[active_opt].is_wip ? 68 : 217;
				br_b = opts[active_opt].is_wip ? 68 : 255;
				split_lbl = opts[active_opt].is_wip ? "NOT STAGED" : "PLAY DECOMP";
			}
			else if (row_ed_idx == FS_ED_FABERHR)
			{
				br_r = 26; br_g = 186; br_b = 168;
				split_lbl = "PLAY X360";
			}
			else if (active_opt >= 0 && active_opt < opt_cnt && opts[active_opt].is_clean_beta)
			{
				br_r = opts[active_opt].is_wip ? 239 : 26;
				br_g = opts[active_opt].is_wip ? 68 : 186;
				br_b = opts[active_opt].is_wip ? 68 : 168;
				split_lbl = opts[active_opt].is_wip ? "NOT STAGED" : "PLAY X360";
			}
			else
			{
				br_r = ready ? 101 : ((ed->github_repo && ed->github_repo[0]) ? 56 : 239);
				br_g = ready ? 194 : ((ed->github_repo && ed->github_repo[0]) ? 189 : 68);
				br_b = ready ? 31 : ((ed->github_repo && ed->github_repo[0]) ? 248 : 68);
				split_lbl = ready ? "PLAY" : ((ed->github_repo && ed->github_repo[0]) ? "INSTALL" : "MISSING EXE");
			}

			compute_unified_play_split(det_x, btn_y, s, opt_cnt, &rc_main, &rc_dd, &rc_pop, rc_opts);
			fs_art_split_button_half(&app->art, rc_main.x, rc_main.y, rc_main.w, rc_main.h, 0,
				split_lbl, 0, fs_pt_in(app->mx, app->my, rc_main.x, rc_main.y, rc_main.w, rc_main.h), 1,
				br_r, br_g, br_b, fs_sc_px(12.5f, s));
			fs_art_split_button_half(&app->art, rc_dd.x, rc_dd.y, rc_dd.w, rc_dd.h, 1,
				NULL, menu_open ? -1 : 1,
				fs_pt_in(app->mx, app->my, rc_dd.x, rc_dd.y, rc_dd.w, rc_dd.h) || menu_open, 1,
				br_r, br_g, br_b, fs_sc_px(12.0f, s));
			if (app->big_picture_mode || app->gamepad_active)
				fs_art_draw_rounded_outline(&app->art, rc_main.x - 4.0f * s, rc_main.y - 4.0f * s, (rc_dd.x + rc_dd.w - rc_main.x) + 8.0f * s, rc_main.h + 8.0f * s, 10.0f * s, 52, 211, 153, 250);

			if (row_ed_idx >= FS_ED_FABERH2 && row_ed_idx <= FS_ED_FABERHR)
			{
				float avail_w = det_w - 224.0f * s - 14.0f * s;
				float gap = 6.0f * s;
				float bw = (avail_w - gap * 2.0f) / 3.0f;
				float bx0 = det_x + 224.0f * s;
				float bx1 = bx0 + bw + gap;
				float bx2 = bx1 + bw + gap;
				fs_art_pill_button(&app->art, bx0, btn_y - 2.0f * s, bw, 42.0f * s,
					"IMPORT .ISO...",
					fs_pt_in(app->mx, app->my, bx0, btn_y - 2.0f * s, bw, 42.0f * s), 0, 245, 166, 35, fs_sc_px(9.8f, s));
				fs_art_pill_button(&app->art, bx1, btn_y - 2.0f * s, bw, 42.0f * s,
					"LINK MCC DIR",
					fs_pt_in(app->mx, app->my, bx1, btn_y - 2.0f * s, bw, 42.0f * s), 0, 56, 189, 248, fs_sc_px(9.8f, s));
				fs_art_pill_button(&app->art, bx2, btn_y - 2.0f * s, bw, 42.0f * s,
					"SETTINGS",
					fs_pt_in(app->mx, app->my, bx2, btn_y - 2.0f * s, bw, 42.0f * s), 0, T->sec_r, T->sec_g, T->sec_b, fs_sc_px(9.8f, s));
			}
			else
			{
				float bx1 = det_x + 224.0f * s;
				float bx2 = bx1 + 162.0f * s;
				fs_art_pill_button(&app->art, bx1, btn_y - 2.0f * s, 152.0f * s, 42.0f * s,
					r->update_available ? "UPDATE IN DL" : "SETTINGS & MAPS",
					fs_pt_in(app->mx, app->my, bx1, btn_y - 2.0f * s, 152.0f * s, 42.0f * s), r->update_available, T->sec_r, T->sec_g, T->sec_b, fs_sc_px(10.8f, s));
				if (bx2 + 136.0f * s <= det_x + det_w - 14.0f * s)
				{
					fs_art_pill_button(&app->art, bx2, btn_y - 2.0f * s, 136.0f * s, 42.0f * s,
						mod_pill, fs_pt_in(app->mx, app->my, bx2, btn_y - 2.0f * s, 136.0f * s, 42.0f * s),
						active_packs > 0, 79, 209, 197, fs_sc_px(10.0f, s));
				}
			}

			if (menu_open)
			{
				fs_art_draw_glass_panel(&app->art, rc_pop.x, rc_pop.y, rc_pop.w, rc_pop.h, 10.0f * s,
					12, 20, 34, 248, 72, 168, 224, 220, 1);
				fs_art_draw_text(&app->art, FS_FONT_BOLD, "SELECT BUILD",
					rc_pop.x + 12.0f * s, rc_pop.y + 7.0f * s, fs_sc_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, rc_pop.w - 24.0f * s);
				for (k = 0; k < opt_cnt; k++)
				{
					int is_act = (k == active_opt && !opts[k].is_wip);
					int hov_o = (!opts[k].is_wip) && fs_pt_in(app->mx, app->my, rc_opts[k].x, rc_opts[k].y, rc_opts[k].w, rc_opts[k].h);
					unsigned char or_ = opts[k].ar, og_ = opts[k].ag, ob_ = opts[k].ab;
					fs_art_draw_rounded_box(&app->art, rc_opts[k].x, rc_opts[k].y, rc_opts[k].w, rc_opts[k].h, 7.0f * s,
						opts[k].is_wip ? 16 : (is_act || hov_o ? (unsigned char)(or_ / 5 + 14) : 18),
						opts[k].is_wip ? 18 : (is_act || hov_o ? (unsigned char)(og_ / 5 + 24) : 30),
						opts[k].is_wip ? 24 : (is_act || hov_o ? (unsigned char)(ob_ / 5 + 32) : 48),
						opts[k].is_wip ? 190 : (is_act ? 240 : (hov_o ? 225 : 180)));
					fs_art_draw_rounded_outline(&app->art, rc_opts[k].x, rc_opts[k].y, rc_opts[k].w, rc_opts[k].h, 7.0f * s,
						opts[k].is_wip ? 92 : (is_act ? or_ : (hov_o ? or_ : 70)),
						opts[k].is_wip ? 100 : (is_act ? og_ : (hov_o ? og_ : 92)),
						opts[k].is_wip ? 116 : (is_act ? ob_ : (hov_o ? ob_ : 120)),
						is_act ? 250 : 165);
					if (is_act)
						fs_art_draw_rounded_box(&app->art, rc_opts[k].x + 10.0f * s, rc_opts[k].y + 18.0f * s, 8.0f * s, 8.0f * s, 4.0f * s, or_, og_, ob_, 255);
					fs_art_draw_text(&app->art, FS_FONT_BOLD, opts[k].label,
						rc_opts[k].x + 26.0f * s, rc_opts[k].y + 7.0f * s, fs_sc_px(11.0f, s),
						opts[k].is_wip ? 156 : 248, opts[k].is_wip ? 168 : 252, opts[k].is_wip ? 182 : 255, 255, rc_opts[k].w - 92.0f * s);
					fs_art_draw_text(&app->art, FS_FONT_REGULAR, opts[k].sub,
						rc_opts[k].x + 26.0f * s, rc_opts[k].y + 24.0f * s, fs_sc_px(9.3f, s),
						opts[k].is_wip ? 222 : 178, opts[k].is_wip ? 162 : 202, opts[k].is_wip ? 58 : 224, 240, rc_opts[k].w - 36.0f * s);
					if (opts[k].is_wip)
					{
						fs_art_draw_rounded_box(&app->art, rc_opts[k].x, rc_opts[k].y, rc_opts[k].w, rc_opts[k].h, 7.0f * s, 8, 10, 16, 98);
						fs_art_draw_pill(&app->art, rc_opts[k].x + rc_opts[k].w - 54.0f * s, rc_opts[k].y + 12.0f * s, 46.0f * s, 19.0f * s, "WIP",
							36, 24, 8, 245, 245, 166, 35, 245, 252, 206, 72, 1, fs_sc_px(8.6f, s));
					}
					else if (is_act)
					{
						fs_art_draw_pill(&app->art, rc_opts[k].x + rc_opts[k].w - 60.0f * s, rc_opts[k].y + 12.0f * s, 52.0f * s, 19.0f * s, "ACTIVE",
							10, 32, 24, 240, or_, og_, ob_, 235, 236, 252, 246, 1, fs_sc_px(8.2f, s));
					}
				}
				fs_art_draw_text(&app->art, FS_FONT_REGULAR, "Saves per-game launch choice",
					rc_pop.x + 12.0f * s, rc_pop.y + rc_pop.h - 17.0f * s, fs_sc_px(8.8f, s), T->mut_r, T->mut_g, T->mut_b, 220, rc_pop.w - 24.0f * s);
			}
		}
		else
		{
			const char *pri_lbl = ready ? "PLAY"
				: (!r->exe_present && ed->github_repo ? "INSTALL EDITION"
				: (ed_idx == FS_ED_SPV3 ? "SETUP SPV3.4"
				: (ed_idx == FS_ED_STUBBS ? "IMPORT STUBBS .ISO" : "SETUP IN SETTINGS")));
			const char *sec_lbl = (!r->exe_present && ed->github_repo) ? "LINK .EXE..."
				: (r->update_available ? "UPDATE IN DL"
				: (r->is_linked ? "UNLINK .EXE" : "SETTINGS & MAPS"));
			float pri_w = (det_w >= 588.0f * s) ? (206.0f * s) : (180.0f * s);
			float sec_w = (det_w >= 588.0f * s) ? (174.0f * s) : (158.0f * s);
			float mod_w = (det_w >= 588.0f * s) ? (148.0f * s) : (136.0f * s);
			float bx0 = det_x + 20.0f * s;
			float bx1 = bx0 + pri_w + 10.0f * s;
			float bx2 = bx1 + sec_w + 10.0f * s;
			int show_mod = (bx2 + mod_w <= det_x + det_w - 14.0f * s);

			fs_art_button(&app->art, bx0, btn_y - 2.0f * s, pri_w, 42.0f * s,
				pri_lbl, fs_pt_in(app->mx, app->my, bx0, btn_y - 2.0f * s, pri_w, 42.0f * s), 1,
				ready ? 101 : ar, ready ? 194 : ag, ready ? 31 : ab, fs_sc_px(14.0f, s));
			if (app->big_picture_mode || app->gamepad_active)
			{
				fs_art_draw_rounded_outline(&app->art, bx0 - 4.0f * s, btn_y - 6.0f * s, pri_w + 8.0f * s, 50.0f * s, 10.0f * s, 52, 211, 153, 250);
			}
			fs_art_pill_button(&app->art, bx1, btn_y - 2.0f * s, sec_w, 42.0f * s,
				sec_lbl, fs_pt_in(app->mx, app->my, bx1, btn_y - 2.0f * s, sec_w, 42.0f * s), r->update_available, T->sec_r, T->sec_g, T->sec_b, fs_sc_px(11.0f, s));
			if (show_mod)
			{
				fs_art_pill_button(&app->art, bx2, btn_y - 2.0f * s, mod_w, 42.0f * s,
					mod_pill, fs_pt_in(app->mx, app->my, bx2, btn_y - 2.0f * s, mod_w, 42.0f * s),
					active_packs > 0, 79, 209, 197, fs_sc_px(10.5f, s));
			}
		}
	}
	else if (rows[app->selected_list_idx].kind == 1)
	{
		int cg_i = rows[app->selected_list_idx].idx;
		const struct fs_custom_game *cg = &app->custom_games.items[cg_i];
		SDL_FRect hero_rc = { det_x, stage_y, det_w, stage_h };
		float btn_y = stage_y + stage_h - floorf(52.0f * s);
		SDL_Texture *tex = NULL;

		if (cg->artwork_mode == FS_CUSTOM_ART_IMAGE)
			tex = fs_custom_games_get_image_tex(&app->custom_games, cg_i);
		else if (cg->artwork_mode == FS_CUSTOM_ART_PRESET)
			tex = app->art.preset_tex[cg->preset_id % FS_CUSTOM_PRESET_COUNT];

		{
			float in_rad = (12.0f * s > 1.5f) ? (12.0f * s - 1.5f) : (12.0f * s);
			fs_art_draw_ce_panel(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 240, 1, 1);
			if (tex)
				fs_art_draw_cover_texture(&app->art, tex, hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, 255, 255, 255, 245);
			else
			{
				unsigned char sr, sg, sb;
				fs_custom_parse_solid_rgb(cg->solid_color, &sr, &sg, &sb);
				fs_art_draw_rounded_box(&app->art, hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, sr, sg, sb, 255);
			}
			fs_art_draw_rounded_bottom_vignette(&app->art, hero_rc.x + 1.5f, hero_rc.y + 1.5f, hero_rc.w - 3.0f, hero_rc.h - 3.0f, in_rad, 0.72f, T->bg_r, T->bg_g, T->bg_b, 20, 246);
			fs_art_draw_rounded_outline(&app->art, hero_rc.x, hero_rc.y, hero_rc.w, hero_rc.h, 12.0f * s, 245, 166, 35, 185);
		}
		fs_art_draw_pill(&app->art, hero_rc.x + 16.0f * s, hero_rc.y + 14.0f * s, 210.0f * s, 22.0f * s,
			"CUSTOM SHORTCUT (OVERLAY ONLY)", T->chrome_r, T->chrome_g, T->chrome_b, 230, 245, 166, 35, 210, 245, 166, 35, 1, fs_sc_px(9.5f, s));

		fs_art_draw_text(&app->art, FS_FONT_HALO, cg->name,
			det_x + 20.0f * s, btn_y - 86.0f * s, fs_sc_px(28.0f, s), 255, 255, 255, 255, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, cg->description[0] ? cg->description : "Custom external game launched with [Alt+F1] FaberLive Overlay.",
			det_x + 20.0f * s, btn_y - 50.0f * s, fs_sc_px(13.0f, s), T->txt_r, T->txt_g, T->txt_b, 240, det_w - 40.0f * s);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, "Custom External Executable   |   [Alt+F1] Overlay Only",
			det_x + 20.0f * s, btn_y - 26.0f * s, fs_sc_px(11.5f, s), T->sec_r, T->sec_g, T->sec_b, 255, det_w - 40.0f * s);

		fs_art_button(&app->art, det_x + 20.0f * s, btn_y, 220.0f * s, 38.0f * s, "LAUNCH (OVERLAY ONLY)",
			fs_pt_in(app->mx, app->my, det_x + 20.0f * s, btn_y, 220.0f * s, 38.0f * s), 1, 34, 197, 94, fs_sc_px(12.0f, s));
		fs_art_pill_button(&app->art, det_x + 250.0f * s, btn_y, 110.0f * s, 38.0f * s, "EDIT",
			fs_pt_in(app->mx, app->my, det_x + 250.0f * s, btn_y, 110.0f * s, 38.0f * s), 0, 245, 166, 35, fs_sc_px(11.5f, s));
		fs_art_pill_button(&app->art, det_x + 370.0f * s, btn_y, 110.0f * s, 38.0f * s, "REMOVE",
			fs_pt_in(app->mx, app->my, det_x + 370.0f * s, btn_y, 110.0f * s, 38.0f * s), 0, 239, 68, 68, fs_sc_px(11.5f, s));
	}
}

static void render_drawers_and_onboarding(struct fs_app *app, const struct fs_chrome_metrics *M, const struct fs_theme_palette *T)
{
	float s = M->s;
	float w = (float)app->win_w;

	if (app->active_drawer == 1 || app->active_drawer == 2)
	{
		float dx = M->drawer_rect.x, dy = M->drawer_rect.y, dw = M->drawer_rect.w, dh = M->drawer_rect.h;
		fs_art_fill_rect(app->renderer, 0.0f, M->top_h, w, M->body_h, 0, 0, 0, 132);
		fs_art_draw_glass_panel(&app->art, dx, dy, dw, dh, 14.0f * s,
			T->chrome_r, T->chrome_g, T->chrome_b, 248, T->pri_r, T->pri_g, T->pri_b, 215, 1);
		fs_art_draw_ce_brackets(&app->art, dx + 6.0f * s, dy + 6.0f * s, dw - 12.0f * s, dh - 12.0f * s,
			16.0f * s, 2.0f * s, T->sec_r, T->sec_g, T->sec_b, 195);
		fs_art_draw_text(&app->art, FS_FONT_HALO,
			app->active_drawer == 1 ? "DOWNLOADS & UPDATES" : "SETTINGS & IMPORTERS",
			dx + 18.0f * s, dy + 13.0f * s, fs_sc_px(17.0f, s), T->pri_r, T->pri_g, T->pri_b, 255,
			app->active_drawer == 2 ? (dw - 400.0f * s) : (dw - 240.0f * s));
		if (app->active_drawer == 2)
		{
			int is_testing = (_stricmp(app->cfg.update_channel, "testing") == 0);
			fs_art_pill_button(&app->art, dx + dw - 422.0f * s, dy + 11.0f * s, 148.0f * s, 26.0f * s,
				is_testing ? "UPDATES: TESTING" : "UPDATES: STABLE",
				fs_pt_in(app->mx, app->my, dx + dw - 422.0f * s, dy + 11.0f * s, 148.0f * s, 26.0f * s),
				is_testing, is_testing ? 245 : 56, is_testing ? 166 : 189, is_testing ? 35 : 248, fs_sc_px(9.5f, s));
			fs_art_pill_button(&app->art, dx + dw - 266.0f * s, dy + 11.0f * s, 144.0f * s, 26.0f * s, "CREDITS & LICENSES",
				fs_pt_in(app->mx, app->my, dx + dw - 266.0f * s, dy + 11.0f * s, 144.0f * s, 26.0f * s),
				0, 245, 184, 61, fs_sc_px(9.5f, s));
		}
		fs_art_pill_button(&app->art, dx + dw - 114.0f * s, dy + 11.0f * s, 96.0f * s, 26.0f * s, "CLOSE [ESC]",
			fs_pt_in(app->mx, app->my, dx + dw - 114.0f * s, dy + 11.0f * s, 96.0f * s, 26.0f * s),
			0, 239, 68, 68, fs_sc_px(10.0f, s));
		fs_art_fill_rect(app->renderer, dx + 14.0f * s, dy + 44.0f * s, dw - 28.0f * s, 1.5f, T->pri_r, T->pri_g, T->pri_b, 145);

		if (app->active_drawer == 1)
		{
			fs_downloads_render(&app->art, &app->downloads, app->rt, &app->cfg,
				dx + 10.0f * s, dy + 50.0f * s, dw - 20.0f * s, dh - 58.0f * s, app->mx, app->my);
		}
		else
		{
			float py = dy + 54.0f * s;
			float py2 = py + 34.0f * s;
			float lbl_w = 78.0f * s;
			float row_x = dx + 14.0f * s + lbl_w;
			float row_w = dw - 28.0f * s - lbl_w;
			float pw6 = floorf((row_w - 30.0f * s) / 6.0f);
			float pw4 = floorf((row_w - 18.0f * s) / 4.0f);
			char sfx_lbl[32], bp_lbl[32], mot_lbl[32], rpc_lbl[32], intro_lbl[32], vis_lbl[32], fx_lbl[32], ws_lbl[32], as_lbl[32];
			int audio_on = (app->cfg.ui_sound_enabled && !app->cfg.ui_sound_muted);
			int intro_on = !app->cfg.skip_startup_intro;
			snprintf(sfx_lbl, sizeof(sfx_lbl), "AUDIO: %s", audio_on ? "ON" : "OFF");
			snprintf(bp_lbl, sizeof(bp_lbl), "BIG PIC: %s", app->big_picture_mode ? "ON" : "OFF");
			snprintf(mot_lbl, sizeof(mot_lbl), "MOTION: %s", app->cfg.smooth_motion ? "SMOOTH" : "FAST");
			snprintf(rpc_lbl, sizeof(rpc_lbl), "DISCORD: %s", app->cfg.discord_rpc ? "ON" : "OFF");
			snprintf(intro_lbl, sizeof(intro_lbl), "INTRO: %s", intro_on ? "ON" : "SKIP");
			snprintf(vis_lbl, sizeof(vis_lbl), "VISORS: %s", app->cfg.show_custom_visors ? "ON" : "OFF");
			snprintf(fx_lbl, sizeof(fx_lbl), "ARMOR FX: %s", app->cfg.show_armor_fx ? "ON" : "OFF");
			snprintf(ws_lbl, sizeof(ws_lbl), "WPN SKINS: %s", app->cfg.show_weapon_skins ? "ON" : "OFF");
			snprintf(as_lbl, sizeof(as_lbl), "ARMOR SKINS: %s", app->cfg.show_armor_skins ? "ON" : "OFF");

			/* Clean dark-slate toggle bar with consistent emerald/slate contrast (no rainbow washout). */
			fs_art_draw_glass_panel(&app->art, dx + 10.0f * s, dy + 48.0f * s, dw - 20.0f * s, 74.0f * s, 9.0f * s,
				12, 18, 28, 232, T->border_r, T->border_g, T->border_b, 155, 0);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, "GENERAL",
				dx + 18.0f * s, py + 7.0f * s, fs_sc_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, lbl_w - 10.0f * s);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, "COSMETICS",
				dx + 18.0f * s, py2 + 6.0f * s, fs_sc_px(9.5f, s), T->mut_r, T->mut_g, T->mut_b, 255, lbl_w - 10.0f * s);

			fs_art_draw_pill(&app->art, row_x, py, pw6, 26.0f * s, sfx_lbl,
				audio_on ? 20 : 22, audio_on ? 52 : 30, audio_on ? 44 : 44, 240,
				audio_on ? 52 : 74, audio_on ? 211 : 94, audio_on ? 153 : 122, fs_pt_in(app->mx, app->my, row_x, py, pw6, 26.0f * s) ? 255 : 210,
				audio_on ? 167 : 200, audio_on ? 243 : 214, audio_on ? 208 : 230, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + (pw6 + 6.0f * s), py, pw6, 26.0f * s, bp_lbl,
				app->big_picture_mode ? 20 : 22, app->big_picture_mode ? 52 : 30, app->big_picture_mode ? 44 : 44, 240,
				app->big_picture_mode ? 52 : 74, app->big_picture_mode ? 211 : 94, app->big_picture_mode ? 153 : 122, fs_pt_in(app->mx, app->my, row_x + (pw6 + 6.0f * s), py, pw6, 26.0f * s) ? 255 : 210,
				app->big_picture_mode ? 167 : 200, app->big_picture_mode ? 243 : 214, app->big_picture_mode ? 208 : 230, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + 2.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s, mot_lbl,
				app->cfg.smooth_motion ? 20 : 22, app->cfg.smooth_motion ? 52 : 30, app->cfg.smooth_motion ? 44 : 44, 240,
				app->cfg.smooth_motion ? 52 : 74, app->cfg.smooth_motion ? 211 : 94, app->cfg.smooth_motion ? 153 : 122, fs_pt_in(app->mx, app->my, row_x + 2.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s) ? 255 : 210,
				app->cfg.smooth_motion ? 167 : 200, app->cfg.smooth_motion ? 243 : 214, app->cfg.smooth_motion ? 208 : 230, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + 3.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s, rpc_lbl,
				app->cfg.discord_rpc ? 20 : 22, app->cfg.discord_rpc ? 52 : 30, app->cfg.discord_rpc ? 44 : 44, 240,
				app->cfg.discord_rpc ? 52 : 74, app->cfg.discord_rpc ? 211 : 94, app->cfg.discord_rpc ? 153 : 122, fs_pt_in(app->mx, app->my, row_x + 3.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s) ? 255 : 210,
				app->cfg.discord_rpc ? 167 : 200, app->cfg.discord_rpc ? 243 : 214, app->cfg.discord_rpc ? 208 : 230, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + 4.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s, intro_lbl,
				intro_on ? 20 : 22, intro_on ? 52 : 30, intro_on ? 44 : 44, 240,
				intro_on ? 52 : 74, intro_on ? 211 : 94, intro_on ? 153 : 122, fs_pt_in(app->mx, app->my, row_x + 4.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s) ? 255 : 210,
				intro_on ? 167 : 200, intro_on ? 243 : 214, intro_on ? 208 : 230, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + 5.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s, "SETUP",
				38, 30, 14, 240,
				245, 184, 61, fs_pt_in(app->mx, app->my, row_x + 5.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s) ? 255 : 205,
				253, 224, 134, 1, fs_sc_px(9.5f, s));

			fs_art_draw_pill(&app->art, row_x, py2, pw4, 24.0f * s, vis_lbl,
				app->cfg.show_custom_visors ? 18 : 22, app->cfg.show_custom_visors ? 42 : 30, app->cfg.show_custom_visors ? 62 : 44, 240,
				app->cfg.show_custom_visors ? T->pri_r : 74, app->cfg.show_custom_visors ? T->pri_g : 94, app->cfg.show_custom_visors ? T->pri_b : 122, fs_pt_in(app->mx, app->my, row_x, py2, pw4, 24.0f * s) ? 255 : 205,
				app->cfg.show_custom_visors ? 236 : 196, app->cfg.show_custom_visors ? 246 : 210, app->cfg.show_custom_visors ? 255 : 226, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + (pw4 + 6.0f * s), py2, pw4, 24.0f * s, fx_lbl,
				app->cfg.show_armor_fx ? 18 : 22, app->cfg.show_armor_fx ? 42 : 30, app->cfg.show_armor_fx ? 62 : 44, 240,
				app->cfg.show_armor_fx ? T->pri_r : 74, app->cfg.show_armor_fx ? T->pri_g : 94, app->cfg.show_armor_fx ? T->pri_b : 122, fs_pt_in(app->mx, app->my, row_x + (pw4 + 6.0f * s), py2, pw4, 24.0f * s) ? 255 : 205,
				app->cfg.show_armor_fx ? 236 : 196, app->cfg.show_armor_fx ? 246 : 210, app->cfg.show_armor_fx ? 255 : 226, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + 2.0f * (pw4 + 6.0f * s), py2, pw4, 24.0f * s, ws_lbl,
				app->cfg.show_weapon_skins ? 18 : 22, app->cfg.show_weapon_skins ? 42 : 30, app->cfg.show_weapon_skins ? 62 : 44, 240,
				app->cfg.show_weapon_skins ? T->pri_r : 74, app->cfg.show_weapon_skins ? T->pri_g : 94, app->cfg.show_weapon_skins ? T->pri_b : 122, fs_pt_in(app->mx, app->my, row_x + 2.0f * (pw4 + 6.0f * s), py2, pw4, 24.0f * s) ? 255 : 205,
				app->cfg.show_weapon_skins ? 236 : 196, app->cfg.show_weapon_skins ? 246 : 210, app->cfg.show_weapon_skins ? 255 : 226, 1, fs_sc_px(9.5f, s));
			fs_art_draw_pill(&app->art, row_x + 3.0f * (pw4 + 6.0f * s), py2, pw4, 24.0f * s, as_lbl,
				app->cfg.show_armor_skins ? 18 : 22, app->cfg.show_armor_skins ? 42 : 30, app->cfg.show_armor_skins ? 62 : 44, 240,
				app->cfg.show_armor_skins ? T->pri_r : 74, app->cfg.show_armor_skins ? T->pri_g : 94, app->cfg.show_armor_skins ? T->pri_b : 122, fs_pt_in(app->mx, app->my, row_x + 3.0f * (pw4 + 6.0f * s), py2, pw4, 24.0f * s) ? 255 : 205,
				app->cfg.show_armor_skins ? 236 : 196, app->cfg.show_armor_skins ? 246 : 210, app->cfg.show_armor_skins ? 255 : 226, 1, fs_sc_px(9.5f, s));

			fs_art_draw_text(&app->art, FS_FONT_REGULAR,
				"AGPL-3.0-or-later (No Warranty)  |  FaberHR: MIT (+ ReXGlue/Xenia BSD-3)  |  Zero retail game maps shipped",
				dx + 14.0f * s, dh + dy - 20.0f * s, fs_sc_px(9.5f, s), 205, 198, 178, 210, dw - 28.0f * s);
			fs_setup_render(&app->art, &app->setup,
				dx + 10.0f * s, dy + 128.0f * s, dw - 20.0f * s, dh - 152.0f * s,
				app->mx, app->my, app->suite_root, &app->cfg, app->rt);
		}
	}

	if (app->onboarding.open)
	{
		float mw = floorf(840.0f * M->s);
		float mh = floorf(460.0f * M->s);
		float ox, oy;
		if (mw > w - 40.0f * M->s) mw = w - 40.0f * M->s;
		if (mh > M->body_h - 32.0f * M->s) mh = M->body_h - 32.0f * M->s;
		ox = floorf((w - mw) * 0.5f);
		oy = M->top_h + floorf((M->body_h - mh) * 0.5f);
		fs_art_fill_rect(app->renderer, 0.0f, M->top_h, w, M->body_h, 0, 0, 0, 178);
		fs_onboarding_render(&app->art, &app->onboarding, &app->setup, app->rt, &app->downloads, &app->live,
			ox, oy, mw, mh, app->mx, app->my);
	}
}


static void render_overlay_frame(struct fs_app *app)
{
	const struct fs_overlay_theme_entry *ov = fs_overlay_theme_active(&app->ov_themes);
	const struct fs_theme_palette *T;
	fs_live_ui_tick(&app->live_ui, &app->live);
	update_hub_animations(app);
	float mon_w = (float)(app->dump_headless ? app->win_w : (app->ov_mon_w > 0 ? app->ov_mon_w : app->win_w));
	float mon_h = (float)(app->dump_headless ? app->win_h : (app->ov_mon_h > 0 ? app->ov_mon_h : app->win_h));
	float s = fs_clampf_val(mon_h / 720.0f, 0.85f, 1.55f);

	if (ov)
	{
		fs_art_apply_custom_palette(&app->art, &ov->palette);
		fs_art_override_fonts(&app->art, app->ov_themes.active_font_info, app->ov_themes.active_font_ready);
	}
	T = fs_art_get_theme(&app->art);
	fs_art_begin_frame(&app->art);
	fs_cosmetics_begin_frame(&app->cosmetics);

	SDL_SetRenderDrawBlendMode(app->renderer, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(app->renderer, T->bg_r, T->bg_g, T->bg_b, 255);
	SDL_RenderClear(app->renderer);

	fs_live_ui_render_guide_overlay(
		&app->art, &app->cosmetics, &app->ov_themes, &app->packs,
		&app->live_ui, &app->live, &app->cfg, app->rt, &app->setup,
		mon_w, mon_h, app->dump_headless, app->cfg.ui_sound_muted, app->mx, app->my);

	if (fs_faberlive_guide_is_open())
	{
		struct fs_chrome_metrics M;
		fs_compute_chrome_metrics(mon_w, mon_h, 0, &M);
		render_guide_modal_chrome(app, T, &M, mon_w);
	}
	render_friend_request_popup(app, T, mon_w, mon_h, s, floorf(62.0f * s));
	render_talking_hud_pill(app, mon_w, mon_h, s, 1);

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, floorf(20.0f * s), floorf(64.0f * s), floorf(320.0f * s), floorf(26.0f * s), app->toast,
			T->panel_r, T->panel_g, T->panel_b, 244, T->sec_r, T->sec_g, T->sec_b, 215, T->sec_r, T->sec_g, T->sec_b, 1, fs_sc_px(10.5f, s));
	}

	SDL_RenderPresent(app->renderer);
	apply_active_hub_theme(app);
}

static int ensure_blade_render_targets(struct fs_app *app, int w, int h)
{
	if (!app || !app->renderer || w < 16 || h < 16) return 0;
	if (app->blade_old_tex && app->blade_new_tex && app->blade_rt_w == w && app->blade_rt_h == h)
		return 1;
	if (app->blade_old_tex) { SDL_DestroyTexture(app->blade_old_tex); app->blade_old_tex = NULL; }
	if (app->blade_new_tex) { SDL_DestroyTexture(app->blade_new_tex); app->blade_new_tex = NULL; }
	app->blade_old_tex = SDL_CreateTexture(app->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h);
	app->blade_new_tex = SDL_CreateTexture(app->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h);
	if (!app->blade_old_tex || !app->blade_new_tex)
	{
		if (app->blade_old_tex) { SDL_DestroyTexture(app->blade_old_tex); app->blade_old_tex = NULL; }
		if (app->blade_new_tex) { SDL_DestroyTexture(app->blade_new_tex); app->blade_new_tex = NULL; }
		app->blade_rt_w = 0;
		app->blade_rt_h = 0;
		return 0;
	}
	SDL_SetTextureBlendMode(app->blade_old_tex, SDL_BLENDMODE_BLEND);
	SDL_SetTextureBlendMode(app->blade_new_tex, SDL_BLENDMODE_BLEND);
	app->blade_rt_w = w;
	app->blade_rt_h = h;
	app->blade_old_captured = 0;
	return 1;
}

static void destroy_blade_render_targets(struct fs_app *app)
{
	if (!app) return;
	if (app->blade_old_tex) { SDL_DestroyTexture(app->blade_old_tex); app->blade_old_tex = NULL; }
	if (app->blade_new_tex) { SDL_DestroyTexture(app->blade_new_tex); app->blade_new_tex = NULL; }
	app->blade_rt_w = 0;
	app->blade_rt_h = 0;
	app->blade_old_captured = 0;
}

static void render_hub_blade_page(
	struct fs_app *app,
	const struct fs_theme_palette *T,
	const struct fs_chrome_metrics *MP,
	int panel_idx,
	float mx,
	float my)
{
	const struct fs_hub_panel_desc *pd = fs_hub_panel_get(panel_idx);
	char htitle[96];
	int htw;
	float sub_x;
	int is_360 = is_classic_360_theme_active(app);

	/* Overscan horizontally so curved leading edges never expose a gap during page wipes */
	draw_blade_dome_backdrop(app, T,
		MP->hub_active.x - 36.0f * MP->s, MP->hub_active.y,
		MP->hub_active.w + 72.0f * MP->s, MP->hub_active.h,
		0.0f, panel_idx, 0);

	snprintf(htitle, sizeof(htitle), "%s", pd->title);
	htw = fs_art_measure_text(&app->art, FS_FONT_HALO, fs_sc_px(19.0f, MP->s), htitle);
	sub_x = MP->hub_active.x + 32.0f * MP->s + (float)htw + 18.0f * MP->s;
	if (sub_x < MP->hub_active.x + 190.0f * MP->s) sub_x = MP->hub_active.x + 190.0f * MP->s;
	if (is_360)
		fs_art_draw_text(&app->art, FS_FONT_HALO, htitle,
			MP->hub_active.x + 32.0f * MP->s, MP->hub_active.y + 15.0f * MP->s, fs_sc_px(19.0f, MP->s), 255, 255, 255, 165, 290.0f * MP->s);
	fs_art_draw_text(&app->art, FS_FONT_HALO, htitle,
		MP->hub_active.x + 32.0f * MP->s, MP->hub_active.y + 14.0f * MP->s, fs_sc_px(19.0f, MP->s),
		is_360 ? 11 : 255, is_360 ? 15 : 255, is_360 ? 20 : 255, 255, 290.0f * MP->s);
	if (sub_x + 80.0f * MP->s < MP->hub_active.x + MP->hub_active.w)
	{
		fs_art_draw_text(&app->art, FS_FONT_BOLD, pd->sub,
			sub_x, MP->hub_active.y + 18.0f * MP->s, fs_sc_px(11.5f, MP->s),
			is_360 ? 71 : 220, is_360 ? 82 : 228, is_360 ? 94 : 236, 242,
			(MP->hub_active.x + MP->hub_active.w - 42.0f * MP->s) - sub_x);
	}

	if (panel_idx == FS_PANEL_COMMUNITY)
	{
		SDL_Texture *f10_tex = fs_fileshare_get_local_tex(&app->fileshare, &app->art, 0);
		fs_social_v4_render_community(&app->art, &app->social_v4, &app->live, &app->packs, app->rt,
			app->fileshare.local_count, f10_tex, MP->hub_content.x, MP->hub_content.y, MP->hub_content.w, MP->hub_content.h, mx, my);
	}
	else if (panel_idx == FS_PANEL_PLAY)
	{
		render_hub_play_panel(app, MP, T);
	}
	else if (panel_idx == FS_PANEL_LOBBIES)
	{
		fs_social_v4_render_lobbies(&app->art, &app->social_v4, &app->live, &app->packs,
			MP->hub_content.x, MP->hub_content.y, MP->hub_content.w, MP->hub_content.h, mx, my);
	}
	else if (panel_idx == FS_PANEL_WORKSHOP)
	{
		float rail_w = floorf(176.0f * MP->s), gap_w = floorf(10.0f * MP->s);
		float body_x = MP->hub_content.x + rail_w + gap_w;
		float body_w = MP->hub_content.w - rail_w - gap_w;
		float body_y = MP->hub_content.y;
		float body_h = MP->hub_content.h;
		static const char *const k_ws_labels[3] = {
			"ASSET PACKS", "FILE SHARE", "THEMES"
		};
		static const unsigned char k_ws_rgb[3][3] = {
			{ 79, 209, 197 },
			{ 74, 192, 255 },
			{ 56, 189, 248 }
		};
		float btn_h = floorf(40.0f * MP->s), btn_gap = floorf(8.0f * MP->s);
		int wi;
		int ws_sel = (app->workshop_subtab >= 2) ? 2 : app->workshop_subtab;

		fs_art_draw_glass_panel(&app->art, MP->hub_content.x, MP->hub_content.y, rail_w, MP->hub_content.h, 10.0f * MP->s,
			T->panel_r, T->panel_g, T->panel_b, 234, T->border_r, T->border_g, T->border_b, 175, 0);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, "WORKSHOP",
			MP->hub_content.x + 12.0f * MP->s, MP->hub_content.y + 10.0f * MP->s, fs_sc_px(9.5f, MP->s), T->mut_r, T->mut_g, T->mut_b, 255, rail_w - 24.0f * MP->s);
		for (wi = 0; wi < 3; wi++)
		{
			float by = MP->hub_content.y + 32.0f * MP->s + (float)wi * (btn_h + btn_gap);
			int sel = (ws_sel == wi);
			int hov = fs_pt_in(mx, my, MP->hub_content.x + 8.0f * MP->s, by, rail_w - 16.0f * MP->s, btn_h);
			fs_art_pill_button(&app->art, MP->hub_content.x + 8.0f * MP->s, by, rail_w - 16.0f * MP->s, btn_h,
				k_ws_labels[wi], hov, sel, k_ws_rgb[wi][0], k_ws_rgb[wi][1], k_ws_rgb[wi][2], fs_sc_px(10.5f, MP->s));
		}

		if (app->workshop_subtab == 0)
		{
			float strip_h = floorf(108.0f * MP->s);
			float pk_h = body_h - strip_h - gap_w;
			fs_pack_workshop_render(&app->art, NULL, &app->packs, &app->live,
				body_x, body_y, body_w, pk_h, mx, my);
			fs_fileshare_render_strip(&app->art, &app->fileshare,
				body_x, body_y + pk_h + gap_w, body_w, strip_h, mx, my);
		}
		else if (app->workshop_subtab == 1)
		{
			fs_fileshare_render_gallery(&app->art, &app->fileshare,
				body_x, body_y, body_w, body_h, mx, my);
		}
		else
		{
			static const char *const k_th_tabs[3] = { "BROWSE", "LIVE STUDIO", "SUBMIT" };
			static const int k_th_map[3] = { 2, 4, 3 };
			float th_sub_h = floorf(30.0f * MP->s);
			float th_body_y = body_y + th_sub_h + floorf(8.0f * MP->s);
			float th_body_h = body_h - th_sub_h - floorf(8.0f * MP->s);
			int ti;
			for (ti = 0; ti < 3; ti++)
			{
				float tx = body_x + (float)ti * floorf(124.0f * MP->s);
				int act_t = (app->workshop_subtab == k_th_map[ti]);
				fs_art_pill_button(&app->art, tx, body_y, floorf(116.0f * MP->s), th_sub_h, k_th_tabs[ti],
					fs_pt_in(mx, my, tx, body_y, floorf(116.0f * MP->s), th_sub_h),
					act_t, ti == 1 ? 52 : (ti == 2 ? 245 : 56), ti == 1 ? 211 : (ti == 2 ? 184 : 189), ti == 1 ? 153 : (ti == 2 ? 61 : 248), fs_sc_px(10.0f, MP->s));
			}
			if (app->workshop_subtab == 2 || app->workshop_subtab == 3)
			{
				if (app->workshop_subtab == 3)
					app->theme_ws.tab = FS_TW_TAB_SUBMIT;
				else if (app->theme_ws.tab == FS_TW_TAB_SUBMIT)
					app->theme_ws.tab = FS_TW_TAB_COMMUNITY;
				fs_theme_workshop_render(&app->art, &app->ov_themes, &app->theme_ws, &app->live,
					body_x, th_body_y, body_w, th_body_h, mx, my);
			}
			else
			{
				fs_theme_studio_render(&app->art, &app->theme_studio,
					body_x, th_body_y, body_w, th_body_h, mx, my);
			}
		}
	}
	else if (panel_idx == FS_PANEL_FIRETEAM)
	{
		fs_social_v4_render_fireteam_blade(&app->art, &app->cosmetics, &app->social_v4, &app->live,
			MP->hub_content.x, MP->hub_content.y, MP->hub_content.w, MP->hub_content.h, mx, my);
	}
	else /* FS_PANEL_SPARTAN */
	{
		app->live_ui.overlay_active = 0;
		app->live_ui.hub_embed_mode = 1;
		if (app->live_ui.active_tab != FS_LIVE_TAB_PROFILE && app->live_ui.active_tab != FS_LIVE_TAB_CUSTOMIZE &&
			app->live_ui.active_tab != FS_LIVE_TAB_FRIENDS && app->live_ui.active_tab != FS_LIVE_TAB_STATS &&
			app->live_ui.active_tab != FS_LIVE_TAB_CHAT)
			app->live_ui.active_tab = FS_LIVE_TAB_PROFILE;
		fs_live_ui_tick(&app->live_ui, &app->live);
		fs_live_ui_render(&app->art, &app->cosmetics, NULL, &app->packs, &app->live_ui, &app->live, &app->cfg, app->rt, &app->setup,
			MP->hub_content.x, MP->hub_content.y, MP->hub_content.w, MP->hub_content.h, mx, my);
	}
}

static void render_frame(struct fs_app *app)
{
	const struct fs_theme_palette *T;
	const struct fs_hub_panel_desc *act;
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	char maps_hint[640], theme_lbl[96];
	float th_w;
	int i, ready_maps;

	if (app->overlay_mode)
	{
		if (app->overlay_visible)
		{
			if (fs_rml_is_ready() && !app->use_legacy_ui)
			{
				struct fs_ui_snapshot snap;
				struct fs_ui_command cmd;
				int pw = 0, ph = 0;
				float dpi = SDL_GetWindowDisplayScale(app->window);
				if (!app->dump_headless && app->window && SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
				{
					app->win_w = pw;
					app->win_h = ph;
				}
				fs_backend_build_snapshot(app, &snap);
				snap.view_mode = FS_RML_MODE_OVERLAY;
				fs_rml_sync_state(&snap);
				fs_rml_update_and_render(app->win_w, app->win_h, dpi > 0.1f ? dpi : 1.0f);
				while (fs_rml_poll_command(&cmd))
					fs_backend_execute_command(app, &cmd);
				SDL_RenderPresent(app->renderer);
			}
			else
			{
				render_overlay_frame(app);
			}
		}
		return;
	}

	if (app->intro.active && !app->intro.exiting)
	{
		int pw = 0, ph = 0;
		if (!app->dump_headless && app->window && SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
		{
			app->win_w = pw;
			app->win_h = ph;
			w = (float)pw;
			h = (float)ph;
		}
		fs_intro_render(&app->intro, NULL, w, h);
		SDL_RenderPresent(app->renderer);
		return;
	}

	if (fs_rml_is_ready() && !app->use_legacy_ui)
	{
		struct fs_ui_snapshot snap;
		struct fs_ui_command cmd;
		int pw = 0, ph = 0;
		int live_bg_drawn = 0;
		float dpi = SDL_GetWindowDisplayScale(app->window);
		if (!app->dump_headless && app->window && SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
		{
			app->win_w = pw;
			app->win_h = ph;
		}
		fs_backend_build_snapshot(app, &snap);
		if (app->v6_live_menu_ambience && fs_menu_scene_render(app->renderer, app->win_w, app->win_h, fs_now_ms()))
			live_bg_drawn = 1;
		snap.live_menu_active = live_bg_drawn ? 1 : snap.live_menu_active;
		fs_rml_set_clear_bg(live_bg_drawn ? 0 : 1);
		fs_rml_sync_state(&snap);
		fs_rml_update_and_render(app->win_w, app->win_h, dpi > 0.1f ? dpi : 1.0f);
		while (fs_rml_poll_command(&cmd))
			fs_backend_execute_command(app, &cmd);
		if (app->intro.active && app->intro.exiting)
			fs_intro_render(&app->intro, NULL, (float)app->win_w, (float)app->win_h);
		SDL_RenderPresent(app->renderer);
		return;
	}

	/* Apply active Hub / Live Studio theme across Desktop Hub */
	apply_active_hub_theme(app);
	T = fs_art_get_theme(&app->art);

	update_hub_animations(app);
	fs_compute_chrome_metrics_ex(app, w, h, app->hub_panel, &M);
	fs_art_begin_frame(&app->art);
	fs_cosmetics_begin_frame(&app->cosmetics);
	{
		int classic = is_classic_360_theme_active(app);
		SDL_SetRenderDrawColor(app->renderer, classic ? 98 : T->bg_r, classic ? 106 : T->bg_g, classic ? 116 : T->bg_b, 255);
		SDL_RenderClear(app->renderer);
		if (classic)
		{
			/* Brushed silver-titanium Xbox 360 outer shell */
			fs_art_draw_vgrad2(&app->art, 0.0f, 0.0f, w, h * 0.22f, 206, 212, 220, 255, 168, 176, 186, 255);
			fs_art_draw_vgrad2(&app->art, 0.0f, h * 0.22f, w, h * 0.78f, 168, 176, 186, 255, 76, 84, 96, 255);
			fs_art_draw_radial_glow(&app->art, w * 0.5f, h * 0.12f, w * 0.55f, h * 0.26f, 255, 255, 255, 72);
		}
		else
		{
			if (app->art.bg_tex)
				fs_art_draw_cover_texture(&app->art, app->art.bg_tex, 0.0f, 0.0f, w, h, 0.0f, 255, 255, 255, 215);
			fs_art_fill_rect(app->renderer, 0.0f, 0.0f, w, h, T->bg_r, T->bg_g, T->bg_b, 162);
			fs_art_draw_vgrad(&app->art, 0.0f, 0.0f, w, h * 0.48f, T->bg_r, T->bg_g, T->bg_b, T->wash_top_a, 45);
			fs_art_draw_vgrad(&app->art, 0.0f, h * 0.48f, w, h * 0.52f, T->bg_r, T->bg_g, T->bg_b, 45, T->wash_bot_a);
		}
	}

	/* Sculpted Brushed Pewter Top Bezel (2005 Xbox 360 Blades 1888 style) */
	{
		char clk_str[16];
		fs_format_local_clock_hhmm(clk_str, sizeof(clk_str));
		fs_art_draw_curved_bezel_bar(&app->art, 0.0f, 0.0f, w, M.top_h, 1, is_classic_360_theme_active(app), M.s);
		fs_art_draw_text_right(&app->art, FS_FONT_BOLD, clk_str, w - 16.0f * M.s, 19.0f * M.s,
			fs_sc_px(15.0f, M.s), 244, 248, 246, 255, 68.0f * M.s);
	}

	fs_art_draw_ring_emblem(&app->art, 30.0f * M.s, M.top_h * 0.5f, 15.0f * M.s,
		T->pri_r, T->pri_g, T->pri_b, T->sec_r, T->sec_g, T->sec_b);
	{
		int brand_px = fs_sc_px(21.0f, M.s);
		float brand_w = (float)fs_art_measure_text(&app->art, FS_FONT_HALO, brand_px, "FABERONLINE");
		float ver_x = 54.0f * M.s + brand_w + 10.0f * M.s;
		fs_art_draw_text(&app->art, FS_FONT_HALO, "FABERONLINE",
			54.0f * M.s, 11.0f * M.s, brand_px, T->txt_r, T->txt_g, T->txt_b, 255, brand_w + 16.0f * M.s);
		fs_art_pill_button(&app->art, ver_x, 14.0f * M.s, 72.0f * M.s, 20.0f * M.s, "v" FABERSUITE_VERSION_STRING,
			fs_pt_in(app->mx, app->my, ver_x, 14.0f * M.s, 72.0f * M.s, 20.0f * M.s),
			0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(9.8f, M.s));
		if (app->downloads.hub_update_available && app->downloads.hub_latest_ver[0])
		{
			char upd_pill[48];
			float ux = ver_x + 78.0f * M.s;
			snprintf(upd_pill, sizeof(upd_pill), "HUB UPD v%s", app->downloads.hub_latest_ver);
			fs_art_pill_button(&app->art, ux, 14.0f * M.s, 118.0f * M.s, 20.0f * M.s, upd_pill,
				fs_pt_in(app->mx, app->my, ux, 14.0f * M.s, 118.0f * M.s, 20.0f * M.s),
				1, 245, 166, 35, fs_sc_px(9.2f, M.s));
		}
	}
	fs_art_draw_text(&app->art, FS_FONT_REGULAR, "HALO CE SOCIAL PLATFORM  //  OVERLAY [Alt+F1]",
		54.0f * M.s, 36.0f * M.s, fs_sc_px(10.0f, M.s), T->mut_r, T->mut_g, T->mut_b, 255, M.id_card.x - 66.0f * M.s);

	draw_wireframe_top_btn(app, T, &M.btn_search,
		(M.btn_search.w >= 130.0f * M.s) ? "[Ctrl+K] SEARCH..." : "SEARCH [K]",
		app->palette.open, T->pri_r, T->pri_g, T->pri_b, M.s);

	/* Compact FaberLive Identity Pill */
	{
		int id_hov = fs_pt_in(app->mx, app->my, M.id_card.x, M.id_card.y, M.id_card.w, M.id_card.h);
		float nh = M.id_card.h - 8.0f * M.s, nw = floorf(nh * 4.2f);
		char gt_meta[64];
		if (nw > M.id_card.w * 0.54f) nw = M.id_card.w * 0.54f;
		fs_art_draw_glass_panel(&app->art, M.id_card.x, M.id_card.y, M.id_card.w, M.id_card.h, 9.0f * M.s,
			T->panel_r, T->panel_g, T->panel_b, 236, id_hov ? 34 : T->border_r, id_hov ? 197 : T->border_g, id_hov ? 94 : T->border_b, id_hov ? 240 : 185, id_hov);
		fs_cosmetics_draw_nameplate_rounded(&app->cosmetics, &app->art, app->live.cosmetics.nameplate,
			M.id_card.x + 4.0f * M.s, M.id_card.y + 4.0f * M.s, nw, nh, 6.0f * M.s, 0, 245);
		fs_art_draw_rounded_box(&app->art, M.id_card.x + 4.0f * M.s, M.id_card.y + 4.0f * M.s, nw, nh, 6.0f * M.s, 4, 12, 26, 48);
		fs_art_draw_rounded_outline(&app->art, M.id_card.x + 4.0f * M.s, M.id_card.y + 4.0f * M.s, nw, nh, 6.0f * M.s,
			T->pri_r, T->pri_g, T->pri_b, 145);
		fs_cosmetics_draw_emblem(&app->cosmetics,
			app->live.cosmetics.fg, app->live.cosmetics.bg, app->live.cosmetics.secondary_layer,
			app->live.cosmetics.primary_color, app->live.cosmetics.secondary_color, app->live.cosmetics.background_color,
			M.id_card.x + 7.0f * M.s, M.id_card.y + 7.0f * M.s, nh - 6.0f * M.s, 255);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, app->live.gamertag[0] ? app->live.gamertag : "Spartan",
			M.id_card.x + nw + 10.0f * M.s, M.id_card.y + 4.0f * M.s, fs_sc_px(11.0f, M.s), T->txt_r, T->txt_g, T->txt_b, 255, M.id_card.w - nw - 16.0f * M.s);
		snprintf(gt_meta, sizeof(gt_meta), "%d ONLINE | %d cR", fs_faberlive_other_online_count(&app->live), app->live.seasons.credits_balance);
		fs_art_draw_text(&app->art, FS_FONT_REGULAR, gt_meta,
			M.id_card.x + nw + 10.0f * M.s, M.id_card.y + 20.0f * M.s, fs_sc_px(9.0f, M.s), 52, 211, 153, 255, M.id_card.w - nw - 16.0f * M.s);
	}

	{
		int dl_badge = 0;
		char dl_lbl[24] = "DL";
		fs_downloads_active_summary(&app->downloads, app->rt, NULL, 0, &dl_badge);
		if (dl_badge > 0) snprintf(dl_lbl, sizeof(dl_lbl), "DL (%d)", dl_badge);
		draw_wireframe_top_btn(app, T, &M.btn_dl, dl_lbl,
			app->active_drawer == 1 || dl_badge > 0, dl_badge > 0 ? 245 : T->pri_r, dl_badge > 0 ? 166 : T->pri_g, dl_badge > 0 ? 35 : T->pri_b, M.s);
	}
	draw_wireframe_top_btn(app, T, &M.btn_audio,
		app->big_picture_mode ? "EXIT BP [F11]" : "BIG PICTURE",
		app->big_picture_mode, app->big_picture_mode ? 52 : 56, app->big_picture_mode ? 211 : 189, app->big_picture_mode ? 153 : 248, M.s);
	draw_wireframe_top_btn(app, T, &M.btn_settings, "SETTINGS",
		app->active_drawer == 2, T->sec_r, T->sec_g, T->sec_b, M.s);
	{
		char ft_lbl[28];
		if (app->social_v4.party_member_count > 0)
			snprintf(ft_lbl, sizeof(ft_lbl), "FIRETEAM (%d)", app->social_v4.party_member_count);
		else
			snprintf(ft_lbl, sizeof(ft_lbl), "FIRETEAM");
		draw_wireframe_top_btn(app, T, &M.btn_fireteam, ft_lbl,
			app->hub_panel == FS_PANEL_FIRETEAM, 52, 211, 153, M.s);
	}

	if (app->screen == FS_SCREEN_WELCOME)
	{
		float wx = floorf(14.0f * M.s);
		float wy = M.top_h + floorf(10.0f * M.s);
		float ww = w - wx * 2.0f;
		float wh = M.body_h - floorf(20.0f * M.s);
		draw_blade_dome_backdrop(app, T, wx, wy, ww, wh, floorf(18.0f * M.s), FS_PANEL_PLAY, 1);
		fs_welcome_render(&app->art, &app->cosmetics, &app->welcome, &app->live,
			wx, wy, ww, wh, app->mx, app->my, M.s);
	}
	else
	{
	/* Sculpted Curved Overlapping 6-Blade Hub (Xbox 360 Blades 1888 page-pull architecture) */
	act = fs_hub_panel_get(app->hub_panel);
	{
		int hovered_blade = (!app->hub_guide_open && app->active_drawer == 0 && !app->palette.open && !app->cg_modal_open && !app->onboarding.open)
			? fs_hit_test_hub_blade_spine(&M, app->hub_panel, w, app->mx, app->my) : -1;
		float at = app->blade_anim_t;
		int animating = (at < 0.999f && app->prev_hub_panel != app->hub_panel &&
			app->prev_hub_panel >= 0 && app->prev_hub_panel < FS_HUB_PANEL_COUNT);
		struct fs_chrome_metrics M_prev;

		if (!animating)
		{
			app->blade_old_captured = 0;
			if (M.hub_active.x > 0.0f)
				fs_art_fill_rect(app->renderer, 0.0f, M.top_h, M.hub_active.x + 2.0f, M.body_h, 48, 54, 60, 255);
			if (M.hub_active.x + M.hub_active.w < w)
				fs_art_fill_rect(app->renderer, M.hub_active.x + M.hub_active.w - 2.0f, M.top_h, w - (M.hub_active.x + M.hub_active.w) + 4.0f, M.body_h, 48, 54, 60, 255);
			render_hub_blade_page(app, T, &M, app->hub_panel, app->mx, app->my);
		}
		else
		{
			int going_right = (app->hub_panel > app->prev_hub_panel) ? 1 : 0;
			fs_compute_chrome_metrics_ex(app, w, h, app->prev_hub_panel, &M_prev);
			if (ensure_blade_render_targets(app, (int)w, (int)h))
			{
				SDL_Rect body_clip;
				SDL_FRect src_rc, dst_rc;
				unsigned char dim;
				float old_dx, start_lead, end_lead, lead_x;

				if (!app->blade_old_captured)
				{
					SDL_SetRenderTarget(app->renderer, app->blade_old_tex);
					SDL_SetRenderClipRect(app->renderer, NULL);
					SDL_SetRenderDrawColor(app->renderer, 0, 0, 0, 0);
					SDL_RenderClear(app->renderer);
					render_hub_blade_page(app, T, &M_prev, app->prev_hub_panel, -1000.0f, -1000.0f);
					SDL_SetRenderClipRect(app->renderer, NULL);
					SDL_SetRenderTarget(app->renderer, NULL);
					app->blade_old_captured = 1;
				}
				SDL_SetRenderTarget(app->renderer, app->blade_new_tex);
				SDL_SetRenderClipRect(app->renderer, NULL);
				SDL_SetRenderDrawColor(app->renderer, 0, 0, 0, 0);
				SDL_RenderClear(app->renderer);
				render_hub_blade_page(app, T, &M, app->hub_panel, app->mx, app->my);
				SDL_SetRenderClipRect(app->renderer, NULL);
				SDL_SetRenderTarget(app->renderer, NULL);

				fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, 48, 54, 60, 255);

				/* Layer 1: Receding old blade page underneath */
				body_clip.x = 0; body_clip.y = (int)M.top_h; body_clip.w = (int)w; body_clip.h = (int)M.body_h;
				dim = (unsigned char)(255.0f - 66.0f * at);
				old_dx = (going_right ? -1.0f : 1.0f) * 26.0f * M.s * at;
				src_rc.x = 0.0f; src_rc.y = M.top_h; src_rc.w = w; src_rc.h = M.body_h;
				dst_rc.x = old_dx; dst_rc.y = M.top_h; dst_rc.w = w; dst_rc.h = M.body_h;
				SDL_SetRenderClipRect(app->renderer, &body_clip);
				SDL_SetTextureColorMod(app->blade_old_tex, dim, dim, dim);
				SDL_RenderTexture(app->renderer, app->blade_old_tex, &src_rc, &dst_rc);
				SDL_SetTextureColorMod(app->blade_old_tex, 255, 255, 255);
				SDL_SetRenderClipRect(app->renderer, NULL);

				/* Layer 2: New opening blade pulled over the top along the curved 360 silhouette */
				start_lead = going_right
					? M_prev.hub_spine[app->hub_panel].x
					: (M_prev.hub_spine[app->hub_panel].x + M_prev.hub_spine[app->hub_panel].w);
				end_lead = going_right
					? M.hub_active.x
					: (M.hub_active.x + M.hub_active.w);
				lead_x = start_lead + (end_lead - start_lead) * at;
				fs_art_draw_curved_page_wipe(&app->art, app->blade_new_tex, w, h,
					M.top_h, M.body_h, lead_x, end_lead, 0.0f, w,
					going_right, at, act->r, act->g, act->b, act->title, M.s);
			}
			else
			{
				fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, 48, 54, 60, 255);
				render_hub_blade_page(app, T, &M_prev, app->prev_hub_panel, -1000.0f, -1000.0f);
				render_hub_blade_page(app, T, &M, app->hub_panel, app->mx, app->my);
			}
		}

		/* Layer 3: Left & right curved spines rendered INNERMOST->OUTERMOST on top */
		for (i = app->hub_panel - 1; i >= 0; i--)
		{
			const SDL_FRect *rc = &M.hub_spine[i];
			const struct fs_hub_panel_desc *pd = fs_hub_panel_get(i);
			int hov = (hovered_blade == i);
			int depth_ord = (app->hub_panel - 1) - i;
			float lead_x = rc->x + rc->w;
			float curve_dir = 1.0f;
			if (animating)
			{
				if (i == app->prev_hub_panel)
				{
					lead_x = rc->x + rc->w * at;
				}
				else if (i > app->prev_hub_panel && i < app->hub_panel)
				{
					float prev_lead = M_prev.hub_spine[i].x;
					lead_x = prev_lead + (lead_x - prev_lead) * at;
				}
			}
			fs_art_draw_curved_blade_spine_ex(&app->art, lead_x, rc->y, rc->w, rc->h,
				curve_dir, depth_ord, (i == 0), hov, pd->r, pd->g, pd->b, pd->title, M.s);
		}
		for (i = app->hub_panel + 1; i < FS_HUB_PANEL_COUNT; i++)
		{
			const SDL_FRect *rc = &M.hub_spine[i];
			const struct fs_hub_panel_desc *pd = fs_hub_panel_get(i);
			int hov = (hovered_blade == i);
			int depth_ord = i - (app->hub_panel + 1);
			float lead_x = rc->x;
			float curve_dir = -1.0f;
			if (animating)
			{
				if (i == app->prev_hub_panel)
				{
					lead_x = rc->x + rc->w * (1.0f - at);
				}
				else if (i > app->hub_panel && i < app->prev_hub_panel)
				{
					float prev_lead = M_prev.hub_spine[i].x + M_prev.hub_spine[i].w;
					lead_x = prev_lead + (lead_x - prev_lead) * at;
				}
			}
			fs_art_draw_curved_blade_spine_ex(&app->art, lead_x, rc->y, rc->w, rc->h,
				curve_dir, depth_ord, (i == FS_HUB_PANEL_COUNT - 1), hov, pd->r, pd->g, pd->b, pd->title, M.s);
		}
	}
	} /* end non-welcome Hub blades */

	render_drawers_and_onboarding(app, &M, T);

	if (app->cg_modal_open)
		render_cg_modal(app, w, h, M.s);
	if (app->screen == FS_SCREEN_CREDITS)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, T->bg_r, T->bg_g, T->bg_b, 168);
		render_credits_modal(app, M.credits_modal.x, M.credits_modal.y, M.credits_modal.w, M.credits_modal.h, M.s);
	}
	if (app->screen == FS_SCREEN_BUG_REPORT)
	{
		fs_art_fill_rect(app->renderer, 0.0f, M.top_h, w, M.body_h, T->bg_r, T->bg_g, T->bg_b, 178);
		render_bug_report_modal(app, M.credits_modal.x, M.credits_modal.y, M.credits_modal.w, M.credits_modal.h, M.s);
	}
	if (fs_faberlive_guide_is_open() || app->preview_guide)
		render_guide_modal_chrome(app, T, &M, w);
	if (app->palette.open)
		fs_palette_render(&app->art, &app->palette, w, h, M.s, app->mx, app->my);

	/* Floating Live Incoming Invite Toast */
	{
		struct fs_invite_entry inv;
		if (!app->palette.open && first_active_invite(app, &inv))
		{
			float inv_w = floorf(344.0f * M.s);
			float inv_h = floorf(88.0f * M.s);
			float ix = w - inv_w - (M.fireteam_rail.w > 0.0f ? (M.fireteam_rail.w + 24.0f * M.s) : 16.0f * M.s);
			float iy = h - M.bot_h - inv_h - 12.0f * M.s;
			char sub[96];
			fs_art_draw_glass_panel(&app->art, ix, iy, inv_w, inv_h, 11.0f * M.s,
				T->chrome_r, T->chrome_g, T->chrome_b, 248, 56, 189, 248, 235, 1);
			fs_art_draw_ce_brackets(&app->art, ix + 5.0f * M.s, iy + 5.0f * M.s, inv_w - 10.0f * M.s, inv_h - 10.0f * M.s,
				12.0f * M.s, 1.5f * M.s, 245, 184, 61, 210);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, "INCOMING FIRETEAM INVITE",
				ix + 14.0f * M.s, iy + 8.0f * M.s, fs_sc_px(10.0f, M.s), 245, 184, 61, 255, inv_w - 28.0f * M.s);
			snprintf(sub, sizeof(sub), "%s  ->  %s (%s)", inv.from_name,
				inv.map_mode[0] ? inv.map_mode : "Multiplayer Lobby",
				inv.game_id[0] ? inv.game_id : "faberce");
			fs_art_draw_text(&app->art, FS_FONT_BOLD, sub,
				ix + 14.0f * M.s, iy + 26.0f * M.s, fs_sc_px(11.5f, M.s), T->txt_r, T->txt_g, T->txt_b, 255, inv_w - 28.0f * M.s);
			fs_art_button(&app->art, ix + 14.0f * M.s, iy + inv_h - 34.0f * M.s, 148.0f * M.s, 26.0f * M.s, "ACCEPT & JOIN",
				fs_pt_in(app->mx, app->my, ix + 14.0f * M.s, iy + inv_h - 34.0f * M.s, 148.0f * M.s, 26.0f * M.s),
				1, 34, 197, 94, fs_sc_px(9.8f, M.s));
			fs_art_pill_button(&app->art, ix + 170.0f * M.s, iy + inv_h - 34.0f * M.s, 108.0f * M.s, 26.0f * M.s, "DECLINE",
				fs_pt_in(app->mx, app->my, ix + 170.0f * M.s, iy + inv_h - 34.0f * M.s, 108.0f * M.s, 26.0f * M.s),
				0, 239, 68, 68, fs_sc_px(9.8f, M.s));
		}
	}

	render_friend_request_popup(app, T, w, h, M.s, M.bot_h);
	render_talking_hud_pill(app, w, h, M.s, 0);

	/* Xbox 360-Inspired "Open Tray" Action Bar */
	{
		char dl_bar_txt[96] = "";
		int dl_badge = 0;
		float dl_pw = 0.0f, dl_px = 0.0f, pill_w, btn_r = floorf(9.0f * M.s), bx;
		const struct fs_overlay_theme_entry *ov = fs_overlay_theme_active(&app->ov_themes);
		fs_downloads_active_summary(&app->downloads, app->rt, dl_bar_txt, sizeof(dl_bar_txt), &dl_badge);

		fs_art_draw_curved_bezel_bar(&app->art, 0.0f, h - M.bot_h, w, M.bot_h, 0, is_classic_360_theme_active(app), M.s);
		ready_maps = app->rt[FS_ED_FABERCE].data_ready;

		if (app->screen == FS_SCREEN_WELCOME)
		{
			int ai = fs_welcome_find_auto_signin(&app->welcome);
			snprintf(maps_hint, sizeof(maps_hint), "%d Profiles Found  |  Auto Sign-In: %s",
				app->welcome.account_count,
				ai >= 0 ? (app->welcome.accounts[ai].profile_name[0] ? app->welcome.accounts[ai].profile_name : app->welcome.accounts[ai].username) : "Off");
		}
		else
		{
			snprintf(maps_hint, sizeof(maps_hint), "%s  |  Overlay [Alt+F1]",
				ready_maps ? "Maps Ready" : "Setup Maps in Settings");
		}
		pill_w = floorf(340.0f * M.s);
		fs_art_draw_rounded_box(&app->art, 14.0f * M.s, h - M.bot_h + 6.0f * M.s, pill_w, M.bot_h - 12.0f * M.s, (M.bot_h - 12.0f * M.s) * 0.5f, 10, 16, 24, 235);
		fs_art_draw_rounded_outline(&app->art, 14.0f * M.s, h - M.bot_h + 6.0f * M.s, pill_w, M.bot_h - 12.0f * M.s, (M.bot_h - 12.0f * M.s) * 0.5f, 200, 216, 228, 175);
		fs_art_draw_rounded_box(&app->art, 23.0f * M.s, h - M.bot_h + 13.0f * M.s, 11.0f * M.s, 11.0f * M.s, 5.5f * M.s,
			ready_maps ? 101 : 245, ready_maps ? 194 : 166, ready_maps ? 31 : 35, 255);
		fs_art_draw_text(&app->art, FS_FONT_BOLD, maps_hint,
			40.0f * M.s, h - M.bot_h + 12.0f * M.s, fs_sc_px(10.5f, M.s), 246, 250, 255, 255, pill_w - 34.0f * M.s);

		/* Glossy 3D Xbox Button Hints */
		th_w = floorf(220.0f * M.s);
		bx = 14.0f * M.s + pill_w + floorf(18.0f * M.s);
		if (bx + 320.0f * M.s < M.btn_bot_credits.x - 16.0f * M.s)
		{
			float cy = h - M.bot_h * 0.5f + 1.0f;
			const char *b_lbl = (app->screen == FS_SCREEN_WELCOME) ? "Offline" : "Back";
			const char *x_lbl = (app->screen == FS_SCREEN_WELCOME) ? "Create" : "Search";
			const char *y_lbl = (app->screen == FS_SCREEN_WELCOME) ? "Theme" : "Fireteam";
			fs_art_draw_xbox_dot(&app->art, bx, cy, btn_r, "A", 34, 197, 94);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, "Select", bx + 14.0f * M.s, cy - 7.0f * M.s, fs_sc_px(11.0f, M.s), 242, 248, 252, 255, 64.0f * M.s);
			bx += 74.0f * M.s;
			fs_art_draw_xbox_dot(&app->art, bx, cy, btn_r, "B", 239, 68, 68);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, b_lbl, bx + 14.0f * M.s, cy - 7.0f * M.s, fs_sc_px(11.0f, M.s), 242, 248, 252, 255, 64.0f * M.s);
			bx += 74.0f * M.s;
			fs_art_draw_xbox_dot(&app->art, bx, cy, btn_r, "X", 59, 130, 246);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, x_lbl, bx + 14.0f * M.s, cy - 7.0f * M.s, fs_sc_px(11.0f, M.s), 242, 248, 252, 255, 64.0f * M.s);
			bx += 74.0f * M.s;
			fs_art_draw_xbox_dot(&app->art, bx, cy, btn_r, "Y", 234, 179, 8);
			fs_art_draw_text(&app->art, FS_FONT_BOLD, y_lbl, bx + 14.0f * M.s, cy - 7.0f * M.s, fs_sc_px(11.0f, M.s), 242, 248, 252, 255, 74.0f * M.s);
		}

		if (dl_bar_txt[0])
		{
			dl_pw = floorf(192.0f * M.s);
			dl_px = M.btn_bot_bug.x - dl_pw - 8.0f * M.s;
			fs_art_pill_button(&app->art, dl_px, h - M.bot_h + 6.0f * M.s, dl_pw, M.bot_h - 12.0f * M.s, dl_bar_txt,
				fs_pt_in(app->mx, app->my, dl_px, h - M.bot_h + 6.0f * M.s, dl_pw, M.bot_h - 12.0f * M.s), 0,
				245, 166, 35, fs_sc_px(10.0f, M.s));
		}

		fs_art_pill_button(&app->art, M.btn_bot_bug.x, M.btn_bot_bug.y, M.btn_bot_bug.w, M.btn_bot_bug.h,
			"REPORT BUG",
			fs_pt_in(app->mx, app->my, M.btn_bot_bug.x, M.btn_bot_bug.y, M.btn_bot_bug.w, M.btn_bot_bug.h),
			app->screen == FS_SCREEN_BUG_REPORT, 239, 108, 68, fs_sc_px(9.6f, M.s));

		fs_art_pill_button(&app->art, M.btn_bot_credits.x, M.btn_bot_credits.y, M.btn_bot_credits.w, M.btn_bot_credits.h,
			"[F9] CREDITS & LICENSES",
			fs_pt_in(app->mx, app->my, M.btn_bot_credits.x, M.btn_bot_credits.y, M.btn_bot_credits.w, M.btn_bot_credits.h),
			app->screen == FS_SCREEN_CREDITS, 245, 184, 61, fs_sc_px(9.6f, M.s));

		snprintf(theme_lbl, sizeof(theme_lbl), "[T] THEME: %s", ov ? ov->short_name : "360 BLADES");
		fs_art_pill_button(&app->art, w - th_w - 14.0f * M.s, h - M.bot_h + 6.0f * M.s, th_w, M.bot_h - 12.0f * M.s, theme_lbl,
			fs_pt_in(app->mx, app->my, w - th_w - 14.0f * M.s, h - M.bot_h + 6.0f * M.s, th_w, M.bot_h - 12.0f * M.s),
			0, T->pri_r, T->pri_g, T->pri_b, fs_sc_px(10.2f, M.s));
	}

	if (app->toast[0])
	{
#ifdef _WIN32
		if (GetTickCount() <= app->toast_until_ms)
#endif
		fs_art_draw_pill(&app->art, M.btn_bot_bug.x - 418.0f * M.s, h - M.bot_h + 4.0f * M.s, 404.0f * M.s, 25.0f * M.s, app->toast,
			T->panel_r, T->panel_g, T->panel_b, 242, T->sec_r, T->sec_g, T->sec_b, 210, T->sec_r, T->sec_g, T->sec_b, 1, fs_sc_px(10.5f, M.s));
	}

	if (app->hub_guide_open)
		render_hub_quick_guide(app, w, h, M.s);

	if (app->intro.active && app->intro.exiting)
		fs_intro_render(&app->intro, &app->art, w, h);

	SDL_RenderPresent(app->renderer);
}

static void handle_guide_click(struct fs_app *app, const struct fs_chrome_metrics *M, float mx, float my)
{
	if (fs_pt_in(mx, my, M->btn_guide_close.x, M->btn_guide_close.y, M->btn_guide_close.w, M->btn_guide_close.h) ||
		!fs_pt_in(mx, my, M->guide_modal.x, M->guide_modal.y, M->guide_modal.w, M->guide_modal.h))
	{
		fs_guide_close(app);
		return;
	}
	if (fs_pt_in(mx, my, M->btn_guide_back.x, M->btn_guide_back.y, M->btn_guide_back.w, M->btn_guide_back.h))
	{
		fs_faberlive_guide_go_back();
		return;
	}
	if (fs_pt_in(mx, my, M->btn_guide_reload.x, M->btn_guide_reload.y, M->btn_guide_reload.w, M->btn_guide_reload.h))
	{
		fs_faberlive_guide_reload();
		return;
	}
	if (fs_pt_in(mx, my, M->btn_guide_ext.x, M->btn_guide_ext.y, M->btn_guide_ext.w, M->btn_guide_ext.h))
	{
		fs_faberlive_guide_open_external(&app->live);
		return;
	}
}




static void run_onboarding_autodetect(struct fs_app *app)
{
	int total_maps;
	const char *extra_hint = "";
#ifdef _WIN32
	static const char *const k_common[] = {
		"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Halo The Master Chief Collection\\halo1\\maps\\bloodgulch.map",
		"C:\\Program Files\\Steam\\steamapps\\common\\Halo The Master Chief Collection\\halo1\\maps\\bloodgulch.map",
		"C:\\Program Files (x86)\\Microsoft Games\\Halo Custom Edition\\maps\\bloodgulch.map",
		"C:\\Program Files (x86)\\Microsoft Games\\Halo\\MAPS\\bloodgulch.map"
	};
	size_t ci;
#endif
	if (!app) return;
	fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
	fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
	fs_model3d_retry();
	fs_rebuild_visible_list(app);
	total_maps = app->setup.xbox_maps_count + app->setup.custom_maps_count +
		app->setup.spv3_maps_count + app->setup.stubbs_maps_count;
#ifdef _WIN32
	if (total_maps == 0)
	{
		for (ci = 0; ci < sizeof(k_common) / sizeof(k_common[0]); ci++)
		{
			if (GetFileAttributesA(k_common[ci]) != INVALID_FILE_ATTRIBUTES)
			{
				extra_hint = " (MCC/CE install spotted on C:, click IMPORT MAPS FOLDER)";
				break;
			}
		}
	}
#endif
	if (total_maps > 0)
	{
		snprintf(app->onboarding.scan_status, sizeof(app->onboarding.scan_status),
			"Ready! Found %d shared maps in GAME MAPS%s.", total_maps, extra_hint);
	}
	else
	{
		snprintf(app->onboarding.scan_status, sizeof(app->onboarding.scan_status),
			"No maps in GAME MAPS yet%s.", extra_hint);
	}
}

static void handle_mouse_click(struct fs_app *app, float mx, float my)
{
	float w = (float)app->win_w;
	float h = (float)app->win_h;
	struct fs_chrome_metrics M;
	int i;

	fs_compute_chrome_metrics_ex(app, w, h, app->hub_panel, &M);
	app->mx = mx;
	app->my = my;

	if (app->overlay_mode)
	{
		float mon_w = (float)(app->dump_headless ? w : (app->ov_mon_w > 0 ? app->ov_mon_w : w));
		float mon_h = (float)(app->dump_headless ? h : (app->ov_mon_h > 0 ? app->ov_mon_h : h));
		float s = fs_clampf_val(mon_h / 720.0f, 0.85f, 1.55f);
		int ed_out = -1;
		char toast_msg[192] = "";
		int gact;

		if (!app->overlay_visible)
			return;
		if (fs_faberlive_guide_is_open())
		{
			struct fs_chrome_metrics GM;
			fs_compute_chrome_metrics(mon_w, mon_h, 0, &GM);
			handle_guide_click(app, &GM, mx, my);
			return;
		}
		if (handle_friend_request_popup_click(app, mon_w, mon_h, s, floorf(62.0f * s), mx, my))
			return;
		gact = fs_live_ui_handle_guide_overlay_click(
			&app->live_ui, &app->live, &app->ov_themes, &app->packs, &app->cfg, app->toml_path, app->rt,
			mx, my, mon_w, mon_h, &ed_out, toast_msg, sizeof(toast_msg));
		if (gact == FS_GUIDE_ACT_RESUME)
			overlay_hide(app);
		else if (gact == FS_GUIDE_ACT_RETURN_HUB)
		{
			if (app->attach_only_mode)
			{
				overlay_hide(app);
#ifdef _WIN32
				{
					char hub_exe[640] = "";
					DWORD elen = GetModuleFileNameA(NULL, hub_exe, (DWORD)sizeof(hub_exe));
					if (elen > 0 && elen < sizeof(hub_exe))
						ShellExecuteA(NULL, "open", hub_exe, "--skip-intro", NULL, SW_SHOWNORMAL);
				}
#endif
			}
			else if (!app->live_ui.overlay_is_external)
			{
				fs_session_request_close(&app->session);
				fs_show_toast(app, "Returning game to FaberOnline Hub...");
			}
			else
				overlay_hide(app);
		}
		else if (gact == FS_GUIDE_ACT_WEB_GUIDE)
			fs_guide_open_or_sync(app, 1);
		else if (gact == FS_GUIDE_ACT_TOGGLE_MUTE)
		{
			app->cfg.ui_sound_muted ^= 1;
			fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
			fs_config_save(&app->cfg, app->toml_path);
		}
		else if (gact == FS_GUIDE_ACT_CYCLE_THEME)
			cycle_overlay_theme(app);
		else if (gact == FS_GUIDE_ACT_SUB_TOGGLED)
		{
#ifdef _WIN32
			overlay_update_curved_rgn(app);
#endif
			fs_audio_play(&app->audio, app->live_ui.guide_sub_open ? FS_SFX_GUIDE_OPEN : FS_SFX_GUIDE_CLOSE);
		}
		else if (gact == FS_GUIDE_ACT_THEME_CHANGED)
		{
			fs_art_clear_text_cache(&app->art);
			if (toast_msg[0]) fs_show_toast(app, toast_msg);
		}
		else if (gact == FS_GUIDE_ACT_JOIN_FRIEND)
		{
			overlay_hide(app);
			fs_launch_join_target(app, app->live_ui.pending_join_game, app->live_ui.pending_join_addr);
		}
		else if (gact == FS_GUIDE_ACT_TOAST && toast_msg[0])
			fs_show_toast(app, toast_msg);
		return;
	}

	if (app->hub_guide_open)
	{
		handle_hub_quick_guide_click(app, w, h, M.s, mx, my);
		return;
	}

	if (app->onboarding.open)
	{
		int ed_out = -1;
		char toast_msg[192] = "";
		float mw = floorf(840.0f * M.s);
		float mh = floorf(460.0f * M.s);
		float ox, oy;
		int act;
		if (mw > w - 40.0f * M.s) mw = w - 40.0f * M.s;
		if (mh > M.body_h - 32.0f * M.s) mh = M.body_h - 32.0f * M.s;
		ox = floorf((w - mw) * 0.5f);
		oy = M.top_h + floorf((M.body_h - mh) * 0.5f);
		act = fs_onboarding_handle_click(&app->onboarding, mx, my, ox, oy, mw, mh, &ed_out, toast_msg, sizeof(toast_msg));
		if (act == FS_ONB_ACT_AUTODETECT)
		{
			run_onboarding_autodetect(app);
			fs_show_toast(app, app->onboarding.scan_status[0] ? app->onboarding.scan_status : "Map scan complete.");
		}
		else if (act == FS_ONB_ACT_IMPORT_XBOX || act == FS_ONB_ACT_IMPORT_STUBBS_ISO)
		{
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
			fs_toggle_drawer(app, 2);
		}
		else if (act == FS_ONB_ACT_QUEUE_ED && ed_out >= 0 && ed_out < FS_EDITION_COUNT)
		{
			if (app->rt[ed_out].exe_present)
			{
				fs_show_toast(app, "Edition already installed.");
			}
			else if (fs_downloads_queue_edition(&app->downloads, ed_out, (ed_out == FS_ED_MANTLECS && _stricmp(app->cfg.mantlecs_channel, "beta") == 0)))
			{
				const struct fs_edition_desc *ed = fs_editions_get(ed_out);
				fs_show_toast(app, ed ? ed->title : "Queued edition in background.");
			}
			else
			{
				fs_show_toast(app, "Unable to queue selected edition.");
			}
		}
		else if (act == FS_ONB_ACT_QUEUE_RECOMMENDED)
		{
			int qcnt = 0;
			if (!app->rt[FS_ED_FABERCE].exe_present && fs_downloads_queue_edition(&app->downloads, FS_ED_FABERCE, 0))
				qcnt++;
			if (!app->rt[FS_ED_OPENFORGE].exe_present && fs_downloads_queue_edition(&app->downloads, FS_ED_OPENFORGE, 0))
				qcnt++;
			fs_show_toast(app, qcnt > 0 ? "Queued recommended Halo CE editions in background." : "Recommended editions are already ready.");
		}
		else if (act == FS_ONB_ACT_INLINE_LOGIN)
		{
			if (!app->onboarding.user_draft[0] || !app->onboarding.pass_draft[0])
			{
				fs_show_toast(app, "Enter both username and password.");
			}
			else
			{
				fs_faberlive_auth_login(&app->live, app->onboarding.user_draft, app->onboarding.pass_draft);
				fs_show_toast(app, "Signing in to halostats.cc...");
			}
		}
		else if (act == FS_ONB_ACT_INLINE_CODE_LOGIN)
		{
			if (strlen(app->onboarding.code_draft) < 6)
			{
				fs_show_toast(app, "Enter your 6-digit device link code.");
			}
			else
			{
				fs_faberlive_auth_login_by_code(&app->live, app->onboarding.code_draft);
				fs_show_toast(app, "Verifying 6-digit device code...");
			}
		}
		else if (act == FS_ONB_ACT_OPEN_SPARTAN)
		{
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
			fs_switch_hub_panel(app, FS_PANEL_SPARTAN);
		}
		else if (act == FS_ONB_ACT_FINISH)
		{
			if (app->onboarding.gamertag_draft[0] && strcmp(app->onboarding.gamertag_draft, app->live.gamertag) != 0)
			{
				snprintf(app->live.gamertag, sizeof(app->live.gamertag), "%s", app->onboarding.gamertag_draft);
				fs_faberlive_set_gamertag(&app->live, app->onboarding.gamertag_draft);
			}
			app->onboarding.open = 0;
			app->cfg.first_run_done = 1;
			fs_config_save(&app->cfg, app->toml_path);
			fs_audio_play(&app->audio, FS_SFX_INVITE);
			fs_show_toast(app, "Welcome to FaberOnline!");
		}
		else if (toast_msg[0])
		{
			fs_show_toast(app, toast_msg);
		}
		if (app->onboarding.input_focused || app->onboarding.auth_focus > 0) SDL_StartTextInput(app->window);
		else SDL_StopTextInput(app->window);
		return;
	}

	if (app->cg_modal_open)
	{
		handle_cg_modal_click(app, w, h, M.s, mx, my);
		return;
	}

	/* Top Bar & Popup Actions */
	if (handle_friend_request_popup_click(app, w, h, M.s, M.bot_h, mx, my))
		return;
	if (fs_pt_in(mx, my, M.btn_bot_bug.x, M.btn_bot_bug.y, M.btn_bot_bug.w, M.btn_bot_bug.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->active_drawer = 0;
		if (app->screen == FS_SCREEN_BUG_REPORT)
		{
			app->screen = FS_SCREEN_MAIN;
			app->bug_report.focus_field = 0;
			SDL_StopTextInput(app->window);
		}
		else
		{
			int active_ed = FS_ED_FABERCE;
			int is_cust = 0;
			const char *cust_name = NULL;
			if (app->hub_panel == FS_PANEL_PLAY)
			{
				struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
				int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
				if (app->selected_list_idx >= 0 && app->selected_list_idx < tot)
				{
					if (rows[app->selected_list_idx].kind == 0)
						active_ed = resolve_play_card_ed_idx(app, rows[app->selected_list_idx].idx);
					else if (rows[app->selected_list_idx].kind == 1)
					{
						is_cust = 1;
						cust_name = app->custom_games.items[rows[app->selected_list_idx].idx].name;
					}
				}
			}
			else
			{
				active_ed = -1;
			}
			fs_bug_report_open(&app->bug_report, active_ed, is_cust, cust_name, app->suite_root, app->rt, "SDL3", app->cfg.hub_theme);
			app->screen = FS_SCREEN_BUG_REPORT;
			if (!app->bug_report.third_party_notice)
				SDL_StartTextInput(app->window);
		}
		fs_audio_play(&app->audio, FS_SFX_BLADE);
		return;
	}
	if (fs_pt_in(mx, my, M.btn_bot_credits.x, M.btn_bot_credits.y, M.btn_bot_credits.w, M.btn_bot_credits.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->active_drawer = 0;
		app->credits.tab = 0;
		app->credits.scroll = 0;
		app->screen = (app->screen == FS_SCREEN_CREDITS) ? FS_SCREEN_MAIN : FS_SCREEN_CREDITS;
		fs_audio_play(&app->audio, FS_SFX_BLADE);
		return;
	}
	if (fs_pt_in(mx, my, w - floorf(220.0f * M.s) - 14.0f * M.s, h - M.bot_h + 4.0f * M.s, floorf(220.0f * M.s), 25.0f * M.s))
	{
		cycle_overlay_theme(app);
		return;
	}
	{
		float brand_w = (float)fs_art_measure_text(&app->art, FS_FONT_HALO, fs_sc_px(21.0f, M.s), "FABERONLINE");
		float ver_x = 54.0f * M.s + brand_w + 10.0f * M.s;
		if (fs_pt_in(mx, my, ver_x, 14.0f * M.s, 72.0f * M.s, 20.0f * M.s))
		{
			if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
			app->active_drawer = 0;
			app->credits.tab = 5;
			app->credits.scroll = 0;
			app->screen = FS_SCREEN_CREDITS;
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			return;
		}
		if (app->downloads.hub_update_available && app->downloads.hub_latest_ver[0])
		{
			float ux = ver_x + 78.0f * M.s;
			if (fs_pt_in(mx, my, ux, 14.0f * M.s, 118.0f * M.s, 20.0f * M.s))
			{
				if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
				app->screen = FS_SCREEN_MAIN;
				fs_toggle_drawer(app, 1);
				return;
			}
		}
	}
	if (app->palette.open)
	{
		struct fs_palette_item picked;
		int pact = fs_palette_handle_click(&app->palette, mx, my, w, h, M.s, &picked);
		if (pact == 1)
			execute_palette_item(app, &picked);
		else if (pact == -1)
			SDL_StopTextInput(app->window);
		return;
	}
	if (fs_pt_in(mx, my, M.btn_search.x, M.btn_search.y, M.btn_search.w, M.btn_search.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		fs_palette_open(&app->palette);
		fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
		SDL_StartTextInput(app->window);
		fs_audio_play(&app->audio, FS_SFX_CLICK);
		return;
	}
	{
		struct fs_invite_entry inv;
		if (first_active_invite(app, &inv))
		{
			float inv_w = floorf(344.0f * M.s);
			float inv_h = floorf(88.0f * M.s);
			float ix = w - inv_w - (M.fireteam_rail.w > 0.0f ? (M.fireteam_rail.w + 24.0f * M.s) : 16.0f * M.s);
			float iy = h - M.bot_h - inv_h - 12.0f * M.s;
			if (fs_pt_in(mx, my, ix + 14.0f * M.s, iy + inv_h - 34.0f * M.s, 148.0f * M.s, 26.0f * M.s))
			{
				int ed_i, k;
#ifdef _WIN32
				if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				for (k = 0; k < app->live.invite_count; k++)
				{
					if (app->live.invites[k].id == inv.id)
						app->live.invites[k].dismissed = 1;
				}
#ifdef _WIN32
				if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				fs_faberlive_ack_invite_async(&app->live, inv.id);
				ed_i = fs_editions_find_by_slug(inv.game_id[0] ? inv.game_id : "faberce");
				if (ed_i < 0) ed_i = FS_ED_FABERCE;
				fs_audio_play(&app->audio, FS_SFX_INVITE);
				launch_edition_by_id_with_join(app, ed_i, inv.join_address);
				return;
			}
			if (fs_pt_in(mx, my, ix + 170.0f * M.s, iy + inv_h - 34.0f * M.s, 108.0f * M.s, 26.0f * M.s))
			{
				int k;
#ifdef _WIN32
				if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				for (k = 0; k < app->live.invite_count; k++)
				{
					if (app->live.invites[k].id == inv.id)
						app->live.invites[k].dismissed = 1;
				}
#ifdef _WIN32
				if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
				fs_faberlive_ack_invite_async(&app->live, inv.id);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, "Dismissed invite.");
				return;
			}
		}
	}
	if (fs_pt_in(mx, my, M.id_card.x, M.id_card.y, M.id_card.w, M.id_card.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->active_drawer = 0;
		app->hub_guide_open = !app->hub_guide_open;
		fs_audio_play(&app->audio, app->hub_guide_open ? FS_SFX_GUIDE_OPEN : FS_SFX_GUIDE_CLOSE);
		return;
	}
	if (fs_pt_in(mx, my, M.btn_dl.x, M.btn_dl.y, M.btn_dl.w, M.btn_dl.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		fs_toggle_drawer(app, 1);
		return;
	}
	if (fs_pt_in(mx, my, M.btn_audio.x, M.btn_audio.y, M.btn_audio.w, M.btn_audio.h))
	{
		fs_set_big_picture_mode(app, !app->big_picture_mode, 1);
		fs_audio_play(&app->audio, FS_SFX_BLADE);
		fs_show_toast(app, app->big_picture_mode ? "Big Picture Mode ON ([F11] to exit)." : "Desktop Mode restored.");
		return;
	}
	if (fs_pt_in(mx, my, M.btn_settings.x, M.btn_settings.y, M.btn_settings.w, M.btn_settings.h))
	{
		if (fs_faberlive_guide_is_open()) fs_faberlive_guide_close(&app->live);
		app->screen = FS_SCREEN_MAIN;
		fs_toggle_drawer(app, 2);
		return;
	}
	if (fs_pt_in(mx, my, M.btn_fireteam.x, M.btn_fireteam.y, M.btn_fireteam.w, M.btn_fireteam.h))
	{
		fs_switch_hub_panel(app, app->hub_panel == FS_PANEL_FIRETEAM ? FS_PANEL_PLAY : FS_PANEL_FIRETEAM);
		return;
	}

	if (fs_faberlive_guide_is_open())
	{
		handle_guide_click(app, &M, mx, my);
		return;
	}

	if (app->screen == FS_SCREEN_WELCOME && app->active_drawer == 0)
	{
		float wx = floorf(14.0f * M.s);
		float wy = M.top_h + floorf(10.0f * M.s);
		float ww = w - wx * 2.0f;
		float wh = M.body_h - floorf(20.0f * M.s);
		int widx = -1;
		char wtoast[128] = "";
		int wact = fs_welcome_handle_click(&app->welcome, mx, my, wx, wy, ww, wh, M.s, &widx, wtoast, sizeof(wtoast));
		if (wact == FS_WEL_ACT_TOGGLE_AUTO && widx >= 0)
		{
			int on = fs_welcome_set_auto_signin(&app->welcome, widx);
			const char *nm = app->welcome.accounts[widx].profile_name[0] ? app->welcome.accounts[widx].profile_name : app->welcome.accounts[widx].username;
			snprintf(wtoast, sizeof(wtoast), on ? "Auto Sign-In enabled for %s" : "Auto Sign-In disabled for %s", nm);
			fs_show_toast(app, wtoast);
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		else if (wact == FS_WEL_ACT_SIGNIN_SAVED && widx >= 0 && widx < app->welcome.account_count)
		{
			const struct fs_saved_account *sa = &app->welcome.accounts[widx];
			if (sa->token[0])
			{
				fs_faberlive_activate_saved_session(&app->live, sa->token, sa->user_id, sa->username,
					sa->profile_name, sa->primary_device_id, sa->linked_count, sa->this_pc_linked);
				app->last_account_signed_in = 1;
				app->screen = FS_SCREEN_MAIN;
				fs_switch_hub_panel(app, FS_PANEL_PLAY);
				SDL_StopTextInput(app->window);
				snprintf(wtoast, sizeof(wtoast), "Signed in as %s", sa->profile_name[0] ? sa->profile_name : sa->username);
				fs_show_toast(app, wtoast);
				fs_audio_play(&app->audio, FS_SFX_LAUNCH);
			}
			else
			{
				fs_show_toast(app, "Saved token unavailable - sign in with your password.");
				fs_audio_play(&app->audio, FS_SFX_BACK);
			}
		}
		else if (wact == FS_WEL_ACT_REMOVE_SAVED && widx >= 0)
		{
			fs_welcome_remove_account(&app->welcome, widx);
			fs_show_toast(app, "Removed saved account from this PC.");
			fs_audio_play(&app->audio, FS_SFX_BACK);
		}
		else if (wact == FS_WEL_ACT_SUBMIT_LOGIN)
		{
			if (!app->welcome.user_draft[0] || !app->welcome.pass_draft[0])
				fs_show_toast(app, "Enter username and password.");
			else
			{
				app->welcome_remember_pending = app->welcome.remember_checked;
				app->welcome_auto_pending = app->welcome.auto_checked;
				app->welcome.awaiting_auth_enter = 1;
				fs_faberlive_auth_login(&app->live, app->welcome.user_draft, app->welcome.pass_draft);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (wact == FS_WEL_ACT_SUBMIT_CREATE)
		{
			if (!app->welcome.user_draft[0] || !app->welcome.pass_draft[0])
				fs_show_toast(app, "Enter username and password.");
			else
			{
				app->welcome_remember_pending = 1;
				app->welcome_auto_pending = app->welcome.auto_checked;
				app->welcome.awaiting_auth_enter = 1;
				fs_faberlive_auth_register(&app->live, app->welcome.user_draft,
					app->welcome.tag_draft[0] ? app->welcome.tag_draft : app->welcome.user_draft,
					app->welcome.pass_draft);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (wact == FS_WEL_ACT_SUBMIT_CODE)
		{
			if (!app->welcome.code_draft[0])
				fs_show_toast(app, "Enter your 6-digit link code.");
			else
			{
				app->welcome_remember_pending = 1;
				app->welcome_auto_pending = app->welcome.auto_checked;
				app->welcome.awaiting_auth_enter = 1;
				fs_faberlive_auth_login_by_code(&app->live, app->welcome.code_draft);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
			}
		}
		else if (wact == FS_WEL_ACT_CONTINUE_OFFLINE)
		{
			app->welcome.awaiting_auth_enter = 0;
			app->screen = FS_SCREEN_MAIN;
			fs_switch_hub_panel(app, FS_PANEL_PLAY);
			SDL_StopTextInput(app->window);
			fs_show_toast(app, "Continuing offline - switch accounts anytime in the top bar.");
			fs_audio_play(&app->audio, FS_SFX_CLICK);
		}
		else if (wtoast[0])
		{
			fs_show_toast(app, wtoast);
		}
		if (app->welcome.focus_field > 0 && app->screen == FS_SCREEN_WELCOME)
			SDL_StartTextInput(app->window);
		return;
	}

	if (app->screen == FS_SCREEN_BUG_REPORT)
	{
		handle_bug_report_modal_click(app, M.credits_modal.x, M.credits_modal.y, M.credits_modal.w, M.credits_modal.h, M.s, mx, my);
		return;
	}
	if (app->screen == FS_SCREEN_CREDITS)
	{
		float x = M.credits_modal.x, y = M.credits_modal.y, mw = M.credits_modal.w, mh = M.credits_modal.h;
		float pad = 20.0f * M.s;
		int tcount = fs_credits_tab_count();
		float tw = (mw - pad * 2.0f - (float)(tcount - 1) * (8.0f * M.s)) / (float)(tcount > 0 ? tcount : 1);
		int ecount;
		if (!fs_pt_in(mx, my, x, y, mw, mh) || fs_pt_in(mx, my, x + mw - pad - 116.0f * M.s, y + 13.0f * M.s, 116.0f * M.s, 28.0f * M.s))
		{
			app->screen = FS_SCREEN_MAIN;
			return;
		}
#ifdef _WIN32
		if (fs_pt_in(mx, my, x + mw - pad - 384.0f * M.s, y + 13.0f * M.s, 126.0f * M.s, 28.0f * M.s))
		{
			char p[700];
			snprintf(p, sizeof(p), "%s\\Documentation\\CREDITS.MD", app->suite_root);
			if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES)
				snprintf(p, sizeof(p), "%s\\CREDITS.MD", app->suite_root);
			ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL);
			fs_show_toast(app, "Opened CREDITS.MD.");
			return;
		}
		if (fs_pt_in(mx, my, x + mw - pad - 250.0f * M.s, y + 13.0f * M.s, 126.0f * M.s, 28.0f * M.s))
		{
			char p[700];
			snprintf(p, sizeof(p), "%s\\Documentation\\LICENSE.txt", app->suite_root);
			if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES)
				snprintf(p, sizeof(p), "%s\\LICENSE", app->suite_root);
			ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL);
			fs_show_toast(app, "Opened LICENSE.txt.");
			return;
		}
#endif
		tw = (mw - pad * 2.0f - (float)(tcount - 1) * (6.0f * M.s)) / (float)(tcount > 0 ? tcount : 1);
		for (i = 0; i < tcount; i++)
		{
			if (fs_pt_in(mx, my, x + pad + (float)i * (tw + 6.0f * M.s), y + 52.0f * M.s, tw, 32.0f * M.s))
			{
				app->credits.tab = i;
				app->credits.scroll = 0;
				return;
			}
		}
		ecount = fs_credits_entry_count(app->credits.tab);
		{
			float list_y = y + (app->credits.tab == 5 ? 148.0f * M.s : 96.0f * M.s);
			float card_h = 80.0f * M.s, card_gap = 8.0f * M.s;
			int max_vis = (int)((y + mh - 18.0f * M.s - list_y) / (card_h + card_gap));
			int start = app->credits.scroll;
			if (max_vis < 1) max_vis = 1;
			if (start > ecount - max_vis) start = ecount - max_vis;
			if (start < 0) start = 0;
			for (i = start; i < ecount && (i - start) < max_vis; i++)
			{
				const struct fs_credit_entry *ce = fs_credits_entry_get(app->credits.tab, i);
				float cy = list_y + (float)(i - start) * (card_h + card_gap);
				float cw = mw - pad * 2.0f;
				if (ce && ce->url && ce->url[0] &&
					fs_pt_in(mx, my, x + pad + cw - 110.0f * M.s, cy + 42.0f * M.s, 98.0f * M.s, 26.0f * M.s))
				{
					SDL_SetClipboardText(ce->url);
					fs_show_toast(app, "Copied upstream URL to clipboard.");
					return;
				}
			}
		}
		return;
	}

	/* Slide-Over Drawers */
	if (app->active_drawer == 1 || app->active_drawer == 2)
	{
		float s = M.s;
		float dx = M.drawer_rect.x, dy = M.drawer_rect.y, dw = M.drawer_rect.w, dh = M.drawer_rect.h;
		if (!fs_pt_in(mx, my, dx, dy, dw, dh) ||
			fs_pt_in(mx, my, dx + dw - 114.0f * s, dy + 11.0f * s, 96.0f * s, 26.0f * s))
		{
			fs_toggle_drawer(app, 0);
			return;
		}
		if (app->active_drawer == 1)
		{
			char toast_msg[192] = "";
			if (fs_downloads_handle_click(&app->downloads, app->rt, &app->cfg, mx, my,
				dx + 10.0f * s, dy + 50.0f * s, dw - 20.0f * s, dh - 58.0f * s, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			{
				fs_show_toast(app, toast_msg);
			}
		}
		else
		{
			float py = dy + 54.0f * s;
			float py2 = py + 34.0f * s;
			float lbl_w = 78.0f * s;
			float row_x = dx + 14.0f * s + lbl_w;
			float row_w = dw - 28.0f * s - lbl_w;
			float pw6 = floorf((row_w - 30.0f * s) / 6.0f);
			float pw4 = floorf((row_w - 18.0f * s) / 4.0f);
			int res;
			if (fs_pt_in(mx, my, dx + dw - 422.0f * s, dy + 11.0f * s, 148.0f * s, 26.0f * s))
			{
				int was_testing = (_stricmp(app->cfg.update_channel, "testing") == 0);
				snprintf(app->cfg.update_channel, sizeof(app->cfg.update_channel), "%s", was_testing ? "stable" : "testing");
				fs_config_save(&app->cfg, app->toml_path);
				app->downloads.cfg_copy = app->cfg;
				fs_downloads_check_installed_async(&app->downloads, app->rt, (_stricmp(app->cfg.mantlecs_channel, "beta") == 0));
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, was_testing ? "Update channel switched to STABLE." : "Update channel switched to TESTING (pre-release).");
				return;
			}
			if (fs_pt_in(mx, my, dx + dw - 266.0f * s, dy + 11.0f * s, 144.0f * s, 26.0f * s))
			{
				app->active_drawer = 0;
				app->credits.tab = 0;
				app->credits.scroll = 0;
				app->screen = FS_SCREEN_CREDITS;
				return;
			}
			if (fs_pt_in(mx, my, row_x, py, pw6, 26.0f * s))
			{
				app->cfg.ui_sound_muted ^= 1;
				fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
				fs_config_save(&app->cfg, app->toml_path);
				if (!app->cfg.ui_sound_muted) fs_audio_play(&app->audio, FS_SFX_CLICK);
				return;
			}
			if (fs_pt_in(mx, my, row_x + (pw6 + 6.0f * s), py, pw6, 26.0f * s))
			{
				fs_set_big_picture_mode(app, !app->big_picture_mode, 1);
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				fs_show_toast(app, app->big_picture_mode ? "Big Picture Mode ON ([F11] to exit)." : "Desktop Mode restored.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + 2.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s))
			{
				app->cfg.smooth_motion ^= 1;
				fs_config_save(&app->cfg, app->toml_path);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.smooth_motion ? "Smooth 150ms motion enabled." : "Instant blade motion enabled.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + 3.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s))
			{
				app->cfg.discord_rpc ^= 1;
				fs_discord_set_enabled(&app->discord, app->cfg.discord_rpc);
				fs_config_save(&app->cfg, app->toml_path);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.discord_rpc ? "Discord Rich Presence enabled." : "Discord Rich Presence disabled.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + 4.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s))
			{
				app->cfg.skip_startup_intro ^= 1;
				fs_config_save(&app->cfg, app->toml_path);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.skip_startup_intro ? "Startup intro will be skipped." : "Startup intro enabled.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + 5.0f * (pw6 + 6.0f * s), py, pw6, 26.0f * s))
			{
				app->active_drawer = 0;
				app->onboarding.open = 1;
				app->onboarding.step = 0;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				return;
			}
			if (fs_pt_in(mx, my, row_x, py2, pw4, 24.0f * s))
			{
				app->cfg.show_custom_visors ^= 1;
				app->live.cosmetics.visor_enabled = app->cfg.show_custom_visors;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.show_custom_visors ? "Custom Visor styles enabled." : "Custom Visor styles hidden.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + (pw4 + 6.0f * s), py2, pw4, 24.0f * s))
			{
				app->cfg.show_armor_fx ^= 1;
				app->live.cosmetics.armor_fx_enabled = app->cfg.show_armor_fx;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.show_armor_fx ? "Mythic Armor Effects enabled." : "Mythic Armor Effects hidden.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + 2.0f * (pw4 + 6.0f * s), py2, pw4, 24.0f * s))
			{
				app->cfg.show_weapon_skins ^= 1;
				app->live.cosmetics.weapon_skins_enabled = app->cfg.show_weapon_skins;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.show_weapon_skins ? "Weapon Skins enabled." : "Weapon Skins hidden.");
				return;
			}
			if (fs_pt_in(mx, my, row_x + 3.0f * (pw4 + 6.0f * s), py2, pw4, 24.0f * s))
			{
				app->cfg.show_armor_skins ^= 1;
				app->live.cosmetics.armor_skins_enabled = app->cfg.show_armor_skins;
				fs_config_save(&app->cfg, app->toml_path);
				fs_faberlive_cosmetics_save(&app->live);
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, app->cfg.show_armor_skins ? "Armor Skins enabled." : "Armor Skins hidden.");
				return;
			}
			res = fs_setup_handle_click(&app->setup, mx, my,
				dx + 10.0f * s, dy + 128.0f * s, dw - 20.0f * s, dh - 152.0f * s,
				app->suite_root, app->toml_path, &app->cfg, app->rt);
			if (res == 2)
			{
				app->active_drawer = 0;
				open_custom_game_modal(app, -1);
			}
			else if (res)
			{
				fs_rebuild_visible_list(app);
			}
		}
		return;
	}

	/* Bottom-Strip Downloads Pill */
	{
		char dl_bar_txt[96] = "";
		int dl_badge = 0;
		fs_downloads_active_summary(&app->downloads, app->rt, dl_bar_txt, sizeof(dl_bar_txt), &dl_badge);
		if (dl_bar_txt[0])
		{
			float dl_pw = floorf(192.0f * M.s);
			float dl_px = M.btn_bot_bug.x - dl_pw - 8.0f * M.s;
			if (fs_pt_in(mx, my, dl_px, h - M.bot_h + 4.0f * M.s, dl_pw, 25.0f * M.s))
			{
				app->screen = FS_SCREEN_MAIN;
				fs_toggle_drawer(app, 1);
				return;
			}
		}
	}

	/* Switch 6 Hub Panel Spines using exact curved+tab-ear hit-test */
	{
		int hit_blade = fs_hit_test_hub_blade_spine(&M, app->hub_panel, w, mx, my);
		if (hit_blade >= 0 && hit_blade != app->hub_panel)
		{
			app->social_v4.rail_chat_focused = 0;
			fs_switch_hub_panel(app, hit_blade);
			return;
		}
	}

	/* Active Panel Content Clicks */
	if (app->hub_panel == FS_PANEL_COMMUNITY)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		if (fs_social_v4_click_community(&app->social_v4, &app->live, &app->packs, mx, my,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &act))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			handle_v4_action(app, &act);
		}
	}
	else if (app->hub_panel == FS_PANEL_PLAY)
	{
		float s = M.s;
		float cx = M.hub_content.x, cy = M.hub_content.y;
		float stage_y = cy;
		float stage_h = M.hub_content.h;
		struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
		SDL_FRect row_rects[FS_EDITION_COUNT + 64 + 4];
		int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
		struct fs_play_grid G;
		float list_w, det_x, det_w, add_btn_h, list_h;

		compute_play_row_rects(&M, rows, tot, &G, row_rects);
		list_w = G.list_w;
		det_x = G.det_x;
		det_w = G.det_w;
		add_btn_h = G.add_btn_h;
		list_h = G.list_h;

		if (fs_pt_in(mx, my, cx, cy + list_h + 8.0f * s, list_w, add_btn_h))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			open_custom_game_modal(app, -1);
			return;
		}
		for (i = 0; i < tot; i++)
		{
			if (fs_pt_in(mx, my, row_rects[i].x, row_rects[i].y, row_rects[i].w, row_rects[i].h))
			{
				if (play_row_is_wip(&rows[i]))
					return;
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				app->play_build_menu_open = 0;
				app->selected_list_idx = i;
				return;
			}
		}

		if (app->selected_list_idx >= 0 && app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 0)
		{
			int row_ed_idx = rows[app->selected_list_idx].idx;
			int ed_idx = resolve_play_card_ed_idx(app, row_ed_idx);
			int is_unified_halo = is_halo_unified_row(row_ed_idx);
			const struct fs_edition_desc *ed = fs_editions_get(ed_idx);
			const struct fs_edition_runtime *r = &app->rt[ed_idx];
			float btn_y = stage_y + stage_h - floorf(54.0f * s);
			float bar_y = btn_y - floorf(38.0f * s);

			if (ed_idx == FS_ED_FABERTHEATER)
			{
				if (fs_pt_in(mx, my, det_x + 20.0f * s, bar_y, 174.0f * s, 28.0f * s))
				{
					char tcfg[640], tline[512];
					char tlines[64][512];
					int tcnt = 0, tupd = 0, ti = 0, thdr = 0;
					FILE *tf;
					app->cfg.theater_auto_record = app->cfg.theater_auto_record ? 0 : 1;
					fs_config_save(&app->cfg, app->toml_path);
					snprintf(tcfg, sizeof(tcfg), "%s\\Suite\\SharedTheater\\theater_config.toml", app->suite_root);
					tf = fopen(tcfg, "rb");
					if (tf)
					{
						while (tcnt < 64 && fgets(tlines[tcnt], (int)sizeof(tlines[0]), tf))
						{
							char *tp = tlines[tcnt];
							while (*tp == ' ' || *tp == '\t') tp++;
							if (strncmp(tp, "auto_record", 11) == 0 && (tp[11] == ' ' || tp[11] == '\t' || tp[11] == '='))
							{
								snprintf(tlines[tcnt], sizeof(tlines[0]), "auto_record = %s\n", app->cfg.theater_auto_record ? "true" : "false");
								tupd = 1;
							}
							tcnt++;
						}
						fclose(tf);
					}
					tf = fopen(tcfg, "wb");
					if (tf)
					{
						if (tcnt == 0)
						{
							fprintf(tf, "# FaberTheater configuration\n[theater]\nauto_record = %s\n", app->cfg.theater_auto_record ? "true" : "false");
						}
						else
						{
							for (ti = 0; ti < tcnt; ti++)
							{
								if (strstr(tlines[ti], "[theater]")) thdr = 1;
								fputs(tlines[ti], tf);
							}
							if (!tupd)
							{
								if (!thdr) fprintf(tf, "\n[theater]\n");
								fprintf(tf, "auto_record = %s\n", app->cfg.theater_auto_record ? "true" : "false");
							}
						}
						fclose(tf);
					}
					(void)tline;
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, app->cfg.theater_auto_record ? "FaberTheater auto-record enabled." : "FaberTheater auto-record paused.");
					return;
				}
				if (fs_pt_in(mx, my, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_LAUNCH);
					launch_edition_by_id(app, FS_ED_FABERTHEATER);
					return;
				}
				if (fs_pt_in(mx, my, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					if (r->is_linked)
					{
						fs_edition_unlink(FS_ED_FABERTHEATER, &app->cfg);
						fs_config_save(&app->cfg, app->toml_path);
						fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
						fs_show_toast(app, "Unlinked custom FaberTheater path.");
					}
					else
					{
						char picked[600];
						if (fs_pick_file_dialog("Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0",
							"Link Existing FaberTheater.exe", picked, sizeof(picked)))
						{
							if (fs_edition_link_existing(FS_ED_FABERTHEATER, picked, &app->cfg))
							{
								fs_config_save(&app->cfg, app->toml_path);
								fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
								fs_rebuild_visible_list(app);
								fs_show_toast(app, "Linked existing FaberTheater executable.");
							}
						}
					}
					return;
				}
			}
			if (ed_idx == FS_ED_MANTLECS)
			{
				if (fs_pt_in(mx, my, det_x + 20.0f * s, bar_y, 132.0f * s, 28.0f * s))
				{
					snprintf(app->cfg.mantlecs_channel, sizeof(app->cfg.mantlecs_channel), "stable");
					fs_config_save(&app->cfg, app->toml_path);
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, "Mantle CS channel: Stable Portable.");
					return;
				}
				if (fs_pt_in(mx, my, det_x + 158.0f * s, bar_y, 126.0f * s, 28.0f * s))
				{
					snprintf(app->cfg.mantlecs_channel, sizeof(app->cfg.mantlecs_channel), "beta");
					fs_config_save(&app->cfg, app->toml_path);
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, "Mantle CS channel: Beta Portable.");
					return;
				}
				if (fs_pt_in(mx, my, det_x + 20.0f * s, btn_y, 210.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_LAUNCH);
					launch_edition_by_id(app, FS_ED_MANTLECS);
					return;
				}
				if (fs_pt_in(mx, my, det_x + 240.0f * s, btn_y, 164.0f * s, 38.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					if (r->update_available)
					{
						int is_beta = (_stricmp(app->cfg.mantlecs_channel, "beta") == 0);
						fs_downloads_queue_edition(&app->downloads, FS_ED_MANTLECS, is_beta);
						fs_toggle_drawer(app, 1);
						fs_show_toast(app, "Queued Mantle CS update in Downloads.");
					}
					else if (r->is_linked)
					{
						fs_edition_unlink(FS_ED_MANTLECS, &app->cfg);
						fs_config_save(&app->cfg, app->toml_path);
						fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
						fs_show_toast(app, "Unlinked custom Mantle CS path.");
					}
					else
					{
						char picked[600];
						if (fs_pick_file_dialog("Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0",
							"Link Existing Mantle.CS.exe", picked, sizeof(picked)))
						{
							if (fs_edition_link_existing(FS_ED_MANTLECS, picked, &app->cfg))
							{
								fs_config_save(&app->cfg, app->toml_path);
								fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
								fs_rebuild_visible_list(app);
								fs_show_toast(app, "Linked existing Mantle CS executable.");
							}
						}
					}
					return;
				}
			}
			else if (is_unified_halo)
			{
				struct fs_build_option opts[3];
				int opt_cnt = 0, active_opt = 0, k;
				SDL_FRect rc_main, rc_dd, rc_pop, rc_opts[3];
				int is_h3_odst = (row_ed_idx == FS_ED_FABERH3 || row_ed_idx == FS_ED_FABERODST);

				opt_cnt = get_game_build_options(app, row_ed_idx, opts, &active_opt);
				compute_unified_play_split(det_x, btn_y, s, opt_cnt, &rc_main, &rc_dd, &rc_pop, rc_opts);

				if (app->play_build_menu_open && app->play_build_menu_ed == row_ed_idx)
				{
					for (k = 0; k < opt_cnt; k++)
					{
						if (fs_pt_in(mx, my, rc_opts[k].x, rc_opts[k].y, rc_opts[k].w, rc_opts[k].h))
						{
							app->play_build_menu_open = 0;
							fs_audio_play(&app->audio, FS_SFX_CLICK);
							if (opts[k].is_wip)
							{
								char msg[128];
								snprintf(msg, sizeof(msg), "%s is Work In Progress and not available yet.", opts[k].label);
								fs_show_toast(app, msg);
								return;
							}
							if (row_ed_idx == FS_ED_FABERCE)
							{
								snprintf(app->cfg.ce_play_variant, sizeof(app->cfg.ce_play_variant), "%s", opts[k].variant_val);
							}
							else if (row_ed_idx == FS_ED_FABERH2)
							{
								snprintf(app->cfg.h2_play_variant, sizeof(app->cfg.h2_play_variant), "%s", opts[k].variant_val);
							}
							else if (row_ed_idx == FS_ED_FABERH3)
							{
								snprintf(app->cfg.h3_play_variant, sizeof(app->cfg.h3_play_variant), "%s", opts[k].variant_val);
								app->cfg.h3_clean_beta = opts[k].is_clean_beta ? 1 : 0;
							}
							else if (row_ed_idx == FS_ED_FABERODST)
							{
								snprintf(app->cfg.odst_play_variant, sizeof(app->cfg.odst_play_variant), "%s", opts[k].variant_val);
								app->cfg.odst_clean_beta = opts[k].is_clean_beta ? 1 : 0;
							}
							else if (row_ed_idx == FS_ED_FABERHR)
							{
								snprintf(app->cfg.hr_play_variant, sizeof(app->cfg.hr_play_variant), "%s", opts[k].variant_val);
							}
							fs_config_save(&app->cfg, app->toml_path);
							fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
							{
								char msg[128];
								snprintf(msg, sizeof(msg), "Switched build to %s.", opts[k].label);
								fs_show_toast(app, msg);
							}
							return;
						}
					}
					if (fs_pt_in(mx, my, rc_dd.x, rc_dd.y, rc_dd.w, rc_dd.h))
					{
						app->play_build_menu_open = 0;
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						return;
					}
					if (fs_pt_in(mx, my, rc_pop.x, rc_pop.y, rc_pop.w, rc_pop.h))
						return;
					app->play_build_menu_open = 0;
				}

				if (fs_pt_in(mx, my, rc_dd.x, rc_dd.y, rc_dd.w, rc_dd.h))
				{
					app->play_build_menu_open = 1;
					app->play_build_menu_ed = row_ed_idx;
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					return;
				}
				if (fs_pt_in(mx, my, rc_main.x, rc_main.y, rc_main.w, rc_main.h))
				{
					app->play_build_menu_open = 0;
					fs_audio_play(&app->audio, FS_SFX_LAUNCH);
					launch_edition_by_id(app, resolve_play_card_ed_idx(app, row_ed_idx));
					return;
				}

				if (is_h3_odst)
				{
					float var_y = btn_y - floorf(36.0f * s);
					char *rv_dst = (row_ed_idx == FS_ED_FABERH3) ? app->cfg.h3_x360_res : app->cfg.odst_x360_res;
					int x360_on = (active_opt == 1);
					if (x360_on && fs_pt_in(mx, my, det_x + 20.0f * s, var_y, 148.0f * s, 28.0f * s))
					{
						snprintf(rv_dst, 16, "640p");
						fs_config_save(&app->cfg, app->toml_path);
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						fs_show_toast(app, "Xbox 360 resolution: 640p Pure (1152x640).");
						return;
					}
					if (x360_on && fs_pt_in(mx, my, det_x + 174.0f * s, var_y, 128.0f * s, 28.0f * s))
					{
						snprintf(rv_dst, 16, "hd");
						fs_config_save(&app->cfg, app->toml_path);
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						fs_show_toast(app, "Xbox 360 resolution: HD 360 (Native).");
						return;
					}
					if (active_opt == 0 && fs_pt_in(mx, my, det_x + 20.0f * s, var_y, 174.0f * s, 28.0f * s))
					{
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						app->active_drawer = 2;
						app->drawer_anim_ms = fs_now_ms();
						fs_setup_start_import_job(&app->setup, FS_JOB_H3_ODST_DLC, app->suite_root, &app->cfg);
						return;
					}
				}

				if (row_ed_idx >= FS_ED_FABERH2 && row_ed_idx <= FS_ED_FABERHR)
				{
					float avail_w = det_w - 224.0f * s - 14.0f * s;
					float gap = 6.0f * s;
					float bw = (avail_w - gap * 2.0f) / 3.0f;
					float bx0 = det_x + 224.0f * s;
					float bx1 = bx0 + bw + gap;
					float bx2 = bx1 + bw + gap;
					if (fs_pt_in(mx, my, bx0, btn_y - 2.0f * s, bw, 42.0f * s))
					{
						int jk = ng_import_job_kind(row_ed_idx);
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						if (jk != FS_JOB_NONE)
						{
							app->active_drawer = 2;
							app->drawer_anim_ms = fs_now_ms();
							fs_setup_start_import_job(&app->setup, jk, app->suite_root, &app->cfg);
						}
						return;
					}
					if (fs_pt_in(mx, my, bx1, btn_y - 2.0f * s, bw, 42.0f * s))
					{
						char picked[600];
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						if (fs_pick_folder_dialog("Select Halo: MCC Install Root or halo2\\h2_maps_win64_dx11 Folder", picked, sizeof(picked)))
						{
							char toast[320];
							snprintf(app->cfg.mcc_root_override, sizeof(app->cfg.mcc_root_override), "%s", picked);
							fs_config_save(&app->cfg, app->toml_path);
							fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
							fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
							snprintf(toast, sizeof(toast), "MCC path linked: %s (H2: %s)",
								picked, app->setup.h2_mcc_ready ? "READY" : "NOT FOUND");
							fs_show_toast(app, toast);
						}
						return;
					}
					if (fs_pt_in(mx, my, bx2, btn_y - 2.0f * s, bw, 42.0f * s))
					{
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						app->setup.view_mode = 1;
						fs_toggle_drawer(app, 2);
						fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
						return;
					}
				}
				else
				{
					float bx1 = det_x + 224.0f * s;
					float bx2 = bx1 + 162.0f * s;
					if (fs_pt_in(mx, my, bx1, btn_y - 2.0f * s, 152.0f * s, 42.0f * s))
					{
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						if (r->update_available)
						{
							fs_downloads_queue_edition(&app->downloads, ed_idx, 0);
							fs_toggle_drawer(app, 1);
						}
						else
						{
							fs_toggle_drawer(app, 2);
							fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
						}
						return;
					}
					if (bx2 + 136.0f * s <= det_x + det_w - 14.0f * s &&
						fs_pt_in(mx, my, bx2, btn_y - 2.0f * s, 136.0f * s, 42.0f * s))
					{
						app->workshop_subtab = 0;
						fs_switch_hub_panel(app, FS_PANEL_WORKSHOP);
						return;
					}
				}
			}
			else
			{
				float pri_w = (det_w >= 588.0f * s) ? (206.0f * s) : (180.0f * s);
				float sec_w = (det_w >= 588.0f * s) ? (174.0f * s) : (158.0f * s);
				float mod_w = (det_w >= 588.0f * s) ? (148.0f * s) : (136.0f * s);
				float bx0 = det_x + 20.0f * s;
				float bx1 = bx0 + pri_w + 10.0f * s;
				float bx2 = bx1 + sec_w + 10.0f * s;
				int show_mod = (bx2 + mod_w <= det_x + det_w - 14.0f * s);

				if (show_mod && fs_pt_in(mx, my, bx2, btn_y - 2.0f * s, mod_w, 42.0f * s))
				{
					app->workshop_subtab = 0;
					fs_switch_hub_panel(app, FS_PANEL_WORKSHOP);
					return;
				}
				if (fs_pt_in(mx, my, bx0, btn_y - 2.0f * s, pri_w, 42.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_LAUNCH);
					launch_edition_by_id(app, ed_idx);
					return;
				}
				if (fs_pt_in(mx, my, bx1, btn_y - 2.0f * s, sec_w, 42.0f * s))
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					if (!r->exe_present && ed->github_repo)
					{
						char picked[600], dlg_title[128];
						snprintf(dlg_title, sizeof(dlg_title), "Link Existing %s Executable", ed->title);
						if (fs_pick_file_dialog("Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0",
							dlg_title, picked, sizeof(picked)))
						{
							if (fs_edition_link_existing(ed_idx, picked, &app->cfg))
							{
								fs_config_save(&app->cfg, app->toml_path);
								fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
								fs_rebuild_visible_list(app);
								fs_show_toast(app, "Linked existing standalone install.");
							}
						}
					}
					else if (r->update_available && ed->github_repo)
					{
						fs_downloads_queue_edition(&app->downloads, ed_idx, 0);
						fs_toggle_drawer(app, 1);
						fs_show_toast(app, "Queued update in Downloads.");
					}
					else if (r->is_linked)
					{
						fs_edition_unlink(ed_idx, &app->cfg);
						fs_config_save(&app->cfg, app->toml_path);
						fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
						fs_show_toast(app, "Unlinked standalone executable.");
					}
					else
					{
						fs_toggle_drawer(app, 2);
						fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
					}
					return;
				}
			}
		}
		else if (app->selected_list_idx >= 0 && app->selected_list_idx < tot && rows[app->selected_list_idx].kind == 1)
		{
			int cg_i = rows[app->selected_list_idx].idx;
			float btn_y = stage_y + stage_h - floorf(54.0f * s);
			if (fs_pt_in(mx, my, det_x + 20.0f * s, btn_y, 220.0f * s, 38.0f * s))
			{
				fs_audio_play(&app->audio, FS_SFX_LAUNCH);
				launch_custom_game(app, cg_i);
				return;
			}
			if (fs_pt_in(mx, my, det_x + 250.0f * s, btn_y, 110.0f * s, 38.0f * s))
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				open_custom_game_modal(app, cg_i);
				return;
			}
			if (fs_pt_in(mx, my, det_x + 370.0f * s, btn_y, 110.0f * s, 38.0f * s))
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_custom_games_remove(&app->custom_games, cg_i);
				fs_custom_games_save(&app->custom_games);
				fs_rebuild_visible_list(app);
				fs_show_toast(app, "Removed custom shortcut.");
				return;
			}
		}
	}
	else if (app->hub_panel == FS_PANEL_LOBBIES)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		if (fs_social_v4_click_lobbies(&app->social_v4, &app->live, &app->packs, mx, my,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &act))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			handle_v4_action(app, &act);
		}
		if (app->social_v4.chat_focused || app->social_v4.lfg_modal_open || app->social_v4.host_modal_open)
			SDL_StartTextInput(app->window);
	}
	else if (app->hub_panel == FS_PANEL_WORKSHOP)
	{
		float s = M.s;
		float rail_w = floorf(176.0f * s), gap_w = floorf(10.0f * s);
		float body_x = M.hub_content.x + rail_w + gap_w;
		float body_w = M.hub_content.w - rail_w - gap_w;
		float body_y = M.hub_content.y;
		float body_h = M.hub_content.h;
		float btn_h = floorf(40.0f * s), btn_gap = floorf(8.0f * s);
		char toast_msg[192] = "";
		int wi;

		for (wi = 0; wi < 3; wi++)
		{
			float by = M.hub_content.y + 32.0f * s + (float)wi * (btn_h + btn_gap);
			if (fs_pt_in(mx, my, M.hub_content.x + 8.0f * s, by, rail_w - 16.0f * s, btn_h))
			{
				app->workshop_subtab = wi;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				if (wi == 1)
				{
					fs_fileshare_scan_local(&app->fileshare, &app->cfg);
					SDL_StopTextInput(app->window);
				}
				else if (wi == 2)
				{
					if (!app->theme_ws.catalog_loaded)
						fs_theme_workshop_refresh_async(&app->theme_ws, &app->live);
					app->theme_ws.tab = FS_TW_TAB_COMMUNITY;
					SDL_StartTextInput(app->window);
				}
				else
				{
					SDL_StartTextInput(app->window);
				}
				return;
			}
		}

		if (app->workshop_subtab == 0)
		{
			float strip_h = floorf(108.0f * s);
			float pk_h = body_h - strip_h - gap_w;
			if (fs_pt_in(mx, my, body_x, body_y + pk_h + gap_w, body_w, strip_h))
			{
				app->workshop_subtab = 1;
				fs_audio_play(&app->audio, FS_SFX_BLADE);
				fs_fileshare_scan_local(&app->fileshare, &app->cfg);
				return;
			}
			if (fs_pack_workshop_handle_click(&app->packs, &app->live, mx, my,
				body_x, body_y, body_w, pk_h, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, toast_msg);
			}
		}
		else if (app->workshop_subtab == 1)
		{
			if (fs_fileshare_click_gallery(&app->fileshare, &app->live, mx, my,
				body_x, body_y, body_w, body_h, toast_msg, sizeof(toast_msg)) && toast_msg[0])
			{
				fs_audio_play(&app->audio, FS_SFX_CLICK);
				fs_show_toast(app, toast_msg);
			}
		}
		else
		{
			static const int k_th_map[3] = { 2, 4, 3 };
			float th_sub_h = floorf(30.0f * s);
			float th_body_y = body_y + th_sub_h + floorf(8.0f * s);
			float th_body_h = body_h - th_sub_h - floorf(8.0f * s);
			int ti;
			for (ti = 0; ti < 3; ti++)
			{
				float tx = body_x + (float)ti * floorf(124.0f * s);
				if (fs_pt_in(mx, my, tx, body_y, floorf(116.0f * s), th_sub_h))
				{
					app->workshop_subtab = k_th_map[ti];
					fs_audio_play(&app->audio, FS_SFX_BLADE);
					if (app->workshop_subtab == 4)
					{
						fs_theme_studio_sync_from_active(&app->theme_studio, &app->ov_themes);
						SDL_StopTextInput(app->window);
					}
					else
					{
						if (!app->theme_ws.catalog_loaded)
							fs_theme_workshop_refresh_async(&app->theme_ws, &app->live);
						app->theme_ws.tab = (app->workshop_subtab == 3) ? FS_TW_TAB_SUBMIT : FS_TW_TAB_COMMUNITY;
						SDL_StartTextInput(app->window);
					}
					return;
				}
			}
			if (app->workshop_subtab == 2 || app->workshop_subtab == 3)
			{
				int cat_idx = -1;
				char folder_out[64] = "";
				int act = fs_theme_workshop_handle_click(&app->theme_ws, &app->ov_themes, &app->live, mx, my,
					body_x, th_body_y, body_w, th_body_h, &cat_idx, folder_out, sizeof(folder_out),
					toast_msg, sizeof(toast_msg));
				if (app->theme_ws.tab == FS_TW_TAB_SUBMIT)
					app->workshop_subtab = 3;
				else if (app->workshop_subtab == 3)
					app->workshop_subtab = 2;
				if (act == FS_TW_ACT_APPLY_THEME && folder_out[0])
				{
					if (fs_overlay_theme_select_by_folder(&app->ov_themes, folder_out))
					{
						if (app->overlay_mode)
							snprintf(app->cfg.overlay_theme, sizeof(app->cfg.overlay_theme), "%s", folder_out);
						else
							snprintf(app->cfg.hub_theme, sizeof(app->cfg.hub_theme), "%s", folder_out);
						fs_config_save(&app->cfg, app->toml_path);
						apply_active_hub_theme(app);
						fs_art_clear_text_cache(&app->art);
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						fs_show_toast(app, "Applied Theme!");
					}
				}
				else if (act == FS_TW_ACT_RESCAN_THEMES)
				{
					fs_overlay_theme_rescan(&app->ov_themes, app->overlay_mode ? app->cfg.overlay_theme : app->cfg.hub_theme);
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, "Rescanned Suite\\OverlayThemes.");
				}
				else if (act == FS_TW_ACT_QUEUE_INSTALL && cat_idx >= 0 && cat_idx < app->theme_ws.catalog_count)
				{
					const struct fs_remote_theme_entry *te = &app->theme_ws.catalog[cat_idx];
					if (fs_downloads_queue_theme(&app->downloads, te->theme_id, te->title, te->download_url, te->sha256))
					{
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						fs_show_toast(app, "Queued SHA-256 verified Theme install...");
					}
					else
					{
						fs_show_toast(app, "Cannot install theme: invalid ID, URL, or SHA-256.");
					}
				}
				else if (act == FS_TW_ACT_APPLY_FABERCE_THEME && folder_out[0])
				{
					char apply_msg[192] = "";
					fs_faberce_apply_ui_theme(app->suite_root, folder_out, apply_msg, sizeof(apply_msg));
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, apply_msg[0] ? apply_msg : "Applied FaberCE UI Theme!");
				}
				else if (act == FS_TW_ACT_QUEUE_FABERCE_INSTALL && cat_idx >= 0 && cat_idx < app->theme_ws.catalog_count)
				{
					const struct fs_remote_theme_entry *te = &app->theme_ws.catalog[cat_idx];
					if (fs_downloads_queue_faberce_theme(&app->downloads, te->theme_id, te->title, te->download_url, te->sha256))
					{
						fs_audio_play(&app->audio, FS_SFX_CLICK);
						fs_show_toast(app, "Queued FaberCE UI Theme (+ ui.map) install...");
					}
					else
					{
						fs_show_toast(app, "Cannot install FaberCE theme: invalid ID, URL, or SHA-256.");
					}
				}
				else if (toast_msg[0])
				{
					fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, toast_msg);
				}
			}
			else
			{
				int act = fs_theme_studio_handle_click(&app->theme_studio, &app->ov_themes, &app->cfg, app->toml_path,
					mx, my, body_x, th_body_y, body_w, th_body_h, toast_msg, sizeof(toast_msg));
				if (act != FS_TS_ACT_NONE)
					fs_audio_play(&app->audio, FS_SFX_CLICK);
				if (act == FS_TS_ACT_SAVED_APPLIED)
				{
					apply_active_hub_theme(app);
					fs_art_clear_text_cache(&app->art);
				}
				if (act == FS_TS_ACT_EXPORTED_ZIP)
				{
					snprintf(app->theme_ws.sub_theme_id, sizeof(app->theme_ws.sub_theme_id), "%s", app->theme_studio.export_folder);
					snprintf(app->theme_ws.sub_title, sizeof(app->theme_ws.sub_title), "%s", app->theme_studio.draft.name);
					snprintf(app->theme_ws.sub_version, sizeof(app->theme_ws.sub_version), "%s", app->theme_studio.draft.version);
					snprintf(app->theme_ws.sub_sha256, sizeof(app->theme_ws.sub_sha256), "%s", app->theme_studio.last_sha256);
					snprintf(app->theme_ws.sub_size_str, sizeof(app->theme_ws.sub_size_str), "%llu", (unsigned long long)app->theme_studio.last_zip_size);
				}
				if (toast_msg[0])
					fs_show_toast(app, toast_msg);
			}
		}
	}
	else if (app->hub_panel == FS_PANEL_FIRETEAM)
	{
		struct fs_v4_action act;
		memset(&act, 0, sizeof(act));
		if (fs_social_v4_click_fireteam_blade(&app->social_v4, &app->live, mx, my,
			M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &act))
		{
			fs_audio_play(&app->audio, FS_SFX_CLICK);
			handle_v4_action(app, &act);
		}
		if (app->social_v4.rail_chat_focused) SDL_StartTextInput(app->window);
	}
	else /* FS_PANEL_SPARTAN */
	{
		int ed_out = -1;
		char toast_msg[192] = "";
		int act;
		app->live_ui.overlay_active = 0;
		app->live_ui.hub_embed_mode = 1;
		act = fs_live_ui_handle_click(&app->live_ui, &app->live, &app->ov_themes, &app->packs, &app->cfg, app->toml_path, app->rt,
			mx, my, M.hub_content.x, M.hub_content.y, M.hub_content.w, M.hub_content.h, &ed_out, toast_msg, sizeof(toast_msg));
		if (act != FS_LIVE_ACT_NONE) fs_audio_play(&app->audio, FS_SFX_CLICK);
		if (act == FS_LIVE_ACT_OPEN_GUIDE) fs_guide_open_or_sync(app, 1);
		else if (act == FS_LIVE_ACT_OPEN_SETUP) fs_toggle_drawer(app, 2);
		else if (act == FS_LIVE_ACT_JOIN_FRIEND)
			fs_launch_join_target(app, app->live_ui.pending_join_game, app->live_ui.pending_join_addr);
		else if (act == FS_LIVE_ACT_THEME_CHANGED)
		{
			apply_active_hub_theme(app);
			fs_art_clear_text_cache(&app->art);
			if (toast_msg[0]) fs_show_toast(app, toast_msg);
		}
		else if (act == FS_LIVE_ACT_TOAST && toast_msg[0]) fs_show_toast(app, toast_msg);
	}
}


static const char *g_cli_api_base = NULL;

static void run_hub_init_stage(
	struct fs_app *app, int stage, int is_dump,
	int cli_welcome, int cli_onboarding, int cli_post_update,
	const char *cli_select_slug)
{
	switch (stage)
	{
	case 0:
		fs_cosmetics_init(&app->cosmetics, app->renderer, app->suite_root);
		fs_cosmetics_set_api_url(&app->cosmetics, app->cfg.api_base_url, is_dump ? 0 : 1);
		register_model3d_roots(app, 0);
		fs_overlay_theme_init(&app->ov_themes, app->renderer, app->suite_root);
		fs_overlay_theme_rescan(&app->ov_themes, app->cfg.hub_theme);
		fs_theme_studio_init(&app->theme_studio, &app->ov_themes);
		break;
	case 1:
		fs_custom_games_init(&app->custom_games, app->renderer, app->suite_root);
		fs_custom_games_load(&app->custom_games);
		fs_pack_workshop_init(&app->packs, app->suite_root, app->cfg.api_base_url);
		fs_theme_workshop_init(&app->theme_ws, app->suite_root, app->cfg.api_base_url, is_dump ? 1 : 0);
		apply_active_hub_theme(app);
		break;
	case 2:
		fs_editions_refresh_status(app->suite_root, &app->cfg, app->rt);
		fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
		fs_downloads_init(&app->downloads, app->suite_root, &app->cfg, app->rt);
		fs_fileshare_init(&app->fileshare, app->suite_root, app->cfg.api_base_url);
		fs_fileshare_scan_local(&app->fileshare, &app->cfg);
		break;
	case 3:
		fs_discord_init(&app->discord, is_dump ? 0 : app->cfg.discord_rpc);
		fs_social_v4_init(&app->social_v4, app->cfg.api_base_url, is_dump ? 1 : 0);
		app->social_v4.voice_ref = &app->voice;
		app->social_v4.cfg_ref = &app->cfg;
		snprintf(app->social_v4.toml_path, sizeof(app->social_v4.toml_path), "%s", app->toml_path);
		fs_loadouts_init(&app->loadouts, app->suite_root);
		fs_map_vault_init(&app->map_vault, app->suite_root);
		fs_map_vault_scan(&app->map_vault, app->suite_root, &app->cfg);
		if (is_dump && app->map_vault.count == 0)
			fs_map_vault_seed_preview(&app->map_vault);
		fs_rebuild_visible_list(app);
		if (cli_select_slug && cli_select_slug[0])
		{
			int want_ed = fs_editions_find_by_slug(cli_select_slug);
			struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
			int n, ri;
			n = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
			for (ri = 0; ri < n; ri++)
			{
				if (rows[ri].kind == 0 && rows[ri].idx == want_ed)
				{
					app->selected_list_idx = ri;
					break;
				}
			}
		}
		break;
	case 4:
		if (!is_dump || (g_cli_api_base && g_cli_api_base[0]))
		{
			int auto_idx;
			fs_welcome_init(&app->welcome, app->suite_root);
			fs_welcome_accounts_load(&app->welcome);
			fs_faberlive_init(&app->live, app->suite_root,
				(g_cli_api_base && g_cli_api_base[0]) ? g_cli_api_base : app->cfg.api_base_url);
			if (is_dump)
			{
				app->live.suppress_auto_heartbeat = 1;
				app->live.cosmetics.visor_enabled = app->cfg.show_custom_visors;
				app->live.cosmetics.armor_fx_enabled = app->cfg.show_armor_fx;
				app->live.cosmetics.weapon_skins_enabled = app->cfg.show_weapon_skins;
				app->live.cosmetics.armor_skins_enabled = app->cfg.show_armor_skins;
				fs_faberlive_hubs_sync_async(&app->live);
			}
			else
			{
				if (app->live.account_signed_in && app->live.session_token[0])
				{
					fs_welcome_upsert_from_live(&app->welcome, &app->live, -1);
					app->last_account_signed_in = 1;
				}
				auto_idx = fs_welcome_find_auto_signin(&app->welcome);
				if (cli_welcome)
				{
					app->screen = FS_SCREEN_WELCOME;
					SDL_StartTextInput(app->window);
				}
				else if (!app->live.account_signed_in && auto_idx >= 0)
				{
					const struct fs_saved_account *sa = &app->welcome.accounts[auto_idx];
					fs_faberlive_activate_saved_session(&app->live, sa->token, sa->user_id, sa->username,
						sa->profile_name, sa->primary_device_id, sa->linked_count, sa->this_pc_linked);
					app->last_account_signed_in = 1;
				}
				else if (!app->live.account_signed_in && !app->overlay_mode)
				{
					app->screen = FS_SCREEN_WELCOME;
					SDL_StartTextInput(app->window);
				}
				fs_pack_workshop_refresh_async(&app->packs, &app->live);
				app->live.cosmetics.visor_enabled = app->cfg.show_custom_visors;
				app->live.cosmetics.armor_fx_enabled = app->cfg.show_armor_fx;
				app->live.cosmetics.weapon_skins_enabled = app->cfg.show_weapon_skins;
				app->live.cosmetics.armor_skins_enabled = app->cfg.show_armor_skins;
				fs_downloads_check_installed_async(&app->downloads, app->rt, (_stricmp(app->cfg.mantlecs_channel, "beta") == 0));
				fs_onboarding_init(&app->onboarding, app->live.gamertag);
				if (app->screen != FS_SCREEN_WELCOME && fs_onboarding_should_auto_open(&app->cfg, app->rt))
				{
					app->onboarding.open = 1;
					run_onboarding_autodetect(app);
				}
				if (cli_post_update)
					fs_show_toast(app, "Updated to FaberOnline v" FABERONLINE_VERSION_STRING "!");
				fs_discord_set_activity(&app->discord, "In FaberOnline Hub", fs_hub_panel_get(app->hub_panel)->title, 1, 4);
			}
		}
		else
		{
			fs_welcome_init(&app->welcome, app->suite_root);
			fs_faberlive_cosmetics_set_defaults(&app->live.cosmetics);
			fs_faberlive_hubs_load_local(app->suite_root, &app->live.hubs);
			snprintf(app->live.suite_root, sizeof(app->live.suite_root), "%s", app->suite_root);
			snprintf(app->live.player_id, sizeof(app->live.player_id), "0123456789ABCDEF");
			snprintf(app->live.friend_code, sizeof(app->live.friend_code), "FBR-CDEF");
			snprintf(app->live.gamertag, sizeof(app->live.gamertag), "Spartan-CDEF");
			snprintf(app->live.game_detail, sizeof(app->live.game_detail), "In FaberOnline Hub");
			snprintf(app->live.status_banner, sizeof(app->live.status_banner), "FaberLive preview (offline)");
			snprintf(app->live.ed25519_pubkey, sizeof(app->live.ed25519_pubkey), "ed25519:offline_preview");
			app->live.stats.mcc_tour = 1;
			app->live.stats.mcc_rank = 1;
			snprintf(app->live.stats.games[0].game_id, sizeof(app->live.stats.games[0].game_id), "faberce");
			snprintf(app->live.stats.games[1].game_id, sizeof(app->live.stats.games[1].game_id), "openforge");
			snprintf(app->live.stats.games[2].game_id, sizeof(app->live.stats.games[2].game_id), "spv3");
			snprintf(app->live.stats.games[3].game_id, sizeof(app->live.stats.games[3].game_id), "stubbs");
			fs_social_v4_seed_preview(&app->social_v4);
			fs_onboarding_init(&app->onboarding, app->live.gamertag);
			if (cli_welcome)
			{
				fs_welcome_seed_preview(&app->welcome);
				app->screen = FS_SCREEN_WELCOME;
			}
			if (cli_onboarding)
			{
				app->onboarding.open = 1;
				run_onboarding_autodetect(app);
			}
		}
		break;
	default:
		break;
	}
}

int main(int argc, char **argv)
{
	struct fs_app *app;
	const char *dump_path = NULL;
	const char *cli_dump_view = NULL;
	const char *cli_dump_theme = NULL;
	int cli_dump_live_menu = 0;
	int cli_dump_game = -1;
	int cli_legacy_ui = 0;
	const char *preview_overlay_slug = NULL;
	const char *cli_ov_theme = NULL;
	const char *cli_select_slug = NULL;
	const char *cli_attach_game = NULL;
	const char *cli_api_base = NULL;
	int cli_armor_game = -1;
	unsigned long cli_attach_pid = 0;
	int cli_attach_open = 0, cli_sync_runtime = 0;
	int cli_panel = 0, cli_show_all = 0, cli_open_social = 0, cli_live_tab = 0, cli_live_subtab = 0, cli_np_pack = -1, cli_np_page = -1;
	int cli_em_filter = -1, cli_season_cat = -1, cli_chal_filter = -1, cli_ov_subtab = -1, cli_hub_guide = 0, cli_preview_elite = 0;
	int cli_mx = -1, cli_my = -1;
	int cli_workshop_subtab = 0, cli_play_subtab = 0, cli_drawer = 0, cli_onboarding = 0, cli_no_fireteam = 0, cli_post_update = 0, cli_preview_palette = 0, cli_preview_invite = 0, cli_preview_gamepad = 0, cli_welcome = 0, cli_skip_intro = 0, cli_preview_play_menu = 0;
	int cli_preview_talking = 0, cli_preview_messages = 0, cli_preview_recent = 0, cli_preview_bloop = 0, cli_setup_view = -1, cli_big_picture = 0;
	float cli_preview_intro = -1.0f;
	int init_w = 1280, init_h = 720;
	int i, running = 1;
	SDL_Event ev;

#ifdef _WIN32
	/* Ensure native PerMonitorV2 DPI scaling even if system policy ignores manifest */
	{
		HMODULE u32 = GetModuleHandleA("user32.dll");
		if (u32)
		{
			typedef BOOL (WINAPI *pfn_spdap)(HANDLE);
			typedef BOOL (WINAPI *pfn_spda)(void);
			pfn_spdap spdac = (pfn_spdap)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
			if (!spdac || !spdac((HANDLE)(intptr_t)-4))
			{
				pfn_spda spda = (pfn_spda)GetProcAddress(u32, "SetProcessDPIAware");
				if (spda) spda();
			}
		}
	}
#endif

	for (i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--apply-update") == 0 && i + 3 < argc)
		{
			unsigned long wait_pid = (unsigned long)strtoul(argv[++i], NULL, 10);
			const char *payload_dir = argv[++i];
			const char *suite_root = argv[++i];
			int relaunch = 1, k;
			char uerr[256] = "";
			for (k = 1; k < argc; k++)
			{
				if (strcmp(argv[k], "--no-relaunch") == 0)
					relaunch = 0;
			}
			return fs_updater_apply_staged_update(wait_pid, payload_dir, suite_root, relaunch, uerr, sizeof(uerr)) ? 0 : 1;
		}
		else if (strcmp(argv[i], "--test-theme-zip") == 0 && i + 2 < argc)
		{
			static const char *const k_theme_exts[] = { ".toml", ".png", ".ttf", ".otf", ".txt", ".md", NULL };
			const char *zpath = argv[++i];
			const char *zdest = argv[++i];
			char zerr[192] = "";
			int ok = fs_zip_extract_checked(
				zpath, zdest, "theme.toml", k_theme_exts,
				15ULL * 1024ULL * 1024ULL, NULL, NULL, NULL, zerr, sizeof(zerr));
			printf("%s%s%s\n", ok ? "THEME_ZIP_OK" : "THEME_ZIP_REJECTED: ", ok ? "" : zerr, "");
			return ok ? 0 : 1;
		}
		else if (strcmp(argv[i], "--test-theme-export") == 0 && i + 2 < argc)
		{
			const char *tdir = argv[++i];
			const char *outz = argv[++i];
			char sha[68] = "", eerr[192] = "";
			uint64_t zsz = 0ULL;
			int ok = fs_overlay_theme_export_zip(tdir, outz, sha, sizeof(sha), &zsz, eerr, sizeof(eerr));
			if (ok)
				printf("THEME_EXPORT_OK %llu %s\n", (unsigned long long)zsz, sha);
			else
				printf("THEME_EXPORT_ERR: %s\n", eerr);
			return ok ? 0 : 1;
		}
		else if (strcmp(argv[i], "--test-map-vault") == 0 && i + 1 < argc)
		{
			struct fs_map_vault_state *mv = (struct fs_map_vault_state *)calloc(1, sizeof(*mv));
			const char *mdir = argv[++i];
			int mi;
			if (!mv) return 1;
			fs_map_vault_init(mv, ".");
			fs_map_vault_scan_dir(mv, mdir, "test_maps");
			printf("MAP_VAULT_OK %d\n", mv->count);
			for (mi = 0; mi < mv->count; mi++)
			{
				printf("%s|%s|%u|%d\n", mv->items[mi].file_name, mv->items[mi].scenario_name,
					mv->items[mi].version, mv->items[mi].scenario_type);
			}
			free(mv);
			return 0;
		}
	}

	for (i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--dump-frame") == 0 && i + 1 < argc) dump_path = argv[++i];
		else if (strcmp(argv[i], "--dump-view") == 0 && i + 1 < argc) cli_dump_view = argv[++i];
		else if (strcmp(argv[i], "--dump-theme") == 0 && i + 1 < argc) cli_dump_theme = argv[++i];
		else if (strcmp(argv[i], "--dump-live-menu") == 0) cli_dump_live_menu = 1;
		else if (strcmp(argv[i], "--dump-game") == 0 && i + 1 < argc) cli_dump_game = atoi(argv[++i]);
		else if (strcmp(argv[i], "--legacy-ui") == 0) cli_legacy_ui = 1;
		else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc)
		{
			int sw = 0, sh = 0;
			if (sscanf(argv[++i], "%dx%d", &sw, &sh) == 2)
			{
				if (sw < 380) sw = 380; if (sw > 3840) sw = 3840;
				if (sh < 500) sh = 500; if (sh > 2160) sh = 2160;
				init_w = sw;
				init_h = sh;
			}
		}
		else if (strcmp(argv[i], "--panel") == 0 && i + 1 < argc)
		{
			cli_panel = atoi(argv[++i]);
			if (cli_panel < 0) cli_panel = 0;
			if (cli_panel >= FS_HUB_PANEL_COUNT) cli_panel = FS_HUB_PANEL_COUNT - 1;
		}
		else if (strcmp(argv[i], "--overlay-theme") == 0 && i + 1 < argc) cli_ov_theme = argv[++i];
		else if (strcmp(argv[i], "--show-all") == 0) cli_show_all = 1;
		else if (strcmp(argv[i], "--open-social") == 0) cli_open_social = 1;
		else if (strcmp(argv[i], "--live-tab") == 0 && i + 1 < argc)
		{
			cli_open_social = 1;
			cli_live_tab = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--live-subtab") == 0 && i + 1 < argc)
		{
			cli_live_subtab = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--np-pack") == 0 && i + 1 < argc)
		{
			cli_np_pack = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--np-page") == 0 && i + 1 < argc)
		{
			cli_np_page = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--emblem-filter") == 0 && i + 1 < argc)
		{
			cli_em_filter = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--season-cat") == 0 && i + 1 < argc)
		{
			cli_season_cat = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--chal-filter") == 0 && i + 1 < argc)
		{
			cli_chal_filter = atoi(argv[++i]);
		}
		else if (strcmp(argv[i], "--api-base") == 0 && i + 1 < argc)
		{
			cli_api_base = argv[++i];
		}
		else if (strcmp(argv[i], "--armor-game") == 0 && i + 1 < argc)
		{
			cli_armor_game = atoi(argv[++i]);
			if (cli_armor_game < 0) cli_armor_game = 0;
			if (cli_armor_game >= FS_HUB_GAME_COUNT) cli_armor_game = FS_HUB_GAME_COUNT - 1;
		}
		else if (strcmp(argv[i], "--select-slug") == 0 && i + 1 < argc)
		{
			cli_select_slug = argv[++i];
		}
		else if (strcmp(argv[i], "--launch") == 0 && i + 1 < argc)
		{
			cli_select_slug = argv[++i];
			cli_panel = FS_PANEL_PLAY;
		}
		else if (strcmp(argv[i], "--workshop-subtab") == 0 && i + 1 < argc)
		{
			cli_workshop_subtab = atoi(argv[++i]);
			if (cli_workshop_subtab < 0) cli_workshop_subtab = 0;
			if (cli_workshop_subtab > 4) cli_workshop_subtab = 4;
		}
		else if (strcmp(argv[i], "--play-subtab") == 0 && i + 1 < argc)
		{
			cli_play_subtab = atoi(argv[++i]);
			if (cli_play_subtab < 0) cli_play_subtab = 0;
			if (cli_play_subtab > 2) cli_play_subtab = 2;
		}
		else if (strcmp(argv[i], "--preview-palette") == 0) cli_preview_palette = 1;
		else if (strcmp(argv[i], "--preview-play-menu") == 0) cli_preview_play_menu = 1;
		else if (strcmp(argv[i], "--preview-invite") == 0) cli_preview_invite = 1;
		else if (strcmp(argv[i], "--preview-gamepad") == 0) cli_preview_gamepad = 1;
		else if (strcmp(argv[i], "--preview-talking") == 0) cli_preview_talking = 1;
		else if (strcmp(argv[i], "--preview-messages") == 0) cli_preview_messages = 1;
		else if (strcmp(argv[i], "--preview-recent") == 0) cli_preview_recent = 1;
		else if (strcmp(argv[i], "--preview-bloop") == 0) cli_preview_bloop = 1;
		else if (strcmp(argv[i], "--big-picture") == 0) cli_big_picture = 1;
		else if (strcmp(argv[i], "--drawer") == 0 && i + 1 < argc) cli_drawer = atoi(argv[++i]);
		else if (strcmp(argv[i], "--setup-view") == 0 && i + 1 < argc) cli_setup_view = atoi(argv[++i]);
		else if (strcmp(argv[i], "--preview-drawer") == 0 && i + 1 < argc)
		{
			const char *dn = argv[++i];
			if (_stricmp(dn, "downloads") == 0) cli_drawer = 1;
			else if (_stricmp(dn, "settings") == 0) cli_drawer = 2;
		}
		else if (strcmp(argv[i], "--preview-onboarding") == 0) cli_onboarding = 1;
		else if (strcmp(argv[i], "--welcome") == 0) cli_welcome = 1;
		else if (strcmp(argv[i], "--skip-intro") == 0) cli_skip_intro = 1;
		else if (strcmp(argv[i], "--preview-intro") == 0 && i + 1 < argc) cli_preview_intro = (float)atof(argv[++i]);
		else if (strcmp(argv[i], "--no-fireteam") == 0) cli_no_fireteam = 1;
		else if (strcmp(argv[i], "--post-update") == 0) cli_post_update = 1;
	}
	/* Re-scan optional preview flags cleanly */
	{
		int preview_g = 0, preview_sp = 0;
		for (i = 1; i < argc; i++)
		{
			if (strcmp(argv[i], "--preview-guide") == 0) preview_g = 1;
			else if (strcmp(argv[i], "--preview-setup-progress") == 0) preview_sp = 1;
			else if (strcmp(argv[i], "--preview-overlay") == 0 && i + 1 < argc) preview_overlay_slug = argv[++i];
			else if (strcmp(argv[i], "--preview-overlay-subtab") == 0 && i + 1 < argc) cli_ov_subtab = atoi(argv[++i]);
			else if (strcmp(argv[i], "--preview-hub-guide") == 0) cli_hub_guide = 1;
			else if (strcmp(argv[i], "--preview-elite") == 0) cli_preview_elite = 1;
			else if (strcmp(argv[i], "--preview-mouse") == 0 && i + 1 < argc)
			{
				int pmx = -1, pmy = -1;
				if (sscanf(argv[++i], "%dx%d", &pmx, &pmy) == 2) { cli_mx = pmx; cli_my = pmy; }
			}
			else if (strcmp(argv[i], "--sync-runtime") == 0) cli_sync_runtime = 1;
			else if (strcmp(argv[i], "--attach-overlay-pid") == 0 && i + 1 < argc)
				cli_attach_pid = strtoul(argv[++i], NULL, 10);
			else if (strcmp(argv[i], "--attach-game") == 0 && i + 1 < argc)
				cli_attach_game = argv[++i];
			else if (strcmp(argv[i], "--attach-open") == 0) cli_attach_open = 1;
		}
		if (cli_sync_runtime)
		{
			char sr[600] = "";
			resolve_suite_root(sr, sizeof(sr));
			sync_lite_dll_to_localappdata(sr);
			return 0;
		}
#ifdef _WIN32
		if (cli_attach_pid != 0)
		{
			char mname[96], evn[96];
			HANDLE hm;
			snprintf(mname, sizeof(mname), "Local\\FaberOnline_AttachMutex_%lu", cli_attach_pid);
			hm = CreateMutexA(NULL, FALSE, mname);
			if (hm && GetLastError() == ERROR_ALREADY_EXISTS)
			{
				if (cli_attach_open)
				{
					HANDLE hev;
					snprintf(evn, sizeof(evn), "Local\\FaberOnline_AttachToggle_%lu", cli_attach_pid);
					hev = OpenEventA(EVENT_MODIFY_STATE, FALSE, evn);
					if (hev) { SetEvent(hev); CloseHandle(hev); }
				}
				CloseHandle(hm);
				return 0;
			}
			SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
			if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO))
			{
				if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
				{
					if (hm) CloseHandle(hm);
					return 1;
				}
			}
			app = (struct fs_app *)calloc(1, sizeof(*app));
			if (!app) { if (hm) CloseHandle(hm); SDL_Quit(); return 1; }
			app->attach_mutex = hm;
			snprintf(evn, sizeof(evn), "Local\\FaberOnline_AttachToggle_%lu", cli_attach_pid);
			app->ev_attach_toggle = CreateEventA(NULL, FALSE, FALSE, evn);
			snprintf(evn, sizeof(evn), "Local\\FaberOnline_AttachGuide_%lu", cli_attach_pid);
			app->ev_attach_guide = CreateEventA(NULL, FALSE, FALSE, evn);
		}
		else
#endif
		{
			SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
			if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO))
			{
				if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
					return 1;
			}

			app = (struct fs_app *)calloc(1, sizeof(*app));
			if (!app) { SDL_Quit(); return 1; }
		}
		fs_setup_init(&app->setup);
		app->preview_guide = preview_g;
		app->preview_setup_progress = preview_sp;
		app->preview_overlay_ed = -1;
		app->overlay_ed_idx = -1;
		app->live_ui.overlay_ed_idx = -1;
		app->hub_panel = cli_panel;
		app->workshop_subtab = cli_workshop_subtab;
		app->play_subtab = 0;
		(void)cli_play_subtab;
		app->preview_palette = cli_preview_palette;
		app->preview_invite = cli_preview_invite;
		app->preview_gamepad = cli_preview_gamepad;
		app->gamepad_active = cli_preview_gamepad;
		app->active_drawer = cli_drawer;
		app->no_fireteam_flag = cli_no_fireteam;
		app->dump_headless = dump_path ? 1 : 0;
		app->blade_anim_t = 1.0f;
		app->drawer_anim_t = cli_drawer ? 1.0f : 0.0f;
		app->rail_anim_t = cli_no_fireteam ? 0.0f : 1.0f;
		app->last_cos_np = -1;
#ifdef _WIN32
		app->overlay_host_pid = (unsigned long)GetCurrentProcessId();
		{
			char ev_name[96];
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_OverlayToggle_%lu", app->overlay_host_pid);
			app->ev_overlay_toggle = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_OverlayGuide_%lu", app->overlay_host_pid);
			app->ev_overlay_guide = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_OverlayServiceRecord_%lu", app->overlay_host_pid);
			app->ev_overlay_service_record = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberOnline_OverlayEmblem_%lu", app->overlay_host_pid);
			app->ev_overlay_emblem = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberSuite_OverlayToggle_%lu", app->overlay_host_pid);
			app->ev_legacy_toggle = CreateEventA(NULL, FALSE, FALSE, ev_name);
			snprintf(ev_name, sizeof(ev_name), "Local\\FaberSuite_OverlayGuide_%lu", app->overlay_host_pid);
			app->ev_legacy_guide = CreateEventA(NULL, FALSE, FALSE, ev_name);
		}
#endif
		refresh_open_gamepads(app);
		if (preview_sp)
		{
			app->active_drawer = 2;
			app->drawer_anim_t = 1.0f;
			app->setup.preview_progress = 1;
		}
	}
	app->win_w = init_w;
	app->win_h = init_h;

	resolve_suite_root(app->suite_root, sizeof(app->suite_root));
	g_cli_api_base = cli_api_base;
	if (!dump_path)
	{
		char mig_msg[192] = "";
		if (cli_post_update)
			fs_post_update_cleanup(app->suite_root);
		fs_migrator_run_hub_root(app->suite_root, mig_msg, sizeof(mig_msg));
		sync_lite_dll_to_localappdata(app->suite_root);
	}
	snprintf(app->toml_path, sizeof(app->toml_path), "%s\\Suite\\FaberOnline.toml", app->suite_root);
	fs_config_set_defaults(&app->cfg);
	if (!fs_config_load(&app->cfg, app->toml_path))
	{
		char leg_toml[600];
		snprintf(leg_toml, sizeof(leg_toml), "%s\\Suite\\fabersuite.toml", app->suite_root);
		if (!fs_config_load(&app->cfg, leg_toml))
		{
			snprintf(leg_toml, sizeof(leg_toml), "%s\\fabersuite.toml", app->suite_root);
			fs_config_load(&app->cfg, leg_toml);
		}
		if (!dump_path)
			fs_config_save(&app->cfg, app->toml_path);
	}
	if (cli_no_fireteam) app->cfg.fireteam_rail_open = 0;
	if (!app->cfg.fireteam_rail_open) app->rail_anim_t = 0.0f;
#ifdef _WIN32
	{
		char sf_path[600];
		const char *sf_cfg = (app->cfg.shared_forge_dir[0]) ? app->cfg.shared_forge_dir : "Suite\\SharedForge";
		if ((sf_cfg[0] && sf_cfg[1] == ':') || sf_cfg[0] == '\\' || sf_cfg[0] == '/')
			snprintf(sf_path, sizeof(sf_path), "%s", sf_cfg);
		else
			snprintf(sf_path, sizeof(sf_path), "%s\\%s", app->suite_root, sf_cfg);
		_putenv_s("HALO_FORGE_SHARED_ROOT", sf_path);
	}
#endif
	fs_credits_init(&app->credits);
	fs_bug_report_init(&app->bug_report);
	fs_live_ui_init(&app->live_ui);

	if (cli_ov_theme && cli_ov_theme[0])
	{
		snprintf(app->cfg.hub_theme, sizeof(app->cfg.hub_theme), "%s", cli_ov_theme);
		snprintf(app->cfg.overlay_theme, sizeof(app->cfg.overlay_theme), "%s", cli_ov_theme);
	}
	if (cli_hub_guide)
		app->hub_guide_open = 1;
	if (cli_open_social)
	{
		app->hub_panel = FS_PANEL_SPARTAN;
		if (cli_live_tab >= 0 && cli_live_tab < FS_LIVE_TAB_COUNT)
			app->live_ui.active_tab = cli_live_tab;
		if (cli_live_subtab >= 0 && cli_live_subtab < 4)
			app->live_ui.custom_subtab = cli_live_subtab;
		if (cli_armor_game >= 0 && cli_armor_game < FS_HUB_GAME_COUNT)
			app->live_ui.armor_game_tab = cli_armor_game;
		if (cli_np_pack >= 0)
			app->live_ui.np_pack_tab = cli_np_pack;
		if (cli_np_page >= 0)
			app->live_ui.np_page = cli_np_page;
		if (cli_em_filter >= 0 && cli_em_filter < 4)
			app->live_ui.emblem_filter = cli_em_filter;
		if (cli_season_cat >= 0 && cli_season_cat < 7)
			app->live_ui.season_cat_tab = cli_season_cat;
	}
	if (cli_show_all)
	{
		app->cfg.show_openforge = 1;
		app->cfg.show_spv3 = 1;
		app->cfg.show_stubbs = 1;
		app->cfg.show_mantlecs = 1;
	}

	app->window = SDL_CreateWindow(
		"FaberOnline",
		app->win_w, app->win_h,
		((dump_path || cli_attach_pid != 0) ? SDL_WINDOW_HIDDEN : (SDL_WINDOW_RESIZABLE | SDL_WINDOW_MAXIMIZED)) | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!app->window) { free(app); SDL_Quit(); return 1; }

	app->renderer = SDL_CreateRenderer(app->window, NULL);
	if (!app->renderer) { SDL_DestroyWindow(app->window); free(app); SDL_Quit(); return 1; }

	{
		int pw = 0, ph = 0;
		if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
		{
			app->win_w = pw;
			app->win_h = ph;
		}
	}

	app->use_legacy_ui = cli_legacy_ui ? 1 : 0;
	app->v6_sr_modal_game = -1;
	app->v6_ach_modal_open = 0;
	app->v6_ach_filter = 0;
	app->v6_spartan_subtab = 0;
	app->v6_season_cat = 0;
	app->v6_community_subtab = 0;
	app->v6_leaderboard_scope = 0;
	app->v6_lobby_game_filter = 0;
	app->v6_liked_post_mask = 0;
	if (app->use_legacy_ui)
		fs_art_init(&app->art, app->renderer, app->suite_root);
	if (!app->use_legacy_ui)
	{
		char ui_dir[640];
		snprintf(ui_dir, sizeof(ui_dir), "%s\\Suite\\HubAssets\\ui", app->suite_root);
		if (!fs_plat_dir_exists(ui_dir))
			snprintf(ui_dir, sizeof(ui_dir), "%s\\port\\fabersuite\\ui", app->suite_root);
		if (fs_rml_init(app->window, app->renderer, ui_dir))
		{
			if (cli_dump_game >= 0 && cli_dump_game < FS_UI_MAX_GAMES)
				app->selected_list_idx = cli_dump_game;
			if (cli_dump_view || cli_dump_theme)
				fs_rml_set_dump_override(cli_dump_view, cli_dump_theme);
		}
	}
	fs_audio_init(&app->audio, dump_path ? 1 : 0);
	fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
	{
		char mroot_init[600];
		resolve_suite_rel_path(app->suite_root, app->cfg.maps_dir, "GAME MAPS", mroot_init, sizeof(mroot_init));
		fs_menu_scene_set_roots(mroot_init, app->suite_root,
			app->cfg.mcc_root_override[0] ? app->cfg.mcc_root_override : app->setup.mcc_root_path);
	}
	fs_voice_init(&app->voice, dump_path ? 1 : 0);
	fs_voice_apply_config(&app->voice, &app->cfg);
	app->live_ui.voice_ref = &app->voice;
	app->social_v4.voice_ref = &app->voice;
	app->social_v4.cfg_ref = &app->cfg;
	snprintf(app->social_v4.toml_path, sizeof(app->social_v4.toml_path), "%s", app->toml_path);
	app->setup.voice_ref = &app->voice;
	app->setup.audio_ref = &app->audio;
	app->setup.live_ref = &app->live;
	app->preview_talking = cli_preview_talking;
	app->preview_messages = cli_preview_messages;
	app->preview_recent = cli_preview_recent;
	app->preview_bloop = cli_preview_bloop;
	if (cli_preview_messages) { app->live_ui.preview_messages = 1; app->live_ui.friends_subtab = 1; }
	if (cli_preview_recent) { app->live_ui.preview_recent = 1; app->live_ui.friends_subtab = 2; }
	if (cli_big_picture || (!dump_path && app->cfg.big_picture_mode))
		fs_set_big_picture_mode(app, 1, 0);
	if (cli_setup_view >= 0 && cli_setup_view <= 2) app->setup.view_mode = cli_setup_view;

	for (i = 0; i < 5; i++)
		run_hub_init_stage(app, i, dump_path ? 1 : 0, cli_welcome, cli_onboarding, cli_post_update, cli_select_slug);
	app->init_stage_done = 5;

	if (cli_preview_intro >= 0.0f)
	{
		if (fs_intro_init_ex(&app->intro, app->renderer, app->suite_root, 0, 0.0f, cli_preview_intro))
			fs_intro_set_progress(&app->intro, 5, "READY", 1);
	}
	else if (!cli_skip_intro && !dump_path && cli_attach_pid == 0)
	{
		if (fs_intro_init_ex(&app->intro, app->renderer, app->suite_root,
			(app->audio.enabled && !app->audio.muted) ? 1 : 0, app->audio.volume, -1.0f))
			fs_intro_set_progress(&app->intro, 5, "READY", 1);
	}
	/* Re-attach runtime pointers after run_hub_init_stage (which runs fs_social_v4_init / memset). */
	app->live_ui.voice_ref = &app->voice;
	app->social_v4.voice_ref = &app->voice;
	app->social_v4.cfg_ref = &app->cfg;
	snprintf(app->social_v4.toml_path, sizeof(app->social_v4.toml_path), "%s", app->toml_path);
	app->setup.voice_ref = &app->voice;
	app->setup.audio_ref = &app->audio;
	app->setup.live_ref = &app->live;
	if (cli_chal_filter >= 0 && cli_chal_filter <= 1)
		app->social_v4.chal_filter_mode = cli_chal_filter;
	if (app->preview_invite)
	{
		app->live.invite_count = 1;
		app->live.invites[0].id = 9001L;
		snprintf(app->live.invites[0].from_id, sizeof(app->live.invites[0].from_id), "CHIEF117");
		snprintf(app->live.invites[0].from_name, sizeof(app->live.invites[0].from_name), "MasterChief117");
		snprintf(app->live.invites[0].game_id, sizeof(app->live.invites[0].game_id), "faberce");
		snprintf(app->live.invites[0].map_mode, sizeof(app->live.invites[0].map_mode), "Blood Gulch - CTF (8/16)");
		snprintf(app->live.invites[0].join_address, sizeof(app->live.invites[0].join_address), "127.0.0.1:2302");
		app->live.invites[0].dismissed = 0;
	}
	if (app->preview_palette)
	{
		fs_palette_open(&app->palette);
		fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
	}
	if (cli_preview_play_menu)
	{
		int want_ed = (cli_select_slug && cli_select_slug[0]) ? fs_editions_find_by_slug(cli_select_slug) : FS_ED_FABERCE;
		if (is_halo_unified_row(want_ed))
		{
			app->play_build_menu_open = 1;
			app->play_build_menu_ed = want_ed;
		}
	}
	if (app->preview_talking)
	{
		struct fs_voice_peer_desc vpeers[FS_VOICE_MAX_MEMBERS];
		int vpi, vcnt;
		app->voice.preview_talking = 1;
		fs_social_v4_seed_preview(&app->social_v4);
		vcnt = app->social_v4.party_member_count;
		if (vcnt > FS_VOICE_MAX_MEMBERS) vcnt = FS_VOICE_MAX_MEMBERS;
		memset(vpeers, 0, sizeof(vpeers));
		for (vpi = 0; vpi < vcnt; vpi++)
		{
			snprintf(vpeers[vpi].player_id, sizeof(vpeers[vpi].player_id), "%s", app->social_v4.party_members[vpi].player_id);
			snprintf(vpeers[vpi].gamertag, sizeof(vpeers[vpi].gamertag), "%s", app->social_v4.party_members[vpi].gamertag);
		}
		fs_voice_sync_party(&app->voice, app->social_v4.party_id, "SELF", "SELF", "", vpeers, vcnt, &app->cfg, 0);
		fs_voice_tick(&app->voice);
	}
	if (app->preview_bloop)
	{
		struct fs_x360_toast bt;
		memset(&bt, 0, sizeof(bt));
		bt.kind = FS_X360_TOAST_GAME_INVITE;
		snprintf(bt.title, sizeof(bt.title), "GAME INVITE");
		snprintf(bt.subtitle, sizeof(bt.subtitle), "Chief_117 - Blood Gulch CTF (8/16)");
		snprintf(bt.join_game, sizeof(bt.join_game), "faberce");
		snprintf(bt.join_addr, sizeof(bt.join_addr), "127.0.0.1:2302");
		fs_x360_toast_push(app, &bt);
		app->x360_start_ms = fs_now_ms() - 600UL;
	}
	if (preview_overlay_slug && preview_overlay_slug[0])
	{
		int ped = fs_editions_find_by_slug(preview_overlay_slug);
		const struct fs_edition_desc *ed = ped >= 0 ? fs_editions_get(ped) : NULL;
		if (ed)
		{
			int untracked = (ed->bridge_mode == FS_BRIDGE_NONE) ? 1 : 0;
			app->preview_overlay_ed = ped;
			app->overlay_mode = 1;
			app->overlay_visible = 1;
			app->overlay_ed_idx = ped;
			app->screen = FS_SCREEN_LIVE;
			app->live_ui.overlay_active = 1;
			app->live_ui.overlay_ed_idx = ped;
			app->live_ui.overlay_is_external = untracked;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", ed->title);
			snprintf(app->live.game_detail, sizeof(app->live.game_detail), "%s", ed->title);
			snprintf(app->live.active_game, sizeof(app->live.active_game), "%s", ed->slug);
			app->live.is_external = untracked;
			if (cli_ov_subtab >= 0 && cli_ov_subtab < 6)
				fs_live_ui_guide_select_row(&app->live_ui, cli_ov_subtab, 0);
			if (cli_live_subtab >= 0 && cli_live_subtab < 4)
				app->live_ui.custom_subtab = cli_live_subtab;
			if (cli_preview_elite)
			{
				app->live.cosmetics.armor_species = 1;
				app->live.cosmetics.elite_preset = 2;
			}
			if (app->cfg.overlay_theme[0])
				fs_overlay_theme_select_by_folder(&app->ov_themes, app->cfg.overlay_theme);
		}
	}

	if (cli_attach_pid != 0)
	{
		int aed = (cli_attach_game && cli_attach_game[0]) ? fs_editions_find_by_slug(cli_attach_game) : FS_ED_FABERCE;
		const struct fs_edition_desc *ed = (aed >= 0) ? fs_editions_get(aed) : NULL;
		const char *atitle = ed ? ed->title : ((cli_attach_game && cli_attach_game[0]) ? cli_attach_game : "Halo CE");
		if (!fs_session_attach_pid(&app->session, cli_attach_pid, aed, atitle, app->overlay_host_pid))
		{
			running = 0;
			app->attach_quit_requested = 1;
		}
		else
		{
			app->attach_only_mode = 1;
			app->overlay_mode = 1;
			app->overlay_visible = 0;
			app->overlay_ed_idx = aed;
			app->live.suppress_auto_heartbeat = 1;
			app->live_ui.overlay_active = 1;
			app->live_ui.overlay_ed_idx = aed;
			app->live_ui.overlay_is_external = (aed < 0 || !ed || ed->bridge_mode == FS_BRIDGE_NONE) ? 1 : 0;
			snprintf(app->live_ui.overlay_game_title, sizeof(app->live_ui.overlay_game_title), "%s", atitle);
			register_model3d_roots(app, cli_attach_pid);
			if (app->cfg.overlay_theme[0])
				fs_overlay_theme_select_by_folder(&app->ov_themes, app->cfg.overlay_theme);
			if (cli_attach_open)
				overlay_show(app, 0);
		}
	}

	if (dump_path)
	{
		SDL_Surface *surf;
		if (g_cli_api_base && g_cli_api_base[0])
		{
			int waits;
			for (waits = 0; waits < 50 && !app->live.hubs.loaded; waits++)
				SDL_Delay(50);
		}
		if (cli_mx >= 0 && cli_my >= 0) { app->mx = (float)cli_mx; app->my = (float)cli_my; }
		if (cli_dump_live_menu)
		{
			const char *lt = (cli_dump_theme && cli_dump_theme[0]) ? cli_dump_theme : "halo_ce";
			snprintf(app->cfg.ui_theme, sizeof(app->cfg.ui_theme), "%s", lt);
			app->cfg.ui_auto_match_game_theme = 0;
			app->v6_live_menu_ambience = 1;
			fs_menu_scene_set_active(lt, 1, &app->audio);
			fs_menu_scene_wait_idle(8000);
		}
		render_frame(app);
		fs_model3d_wait_idle(5000);
		render_frame(app);
		render_frame(app);
		surf = SDL_RenderReadPixels(app->renderer, NULL);
		if (surf)
		{
			SDL_SaveBMP(surf, dump_path);
			SDL_DestroySurface(surf);
		}
		fs_voice_shutdown(&app->voice);
		fs_social_v4_shutdown(&app->social_v4);
		fs_fileshare_shutdown(&app->fileshare);
		fs_discord_shutdown(&app->discord);
		fs_audio_shutdown(&app->audio);
		fs_downloads_shutdown(&app->downloads);
		fs_theme_workshop_shutdown(&app->theme_ws);
		fs_pack_workshop_shutdown(&app->packs);
		fs_custom_games_shutdown(&app->custom_games);
		fs_overlay_theme_shutdown(&app->ov_themes);
		fs_setup_shutdown(&app->setup);
		fs_faberlive_shutdown(&app->live);
		fs_model3d_shutdown();
		fs_menu_scene_shutdown();
		fs_intro_shutdown(&app->intro);
		fs_rml_shutdown();
		fs_cosmetics_shutdown(&app->cosmetics);
		if (app->use_legacy_ui) fs_art_shutdown(&app->art);
		destroy_blade_render_targets(app);
		SDL_DestroyRenderer(app->renderer);
		SDL_DestroyWindow(app->window);
		free(app);
		SDL_Quit();
		return 0;
	}

	while (running && !app->attach_quit_requested)
	{
		while (SDL_PollEvent(&ev))
		{
			if (ev.type == SDL_EVENT_QUIT)
				running = 0;
			else if (app->intro.active && !app->intro.exiting &&
				(ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN))
			{
				fs_intro_request_skip(&app->intro);
				fs_audio_stop_intro(&app->audio);
			}
			else if (fs_rml_is_ready() && !app->use_legacy_ui &&
				(ev.type == SDL_EVENT_MOUSE_MOTION || ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
				 ev.type == SDL_EVENT_MOUSE_BUTTON_UP || ev.type == SDL_EVENT_MOUSE_WHEEL ||
				 ev.type == SDL_EVENT_TEXT_INPUT || ev.type == SDL_EVENT_KEY_DOWN ||
				 ev.type == SDL_EVENT_KEY_UP || ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
				 ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION))
			{
				if (fs_rml_process_sdl_event(&ev))
					continue;
			}
			else if (ev.type == SDL_EVENT_GAMEPAD_ADDED || ev.type == SDL_EVENT_GAMEPAD_REMOVED)
			{
				refresh_open_gamepads(app);
			}
			else if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
			{
				if (app->big_picture_mode && !app->cursor_hidden_gp) { SDL_HideCursor(); app->cursor_hidden_gp = 1; }
				handle_gamepad_nav(app, (int)ev.gbutton.button);
			}
			else if (ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)
			{
				unsigned long gnow = fs_now_ms();
				if ((ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) &&
					(ev.gaxis.value > 18000 || ev.gaxis.value < -18000) &&
					(gnow - app->last_gp_axis_ms >= 180UL))
				{
					app->last_gp_axis_ms = gnow;
					if (app->big_picture_mode && !app->cursor_hidden_gp) { SDL_HideCursor(); app->cursor_hidden_gp = 1; }
					if (ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX)
						handle_gamepad_nav(app, ev.gaxis.value < 0 ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
					else
						handle_gamepad_nav(app, ev.gaxis.value < 0 ? SDL_GAMEPAD_BUTTON_DPAD_UP : SDL_GAMEPAD_BUTTON_DPAD_DOWN);
				}
			}
			else if (ev.type == SDL_EVENT_WINDOW_RESIZED ||
					 ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
					 ev.type == SDL_EVENT_WINDOW_MAXIMIZED)
			{
				int pw = 0, ph = 0;
				if (SDL_GetWindowSizeInPixels(app->window, &pw, &ph) && pw > 0 && ph > 0)
				{
					app->win_w = pw;
					app->win_h = ph;
				}
				else
				{
					app->win_w = ev.window.data1;
					app->win_h = ev.window.data2;
				}
				fs_guide_open_or_sync(app, 0);
			}
			else if (ev.type == SDL_EVENT_MOUSE_MOTION)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				app->mx = ev.motion.x;
				app->my = ev.motion.y;
				if (app->cursor_hidden_gp) { SDL_ShowCursor(); app->cursor_hidden_gp = 0; }
				if (!app->preview_gamepad) app->gamepad_active = 0;
			}
			else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				if (app->cursor_hidden_gp) { SDL_ShowCursor(); app->cursor_hidden_gp = 0; }
				if (!app->preview_gamepad) app->gamepad_active = 0;
				handle_mouse_click(app, ev.button.x, ev.button.y);
			}
			else if (ev.type == SDL_EVENT_MOUSE_WHEEL)
			{
				SDL_ConvertEventToRenderCoordinates(app->renderer, &ev);
				if (app->screen == FS_SCREEN_CREDITS)
				{
					app->credits.scroll -= (int)ev.wheel.y;
					if (app->credits.scroll < 0) app->credits.scroll = 0;
				}
				else if (app->overlay_mode)
				{
					if (!fs_model3d_handle_wheel(app->mx, app->my, (int)ev.wheel.y))
						fs_live_ui_handle_wheel(&app->live_ui, &app->packs, (int)ev.wheel.y);
				}
				else if (app->active_drawer == 1)
				{
					fs_downloads_handle_wheel(&app->downloads, (int)ev.wheel.y);
				}
				else if (app->active_drawer == 2)
				{
					/* Consume mouse wheel inside Settings & Importers modal so game list behind doesn't scroll. */
				}
				else if (app->hub_panel == FS_PANEL_PLAY && !app->cg_modal_open && !app->onboarding.open)
				{
					struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
					int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
					int wy = (int)ev.wheel.y;
					if (wy != 0)
						app->selected_list_idx = step_selectable_play_row(rows, tot, app->selected_list_idx, -wy);
				}
				else if (app->hub_panel == FS_PANEL_SPARTAN)
				{
					if (!fs_model3d_handle_wheel(app->mx, app->my, (int)ev.wheel.y))
						fs_live_ui_handle_wheel(&app->live_ui, &app->packs, (int)ev.wheel.y);
				}
				else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0)
				{
					fs_pack_workshop_handle_wheel(&app->packs, (int)ev.wheel.y);
				}
				else if (app->hub_panel == FS_PANEL_WORKSHOP && (app->workshop_subtab == 2 || app->workshop_subtab == 3))
				{
					fs_theme_workshop_handle_wheel(&app->theme_ws, (int)ev.wheel.y);
				}
			}
			else if (ev.type == SDL_EVENT_TEXT_INPUT)
			{
				if (app->palette.open)
				{
					fs_palette_handle_text(&app->palette, ev.text.text);
					fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
				}
				else if (app->screen == FS_SCREEN_WELCOME)
					fs_welcome_handle_text(&app->welcome, ev.text.text);
				else if (app->onboarding.open)
					fs_onboarding_handle_text(&app->onboarding, ev.text.text);
				else if (app->screen == FS_SCREEN_BUG_REPORT && app->bug_report.focus_field > 0)
					fs_bug_report_handle_text(&app->bug_report, ev.text.text);
				else if (app->cg_modal_open)
					cg_handle_text_input(app, ev.text.text);
				else if (!app->overlay_mode && (app->social_v4.chat_focused || app->social_v4.rail_chat_focused || app->social_v4.lfg_modal_open || app->social_v4.host_modal_open))
					fs_social_v4_handle_text_input(&app->social_v4, ev.text.text);
				else if (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN)
					fs_live_ui_handle_text_input(&app->live_ui, &app->packs, ev.text.text);
				else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0)
					fs_pack_workshop_handle_text(&app->packs, ev.text.text);
				else if (app->hub_panel == FS_PANEL_WORKSHOP && (app->workshop_subtab == 2 || app->workshop_subtab == 3))
					fs_theme_workshop_handle_text(&app->theme_ws, ev.text.text);
			}
			else if (ev.type == SDL_EVENT_KEY_DOWN)
			{
				SDL_Keycode k = ev.key.key;
				int live_txt = (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN) &&
					fs_live_ui_text_active(&app->live_ui, &app->packs);
				int pack_txt = (!app->overlay_mode && app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0) &&
					fs_pack_workshop_text_active(&app->packs);
				int tw_txt = (!app->overlay_mode && app->hub_panel == FS_PANEL_WORKSHOP && (app->workshop_subtab == 2 || app->workshop_subtab == 3)) &&
					fs_theme_workshop_text_active(&app->theme_ws);
				int onb_txt = (app->onboarding.open && (app->onboarding.input_focused || app->onboarding.auth_focus > 0));
				int wel_txt = (app->screen == FS_SCREEN_WELCOME && app->welcome.focus_field > 0);
				int bug_txt = (app->screen == FS_SCREEN_BUG_REPORT && app->bug_report.focus_field > 0);
				int v4_txt = (!app->overlay_mode && (app->social_v4.chat_focused || app->social_v4.rail_chat_focused ||
					app->social_v4.lfg_modal_open || app->social_v4.host_modal_open));
				int any_txt = (app->palette.open || app->cg_modal_open || bug_txt || live_txt || pack_txt || tw_txt || onb_txt || wel_txt || v4_txt);

				if (k == SDLK_K && (ev.key.mod & SDL_KMOD_CTRL) && !app->overlay_mode)
				{
					if (app->palette.open)
					{
						fs_palette_close(&app->palette);
						SDL_StopTextInput(app->window);
					}
					else
					{
						if (fs_faberlive_guide_is_open()) fs_guide_close(app);
						fs_palette_open(&app->palette);
						fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
						SDL_StartTextInput(app->window);
					}
				}
				else if (k == SDLK_ESCAPE)
				{
					if (app->play_build_menu_open) { app->play_build_menu_open = 0; fs_audio_play(&app->audio, FS_SFX_BACK); }
					else if (app->palette.open) { fs_palette_close(&app->palette); SDL_StopTextInput(app->window); }
					else if (fs_faberlive_guide_is_open()) fs_guide_close(app);
					else if (app->onboarding.open)
					{
						app->onboarding.open = 0;
						app->cfg.first_run_done = 1;
						fs_config_save(&app->cfg, app->toml_path);
					}
					else if (app->cg_modal_open) { app->cg_modal_open = 0; app->cg_focus = 0; SDL_StopTextInput(app->window); }
					else if (app->hub_guide_open) app->hub_guide_open = 0;
					else if (app->overlay_mode && app->overlay_visible)
					{
						if (app->live_ui.guide_sub_open)
						{
							app->live_ui.guide_sub_open = 0;
#ifdef _WIN32
							overlay_update_curved_rgn(app);
#endif
						}
						else
							overlay_hide(app);
					}
					else if (app->active_drawer != 0) fs_toggle_drawer(app, 0);
					else if (app->screen == FS_SCREEN_WELCOME) { app->screen = FS_SCREEN_MAIN; fs_switch_hub_panel(app, FS_PANEL_PLAY); SDL_StopTextInput(app->window); }
					else if (app->screen == FS_SCREEN_BUG_REPORT) { app->screen = FS_SCREEN_MAIN; app->bug_report.focus_field = 0; SDL_StopTextInput(app->window); }
					else if (app->screen != FS_SCREEN_MAIN) { app->screen = FS_SCREEN_MAIN; }
				}
				else if (k == SDLK_F1 && (ev.key.mod & SDL_KMOD_ALT) && !app->overlay_mode)
				{
					if (fs_faberlive_guide_is_open()) fs_guide_close(app);
					app->hub_guide_open = !app->hub_guide_open;
					fs_audio_play(&app->audio, app->hub_guide_open ? FS_SFX_GUIDE_OPEN : FS_SFX_GUIDE_CLOSE);
				}
				else if (k == SDLK_F1 && !(ev.key.mod & SDL_KMOD_ALT))
				{
					if (fs_faberlive_guide_is_open()) fs_guide_close(app);
					else if (!app->overlay_mode) fs_guide_open_or_sync(app, 1);
				}
				else if (k == SDLK_F2 && !app->overlay_mode && !any_txt)
				{
					fs_switch_hub_panel(app, app->hub_panel == FS_PANEL_FIRETEAM ? FS_PANEL_PLAY : FS_PANEL_FIRETEAM);
				}
				else if (k == SDLK_F9 && !app->overlay_mode && !any_txt)
				{
					app->active_drawer = 0;
					app->credits.scroll = 0;
					app->screen = (app->screen == FS_SCREEN_CREDITS) ? FS_SCREEN_MAIN : FS_SCREEN_CREDITS;
					fs_audio_play(&app->audio, FS_SFX_BLADE);
				}
				else if (k == SDLK_F11 && !app->overlay_mode && !any_txt)
				{
					fs_set_big_picture_mode(app, !app->big_picture_mode, 1);
					fs_audio_play(&app->audio, FS_SFX_BLADE);
					fs_show_toast(app, app->big_picture_mode ? "Big Picture Mode ON ([F11] to exit)." : "Desktop Mode restored.");
				}
				else if (k == SDLK_M && !app->overlay_mode && !any_txt)
				{
					app->cfg.ui_sound_muted ^= 1;
					fs_audio_apply_config(&app->audio, app->cfg.ui_sound_enabled, app->cfg.ui_sound_muted, app->cfg.ui_sound_volume);
					fs_config_save(&app->cfg, app->toml_path);
					if (!app->cfg.ui_sound_muted) fs_audio_play(&app->audio, FS_SFX_CLICK);
					fs_show_toast(app, app->cfg.ui_sound_muted ? "UI Audio muted ([M] to unmute)." : "UI Audio enabled.");
				}
				else if (k == SDLK_TAB && !(ev.key.mod & SDL_KMOD_SHIFT))
				{
					if (app->screen == FS_SCREEN_WELCOME)
						fs_welcome_handle_tab(&app->welcome, 0);
					else if (app->onboarding.open)
						fs_onboarding_handle_tab(&app->onboarding);
					else if (app->cg_modal_open)
						app->cg_focus = (app->cg_focus % 4) + 1;
					else if (app->screen == FS_SCREEN_BUG_REPORT && !app->bug_report.third_party_notice)
						app->bug_report.focus_field = (app->bug_report.focus_field % 3) + 1;
					else if (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN)
						fs_live_ui_handle_tab(&app->live_ui, &app->packs);
					else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 0)
						fs_pack_workshop_handle_tab(&app->packs);
					else if (app->hub_panel == FS_PANEL_WORKSHOP && app->workshop_subtab == 2)
						fs_theme_workshop_handle_tab(&app->theme_ws);
				}
				else if (k == SDLK_V && (ev.key.mod & SDL_KMOD_CTRL) && any_txt)
				{
					char *clip = SDL_GetClipboardText();
					if (clip)
					{
						if (app->palette.open)
						{
							fs_palette_handle_text(&app->palette, clip);
							fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
						}
						else if (wel_txt) fs_welcome_handle_text(&app->welcome, clip);
						else if (onb_txt) fs_onboarding_handle_text(&app->onboarding, clip);
						else if (v4_txt) fs_social_v4_handle_text_input(&app->social_v4, clip);
						else if (app->cg_modal_open) cg_handle_text_input(app, clip);
						else if (bug_txt) fs_bug_report_handle_text(&app->bug_report, clip);
						else if (pack_txt) fs_pack_workshop_handle_paste(&app->packs, clip);
						else if (tw_txt) fs_theme_workshop_handle_paste(&app->theme_ws, clip);
						else fs_live_ui_handle_paste(&app->live_ui, &app->packs, clip);
						SDL_free(clip);
					}
				}
				else if (k == SDLK_T && !any_txt && (!app->overlay_mode || app->overlay_visible))
				{
					cycle_overlay_theme(app);
				}
				else if (k == SDLK_BACKSPACE && any_txt)
				{
					if (app->palette.open)
					{
						fs_palette_handle_backspace(&app->palette);
						fs_palette_rebuild(&app->palette, app->rt, &app->social_v4, &app->loadouts, &app->live, &app->map_vault);
					}
					else if (wel_txt) fs_welcome_handle_backspace(&app->welcome);
					else if (onb_txt) fs_onboarding_handle_backspace(&app->onboarding);
					else if (v4_txt) fs_social_v4_handle_backspace(&app->social_v4);
					else if (app->cg_modal_open) cg_handle_backspace(app);
					else if (bug_txt) fs_bug_report_handle_backspace(&app->bug_report);
					else if (pack_txt) fs_pack_workshop_handle_backspace(&app->packs);
					else if (tw_txt) fs_theme_workshop_handle_backspace(&app->theme_ws);
					else fs_live_ui_handle_backspace(&app->live_ui, &app->packs);
				}
				else if (app->palette.open && (k == SDLK_UP || k == SDLK_DOWN))
				{
					fs_palette_move_sel(&app->palette, (k == SDLK_UP) ? -1 : 1);
				}
				else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
				{
					if (app->palette.open)
					{
						if (app->palette.selected_idx >= 0 && app->palette.selected_idx < app->palette.count)
							execute_palette_item(app, &app->palette.items[app->palette.selected_idx]);
						else
						{
							fs_palette_close(&app->palette);
							SDL_StopTextInput(app->window);
						}
					}
					else if (app->screen == FS_SCREEN_WELCOME)
					{
						int widx = -1;
						int wact = fs_welcome_handle_enter(&app->welcome, &widx);
						if (wact == FS_WEL_ACT_SUBMIT_LOGIN && app->welcome.user_draft[0] && app->welcome.pass_draft[0])
						{
							app->welcome_remember_pending = app->welcome.remember_checked;
							app->welcome_auto_pending = app->welcome.auto_checked;
							app->welcome.awaiting_auth_enter = 1;
							fs_faberlive_auth_login(&app->live, app->welcome.user_draft, app->welcome.pass_draft);
						}
						else if (wact == FS_WEL_ACT_SUBMIT_CREATE && app->welcome.user_draft[0] && app->welcome.pass_draft[0])
						{
							app->welcome_remember_pending = 1;
							app->welcome_auto_pending = app->welcome.auto_checked;
							app->welcome.awaiting_auth_enter = 1;
							fs_faberlive_auth_register(&app->live, app->welcome.user_draft,
								app->welcome.tag_draft[0] ? app->welcome.tag_draft : app->welcome.user_draft,
								app->welcome.pass_draft);
						}
						else if (wact == FS_WEL_ACT_SUBMIT_CODE && app->welcome.code_draft[0])
						{
							app->welcome_remember_pending = 1;
							app->welcome_auto_pending = app->welcome.auto_checked;
							app->welcome.awaiting_auth_enter = 1;
							fs_faberlive_auth_login_by_code(&app->live, app->welcome.code_draft);
						}
						else if (wact == FS_WEL_ACT_SIGNIN_SAVED && widx >= 0 && widx < app->welcome.account_count && app->welcome.accounts[widx].token[0])
						{
							const struct fs_saved_account *sa = &app->welcome.accounts[widx];
							fs_faberlive_activate_saved_session(&app->live, sa->token, sa->user_id, sa->username,
								sa->profile_name, sa->primary_device_id, sa->linked_count, sa->this_pc_linked);
							app->last_account_signed_in = 1;
							app->screen = FS_SCREEN_MAIN;
							fs_switch_hub_panel(app, FS_PANEL_PLAY);
							SDL_StopTextInput(app->window);
						}
					}
					else if (v4_txt)
						fs_social_v4_handle_return(&app->social_v4, &app->live);
					else if (app->overlay_mode || app->hub_panel == FS_PANEL_SPARTAN)
					{
						if (!fs_live_ui_handle_return(&app->live_ui, &app->live) && app->overlay_mode && app->overlay_visible)
						{
							char toast[192] = "";
							int act = fs_live_ui_handle_guide_nav(&app->live_ui, &app->live, &app->ov_themes,
								&app->packs, &app->cfg, app->toml_path, FS_NAV_ACCEPT, toast, sizeof(toast));
							dispatch_overlay_nav_action(app, act, toast);
						}
					}
					else if (!app->cg_modal_open && !app->onboarding.open && app->hub_panel == FS_PANEL_PLAY)
					{
						struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
						int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
						if (app->selected_list_idx >= 0 && app->selected_list_idx < tot)
						{
							if (rows[app->selected_list_idx].kind == 0)
								launch_edition_by_id(app, resolve_play_card_ed_idx(app, rows[app->selected_list_idx].idx));
							else if (rows[app->selected_list_idx].kind == 1)
								launch_custom_game(app, rows[app->selected_list_idx].idx);
						}
					}
				}
				else if (app->overlay_mode && app->overlay_visible && !any_txt)
				{
					int cmd = -1;
					if (k == SDLK_UP) cmd = FS_NAV_UP;
					else if (k == SDLK_DOWN) cmd = FS_NAV_DOWN;
					else if (k == SDLK_LEFT) cmd = FS_NAV_LEFT;
					else if (k == SDLK_RIGHT) cmd = FS_NAV_RIGHT;
					else if (k == SDLK_Q) cmd = FS_NAV_LB;
					else if (k == SDLK_E) cmd = FS_NAV_RB;
					if (cmd >= 0)
					{
						char toast[192] = "";
						int act = fs_live_ui_handle_guide_nav(&app->live_ui, &app->live, &app->ov_themes,
							&app->packs, &app->cfg, app->toml_path, cmd, toast, sizeof(toast));
						dispatch_overlay_nav_action(app, act, toast);
					}
				}
				else if (!app->overlay_mode && !any_txt)
				{
					if (k >= SDLK_1 && k <= SDLK_6)
					{
						fs_switch_hub_panel(app, (int)(k - SDLK_1));
					}
					else if (k == SDLK_Q)
					{
						if (app->hub_panel > 0) fs_switch_hub_panel(app, app->hub_panel - 1);
					}
					else if (k == SDLK_E)
					{
						if (app->hub_panel + 1 < FS_HUB_PANEL_COUNT) fs_switch_hub_panel(app, app->hub_panel + 1);
					}
					else if (app->hub_panel == FS_PANEL_PLAY && (k == SDLK_LEFT || k == SDLK_UP))
					{
						struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
						int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
						struct fs_play_grid G;
						struct fs_chrome_metrics M;
						fs_compute_chrome_metrics((float)app->win_w, (float)app->win_h, app->hub_panel, &M);
						compute_play_grid_layout(&M, tot, &G);
						if (k == SDLK_UP && app->selected_list_idx >= G.cols)
							app->selected_list_idx = step_selectable_play_row(rows, tot, app->selected_list_idx, -G.cols);
						else if (k == SDLK_LEFT && app->selected_list_idx > 0)
							app->selected_list_idx = step_selectable_play_row(rows, tot, app->selected_list_idx, -1);
					}
					else if (app->hub_panel == FS_PANEL_PLAY && (k == SDLK_RIGHT || k == SDLK_DOWN))
					{
						struct fs_play_row rows[FS_EDITION_COUNT + 64 + 4];
						int tot = build_play_rows(app, rows, (int)(sizeof(rows) / sizeof(rows[0])));
						struct fs_play_grid G;
						struct fs_chrome_metrics M;
						fs_compute_chrome_metrics((float)app->win_w, (float)app->win_h, app->hub_panel, &M);
						compute_play_grid_layout(&M, tot, &G);
						if (k == SDLK_DOWN && app->selected_list_idx + G.cols < tot)
							app->selected_list_idx = step_selectable_play_row(rows, tot, app->selected_list_idx, G.cols);
						else if (k == SDLK_RIGHT && app->selected_list_idx + 1 < tot)
							app->selected_list_idx = step_selectable_play_row(rows, tot, app->selected_list_idx, 1);
					}
				}
			}
		}

		if (app->intro.active)
		{
			fs_intro_tick(&app->intro, fs_now_ms());
			if (app->init_stage_done < 5)
			{
				render_frame(app);
				{
					static const char *const k_stage_msgs[5] = {
						"SCANNING LOCAL COSMETICS & THEMES...",
						"LOADING WORKSHOPS & CUSTOM GAMES...",
						"MOUNTING SUITE EDITIONS  //  FABERCE / SPV3 / OPENFORGE / STUBBS",
						"INITIALIZING SOCIAL, DISCORD & MAP VAULT...",
						"SYNCING HALOSTATS.CC PROFILE & COSMETICS..."
					};
					run_hub_init_stage(app, app->init_stage_done, 0, cli_welcome, cli_onboarding, cli_post_update, cli_select_slug);
					app->init_stage_done++;
					if (app->init_stage_done >= 5)
						fs_intro_set_progress(&app->intro, 5, "READY  //  PRESS ANY KEY TO CONTINUE", 1);
					else
						fs_intro_set_progress(&app->intro, app->init_stage_done, k_stage_msgs[app->init_stage_done], 0);
				}
				SDL_Delay(16);
				continue;
			}
			if (app->intro.active && !app->intro.exiting)
			{
				render_frame(app);
				SDL_Delay(16);
				continue;
			}
		}

		overlay_poll_hotkeys_and_events(app);
		fs_menu_scene_tick(&app->audio);
		fs_audio_music_tick(&app->audio);
		{
			char job_toast[192] = "";
			int dl_need_refresh = 0;
			char dl_bar_txt[96] = "";
			int dl_badge = 0;
			if (fs_downloads_tick(&app->downloads, &app->cfg, app->rt, &dl_need_refresh, job_toast, sizeof(job_toast)))
			{
				if (dl_need_refresh)
				{
					fs_setup_refresh_counts(&app->setup, app->suite_root, &app->cfg);
					fs_model3d_retry();
					fs_rebuild_visible_list(app);
				}
				if (job_toast[0]) fs_show_toast(app, job_toast);
			}
#ifdef _WIN32
			if (app->downloads.hub_restart_pending && app->downloads.hub_helper_exe[0] && app->downloads.hub_payload_dir[0])
			{
				STARTUPINFOA si;
				PROCESS_INFORMATION pi;
				char cmd[1800];
				memset(&si, 0, sizeof(si));
				si.cb = sizeof(si);
				memset(&pi, 0, sizeof(pi));
				snprintf(cmd, sizeof(cmd), "\"%s\" --apply-update %lu \"%s\" \"%s\"",
					app->downloads.hub_helper_exe,
					(unsigned long)GetCurrentProcessId(),
					app->downloads.hub_payload_dir,
					app->suite_root);
				app->downloads.hub_restart_pending = 0;
				if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, app->suite_root, &si, &pi))
				{
					CloseHandle(pi.hThread);
					CloseHandle(pi.hProcess);
					running = 0;
				}
				else
				{
					fs_show_toast(app, "Failed launching staged Hub updater helper.");
				}
			}
#endif
			if (fs_setup_tick(&app->setup, app->suite_root, app->toml_path, &app->cfg, app->rt, job_toast, sizeof(job_toast)))
			{
				fs_model3d_retry();
				fs_rebuild_visible_list(app);
				if (job_toast[0]) fs_show_toast(app, job_toast);
			}
			if (fs_pack_workshop_tick(&app->packs, &app->live, job_toast, sizeof(job_toast)))
			{
				if (job_toast[0]) fs_show_toast(app, job_toast);
			}
			if (fs_theme_workshop_tick(&app->theme_ws, &app->ov_themes, job_toast, sizeof(job_toast)))
			{
				if (job_toast[0]) fs_show_toast(app, job_toast);
			}
			if (app->downloads.theme_installed_flag)
			{
				app->downloads.theme_installed_flag = 0;
				fs_overlay_theme_rescan(&app->ov_themes, app->overlay_mode ? app->cfg.overlay_theme : app->cfg.hub_theme);
				fs_show_toast(app, "Overlay Theme installed & scanned!");
			}
			fs_fileshare_tick(&app->fileshare, job_toast, sizeof(job_toast));
			if (job_toast[0]) fs_show_toast(app, job_toast);
			if (app->bug_report.submit_done)
			{
				app->bug_report.submit_done = 0;
				if (app->bug_report.result_msg[0])
					fs_show_toast(app, app->bug_report.result_msg);
				if (app->bug_report.submit_ok)
				{
					app->bug_report.title[0] = '\0';
					app->bug_report.desc[0] = '\0';
					app->bug_report.repro[0] = '\0';
				}
			}
			fs_downloads_active_summary(&app->downloads, app->rt, dl_bar_txt, sizeof(dl_bar_txt), &dl_badge);
			if (app->social_v4.deferred_join_pending && (app->packs.catalog_loaded || !app->packs.job_active))
			{
				struct fs_lobby_entry def_lb = app->social_v4.deferred_join_lobby;
				app->social_v4.deferred_join_pending = 0;
				v4_join_lobby_entry(app, &def_lb);
			}
			if (app->social_v4.pending_join_slug[0] && !app->social_v4.pending_launch_ready && !fs_downloads_has_pending_work(&app->downloads))
			{
				int pk, all_present = 1;
				shared_forge_packs_scan(1);
				for (pk = 0; pk < app->social_v4.pending_join_pack_count && pk < 8; pk++)
				{
					if (!v4_pack_is_installed_and_enabled(app->social_v4.pending_join_packs[pk], NULL))
					{
						all_present = 0;
						break;
					}
				}
				if (app->downloads.last_pack_failed || !all_present)
				{
					app->downloads.last_pack_failed = 0;
					app->social_v4.pending_join_slug[0] = '\0';
					app->social_v4.pending_join_token[0] = '\0';
					app->social_v4.pending_join_pack_count = 0;
					app->social_v4.pending_join_total = 0;
					fs_show_toast(app, "Auto-join cancelled: required .ofpack download was cancelled or failed verification.");
				}
				else
				{
					int ed_i = fs_editions_find_by_slug(app->social_v4.pending_join_slug);
					char join_tok[240];
					snprintf(join_tok, sizeof(join_tok), "%s", app->social_v4.pending_join_token);
					app->social_v4.pending_join_slug[0] = '\0';
					app->social_v4.pending_join_token[0] = '\0';
					app->social_v4.pending_join_pack_count = 0;
					app->social_v4.pending_join_total = 0;
					app->social_v4.pending_launch_ready = 0;
					if (ed_i >= 0)
					{
						fs_audio_play(&app->audio, FS_SFX_LAUNCH);
						launch_edition_by_id_with_join(app, ed_i, join_tok);
					}
				}
			}
			{
				int launch_nonce = 0, preq_cnt = 0;
				char ped_slug[24] = "", pjoin_tok[240] = "";
				char preq_packs[8][48];
				memset(preq_packs, 0, sizeof(preq_packs));
#ifdef _WIN32
				if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
				launch_nonce = app->social_v4.party_launch_nonce;
				if (launch_nonce > 0 && launch_nonce != app->social_v4.last_seen_launch_nonce)
				{
					snprintf(ped_slug, sizeof(ped_slug), "%s", app->social_v4.party_target_edition);
					snprintf(pjoin_tok, sizeof(pjoin_tok), "%s", app->social_v4.party_join_token);
					preq_cnt = app->social_v4.party_required_pack_count;
					if (preq_cnt > 0)
						memcpy(preq_packs, app->social_v4.party_required_packs, sizeof(preq_packs));
				}
#ifdef _WIN32
				if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
				if (launch_nonce > 0 && launch_nonce != app->social_v4.last_seen_launch_nonce)
				{
					app->social_v4.last_seen_launch_nonce = launch_nonce;
					if (!app->overlay_mode && !app->session.active)
					{
						if (preq_cnt > 0)
						{
							struct fs_lobby_entry syn;
							memset(&syn, 0, sizeof(syn));
							snprintf(syn.edition, sizeof(syn.edition), "%s", ped_slug[0] ? ped_slug : "faberce");
							snprintf(syn.connect_token, sizeof(syn.connect_token), "%s", pjoin_tok);
							syn.required_pack_count = preq_cnt;
							memcpy(syn.required_packs, preq_packs, sizeof(syn.required_packs));
							fs_audio_play(&app->audio, FS_SFX_LAUNCH);
							v4_join_lobby_entry(app, &syn);
						}
						else
						{
							int ped_i = fs_editions_find_by_slug(ped_slug);
							if (ped_i >= 0)
							{
								fs_audio_play(&app->audio, FS_SFX_LAUNCH);
								launch_edition_by_id_with_join(app, ped_i, pjoin_tok);
							}
						}
					}
				}
			}
		}
		{
			int guide_was_open = fs_faberlive_guide_is_open();
			fs_faberlive_tick(&app->live);
#ifdef _WIN32
			if (guide_was_open && !fs_faberlive_guide_is_open() && app->overlay_mode && app->overlay_visible)
				overlay_update_curved_rgn(app);
#else
			(void)guide_was_open;
#endif
		}
		poll_friend_request_popup(app);
		fs_social_v4_tick(&app->social_v4, &app->live);
		fs_voice_tick(&app->voice);
		{
			unsigned long vnow = fs_now_ms();
			int need_vsync = 0;
			if (strcmp(app->last_voice_party_id, app->social_v4.party_id) != 0 ||
				strcmp(app->last_voice_key_hex, app->social_v4.party_voice_key_hex) != 0 ||
				app->last_voice_mem_count != app->social_v4.party_member_count ||
				(vnow - app->last_voice_sync_ms) >= 2000UL)
				need_vsync = 1;
			if (need_vsync && !app->preview_talking)
			{
				struct fs_voice_peer_desc vpeers[FS_VOICE_MAX_MEMBERS];
				int vpi, vcnt = 0;
				char pid_s[48] = "", lead_s[24] = "", vkey_s[68] = "";
				const char *self_p = fs_faberlive_active_profile_id(&app->live);
				memset(vpeers, 0, sizeof(vpeers));
#ifdef _WIN32
				if (app->social_v4.lock) EnterCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
				snprintf(pid_s, sizeof(pid_s), "%s", app->social_v4.party_id);
				snprintf(lead_s, sizeof(lead_s), "%s", app->social_v4.party_leader_id);
				snprintf(vkey_s, sizeof(vkey_s), "%s", app->social_v4.party_voice_key_hex);
				vcnt = app->social_v4.party_member_count;
				if (vcnt > FS_VOICE_MAX_MEMBERS) vcnt = FS_VOICE_MAX_MEMBERS;
				for (vpi = 0; vpi < vcnt; vpi++)
				{
					snprintf(vpeers[vpi].player_id, sizeof(vpeers[vpi].player_id), "%s", app->social_v4.party_members[vpi].player_id);
					snprintf(vpeers[vpi].gamertag, sizeof(vpeers[vpi].gamertag), "%s", app->social_v4.party_members[vpi].gamertag);
					snprintf(vpeers[vpi].voice_ep, sizeof(vpeers[vpi].voice_ep), "%s", app->social_v4.party_members[vpi].voice_ep);
					snprintf(vpeers[vpi].voice_lan_ep, sizeof(vpeers[vpi].voice_lan_ep), "%s", app->social_v4.party_members[vpi].voice_lan_ep);
					vpeers[vpi].remote_muted = app->social_v4.party_members[vpi].voice_muted;
				}
#ifdef _WIN32
				if (app->social_v4.lock) LeaveCriticalSection((CRITICAL_SECTION *)app->social_v4.lock);
#endif
				fs_voice_sync_party(&app->voice, pid_s, self_p ? self_p : "", lead_s, vkey_s, vpeers, vcnt, &app->cfg,
					(app->session.active || app->overlay_mode) ? 1 : 0);
				for (vpi = 0; vpi < vcnt; vpi++)
				{
					if (vpeers[vpi].player_id[0] && fs_faberlive_is_voice_muted(&app->live, vpeers[vpi].player_id))
						fs_voice_set_member_muted(&app->voice, vpeers[vpi].player_id, 1);
				}
				snprintf(app->last_voice_party_id, sizeof(app->last_voice_party_id), "%s", pid_s);
				snprintf(app->last_voice_key_hex, sizeof(app->last_voice_key_hex), "%s", vkey_s);
				app->last_voice_mem_count = vcnt;
				app->last_voice_sync_ms = vnow;
			}
			{
				char sep[64], lep[64];
				int vmut = 0;
				if (fs_voice_consume_endpoint_update(&app->voice, sep, lep, &vmut))
					fs_social_v4_voice_signal_async(&app->social_v4, sep, lep, vmut);
			}
			{
				long mid = 0;
				unsigned char *ogg = NULL;
				size_t olen = 0;
				int odur = 0;
				if (fs_faberlive_consume_pending_audio(&app->live, &mid, &ogg, &olen, &odur))
				{
					fs_voice_play_ogg(&app->voice, mid, ogg, olen);
					free(ogg);
				}
			}
		}
		if (!dump_path)
		{
			if (app->live.account_signed_in && !app->last_account_signed_in && app->live.session_token[0])
			{
				fs_faberlive_hubs_sync_async(&app->live);
				if (app->welcome_remember_pending || !app->welcome.awaiting_auth_enter)
					fs_welcome_upsert_from_live(&app->welcome, &app->live, app->welcome_auto_pending ? 1 : -1);
				if (app->welcome.awaiting_auth_enter && app->screen == FS_SCREEN_WELCOME)
				{
					char msg[96];
					app->welcome.awaiting_auth_enter = 0;
					app->welcome.pass_draft[0] = '\0';
					app->welcome_remember_pending = 0;
					app->welcome_auto_pending = 0;
					app->screen = FS_SCREEN_MAIN;
					fs_switch_hub_panel(app, FS_PANEL_PLAY);
					SDL_StopTextInput(app->window);
					snprintf(msg, sizeof(msg), "Welcome back, %s!",
						app->live.gamertag[0] ? app->live.gamertag : "Spartan");
					fs_show_toast(app, msg);
				}
			}
			app->last_account_signed_in = app->live.account_signed_in;
		}
		if (!dump_path)
		{
			int remote_cos = 0;
#ifdef _WIN32
			if (app->live.worker_lock) EnterCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
			if (app->live.cosmetics.remote_updated)
			{
				app->live.cosmetics.remote_updated = 0;
				remote_cos = 1;
			}
#ifdef _WIN32
			if (app->live.worker_lock) LeaveCriticalSection((CRITICAL_SECTION *)app->live.worker_lock);
#endif
			if (!app->last_cos_signed_in || app->last_cos_np != app->live.cosmetics.nameplate || remote_cos)
			{
				app->last_cos_signed_in = 1;
				app->last_cos_np = app->live.cosmetics.nameplate;
				fs_cosmetics_ensure_emblem_atlases(&app->cosmetics, app->cfg.api_base_url, 1);
				fs_cosmetics_request_remote_np(&app->cosmetics, app->cfg.api_base_url, app->live.cosmetics.nameplate, 1);
				if (remote_cos)
					fs_show_toast(app, "Cosmetics synced from halostats.cc");
			}
		}
		else
		{
			app->last_cos_signed_in = 0;
		}
		render_frame(app);
		SDL_Delay((app->overlay_mode && !app->overlay_visible) ? 25 : 16);
	}

	for (i = 0; i < app->gamepad_count; i++)
	{
		if (app->gamepads[i]) SDL_CloseGamepad(app->gamepads[i]);
	}
#ifdef _WIN32
	if (app->ov_dim_hwnd) { DestroyWindow(app->ov_dim_hwnd); app->ov_dim_hwnd = NULL; }
	if (app->ev_overlay_toggle) CloseHandle(app->ev_overlay_toggle);
	if (app->ev_overlay_guide) CloseHandle(app->ev_overlay_guide);
	if (app->ev_overlay_service_record) CloseHandle(app->ev_overlay_service_record);
	if (app->ev_overlay_emblem) CloseHandle(app->ev_overlay_emblem);
	if (app->ev_legacy_toggle) CloseHandle(app->ev_legacy_toggle);
	if (app->ev_legacy_guide) CloseHandle(app->ev_legacy_guide);
	if (app->ev_attach_toggle) CloseHandle(app->ev_attach_toggle);
	if (app->ev_attach_guide) CloseHandle(app->ev_attach_guide);
	if (app->attach_mutex) CloseHandle(app->attach_mutex);
#endif
	fs_voice_shutdown(&app->voice);
	fs_social_v4_shutdown(&app->social_v4);
	fs_fileshare_shutdown(&app->fileshare);
	fs_discord_shutdown(&app->discord);
	fs_audio_shutdown(&app->audio);
	fs_downloads_shutdown(&app->downloads);
	fs_theme_workshop_shutdown(&app->theme_ws);
	fs_pack_workshop_shutdown(&app->packs);
	fs_custom_games_shutdown(&app->custom_games);
	fs_overlay_theme_shutdown(&app->ov_themes);
	fs_setup_shutdown(&app->setup);
	fs_faberlive_shutdown(&app->live);
	fs_model3d_shutdown();
	fs_menu_scene_shutdown();
	fs_intro_shutdown(&app->intro);
	fs_rml_shutdown();
	fs_cosmetics_shutdown(&app->cosmetics);
	if (app->use_legacy_ui) fs_art_shutdown(&app->art);
	destroy_blade_render_targets(app);
	SDL_DestroyRenderer(app->renderer);
	SDL_DestroyWindow(app->window);
	free(app);
	SDL_Quit();
	return 0;
}
