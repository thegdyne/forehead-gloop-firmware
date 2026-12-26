// Stand-ins for what would be patched into the jacks: a DAW has no control voltages.
#pragma once
#include <algorithm>
#include <cmath>

namespace forehead
{
class Signals
{
public:
    static constexpr const char* names[] = { "Nothing", "Slow wave", "Slow wave, turned down", "Chaos", "Chaos, turned down", "Fast wave", "Notes, a volt an octave", "Triggers" };
    static constexpr int count = 8;

    void next (double seconds, const int* kinds, float* out)
    {
        time += seconds;
        for (int k = 0; k < 4; ++k)
        {
            const double s = seconds * .6 / 4, a = x, b = y, c = z;
            x = a + 10 * (b - a) * s;
            y = b + (a * (28 - c) - b) * s;
            z = c + (a * b - 8. / 3 * c) * s;
        }
        const double xy = x * y, chaos[] = { x / 20, y / 26, (z - 25) / 20, (xy / std::sqrt (std::fabs (xy) + 9) - 5.4) / 12 };
        for (int j = 0; j < 4; ++j)
        {
            const double slow = std::sin (time * (.8 + .17 * j) + j * 1.6), wild = std::max (-1., std::min (1., chaos[j]));
            const double v[] = { 0, slow, slow * .2, wild, wild * .2, std::sin (time * 2 * M_PI * (17 + 3 * j)),
                                 notes[((int) std::floor (time * 2) + j) % 8] / 60., std::fmod (time * (1 + .25 * j), 1) < .02 ? 1. : 0. };
            out[j] = (float) v[kinds[j]];
        }
    }

private:
    static constexpr int notes[] = { 0, 3, 7, 12, 10, 7, 5, -5 }; // semitones. 1 is 5 volts, so 60 of them
    double time = 0, x = -8, y = -8, z = 27;
};
} // namespace forehead
