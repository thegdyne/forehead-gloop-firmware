// The effects: Colour, which changes the sound of each head on its own, and then Space, which all the heads share.
// Each is one box with two controls: which, and its one setting, from 0 to 1. The reverbs, delay and Slip are Rumination Lab's,
// from core/library. Tape Echo, Heat and Crush are grown from Noise Engine's.
// The browser sketch runs this very file (sketch/effects.cc).
#pragma once
#include "Crush.h"
#include "Heat.h"
#include "TapeEcho.h"
#include "library/rumination-lab/sound/Echo.h"
#include "library/rumination-lab/sound/Slip.h"
#include "library/rumination-lab/sound/Spaces.h"
#include <algorithm>
#include <cmath>

namespace forehead
{
class Colour
{
public:
    enum Type { heating, crushing, count };
    static constexpr const char* names[count] = { "HEAT", "CRUSH" };
    static constexpr double usual[count] = { .5, .55 };
    static constexpr int heads = 4;
    static double crushHz (double x) { return 500 * std::pow (88.2, x); }

    void prepare (double rate)
    {
        heat.set (amounts[heating]);
        heat.prepare (rate);
        crush.prepare (rate);
        crush.set (crushHz (amounts[crushing]));
        step = (float) (1 / (.012 * rate));
    }
    void set (int newType, double amount)
    {
        type = std::clamp (newType, 0, (int) count - 1);
        amount = std::clamp (amount, 0., 1.);
        if (amount == amounts[type]) return;
        amounts[type] = amount;
        if (type == heating) heat.set (amount); else crush.set (crushHz (amount));
    }
    void process (float* const* sound, int n) // each head's own, in place
    {
        for (int i = 0; i < n; ++i)
        {
            across = std::clamp (across + (type == crushing ? step : -step), 0.f, 1.f); // from one to the other without a gap
            float a[heads], b[heads];
            for (int k = 0; k < heads; ++k) a[k] = b[k] = sound[k][i];
            if (across < 1) heat.tick (a, heads);
            if (across > 0) crush.tick (b, heads);
            for (int k = 0; k < heads; ++k) sound[k][i] = a[k] * (1 - across) + b[k] * across;
        }
    }

private:
    Heat heat;
    Crush crush;
    int type = heating;
    double amounts[count] = { usual[0], usual[1] };
    float across = 0, step = .002f;
};

class Space
{
public:
    enum Type { room, chamber, hall, plate, spring, shimmer, deepSpace, delay, pingPong, tapeEcho, slipping, count };
    static constexpr const char* names[count] = { "ROOM", "CHAMBER", "HALL", "PLATE", "SPRING", "SHIMMER", "DEEP SPACE", "DELAY", "PING PONG", "TAPE ECHO", "SLIP" };
    static constexpr double usual[count] = { .5, .5, .5, .5, .5, .5, .5, .5, .5, .65, .5 };
    static double delaySeconds (double x) { return .06 * std::pow (20., x); } // Delay, Ping Pong and Tape Echo
    static double slipSeconds (double x) { return .02 * std::pow (20., x); }

    void prepare (double rate)
    {
        spaces.prepare (rate);
        echo.prepare (rate);
        tape.set (.3);
        tape.prepare (rate);
        slip.prepare (rate);
        step = (float) (1 / (.012 * rate));
        choose();
    }

    void set (int newType, double newAmount)
    {
        wanted = std::clamp (newType, 0, (int) count - 1); // changes once the old one has faded
        newAmount = std::clamp (newAmount, 0., 1.);
        if (newAmount == amount) return;
        amount = newAmount;
        if (type == wanted) choose();
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (type != wanted && gain <= 0)
            {
                if (const int k = line (type); k >= 0) wiping[k] = 0; // the next time it is picked, its old repeats are gone
                type = wanted;
                wipe (1 << 30);
                choose();
            }
            wipe (64);
            gain = std::clamp (gain + (type == wanted ? step : -step), 0.f, 1.f);
            const float open = type == wanted ? 1.f : 0.f; // nothing new goes into the one that is leaving
            rumination::Frame f { inL[i] * open, inR[i] * open };
            switch (type)
            {
                case delay: case pingPong: f = echo.tick (f); break;
                case tapeEcho: tape.tick (f.left, f.right); break;
                case slipping: f = slip.tick (.5f * (f.left + f.right)); break;
                default: f = spaces.tick (f);
            }
            const float g = gain * trims[type];
            outL[i] = f.left * g;
            outR[i] = f.right * g;
        }
    }

private:
    static constexpr float trims[count] = { 1, 1, 1, 1.8f, 1, 1, 1, 1, 1, 1, .75f }; // so that they come out about as loud as each other on a voice

    static int line (int t) { return t == delay || t == pingPong ? 0 : t == tapeEcho ? 1 : t == slipping ? 2 : -1; }
    void wipe (int samples) // a little at a time once it has gone quiet, or the rest at once if it is wanted again
    {
        for (int k = 0; k < 3; ++k)
        {
            const int length = k == 0 ? echo.length() : k == 1 ? tape.length() : slip.length();
            if (wiping[k] >= length || (samples < length) == (k == line (type))) continue;
            const int n = std::min (samples, length - wiping[k]);
            if (k == 0) echo.wipe (wiping[k], n);
            else if (k == 1) tape.wipe (wiping[k], n);
            else slip.wipe (wiping[k], n);
            wiping[k] += n;
        }
    }
    void choose()
    {
        const double turn = 2 * amount - 1;
        switch (type)
        {
            case delay: case pingPong: echo.set ({ (float) delaySeconds (amount), .5f, type == delay ? 0.f : 1.f, .7f, .15f, false }); break;
            case tapeEcho: tape.set (delaySeconds (amount)); break;
            case slipping: slip.set ({ (float) slipSeconds (amount), .35f, 0.f, .8f, .6f, 0, 4, false }); break;
            default: spaces.set ({ (float) std::pow (2., .5 * turn), (float) std::pow (2., turn), -1.f, .5f, .4f, type + 1, false });
        }
    }

    rumination::Spaces spaces;
    rumination::Echo echo;
    TapeEcho tape;
    rumination::Slip slip;
    int type = hall, wanted = hall, wiping[3] = { 1 << 30, 1 << 30, 1 << 30 };
    double amount = .5;
    float gain = 1, step = .002f;
};
} // namespace forehead
