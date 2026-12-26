// An early sampler: the sound measured only so many times a second, and only so finely. Grown from the Lo-Fi effect in
// Noise Engine (github.com/thegdyne/noise-engine, MIT, copyright (c) 2025 Gareth Millar), which holds the sound still between samples and rounds it off.
//
// What is added is the best of what those machines did to a sound besides:
//  - it is recorded hot, into a converter that flattens the tops, so it uses all the bits there are
//  - nothing is taken out above half the sample rate first, so what is up there folds back down: the aliasing
//  - 4 bits, for the crunch, with nothing smoothing the steps after, so it stays bright
//  - the steps are finer for quiet sounds than loud ones, as in the 8-bit keyboards, so the ends of words don't fall through the floor
// The moments it samples at fall between the host's own, so the only fizz is the machine's.
#pragma once
#include <algorithm>
#include <cmath>

namespace forehead
{
class Crush
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        phase = 0;
        for (auto& s : sides) s = {};
    }
    void set (double hz) { step = std::min (1., hz / rate); }
    void tick (float* sound, int count) // one sample of each, up to 4
    {
        phase += step;
        const bool due = phase >= 1;
        if (due) phase -= 1;
        const float since = due ? (float) (phase / step) : 0; // how long ago, in host samples: 0 to 1
        for (int k = 0; k < count; ++k) sound[k] = one (sides[k], sound[k], due, since);
    }

private:
    struct Side { float last = 0, held = 0; };
    static constexpr float hot = 2.8f, bend = 8, levels = 7; // 7 up, 7 down and nothing: 4 bits

    static float one (Side& s, float x, bool due, float since)
    {
        float out = s.held;
        if (due)
        {
            const float now = convert (hot * (x + (s.last - x) * since));
            out = s.held + (now - s.held) * since; // the step falls part of the way through this sample
            s.held = now;
        }
        s.last = x;
        return out / hot;
    }
    static float convert (float x)
    {
        const float a = std::fabs (x), top = a < .7f ? a : .7f + .3f * std::tanh ((a - .7f) / .3f);
        const float code = std::floor (std::log1p (bend * top) / std::log1p (bend) * levels + .5f) / levels;
        return std::copysign ((std::pow (1 + bend, code) - 1) / bend, x);
    }

    Side sides[4];
    double rate = 48000, phase = 0, step = 1;
};
} // namespace forehead
