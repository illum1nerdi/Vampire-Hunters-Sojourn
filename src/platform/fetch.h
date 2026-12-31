/* Gets a file from the internet with what the system has for it: WinHTTP on Windows, Java's
 * classes on Android, and the programs curl or wget on Linux. They check that the server is
 * the one it says it is. It takes a while, so call it from a thread of its own. */
#pragma once
#include <SDL3/SDL.h>

/* Writes it to path, which is a file without use if this fails. Never more than most bytes. */
bool fetch(const char *url, const char *path, int most);

/* How many bytes are there. Set stop to end it early; it stays set until someone clears it. */
extern SDL_AtomicInt fetch_got, fetch_stop;
