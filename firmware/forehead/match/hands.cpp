// Do the knobs behave in a hand? It turns every knob on every page the way a hand turns a real one: about half a turn, let go, take hold
// again. Slowly, quickly and in between, on loops from very short to long, from wherever the last turn left things. The sketch and the
// firmware can do the same wrong thing, and only this would notice. The rules:
//   1. Turning one way never goes back.          4. Nothing else changes.
//   2. It gets to both ends, and stays there.    5. No turn of a whole circle does nothing, unless it is at the end.
//   3. Letting go changes nothing.               6. A press changes no value, even one that nudges the knob.
// Exit 1: a rule was broken.
#include "../../../runr/Knob.h"
#include "../TheFirmware.h"
#include <array>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using forehead::Target;
constexpr int kRate = 48000, kKnobs = runr::kColumns;
static_assert (kKnobs == forehead::kHeads);

struct Value { std::string name; double is; };
struct Control
{
    int index = -1;          // in the list of values. -1: this knob does nothing here
    double low = 0, high = 1;
    int around = 0;          // a list that comes round again has this many in it
    std::vector<int> brings; // what may change with it
};

std::map<std::string, int> broken; // how often, so that one fault is told once
std::map<std::string, int> tried;
void fault (const std::string& what, const std::string& where)
{
    if (! broken[what]++) std::printf ("FAIL  %s (%s)\n", what.c_str(), where.c_str());
}

struct Rig
{
    TheFirmware firmware;
    std::vector<float> memory;
    runr::Knob knobs[kKnobs];
    double ms = 1000, seconds, lastCount[kKnobs] = { -1e9, -1e9, -1e9, -1e9 };
    float volts[kKnobs] = {};
    long sample = 0;

    explicit Rig (double howLong) : memory (firmware.floatsNeeded (kRate)), seconds (howLong)
    {
        firmware.begin (kRate, memory.data(), 1);
        for (int i = 0; i < kKnobs; ++i) firmware.pot (i, .5f);
        wait (100);
    }
    const forehead::Panel& panel() const { return firmware.inside(); }

    void sound (int n)
    {
        float in[512], a[512], b[512], jacks[16 * kKnobs];
        for (int i = 0; i < n; ++i, ++sample) in[i] = .3f * (float) (std::sin ((double) sample * .03) * std::pow (std::sin ((double) sample * .0002), 2));
        for (int i = 0; i < 16 * kKnobs; ++i) jacks[i] = volts[i % kKnobs];
        firmware.play (in, a, b, n, jacks);
    }
    void step()
    {
        ms += 10;
        for (int i = 0; i < kKnobs; ++i) knobs[i].tick (firmware, i, ms);
        firmware.tick (ms);
        sound (4); // enough for it to hear what the controls say
        if ((long) ms % 100 == 0) firmware.draw (ms);
    }
    void wait (double howLong) { for (const double until = ms + howLong; ms < until;) step(); }
    void record()
    {
        firmware.record (true, ms);
        firmware.record (false, ms);
        wait (50);
        for (long left = (long) (seconds * kRate); left > 0; left -= 480) sound (480);
        firmware.record (true, ms);
        firmware.record (false, ms);
        for (int i = 0; i < 200; ++i) sound (480);
        wait (300);
    }
    void press (int i)
    {
        knobs[i].press();
        wait (400);
    }
    void setup()
    {
        firmware.setup (true, ms);
        firmware.setup (false, ms);
        wait (100);
    }
    void count (int i, int way) // as gloop/main.cpp does it
    {
        knobs[i].perCount = runr::Knob::stride ((unsigned) std::min (1e6, ms - lastCount[i]));
        lastCount[i] = ms;
        knobs[i].count (way);
    }

    std::vector<Value> values() const
    {
        const auto& p = panel();
        const auto& s = p.settings();
        std::vector<Value> v;
        const auto each = [&] (const char* name, auto&& what) { for (int i = 0; i < kKnobs; ++i) v.push_back ({ name + std::to_string (i + 1), (double) what (i) }); };
        each ("Size ", [&] (int i) { return p.headSet (i).z; });
        each ("Position ", [&] (int i) { return p.headSet (i).pos; });
        each ("Pitch ", [&] (int i) { return p.headSet (i).pitch; });
        each ("Direction ", [&] (int i) { return ! p.headSet (i).back; });
        each ("Output ", [&] (int i) { return s.pan[i]; });
        each ("Colour amount ", [&] (int i) { return p.headSet (i).colour; });
        each ("Space amount ", [&] (int i) { return p.headSet (i).space; });
        each ("Jack job ", [&] (int i) { return (int) s.to[i]; });
        each ("Jack head ", [&] (int i) { return s.aim[i]; });
        each ("Jack amount ", [&] (int i) { return s.amount[i]; });
        v.push_back ({ "Jack picked", (double) p.jackNow() });
        v.push_back ({ "Record level", (double) p.levelNow() });
        for (int q = 0; q < 2; ++q)
        {
            v.push_back ({ q ? "Which Space" : "Which Colour", (double) p.effectNow (q) });
            for (int k = 0; k < (int) forehead::Space::count; ++k)
                v.push_back ({ std::string (q ? "Space" : "Colour") + " setting, effect " + std::to_string (k), p.effectSet (q).setting[k] });
        }
        return v;
    }
    Control control (int i) const // what this knob should change, just now
    {
        const auto& p = panel();
        const auto& h = p.headSet (i);
        const double total = p.state().total;
        constexpr int size = 0, position = 4, pitch = 8, direction = 12, output = 16, amount = 20, job = 28, aim = 32, jackAmount = 36, picked = 40, level = 41, effects = 42,
                      one = 1 + (int) forehead::Space::count;
        const int page = p.pageNow(), w = p.jackNow();
        if (page == 0 && total <= 0) return p.usesLevel() ? Control { level, -60, -6, 0, {} } : Control {};
        if (page == 0) switch (p.stepNow())
        {
            case 0: return { size + i, 256 / total, 1, 0, { position + i } }; // it may have to begin sooner to get longer
            case 1: return h.z > .9999 ? Control {} : Control { position + i, 0, 1 - h.z, 0, {} };
            case 2: return { pitch + i, -24, 24, 0, {} };
            default: return { direction + i, 0, 1, 0, {} };
        }
        if (page == 1)
        {
            if (i == 0) return { picked, 0, kKnobs - 1, 0, {} };
            if (i == 1) return { job + w, 0, 0, (int) Target::count, { jackAmount + w } }; // each job has an amount it starts with
            if (i == 2) return { aim + w, 0, 0, kKnobs + 1, {} };
            const auto t = p.settings().to[w];
            return t == Target::volts || t == Target::direction || t == Target::trigger ? Control {} : Control { jackAmount + w, -1, 1, 0, {} };
        }
        if (page == 2) return { output + i, -1, 1, 0, {} };
        const int q = page - 3, first = effects + q * one;
        switch (p.effectSet (q).part)
        {
            case 0: return { amount + 4 * q + i, 0, 1, 0, {} };
            case 1: return { first, 0, 0, q ? (int) forehead::Space::count : (int) forehead::Colour::count, {} };
            default: return { first + 1 + p.effectNow (q), 0, 1, 0, {} };
        }
    }
    std::string where (int i, int way, double gap) const
    {
        char t[160];
        std::snprintf (t, sizeof (t), "%s page, knob %d, to the %s, %s, a loop of %.1f s", forehead::Panel::pageNames[panel().pageNow()], i + 1, way > 0 ? "right" : "left",
                       gap > 300 ? "slowly" : gap > 80 ? "steadily" : "quickly", panel().state().total / kRate);
        return t;
    }

    static std::string kind (const std::string& name) { return name.substr (0, name.find_last_not_of ("0123456789 ", name.find_first_of ("0123456789,") - 1) + 1) + ' '; }

    // One twist of the hand, and letting go. False if nothing moved
    bool twist (int i, int way, double gap, int counts)
    {
        const auto c = control (i);
        const auto place = where (i, way, gap);
        const auto start = values();
        auto was = start;
        const auto look = [&] (bool resting) {
            const auto is = values();
            for (size_t k = 0; k < is.size(); ++k)
            {
                const double by = is[k].is - was[k].is;
                if (by == 0) continue;
                if (resting) fault (kind (is[k].name) + "changes after the knob is let go", place);
                else if ((int) k == c.index)
                {
                    if (c.around ? std::fmod (by * way + c.around, c.around) > c.around / 2. : by * way < 0) fault (kind (is[k].name) + "goes back on itself", place);
                    if (! c.around && (is[k].is < c.low - 1e-9 || is[k].is > c.high + 1e-9)) fault (kind (is[k].name) + "goes past its end", place);
                }
                else if (std::find (c.brings.begin(), c.brings.end(), (int) k) == c.brings.end()) fault (kind (is[k].name) + "changes when it shouldn't", place);
            }
            was = is;
        };
        for (int n = 0; n < counts; ++n)
        {
            count (i, way);
            wait (gap);
            look (false);
        }
        wait (40);
        look (false);
        wait (600);
        look (true);
        if (c.index >= 0) ++tried[kind (start[(size_t) c.index].name)];
        return c.index >= 0 && was[(size_t) c.index].is != start[(size_t) c.index].is;
    }

    // All the way one way, and on past it. Then a slow turn back has to do something
    void toTheEnd (int i, int way)
    {
        const auto c = control (i);
        if (c.index < 0) return;
        const auto is = [&] { return values()[(size_t) c.index].is; };
        const auto name = kind (values()[(size_t) c.index].name);
        const auto place = where (i, way, 40);
        if (c.around)
        {
            std::vector<bool> seen ((size_t) c.around);
            for (int n = 0; n < c.around * 20; ++n)
            {
                twist (i, way, 40, 1);
                seen[(size_t) is()] = true;
            }
            if (std::find (seen.begin(), seen.end(), false) != seen.end()) fault (name + "skips one", place);
            return;
        }
        const double end = way > 0 ? c.high : c.low;
        for (int n = 0; n < 10 && std::fabs (is() - end) > 1e-9; ++n) twist (i, way, 40, 12); // five turns
        if (std::fabs (is() - end) > 1e-9) fault (name + "doesn't get to the end in five turns", place);
        for (int n = 0; n < 3; ++n)
        {
            twist (i, way, n == 1 ? 500 : 40, n == 1 ? 4 : 12);
            if (std::fabs (is() - end) > 1e-9) fault (name + "doesn't stay at the end", place);
        }
        if (! twist (i, -way, 500, 24)) fault (name + "does nothing in a whole slow turn", where (i, -way, 500));
    }

    void pressIt (int i, int nudge)
    {
        const auto before = values();
        const auto place = where (i, 1, 40);
        wait (400);
        if (nudge)
        {
            count (i, nudge);
            wait (50);
        }
        press (i);
        const auto after = values();
        for (size_t k = 0; k < after.size(); ++k)
        {
            if (after[k].is == before[k].is || (panel().pageNow() == 2 && after[k].name.starts_with ("Output"))) continue; // there, a press is what sets it
            fault (kind (after[k].name) + "is changed by a press", place);
        }
        ++tried["presses "];
    }
};

int main()
{
    int session = 0;
    for (const double seconds : { 0., .3, 5., 90. }) // 0: nothing recorded yet
        for (int hand = 0; hand < 2; ++hand)
        {
            std::mt19937 dice ((unsigned) ++session);
            const auto pick = [&] (int n) { return (int) (dice() % (unsigned) n); };
            auto rig = std::make_unique<Rig> (seconds);
            if (seconds > 0) rig->record();
            else rig->press (0); // so that a knob sets the level
            for (auto& v : rig->volts) v = hand % 2 ? (float) pick (200) / 100.f - 1 : 0.f;

            // Anything, in any order
            for (int n = 0; n < 60; ++n)
            {
                const int what = pick (10), i = pick (kKnobs);
                if (what == 0) rig->setup();
                else if (what <= 2) { if (seconds > 0 || rig->panel().pageNow()) rig->pressIt (i, pick (3) - 1); }
                else for (int k = 0, way = pick (2) ? 1 : -1, far = 1 + pick (6), gap = std::array { 500, 120, 40, 20 }[(size_t) pick (4)]; k < far; ++k)
                    rig->twist (i, way, gap, 3 + pick (12));
            }
            // Then every knob on every page, from there to both ends
            for (int page = 0; page < 5; ++page)
            {
                const int steps = page == 0 ? (seconds > 0 ? 4 : 1) : page >= 3 ? 3 : 1;
                for (int s = 0; s < steps; ++s)
                {
                    for (int i = 0; i < kKnobs; ++i)
                        for (const int way : { hand & 1 ? 1 : -1, hand & 1 ? -1 : 1 }) rig->toTheEnd (i, way);
                    if (steps > 1) rig->pressIt (pick (kKnobs), pick (3) - 1);
                }
                rig->setup();
            }
        }
    if (! broken.empty())
    {
        std::printf ("The knobs: %d rules broken\n", (int) broken.size());
        return 1;
    }
    int twists = 0;
    for (const auto& [name, n] : tried) twists += name == "presses " ? 0 : n;
    std::printf ("The knobs: %d kinds of setting, %d twists of the hand and %d presses. All behave.\n", (int) tried.size() - 1, twists, tried["presses "]);
    return 0;
}
