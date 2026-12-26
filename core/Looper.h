// The looper: one recording, four heads. Plain C++, no allocation, no libraries.
// The same code runs in the plugin and on the module. sketch/index.html is the original it is checked against.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace forehead
{
constexpr int kHeads = 4;
enum class Target : uint8_t { pos, size, pitch, vol };

struct HeadSet // what the controls ask of a head
{
    double pos = 0, z = 1; // where it starts and how long it is, as parts of the recording
    int pitch = 0;         // semitones
    double pan = 0;        // -1 is out A only, 1 is out B only
    double amt = 0;        // how far its jack moves it
    Target to = Target::pos;
};

struct Command
{
    enum Type : uint8_t { none, head, vol, hold, hear, threshold, rec, clear } type = none;
    uint8_t i = 0;
    float v = 0;
    int made = 0; // which recording it is about
    HeadSet set;
};

struct State // what the screen and the controls can see
{
    bool rec = false, waiting = false;
    int made = 0;
    double total = 0, left = 0; // samples, seconds
    float level = 0, jack[kHeads] = {};
    const char* note = "";
    struct { double pos, z; } set[kHeads] = {};
    struct { double start, end, at; } heads[kHeads] = {};
};

class Looper
{
public:
    static constexpr int kPeak = 256, kEvery = 32; // samples in a peak, and between looks at the jacks

    static constexpr size_t floatsNeeded (int rate, int seconds)
    {
        const size_t max = (size_t) rate * (size_t) seconds, m = (size_t) rate / 25;
        return max + 2 * m + max / kPeak + 2 + m + (size_t) rate / 100;
    }

    // memory: floatsNeeded() floats, kept by the caller (on the module, in SDRAM).
    void init (int sampleRate, int seconds, float* memory, uint32_t seed = 1)
    {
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
        bi = recorded = len = after = shut = made = 0;
        rec = waiting = false;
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

    // jacks: four values from -1 to 1 for every 32 samples, or nullptr when there are none.
    void process (const float* in, float* outA, float* outB, int n, const float* jacks)
    {
        turnstile.fetch_add (1, std::memory_order_acq_rel);
        for (auto t = taken.load (std::memory_order_relaxed); t != written.load (std::memory_order_acquire);)
        {
            obey (queue[t % kQueue]);
            taken.store (++t, std::memory_order_release);
        }
        for (int i = 0; i < n; ++i)
        {
            if (i % kEvery == 0)
            {
                for (int j = 0; j < kHeads; ++j) jack[j] = jacks ? jacks[i / kEvery * kHeads + j] : 0;
                if (len) for (int j = 0; j < kHeads; ++j) aim (j);
            }
            const float x = in ? in[i] : 0, size = std::fabs (x);
            level = std::max (size, level * fall);
            if (waiting && size >= threshold) begin (lead);

            float a = 0, b = 0;
            if (len)
            {
                for (auto& h : heads)
                {
                    const float v = render (h);
                    h.l += (h.toL - h.l) * glide;
                    h.r += (h.toR - h.r) * glide;
                    a += v * h.l;
                    b += v * h.r;
                }
                a *= .5f * boost;
                b *= .5f * boost;
                if (shut)
                {
                    const float g = (float) (shut - 1) / (float) shutLength;
                    a *= g;
                    b *= g;
                    if (! --shut) empty();
                }
            }
            if (rec)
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
            outA[i] = soft (a);
            outB[i] = soft (b);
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
        bool on = false, active = false, leaving = false, whole = true, flat = false, held = false;
        double at = 0, was = 0, start = 0, end = 0, step = 1, heldStart = 0, heldEnd = 0;
        int fade = 1, fading = 0, fadeLength = 1, ask = -1;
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

    // ---- where a head plays
    void aim (int i)
    {
        if (! len) return;
        auto& h = heads[i];
        const double m = h.set.amt * jack[i], least = std::min (len, 256);
        double pos = h.set.pos, z = h.set.z, pitch = h.set.pitch;
        h.gain = gainOf (h.vol);
        const double x = (h.set.pan + 1) * M_PI / 4;
        h.toL = h.set.pan != 0 ? (float) (std::cos (x) * M_SQRT2) : 1;
        h.toR = h.set.pan != 0 ? (float) (std::sin (x) * M_SQRT2) : 1;
        if (m != 0) switch (h.set.to)
        {
            case Target::pos: pos = fold (pos + m, 0, 1 - z); break;
            case Target::size: z = keep (z * std::pow (2., m * 4), least / len, 1 - pos); break;
            case Target::pitch: pitch = keep (pitch + 24 * m, -24, 24); break;
            case Target::vol: h.gain = gainOf (keep (h.vol + m, 0, 1)); break;
        }
        h.step = std::pow (2., pitch / 12);
        h.start = keep (std::floor (pos * len + .5), 0, len - least);
        h.end = keep (h.start + std::floor (z * len + .5), h.start + least, len);
        h.whole = h.start <= 0 && h.end >= len;
        h.fade = std::max (1, (int) std::floor (std::min ({ (h.end - h.start) / (2 * h.step), (double) fadeMax, (margin - 4) / h.step })));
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
    void turn (Head& h)
    {
        const double reach = h.fade * h.step, size = h.end - h.start;
        if (! h.on)
        {
            if (h.active) go (h, h.at, false, h.fade);
            h.ask = -1;
            return;
        }
        if (h.held) // its knob is turning: what was playing carries on, and goes round to the new place when it gets to its end
        {
            const int f = std::max (1, (int) std::floor (std::min ((double) h.fade, (h.heldEnd - h.heldStart) / (2 * h.step))));
            if (h.active && h.at >= h.heldEnd - f * h.step)
            {
                h.heldStart = h.start;
                h.heldEnd = h.end;
                go (h, h.start, true, f);
            }
            return;
        }
        if (h.ask >= 0)
        {
            const double run = std::min (size / 2, .5 * rate * h.step);
            const bool end = h.ask == 1;
            h.ask = -1;
            go (h, end ? h.end - run : h.start, true, std::min (startFade, h.fade));
            return;
        }
        if (! h.active) return;
        if (h.at >= h.end - reach)
        {
            const double r = h.at - size;
            go (h, r >= h.start - reach - 1 && r <= h.end + reach ? r : h.start, true, h.fade);
        }
        else if (h.at < h.start - reach)
            go (h, h.start, true, h.fade);
    }
    float read (double at) const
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
            in = h.flat ? a : std::sin (q);
            out = h.flat ? 1 - a : std::cos (q);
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
        return hold (v) * h.g;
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
        len = recorded = 0;
        rec = waiting = false;
        for (auto& h : heads)
        {
            h.active = h.leaving = h.held = false;
            h.fading = 0;
            h.ask = -1;
        }
    }
    void finish()
    {
        rec = false;
        if (recorded < .1 * rate)
        {
            empty();
            say ("TOO SHORT");
            return;
        }
        len = recorded;
        after = margin;
        std::memset (buf + margin + len, 0, (size_t) margin * sizeof (float));
        ++made;
        const double u = usual();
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
            h.on = true;
            h.held = false;
            aim (i);
            h.ask = 0;
        }
    }
    // Heads 2 to 4 each land on the start of a different sound, and never on a bang.
    void pick (double* at, double& size)
    {
        const double top = usual(), z = std::min (1.5 * rate, len / 4.), last = len - z;
        const int n = len / kPeak;
        int found = 0, got = 0;
        double run = 0;
        for (int k = 0; k < n; ++k)
        {
            if (peaks[k] > .25 * top && peaks[k] > 2.2 * run + .02 * top)
            {
                const double here = std::max (0, (k - 1) * kPeak);
                bool bang = false;
                for (int q = k; q < std::min ((double) n, k + z / kPeak) && ! bang; ++q) bang = peaks[q] > 3 * top;
                if (! bang && here > rate * .2 && here < last && found < kStarts && (! found || here - starts[found - 1] > .1 * rate))
                    starts[found++] = (uint32_t) here;
            }
            run += (peaks[k] - run) * .15;
        }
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
                }
                aim (c.i & 3);
                if (! h.on)
                {
                    h.on = true;
                    if (len) h.ask = 0;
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
                    h.heldStart = h.start;
                    h.heldEnd = h.end;
                }
                break;
            case Command::hear:
                if (old) break;
                h.held = false;
                if (c.v >= 0 && len && h.on) h.ask = c.v > 0;
                break;
            case Command::threshold:
                if (c.v > 0 || ! waiting) threshold = c.v;
                break;
            case Command::rec:
                note = "";
                if (shut)
                {
                    shut = 0;
                    empty();
                }
                if (rec) finish();
                else if (len) say ("HOLD CLEAR FIRST");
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
            s.heads[i] = { h.start, h.end, h.at };
        }
    }

    static constexpr uint32_t kQueue = 128;
    static constexpr int kStarts = 4096;
    Command queue[kQueue];
    std::atomic<uint32_t> written { 0 }, taken { 0 }, turnstile { 0 };
    State shared;
    Head heads[kHeads];
    float *buf = nullptr, *peaks = nullptr, *before = nullptr;
    float glide = 0, fall = 0, level = 0, threshold = 0, boost = 1, roof = 9, jack[kHeads] = {};
    int rate = 48000, max = 0, margin = 0, fadeMax = 0, startFade = 0, lead = 0, beforeSize = 1, shutLength = 1;
    int bi = 0, recorded = 0, len = 0, after = 0, shut = 0, made = 0, noteLeft = 0;
    bool rec = false, waiting = false;
    const char* note = "";
    uint32_t hist[120] = {}, starts[kStarts] = {}, random = 1;
};
} // namespace forehead
