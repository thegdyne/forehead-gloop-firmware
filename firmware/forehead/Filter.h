// Three filters that start wide open and close as they are turned up: one takes the top off, one takes the bottom out,
// and one closes in from both sides, down to a voice on a telephone. Each head has its own, and they share the resonance,
// which stops short of whistling. The usual state variable filter, solved so that it can be swept quickly.
#pragma once
#include <algorithm>
#include <cmath>

namespace forehead
{
class Filter
{
public:
    enum Kind { low, high, band };
    static constexpr int heads = 4;
    // Where a filter sits when it is closed this far, in hertz. Only the band has two edges.
    static void sits (Kind k, double x, double& edge, double& top)
    {
        edge = k == Kind::low ? 18000 * std::pow (150. / 18000, x) : 20 * std::pow (k == high ? 2500. / 20 : 900. / 20, x);
        top = k == band ? 18000 * std::pow (1500. / 18000, x) : 0;
    }

    void prepare (double newRate, Kind k)
    {
        rate = newRate;
        kind = k;
        glide = 1 - std::exp (-kStep / (.012 * rate));
        damp = wantDamp;
        level = wantLevel;
        clear();
    }
    void clear() // empty, and already where the knobs are
    {
        for (auto& h : side)
        {
            h.a = h.b = {};
            h.closed = h.want;
            tune (h);
            h.g1 = h.to1;
            h.g2 = h.to2;
        }
        at = 0;
    }
    void set (double resonance)
    {
        const double q = .6 * std::pow (11., std::clamp (resonance, 0., 1.)); // .6 to 6.6
        wantDamp = (float) (1 / q);
        wantLevel = (float) std::pow (std::max (1., q), -.4); // a peak is louder, so the rest comes down to meet it
    }
    void close (int i, float amount) { side[i].want = std::clamp (amount, 0.f, 1.f); }

    void tick (float* sound, const bool* used) // one sample of each head that is used
    {
        if (at == 0)
            for (auto& h : side)
            {
                if (h.closed != h.want) // it has somewhere to go
                {
                    h.closed = std::fabs (h.want - h.closed) < 1e-5 ? h.want : h.closed + (h.want - h.closed) * glide;
                    tune (h);
                }
                h.by1 = (h.to1 - h.g1) / kStep;
                h.by2 = (h.to2 - h.g2) / kStep;
            }
        at = (at + 1) % kStep;
        damp += (wantDamp - damp) * .002f;
        level += (wantLevel - level) * .002f;
        for (int i = 0; i < heads; ++i)
        {
            if (! used[i]) continue;
            auto& h = side[i];
            h.g1 += h.by1;
            h.g2 += h.by2;
            const float x = sound[i];
            if (kind == low) sound[i] = level * stage (h.b, stage (h.a, x, h.g1, 1.4f, false), h.g1, damp, false);
            else if (kind == high) sound[i] = level * stage (h.b, stage (h.a, x, h.g1, 1.4f, true), h.g1, damp, true);
            else sound[i] = level * stage (h.b, stage (h.a, x, h.g1, damp, true), h.g2, damp, false);
        }
    }

private:
    static constexpr int kStep = 16;
    struct Memory { float one = 0, two = 0; };
    struct Side { Memory a, b; double closed = 0, want = 0; float g1 = 0, g2 = 0, to1 = 0, to2 = 0, by1 = 0, by2 = 0; };

    float bend (double hz) const { return (float) std::tan (M_PI * std::min (hz, .42 * rate) / rate); }
    void tune (Side& h) const
    {
        double edge = 0, top = 0;
        sits (kind, h.closed, edge, top);
        h.to1 = bend (edge);
        if (kind == band) h.to2 = bend (top);
    }
    static float stage (Memory& m, float x, float g, float k, bool top)
    {
        const float a = 1 / (1 + g * (g + k)), v3 = x - m.two, v1 = a * (m.one + g * v3), v2 = m.two + g * v1;
        m.one = 2 * v1 - m.one;
        m.two = 2 * v2 - m.two;
        return top ? x - k * v1 - v2 : v2;
    }

    Side side[heads];
    Kind kind = low;
    double rate = 48000, glide = .03;
    float damp = 1, wantDamp = 1, level = 1, wantLevel = 1;
    int at = 0;
};
} // namespace forehead
