// GeneralsX @bugfix Cursor 24/12/2026 Fullscreen quit on macOS 12 can hang while the
// Cocoa Space still owns the display. Leave fullscreen and hide the window before
// DXVK teardown, and end the process if shutdown does not finish.

#pragma once

#if defined(__APPLE__)

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <unistd.h>

namespace Platform
{

inline void MacReleaseFullscreen(SDL_Window *window)
{
	if (!window)
		return;

	if ((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0)
	{
		if (!SDL_SetWindowFullscreen(window, false))
			fprintf(stderr, "WARNING: leaving fullscreen failed: %s\n", SDL_GetError());
		for (int i = 0; i < 40; ++i)
		{
			SDL_PumpEvents();
			if ((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0)
				break;
			SDL_Delay(25);
		}
	}

	SDL_HideWindow(window);
	SDL_PumpEvents();
	fprintf(stderr, "INFO: released fullscreen for quit\n");
	fflush(stderr);
}

inline void MacBeginQuit(SDL_Window *window)
{
	static std::atomic<bool> started{false};
	if (started.exchange(true))
	{
		MacReleaseFullscreen(window);
		return;
	}

	// Options.ini is written when the options menu is accepted. Flush that write
	// before the shutdown watchdog can end the process.
	sync();
	std::thread([] {
		std::this_thread::sleep_for(std::chrono::seconds(4));
		fprintf(stderr, "WARNING: shutdown did not finish; exiting so the desktop returns\n");
		fflush(stderr);
		_exit(0);
	}).detach();

	MacReleaseFullscreen(window);
}

} // namespace Platform

#endif
