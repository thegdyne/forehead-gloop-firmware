// Does ForeHead do what BEHAVIOUR.md says? It is played from outside, as a hand plays the module, and everything is measured.
// scripts/check-behaviour.sh runs this for every build. Something new, or changed on purpose, is written in BEHAVIOUR.md and here first.
// Exit 1: they don't agree.
#include "../../../runr/Behaviour.h"
#include "../TheFirmware.h"
#include <algorithm>
#include <memory>
#include <random>

using forehead::Target;
constexpr int kKnobs = runr::kColumns;
static_assert (kKnobs == forehead::kHeads);
static_assert (std::size (forehead::Panel::pageNames) == 5, "a new page: put what its knobs do in control(), and in BEHAVIOUR.md");
static_assert ((int) Target::count == 12, "a new job for the jacks: put it in BEHAVIOUR.md");

struct Value { std::string name; double is; };
struct Control
{
    int index = -1;          // in the list of values. -1: this knob does nothing here
    double low = 0, high = 1;
    int around = 0;          // a list that comes round again has this many in it
    std::vector<int> brings; // what may change with it
};

// The rules every knob keeps. A broken one is told with where it happened
enum Rule { oneWay, bothEnds, letGo, nothingElse, alive, pressed, ruleCount };
const char* const ruleWords[] = {
    "Turning one way never goes back on itself.",
    "Every setting gets to both ends within five turns, and stays there.",
    "Letting go changes nothing, and nor does taking hold again.",
    "A knob changes its own setting and nothing else.",
    "A whole slow turn always does something, unless it is at the end.",
    "A press never changes a value, even one that nudges the knob. On the Outputs page it is meant to.",
};
bool kept[ruleCount] = { true, true, true, true, true, true };
std::map<std::string, int> broken, tried;
void fault (Rule rule, const std::string& what, const std::string& where)
{
    kept[rule] = false;
    if (! broken[what]++) std::printf ("      %s (%s)\n", what.c_str(), where.c_str());
}

struct Rig : runr::Hands<TheFirmware>
{
    double seconds;

    explicit Rig (double howLong) : seconds (howLong) {}
    const forehead::Panel& panel() const { return firmware.inside(); }
    const forehead::State& state() const { return panel().state(); }

    void loop() // record one as long as it was made for
    {
        record();
        for (long left = (long) (seconds * kRate); left > 0; left -= 480) sound (480);
        record();
        for (int i = 0; i < 200; ++i) sound (480);
        wait (300);
    }
    void page (int n) { while (panel().pageNow() != n) setup(); }
    void stepTo (int n) { while (panel().stepNow() != n) press (0); }
    void job (int jack, Target t, int head) // on the Jacks page
    {
        page (1);
        const auto& s = panel().settings();
        while (panel().jackNow() != jack) { count (0, jack > panel().jackNow() ? 1 : -1); wait (60); }
        while (s.to[jack] != t) { count (1, 1); wait (60); }
        while (s.aim[jack] != head) { count (2, 1); wait (60); }
        wait (700);
        page (0);
    }

    std::vector<Value> values() const
    {
        const auto& p = panel();
        const auto& s = p.settings();
        { // if either of these won't compile, there is a new setting: add it below, and to control()
            [[maybe_unused]] const auto& [pan, amount, to, aim] = s;
            [[maybe_unused]] const auto& [pos, z, pitch, back, colour, space, side] = p.headSet (0);
        }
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
                if (resting) fault (letGo, kind (is[k].name) + "changes after the knob is let go", place);
                else if ((int) k == c.index)
                {
                    if (c.around ? std::fmod (by * way + c.around, c.around) > c.around / 2. : by * way < 0) fault (oneWay, kind (is[k].name) + "goes back on itself", place);
                    if (! c.around && (is[k].is < c.low - 1e-9 || is[k].is > c.high + 1e-9)) fault (bothEnds, kind (is[k].name) + "goes past its end", place);
                }
                else if (std::find (c.brings.begin(), c.brings.end(), (int) k) == c.brings.end()) fault (nothingElse, kind (is[k].name) + "changes when it shouldn't", place);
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
            if (std::find (seen.begin(), seen.end(), false) != seen.end()) fault (bothEnds, name + "skips one", place);
            return;
        }
        const double end = way > 0 ? c.high : c.low;
        for (int n = 0; n < 10 && std::fabs (is() - end) > 1e-9; ++n) twist (i, way, 40, 12); // five turns
        if (std::fabs (is() - end) > 1e-9) fault (bothEnds, name + "doesn't get to the end in five turns", place);
        for (int n = 0; n < 3; ++n)
        {
            twist (i, way, n == 1 ? 500 : 40, n == 1 ? 4 : 12);
            if (std::fabs (is() - end) > 1e-9) fault (bothEnds, name + "doesn't stay at the end", place);
        }
        if (! twist (i, -way, 500, 24)) fault (alive, name + "does nothing in a whole slow turn", where (i, -way, 500));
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
            fault (pressed, kind (after[k].name) + "is changed by a press", place);
        }
        ++tried["presses "];
    }
};


void everyKnob (runr::Agreed& agreed)
{
    int session = 0;
    for (const double seconds : { 0., .3, 5., 90. }) // 0: nothing recorded yet
        for (int hand = 0; hand < 2; ++hand)
        {
            std::mt19937 dice ((unsigned) ++session);
            const auto pick = [&] (int n) { return (int) (dice() % (unsigned) n); };
            auto rig = std::make_unique<Rig> (seconds);
            if (seconds > 0) rig->loop();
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
            rig->page (0);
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
    for (int k = 0; k < ruleCount; ++k) agreed.is (kept[k], ruleWords[k]);
    int twists = 0;
    for (const auto& [name, n] : tried) twists += name == "presses " ? 0 : n;
    std::printf ("The knobs: %d kinds of setting, %d twists of the hand and %d presses\n", (int) tried.size() - 1, twists, tried["presses "]);
}

// How far half a turn goes, on a loop of 10 seconds
void theTable (runr::Agreed& agreed)
{
    struct Row { const char* name; int page, presses, knob; double times; bool fromTheLeft; };
    static constexpr Row rows[] = {
        { "Position", 0, 1, 1, 10, false }, { "Size", 0, 0, 1, 10, false }, { "Pitch", 0, 2, 0, 1, false }, { "Direction", 0, 3, 0, 1, true },
        { "Which jack", 1, 0, 0, 1, false }, { "Jack job", 1, 0, 1, 1, false }, { "Jack head", 1, 0, 2, 1, false }, { "Jack amount", 1, 0, 3, 100, true },
        { "Output, side to side", 2, 0, 0, 50, true }, { "Colour amount", 3, 0, 0, 100, false }, { "Which Colour", 3, 1, 0, 1, false },
        { "Colour setting", 3, 2, 0, 100, true }, { "Space amount", 4, 0, 0, 100, false }, { "Which Space", 4, 1, 0, 1, false },
        { "Space setting", 4, 2, 0, 100, true }, { "Record level", -1, 1, 0, 1, true } };
    std::map<std::string, bool> kinds;
    for (const auto& row : rows)
    {
        std::array<double, 3> went {};
        for (size_t k = 0; k < 3; ++k)
        {
            Rig r (row.page < 0 ? 0 : 10);
            if (row.page >= 0) r.loop();
            r.page (std::max (0, row.page));
            for (int n = 0; n < row.presses; ++n) r.press (0);
            if (row.fromTheLeft) for (int n = 0; n < 8; ++n) r.twist (row.knob, -1, 40, 12);
            r.wait (1000);
            const auto c = r.control (row.knob);
            if (c.index < 0) { agreed.fault (std::string (row.name) + " couldn't be measured"); break; }
            const auto is = [&] { return r.values()[(size_t) c.index]; };
            kinds[Rig::kind (is().name)] = true;
            double was = is().is;
            for (int n = 0; n < runr::kHalfTurn; ++n)
            {
                r.count (row.knob, 1);
                r.wait (runr::kHandSpeeds[k] / runr::kHalfTurn);
                const double now = is().is, by = now - was;
                went[k] += (c.around && by < 0 ? by + c.around : by) * row.times;
                was = now;
            }
        }
        agreed.halfTurn (row.name, went);
    }
    for (const auto& [name, n] : tried)
        if (name != "presses " && ! kinds[name]) agreed.fault ("the table has no row for " + name);
}

// Does the sound jump? Every 10 ms a head should have moved on by 10 ms of sound. Anything else is a jump, or its piece going round
struct Jumps { int turning = 0, after = 0, ranOut = 0; double when = 0; };
Jumps listen (int step, double gap, int way)
{
    Rig r (10);
    r.listening = true;
    r.loop();
    r.stepTo (step);
    r.pots (0, .5f, 0, 0);
    if (step == 0 && way < 0) r.twist (1, 1, 80, 14);
    r.wait (400);
    Jumps j;
    const auto& h = r.state().heads[1];
    const double oldEnd = h.end;
    double was = h.at, let = 0;
    bool turning = true;
    const auto look = [&] {
        const double by = h.at - was, most = 480 * std::pow (2., std::abs (r.panel().headSet (1).pitch) / 12.) * 1.3 + 30;
        const bool round = (by < 0 && was > h.end - 3 * most && h.at < h.start + 3 * most) || (by > 0 && was < h.start + 3 * most && h.at > h.end - 3 * most)
                        || (step == 0 && was > h.end); // cut shorter than where it was playing
        const bool ranOut = step == 1 && was > oldEnd - 3 * most && std::fabs (h.at - h.start) < 3 * most; // what was playing came to its end
        if (std::fabs (by) > most && ranOut) ++j.ranOut;
        else if (std::fabs (by) > most && ! round)
        {
            ++(turning ? j.turning : j.after);
            if (! turning) j.when = r.ms - let;
        }
        was = h.at;
    };
    for (int k = 0; k < (int) (900 / gap) + 2; ++k)
    {
        r.count (1, way);
        let = r.ms;
        for (const double until = r.ms + gap; r.ms < until;)
        {
            r.step();
            look();
        }
    }
    turning = false;
    for (int k = 0; k < 80; ++k)
    {
        r.step();
        look();
    }
    return j;
}

void moving (runr::Agreed& agreed)
{
    bool never[4] = { true, true, true, true }, once = true;
    int ranOut = 0;
    for (int step = 0; step < 4; ++step)
        for (const double gap : { 500., 250., 80., 40. })
            for (const int way : { 1, -1 })
            {
                const auto j = listen (step, gap, way);
                never[step] = never[step] && j.turning == 0;
                if (step == 1)
                {
                    once = once && (j.after == 1 || (j.after == 0 && j.ranOut)) && (j.after == 0 || (j.when > 450 && j.when < 700));
                    ranOut += j.ranOut;
                }
                else never[step] = never[step] && j.after == 0;
            }
    agreed.is (never[0], "Turning Size never makes the sound jump, unless the piece is cut shorter than where it is playing. Then it goes round.");
    agreed.is (never[1], "While Position turns, however slowly, the sound carries on.");
    agreed.is (once, "About half a second after Position stops, it plays from the new place, once.");
    agreed.is (ranOut > 0, "If what was playing comes to its end first, it goes round to the new place.");
    agreed.is (never[2], "Turning Pitch never makes the sound jump.");
    agreed.is (never[3], "Turning Direction turns the head round where it is.");

    // No hand is even. Each count comes up to a third early or late
    bool even = true;
    for (int step = 0; step < 2; ++step)
        for (const double half : { 3000., 2000., 1000., 500. })
            for (unsigned seed = 1; seed <= 5; ++seed)
            {
                Rig r (10);
                r.loop();
                r.stepTo (step);
                r.wait (1000);
                std::mt19937 dice (seed);
                const auto value = [&] { return step ? r.panel().headSet (1).pos : r.panel().headSet (1).z; };
                double was = value(), before = 0;
                for (int n = 0; n < runr::kHalfTurn; ++n)
                {
                    r.count (1, 1);
                    r.wait (half / runr::kHalfTurn * (.7 + .6 * (double) (dice() % 1000) / 1000));
                    const double by = value() - was;
                    was = value();
                    if (n > 5 && was + (step ? r.panel().headSet (1).z : 0) < .99 && (by > 2.5 * before || before > 2.5 * by)) even = false;
                    before = by;
                }
            }
    agreed.is (even, "An uneven hand still moves Position and Size evenly.");
}

void recording (runr::Agreed& agreed)
{
    {
        Rig r (3);
        r.listening = true;
        agreed.is (! r.panel().usesLevel(), "Recording is manual to begin with.");
        bool silent = r.heard (500) < 1e-6f;
        r.record();
        r.wait (100);
        agreed.is (r.state().rec, "In manual, Record starts straight away.");
        silent = silent && r.heard (1000) < 1e-6f;
        r.clear (1300);
        agreed.is (! r.state().rec && ! r.state().waiting && r.state().total == 0, "Holding Clear while recording throws it away, and doesn't start another.");
        r.press (2);
        agreed.is (r.panel().usesLevel(), "With nothing recorded, pressing any silver knob changes between manual and threshold.");
        r.gain = 0;
        r.wait (300);
        r.record();
        r.wait (500);
        const bool waits = r.state().waiting && ! r.state().rec;
        r.record();
        r.wait (200);
        agreed.is (! r.state().waiting && ! r.state().rec, "Record again, before a sound comes, stops it waiting.");
        r.record();
        r.wait (300);
        r.gain = .5f;
        r.wait (1500);
        agreed.is (waits && r.state().rec, "In threshold, Record waits for a sound that loud, and the sound starts it.");
        r.record();
        r.wait (600);
        agreed.is (! r.state().rec && r.state().total > 0, "Record again ends the recording, and it loops.");
        r.gain = 0;
        r.pots (.5f, 0, 0, 0);
        const float quiet = r.heard (5000);
        r.gain = .9f;
        silent = silent && quiet > .02f && std::fabs (r.heard (5000) - quiet) < .02f;
        agreed.is (silent, "No live sound passes through, ever.");
        r.pots (0, 0, 0, 0);
        agreed.is (r.heard (1000) < 1e-5f, "A white knob right down is silent.");
    }
    {
        Rig r (5);
        r.press (0);
        r.press (0);
        r.loop();
        const auto& p = r.panel();
        agreed.is (p.stepNow() == 0, "A new loop starts on Size.");
        bool as = p.headSet (0).pos == 0 && p.headSet (0).z == 1;
        for (int i = 1; i < 4; ++i) as = as && p.headSet (i).z < 1;
        agreed.is (as, "Head 1 starts as the whole loop, and heads 2 to 4 as a piece each.");
        r.stepTo (3);
        r.twist (0, -1, 60, 12);
        const bool left = p.headSet (0).back;
        r.twist (0, 1, 60, 12);
        agreed.is (left && ! p.headSet (0).back, "Direction to the left is backwards, and to the right is forwards.");
        r.twist (0, -1, 60, 12);
        r.stepTo (2);
        r.twist (0, 1, 60, 12);
        r.clear (1200);
        r.loop();
        agreed.is (! p.headSet (0).back && p.headSet (0).pitch == 0, "A new recording starts forwards, at pitch 0.");
        std::string order;
        for (int k = 0; k < 5; ++k)
        {
            order += std::to_string (p.stepNow());
            r.press (k % 4);
        }
        agreed.is (order == "01230", "Pressing any silver knob steps all four: Size, Position, Pitch, Direction, and round.");
        r.stepTo (1);
        const double was = p.headSet (0).pos;
        r.twist (0, 1, 40, 6);
        agreed.is (p.headSet (0).pos == was && p.headSet (0).z == 1, "Position does nothing to a head that is the whole loop.");
        r.stepTo (0);
        r.stepTo (1);
        r.twist (1, 1, 40, 12);
        r.twist (1, 1, 40, 12);
        r.twist (1, 1, 40, 12);
        r.twist (1, 1, 40, 12);
        const double end = p.headSet (1).pos + p.headSet (1).z;
        r.stepTo (0);
        const double front = p.headSet (1).pos;
        r.twist (1, 1, 80, 12);
        agreed.is (end > .9999 && p.headSet (1).pos < front && p.headSet (1).pos + p.headSet (1).z > .9999, "Size to the right is always longer. At the end of the loop the piece grows from its front instead, up to the whole loop.");
    }
    {
        Rig r (3);
        r.listening = true;
        r.loop();
        r.gain = 0;
        r.record();
        r.wait (300);
        agreed.is (r.state().single && r.heard (600) < 1e-4f, "With a loop, Record turns looping off and the sound stops.");
        r.record();
        r.wait (100);
        agreed.is (! r.state().single && r.heard (3000) > .02f, "Record again turns looping back on.");
        r.clear (500);
        const bool stays = r.state().total > 0;
        r.clear (1200);
        agreed.is (stays && r.state().total == 0, "Holding Clear for a second empties it. Half a second does nothing.");
        agreed.is (! r.state().rec && ! r.state().waiting, "Clear never starts a recording.");
    }
    {
        Rig r (4);
        r.listening = true;
        r.gain = .02f;
        r.loop();
        r.gain = 0;
        r.pots (.5f, 0, 0, 0);
        const float v = r.heard (4000);
        agreed.is (v > .05f && v < .02f * 8.5f, "A quiet recording is turned up, at most 8 times.");
    }
    {
        Rig r (0);
        r.record();
        for (long n = 0; n < 300l * Rig::kRate + 4800; n += 480) r.sound (480);
        r.wait (300);
        agreed.is (! r.state().rec && r.state().total > 299. * Rig::kRate, "A recording stops by itself at 5 minutes, and loops.");
    }
}

void pages (runr::Agreed& agreed)
{
    {
        Rig r (3);
        r.loop();
        std::string order;
        for (int k = 0; k < 6; ++k)
        {
            order += std::to_string (r.panel().pageNow());
            r.setup();
        }
        agreed.is (order == "012340", "The small button goes to Jacks, Outputs, Colour, Space, and back to playing.");
    }
    bool works = true;
    for (int page = 0; page < 5; ++page)
    {
        Rig r (2);
        r.listening = true;
        r.page (page);
        r.record();
        r.wait (300);
        const bool on = r.state().rec;
        r.record();
        r.wait (400);
        works = works && on && ! r.state().rec && r.state().total > 0 && r.panel().pageNow() == page;
    }
    agreed.is (works, "Record works on every page, and stays on it.");
    {
        Rig r (3);
        r.listening = true;
        r.loop();
        const auto& pan = r.panel().settings().pan;
        agreed.is (pan[0] == 0 && pan[1] == -1 && pan[2] == 1 && pan[3] == 0, "Heads 1 and 4 start in both outputs, 2 in A only and 3 in B only.");
        r.page (2);
        std::string order;
        for (int k = 0; k < 3; ++k)
        {
            r.press (0);
            order += pan[0] < 0 ? "A" : pan[0] > 0 ? "B" : "-";
        }
        agreed.is (order == "AB-", "A press on Outputs goes round A only, B only, both.");
        r.gain = 0;
        r.pots (0, .5f, 0, 0);
        r.wait (300);
        r.heard (2000);
        agreed.is (r.loudA > .02f && r.loudB < 1e-6f, "A head in A only gives exactly nothing in B.");
        r.press (3);
        r.clear (1200);
        const bool outs = pan[3] == 0 && r.state().total > 0;
        r.press (3);
        r.page (0);
        r.clear (1200);
        r.loop();
        agreed.is (pan[3] == -1, "A new recording leaves the outputs as they were.");
        const auto& p = r.panel();
        bool plain = true;
        for (int i = 0; i < 4; ++i) plain = plain && p.headSet (i).colour == 0 && p.headSet (i).space == 0;
        agreed.is (plain, "It starts with no effects.");
        r.page (3);
        order.clear();
        for (int k = 0; k < 4; ++k)
        {
            order += std::to_string (p.effectSet (0).part);
            r.press (0);
        }
        agreed.is (order == "0120", "A press on Colour or Space goes round the amounts, which effect, and its setting.");
        while (p.effectSet (0).part) r.press (0);
        r.count (0, 1);
        r.wait (300);
        const bool least = std::fabs (p.headSet (0).colour - .03) < 1e-9;
        r.count (0, -1);
        r.wait (300);
        agreed.is (least && p.headSet (0).colour == 0, "An amount starts at 3%, and below that is off.");
        r.twist (0, 1, 40, 12);
        r.page (4);
        r.twist (0, 1, 40, 12);
        const bool both = p.headSet (0).space > 0;
        r.clear (1200);
        const bool space = both && p.headSet (0).space == 0 && p.headSet (0).colour > 0;
        agreed.is (outs && space && r.state().total > 0, "Holding Clear on a page resets that page, and nothing else.");
    }
    {
        Rig r (2);
        r.loop();
        r.page (2);
        r.press (0);
        r.page (3);
        r.twist (0, 1, 40, 12);
        r.job (2, Target::pitch, 0);
        char text[512];
        r.firmware.save (text, sizeof (text));
        Rig other (2);
        other.firmware.load (text);
        other.wait (100);
        const auto& s = other.panel().settings();
        agreed.is (s.pan[0] == -1 && s.to[2] == Target::pitch && s.aim[2] == 0 && other.panel().headSet (0).colour == 0, "Outputs and jacks are kept when the power is off. Effects aren't.");
    }
}

void theJacks (runr::Agreed& agreed)
{
    const auto pulse = [] (Rig& r, int j) {
        r.volts[j] = 1;
        r.wait (60);
        r.volts[j] = 0;
        r.wait (60);
    };
    {
        Rig r (3);
        r.loop();
        const auto& s = r.panel().settings();
        bool own = true;
        for (int j = 0; j < 4; ++j) own = own && s.aim[j] == j && s.to[j] == Target::pos && s.amount[j] == .15;
        agreed.is (own, "Each jack starts on its own head's Position, at 15.");
        r.page (1);
        for (int i = 0; i < 4; ++i) r.press (i);
        bool same = r.panel().jackNow() == 0 && r.panel().pageNow() == 1;
        for (int j = 0; j < 4; ++j) same = same && s.aim[j] == j && s.to[j] == Target::pos && s.amount[j] == .15;
        agreed.is (same, "There is nothing to press on the Jacks page.");
        static constexpr double starts[] = { .15, .25, .5, 0, 0, .5, .5, 0, .5, .25, .5, .25 }; // in the order of Target. 0: it has none
        bool as = true;
        for (int k = 0; k < (int) Target::count; ++k)
        {
            const auto now = s.to[0];
            if (starts[(int) now] > 0) as = as && s.amount[0] == starts[(int) now];
            while (s.to[0] == now)
            {
                r.count (1, 1);
                r.wait (150);
            }
        }
        agreed.is (as, "A new job starts at its own amount: POS 15, SIZE and the settings 25, and the rest 50.");
    }
    {
        Rig r (3);
        r.listening = true;
        r.loop();
        r.gain = 0;
        r.job (0, Target::trigger, 0);
        r.pots (.5f, .5f, 0, 0);
        const auto& s = r.state();
        while (s.heads[0].at < Rig::kRate) r.step();
        pulse (r, 0);
        const bool again = s.heads[0].at < Rig::kRate * .3;
        r.wait (3500);
        agreed.is (again && s.heads[0].playing, "With looping on, a trigger plays its head from the start, and it goes on looping.");
        r.record();
        r.wait (200);
        const bool quiet = ! s.heads[0].playing && ! s.heads[1].playing;
        pulse (r, 0);
        const bool mine = s.heads[0].playing && ! s.heads[1].playing;
        r.wait (3400);
        agreed.is (quiet && mine && ! s.heads[0].playing, "With looping off, a trigger plays its own head once.");
        r.trigger();
        agreed.is (s.heads[0].playing && s.heads[1].playing && ! s.rec, "With a loop, a trigger into Rec plays every head from its start, and never records over it.");
    }
    {
        Rig r (2);
        r.listening = true;
        r.trigger();
        r.wait (200);
        const bool on = r.state().rec;
        r.trigger();
        r.wait (300);
        agreed.is (on && ! r.state().rec && r.state().total > 0, "With no loop, a trigger into Rec does what Record does.");
    }
    {
        Rig r (3);
        r.listening = true;
        r.loop();
        r.gain = 0;
        r.job (0, Target::vol, 4);
        const float up = r.heard (3000);
        r.volts[0] = -1;
        r.wait (300);
        agreed.is (up > .1f && r.heard (3000) < up * .2f, "One jack can work any head, or all four.");
    }
    {
        Rig r (3);
        r.listening = true;
        r.loop();
        r.job (1, Target::direction, 1);
        r.volts[1] = 1;
        r.wait (200);
        const bool back = r.state().jacked[1].back;
        r.volts[1] = 0;
        r.wait (200);
        agreed.is (back && ! r.state().jacked[1].back, "DIR turns a head round only while its jack is high.");
        r.job (2, Target::volts, 2);
        r.volts[2] = 1 / runr::kJackVolts;
        r.wait (400);
        agreed.is (std::fabs (r.state().jacked[2].pitch - 12) < .01, "On V/OCT, one volt is one octave.");
        const auto set = r.panel().headSet (0);
        r.volts[0] = .5f;
        r.wait (400);
        agreed.is (r.panel().headSet (0).pos == set.pos && r.panel().headSet (0).z == set.z, "A jack never changes what a knob was set to.");
    }
}

int main (int, char** args)
{
    runr::Agreed agreed (args[1]);
    everyKnob (agreed);
    theTable (agreed);
    moving (agreed);
    recording (agreed);
    pages (agreed);
    theJacks (agreed);
    return agreed.finish();
}
