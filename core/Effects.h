// The effects: Rumination Lab's reverbs, delay and Slip, from core/library, and Crush, as one box with two controls.
// One plays at a time. The browser sketch runs this very file (sketch/effects.cc).
#pragma once
#include "Crush.h"
#include "library/rumination-lab/sound/Echo.h"
#include "library/rumination-lab/sound/Slip.h"
#include "library/rumination-lab/sound/Spaces.h"
#include <algorithm>
#include <cmath>

namespace forehead
{
class Effects
{
public:
    static constexpr int count = 13;
    static constexpr const char* names[count] = { "ROOM", "CHAMBER", "HALL", "PLATE", "SPRING", "SHIMMER", "SPACE", "DELAY", "PING PONG", "SLIP", "CRUSH 12", "CRUSH 8", "CRUSH 4" };
    static constexpr int firstDelay = 7, slipType = 9, firstCrush = 10;

    void prepare (double rate)
    {
        spaces.prepare (rate);
        echo.prepare (rate);
        slip.prepare (rate);
        crush.prepare (rate);
        step = (float) (1 / (.012 * rate));
        choose();
    }

    // length: 0 to 1. A reverb's is half to twice its own, a delay's is its time,
    // and a crush's is how many times a second it samples.
    void set (int newType, double newLength)
    {
        newType = std::clamp (newType, 0, count - 1);
        newLength = std::clamp (newLength, 0., 1.);
        if (newType != wanted) wanted = newType; // changes once the old one has faded
        if (newLength != length)
        {
            length = newLength;
            if (type == wanted) choose();
        }
    }
    static double delaySeconds (double length) { return .06 * std::pow (20., length); }
    static double crushHz (double length) { return 500 * std::pow (88.2, length); }
    static double slipSeconds (double length) { return .02 * std::pow (20., length); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (type != wanted && gain <= 0)
            {
                if (repeats (type)) wiping[type == slipType] = 0; // the next time it is picked, its old repeats are gone
                type = wanted;
                if (repeats (type)) wipe (1 << 30);
                choose();
            }
            wipe (64);
            gain = std::clamp (gain + (type == wanted ? step : -step), 0.f, 1.f);
            const float open = type == wanted ? 1.f : 0.f; // nothing new goes into the one that is leaving
            const rumination::Frame in { inL[i] * open, inR[i] * open };
            const auto wet = type < firstDelay ? spaces.tick (in) : type < slipType ? echo.tick (in)
                             : type == slipType ? slip.tick (.5f * (in.left + in.right)) : crushed (in);
            const float g = gain * trims[type];
            outL[i] = wet.left * g;
            outR[i] = wet.right * g;
        }
    }

private:
    static constexpr float trims[count] = { 1, 1, 1, 1.8f, 1, 1, 1, 1, 1, .75f, 1, 1, 1 }; // so that they come out about as loud as each other on a voice

    static bool repeats (int t) { return t >= firstDelay && t < firstCrush; }
    rumination::Frame crushed (rumination::Frame f)
    {
        crush.tick (f.left, f.right);
        return f;
    }
    void wipe (int samples)
    {
        for (int k = 0; k < 2; ++k)
        {
            const int length = k ? slip.length() : echo.length();
            const bool playing = repeats (type) && (type == slipType) == (k == 1);
            if (wiping[k] >= length || (playing && samples < length)) continue;
            const int n = std::min (samples, length - wiping[k]);
            if (k) slip.wipe (wiping[k], n); else echo.wipe (wiping[k], n);
            wiping[k] += n;
        }
    }
    void choose()
    {
        if (type < firstDelay)
        {
            const double turn = 2 * length - 1;
            spaces.set ({ (float) std::pow (2., .5 * turn), (float) std::pow (2., turn), -1.f, .5f, .4f, type + 1, false });
        }
        else if (type < slipType) echo.set ({ (float) delaySeconds (length), .5f, type == firstDelay ? 0.f : 1.f, .7f, .15f, false });
        else if (type >= firstCrush) crush.set (type == firstCrush ? 12 : type == firstCrush + 1 ? 8 : 4, crushHz (length));
        else slip.set ({ (float) slipSeconds (length), .35f, 0.f, .8f, .6f, 0, 4, false });
    }

    rumination::Spaces spaces;
    rumination::Echo echo;
    rumination::Slip slip;
    Crush crush;
    int type = 2, wanted = 2;
    double length = .5;
    float gain = 1, step = .002f;
    int wiping[2] = { 1 << 30, 1 << 30 };
};
} // namespace forehead
