#ifndef BME_SDL_COMPAT_H
#define BME_SDL_COMPAT_H

#if defined(__has_include)
#if __has_include(<SDL.h>)
#include <SDL.h>
#elif __has_include(<SDL/SDL.h>)
#include <SDL/SDL.h>
#else
#error "SDL headers not found. Install SDL development headers and ensure include paths are set."
#endif
#else
#include <SDL.h>
#endif

#endif
