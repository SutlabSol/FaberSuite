#ifndef FS_RML_SYSTEM_SDL3_H
#define FS_RML_SYSTEM_SDL3_H

#include <RmlUi/Core/SystemInterface.h>
#include <SDL3/SDL.h>
#include <string>

class FsRmlSystemSDL3 : public Rml::SystemInterface {
public:
	FsRmlSystemSDL3();
	~FsRmlSystemSDL3() override;

	double GetElapsedTime() override;
	void SetMouseCursor(const Rml::String& cursor_name) override;
	void SetClipboardText(const Rml::String& text) override;
	void GetClipboardText(Rml::String& text) override;
	bool LogMessage(Rml::Log::Type type, const Rml::String& message) override;

private:
	SDL_Cursor* cursor_default = nullptr;
	SDL_Cursor* cursor_move = nullptr;
	SDL_Cursor* cursor_pointer = nullptr;
	SDL_Cursor* cursor_resize = nullptr;
	SDL_Cursor* cursor_cross = nullptr;
	SDL_Cursor* cursor_text = nullptr;
	SDL_Cursor* cursor_unavailable = nullptr;
	Uint64 start_ticks_ns = 0;
};

#endif
