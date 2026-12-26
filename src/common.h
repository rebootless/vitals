#pragma once

#include "notcurses/include/notcurses/notcurses.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <deque>
#include <map>
#include <string>
#include <tuple>
#include <vector>

using ull   = unsigned long long;
using Clock = std::chrono::steady_clock;

inline constexpr int HIST_CAP = 200;

inline constexpr const char* BLOCK[] = { " ","▏","▎","▍","▌","▋","▊","▉","█" };
inline constexpr const char* SPARK[] = { "▁","▂","▃","▄","▅","▆","▇","█" };
inline constexpr const char* SPARK_BRAILLE[] = { "⣀","⣀","⣤","⣤","⣶","⣶","⣿","⣿" };
// SPARK_MIRROR uses U+1FB82..1FB86 (Symbols for Legacy Computing): font-dependent
inline constexpr const char* SPARK_MIRROR[] = { "▔","🮂","🮃","▀","🮄","🮅","🮆","█" };
inline constexpr const char* SPARK_BRAILLE_MIRROR[] = { "⠉","⠉","⠛","⠛","⠿","⠿","⣿","⣿" };
inline constexpr const char* BAR_BG = "•";
