#include "fs_rml_system_sdl3.h"

#include <RmlUi/Core/StringUtilities.h>
#include <cstdio>

FsRmlSystemSDL3::FsRmlSystemSDL3()
{
	start_ticks_ns = SDL_GetTicksNS();
	cursor_default = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
	cursor_move = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
	cursor_pointer = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
	cursor_resize = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NWSE_RESIZE);
	cursor_cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
	cursor_text = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
	cursor_unavailable = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NOT_ALLOWED);
}

FsRmlSystemSDL3::~FsRmlSystemSDL3()
{
	if (cursor_default) SDL_DestroyCursor(cursor_default);
	if (cursor_move) SDL_DestroyCursor(cursor_move);
	if (cursor_pointer) SDL_DestroyCursor(cursor_pointer);
	if (cursor_resize) SDL_DestroyCursor(cursor_resize);
	if (cursor_cross) SDL_DestroyCursor(cursor_cross);
	if (cursor_text) SDL_DestroyCursor(cursor_text);
	if (cursor_unavailable) SDL_DestroyCursor(cursor_unavailable);
}

double FsRmlSystemSDL3::GetElapsedTime()
{
	Uint64 now = SDL_GetTicksNS();
	return static_cast<double>(now - start_ticks_ns) / 1000000000.0;
}

void FsRmlSystemSDL3::SetMouseCursor(const Rml::String& cursor_name)
{
	SDL_Cursor* cursor = cursor_default;
	if (cursor_name.empty() || cursor_name == "arrow")
		cursor = cursor_default;
	else if (cursor_name == "move")
		cursor = cursor_move;
	else if (cursor_name == "pointer")
		cursor = cursor_pointer;
	else if (cursor_name == "resize")
		cursor = cursor_resize;
	else if (cursor_name == "cross")
		cursor = cursor_cross;
	else if (cursor_name == "text")
		cursor = cursor_text;
	else if (cursor_name == "unavailable")
		cursor = cursor_unavailable;
	if (cursor)
		SDL_SetCursor(cursor);
}

void FsRmlSystemSDL3::SetClipboardText(const Rml::String& text)
{
	SDL_SetClipboardText(text.c_str());
}

void FsRmlSystemSDL3::GetClipboardText(Rml::String& text)
{
	char* raw = SDL_GetClipboardText();
	if (raw)
	{
		text = raw;
		SDL_free(raw);
	}
	else
	{
		text.clear();
	}
}

bool FsRmlSystemSDL3::LogMessage(Rml::Log::Type type, const Rml::String& message)
{
	if (type == Rml::Log::LT_ERROR || type == Rml::Log::LT_WARNING || type == Rml::Log::LT_ASSERT)
	{
		std::fprintf(stderr, "[RmlUi:%d] %s\n", static_cast<int>(type), message.c_str());
	}
	return true;
}
