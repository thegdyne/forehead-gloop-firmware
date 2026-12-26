// What the load check plays (gloop/load/load.cpp): every effect on all four heads, every Colour with every Space, and then the busiest things a
// pair of hands and four jacks can do to them.
#pragma once
#include "Effects.h"
#include <functional>
#include <string>
#include <vector>

namespace
{
struct Player;
struct Load { std::string name; std::function<bool (Player&)> play; std::function<void (Player&)> during = {}; };
template <typename P> void begin (P& p) // four seconds of loop, and all four heads up
{
    for (int k = 0; k < 4; ++k) p.gloop.pot (k, .5f);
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

    // Two octaves up, something quick in every jack, and a hand on the length
    for (auto s : spaces)
        all.push_back ({ std::string ("BUSY, ") + s, [=] (Player& q) {
            auto& p = static_cast<P&> (q);
            if (! setUp (p, forehead::Colour::names[forehead::Colour::bandPass], s, true)) return false;
            for (int i = 0; i < 4; ++i) p.menu(); // to the Space page, and its setting
            p.click (0);
            p.click (0);
            return p.jacks = true;
        }, [] (Player& q) {
            auto& p = static_cast<P&> (q);
            for (int i = 0; i < 16; ++i) { p.turn (0, i / 4 % 2 ? 3 : -3); p.wait (.1); }
        } });
    for (const int page : { 3, 4 }) // and one effect after another
        all.push_back ({ page == 3 ? "BUSY, CHANGING COLOUR" : "BUSY, CHANGING SPACE", [=] (Player& q) {
            auto& p = static_cast<P&> (q);
            if (! setUp (p, colours[0], spaces[0], false)) return false;
            for (int i = 0; i < page; ++i) p.menu();
            p.click (0);
            return p.jacks = true;
        }, [=] (Player& q) {
            auto& p = static_cast<P&> (q);
            for (int i = 0; i < 60; ++i) { p.turn (0, 1); p.wait (.1); }
        } });
    all.push_back ({ "END OF A 20 S RECORDING", [=] (Player& q) {
        auto& p = static_cast<P&> (q);
        p.gloop.clear (true, 0);
        p.wait (1.5);
        p.gloop.clear (false, 0);
        p.wait (.3);
        p.quiet = 1;
        p.record();
        p.wait (20);
        return true;
    }, [] (Player& q) { auto& p = static_cast<P&> (q); p.record(); p.wait (1); } });
    return all;
}
} // namespace
