// The controls and the screen: what every knob and button does, and every dot that is drawn.
// Hand it turns, clicks and presses, call tick() then draw() about 30 to 100 times a second.
#pragma once
#include "../../runr/Screen.h"
#include "Looper.h"
#include <cstdio>

namespace forehead
{
class Panel : private runr::Screen
{
public:
    using Screen::H;
    using Screen::W;

    static constexpr const char* kName = "FOREHEAD";

    struct Settings // remembered when the power is off
    {
        double pan[kHeads] = { 0, -1, 1, 0 }, amount[kHeads] = { .15, .15, .15, .15 };
        Target to[kHeads] = {};
        int aim[kHeads] = { 0, 1, 2, 3 }; // which head each jack works. kHeads is all of them
    };

    explicit Panel (Looper& l) : looper (l) {}

    void begin (const Settings& s, const float* volumes)
    {
        kept = s;
        rate = looper.sampleRate();
        for (int q = 0; q < 2; ++q)
        {
            effect[q] = fresh (q);
            tellEffect (q);
        }
        for (int i = 0; i < kHeads; ++i)
        {
            head[i] = i ? HeadSet { i * .25, .125 } : HeadSet {};
            use (i);
            tell (i);
            volume (i, volumes[i]);
        }
        sendThreshold();
        looper.read (now);
    }

    // ---- the controls. ms is a clock in milliseconds that only goes up.
    // by: how far a silver knob moved since last time. 1 is the smallest step, 8 or more is a fast spin.
    void turn (int i, double by, double ms)
    {
        hush (ms);
        touched = i;
        if (page >= colour)
        {
            const int q = page - colour, count = q ? (int) Space::count : (int) Colour::count;
            auto& f = effect[q];
            if (f.part == 0)
            {
                auto& much = q ? head[i].space : head[i].colour;
                const double next = much + by * .006;
                much = next >= kLeast ? std::min (1., next) : by > 0 ? kLeast : 0; // a whisper costs as much as a shout, so there is none
                tell (i);
                return;
            }
            if (f.part == 1)
            {
                if (const int n = steps (i, by / 14)) f.type = ((f.type + n) % count + count) % count;
            }
            else f.setting[f.type] = keep (f.setting[f.type] + by * .004, 0, 1);
            tellEffect (q);
            return;
        }
        if (page == outputs)
        {
            double p = kept.pan[i] + by * .008;
            if ((std::fabs (p) < .02 && std::fabs (kept.pan[i]) >= .02) || p * kept.pan[i] < 0) p = 0;
            kept.pan[i] = keep (p, -1, 1);
            tell (i);
            return;
        }
        if (page == jacks)
        {
            // The first knob picks the jack, and the other three are what it does, to which head, and how much
            const int w = lit;
            if (i == 3)
            {
                if (plain (kept.to[w])) return;
                kept.amount[w] = keep (kept.amount[w] + by * .006, -1, 1);
                tellJack (w);
                return;
            }
            const int n = steps (i, by / 14);
            if (! n) return;
            if (i == 0)
            {
                lit = std::clamp (w + n, 0, kHeads - 1);
                return;
            }
            if (i == 2) kept.aim[w] = around (kept.aim[w] + n, kHeads + 1);
            else
            {
                kept.to[w] = (Target) around ((int) kept.to[w] + n, (int) Target::count);
                kept.amount[w] = starts[(int) kept.to[w]];
            }
            useAt[w] = ms + 500; // it starts half a second after the last turn, so the ones turned past never happen
            return;
        }
        if (isEmpty())
        {
            if (! useThreshold) return;
            decibels = (int) keep (decibels + steps (i, by / 4), -60, -6);
            sendThreshold();
            return;
        }
        if (now.rec) return;

        auto& h = head[i];
        const double seconds = now.total / rate, fast = std::pow (std::min (1., std::fabs (by) / 8), 2), was = h.pos;
        if (step != size) growsBack[i] = false;
        if (step == position)
        {
            if (h.z > .9999)
            {
                std::snprintf (flash, sizeof (flash), "H%d IS THE WHOLE LOOP", i + 1);
                flashAt = ms;
                return;
            }
            h.pos = keep (h.pos + (kRealKnobs ? travel (i, by, ms, 1) : by * (.001 / seconds + fast * .006)), 0, 1 - h.z);
        }
        else if (step == size)
            resize (i, kRealKnobs ? travel (i, by, ms, .6 + .9 * h.z) : by * (.001 / seconds + fast * .045 * h.z));
        else if (step == direction)
        {
            if (const int n = steps (i, by / 10)) h.back = n < 0;
        }
        else
        {
            const int n = steps (i, by / 6);
            if (! n) return;
            h.pitch = (int) keep (h.pitch + n, -24, 24);
        }
        if (step < pitch) look (i, step == size ? 0 : std::fabs (h.pos - was) * now.total, ms);
        // While Position turns, what was playing carries on. When it stops, it plays from its new start, once. Nothing else ever interrupts.
        if (step == position)
        {
            if (hearAt[i] < 0) send (Command::hold, 0, i);
            hearAt[i] = ms + 550; // longer than between two counts of a knob turned slowly, or it would jump at each
        }
        tell (i);
    }

    void click (int i, double ms)
    {
        hush (ms);
        touched = i;
        if (page >= colour)
        {
            auto& f = effect[page - colour];
            f.part = (f.part + 1) % 3; // the amounts, which one, its setting
            for (auto& p : part) p = 0;
        }
        else if (page == outputs)
        {
            auto& p = kept.pan[i];
            p = std::fabs (p) < .02 ? -1 : p < -.99 ? 1 : 0;
            tell (i);
        }
        else if (page == jacks)
        {
            // nothing to press: each knob has its one job
        }
        else if (isEmpty())
        {
            if (now.waiting) return;
            useThreshold = ! useThreshold;
            sendThreshold();
        }
        else if (! now.rec)
        {
            step = (step + 1) % 4;
            for (auto& p : part) p = 0;
        }
    }

    void volume (int i, float v)
    {
        vol[i] = v;
        Command c;
        c.type = Command::vol;
        c.i = (uint8_t) i;
        c.v = v;
        if (! looper.send (c)) oweVolume[i] = true;
    }

    void record() // the button, and a trigger into Rec
    {
        flash[0] = 0;
        mute = "";
        hand = 0; // so that what the press did is on the top line at once
        send (Command::rec);
    }
    void trigger() // into the Rec jack
    {
        flash[0] = 0;
        mute = "";
        send (Command::recJack);
    }
    void clear (bool down, double ms) { hand = std::max (hand, 0.); clearSince = ! down ? -1 : clearSince < 0 ? ms : clearSince; }
    void setup (double ms)
    {
        hush (ms);
        page = (page + 1) % 5;
    }

    // What one knob has set, to put back when a press nudged it.
    struct Effect { int type, part; double setting[Space::count]; };
    struct Knobful { HeadSet head; Settings kept; int decibels; bool growsBack; Effect effect[2]; };
    Knobful copy (int i) const { return { head[i], kept, decibels, growsBack[i], { effect[0], effect[1] } }; }
    void restore (int i, const Knobful& k)
    {
        for (int q = 0; q < 2; ++q)
        {
            effect[q] = k.effect[q];
            tellEffect (q);
        }
        head[i] = k.head;
        kept.pan[i] = k.kept.pan[i];
        std::copy_n (k.kept.amount, kHeads, kept.amount);
        std::copy_n (k.kept.to, kHeads, kept.to);
        std::copy_n (k.kept.aim, kHeads, kept.aim);
        for (int j = 0; j < kHeads; ++j) use (j);
        decibels = k.decibels;
        growsBack[i] = k.growsBack;
        hearAt[i] = -1;
        tell (i);
        send (Command::hear, -1, i);
        sendThreshold();
    }
    void use (const Settings& s)
    {
        kept = s;
        for (int i = 0; i < kHeads; ++i)
        {
            use (i);
            tell (i);
        }
    }

    // Which jacks have something in them. Only the zoom needs to know.
    void patched (int i, bool yes) { inUse[i] = yes; }

    // ---- the clock
    void tick (double ms)
    {
        for (int q = 0; q < 2; ++q)
            if (oweEffect[q]) tellEffect (q);
        for (int i = 0; i < kHeads; ++i)
        {
            if (oweHead[i]) tell (i);
            if (oweJack[i]) tellJack (i);
            if (oweVolume[i]) { oweVolume[i] = false; volume (i, vol[i]); }
            if (useAt[i] >= 0 && ms >= useAt[i]) use (i);
            if (hearAt[i] >= 0 && ms >= hearAt[i])
            {
                if (send (Command::hear, 0, i)) hearAt[i] = -1;
            }
        }
        focus (ms, keep (ms - last, 0, 60));
        last = ms;
        if (clearSince >= 0 && ms - clearSince > 1000)
        {
            clearSince = -1;
            const Settings standard;
            if (page == playing) send (Command::clear);
            else
            {
                if (page >= colour)
                {
                    effect[page - colour] = fresh (page - colour);
                    for (int i = 0; i < kHeads; ++i)
                    {
                        (page == colour ? head[i].colour : head[i].space) = 0;
                        tell (i);
                    }
                    tellEffect (page - colour);
                }
                else for (int i = 0; i < kHeads; ++i)
                {
                    if (page == outputs)
                    {
                        kept.pan[i] = standard.pan[i];
                        tell (i);
                    }
                    else
                    {
                        kept.amount[i] = standard.amount[i];
                        kept.to[i] = standard.to[i];
                        kept.aim[i] = standard.aim[i];
                        use (i);
                    }
                }
                std::snprintf (flash, sizeof (flash), "%s RESET", pageNames[page]);
                flashAt = ms;
            }
        }
    }

    // ---- the screen: W x H dots, 1 is lit
    const uint8_t* draw (double ms)
    {
        looper.read (now);
        if (! *now.note) mute = "";
        if (now.made != made)
        {
            made = now.made;
            for (auto& h : hearAt) h = -1;
            for (int i = 0; i < kHeads; ++i)
            {
                head[i].pos = now.set[i].pos;
                head[i].z = now.set[i].z;
                head[i].pitch = 0;
                head[i].back = false;
                growsBack[i] = false;
            }
            touched = step = 0;
        }
        double from = zoomFrom, span = zoomSpan;
        looper.waveform (now, zoomed, from, span, bins, W);

        wipe();
        if (began < 0) began = ms;
        if (ms - began < 1500 && hand < 0) // which firmware this is, and four heads setting off. Any touch ends it
        {
            large (kName, 14);
            for (int i = 0; i < kHeads; ++i) box (0, 40 + i * 6, W * std::min (1., (ms - began) / (500. + 200 * i)), 3);
            return dots;
        }
        const double held = clearSince < 0 ? 0 : std::min (1., (ms - clearSince) / 1000);
        const char* message = held > .15 ? (page ? "RESET" : "CLEAR") : ms - flashAt < 1200 && *flash ? flash : ! std::strcmp (now.note, mute) ? "" : now.note;
        if (page == playing) drawPlaying (message, now.single && ms - hand > 1200, from, span);
        else drawSetup (message);
        if (held > .15) box (40, 1, 88 * held, 5);
        return dots;
    }

    bool lamp (int i) const { return now.total > 0 && vol[i] > .01f && (! now.single || now.heads[i].playing); }
    bool recordLamp() const { return now.rec || now.waiting; }
    const Settings& settings() const { return kept; }
    bool inSetup() const { return page != playing; }
    const State& state() const { return now; }
    const HeadSet& headSet (int i) const { return head[i]; }
    int stepNow() const { return step; }  // 0 size, 1 position, 2 pitch, 3 direction
    int pageNow() const { return page; }  // 0 playing, 1 jacks, 2 outputs, 3 colour, 4 space
    int effectNow (int q) const { return effect[q].type; } // of Colour, 0, or Space, 1
    const auto& effectSet (int q) const { return effect[q]; }
    int jackNow() const { return lit; }     // the one the Jacks page is changing
    int levelNow() const { return decibels; } // how loud a sound has to be to start a recording
    bool usesLevel() const { return useThreshold; }

    static constexpr const char* pageNames[] = { "PLAYING", "JACKS", "OUTPUTS", "COLOUR", "SPACE" };

private:
    enum { playing, jacks, outputs, colour, space };
    enum { size, position, pitch, direction }; // the order a click goes through them

#ifdef RUNR_MODULE
    static constexpr bool kRealKnobs = true;
#else
    static constexpr bool kRealKnobs = false; // a mouse, or a MIDI controller
#endif
    static constexpr double kLeast = .03; // the least of an effect there is, besides none
    static double keep (double v, double a, double b) { return std::min (b, std::max (a, v)); }
    bool isEmpty() const { return ! page && now.total <= 0 && ! now.rec; }
    void hush (double ms)
    {
        flash[0] = 0;
        mute = now.note;
        hand = ms;
    }
    static Effect fresh (int q)
    {
        Effect f { q ? (int) Space::hall : (int) Colour::heating, 0, {} };
        for (int k = 0; k < (q ? (int) Space::count : (int) Colour::count); ++k) f.setting[k] = q ? Space::usual[k] : Colour::usual[k];
        return f;
    }
    void tellEffect (int q)
    {
        Command c;
        c.type = Command::effect;
        c.i = (uint8_t) q;
        c.kind = effect[q].type;
        c.setting = effect[q].setting[c.kind];
        oweEffect[q] = ! looper.send (c);
    }
    void use (int i) // the jack's job, from now on
    {
        useAt[i] = -1;
        job[i] = kept.to[i];
        goes[i] = kept.aim[i];
        tellJack (i);
    }
    int steps (int i, double by)
    {
        if (part[i] * by < 0) part[i] = 0; // turning back starts from fresh, so it takes as far as it did to get there
        part[i] += by;
        const int n = (int) part[i];
        part[i] -= n;
        return n;
    }
    bool send (Command::Type t, float v = 0, int i = 0)
    {
        Command c;
        c.type = t;
        c.v = v;
        c.i = (uint8_t) i;
        c.made = made;
        return looper.send (c);
    }
    void sendThreshold() { send (Command::threshold, useThreshold ? (float) thresholdLevel() : 0.f); }
    double thresholdLevel() const { return useThreshold ? std::pow (10., decibels / 20.) : 0; }
    void tell (int i)
    {
        Command c;
        c.type = Command::head;
        c.made = made;
        c.i = (uint8_t) i;
        c.set = head[i];
        c.set.pan = kept.pan[i];
        oweHead[i] = ! looper.send (c);
    }
    void tellJack (int i)
    {
        Command c;
        c.type = Command::jack;
        c.i = (uint8_t) i;
        c.jackSet = { job[i], goes[i], amountOf (i) };
        oweJack[i] = ! looper.send (c);
    }
    static int around (int v, int n) { return (v % n + n) % n; }
    static bool plain (Target t) { return t == Target::volts || t == Target::direction || t == Target::trigger; } // it has no amount to set
    bool alive (int j) const { return inUse[j] || now.jack[j] != 0; } // the module can't tell if there is a cable, only that something is coming in
    bool moved (int i, Target a, Target b) const // is a jack moving one of these on that head just now?
    {
        for (int j = 0; j < kHeads; ++j)
            if ((job[j] == a || job[j] == b) && (goes[j] == i || goes[j] == kHeads) && alive (j) && (plain (job[j]) || amountOf (j) != 0)) return true;
        return false;
    }
    HeadSet shownSet (int i) const // what a head's knobs are set to, or where a jack has them just now. The screen shows this
    {
        auto h = head[i];
        const auto& j = now.jacked[i];
        h.pan = kept.pan[i];
        if (moved (i, Target::pos, Target::pos)) h.pos = j.pos;
        if (moved (i, Target::pos, Target::size)) h.z = j.z;
        if (moved (i, Target::pitch, Target::volts)) h.pitch = nearest (j.pitch);
        if (moved (i, Target::direction, Target::direction)) h.back = j.back;
        if (moved (i, Target::pan, Target::pan)) h.pan = j.pan;
        if (moved (i, Target::colour, Target::colour)) h.colour = j.colour;
        if (moved (i, Target::space, Target::space)) h.space = j.space;
        return h;
    }
    double amountOf (int j) const { return std::fabs (kept.amount[j]) < .02 ? 0 : kept.amount[j]; }
    bool worked (int i, Target a, Target b, bool moving) const // is a jack doing one of these to that head?
    {
        for (int j = 0; j < kHeads; ++j)
            if ((job[j] == a || job[j] == b) && (goes[j] == i || goes[j] == kHeads) && (! moving || (inUse[j] && amountOf (j) != 0))) return true;
        return false;
    }
    

    // How far one move of the module's own knob goes, as a part of the loop. A mouse sends many small moves and this few big ones, so they
    // can't share numbers. The speed is evened out, because no hand is. What it comes to is in BEHAVIOUR.md, and the build checks it.
    double travel (int i, double by, double ms, double scale)
    {
        auto& p = pace[i];
        if (ms - p.last > 700) p.speed = 1;
        p.last = ms;
        p.speed += (std::min (8., std::fabs (by)) - p.speed) * .35;
        const double c = (p.speed - 1) / 7, counts = std::max (1., std::fabs (by) / 8);
        return (by < 0 ? -counts : counts) * (.001 * p.speed * rate / now.total + scale * (.006 * c + .042 * c * c * c * c));
    }

    // Size to the right is always longer. At the end of the loop the piece grows from its front instead, until it is the whole loop, and stops.
    void resize (int i, double by)
    {
        auto& h = head[i];
        const double least = std::min (1., 256 / std::max (256., now.total));
        h.z = keep (h.z + by, least, 1);
        const double furthest = 1 - h.z;
        growsBack[i] = h.pos > furthest;
        if (growsBack[i]) h.pos = furthest;
    }

    // ---- the zoom. A piece keeps its place on the screen, so nothing jumps, and a fast spin stays on the whole loop.
    void look (int i, double moved, double ms)
    {
        if (moved > .15 * std::max (4 * head[i].z * now.total, .5 * rate)) lens.fast = ms;
        lens.at = ms;
        lens.want = i;
    }
    void focus (double ms, double dt)
    {
        const double T = now.total;
        auto& z = lens;
        if (T <= 0 || now.rec)
        {
            z.k = 0;
            z.i = -1;
            z.at = -1e9;
        }
        else
        {
            const bool live = ms - z.at < 1200 && ms - z.fast > 250 && z.at > z.fast;
            if (live && z.want != z.i && z.k < .02)
            {
                z.i = z.want;
                z.k = 0;
            }
            if (z.i >= 0)
            {
                const auto& h = head[z.i];
                const bool moved = worked (z.i, Target::pos, Target::size, true);
                const double a = moved ? now.heads[z.i].start : h.pos * T, b = moved ? now.heads[z.i].end : (h.pos + h.z) * T,
                             w = std::max (b - a, 1.), low = .5 * rate;
                const auto middle = [&] { return T - w < 1 ? 0 : a / (T - w) * (T - z.span); };
                if (z.k <= 0)
                {
                    z.span = std::min (T, std::max (4 * w, low));
                    z.from = middle();
                    z.drift = 0;
                }
                else if (step == size && ! moved) // the picture holds still and only the edge moves, until it has to widen or close in
                {
                    const double fix = growsBack[z.i] ? b : a, g = (fix - z.from) / z.span;
                    double n = keep (z.span, std::max (w / .75, low), std::max (w / .08, low));
                    if (fix == a && b < T - 1) n = std::max (n, w / std::max (.05, .97 - g));
                    if (fix == b) n = std::max (n, w / std::max (.05, g));
                    n = std::min (T, n);
                    z.from = keep (fix - g * n, 0, T - n);
                    z.span = n;
                    z.drift = z.from - middle();
                }
                else
                {
                    z.span = std::min (T, keep (z.span, std::max (w / .75, low), std::max (w / .08, low)));
                    z.drift *= std::exp (-dt / 90);
                    z.from = keep (middle() + z.drift, 0, T - z.span);
                }
                const bool on = live && z.want == z.i && (z.k > 0 ? z.span < T * .95 : z.span < T * .7);
                z.k = keep (z.k + (on ? dt : -dt) / 220, 0, 1);
            }
        }
        zoomed = z.k > 0;
        if (zoomed)
        {
            const double e = z.k * z.k * (3 - 2 * z.k);
            zoomSpan = T * std::pow (z.span / T, e);
            zoomFrom = T - z.span < 1 ? 0 : z.from * (T - zoomSpan) / (T - z.span);
        }
    }

    // ---- drawing
    static int nearest (double v) { return (int) std::floor (v + .5); }
    static void time (double s, char* o, size_t n)
    {
        if (s >= 60)
        {
            const int c = (int) std::floor (std::fmod (s, 60) * 100 + 1e-4);
            std::snprintf (o, n, "%d:%02d.%02d", (int) (s / 60), c / 100, c % 100);
        }
        else if (s >= 1 || s == 0)
        {
            int c = nearest (s * 100);
            if (std::fma (s, 100., .5 - c) < 0) --c; // s * 100 can round up to a half that isn't there
            std::snprintf (o, n, "%d.%02dS", c / 100, c % 100);
        }
        else std::snprintf (o, n, "%dMS", nearest (s * 1000));
    }
    int meter (double v) const { return (int) keep (nearest ((20 * std::log10 (std::max (v, 1e-5)) + 60) / 60 * 127), 0, 127); }

    void drawPlaying (const char* message, bool single, double from, double span)
    {
        char t[24];
        const double seconds = now.total / rate;
        if (*message) text (message, 0, 0);
        else if (now.rec)
        {
            if (now.left <= 30) std::snprintf (t, sizeof (t), "RECORDING  %dS LEFT", (int) std::ceil (now.left));
            text (now.left <= 30 ? t : "RECORDING", 0, 0);
        }
        else if (now.waiting) text ("WAITING FOR SOUND", 0, 0);
        else if (now.total <= 0) text (useThreshold ? "EMPTY  THRESHOLD" : "EMPTY", 0, 0);
        else if (single)
        {
            text ("LOOP OFF", 1, 0);
            right ("REC TO LOOP", 0);
            flip (0, 0, W, 8);
        }
        else
        {
            static const char* const names[] = { "SIZE", "POSITION", "PITCH", "DIRECTION" };
            std::snprintf (t, sizeof (t), "%s %d", names[step], touched + 1);
            text (t, 1, 0);
            const auto h = shownSet (touched);
            if (step == direction) std::snprintf (t, sizeof (t), h.back ? "BACKWARD" : "FORWARD");
            else if (step == pitch) std::snprintf (t, sizeof (t), h.pitch > 0 ? "+%d" : "%d", h.pitch);
            else time ((step == position ? h.pos : h.z) * seconds, t, sizeof (t));
            right (t, 0);
            flip (0, 0, W, 8);
        }

        if (now.total <= 0 && ! now.rec)
        {
            const int m = meter (now.level);
            box (0, 20, W, 1);
            box (0, 36, W, 1);
            box (0, 23, m, 11);
            if (useThreshold)
            {
                const int x = meter (thresholdLevel());
                box (x - 1, 16, 3, 25);
                if (m > x) box (x, 23, 1, 11, 0);
                std::snprintf (t, sizeof (t), "%dDB", decibels);
            }
            large (useThreshold ? t : "MANUAL", 47);
        }
        else if (now.rec)
        {
            for (int i = 0; i < W; ++i)
            {
                const int a = nearest (std::min (1.f, bins[i]) * 13);
                box (i, 25 - a, 2, 2 * a + 1);
            }
            time (seconds, t, sizeof (t));
            large (t, 47);
        }
        else drawLoop (from, span);
    }

    void drawLoop (double from, double span)
    {
        const double T = now.total;
        const auto whole = [&] (double q) { return q / T * W; };
        const auto seen = [&] (double q) { return (q - from) / span * W; };
        for (int i = 0; i < W; ++i)
        {
            const int a = nearest (std::min (1.f, bins[i]) * 15);
            box (i, 25 - a, 1, 2 * a + 1);
        }
        {
            const auto& o = now.heads[touched];
            const int a = (int) std::floor (seen (o.start)), b = std::max (a + 2, nearest (seen (o.end))), left = std::max (0, a), stop = std::min (W, b);
            if (o.end - o.start < T && stop > left) flip (left, 9, stop - left, 33);
            const int p = (int) keep (std::floor (seen (o.at)), a, b - 1);
            if (o.playing && p >= 0 && p < W)
                for (int y = 9; y < 42; y += 2) dots[y * W + p] ^= 1;
            if (span < T * .98) box (std::floor (whole (from)), 42, std::max (3, nearest (span / T * W)), 1); // the part in view
        }
        for (int i = 0; i < kHeads; ++i)
        {
            const auto& o = now.heads[i];
            const int y = 44 + i * 5, a = (int) std::min (126., std::floor (whole (o.start))), b = std::max (a + 2, nearest (whole (o.end))),
                      p = (int) keep (std::floor (whole (o.at)), a, b - 1);
            for (int x = 0; x < W; x += 4) dot (x, y + 1);
            box (a, y, b - a, 3);
            if (vol[i] > .01f && o.playing)
            {
                if (b - a > 4) box (p, y, 1, 3, 0);
                dot (p, y - 1);
                dot (p, y + 3);
            }
            else if (vol[i] <= .01f && b - a > 2) box (a + 1, y + 1, b - a - 2, 1, 0); // hollow: turned down
            const auto h = shownSet (i);
            if (h.colour > .01) // teeth along the top for Colour, and along the bottom for Space
                for (int x = a + 1; x < b; x += 2) dot (x, y, 0);
            if (h.space > .01)
                for (int x = a + 1; x < b; x += 2) dot (x, y + 2, 0);
        }
    }

    void drawSetup (const char* message)
    {
        char t[24];
        if (*message) text (message, 0, 0);
        else
        {
            text (pageNames[page], 1, 0);
            if (now.rec)
            {
                std::memcpy (t, "REC ", 4);
                time (now.total / rate, t + 4, sizeof (t) - 4);
            }
            else std::snprintf (t, sizeof (t), now.waiting ? "WAITING" : now.single ? "LOOP OFF" : "%d/4", page);
            right (t, 0);
            flip (0, 0, W, 8);
        }
        if (page >= colour)
        {
            drawEffect (page - colour);
            return;
        }
        if (page == jacks)
        {
            drawJacks (*message);
            return;
        }
        for (int i = 0; i < kHeads; ++i)
        {
            const int x = i * 32;
            std::snprintf (t, sizeof (t), "%d", i + 1);
            middle (t, i, 11);
            for (int k = 1; k < 31; k += 3) dot (x + k, 39);
            box (x + 15, 34, 1, 11);
            const double p = shownSet (i).pan;
            const int n = nearest (std::fabs (p) * 100);
            middle (n < 2 ? "BOTH" : p < 0 ? "A" : "B", i, 22);
            box (x + 15 + nearest (p * 14) - 2, 36, 5, 7);
            if (n < 2) *t = 0;
            else if (n > 99) std::snprintf (t, sizeof (t), "ONLY");
            else std::snprintf (t, sizeof (t), "%d%%", n);
            middle (t, i, 52);
        }
    }

    static constexpr const char* jobNames[] = { "POS", "SIZE", "PITCH", "V/OCT", "DIR", "VOL", "PAN", "TRIG", "C.AMT", "C.SET", "S.AMT", "S.SET" };
    static constexpr const char* jobWords[] = { "POSITION", "SIZE", "PITCH", "1V PER OCTAVE", "DIRECTION", "VOLUME", "PANNING", "TRIGGER", "COLOUR AMOUNT", "COLOUR SETTING", "SPACE AMOUNT", "SPACE SETTING" };
    // Where each job starts, with 5 volts in the jack: POS moves by 15% of the loop, SIZE doubles, PITCH goes up an octave, PAN goes from the middle to B
    static constexpr double starts[] = { .15, .25, .5, .15, .15, .5, .5, .15, .5, .25, .5, .25 };

    // All four jacks, with the one being changed lit, and that one in words underneath
    void drawJacks (bool message)
    {
        static const char* const titles[] = { "JACK", "DOES", "HEAD", "BY" };
        char t[32];
        if (! message)
        {
            box (0, 0, W, 9, 0);
            for (int c = 0; c < kHeads; ++c) middle (titles[c], c, 0);
        }
        for (int j = 0; j < kHeads; ++j)
        {
            const int y = 11 + j * 9, much = nearest (amountOf (j) * 100);
            std::snprintf (t, sizeof (t), "%d", j + 1);
            middle (t, 0, y);
            middle (jobNames[(int) kept.to[j]], 1, y);
            std::snprintf (t, sizeof (t), all (j) ? "ALL" : "%d", kept.aim[j] + 1);
            middle (t, 2, y);
            std::snprintf (t, sizeof (t), kept.to[j] == Target::volts ? "1V" : kept.to[j] == Target::direction ? "GATE" : kept.to[j] == Target::trigger ? "START" : much > 0 ? "+%d" : "%d", much);
            middle (t, 3, y);
            if (j == lit) flip (0, y - 1, W, 9);
        }
        const bool fixed = plain (kept.to[lit]);
        const double a = amountOf (lit);
        const int l = nearest (a * 62);
        for (int k = 1; k < W; k += 3) dot (k, 50);
        if (! fixed)
        {
            box (63, 48, 1, 5);
            if (l) box (l > 0 ? 64 : 64 + l, 49, std::abs (l), 3);
        }
        if ((fixed || a != 0) && alive (lit)) box (63 + nearest (now.jack[lit] * (fixed ? 1 : a) * 61) - 1, 47, 3, 7);
        if (now.rec)
        {
            std::memcpy (t, "REC ", 4);
            time (now.total / rate, t + 4, sizeof (t) - 4);
        }
        else std::snprintf (t, sizeof (t), now.waiting ? "WAITING FOR SOUND" : all (lit) ? "%s ALL" : "%s HEAD %d", jobWords[(int) kept.to[lit]], kept.aim[lit] + 1);
        text (t, (W - (int) std::strlen (t) * 6) / 2 + 1, 56);
    }
    bool all (int j) const { return kept.aim[j] >= kHeads || kept.to[j] == Target::colourSetting || kept.to[j] == Target::spaceSetting; }

    static void thousands (double f, char* o, size_t n, const char* unit) // 4400 is 4.4. The module's printf can't do a fraction
    {
        const int tenths = std::clamp (nearest (f / 100), 0, 9999);
        std::snprintf (o, n, "%d.%d%s", tenths / 10, tenths % 10, unit);
    }
    static void hertz (double f, char* o, size_t n)
    {
        if (f < 1000) std::snprintf (o, n, "%d", nearest (f));
        else if (f < 9950) thousands (f, o, n, "K");
        else std::snprintf (o, n, "%dK", nearest (f / 1000));
    }
    void drawEffect (int q)
    {
        char t[32], v[16];
        const auto& f = effect[q];
        const char* const name = q ? Space::names[f.type] : Colour::names[f.type];
        text (name, 2, 11, 2);

        bool moving = false; // a jack is on the setting
        for (int i = 0; i < kHeads; ++i)
            moving = moving || (job[i] == (q ? Target::spaceSetting : Target::colourSetting) && std::fabs (kept.amount[i]) >= .02 && alive (i));
        const double x = moving ? now.setting[q] : f.setting[f.type];
        const char* what = "LENGTH";
        if (q ? f.type < Space::delay : f.type != Colour::crushing) std::snprintf (v, sizeof (v), "%d%%", nearest (x * 100));
        else if (q) std::snprintf (v, sizeof (v), "%dMS", nearest ((f.type < Space::slipping ? Space::delaySeconds (x) : Space::slipSeconds (x)) * 1000));
        else if (const double hz = Colour::crushHz (x); hz < 1000) std::snprintf (v, sizeof (v), "%dHZ", nearest (hz));
        else thousands (hz, v, sizeof (v), "KHZ");
        if (q) what = f.type < Space::delay ? "LENGTH" : "TIME";
        else what = f.type == Colour::heating ? "DRIVE" : f.type == Colour::crushing ? "RATE" : "RESONANCE";
        std::snprintf (t, sizeof (t), "%s %s", what, v);
        text (t, 2, 29);
        if (f.part == 1) flip (0, 10, (int) std::strlen (name) * 12 + 2, 17);
        if (f.part == 2) flip (0, 28, (int) std::strlen (t) * 6 + 3, 9);

        for (int i = 0; i < kHeads; ++i)
        {
            const int left = i * 32 + 1;
            const auto h = shownSet (i);
            const double much = q ? h.space : h.colour;
            const int p = nearest (much * 100);
            const auto centred = [&] (const char* s, int y) { text (s, left + (int) std::floor ((30 - (int) std::strlen (s) * 6) / 2.), y); };
            double low = 0, high = 0;
            const bool filter = ! q && p > 0 && Colour::sits (f.type, much, low, high); // shown as where it sits, not how far it is turned
            if (filter && high > 0)
            {
                hertz (high, t, sizeof (t));
                centred (t, 42);
            }
            else
            {
                box (left, 42, 29, 8);
                box (left + 1, 43, 27, 6, 0);
                box (left + 2, 44, nearest (much * 25), 4);
            }
            if (filter) hertz (low, t, sizeof (t));
            else std::snprintf (t, sizeof (t), p < 1 ? "OFF" : "%d%%", p);
            centred (t, 54);
        }
        if (f.part == 0) flip (0, 40, W, 24);
    }

    Looper& looper;
    State now;
    Settings kept;
    HeadSet head[kHeads];
    Target job[kHeads] = {}; // what each jack is doing. kept.to is what it has been set to
    int goes[kHeads] = {}, lit = 0; // and to which head. lit is the jack being changed
    bool oweJack[kHeads] = {};
    Effect effect[2] = {};
    struct { double speed = 1, last = -1e9; } pace[kHeads];
    bool growsBack[kHeads] = {}; // Size is moving its front, not its end
    struct { int i = -1, want = -1; double span = 0, k = 0, from = 0, drift = 0, at = -1e9, fast = -1e9; } lens;
    double part[kHeads] = {}, hearAt[kHeads] = { -1, -1, -1, -1 }, useAt[kHeads] = { -1, -1, -1, -1 }, hand = -1e9, zoomFrom = 0, zoomSpan = 0, last = 0, flashAt = -1e9, clearSince = -1, began = -1;
    float vol[kHeads] = {}, bins[W] = {};
    bool oweHead[kHeads] = {}, oweVolume[kHeads] = {}, oweEffect[2] = {}, inUse[kHeads] = {};
    bool useThreshold = false, zoomed = false;
    int rate = 48000, decibels = -36, step = 0, page = 0, touched = 0, made = 0;
    char flash[32] = "";
    const char* mute = "";
};
} // namespace forehead
