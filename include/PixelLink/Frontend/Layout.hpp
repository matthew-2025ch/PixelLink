#pragma once

#include <cstddef>

#include <SDL3/SDL.h>

namespace PixelLink::Frontend::Layout {
// Coordinates follow conceptmap's 1920px canvas, excluding the OS title bar.
inline constexpr float WIDTH = 1920, HEIGHT = 1032;
inline constexpr float LIST_LEFT = 326, LIST_WIDTH = 1081, LIST_TOP = 289, ROW_HEIGHT = 91;
inline constexpr std::size_t ROWS = 7;
inline constexpr SDL_FRect LIBRARY_TAB{14, 7, 205, 46}, GAME_TAB{224, 7, 141, 46};
inline constexpr SDL_FRect UP{44, 90, 108, 39}, ADDRESS{166, 90, 1102, 39};
inline constexpr SDL_FRect SEARCH{1282, 90, 391, 39}, REFRESH{1686, 90, 189, 39};
inline constexpr SDL_FRect IMPORT{44, 456, 227, 49}, PLAY{1460, 803, 405, 60};
inline constexpr SDL_FRect PAUSE{1480, 600, 383, 62}, MUTE{1480, 671, 383, 62};
inline constexpr SDL_FRect SAVE{1480, 742, 383, 62}, BACK{1480, 908, 383, 38};
inline constexpr SDL_FRect CANCEL_SWITCH{1000, 592, 150, 46}, CONFIRM_SWITCH{1170, 592, 210, 46};
inline constexpr SDL_FRect GAME_VIEW{24, 150, 1400, 813};
}
