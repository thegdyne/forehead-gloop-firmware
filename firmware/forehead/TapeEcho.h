// A worn tape echo. Grown from Tape Echo in Noise Engine (github.com/thegdyne/noise-engine, MIT, copyright (c) 2025 Gareth Millar),
// after the Roland RE-201: every time round, the tape bends the tops over, loses some of its highs and drifts in speed,
// and there is a little spring behind it. Added: lows are lost too, so it thins into mumbling instead of building up to a boom,
// and the tape has worn patches.
#pragma once
#include "library/rumination-lab/sound/Frame.h"
#include "library/timelooper/TickMath.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace forehead
{
class TapeEcho
{
public:
    static constexpr double longest = 1.2;

    void prepare (double newRate)
    {
        rate = newRate;
        for (auto& s : sides)
        {
            s = {};
            s.tape = timelooper::TickLine ((int) ((longest + .03) * rate));
            s.first = timelooper::TickLine ((int) (.032 * rate));
            s.second = timelooper::TickLine ((int) (.024 * rate));
            s.third = timelooper::TickLine ((int) (.050 * rate));
        }
        top = pole (4600);
        bottom = pole (140);
        springTop = pole (4000);
        glide = 1 / (.08 * rate);
        delay = want;
    }
    void set (double seconds)
    {
        want = std::clamp (seconds, .01, longest) * rate;
        if (delay <= 0) delay = want;
    }
    RUMINATION_FAST void tick (float& left, float& right)
    {
        delay += std::clamp ((want - delay) * glide, -.5, .5); // the motor takes a moment, so the pitch bends
        turn (wow, .7);
        turn (drift, .23);
        turn (flutter, 6.3);
        if (--untilPatch <= 0)
        {
            random = random * 1664525u + 1013904223u;
            untilPatch = (int) (rate * (.05 + .25 * (random >> 24) / 255.));
            patch = 1 - .35f * (float) std::pow (((random >> 16) & 255) / 255., 3);
        }
        wear += (patch - wear) * (float) (60 / rate);
        const double sway = rate * (.0011 * std::sin (wow + 1.3 * std::sin (drift)) + .00007 * std::sin (flutter));
        left = one (sides[0], left, delay + sway);
        right = one (sides[1], right, delay + sway * .8);
    }
    int length() const { return sides[0].tape.capacity(); }
    void wipe (int start, int count)
    {
        for (auto& s : sides)
        {
            s.tape.clearRange (start, count);
            s.first.clearRange (start, count);
            s.second.clearRange (start, count);
            s.third.clearRange (start, count);
            s.a = s.b = s.low = s.spring = 0;
        }
    }

private:
    struct Side
    {
        timelooper::TickLine tape { 1 }, first { 1 }, second { 1 }, third { 1 };
        float a = 0, b = 0, low = 0, spring = 0;
    };
    float pole (double hz) const { return (float) (1 - std::exp (-2 * M_PI * hz / rate)); }
    void turn (double& phase, double hz) const
    {
        phase += 2 * M_PI * hz / rate;
        if (phase > 2 * M_PI) phase -= 2 * M_PI;
    }
    static float read (const timelooper::TickLine& line, double at)
    {
        const int k = (int) at;
        const float f = (float) (at - k), a = line.read (k - 2), b = line.read (k - 1), c = line.read (k), d = line.read (k + 1);
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2 * c - .5f * d, c3 = .5f * (d - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    static float allpass (timelooper::TickLine& line, float x, int length, float g)
    {
        const float back = line.read (length - 1), in = x + g * back;
        line.write (in);
        return back - g * in;
    }
    float one (Side& s, float x, double at) const
    {
        float y = read (s.tape, std::max (4., at));
        s.a += (y - s.a) * top;
        s.b += (s.a - s.b) * top;
        s.low += (s.b - s.low) * bottom;
        y = (s.b - s.low) * wear;
        s.tape.write (std::tanh (1.2f * (x + .68f * y)) * .9f);
        // The spring: the three short lines of the original.
        float z = allpass (s.first, y, (int) (.030 * rate), .126f);
        z = allpass (s.second, z, (int) (.022 * rate), .363f);
        z += .45f * s.third.read ((int) (.047 * rate) - 1);
        s.third.write (z);
        s.spring += (z - s.spring) * springTop;
        return y + .3f * s.spring;
    }

    Side sides[2];
    double rate = 48000, delay = 0, want = 0, glide = .0003, wow = 0, drift = 0, flutter = 0;
    float top = .3f, bottom = .02f, springTop = .4f, wear = 1, patch = 1;
    int untilPatch = 0;
    uint32_t random = 7;
};
} // namespace forehead
