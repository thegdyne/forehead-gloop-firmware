// For checking that a firmware does what its BEHAVIOUR.md says. Only the checks use this: nothing here goes in a firmware.
// Hands plays a firmware as a hand plays the module. Agreed reads the file, and holds every line and number in it to what was measured.
// It measures from outside, so it doesn't matter how the firmware is written: if what a knob does changes, it is caught.
#pragma once
#include "Knob.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace runr
{
constexpr int kHalfTurn = 12;                                         // counts of the module's knob
constexpr std::array<double, 3> kHandSpeeds { 3000, 1000, 500 };      // half a turn: slow, ordinary, fast, in ms

// The file. A line that starts with "- " is one thing it does. A row of the table is a name, then how far half a turn goes at each speed.
class Agreed
{
public:
    explicit Agreed (const char* file)
    {
        std::ifstream in (file);
        for (std::string line; std::getline (in, line);)
        {
            while (! line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.rfind ("- ", 0) == 0) lines[line.substr (2)] = false;
            if (line.rfind ("| ", 0) != 0 || line.rfind ("| Half a turn", 0) == 0 || line.rfind ("| -", 0) == 0) continue;
            std::vector<std::string> cells;
            for (size_t at = 1; at < line.size();)
            {
                const size_t end = std::min (line.find ('|', at), line.size());
                auto cell = line.substr (at, end - at);
                cell.erase (0, cell.find_first_not_of (' '));
                cell.erase (cell.find_last_not_of (' ') + 1);
                cells.push_back (cell);
                at = end + 1;
            }
            if (cells.size() == 4) rows[cells[0]] = { { cells[1], cells[2], cells[3] }, false };
        }
        if (lines.empty() && rows.empty()) fault ("there is nothing in " + std::string (file));
    }

    void is (bool so, const std::string& what)
    {
        const auto line = lines.find (what);
        if (line == lines.end()) return fault ("this was checked, but the file doesn't say it: " + what);
        line->second = true;
        if (! so) fault ("it doesn't do this: " + what);
    }
    void halfTurn (const std::string& name, const std::array<double, 3>& went)
    {
        const auto row = rows.find (name);
        if (row == rows.end()) return fault ("the table has no row for " + name);
        row->second.seen = true;
        for (size_t k = 0; k < 3; ++k)
        {
            const auto& cell = row->second.cells[k];
            const auto point = cell.find ('.');
            const int places = point == std::string::npos ? 0 : (int) (cell.find_first_not_of ("0123456789", point + 1) == std::string::npos ? cell.size() : cell.find_first_not_of ("0123456789", point + 1)) - (int) point - 1;
            char does[40], says[40];
            std::snprintf (does, sizeof (does), "%.*f", places, went[k]);
            std::snprintf (says, sizeof (says), "%.*f", places, std::strtod (cell.c_str(), nullptr));
            static const char* const speeds[] = { "slow", "ordinary", "fast" };
            if (std::string (does) != says) fault (name + ", a half turn, " + speeds[k] + ": the table says " + cell + ", and it does " + does);
        }
    }
    void fault (const std::string& what) { if (! told[what]++) std::printf ("FAIL  %s\n", what.c_str()); }

    int finish()
    {
        for (const auto& [line, seen] : lines) if (! seen) fault ("nothing checks this line: " + line);
        for (const auto& [name, row] : rows) if (! row.seen) fault ("nothing checks this row: " + name);
        if (told.empty()) std::printf ("It does all %d things it says, and all %d knob movements are as the table has them.\n", (int) lines.size(), (int) rows.size());
        else std::printf ("%d faults. What it does and what BEHAVIOUR.md says have to agree.\n", (int) told.size());
        return told.empty() ? 0 : 1;
    }

private:
    struct Row { std::array<std::string, 3> cells; bool seen; };
    std::map<std::string, bool> lines;
    std::map<std::string, Row> rows;
    std::map<std::string, int> told;
};

template <class F> struct Hands
{
    static constexpr int kRate = 48000;
    F firmware;
    std::vector<float> memory;
    Knob knobs[kColumns];
    double ms = 1000, lastCount[kColumns] = { -1e9, -1e9, -1e9, -1e9 };
    float volts[kColumns] = {}, gain = .3f, loudA = 0, loudB = 0; // volts: 1 stands for kJackVolts
    bool listening = false;                                      // false: too little sound to hear, but quick
    long sample = 0;
    std::vector<float>* tapeA = nullptr; // give it one, and what comes out of A is kept in it

    Hands() : memory (firmware.floatsNeeded (kRate))
    {
        firmware.begin (kRate, memory.data(), 1);
        for (int i = 0; i < kColumns; ++i) firmware.pot (i, .5f);
        wait (100);
    }
    void sound (int n)
    {
        float in[512], a[512], b[512], jacks[16 * kColumns];
        for (int i = 0; i < n; ++i, ++sample) in[i] = gain * (float) (std::sin ((double) sample * .03) * std::pow (std::sin ((double) sample * .0002), 2));
        for (int i = 0; i < 16 * kColumns; ++i) jacks[i] = volts[i % kColumns];
        firmware.play (in, a, b, n, jacks);
        if (tapeA) tapeA->insert (tapeA->end(), a, a + n);
        for (int i = 0; i < n; ++i)
        {
            loudA = std::max (loudA, std::fabs (a[i]));
            loudB = std::max (loudB, std::fabs (b[i]));
        }
    }
    void step()
    {
        ms += 10;
        for (int i = 0; i < kColumns; ++i) knobs[i].tick (firmware, i, ms);
        firmware.tick (ms);
        sound (listening ? 480 : 4);
        if (listening || (long) ms % 100 == 0) firmware.draw (ms);
    }
    void wait (double howLong) { for (const double until = ms + howLong; ms < until;) step(); }
    float heard (double howLong)
    {
        wait (100);
        loudA = loudB = 0;
        wait (howLong);
        return std::max (loudA, loudB);
    }
    void count (int i, int way) // as gloop/main.cpp does it
    {
        knobs[i].perCount = Knob::stride ((unsigned) std::min (1e6, ms - lastCount[i]));
        lastCount[i] = ms;
        knobs[i].count (way);
    }
    void press (int i) { knobs[i].press(); wait (400); }
    void setup() { firmware.setup (true, ms); firmware.setup (false, ms); wait (100); }
    void record() { firmware.record (true, ms); firmware.record (false, ms); wait (50); }
    void trigger() { firmware.trigger (ms); wait (100); }
    void clear (double howLong) { firmware.clear (true, ms); wait (howLong); firmware.clear (false, ms); wait (300); }
    void pots (float a, float b, float c, float d)
    {
        const float v[] = { a, b, c, d };
        for (int i = 0; i < kColumns; ++i) firmware.pot (i, v[i]);
    }
};
} // namespace runr
