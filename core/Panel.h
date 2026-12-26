// The controls and the screen: what every knob and button does, and every dot that is drawn.
// Hand it turns, clicks and presses, call tick() then draw() about 30 to 100 times a second.
#pragma once
#include "Letters.h"
#include "Looper.h"
#include <cstdio>

namespace forehead
{
class Panel
{
public:
    static constexpr int W = 128, H = 64;

    struct Settings // remembered when the power is off
    {
        double pan[kHeads] = { 0, -1, 1, 0 }, amount[kHeads] = { .15, .15, .15, .15 };
        Target to[kHeads] = {};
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
            job[i] = kept.to[i];
            head[i] = i ? HeadSet { i * .25, .125 } : HeadSet {};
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
                much = keep (much + by * .006, 0, 1);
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
            saved (i);
            return;
        }
        if (page == jacks)
        {
            if (kept.to[i] == Target::volts || kept.to[i] == Target::trigger) return; // nothing to set
            kept.amount[i] = keep (kept.amount[i] + by * .006, -1, 1);
            saved (i);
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
        if (step != size) edge[i].trimming = false;
        if (step == position)
        {
            if (h.z > .9999)
            {
                std::snprintf (flash, sizeof (flash), "H%d IS THE WHOLE LOOP", i + 1);
                flashAt = ms;
                return;
            }
            h.pos = keep (h.pos + by * (.001 / seconds + fast * .006), 0, 1 - h.z);
        }
        else if (step == size)
            resize (i, by * (.001 / seconds + fast * .045 * h.z), ms);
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
            hearAt[i] = ms + 200;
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
            saved (i);
        }
        else if (page == jacks)
        {
            kept.to[i] = (Target) (((int) kept.to[i] + 1) % (int) Target::count);
            useAt[i] = ms + 500; // it starts half a second after the last click, so the ones clicked past never happen
            changed = true;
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
        send (Command::rec);
    }
    void clear (bool down, double ms) { clearSince = ! down ? -1 : clearSince < 0 ? ms : clearSince; }
    void setup (double ms)
    {
        hush (ms);
        page = (page + 1) % 5;
    }

    // What one knob has set, to put back when a press nudged it.
    struct Effect { int type, part; double setting[Space::count]; };
    struct Knobful { HeadSet head; double pan, amount; int decibels, stopped; bool trimming; Effect effect[2]; };
    Knobful copy (int i) const { return { head[i], kept.pan[i], kept.amount[i], decibels, edge[i].stopped, edge[i].trimming, { effect[0], effect[1] } }; }
    void restore (int i, const Knobful& k)
    {
        for (int q = 0; q < 2; ++q)
        {
            effect[q] = k.effect[q];
            tellEffect (q);
        }
        head[i] = k.head;
        kept.pan[i] = k.pan;
        kept.amount[i] = k.amount;
        decibels = k.decibels;
        edge[i].stopped = k.stopped;
        edge[i].trimming = k.trimming;
        hearAt[i] = -1;
        tell (i);
        send (Command::hear, -1, i);
        sendThreshold();
    }
    void use (const Settings& s)
    {
        kept = s;
        for (int i = 0; i < kHeads; ++i) use (i);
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
                        saved (i);
                    }
                    else
                    {
                        kept.amount[i] = standard.amount[i];
                        kept.to[i] = standard.to[i];
                        use (i);
                        changed = true;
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
                edge[i].trimming = false;
            }
            touched = step = 0;
        }
        double from = zoomFrom, span = zoomSpan;
        looper.waveform (now, zoomed, from, span, bins, W);

        std::memset (dots, 0, sizeof (dots));
        const double held = clearSince < 0 ? 0 : std::min (1., (ms - clearSince) / 1000);
        const char* message = held > .15 ? (page ? "RESET" : "CLEAR") : ms - flashAt < 1200 && *flash ? flash : ! std::strcmp (now.note, mute) ? "" : now.note;
        const bool showing = ! *message && ! now.rec && now.total > 0;
        const bool someWait = showing && waiters (ms) && ms - hand > 1500;
        if (page == playing) drawPlaying (message, someWait, from, span);
        else drawSetup (message);
        if (held > .15) box (40, 1, 88 * held, 5);
        return dots;
    }

    bool lamp (int i) const { return now.total > 0 && vol[i] > .01f; }
    bool recordLamp() const { return now.rec || now.waiting; }
    const Settings& settings() const { return kept; }
    bool settingsChanged() { const bool c = changed; changed = false; return c; } // save them when this is true and the page is closed
    bool inSetup() const { return page != playing; }
    const State& state() const { return now; }
    const HeadSet& headSet (int i) const { return head[i]; }
    int stepNow() const { return step; }  // 0 position, 1 size, 2 pitch, 3 direction
    int pageNow() const { return page; }  // 0 playing, 1 jacks, 2 outputs, 3 colour, 4 space
    int effectNow (int q) const { return effect[q].type; } // of Colour, 0, or Space, 1

    static constexpr const char* pageNames[] = { "PLAYING", "JACKS", "OUTPUTS", "COLOUR", "SPACE" };

private:
    enum { playing, jacks, outputs, colour, space };
    enum { position, size, pitch, direction };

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
        tell (i);
    }
    // Heads that are turned up, with nothing to play until a trigger comes.
    bool waiters (double ms)
    {
        bool any = false;
        for (int i = 0; i < kHeads; ++i)
        {
            const bool w = job[i] == Target::trigger && vol[i] > .01f && ! now.heads[i].playing;
            if (! w) since[i] = 0;
            else if (since[i] <= 0) since[i] = ms;
            waits[i] = w && ms - since[i] > 1000;
            any = any || waits[i];
        }
        return any;
    }
    int steps (int i, double by)
    {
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
        c.set.amt = std::fabs (kept.amount[i]) < .02 ? 0 : kept.amount[i];
        c.set.to = job[i];
        oweHead[i] = ! looper.send (c);
    }
    void saved (int i) { tell (i); changed = true; }

    // Size stops at the whole loop. After a pause, turning on trims from the beginning instead.
    void resize (int i, double by, double ms)
    {
        auto& h = head[i];
        auto& k = edge[i];
        const double least = std::min (1., 256 / std::max (256., now.total));
        if (ms - k.last > 300) k.stopped = 0;
        k.last = ms;
        const int way = (by > 0) - (by < 0);
        if (k.stopped && way == k.stopped) return;
        if (! k.trimming)
        {
            if (by > 0 && h.pos + h.z >= 1 - 1e-9)
            {
                k.trimming = true;
                k.base = h.pos;
            }
            else
            {
                h.z = keep (h.z + by, least, 1 - h.pos);
                if (by > 0 && h.pos + h.z >= 1 - 1e-9) k.stopped = 1;
                return;
            }
        }
        const double end = h.pos + h.z, p = keep (h.pos + by, k.base, end - least);
        h.pos = p;
        h.z = end - p;
        if (by < 0 && p <= k.base)
        {
            k.trimming = false;
            k.stopped = -1;
        }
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
                const bool moved = inUse[z.i] && std::fabs (kept.amount[z.i]) >= .02 && (job[z.i] == Target::pos || job[z.i] == Target::size);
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
                    const bool trimming = edge[z.i].trimming;
                    const double fix = trimming ? b : a, g = (fix - z.from) / z.span;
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
    void dot (int x, int y, int v = 1) { if (x >= 0 && y >= 0 && x < W && y < H) dots[y * W + x] = (uint8_t) v; }
    void box (double x, double y, double w, double h, int v = 1)
    {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) dot ((int) (x + i), (int) (y + j), v);
    }
    void flip (int x, int y, int w, int h)
    {
        for (int j = y; j < y + h; ++j)
            for (int i = std::max (0, x); i < std::min (W, x + w); ++i) dots[j * W + i] ^= 1;
    }
    void text (const char* s, int x, int y, int big = 1)
    {
        for (; *s; ++s, x += 6 * big)
        {
            const int c = *s - 32;
            if (c < 0 || c >= (int) (sizeof (kLetters) / 8)) continue;
            for (int r = 0; r < 8; ++r)
                for (int i = 0; i < 6; ++i)
                    if (kLetters[c][r] & (32 >> i)) box (x + i * big, y + r * big, big, big);
        }
    }
    void right (const char* s, int y) { text (s, 127 - (int) std::strlen (s) * 6, y); }
    void middle (const char* s, int column, int y) { text (s, column * 32 + (int) std::floor ((31 - (int) std::strlen (s) * 6) / 2.) + 1, y); }
    void large (const char* s) { text (s, (int) std::floor ((W - (int) std::strlen (s) * 12) / 2.), 47, 2); }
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

    void drawPlaying (const char* message, bool someWait, double from, double span)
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
        else
        {
            static const char* const names[] = { "POSITION", "SIZE", "PITCH", "DIRECTION" };
            if (someWait)
            {
                int n = std::snprintf (t, sizeof (t), "WAIT");
                for (int i = 0; i < kHeads; ++i)
                    if (waits[i]) n += std::snprintf (t + n, sizeof (t) - (size_t) n, " %d", i + 1);
            }
            else std::snprintf (t, sizeof (t), "%s %d", names[step], touched + 1);
            text (t, 1, 0);
            const auto& h = head[touched];
            if (someWait) std::snprintf (t, sizeof (t), "FOR TRIG");
            else if (step == direction) std::snprintf (t, sizeof (t), h.back ? "BACKWARD" : "FORWARD");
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
            large (useThreshold ? t : "MANUAL");
        }
        else if (now.rec)
        {
            for (int i = 0; i < W; ++i)
            {
                const int a = nearest (std::min (1.f, bins[i]) * 13);
                box (i, 25 - a, 2, 2 * a + 1);
            }
            time (seconds, t, sizeof (t));
            large (t);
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
            if (head[i].colour > .01) // teeth along the top for Colour, and along the bottom for Space
                for (int x = a + 1; x < b; x += 2) dot (x, y, 0);
            if (head[i].space > .01)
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
            else std::snprintf (t, sizeof (t), now.waiting ? "WAITING" : "%d/4", page);
            right (t, 0);
            flip (0, 0, W, 8);
        }
        if (page >= colour)
        {
            drawEffect (page - colour);
            return;
        }
        for (int i = 0; i < kHeads; ++i)
        {
            const int x = i * 32;
            std::snprintf (t, sizeof (t), "%d", i + 1);
            middle (t, i, 11);
            const bool plain = page == jacks && (kept.to[i] == Target::volts || kept.to[i] == Target::trigger); // nothing to set
            if (plain)
            {
                middle (jobNames[(int) kept.to[i]], i, 22);
                middle (kept.to[i] == Target::volts ? "1V" : "ONCE", i, 52);
                if (inUse[i]) box (x + 15 + nearest (now.jack[i] * 14) - 1, 33, 3, 13);
                else for (int k = 1; k < 31; k += 3) dot (x + k, 39);
                continue;
            }
            for (int k = 1; k < 31; k += 3) dot (x + k, 39);
            box (x + 15, 34, 1, 11);
            if (page == outputs)
            {
                const double p = kept.pan[i];
                const int n = nearest (std::fabs (p) * 100);
                middle (n < 2 ? "BOTH" : p < 0 ? "A" : "B", i, 22);
                box (x + 15 + nearest (p * 14) - 2, 36, 5, 7);
                std::snprintf (t, sizeof (t), n < 2 ? "" : n > 99 ? "ONLY" : "%d%%", n);
            }
            else
            {
                const double a = std::fabs (kept.amount[i]) < .02 ? 0 : kept.amount[i];
                const int l = nearest (a * 14);
                middle (jobNames[(int) kept.to[i]], i, 22);
                if (l) box (l > 0 ? x + 15 : x + 15 + l, 36, std::abs (l) + 1, 7);
                if (a != 0 && inUse[i]) box (x + 15 + nearest (now.jack[i] * a * 14) - 1, 33, 3, 13);
                std::snprintf (t, sizeof (t), a > 0 ? "+%d" : "%d", nearest (a * 100));
            }
            middle (t, i, 52);
        }
    }

    static constexpr const char* jobNames[] = { "POS", "SIZE", "PITCH", "V/OCT", "VOL", "TRIG", "C.AMT", "C.SET", "S.AMT", "S.SET" };

    static void hertz (double f, char* o, size_t n)
    {
        if (f < 1000) std::snprintf (o, n, "%d", nearest (f));
        else std::snprintf (o, n, f < 9950 ? "%.1fK" : "%.0fK", f / 1000);
    }
    void drawEffect (int q)
    {
        char t[32], v[16];
        const auto& f = effect[q];
        const char* const name = q ? Space::names[f.type] : Colour::names[f.type];
        text (name, 2, 11, 2);

        bool moving = false; // a jack is on the setting
        for (int i = 0; i < kHeads; ++i)
            moving = moving || (job[i] == (q ? Target::spaceSetting : Target::colourSetting) && std::fabs (kept.amount[i]) >= .02 && inUse[i]);
        const double x = moving ? now.setting[q] : f.setting[f.type];
        const char* what = "LENGTH";
        if (q ? f.type < Space::delay : f.type != Colour::crushing) std::snprintf (v, sizeof (v), "%d%%", nearest (x * 100));
        else if (q) std::snprintf (v, sizeof (v), "%dMS", nearest ((f.type < Space::slipping ? Space::delaySeconds (x) : Space::slipSeconds (x)) * 1000));
        else if (const double hz = Colour::crushHz (x); hz < 1000) std::snprintf (v, sizeof (v), "%dHZ", nearest (hz));
        else std::snprintf (v, sizeof (v), "%.1fKHZ", hz / 1000);
        if (q) what = f.type < Space::delay ? "LENGTH" : "TIME";
        else what = f.type == Colour::heating ? "DRIVE" : f.type == Colour::crushing ? "RATE" : "RESONANCE";
        std::snprintf (t, sizeof (t), "%s %s", what, v);
        text (t, 2, 29);
        if (f.part == 1) flip (0, 10, (int) std::strlen (name) * 12 + 2, 17);
        if (f.part == 2) flip (0, 28, (int) std::strlen (t) * 6 + 3, 9);

        for (int i = 0; i < kHeads; ++i)
        {
            const int left = i * 32 + 1;
            const double much = q ? head[i].space : head[i].colour;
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
    Effect effect[2] = {};
    struct { double last = -1e9, base = 0; int stopped = 0; bool trimming = false; } edge[kHeads];
    struct { int i = -1, want = -1; double span = 0, k = 0, from = 0, drift = 0, at = -1e9, fast = -1e9; } lens;
    double part[kHeads] = {}, hearAt[kHeads] = { -1, -1, -1, -1 }, useAt[kHeads] = { -1, -1, -1, -1 }, since[kHeads] = {}, hand = -1e9, zoomFrom = 0, zoomSpan = 0, last = 0, flashAt = -1e9, clearSince = -1;
    float vol[kHeads] = {}, bins[W] = {};
    bool oweHead[kHeads] = {}, oweVolume[kHeads] = {}, oweEffect[2] = {}, waits[kHeads] = {}, inUse[kHeads] = {};
    bool useThreshold = false, zoomed = false, changed = false;
    int rate = 48000, decibels = -36, step = 0, page = 0, touched = 0, made = 0;
    char flash[32] = "";
    const char* mute = "";
    uint8_t dots[W * H] = {};
};
} // namespace forehead
