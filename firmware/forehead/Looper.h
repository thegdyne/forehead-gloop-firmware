// The looper: one recording, four heads. Plain C++, no allocation, no libraries.
// The same code runs in the plugin and on the module. sketch/index.html is the original it is checked against.
#pragma once
#include "Effects.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace forehead
{
constexpr int kHeads = 4;
enum class Target : uint8_t { pos, size, pitch, volts, direction, vol, pan, trigger, colour, colourSetting, space, spaceSetting, count }; // what a jack can do for its head
constexpr float kFullVolts = 5; // what a jack's 1 stands for

struct HeadSet // what the controls ask of a head
{
    double pos = 0, z = 1; // where it starts and how long it is, as parts of the recording
    int pitch = 0;         // semitones
    bool back = false;     // backwards
    double colour = 0, space = 0; // how much of each effect
    double pan = 0;        // -1 is out A only, 1 is out B only
};

struct JackSet // what a jack does, to which head (kHeads is all of them), and how far
{
    Target to = Target::pos;
    int head = 0;
    double amt = 0;
};

struct Command
{
    enum Type : uint8_t { none, head, vol, hold, hear, effect, threshold, rec, recJack, jack, clear } type = none;
    uint8_t i = 0;
    float v = 0;
    int made = 0; // which recording it is about
    int kind = 0; // for an effect: i is 0 for Colour or 1 for Space, this is which one,
    double setting = 0; // and this is its one setting, from 0 to 1
    HeadSet set;
    JackSet jackSet;
};

struct State // what the screen and the controls can see
{
    bool rec = false, waiting = false, single = false; // single: looping is off, and a trigger plays its head once
    int made = 0;
    double total = 0, left = 0; // samples, seconds
    float level = 0, jack[kHeads] = {};
    const char* note = "";
    struct { double pos, z; } set[kHeads] = {};
    struct { double start, end, at; bool playing; } heads[kHeads] = {};
    struct { double pos, z, pitch, pan, colour, space; bool back; } jacked[kHeads] = {}; // where the knobs are, with what the jacks do to them
    double setting[2] = { .5, .5 }; // the effects' settings, with what the jacks do to them
};

struct Effects // big, so on the module it goes in SDRAM
{
    Colour colour;
    Space space;
};

class Looper
{
public:
    static constexpr int kPeak = 256, kEvery = 32, kLane = 128; // samples in a peak, and between looks at the jacks

    static constexpr size_t floatsNeeded (int rate, int seconds)
    {
        const size_t max = (size_t) rate * (size_t) seconds, m = (size_t) rate / 25;
        return max + 2 * m + max / kPeak + 2 + m + (size_t) rate / 100;
    }

    // memory: floatsNeeded() floats. That and the effects are kept by the caller (on the module, in SDRAM).
    void init (int sampleRate, int seconds, float* memory, Effects& effects, uint32_t seed = 1)
    {
        fx = &effects;
        fx->colour.prepare (sampleRate);
        fx->space.prepare (sampleRate);
        rate = sampleRate;
        max = rate * seconds;
        margin = rate / 25;
        fadeMax = rate / 50;
        startFade = (int) std::floor (.015 * rate);
        lead = rate / 100;
        beforeSize = margin + lead;
        glide = (float) (1 - std::exp (-1 / (.01 * rate)));
        fall = (float) std::exp (-1 / (.12 * rate));
        shutLength = (int) std::lround (.012 * rate);
        std::memset (memory, 0, floatsNeeded (rate, seconds) * sizeof (float));
        buf = memory;
        peaks = buf + max + 2 * margin;
        before = peaks + max / kPeak + 2;
        random = seed ? seed : 1;
        for (auto& h : heads) h = {};
        chosen[0] = { Colour::heating, Colour::usual[Colour::heating] };
        chosen[1] = { Space::hall, Space::usual[Space::hall] };
        for (int q = 0; q < 2; ++q) moved[q] = chosen[q].setting;
        bi = recorded = len = after = shut = made = settling = 0;
        rec = waiting = single = false;
        note = "";
        noteLeft = 0;
        level = 0;
        fresh();
        share();
    }

    // From the controls. False if the queue is full, so try again later.
    bool send (const Command& c)
    {
        const auto w = written.load (std::memory_order_relaxed);
        if (w - taken.load (std::memory_order_acquire) >= kQueue) return false;
        queue[w % kQueue] = c;
        written.store (w + 1, std::memory_order_release);
        return true;
    }

    // jacks: four values from -1 to 1 (that is 5 volts) for every 32 samples, or nullptr when there are none.
    void process (const float* in, float* outA, float* outB, int n, const float* jacks)
    {
        turnstile.fetch_add (1, std::memory_order_acq_rel);
        for (auto t = taken.load (std::memory_order_relaxed); t != written.load (std::memory_order_acquire);)
        {
            obey (queue[t % kQueue]);
            taken.store (++t, std::memory_order_release);
        }
        for (int c = 0; c < n; c += kLane)
        {
            const int m = std::min (kLane, n - c);
            for (int i = 0; i < m; ++i) play (in ? in[c + i] : 0, i, jacks ? jacks + (c + i) / kEvery * kHeads : nullptr);
            mix (outA + c, outB + c, m);
        }
        if (noteLeft > 0 && (noteLeft -= n) <= 0) note = "";
        share();
        turnstile.fetch_add (1, std::memory_order_acq_rel);
    }

    // For the screen, from outside the audio. Keeps the last good copy if the audio is in the way.
    void read (State& s) const
    {
        for (int go = 0; go < 1000; ++go)
        {
            const auto t = turnstile.load (std::memory_order_acquire);
            if (t & 1) continue;
            const State copy = shared;
            std::atomic_thread_fence (std::memory_order_acquire);
            if (turnstile.load (std::memory_order_relaxed) != t) continue;
            s = copy;
            return;
        }
    }

    // The waveform between two places in the recording, scaled to the voice. from and span come back as used.
    void waveform (const State& s, bool zoomed, double& from, double& span, float* bins, int count) const
    {
        const double total = s.total, loud = std::max (usual() * 1.25, s.rec ? .05 : .0002);
        if (zoomed && ! s.rec)
        {
            span = keep (span, count, total);
            from = keep (from, 0, total - span);
        }
        else
        {
            from = 0;
            span = total;
            zoomed = false;
        }
        for (int b = 0; b < count; ++b)
        {
            float m = 0;
            if (total > 0 && zoomed && span / count < 2 * kPeak)
            {
                const int f = std::max (0, (int) std::floor (from + b * span / count)),
                          e = (int) std::min (total, std::floor (from + (b + 1) * span / count));
                for (int k = f; k < e; ++k) m = std::max (m, std::fabs (buf[margin + k]));
            }
            else if (total > 0)
            {
                const int c = (int) std::ceil (total / kPeak), f = (int) std::floor (from / kPeak + b * span / kPeak / count),
                          e = std::min (c, std::max (f + 1, (int) std::floor (from / kPeak + (b + 1) * span / kPeak / count)));
                for (int k = f; k < e; ++k) m = std::max (m, peaks[k]);
            }
            bins[b] = (float) (m / loud);
        }
    }

    int sampleRate() const { return rate; }

private:
    struct Head
    {
        HeadSet set;
        float vol = 0, gain = 0, g = 0, l = 1, r = 1, toL = 1, toR = 1;
        float colour = 0, coloured = 0, toSpace = 0, sent = 0, toDry = 1, dry = 1; // what each goes to, and where it is
        bool on = false, active = false, leaving = false, whole = true, flat = false, ask = false, cut = false;
        bool held = false, once = false, back = false; // its Position is turning; it plays once for each trigger
        double at = 0, was = 0, start = 0, end = 0, step = 1, way = 1, heldStart = 0, heldEnd = 0;
        int fade = 1, fading = 0, fadeLength = 1;
    };

    static double keep (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
    static double fold (double v, double a, double b) { return b <= a ? a : keep (v < a ? 2 * a - v : v > b ? 2 * b - v : v, a, b); }
    static float gainOf (double v) { return (float) (v < .5 ? std::pow (2 * v, 1.6) : std::pow (4., 2 * v - 1)); }
    static float soft (float x)
    {
        const float a = std::fabs (x);
        return a < .8f ? x : std::copysign (.8f + .19f * std::tanh ((a - .8f) / .19f), x);
    }
    // Bends over anything far above the voice, so one bang can't jump out.
    float hold (float x) const
    {
        const float a = std::fabs (x), k = roof * .75f;
        return a <= k ? x : std::copysign (k + (roof - k) * std::tanh ((a - k) / (roof - k)), x);
    }
    double dice()
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random / 4294967296.;
    }
    void say (const char* t)
    {
        note = t;
        noteLeft = (int) (1.6 * rate);
    }

    // ---- how loud the voice is: a running count of levels, not the peak
    void fresh()
    {
        std::memset (hist, 0, sizeof (hist));
    }
    void count (float p)
    {
        const double b = std::floor (120 + 20 * std::log10 (std::max ((double) p, 1e-6)) / .75);
        ++hist[(int) keep (b, 0, 119)];
    }
    void peak (int i, float v)
    {
        const int k = i / kPeak;
        if (i % kPeak == 0 && k) count (peaks[k - 1]);
        if (i % kPeak == 0 || v > peaks[k]) peaks[k] = v;
    }
    double usual() const
    {
        // Silence doesn't count: only what is within 40 dB of the loudest.
        int top = 119;
        while (top > 0 && ! hist[top]) --top;
        const int low = std::max (0, top - 53);
        double heard = 0, n = 0;
        for (int b = top; b >= low; --b) heard += hist[b];
        const double need = std::max (1., std::min (.6 * rate / kPeak, heard * .1));
        for (int b = top; b >= low; --b)
            if ((n += hist[b]) >= need) return std::pow (10., (b + 1 - 120) * .75 / 20);
        return 1e-6;
    }

    // ---- one sample of everything but the effects
    RUMINATION_FAST void play (float x, int i, const float* jacks)
    {
        if (i % kEvery == 0)
        {
            for (int j = 0; j < kHeads; ++j) jack[j] = jacks ? jacks[j] : 0;
            gates();
            if (len) for (int j = 0; j < kHeads; ++j) aim (j);
        }
        const float size = std::fabs (x);
        level = std::max (size, level * fall);
        if (waiting && size >= threshold) begin (lead);
        if (len)
        {
            const float k = .5f * boost * (shut ? (float) (shut - 1) / (float) shutLength : 1.f);
            for (int j = 0; j < kHeads; ++j)
            {
                raw[j][i] = render (heads[j]) * k;
                loud[j][i] = heads[j].g;
            }
            if (shut && ! --shut) empty();
        }
        else
            for (auto& lane : raw) lane[i] = 0;
        if (settling)
        {
            if (after > 0) buf[2 * margin + recorded - after--] = x;
            for (int e = std::min (look.k + kLook, look.n); look.k < e; ++look.k) consider (look.k);
            if (! --settling) begun();
        }
        else if (rec)
        {
            buf[margin + recorded] = x;
            peak (recorded, size);
            if (++recorded == max)
            {
                finish();
                say ("FULL, NOW LOOPING");
            }
        }
        else if (len && after > 0)
            buf[2 * margin + len - after--] = x;
        before[bi] = x;
        if (++bi == beforeSize) bi = 0;
    }
    // Each head on its own: its colour, its volume, its place. Then what goes into the space they share.
    RUMINATION_FAST void mix (float* outA, float* outB, int n)
    {
        for (int q = 0; q < 2; ++q)
        {
            moved[q] = chosen[q].setting;
            for (int j = 0; j < kHeads; ++j)
                if (does[j].to == (q ? Target::spaceSetting : Target::colourSetting)) moved[q] += does[j].amt * jack[j];
            moved[q] = keep (moved[q], 0, 1);
        }
        fx->colour.set (chosen[0].kind, moved[0]);
        fx->space.set (chosen[1].kind, moved[1]);
        bool any = false;
        for (const auto& h : heads) any = any || h.colour > 0 || h.coloured > 1e-5f;
        if (any)
        {
            float turned[kHeads];
            float* lanes[kHeads];
            for (int j = 0; j < kHeads; ++j)
            {
                turned[j] = heads[j].colour;
                lanes[j] = own[j];
                std::copy_n (raw[j], n, own[j]);
            }
            fx->colour.process (lanes, turned, n);
        }
        for (int i = 0; i < n; ++i)
        {
            float a = 0, b = 0, sa = 0, sb = 0;
            for (int j = 0; j < kHeads; ++j)
            {
                auto& h = heads[j];
                h.l += (h.toL - h.l) * glide;
                h.r += (h.toR - h.r) * glide;
                h.sent += (h.toSpace - h.sent) * glide;
                h.dry += (h.toDry - h.dry) * glide;
                h.coloured += ((any ? Colour::mix (chosen[0].kind, h.colour) : 0) - h.coloured) * glide;
                const float v = (raw[j][i] + (h.coloured > 1e-5f ? (own[j][i] - raw[j][i]) * h.coloured : 0)) * loud[j][i];
                a += v * h.l * h.dry;
                b += v * h.r * h.dry;
                sa += v * h.l * h.sent;
                sb += v * h.r * h.sent;
            }
            outA[i] = a;
            outB[i] = b;
            into[0][i] = sa;
            into[1][i] = sb;
        }
        fx->space.process (into[0], into[1], from[0], from[1], n);
        for (int i = 0; i < n; ++i)
        {
            outA[i] = soft (outA[i] + from[0][i]);
            outB[i] = soft (outB[i] + from[1][i]);
        }
    }

    // ---- where a head plays
    struct Jacked { double pos, z, pitch, vol, pan, wet, colour; };
    Jacked jacked (int i) const // where a head's knobs are, with what the jacks do to them. The sound uses it, and so does the screen
    {
        const auto& h = heads[i];
        const double small = len ? std::min (len, 256) / (double) len : 0;
        double pos = h.set.pos, z = h.set.z, pitch = h.set.pitch, vol = h.vol, pan = h.set.pan, wet = h.set.space, colour = h.set.colour;
        for (int j = 0; j < kHeads; ++j)
        {
            const auto& d = does[j];
            const double m = d.amt * jack[j];
            if (! reaches (d, i) || (m == 0 && d.to != Target::volts)) continue;
            switch (d.to)
            {
            case Target::pos: pos = fold (pos + m, 0, 1 - z); break;
            case Target::size: z = keep (z * std::pow (2., m * 4), small, 1 - pos); break;
            case Target::pitch: pitch = keep (pitch + 24 * m, -24, 24); break;
            case Target::volts: pitch = keep (pitch + 12 * kFullVolts * jack[j], -48, 48); break;
            case Target::vol: vol = keep (vol + m, 0, 1); break;
            case Target::pan: pan = keep (pan + 2 * m, -1, 1); break;
            case Target::space: wet = keep (wet + m, 0, 1); break;
            case Target::colour: colour = keep (colour + m, 0, 1); break;
            default: break;
            }
        }
        return { pos, z, pitch, vol, pan, wet, colour };
    }
    void aim (int i)
    {
        if (! len) return;
        auto& h = heads[i];
        const double least = std::min (len, 256);
        const auto [pos, z, pitch, vol, pan, wet, colour] = jacked (i);
        h.gain = gainOf (vol);
        const double x = (pan + 1) * M_PI / 4;
        h.toL = pan != 0 ? (float) (std::cos (x) * M_SQRT2) : 1;
        h.toR = pan != 0 ? (float) (std::sin (x) * M_SQRT2) : 1;
        h.colour = (float) colour;
        h.toSpace = (float) std::pow (std::min (1., 2 * wet), 1.5); // up to half, the effect is added
        h.toDry = wet > .5 ? (float) std::cos ((2 * wet - 1) * M_PI / 2) : 1; // and from there the dry sound goes
        const double speed = std::pow (2., pitch / 12);
        h.step = speed * h.way;
        h.start = keep (std::floor (pos * len + .5), 0, len - least);
        h.end = keep (h.start + std::floor (z * len + .5), h.start + least, len);
        h.whole = h.start <= 0 && h.end >= len;
        h.fade = std::max (1, (int) std::floor (std::min ({ (h.end - h.start) / (2 * speed), (double) fadeMax, (margin - 4) / speed })));
    }
    void go (Head& h, double to, bool play, int length)
    {
        h.leaving = h.active;
        h.was = h.at;
        h.fadeLength = h.fading = length;
        h.active = play;
        h.at = to;
        h.flat = h.whole; // the fade keeps the shape it started with
    }
    static float quarter (float q) // the sine, for a quarter turn only: right to a millionth, and much quicker
    {
        const float s = q * q;
        return q * (.99999661f + s * (-.16664824f + s * (.00830629f + s * -.00018363f)));
    }
    static double first (const Head& h) { return h.back ? h.end - 1 : h.start; }
    static bool reaches (const JackSet& d, int i) { return d.head == i || d.head == kHeads; }
    // Record, once there is a loop, switches looping off and on, for every head. On, they all loop, and a trigger starts its head
    // again from the beginning of its piece. Off, the sound stops there and then, and a trigger plays its head once.
    void loopOrNot()
    {
        single = ! single;
        for (auto& h : heads)
        {
            h.held = h.ask = false;
            h.cut = single;
            start (h);
        }
    }
    void start (Head& h) { if (! single) h.ask = true; }

    // A change of direction is a quick slow-down and back up the other way, as tape would, so nothing clicks. Then the triggers.
    void gates()
    {
        const double by = kEvery / (.03 * rate);
        bool fire[kHeads] = {}, other[kHeads] = {}; // other: a jack that is high turns it the other way
        for (int j = 0; j < kHeads; ++j)
        {
            const bool up = jack[j] > (high[j] ? .2f : .4f); // up at 2 volts, down again at 1
            if (up && ! high[j] && does[j].to == Target::trigger)
                for (int i = 0; i < kHeads; ++i) fire[i] = fire[i] || reaches (does[j], i);
            if (up && does[j].to == Target::direction)
                for (int i = 0; i < kHeads; ++i) other[i] = other[i] || reaches (does[j], i);
            high[j] = up;
        }
        for (int i = 0; i < kHeads; ++i)
        {
            auto& h = heads[i];
            h.back = h.set.back != other[i];
            const double to = h.back ? -1 : 1;
            h.way = to > h.way ? std::min (to, h.way + by) : std::max (to, h.way - by);
            const bool once = single, playing = len && h.on;
            if (h.once && ! once && playing && ! h.active) h.ask = true;
            if (once && ! h.once && ! h.held)
            {
                h.heldStart = h.start;
                h.heldEnd = h.end;
            }
            h.once = once;
            if (fire[i] && playing) h.ask = true;
        }
    }
    void turn (Head& h)
    {
        if (! h.on)
        {
            if (h.active) go (h, h.at, false, h.fade);
            h.ask = false;
            return;
        }
        if (h.cut)
        {
            h.cut = false;
            if (h.active) go (h, h.at, false, h.fade);
            return;
        }
        if (h.ask)
        {
            h.ask = false;
            h.heldStart = h.start;
            h.heldEnd = h.end;
            go (h, first (h), true, std::min (startFade, h.fade));
            return;
        }
        if (! h.active) return;
        // A head whose Position is turning, or that a trigger started, keeps the piece it is playing until it gets to its end.
        const bool kept = h.held || h.once, back = h.step < 0;
        const double speed = std::fabs (h.step), a = kept ? h.heldStart : h.start, b = kept ? h.heldEnd : h.end, size = b - a;
        const int f = kept ? std::max (1, (int) std::floor (std::min ((double) h.fade, size / (2 * std::max (speed, 1e-3))))) : h.fade;
        const double reach = f * speed;
        if (back ? h.at <= a + reach - 1 : h.at >= b - reach)
        {
            if (h.once) go (h, h.at, false, f);
            else if (h.held) // it goes round to the new place
            {
                h.heldStart = h.start;
                h.heldEnd = h.end;
                go (h, first (h), true, f);
            }
            else
            {
                const double r = h.at + (back ? size : -size);
                go (h, r >= a - reach - 1 && r <= b + reach ? r : first (h), true, f);
            }
        }
        else if (! kept && (back ? h.at > b + reach : h.at < a - reach))
            go (h, first (h), true, f);
    }
    RUMINATION_IN float read (double at) const
    {
        const double whole = std::floor (at);
        int i = (int) whole;
        const float f = (float) (at - whole);
        if (i < 1 - margin || i > len + margin - 3) i = ((i % len) + len) % len;
        const float* p = buf + margin + i;
        if (f <= 0) return *p;
        const float a = p[-1], b = p[0], c = p[1], d = p[2], c1 = .5f * (c - a), c2 = a - 2.5f * b + 2 * c - .5f * d,
                    c3 = .5f * (d - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    float render (Head& h)
    {
        h.g += (h.gain - h.g) * glide;
        if (! h.fading) turn (h);
        if (! h.active && ! h.fading) return 0;
        float in = 1, out = 0, v = 0;
        if (h.fading)
        {
            const float a = 1 - (float) h.fading / (float) h.fadeLength, q = a * (float) M_PI_2;
            in = h.flat ? a : quarter (q);
            out = h.flat ? 1 - a : quarter ((float) (M_PI / 2) - q);
        }
        if (h.active)
        {
            v += read (h.at) * in;
            h.at += h.step;
        }
        if (h.fading)
        {
            if (h.leaving)
            {
                v += read (h.was) * out;
                h.was += h.step;
            }
            --h.fading;
        }
        return hold (v);
    }

    // ---- recording
    void begin (int early)
    {
        note = "";
        fresh();
        for (int i = 0; i < margin + early; ++i) buf[i] = before[(bi + lead - early + i) % beforeSize];
        for (int i = 0; i < early; ++i) peak (i, std::fabs (buf[margin + i]));
        recorded = early;
        rec = true;
        waiting = false;
    }
    void empty()
    {
        len = recorded = settling = 0;
        rec = waiting = single = false;
        for (auto& h : heads)
        {
            h.active = h.leaving = h.held = false;
            h.fading = 0;
            h.ask = false;
        }
    }
    // The end of a recording. Looking through it for the pieces is a lot of work at once for the module, so it's spread over the next
    // moment: 18 ms after five minutes, and less than 1 ms after ten seconds. Then the loop starts.
    void finish()
    {
        if (settling) return;
        if (recorded < .1 * rate)
        {
            empty();
            say ("TOO SHORT");
            return;
        }
        after = margin;
        std::memset (buf + margin + recorded, 0, (size_t) margin * sizeof (float));
        look = {};
        look.top = usual();
        look.n = recorded / kPeak;
        look.z = std::min (1.5 * rate, recorded / 4.);
        look.last = recorded - look.z;
        settling = 1 + look.n / kLook;
    }
    void begun()
    {
        rec = single = false;
        len = recorded;
        ++made;
        const double u = look.top;
        boost = u > .0002 ? (float) std::min (8., .6 / u) : 1;
        roof = (float) std::max (.001, 1.8 * u);
        double at[3], z;
        pick (at, z);
        for (int i = 0; i < kHeads; ++i)
        {
            auto& h = heads[i];
            h.set.pos = i ? at[i - 1] : 0;
            h.set.z = i ? z : 1;
            h.set.pitch = 0;
            h.set.back = false;
            h.way = 1;
            h.on = true;
            h.held = false;
            aim (i);
            start (h);
        }
    }
    // Is this the start of a sound? Not if the piece would have a bang in it.
    void consider (int k)
    {
        if (peaks[k] > .25 * look.top && peaks[k] > 2.2 * look.run + .02 * look.top)
        {
            const double here = std::max (0, (k - 1) * kPeak);
            const double end = std::min ((double) look.n, k + look.z / kPeak);
            look.calm = std::max (look.calm, k);
            while (look.calm < end && peaks[look.calm] <= 3 * look.top) ++look.calm; // nothing from k to here is a bang
            if (look.calm >= end && here > rate * .2 && here < look.last && look.found < kStarts && (! look.found || here - starts[look.found - 1] > .1 * rate))
                starts[look.found++] = (uint32_t) here;
        }
        look.run += (peaks[k] - look.run) * .15;
    }
    // Heads 2 to 4 each land on the start of a different sound, and never on a bang.
    void pick (double* at, double& size)
    {
        const double z = look.z, last = look.last;
        const int found = look.found;
        int got = 0;
        for (double gap = len / 5.; got < 3 && gap > 1; gap /= 2)
            for (int t = 0; t < 40 && got < 3; ++t)
            {
                const double d = dice(), here = found > got ? (double) starts[(int) (d * found)] : d * last;
                bool clear = here >= gap / 4;
                for (int g = 0; g < got; ++g) clear = clear && std::fabs (at[g] - here) >= gap;
                if (clear) at[got++] = here;
            }
        while (got < 3)
        {
            at[got] = last * (got + 1) / 4;
            ++got;
        }
        std::sort (at, at + 3);
        for (int g = 0; g < 3; ++g) at[g] /= len;
        size = z / len;
    }

    void obey (const Command& c)
    {
        auto& h = heads[c.i & 3];
        const bool old = c.made != made; // the controls hadn't seen this recording yet, so what they say about a piece is about the last one
        switch (c.type)
        {
            case Command::head:
            {
                const HeadSet piece = h.set;
                h.set = c.set;
                if (old)
                {
                    h.set.pos = piece.pos;
                    h.set.z = piece.z;
                    h.set.pitch = piece.pitch;
                    h.set.back = piece.back;
                }
                h.colour = (float) c.set.colour; // with no loop too, so that the effect has settled when one starts
                aim (c.i & 3);
                if (! h.on)
                {
                    h.on = true;
                    if (len) start (h);
                }
                break;
            }
            case Command::vol:
                h.vol = c.v;
                h.gain = gainOf (c.v);
                break;
            case Command::hold:
                if (! old && len && ! h.held)
                {
                    h.held = true;
                    if (! h.once)
                    {
                        h.heldStart = h.start;
                        h.heldEnd = h.end;
                    }
                }
                break;
            case Command::hear:
                if (old) break;
                h.held = false;
                if (c.v >= 0 && len && h.on) start (h);
                break;
            case Command::effect: chosen[c.i & 1] = { c.kind, c.setting }; break;
            case Command::threshold:
                if (c.v > 0 || ! waiting) threshold = c.v;
                break;
            case Command::jack: does[c.i & 3] = c.jackSet; break;
            // A trigger into Rec starts and ends a recording, as the button does. Once there is a loop it plays every head from
            // the start of its piece: once if looping is off.
            case Command::recJack:
                if (len && ! rec && ! shut)
                {
                    for (auto& one : heads)
                    {
                        one.cut = false;
                        one.ask = true;
                    }
                    break;
                }
                [[fallthrough]];
            case Command::rec:
                note = "";
                if (shut)
                {
                    shut = 0;
                    empty();
                }
                if (rec) finish();
                else if (len) loopOrNot();
                else if (waiting)
                {
                    waiting = false;
                    say ("NOT RECORDING");
                }
                else if (threshold > 0) waiting = true;
                else begin (0);
                break;
            case Command::clear:
                if (len && ! rec) shut = shut ? shut : shutLength;
                else empty();
                say ("CLEARED");
                break;
            case Command::none: break;
        }
    }
    void share()
    {
        auto& s = shared;
        s.rec = rec;
        s.waiting = waiting;
        s.single = single;
        s.made = made;
        s.total = rec ? recorded : len;
        s.left = (double) (max - recorded) / rate;
        s.level = level;
        s.note = note;
        for (int i = 0; i < kHeads; ++i)
        {
            const auto& h = heads[i];
            s.jack[i] = jack[i];
            s.set[i] = { h.set.pos, h.set.z };
            s.heads[i] = { h.start, h.end, h.at, h.active };
            const auto j = jacked (i);
            s.jacked[i] = { j.pos, j.z, j.pitch, j.pan, j.colour, j.wet, h.back };
        }
        for (int q = 0; q < 2; ++q) s.setting[q] = moved[q];
    }

    static constexpr uint32_t kQueue = 128;
    static constexpr int kStarts = 4096, kLook = 64; // kLook: peaks to look at for each sample
    Command queue[kQueue];
    std::atomic<uint32_t> written { 0 }, taken { 0 }, turnstile { 0 };
    State shared;
    Head heads[kHeads];
    Effects* fx = nullptr;
    struct { int kind; double setting; } chosen[2] = {};
    double moved[2] = {};
    JackSet does[kHeads];
    bool high[kHeads] = {};
    float raw[kHeads][kLane] = {}, own[kHeads][kLane] = {}, loud[kHeads][kLane] = {}, into[2][kLane] = {}, from[2][kLane] = {};
    float *buf = nullptr, *peaks = nullptr, *before = nullptr;
    float glide = 0, fall = 0, level = 0, threshold = 0, boost = 1, roof = 9, jack[kHeads] = {};
    int rate = 48000, max = 0, margin = 0, fadeMax = 0, startFade = 0, lead = 0, beforeSize = 1, shutLength = 1;
    struct Look { double top = 0, z = 0, last = 0, run = 0; int n = 0, k = 0, calm = 0, found = 0; } look;
    int bi = 0, recorded = 0, len = 0, after = 0, shut = 0, made = 0, noteLeft = 0, settling = 0;
    bool rec = false, waiting = false, single = false;
    const char* note = "";
    uint32_t hist[120] = {}, starts[kStarts] = {}, random = 1;
};
} // namespace forehead
