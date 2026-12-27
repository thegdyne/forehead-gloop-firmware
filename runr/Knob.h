// A real knob that turns for ever and can be pressed: on a MIDI controller, or on the module.
// It works out how fast it is being turned, and sees to it that a press never nudges what it sets.
#pragma once
#include "Firmware.h"
#include <algorithm>
#include <cstdlib>

namespace runr
{
class Knob
{
public:
    // How far one count of the module's own knobs goes, from the milliseconds since the last. There are about 24 in a turn: two a second is the
    // smallest step, and a spin covers ground
    static double stride (unsigned between) { return std::clamp (500. / std::max (1u, between), 1., 8.); }

    double perCount = 1; // how far one count goes. A knob with clicks has few counts in a turn, so it needs more

    void count (int n) { waiting += n; } // clockwise is more
    void press() { pressed = true; }

    void tick (Firmware& firmware, int i, double ms)
    {
        if (pressed)
        {
            pressed = false;
            if (ms - began < 150 && std::abs (turned) <= 4) firmware.putBack (i);
            began = -1e9;
            waiting = 0;
            quietUntil = ms + 250;
            firmware.click (i, ms);
        }
        if (ms < quietUntil)
        {
            waiting = 0;
            return;
        }
        if (! waiting || ms - last < 20) return;
        if (ms - last > 150)
        {
            firmware.remember (i);
            began = ms;
            turned = 0;
        }
        last = ms;
        turned += waiting;
        firmware.turn (i, waiting * perCount, ms);
        angle += waiting * perCount * 3;
        waiting = 0;
    }
    double angle = 0; // for drawing it

private:
    int waiting = 0, turned = 0;
    bool pressed = false;
    double last = -1e9, began = -1e9, quietUntil = -1e9;
};
} // namespace runr
