// An early sampler: the sound measured only so many times a second, and only so finely. Grown from the Lo-Fi effect in
// Noise Engine (github.com/thegdyne/noise-engine, MIT, copyright (c) 2025 Gareth Millar), which holds the sound still between samples and rounds it off.
//
// What is added is what those machines did to a sound besides:
//  - it is recorded hot, into a converter that flattens the tops, so it uses all the bits there are
//  - nothing is taken out above half the sample rate first, so what is up there folds back down: the aliasing
//  - 12 bits: even steps and nothing smoothing them after, like the drum samplers. Bright and hard
//  - 8 bits: finer steps for quiet sounds than loud ones, and a filter after, like the big keyboards. Warm, with the grit on the loud parts
//  - 4 bits: even steps, bare. Quiet sounds fall through the floor, like a toy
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
    void set (int newBits, double hz)
    {
        bits = newBits;
        step = std::min (1., hz / rate);
        const float levels = std::pow (2.f, (float) (bits - 1));
        fine = levels;
        const double cut = std::min (.45 * rate, .55 * hz);
        smooth = bits == 8 ? (float) (1 - std::exp (-2 * M_PI * cut / rate)) : 1.f;
    }
    void tick (float& left, float& right)
    {
        phase += step;
        const bool due = phase >= 1;
        if (due) phase -= 1;
        const float since = due ? (float) (phase / step) : 0; // how long ago, in host samples: 0 to 1
        left = one (sides[0], left, due, since);
        right = one (sides[1], right, due, since);
    }

private:
    struct Side { float last = 0, held = 0, a = 0, b = 0; };
    static constexpr float hot = 2.8f;

    float one (Side& s, float x, bool due, float since) const
    {
        float out = s.held;
        if (due)
        {
            const float now = convert (hot * (x + (s.last - x) * since));
            out = s.held + (now - s.held) * since; // the step falls part of the way through this sample
            s.held = now;
        }
        s.last = x;
        s.a += (out - s.a) * smooth;
        s.b += (s.a - s.b) * smooth;
        return s.b / hot;
    }
    float convert (float x) const
    {
        const float a = std::fabs (x), top = a < .7f ? a : .7f + .3f * std::tanh ((a - .7f) / .3f);
        if (bits == 8) // companded: as a telephone line or an Emulator does it
        {
            constexpr float mu = 255;
            const float squeezed = std::floor (std::log1p (mu * top) / std::log1p (mu) * (fine - 1) + .5f) / (fine - 1);
            return std::copysign ((std::pow (1 + mu, squeezed) - 1) / mu, x);
        }
        return std::copysign (std::floor (top * (fine - 1) + .5f) / (fine - 1), x);
    }

    Side sides[2];
    double rate = 48000, phase = 0, step = 1;
    float fine = 2048, smooth = 1;
    int bits = 12;
};
} // namespace forehead
