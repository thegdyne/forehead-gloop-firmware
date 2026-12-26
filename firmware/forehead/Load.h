// What the load check plays (gloop/load/load.cpp): every effect on all four heads, then every Colour with every Space.
#pragma once
#include "Effects.h"
#include <functional>
#include <string>
#include <vector>

namespace
{
struct Player;
struct Load { std::string name; std::function<bool (Player&)> play; };
template <typename P> void begin (P& p) // four seconds of loop, and all four heads up
{
    for (int k = 0; k < 4; ++k) p.gloop.pot (k, .5f);
    p.wait (3);
    p.record();
    p.wait (2);
    p.record();
    p.quiet = 0;
    p.wait (4); // until the reverb it starts with is at rest
}
template <typename P> bool setUp (P& p, const char* colour, const char* space, bool high)
{
    if (high) // every head two octaves up, which takes four times as much out of the recording
    {
        p.click (0);
        p.click (0);
        p.turnAll (8, 4);
        p.wait (1);
    }
    for (int i = 0; i < 3; ++i) p.menu();
    for (const char* name : { colour, space })
    {
        if (name)
        {
            p.turnAll (6, 5);
            p.click (0);
            if (! p.find (0, name)) return false;
        }
        p.menu();
    }
    return true;
}
template <typename P = Player> std::vector<Load> list()
{
    std::vector<Load> all;
    const auto add = [&] (std::string name, const char* c, const char* s, bool high = false) {
        all.push_back ({ std::move (name), [=] (Player& q) { return setUp (static_cast<P&> (q), c, s, high); } });
    };
    const auto& colours = forehead::Colour::names;
    const auto& spaces = forehead::Space::names;
    add ("LOOPING", nullptr, nullptr);
    add ("LOOPING, 2 OCTAVES UP", nullptr, nullptr, true);
    for (auto c : colours) add (c, c, nullptr);
    for (auto s : spaces) add (s, nullptr, s);
    for (auto c : colours)
        for (auto s : spaces) add (std::string (c) + " + " + s, c, s);
    return all;
}
} // namespace
