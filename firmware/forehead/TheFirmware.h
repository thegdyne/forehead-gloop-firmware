// ForeHead: one recording, four heads. This joins its looper, controls and screen to Runr.
#pragma once
#include "Panel.h"
#include <cstdio>
#include <cstdlib>

class TheFirmware final : public runr::Firmware
{
public:
    static constexpr const char* name = "FOREHEAD";

    size_t floatsNeeded (int rate) const override { return forehead::Looper::floatsNeeded (rate, kSeconds); }
    void begin (int newRate, float* memory, uint32_t seed) override
    {
        rate = newRate;
        looper.init (rate, kSeconds, memory, effects, seed);
        static constexpr float down[runr::kColumns] = {};
        panel.begin (kept, down);
        going = true;
    }

    void play (const float* in, float* outA, float* outB, int n, const float* jacks) override { looper.process (in, outA, outB, n, jacks); }

    void turn (int i, double by, double ms) override { panel.turn (i, by, ms); }
    void click (int i, double ms) override { panel.click (i, ms); }
    void pot (int i, float v) override { panel.volume (i, v); }
    void record (bool down, double) override { if (down) panel.record(); }
    void trigger (double) override { panel.trigger(); }
    void clear (bool down, double ms) override { panel.clear (down, ms); }
    void setup (bool down, double ms) override { if (down) panel.setup (ms); }
    void patched (int i, bool yes) override { panel.patched (i, yes); }
    void remember (int i) override { before[i] = panel.copy (i); }
    void putBack (int i) override { panel.restore (i, before[i]); }

    void tick (double ms) override { panel.tick (ms); }
    const uint8_t* draw (double ms) override { return panel.draw (ms); }
    runr::Lights lights() const override
    {
        runr::Lights l;
        for (int i = 0; i < runr::kColumns; ++i) l.column[i] = panel.lamp (i);
        l.record = panel.recordLamp();
        l.setup = panel.inSetup();
        return l;
    }

    // The outputs, and what each jack does and how much
    void save (char* text, size_t size) const override
    {
        const auto& s = going ? panel.settings() : kept;
        size_t used = 0;
        for (int i = 0; i < runr::kColumns && used < size; ++i)
            used += (size_t) std::snprintf (text + used, size - used, "%d %d %d ", whole (s.pan[i]), whole (s.amount[i]), (int) s.to[i]);
        for (int i = 0; i < runr::kColumns && used < size; ++i) used += (size_t) std::snprintf (text + used, size - used, "%d ", s.aim[i]);
    }
    void load (const char* text) override
    {
        auto s = kept;
        const auto number = [&] (long& one) {
            char* end = nullptr;
            one = std::strtol (text, &end, 10);
            const bool there = end != text;
            text = end;
            return there;
        };
        for (int i = 0; i < runr::kColumns; ++i)
        {
            long v[3];
            for (long& one : v)
                if (! number (one)) return; // not one of ours: leave everything as it was
            s.pan[i] = std::clamp (v[0] / 10000., -1., 1.);
            s.amount[i] = std::clamp (v[1] / 10000., -1., 1.);
            s.to[i] = (forehead::Target) std::clamp (v[2], 0l, (long) forehead::Target::count - 1);
        }
        for (int i = 0; i < runr::kColumns; ++i) // an older one has none of these, and each jack works its own head
            if (long a; number (a)) s.aim[i] = (int) std::clamp (a, 0l, (long) runr::kColumns);
        kept = s;
        if (going) panel.use (kept);
    }

#ifndef RUNR_MODULE // there is no log on the module, and no room to spare
    void describe (char* text, size_t size) const override
    {
        static const char* const steps[] = { "position", "size", "pitch", "direction" };
        const auto& s = panel.state();
        size_t used = 0;
        const auto add = [&] (const char* how, auto... what) { if (used < size) used += (size_t) std::snprintf (text + used, size - used, how, what...); };
        add ("%s, %s, ", forehead::Panel::pageNames[panel.pageNow()], steps[panel.stepNow()]);
        if (s.rec || s.waiting || s.total <= 0) add ("%s", s.rec ? "RECORDING" : s.waiting ? "WAITING" : "EMPTY");
        else add ("LOOPING %.2f s", s.total / rate);
        if (*s.note) add (", says %s", s.note);
        if (s.rec || s.total <= 0) return;
        add (" | %s, %s", forehead::Colour::names[panel.effectNow (0)], forehead::Space::names[panel.effectNow (1)]);
        for (int i = 0; i < runr::kColumns; ++i)
        {
            const auto& h = panel.headSet (i);
            add (" | %d: %.3f s, %.3f s, %d%s%s, colour %.2f, space %.2f", i + 1, h.pos * s.total / rate, h.z * s.total / rate, h.pitch, h.back ? ", back" : "", s.heads[i].playing ? "" : ", waits", h.colour, h.space);
        }
    }

#endif
    const forehead::Panel& inside() const { return panel; } // for its check

private:
    static constexpr int kSeconds = 300;
    static int whole (double v) { return (int) std::lround (v * 10000); }

    forehead::Effects effects;
    forehead::Looper looper;
    forehead::Panel panel { looper };
    forehead::Panel::Settings kept;
    forehead::Panel::Knobful before[runr::kColumns] = {};
    int rate = 48000;
    bool going = false;
};
