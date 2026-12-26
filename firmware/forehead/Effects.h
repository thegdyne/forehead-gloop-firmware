// The effects: Colour, which changes the sound of each head on its own, and then Space, which all the heads share.
// Each is one box with two controls: which, and its one setting, from 0 to 1. The reverbs, delay and Slip are Rumination Lab's,
// from library. Tape Echo, Heat and Crush are grown from Noise Engine's. The filters are this firmware's own.
// The browser sketch runs this very file (sketch/effects.cc).
#pragma once
#include "Crush.h"
#include "Filter.h"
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
    enum Type { heating, crushing, lowPass, highPass, bandPass, count };
    static constexpr const char* names[count] = { "HEAT", "CRUSH", "LOW PASS", "HIGH PASS", "BAND PASS" };
    static constexpr double usual[count] = { .5, .55, .35, .35, .35 };
    static constexpr int heads = 4;
    static double crushHz (double x) { return 500 * std::pow (88.2, x); }
    // Heat and Crush are mixed in by a head's amount. A filter replaces the sound, and the amount is how far it closes.
    static float mix (int type, float amount) { return type < lowPass ? amount : std::min (1.f, amount * 20); }

    static bool sits (int type, double amount, double& edge, double& top) // true for a filter
    {
        if (type >= lowPass) Filter::sits ((Filter::Kind) (type - lowPass), amount, edge, top);
        return type >= lowPass;
    }

    void prepare (double rate)
    {
        heat.set (amounts[heating]);
        heat.prepare (rate);
        crush.prepare (rate);
        crush.set (crushHz (amounts[crushing]));
        for (int k = lowPass; k < count; ++k)
        {
            filter[k - lowPass].set (amounts[k]);
            filter[k - lowPass].prepare (rate, (Filter::Kind) (k - lowPass));
        }
        step = (float) (1 / (.012 * rate));
        rest = (int) (.15 * rate);
        for (int& d : down) d = rest;
    }
    void set (int newType, double amount)
    {
        type = std::clamp (newType, 0, (int) count - 1);
        amount = std::clamp (amount, 0., 1.);
        if (amount == amounts[type]) return;
        amounts[type] = amount;
        if (type == heating) heat.set (amount);
        else if (type == crushing) crush.set (crushHz (amount));
        else filter[type - lowPass].set (amount);
    }
    void process (float* const* sound, const float* turned, int n) // each head's own, in place, and how far each is turned up
    {
        bool used[heads]; // a head that is turned down is left out, once it has faded
        for (int k = 0; k < heads; ++k)
        {
            down[k] = turned[k] > 0 ? 0 : std::min (down[k] + n, rest);
            used[k] = down[k] < rest;
            for (auto& f : filter) f.close (k, turned[k]);
        }
        for (int i = 0; i < n; ++i)
        {
            float in[heads], sum[heads] = {}, all = 0;
            for (int k = 0; k < heads; ++k) in[k] = sound[k][i];
            for (int t = 0; t < count; ++t) // from one to the other without a gap
            {
                if (t == type && t >= lowPass && share[t] <= 0) filter[t - lowPass].clear();
                share[t] = std::clamp (share[t] + (t == type ? step : -step), 0.f, 1.f);
                if (share[t] <= 0) continue;
                float a[heads];
                for (int k = 0; k < heads; ++k) a[k] = in[k];
                if (t == heating) heat.tick (a, heads, used);
                else if (t == crushing) crush.tick (a, heads, used);
                else filter[t - lowPass].tick (a, used);
                for (int k = 0; k < heads; ++k) sum[k] += a[k] * share[t];
                all += share[t];
            }
            for (int k = 0; k < heads; ++k) sound[k][i] = sum[k] / all;
        }
    }

private:
    Heat heat;
    Crush crush;
    Filter filter[3];
    int type = heating;
    double amounts[count] = { usual[0], usual[1], usual[2], usual[3], usual[4] };
    float share[count] = { 1 }, step = .002f;
    int down[heads] = {}, rest = 7200;
};

// Two samples into one and back again, with nothing above a quarter of the rate: five allpasses, in two lanes.
class Half
{
public:
    RUMINATION_IN float down (float first, float second) { return .5f * (lane (0, second) + lane (1, first)); }
    RUMINATION_IN void up (float x, float& first, float& second)
    {
        first = lane (0, x);
        second = lane (1, x);
    }

private:
    RUMINATION_IN float lane (int from, float x)
    {
        for (int k = from; k < 5; k += 2)
        {
            const float y = (x - out[k]) * by[k] + in[k];
            in[k] = x;
            out[k] = y;
            x = y;
        }
        return x;
    }
    static constexpr float by[5] = { .0829473570f, .285641118f, .519643574f, .729134762f, .910330669f };
    float in[5] = {}, out[5] = {};
};

class Space
{
public:
    enum Type { room, chamber, hall, plate, shimmer, deepSpace, delay, pingPong, tapeEcho, slipping, count };
    static constexpr const char* names[count] = { "ROOM", "CHAMBER", "HALL", "PLATE", "SHIMMER", "DEEP SPACE", "DELAY", "PING PONG", "TAPE ECHO", "SLIP" };
    static constexpr double usual[count] = { .5, .5, .5, .5, .5, .5, .5, .5, .65, .5 };
    static double delaySeconds (double x) { return .06 * std::pow (20., x); } // Delay, Ping Pong and Tape Echo
    static double slipSeconds (double x) { return .02 * std::pow (20., x); }

    // light: the reverbs run at half the rate, for about half the work. What they lose is above 11 kHz, and the dry sound loses nothing.
    void prepare (double rate, bool lighter = kLight)
    {
        light = lighter;
        for (auto& h : halves) h = {};
        second = false;
        spaces.prepare (light ? rate / 2 : rate);
        echo.prepare (rate);
        tape.set (.3);
        tape.prepare (rate);
        slip.prepare (rate);
        step = (float) (1 / (.012 * rate));
        rest = (int) (3 * rate);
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

    RUMINATION_FAST void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            // Nothing in, and nothing out for longer than any of them can wait: there is nothing to work out
            if (inL[i] != 0 || inR[i] != 0 || type != wanted || gain < 1) still = 0;
            else if (still >= rest)
            {
                outL[i] = outR[i] = 0;
                wipe (64);
                continue;
            }
            if (gain <= 0 && (leaving || type != wanted)) // from one to the other
            {
                if (! leaving)
                    if (const int k = line (type); k >= 0) wiping[k] = 0; // the next time it is picked, its old repeats are gone
                leaving = true;
                outL[i] = outR[i] = 0;
                if (const int k = line (wanted); k >= 0 && wiping[k] < length (k))
                {
                    wipe (k, 256);
                    continue;
                }
                leaving = false;
                type = wanted;
                choose();
                continue;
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
                default: f = light ? half (f) : spaces.tick (f);
            }
            const float g = gain * trims[type];
            outL[i] = f.left * g;
            outR[i] = f.right * g;
            still = std::fabs (f.left) + std::fabs (f.right) > 1e-7f ? 0 : still + 1;
        }
    }

private:
    static constexpr float trims[count] = { 1, 1, 1, 1.8f, 1, 1, 1, 1, 1, .75f }; // so that they come out about as loud as each other on a voice

    static int line (int t) { return t == delay || t == pingPong ? 0 : t == tapeEcho ? 1 : t == slipping ? 2 : -1; }
    int length (int k) const { return k == 0 ? echo.length() : k == 1 ? tape.length() : slip.length(); }
    void wipe (int k, int samples)
    {
        const int n = std::min (samples, length (k) - wiping[k]);
        if (n <= 0) return;
        if (k == 0) echo.wipe (wiping[k], n);
        else if (k == 1) tape.wipe (wiping[k], n);
        else slip.wipe (wiping[k], n);
        wiping[k] += n;
    }
    void wipe (int samples) // a little at a time once it has gone quiet
    {
        for (int k = 0; k < 3; ++k)
            if (k != line (type)) wipe (k, samples);
    }
    RUMINATION_IN rumination::Frame half (rumination::Frame f)
    {
        const auto out = second ? later : now;
        if (! second) before = f;
        else
        {
            const auto wet = spaces.tick ({ halves[0].down (before.left, f.left), halves[1].down (before.right, f.right) });
            halves[2].up (wet.left, now.left, later.left);
            halves[3].up (wet.right, now.right, later.right);
        }
        second = ! second;
        return out;
    }
    void choose()
    {
        const double turn = 2 * amount - 1;
        switch (type)
        {
            case delay: case pingPong: echo.set ({ (float) delaySeconds (amount), .5f, type == delay ? 0.f : 1.f, .7f, .15f, false }); break;
            case tapeEcho: tape.set (delaySeconds (amount)); break;
            case slipping: slip.set ({ (float) slipSeconds (amount), .35f, 0.f, .8f, .6f, 0, 4, false }); break;
            default: spaces.set ({ (float) std::pow (2., .5 * turn), (float) std::pow (2., turn), -1.f, .5f, .4f, type < shimmer ? type + 1 : type + 2, false }); // the library's Spring is left out: too heavy for the module
        }
    }

#ifdef RUNR_MODULE
    static constexpr bool kLight = true;
#else
    static constexpr bool kLight = false;
#endif
    rumination::Spaces spaces;
    Half halves[4]; // left and right in, left and right out
    rumination::Frame before {}, now {}, later {};
    bool light = kLight, second = false;
    rumination::Echo echo;
    TapeEcho tape;
    rumination::Slip slip;
    int type = hall, wanted = hall, wiping[3] = { 1 << 30, 1 << 30, 1 << 30 };
    double amount = .5;
    float gain = 1, step = .002f;
    int still = 0, rest = 1 << 30; // samples since anything was heard, and how many are enough
    bool leaving = false;
};
} // namespace forehead
