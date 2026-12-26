// Saturation: warm, then crunchy, on one knob. After Heat in Noise Engine (github.com/thegdyne/noise-engine, MIT, copyright (c) 2025
// Gareth Millar), made light enough for the module: one bent curve, and a top end that rolls off. The loud parts stay as loud as
// they were, so what turns up is the body and the ends of words.
#pragma once
#include "library/rumination-lab/sound/Frame.h"
#include <algorithm>
#include <cmath>

namespace forehead
{
class Heat
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        glide = (float) (1 - std::exp (-1 / (.01 * rate)));
        low = (float) (1 - std::exp (-2 * M_PI * 20 / rate));
        for (auto& s : sides) s = {};
        now = want;
    }
    void set (double drive)
    {
        //                                    lean, top end, gain: soft, then full, then hard
        static constexpr double stages[3][3] = { { .3, 8000, 2 }, { .6, 12000, 2.5 }, { .35, 10000, 3 } };
        const double at = std::clamp (drive, 0., 1.) * 2;
        const int k = std::min (1, (int) at);
        const auto mix = [&] (int c) { return stages[k][c] + (stages[k + 1][c] - stages[k][c]) * (at - k); };
        want.lean = (float) (mix (0) * .5);
        want.top = (float) (1 - std::exp (-2 * M_PI * std::min (mix (1), .45 * rate) / rate));
        want.gain = (float) (mix (2) * (1 + 3 * drive) * 1.6);
        const float loud = .22f;
        want.level = (float) std::pow (10, -.17 * drive) * loud / bend (loud * want.gain);
    }
    RUMINATION_FAST void tick (float* sound, int count, const bool* used) // one sample of each that is used, up to 4
    {
        const auto follow = [&] (float& a, float b) { a += (b - a) * glide; };
        follow (now.lean, want.lean);
        follow (now.top, want.top);
        follow (now.gain, want.gain);
        follow (now.level, want.level);
        for (int k = 0; k < count; ++k)
            if (used[k]) sound[k] = one (sides[k], sound[k]);
    }

private:
    struct Setting { float lean = .09f, top = .6f, gain = 4, level = .5f; } now, want;
    struct Side { float a = 0, b = 0, dc = 0; };

    RUMINATION_IN static float bend (float u) // straight in the middle, flat from 1.5
    {
        u = std::min (1.5f, std::max (-1.5f, u));
        return u - u * u * u * (4.f / 27);
    }
    RUMINATION_IN float one (Side& s, float x) const
    {
        const float in = x * now.gain;
        s.a += (bend (in + now.lean * std::fabs (in)) - s.a) * now.top;
        s.b += (s.a - s.b) * now.top;
        s.dc += (s.b - s.dc) * low;
        return (s.b - s.dc) * now.level;
    }

    Side sides[4];
    double rate = 48000;
    float glide = .002f, low = .003f;
};
} // namespace forehead
