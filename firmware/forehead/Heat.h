// Saturation. Grown from Heat in Noise Engine (github.com/thegdyne/noise-engine, MIT, copyright (c) 2025 Gareth Millar):
// its Tape, Tube and Crunch circuits, one after another on one knob. Tape is soft and rolled off, Tube glows with even
// harmonics, Crunch clips hard. The loud parts stay as loud as they were, so what turns up is the body and the ends of words.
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
        //                                    curve, lean, top end, gain
        static constexpr double circuits[3][4] = { { .4, .3, 8000, 2 }, { .25, .6, 12000, 2.5 }, { .7, .35, 10000, 3 } };
        const double at = std::clamp (drive, 0., 1.) * 2;
        const int k = std::min (1, (int) at);
        const auto mix = [&] (int c) { return circuits[k][c] + (circuits[k + 1][c] - circuits[k][c]) * (at - k); };
        want.curve = (float) mix (0);
        want.lean = (float) (mix (1) * .5);
        want.top = (float) (1 - std::exp (-2 * M_PI * std::min (mix (2), .45 * rate) / rate));
        want.gain = (float) (mix (3) * (1 + 3 * drive) * 1.6);
        const float loud = .22f, u = loud * want.gain;
        want.level = (float) std::pow (10, -.17 * drive) * loud / ((1 - want.curve) * std::tanh (u) + want.curve * std::min (1.f, u));
    }
    RUMINATION_FAST void tick (float* sound, int count, const bool* used) // one sample of each that is used, up to 4
    {
        const auto follow = [&] (float& a, float b) { a += (b - a) * glide; };
        const float before = now.curve;
        follow (now.curve, want.curve);
        same = now.curve == before;
        follow (now.lean, want.lean);
        follow (now.top, want.top);
        follow (now.gain, want.gain);
        follow (now.level, want.level);
        for (int k = 0; k < count; ++k)
            if (used[k]) sound[k] = one (sides[k], sound[k]);
    }

private:
    struct Circuit { float curve = .4f, lean = .09f, top = .6f, gain = 4, level = .5f; } now, want;
    struct Side { double sum = 0; float last = 0, a = 0, b = 0, dc = 0; bool known = false; };

    // The curve, and what it adds up to. Taking the difference of that keeps the harmonics from folding back as wrong notes.
    float shape (float u) const { return (1 - now.curve) * std::tanh (u) + now.curve * std::clamp (u, -1.f, 1.f); }
    double sum (double u) const
    {
        const double a = std::fabs (u);
        return (1 - now.curve) * (a + std::log1p (std::exp (-2 * a)) - M_LN2) + now.curve * (a < 1 ? .5 * u * u : a - .5);
    }
    float one (Side& s, float x) const
    {
        const float in = x * now.gain, u = in + now.lean * std::fabs (in), step = u - s.last;
        float y;
        if (std::fabs (step) > 1e-2f)
        {
            const double here = sum (u);
            y = (float) ((here - (same && s.known ? s.sum : sum (s.last))) / step);
            s.sum = here; // the next sample wants it again
        }
        else y = shape (.5f * (u + s.last));
        s.known = std::fabs (step) > 1e-2f;
        s.last = u;
        s.a += (y - s.a) * now.top;
        s.b += (s.a - s.b) * now.top;
        s.dc += (s.b - s.dc) * low;
        return (s.b - s.dc) * now.level;
    }

    Side sides[4];
    bool same = false;
    double rate = 48000;
    float glide = .002f, low = .003f;
};
} // namespace forehead
