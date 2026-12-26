// The module's screen, 128 x 64 dots, and the things to draw on it with.
#pragma once
#include "Firmware.h"
#include "Letters.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace runr
{
class Screen
{
public:
    static constexpr int W = kAcross, H = kDown;
    uint8_t dots[W * H] = {};

    void wipe() { std::memset (dots, 0, sizeof (dots)); }
    void dot (int x, int y, int v = 1) { if (x >= 0 && y >= 0 && x < W && y < H) dots[y * W + x] = (uint8_t) v; }
    void box (double x, double y, double w, double h, int v = 1)
    {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) dot ((int) (x + i), (int) (y + j), v);
    }
    void flip (int x, int y, int w, int h) // dark for light
    {
        for (int j = y; j < y + h; ++j)
            for (int i = std::max (0, x); i < std::min (W, x + w); ++i) dots[j * W + i] ^= 1;
    }
    // Capitals, numbers and signs. A letter is 6 across and 8 down, times big.
    void text (const char* s, int x, int y, int big = 1)
    {
        for (; *s; ++s, x += 6 * big)
        {
            const int c = *s - 32;
            if (c < 0 || c >= (int) (sizeof (kLetters) / 8)) continue;
            for (int r = 0; r < 8; ++r)
                for (int i = 0; i < 6; ++i)
                    if (kLetters[c][r] & (32 >> i)) box (x + i * big, y + r * big, big, big);
        }
    }
    void right (const char* s, int y) { text (s, 127 - (int) std::strlen (s) * 6, y); }
    void middle (const char* s, int column, int y) { text (s, column * 32 + (int) std::floor ((31 - (int) std::strlen (s) * 6) / 2.) + 1, y); } // over one of the four columns
    void large (const char* s, int y) { text (s, (int) std::floor ((W - (int) std::strlen (s) * 12) / 2.), y, 2); } // centred, twice the size
};
} // namespace runr
