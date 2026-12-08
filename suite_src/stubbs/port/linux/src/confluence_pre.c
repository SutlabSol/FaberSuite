/*
CONFLUENCE_PRE.C

Pre-engine SDL3 Launchpad for zero-data first launch (Desktop only).
Displays Confluence's 3 title cards (Halo: CE, Halo SPV3, Stubbs the Zombie),
extracts Xbox Halo .ISO game data via xiso_extract_maps with live progress,
and lets players link an existing SPV3 install (paths.spv3).
*/

#include "confluence_pre.h"
#include "confluence_bridge.h"
#include "launchpad_art.h"
#include "platform.h"
#include "port_config.h"
#include "xiso.h"

#include <SDL3/SDL.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(HALO_ANDROID) || defined(HALO_WEB)

int confluence_pre_run(const char *destination)
{
	(void)destination;
	return -1;
}

#else

enum cp_focus
{
	CP_HALOCE = 0,
	CP_SPV3 = 1,
	CP_STUBBS = 2,
	CP_SETUP = 3,
	CP_QUIT = 4
};

enum cp_screen
{
	CP_SCREEN_MAIN = 0,
	CP_SCREEN_XISO_PROGRESS = 1,
	CP_SCREEN_SETUP = 2
};

struct cp_textures
{
	SDL_Texture *header;
	SDL_Texture *footer;
	SDL_Texture *haloce[2];
	SDL_Texture *spv3[2];
	SDL_Texture *stubbs[2];
	SDL_Texture *btn_setup[2];
	SDL_Texture *btn_quit[2];
};

struct cp_xiso_job
{
	pthread_mutex_t lock;
	int running;
	int state; /* 0 = idle, 1 = running, 2 = done, 3 = error */
	char image[1024];
	char destination[1024];
	char file[512];
	char error[512];
	unsigned long long done;
	unsigned long long total;
};

static struct cp_xiso_job g_cp_xiso;

static void cp_xiso_progress_cb(void *ctx, const char *file, unsigned long long done, unsigned long long total)
{
	struct cp_xiso_job *job = (struct cp_xiso_job *)ctx;
	pthread_mutex_lock(&job->lock);
	snprintf(job->file, sizeof(job->file), "%s", file ? file : "");
	job->done = done;
	job->total = total;
	pthread_mutex_unlock(&job->lock);
}

static void *cp_xiso_thread(void *ctx)
{
	struct cp_xiso_job *job = (struct cp_xiso_job *)ctx;
	int ok = xiso_extract_maps(job->image, job->destination, cp_xiso_progress_cb, job,
		job->error, sizeof(job->error)) != 0;

	pthread_mutex_lock(&job->lock);
	job->running = 0;
	job->state = ok ? 2 : 3;
	pthread_mutex_unlock(&job->lock);
	return NULL;
}

static int cp_xiso_start(const char *image, const char *destination)
{
	pthread_t tid;

	if (!image || !image[0] || !destination || !destination[0])
		return 0;
	pthread_mutex_init(&g_cp_xiso.lock, NULL);
	memset(&g_cp_xiso.file, 0, sizeof(g_cp_xiso.file));
	memset(&g_cp_xiso.error, 0, sizeof(g_cp_xiso.error));
	snprintf(g_cp_xiso.image, sizeof(g_cp_xiso.image), "%s", image);
	snprintf(g_cp_xiso.destination, sizeof(g_cp_xiso.destination), "%s", destination);
	g_cp_xiso.done = 0;
	g_cp_xiso.total = 0;
	g_cp_xiso.running = 1;
	g_cp_xiso.state = 1;
	if (pthread_create(&tid, NULL, cp_xiso_thread, &g_cp_xiso) != 0)
	{
		g_cp_xiso.running = 0;
		g_cp_xiso.state = 3;
		snprintf(g_cp_xiso.error, sizeof(g_cp_xiso.error), "Could not start extraction thread.");
		return 0;
	}
	pthread_detach(tid);
	return 1;
}

static SDL_Texture *cp_make_tex(SDL_Renderer *renderer, const char *spec)
{
	unsigned long w = 0, h = 0;
	unsigned char *rgba = launchpad_art_render_rgba(spec, &w, &h);
	SDL_Texture *tex;

	if (!rgba)
		return NULL;
	tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
		(int)w, (int)h);
	if (tex)
	{
		SDL_UpdateTexture(tex, NULL, rgba, (int)(w * 4UL));
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
		SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
	}
	free(rgba);
	return tex;
}

static void cp_destroy_tex(struct cp_textures *t)
{
	int i;

	if (t->header) SDL_DestroyTexture(t->header);
	if (t->footer) SDL_DestroyTexture(t->footer);
	for (i = 0; i < 2; i++)
	{
		if (t->haloce[i]) SDL_DestroyTexture(t->haloce[i]);
		if (t->spv3[i]) SDL_DestroyTexture(t->spv3[i]);
		if (t->stubbs[i]) SDL_DestroyTexture(t->stubbs[i]);
		if (t->btn_setup[i]) SDL_DestroyTexture(t->btn_setup[i]);
		if (t->btn_quit[i]) SDL_DestroyTexture(t->btn_quit[i]);
	}
	memset(t, 0, sizeof(*t));
}

static void cp_build_tex(SDL_Renderer *renderer, struct cp_textures *t)
{
	cp_destroy_tex(t);
	t->header = cp_make_tex(renderer, "header");
	t->footer = cp_make_tex(renderer, "footer");
	t->haloce[0] = cp_make_tex(renderer, "haloce_0");
	t->haloce[1] = cp_make_tex(renderer, "haloce_1");
	t->spv3[0] = cp_make_tex(renderer, "spv3_0");
	t->spv3[1] = cp_make_tex(renderer, "spv3_1");
	t->stubbs[0] = cp_make_tex(renderer, "stubbs_0");
	t->stubbs[1] = cp_make_tex(renderer, "stubbs_1");
	t->btn_setup[0] = cp_make_tex(renderer, "btn_setup_0");
	t->btn_setup[1] = cp_make_tex(renderer, "btn_setup_1");
	t->btn_quit[0] = cp_make_tex(renderer, "btn_quit_0");
	t->btn_quit[1] = cp_make_tex(renderer, "btn_quit_1");
}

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

static int cp_folder_has_spv3(const char *folder)
{
	char probe[1100];
	FILE *f;

	if (!folder || !folder[0])
		return 0;
	snprintf(probe, sizeof(probe), "%s/ui.yelo", folder);
	f = fopen(probe, "rb");
	if (f) { fclose(f); return 1; }
	snprintf(probe, sizeof(probe), "%s/maps/ui.yelo", folder);
	f = fopen(probe, "rb");
	if (f) { fclose(f); return 1; }
	snprintf(probe, sizeof(probe), "%s/spv3a10.yelo", folder);
	f = fopen(probe, "rb");
	if (f) { fclose(f); return 1; }
	snprintf(probe, sizeof(probe), "%s/maps/spv3a10.yelo", folder);
	f = fopen(probe, "rb");
	if (f) { fclose(f); return 1; }
	return 0;
}

static int cp_find_nearby_iso(const char *directory, char *out_path, size_t cap)
{
	static const char *const patterns[] = { "*.iso", "*.xiso" };
	int p;

	if (!directory || !directory[0])
		return 0;
	for (p = 0; p < 2; p++)
	{
		int count = 0;
		char **files = SDL_GlobDirectory(directory, patterns[p], SDL_GLOB_CASEINSENSITIVE, &count);
		if (files && count > 0)
		{
			snprintf(out_path, cap, "%s/%s", directory, files[0]);
			SDL_free(files);
			return 1;
		}
		SDL_free(files);
	}
	return 0;
}

static int cp_point_in_rect(float x, float y, const SDL_FRect *r)
{
	return x >= r->x && x < (r->x + r->w) && y >= r->y && y < (r->y + r->h);
}

static void cp_draw_pill(SDL_Renderer *r, const SDL_FRect *rect, const char *label, int focused)
{
	if (focused)
		SDL_SetRenderDrawColor(r, 24, 68, 122, 245);
	else
		SDL_SetRenderDrawColor(r, 14, 34, 62, 220);
	SDL_RenderFillRect(r, rect);
	if (focused)
		SDL_SetRenderDrawColor(r, 120, 218, 255, 255);
	else
		SDL_SetRenderDrawColor(r, 64, 124, 178, 255);
	SDL_RenderRect(r, rect);
	SDL_SetRenderDrawColor(r, 242, 248, 255, 255);
	SDL_RenderDebugText(r, rect->x + 12.0f, rect->y + (rect->h - 8.0f) * 0.5f, label);
}

static void cp_draw_bg(SDL_Renderer *r)
{
	int y;
	SDL_SetRenderDrawColor(r, 6, 12, 22, 255);
	SDL_RenderClear(r);
	for (y = 0; y < 480; y += 4)
	{
		float ny = (float)y / 480.0f;
		SDL_FRect strip = { 0.0f, (float)y, 640.0f, 4.0f };
		Uint8 cr = (Uint8)(6.0f + 10.0f * (1.0f - ny));
		Uint8 cg = (Uint8)(14.0f + 24.0f * (1.0f - ny));
		Uint8 cb = (Uint8)(26.0f + 42.0f * (1.0f - ny));
		SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
		SDL_RenderFillRect(r, &strip);
	}
}

int confluence_pre_run(const char *destination)
{
	static const SDL_FRect r_header = { 90.0f, 4.0f, 460.0f, 54.0f };
	static const SDL_FRect r_cards[3] = {
		{ 57.0f, 58.0f, 526.0f, 120.0f },
		{ 57.0f, 176.0f, 526.0f, 120.0f },
		{ 57.0f, 294.0f, 526.0f, 120.0f }
	};
	static const SDL_FRect r_setup = { 83.0f, 417.0f, 144.0f, 26.0f };
	static const SDL_FRect r_quit = { 413.0f, 417.0f, 144.0f, 26.0f };
	static const SDL_FRect r_footer = { 80.0f, 454.0f, 480.0f, 18.0f };
	static const SDL_FRect r_set_btns[3] = {
		{ 64.0f, 350.0f, 240.0f, 32.0f },
		{ 336.0f, 350.0f, 240.0f, 32.0f },
		{ 220.0f, 398.0f, 200.0f, 30.0f }
	};

	SDL_Window *window;
	SDL_Renderer *renderer;
	struct cp_textures tex;
	enum cp_screen screen = CP_SCREEN_MAIN;
	int focus = CP_HALOCE;
	int setup_focus = 0;
	int pending_mode = 0;
	int from_card = 0;
	int result = 0;
	int done = 0;
	char status_banner[256] = "";

	/* Stubbs runs directly via FaberSuite without the legacy OpenCE Confluence 3-card launcher. */
	if (destination && destination[0])
	{
		char probe[512];
		snprintf(probe, sizeof(probe), "%s/stubbs_maps", destination);
		if (cp_has_maps_dir(destination) || access(probe, 0) == 0)
			return 1;
	}
	platform_log("Place Stubbs maps in GAME MAPS\\stubbs_maps via FaberSuite Content Setup");
	return 0;

	if (config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0 ||
		!SDL_Init(SDL_INIT_VIDEO))
	{
		return -1;
	}

	window = SDL_CreateWindow("OpenCE Confluence v" OPENCONFLUENCE_VERSION, 1280, 720,
		SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!window)
		return -1;
	renderer = SDL_CreateRenderer(window, NULL);
	if (!renderer)
	{
		SDL_DestroyWindow(window);
		return -1;
	}
	SDL_SetRenderVSync(renderer, 1);
	SDL_SetRenderLogicalPresentation(renderer, 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

	launchpad_art_clear_cached_sources();
	memset(&tex, 0, sizeof(tex));
	cp_build_tex(renderer, &tex);

	while (!done)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			SDL_ConvertEventToRenderCoordinates(renderer, &event);
			if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
			{
				result = 0;
				done = 1;
				break;
			}
			if (screen == CP_SCREEN_MAIN)
			{
				int activate = 0;
				if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
				{
					SDL_Scancode sc = event.key.scancode;
					if (sc == SDL_SCANCODE_ESCAPE) { result = 0; done = 1; break; }
					else if (sc == SDL_SCANCODE_UP) focus = (focus == CP_SETUP || focus == CP_QUIT) ? CP_STUBBS : (focus > CP_HALOCE ? focus - 1 : CP_HALOCE);
					else if (sc == SDL_SCANCODE_DOWN || sc == SDL_SCANCODE_TAB) focus = (focus < CP_QUIT) ? focus + 1 : CP_HALOCE;
					else if (sc == SDL_SCANCODE_LEFT && focus == CP_QUIT) focus = CP_SETUP;
					else if (sc == SDL_SCANCODE_RIGHT && focus == CP_SETUP) focus = CP_QUIT;
					else if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_SPACE) activate = 1;
				}
				else if (event.type == SDL_EVENT_MOUSE_MOTION)
				{
					int i;
					for (i = 0; i < 3; i++)
						if (cp_point_in_rect(event.motion.x, event.motion.y, &r_cards[i])) focus = i;
					if (cp_point_in_rect(event.motion.x, event.motion.y, &r_setup)) focus = CP_SETUP;
					if (cp_point_in_rect(event.motion.x, event.motion.y, &r_quit)) focus = CP_QUIT;
				}
				else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
				{
					int i;
					for (i = 0; i < 3; i++)
						if (cp_point_in_rect(event.button.x, event.button.y, &r_cards[i])) { focus = i; activate = 1; }
					if (cp_point_in_rect(event.button.x, event.button.y, &r_setup)) { focus = CP_SETUP; activate = 1; }
					if (cp_point_in_rect(event.button.x, event.button.y, &r_quit)) { focus = CP_QUIT; activate = 1; }
				}

				if (activate)
				{
					if (focus == CP_QUIT)
					{
						result = 0;
						done = 1;
						break;
					}
					else if (focus == CP_SETUP)
					{
						screen = CP_SCREEN_SETUP;
						setup_focus = 0;
						status_banner[0] = '\0';
					}
					else if (focus == CP_HALOCE || focus == CP_SPV3 || focus == CP_STUBBS)
					{
						pending_mode = focus;
						if (focus == CP_SPV3 && !cp_folder_has_spv3(config_string("paths.spv3")))
						{
							screen = CP_SCREEN_SETUP;
							setup_focus = 1;
							snprintf(status_banner, sizeof(status_banner), "Link an SPV3 folder or extract Halo Xbox .ISO first.");
						}
						else if (cp_has_maps_dir(destination))
						{
							result = 1;
							done = 1;
							break;
						}
						else
						{
							char iso_path[1024] = "";
							if (cp_find_nearby_iso(destination, iso_path, sizeof(iso_path)) ||
								platform_pick_file("Xbox Disc Image", "iso;xiso", destination, iso_path, sizeof(iso_path)))
							{
								if (cp_xiso_start(iso_path, destination))
								{
									from_card = 1;
									screen = CP_SCREEN_XISO_PROGRESS;
									status_banner[0] = '\0';
								}
							}
						}
					}
				}
			}
			else if (screen == CP_SCREEN_SETUP)
			{
				int activate = 0;
				if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
				{
					SDL_Scancode sc = event.key.scancode;
					if (sc == SDL_SCANCODE_ESCAPE) screen = CP_SCREEN_MAIN;
					else if (sc == SDL_SCANCODE_LEFT || sc == SDL_SCANCODE_UP) setup_focus = (setup_focus + 2) % 3;
					else if (sc == SDL_SCANCODE_RIGHT || sc == SDL_SCANCODE_DOWN || sc == SDL_SCANCODE_TAB) setup_focus = (setup_focus + 1) % 3;
					else if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_SPACE) activate = 1;
				}
				else if (event.type == SDL_EVENT_MOUSE_MOTION)
				{
					int i;
					for (i = 0; i < 3; i++)
						if (cp_point_in_rect(event.motion.x, event.motion.y, &r_set_btns[i])) setup_focus = i;
				}
				else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
				{
					int i;
					for (i = 0; i < 3; i++)
						if (cp_point_in_rect(event.button.x, event.button.y, &r_set_btns[i])) { setup_focus = i; activate = 1; }
				}

				if (activate)
				{
					if (setup_focus == 0)
					{
						char iso_path[1024] = "";
						if (platform_pick_file("Xbox Disc Image", "iso;xiso", destination, iso_path, sizeof(iso_path)))
						{
							if (cp_xiso_start(iso_path, destination))
							{
								from_card = 0;
								screen = CP_SCREEN_XISO_PROGRESS;
							}
						}
					}
					else if (setup_focus == 1)
					{
						char folder[1024] = "";
						if (platform_pick_folder(destination, folder, sizeof(folder)))
						{
							if (cp_folder_has_spv3(folder))
							{
								config_write("paths.spv3", folder);
								snprintf(status_banner, sizeof(status_banner), "Linked SPV3 folder! Now pick Halo .ISO if maps/ is missing.");
							}
							else
							{
								snprintf(status_banner, sizeof(status_banner), "Selected folder lacks ui.yelo or spv3*.yelo maps.");
							}
						}
					}
					else
					{
						launchpad_art_clear_cached_sources();
						cp_build_tex(renderer, &tex);
						screen = CP_SCREEN_MAIN;
					}
				}
			}
		}

		if (done)
			break;

		if (screen == CP_SCREEN_XISO_PROGRESS)
		{
			int st = 0;
			pthread_mutex_lock(&g_cp_xiso.lock);
			st = g_cp_xiso.state;
			pthread_mutex_unlock(&g_cp_xiso.lock);
			if (st == 2)
			{
				launchpad_art_clear_cached_sources();
				cp_build_tex(renderer, &tex);
				if (pending_mode == CP_HALOCE) config_write("ui.startup_screen", "halo_ce");
				else if (pending_mode == CP_SPV3) config_write("ui.startup_screen", "spv3");
				else if (pending_mode == CP_STUBBS) config_write("ui.startup_screen", "stubbs");
				if (from_card && cp_has_maps_dir(destination))
				{
					result = 1;
					done = 1;
					break;
				}
				snprintf(status_banner, sizeof(status_banner), "Halo Xbox maps extracted cleanly!");
				screen = CP_SCREEN_SETUP;
			}
			else if (st == 3)
			{
				pthread_mutex_lock(&g_cp_xiso.lock);
				snprintf(status_banner, sizeof(status_banner), "Extraction error: %s", g_cp_xiso.error);
				pthread_mutex_unlock(&g_cp_xiso.lock);
				screen = CP_SCREEN_MAIN;
			}
		}

		cp_draw_bg(renderer);
		if (screen == CP_SCREEN_MAIN)
		{
			SDL_Texture *cards[3];
			int i;
			cards[0] = (focus == CP_HALOCE) ? tex.haloce[1] : tex.haloce[0];
			cards[1] = (focus == CP_SPV3) ? tex.spv3[1] : tex.spv3[0];
			cards[2] = (focus == CP_STUBBS) ? tex.stubbs[1] : tex.stubbs[0];
			if (tex.header) SDL_RenderTexture(renderer, tex.header, NULL, &r_header);
			for (i = 0; i < 3; i++)
				if (cards[i]) SDL_RenderTexture(renderer, cards[i], NULL, &r_cards[i]);
			if (tex.btn_setup[focus == CP_SETUP ? 1 : 0])
				SDL_RenderTexture(renderer, tex.btn_setup[focus == CP_SETUP ? 1 : 0], NULL, &r_setup);
			if (tex.btn_quit[focus == CP_QUIT ? 1 : 0])
				SDL_RenderTexture(renderer, tex.btn_quit[focus == CP_QUIT ? 1 : 0], NULL, &r_quit);
			if (tex.footer) SDL_RenderTexture(renderer, tex.footer, NULL, &r_footer);
			if (status_banner[0])
			{
				SDL_FRect msg = { 57.0f, 444.0f, 526.0f, 22.0f };
				SDL_SetRenderDrawColor(renderer, 16, 28, 48, 235);
				SDL_RenderFillRect(renderer, &msg);
				SDL_SetRenderDrawColor(renderer, 120, 218, 255, 255);
				SDL_RenderRect(renderer, &msg);
				SDL_SetRenderDrawColor(renderer, 255, 240, 180, 255);
				SDL_RenderDebugText(renderer, msg.x + 10.0f, msg.y + 7.0f, status_banner);
			}
		}
		else if (screen == CP_SCREEN_XISO_PROGRESS)
		{
			char line[256];
			float frac = 0.0f;
			SDL_FRect bar_bg = { 80.0f, 230.0f, 480.0f, 22.0f };
			SDL_FRect bar_fg = { 82.0f, 232.0f, 0.0f, 18.0f };

			pthread_mutex_lock(&g_cp_xiso.lock);
			if (g_cp_xiso.total > 0)
				frac = (float)g_cp_xiso.done / (float)g_cp_xiso.total;
			snprintf(line, sizeof(line), "Extracting Halo Xbox Maps: %s", g_cp_xiso.file);
			pthread_mutex_unlock(&g_cp_xiso.lock);
			if (frac < 0.0f) frac = 0.0f;
			if (frac > 1.0f) frac = 1.0f;
			bar_fg.w = 476.0f * frac;

			SDL_SetRenderDrawColor(renderer, 240, 248, 255, 255);
			SDL_RenderDebugText(renderer, 80.0f, 204.0f, line);
			SDL_SetRenderDrawColor(renderer, 14, 28, 48, 240);
			SDL_RenderFillRect(renderer, &bar_bg);
			SDL_SetRenderDrawColor(renderer, 92, 206, 255, 255);
			SDL_RenderFillRect(renderer, &bar_fg);
			SDL_SetRenderDrawColor(renderer, 120, 218, 255, 255);
			SDL_RenderRect(renderer, &bar_bg);
		}
		else /* CP_SCREEN_SETUP */
		{
			SDL_SetRenderDrawColor(renderer, 240, 248, 255, 255);
			SDL_RenderDebugText(renderer, 64.0f, 80.0f, "CONTENT SETUP — OPENCE CONFLUENCE v" OPENCONFLUENCE_VERSION);
			SDL_SetRenderDrawColor(renderer, 180, 215, 240, 255);
			SDL_RenderDebugText(renderer, 64.0f, 124.0f, cp_has_maps_dir(destination) ? "Xbox maps/: Ready" : "Xbox maps/: Not installed (extract Xbox .ISO)");
			SDL_RenderDebugText(renderer, 64.0f, 148.0f,
				(cp_folder_has_spv3(config_string("paths.spv3")) ? "SPV3 Library: Linked" : "SPV3 Library: Optional (link folder or use SPV3 extractor)"));
			if (status_banner[0])
			{
				SDL_SetRenderDrawColor(renderer, 255, 232, 160, 255);
				SDL_RenderDebugText(renderer, 64.0f, 200.0f, status_banner);
			}
			cp_draw_pill(renderer, &r_set_btns[0], "Extract Halo .ISO", setup_focus == 0);
			cp_draw_pill(renderer, &r_set_btns[1], "Link SPV3 Folder", setup_focus == 1);
			cp_draw_pill(renderer, &r_set_btns[2], "Back to Launchpad", setup_focus == 2);
		}
		SDL_RenderPresent(renderer);
		SDL_Delay(16);
	}

	cp_destroy_tex(&tex);
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	return result;
}

#endif
