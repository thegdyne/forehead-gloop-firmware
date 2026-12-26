// What the load check plays for a firmware that has no Load.h of its own. Copy firmware/forehead/Load.h to try more.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace
{
struct Player;
struct Load { std::string name; std::function<bool (Player&)> play; };
template <typename P> void begin (P& p)
{
    for (int k = 0; k < 4; ++k) p.gloop.pot (k, .5f);
    p.wait (2);
}
template <typename P = Player> std::vector<Load> list()
{
    return {
        { "SWITCHED ON", [] (Player&) { return true; } },
        { "RECORDING", [] (Player& q) { static_cast<P&> (q).record(); return true; } },
        { "LOOPING", [] (Player& q) { auto& p = static_cast<P&> (q); p.record(); p.wait (2); p.record(); return true; } },
    };
}
} // namespace
