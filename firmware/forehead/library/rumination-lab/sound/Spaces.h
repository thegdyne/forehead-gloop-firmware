#pragma once

#include "../../timelooper/TickMath.h"
#include "../../timelooper/reverbs/SlotStages.h"
#include "Frame.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

// Rumination Lab's reverb spaces: Room, Chamber, Hall, Plate, Spring and Shimmer, each voiced to measure like the
// space it is named for. Built on Jon Dattorro's plate ("Effect Design, Part 1", J. Audio Eng. Soc., 1997), the
// same figure-of-eight tank as Time Looper's, run at the host's rate with one tank and the paper's stereo taps,
// and with one change: in each half of the tank a crossover sets how long the lows, mids and highs ring, so a
// hall's lows outlast its mids and a plate's are shorter, as they measure. A space is a pre-delay, its early
// reflections (the walls), the tank and, for Shimmer, an octave climbing in the tail.
//
// Stereo in: what is in both sides (the mid) is the space as tuned; what differs between them (the side) goes through
// the same pre-delay, walls and tank, with its sign kept, so a sound from the left is answered first by the left wall
// and the tail leans left before it spreads. With both sides the same, it is exactly the mono space.
//
// The targets each space is tuned to are in spacePresets; tests/Library.cpp measures them.
namespace rumination
{
namespace spaces
{
// A delay line at the host rate. read (k) is the sample written k writes ago, 0 the latest.
class Line
{
public:
    void prepare (std::size_t longest)
    {
        std::size_t n = 1;
        while (n < longest + 4)
            n <<= 1;
        buffer.assign (n, 0.0f);
        mask = n - 1;
        at = 0;
        wiped = n;
    }
    // Clearing a long line at once takes longer than a small processor has. So clear() only asks for it, and wipe() does so
    // much at a time. It takes what it did off room, and is true once there is nothing left to do.
    void clear() noexcept { wiped = 0; }
    bool wipe (std::size_t& room) noexcept
    {
        const auto n = std::min (room, buffer.size() - wiped);
        std::fill_n (buffer.begin() + static_cast<std::ptrdiff_t> (wiped), n, 0.0f);
        wiped += n;
        room -= n;
        return wiped == buffer.size();
    }
    RUMINATION_IN void write (float x) noexcept
    {
        at = (at + 1) & mask;
        buffer[at] = x;
    }
    RUMINATION_IN float read (std::size_t ago) const noexcept { return buffer[(at - ago) & mask]; }
    RUMINATION_IN float read (double ago) const noexcept
    {
        const auto whole = static_cast<std::size_t> (ago);
        const auto a = read (whole);
        if (ago == static_cast<double> (whole))
            return a;   // most of them, most of the time
        const auto b = read (whole + 1);
        return a + (b - a) * static_cast<float> (ago - static_cast<double> (whole));
    }

private:
    std::vector<float> buffer { 0.0f };
    std::size_t mask = 0, at = 0, wiped = 1;
};

// What a space is. Times in seconds; decay times are RT60, 60 dB down.
struct Space
{
    double preDelay = 0.0;
    double lowRt = 2.0, midRt = 2.0, highRt = 1.0;   // below 250 Hz, the middle, above 3 kHz
    double size = 1.0;                                // the tank: 1 is the paper's plate
    double inputHz = 9000.0;                          // the input's top end
    double diffusion = 1.0;                           // the input diffusers: 1 is the paper's
    double wobble = 1.0;                              // the tank's slow pitch drift: 1 is the paper's 16 samples
    double width = 1.0;                               // stereo: 0 mono, 1 the plate's own
    // The walls: first reflections spread from earlyFrom to earlyTo seconds, count of them, louder the earlier.
    double early = 0.0, earlyFrom = 0.0, earlyTo = 0.0;
    int earlyCount = 0;
    double tank = 1.0;                                // how loud the tail is against the reflections
    double level = 1.0;                               // output trim, so every space is as loud
    bool spring = false;
    double onset = 0.0;                               // the diffused input straight out: a plate is dense at once
    double cloud = 0.0;                               // long diffusers before the tank, so the sound blooms in
    double wobbleHz = 1.0;                            // how fast the tank drifts
    double metal = 0.0;                               // a plate's sheet: dispersion, sizzle, lean lows (0 to 1)
    double earlyShape = 1.0 / 3.0;                    // how the reflections spread: 1/3 sparse then dense, 1 even
    double wallsHz = 6000.0;                          // the reflections' top end: hard walls keep more
    double lowCutHz = 0.0;                            // what feeds the tank loses its lows below this (0: none)
    double echoes = 0.0;                              // long repeats feeding the tank, so a note swells in (0 to 1)
};

// The decay times below are set so each space measures as its target (tests/Library.cpp checks them), and the
// levels so every space is as loud. Targets, from how these spaces measure (and an independent review of them):
// - Room: a live, hard-walled room about 5 x 4 x 3 m. Strong first reflections from 2.5 ms, about as loud as
//   one another through the first 15 ms, then denser; the tail strong; RT60 about 0.5 s, the lows 0.6, the highs
//   0.4.
// - Chamber: a hard-walled echo chamber (Capitol, Abbey Road). A short gap, dense reflections; 1.6 s in the
//   middle, lean lows (1.1 s), the highs dying sooner (0.9 s).
// - Hall: a concert hall (Boston Symphony Hall, the Musikverein). A clear 20 ms gap, reflections growing denser
//   out to 80 ms, wide; 2.1 s in the middle, the lows 1.25 times that, the highs about half.
// - Plate: an EMT 140 at a medium damper. No gap, dense at once; 2.4 s, the lows leaner (2.0 s), the highs
//   ringing (1.8 s). A steel sheet carries highs faster than lows, so every hit arrives as a downward
//   whoosh and the tail rings metallic: a dispersing chain before the tank and inside it, no drift, a lift in
//   the top end and little below 100 Hz.
// - Spring: a long Accutronics tank (three springs, about 33 to 41 ms a trip). Sounds after its travel time,
//   band-limited to about 150 Hz to 6 kHz, about 2.5 s, every repeat a falling chirp with a jangle over it.
// - Space: after Valhalla's Supermassive, Strymon's Cloud and Eventide's Blackhole. No walls: after 40 ms a note
//   swells in over about a second, as a run of long echoes (120 to 340 ms) blurring through long diffusers
//   into the largest tank, then hangs for about 18 s, drifting slowly and deeply, wider than the speakers (its
//   sides anticorrelated, about -0.3). Clear, not woolly: nothing below 140 Hz feeds the tank, the lows die
//   sooner (13 s) and the highs ring nearly as long as the mids.
// - Shimmer: a long, bright tail (8 s) in which part of every trip round the tank is shifted up an octave,
//   so the octaves overtake the note and a second octave follows; the shimmer setting sets how fast.
inline constexpr std::size_t count = 8;   // 0 is Pedal, the old voicing, played by Reverb.h
inline Space spacePreset (std::size_t type) noexcept
{
    Space s;
    switch (type)
    {
        case 1:   // Room
            s = { 0.0, 0.583, 0.480, 0.408, 0.28, 7000.0, 0.9, 0.6, 0.8, 1.2, 0.0025, 0.025, 24, 1.6, 0.461, false };
            s.earlyShape = 0.6;
            s.wallsHz = 9000.0;
            break;
        case 2:   // Chamber
            s = { 0.006, 1.015, 1.624, 0.944, 0.75, 8000.0, 1.0, 0.8, 0.85, 0.5, 0.001, 0.03, 20, 0.85, 0.970, false };
            break;
        case 3:   // Hall
            s = { 0.020, 2.488, 2.045, 1.093, 1.55, 7000.0, 1.0, 1.2, 1.0, 0.35, 0.0008, 0.08, 20, 1.0, 0.933, false };
            break;
        case 4:   // Plate
            s = { 0.0, 1.850, 2.266, 1.831, 1.0, 16000.0, 1.0, 0.2, 1.0, 0.0, 0.0, 0.0, 0, 1.0, 0.392, false, 0.5 };
            s.metal = 1.0;
            break;
        case 5:   // Spring
            s.spring = true;
            s.preDelay = 0.017;   // a tank sounds once the wave has run along the spring
            s.lowRt = s.midRt = 2.447;
            s.level = 1.983;
            break;
        case 6:   // Shimmer
            s = { 0.015, 5.0, 8.0, 7.0, 1.6, 14000.0, 1.0, 1.3, 1.0, 0.2, 0.0008, 0.05, 12, 1.0, 0.72, false };
            break;
        case 7:   // Space
            s = { 0.04, 12.0, 18.0, 16.0, 3.0, 18000.0, 1.0, 4.0, 1.4, 0.0, 0.0, 0.0, 0, 1.0, 0.8, false };
            s.lowCutHz = 140.0;
            s.echoes = 1.0;
            s.cloud = 0.85;
            s.wobbleHz = 0.3;
            break;
        default:
            break;
    }
    return s;
}

// A one-pole low-pass's step for a corner at hz.
inline float onePole (double hz, double rate) noexcept { return static_cast<float> (1.0 - std::exp (-6.283185307179586 * hz / rate)); }

// A high shelf at 2.5 kHz (RBJ's cookbook) on the space's output: Bright's tilt, gliding to its gain.
class Tilt
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        set (0.0);
        now = want;
    }
    void set (double db) noexcept { want = db; }
    float tick (float x) noexcept
    {
        if (std::abs (now - want) > 1e-4 || fresh)
        {
            now += 0.05 * (want - now);   // a little every sample: no step when Bright moves
            design();
            fresh = false;
        }
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return static_cast<float> (y);
    }
    void clear() noexcept { z1 = z2 = 0.0; }

private:
    void design() noexcept
    {
        const auto A = std::pow (10.0, now / 40.0), w = 6.283185307179586 * 2500.0 / rate, c = std::cos (w);
        const auto alpha = std::sin (w) / 2.0 * std::sqrt (2.0), r = 2.0 * std::sqrt (A) * alpha;
        const auto n0 = A * ((A + 1) + (A - 1) * c + r), n1 = -2 * A * ((A - 1) + (A + 1) * c), n2 = A * ((A + 1) + (A - 1) * c - r);
        const auto d0 = (A + 1) - (A - 1) * c + r, d1 = 2 * ((A - 1) - (A + 1) * c), d2 = (A + 1) - (A - 1) * c - r;
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
    double rate = 48000.0, want = 0.0, now = 0.0;
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    bool fresh = true;
};

// The cloud: six long allpasses in a row, 25 to 140 ms, so a note blooms in and smears into a haze before the
// tank takes it. Each wanders a little, so the haze never settles into a pattern.
class Cloud
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        for (std::size_t i = 0; i < count; ++i)
            lines[i].prepare (static_cast<std::size_t> ((seconds[i] + 0.004) * rate) + 8);
        clear();
    }
    void clear() noexcept
    {
        for (auto& l : lines)
            l.clear();
        phase = 0.0;
        untilDrift = 0;
        drifting = false;
    }
    bool wipe (std::size_t& room) noexcept
    {
        bool done = true;
        for (auto& l : lines)
            done = l.wipe (room) && done;
        return done;
    }
    float tick (float x, float amount) noexcept
    {
        if (amount <= 0.0f)
            return x;
        if (untilDrift == 0) // each drift takes nearly eight seconds to go round, so it is worked out every so often, with a straight line between
        {
            untilDrift = driftEvery;
            const auto where = [&] (std::size_t i) { return seconds[i] * rate + 0.0015 * rate * std::sin (phase + 1.7 * static_cast<double> (i)); };
            if (! drifting)
                for (std::size_t i = 0; i < count; ++i)
                    ago[i] = where (i);
            drifting = true;
            phase += 6.283185307179586 * 0.13 / rate * driftEvery;
            if (phase > 6.283185307179586)
                phase -= 6.283185307179586;
            for (std::size_t i = 0; i < count; ++i)
                by[i] = (where (i) - ago[i]) / driftEvery;
        }
        --untilDrift;
        for (std::size_t i = 0; i < count; ++i)
        {
            ago[i] += by[i];
            const auto delayed = lines[i].read (ago[i]);
            const auto v = x + amount * delayed;
            lines[i].write (v);
            x = delayed - amount * v;
        }
        return x;
    }

private:
    static constexpr std::size_t count = 6;
    static constexpr std::array<double, count> seconds { 0.0253, 0.0391, 0.0547, 0.0743, 0.1013, 0.1389 };
    static constexpr int driftEvery = 32;
    double rate = 48000.0, phase = 0.0;
    std::array<double, count> ago {}, by {};
    int untilDrift = 0;
    bool drifting = false;
    std::array<Line, count> lines;
};

// A plate's sheet. Bending waves in steel travel faster the higher they are, so a hit spreads into a downward
// whoosh: a chain of first-order allpasses that holds the lows back about 12 ms against the highs. Then a lift
// above 2.5 kHz for the sizzle and a cut below 100 Hz, as a plate holds little bass.
class Metal
{
public:
    void prepare (double rate)
    {
        const auto perStage = spread * rate / static_cast<double> (stages);   // each stage's delay at DC, samples
        coefficient = static_cast<float> ((1.0 - perStage) / (1.0 + perStage));
        presence = onePoleOf (2500.0, rate);
        bass = onePoleOf (100.0, rate);
        clear();
    }
    void clear() noexcept
    {
        state.fill (0.0f);
        lowPresence = lowBass = 0.0f;
    }
    float tick (float x, float amount) noexcept
    {
        if (amount <= 0.0f)
            return x;
        auto y = x;
        for (auto& z : state)
        {
            const auto out = coefficient * y + z;
            z = y - coefficient * out;
            y = out;
        }
        lowBass += bass * (y - lowBass);
        y -= amount * lowBass;
        lowPresence += presence * (y - lowPresence);
        y += amount * 1.0f * (y - lowPresence);
        return y;
    }

private:
    static float onePoleOf (double hz, double rate) { return static_cast<float> (1.0 - std::exp (-6.283185307179586 * hz / rate)); }
    static constexpr std::size_t stages = 48;
    static constexpr double spread = 0.012;
    std::array<float, stages> state {};
    float coefficient = -0.7f, presence = 0.3f, bass = 0.01f, lowPresence = 0.0f, lowBass = 0.0f;
};

// Long echoes before the cloud: four repeats from 120 to 340 ms, the last fed back, so a note swells in as a
// run of blurred repeats rather than arriving at once.
class Echoes
{
public:
    void prepare (double newRate)
    {
        rate = newRate;
        line.prepare (static_cast<std::size_t> (0.4 * rate) + 8);
        clear();
    }
    void clear() noexcept { line.clear(); }
    bool wipe (std::size_t& room) noexcept { return line.wipe (room); }
    float tick (float x, float amount) noexcept
    {
        if (amount <= 0.0f)
            return x;
        float out = (1.0f - 0.8f * amount) * x;   // less at once, more in the repeats: it swells
        for (std::size_t i = 0; i < count; ++i)
            out += amount * gains[i] * line.read (seconds[i] * rate);
        line.write (x + 0.55f * amount * line.read (seconds[count - 1] * rate));
        return out;
    }

private:
    static constexpr std::size_t count = 4;
    static constexpr std::array<double, count> seconds { 0.123, 0.187, 0.251, 0.337 };
    static constexpr std::array<float, count> gains { 0.3f, 0.45f, 0.6f, 0.75f };
    double rate = 48000.0;
    Line line;
};

// A two-head octave shifter: each head reads at twice speed and they cross-fade, a window apart. Its window is
// set in seconds (43 ms), so it shifts the same at any rate.
class Octave
{
public:
    void prepare (double rate)
    {
        window = std::max<std::size_t> (64, static_cast<std::size_t> (0.043 * rate));
        line.prepare (window + 4);
        fade.resize (window);
        for (std::size_t i = 0; i < window; ++i)
        {
            const auto s = std::sin (3.141592653589793 * static_cast<double> (i) / static_cast<double> (window));
            fade[i] = static_cast<float> (s * s);
        }
        clear();
    }
    void clear() noexcept
    {
        line.clear();
        phase = 0;
    }
    bool wipe (std::size_t& room) noexcept { return line.wipe (room); }
    float tick (float in) noexcept
    {
        line.write (in);
        phase = (phase + 1) % window;
        const auto other = (phase + window / 2) % window;
        return fade[phase] * line.read (window - phase) + fade[other] * line.read (window - other);
    }

private:
    Line line;
    std::vector<float> fade { 0.0f };
    std::size_t window = 2048, phase = 0;
};

// Dattorro's tank, with a three-band decay in each half and one more allpass in each half, for a smoother tail
// in a large space.
class Tank
{
public:
    static constexpr double paperRate = 29761.0, largest = 3.2, smallest = 0.1;

    void prepare (double newRate)
    {
        rate = newRate;
        const auto most = [&] (double paper) { return static_cast<std::size_t> (paper * rate / paperRate * largest) + 64; };
        for (std::size_t i = 0; i < 4; ++i)
        {
            input[i].prepare (static_cast<std::size_t> (inputLength[i] * rate / paperRate) + 8);
            inputSide[i].prepare (static_cast<std::size_t> (inputLength[i] * rate / paperRate) + 8);
            inputWhole[i] = std::round (inputLength[i] * rate / paperRate);
        }
        for (std::size_t i = 0; i < parts; ++i)
        {
            halfA[i].prepare (most (lengthA[i]));
            halfB[i].prepare (most (lengthB[i]));
        }
        step = 6.283185307179586 * 1.0 / rate;   // the wobble: about 1 Hz, as in the paper
        glide = 1.0 - std::exp (-1.0 / (0.1 * rate));   // Size and Decay move over about 0.1 s
        octaveA.prepare (rate);
        octaveB.prepare (rate);
        climbCut = onePole (120.0, rate);
        clear();
    }

    void clear() noexcept
    {
        for (auto& l : input)
            l.clear();
        for (auto& l : inputSide)
            l.clear();
        for (auto& l : halfA)
            l.clear();
        for (auto& l : halfB)
            l.clear();
        bandwidth = bandwidthSide = 0.0f;
        for (auto* b : { &bandsA, &bandsB })
            b->low.z1 = b->low.z2 = b->high.z1 = b->high.z2 = 0.0;
        outA = outB = 0.0f;
        fresh = true;
        octaveA.clear();
        octaveB.clear();
        lowA = lowB = 0.0f;
        sheetA.fill (0.0f);
        sheetB.fill (0.0f);
    }

    bool wipe (std::size_t& room) noexcept
    {
        bool done = true;
        for (auto* four : { &input, &inputSide })
            for (auto& l : *four)
                done = l.wipe (room) && done;
        for (auto* half : { &halfA, &halfB })
            for (auto& l : *half)
                done = l.wipe (room) && done;
        done = octaveA.wipe (room) && done;
        return octaveB.wipe (room) && done;
    }

    // size is the tank's scale; rt in seconds; frozen holds the tail.
    void set (double size, double lowRt, double midRt, double highRt, double inputHz, double diffusion, double wobble, bool frozen) noexcept
    {
        const auto target = std::clamp (size, smallest, largest);
        const bool there = fresh; // nothing to slide
        const auto ratio = rate / paperRate * target;
        for (std::size_t i = 0; i < parts; ++i)
        {
            wantA[i] = std::max (2.0, std::round (lengthA[i] * ratio));
            wantB[i] = std::max (2.0, std::round (lengthB[i] * ratio));
        }
        for (std::size_t i = 0; i < taps; ++i)
            wantTap[i] = std::max (1.0, std::round (tapPaper[i] * ratio));
        if (fresh)
        {
            nowA = wantA;   // a new space starts at its size; a change of Size glides
            nowB = wantB;
            nowTap = wantTap;
        }
        // One half's trip, in seconds, at the target size.
        double paperHalf = 0.0;
        for (auto l : lengthA)
            paperHalf += l;
        const auto half = paperHalf * ratio / rate;
        const auto gain = [&] (double rt) { return frozen ? 1.0f : static_cast<float> (std::min (0.9995, std::pow (10.0, -3.0 * half / std::max (rt, 0.03)))); };
        gLow = gain (lowRt);
        wantMid = gain (midRt);
        gHigh = gain (highRt);
        for (auto* bands : { &bandsA, &bandsB })
        {
            bands->low.set (true, 250.0, gLow / wantMid, rate);
            bands->high.set (false, 3000.0, gHigh / wantMid, rate);
        }
        bw = frozen ? 0.0f : onePole (inputHz, rate);
        hold = frozen;
        const auto d = static_cast<float> (std::clamp (diffusion, 0.0, 1.13));
        for (std::size_t i = 0; i < 4; ++i)
            inputGain[i] = inputGainFull[i] * d;
        diffusion1 = std::min (0.85f, 0.7f * d);
        wantDiffusion2 = std::clamp (std::sqrt (wantMid) + 0.15f, 0.25f, 0.5f) * std::min (1.0f, d);
        excursion = static_cast<float> (16.0 * rate / paperRate * wobble);
        if (fresh)
        {
            gMid = wantMid;
            diffusion2 = wantDiffusion2;
            fresh = false;
        }
        moving = there ? 0 : static_cast<int> (20.0 / glide);
        glideStep = (1.0 - std::pow (1.0 - glide, glideEvery)) / glideEvery;
        untilGlide = 0;
    }

    // How fast the tank drifts, in Hz (the paper's is about 1).
    void setWobbleRate (double hz) noexcept { step = 6.283185307179586 * std::clamp (hz, 0.05, 4.0) / rate; }

    // A plate's sheet inside the tank: every trip spreads a little more, highs ahead of lows, so the tail rings.
    void setMetal (bool on) noexcept { metal = on; }

    // How much of every trip climbs an octave (Shimmer); 0 for none.
    void setClimb (float amount) noexcept { climb = std::clamp (amount, 0.0f, 0.6f); }
    static constexpr float shifterMakeUp = 1.33f;   // the octave shifter's grains lose about 2.5 dB a pass

    // The mid and the side in (the side into the halves with opposite signs: left leans into the half the left
    // output reads most); the tank's left and right out, and what came out of its input diffusers (for a plate's onset).
    RUMINATION_FAST void tick (float in, float side, float& left, float& right, float& diffused, float& diffusedSide) noexcept
    {
        const auto g = static_cast<float> (glide);
        if (moving > 0) // the lengths are still on their way. Then they are there, exactly
        {
            // worked out every so often, with a straight line between
            const bool there = --moving == 0, turn = untilGlide == 0;
            untilGlide = turn ? glideEvery - 1 : untilGlide - 1;
            const auto move = [&] (double& now, double want, double& by) {
                if (turn) by = (want - now) * glideStep;
                now = there ? want : now + by;
            };
            for (std::size_t i = 0; i < parts; ++i)
            {
                move (nowA[i], wantA[i], byLengthA[i]);
                move (nowB[i], wantB[i], byLengthB[i]);
            }
            for (std::size_t i = 0; i < taps; ++i)
                move (nowTap[i], wantTap[i], byTap[i]);
        }
        gMid += g * (wantMid - gMid);
        diffusion2 += g * (wantDiffusion2 - diffusion2);
        if (untilWobble == 0) // the drift takes about a second to go round, so it is worked out every so often, with a straight line between
        {
            untilWobble = wobbleEvery;
            if (! drifting) // it starts where it is
            {
                wobA = static_cast<float> (std::sin (phase)) * excursion;
                wobB = static_cast<float> (std::cos (phase)) * excursion;
                drifting = true;
            }
            phase += step * wobbleEvery;
            if (phase > 6.283185307179586)
                phase -= 6.283185307179586;
            byA = (static_cast<float> (std::sin (phase)) * excursion - wobA) / wobbleEvery;
            byB = (static_cast<float> (std::cos (phase)) * excursion - wobB) / wobbleEvery;
        }
        --untilWobble;
        wobA += byA;
        wobB += byB;

        flip = -flip;   // a speck of noise keeps silence out of denormals
        bandwidth += bw * ((hold ? 0.0f : in) - bandwidth);
        auto x = bandwidth + flip;
        for (std::size_t i = 0; i < 4; ++i)
            x = allpass (input[i], x, inputWhole[i], inputGain[i]);
        diffused = x;
        auto feedA = x + outB, feedB = x + outA;
        diffusedSide = 0.0f;
        if (side != 0.0f || bandwidthSide != 0.0f)
        {
            bandwidthSide += bw * ((hold ? 0.0f : side) - bandwidthSide);
            auto y = bandwidthSide;
            for (std::size_t i = 0; i < 4; ++i)
                y = allpass (inputSide[i], y, inputWhole[i], inputGain[i]);
            if (std::abs (bandwidthSide) < 1e-20f)
                bandwidthSide = 0.0f;
            diffusedSide = y;
            feedA -= y;
            feedB += y;
        }
        feedA = safety (feedA);
        feedB = safety (feedB);

        auto a = allpass (halfA[0], feedA, nowA[0] + wobA, -diffusion1);
        a = delay (halfA[1], a, nowA[1]);
        a = bandsA.tick (a, gMid);
        if (metal)
            a = sheet (sheetA, a);
        auto b = allpass (halfB[0], feedB, nowB[0] + wobB, -diffusion1);
        b = delay (halfB[1], b, nowB[1]);
        b = bandsB.tick (b, gMid);
        if (metal)
            b = sheet (sheetB, b);
        if (climb > 0.0f)
        {
            // Shimmer: part of every trip is shifted up an octave, so the tail climbs, trip by trip. No lows in
            // what climbs: they only rumble.
            auto ua = shifterMakeUp * octaveA.tick (a), ub = shifterMakeUp * octaveB.tick (b);
            lowA += climbCut * (ua - lowA);
            lowB += climbCut * (ub - lowB);
            a = (1.0f - climb) * a + climb * (ua - lowA);
            b = (1.0f - climb) * b + climb * (ub - lowB);
        }
        a = allpass (halfA[2], a, nowA[2], diffusion2);
        a = allpass (halfA[3], a, nowA[3], -0.5f * diffusion2);
        outA = delay (halfA[4], a, nowA[4]);
        b = allpass (halfB[2], b, nowB[2], diffusion2);
        b = allpass (halfB[3], b, nowB[3], -0.5f * diffusion2);
        outB = delay (halfB[4], b, nowB[4]);

        // The paper's output taps (Table 2), scaled with the tank.
        const auto& t = nowTap;
        left = halfB[1].read (t[0]) + halfB[1].read (t[1]) - halfB[2].read (t[2]) + halfB[4].read (t[3])
               - halfA[1].read (t[4]) - halfA[2].read (t[5]) - halfA[4].read (t[6]);
        right = halfA[1].read (t[7]) + halfA[1].read (t[8]) - halfA[2].read (t[9]) + halfA[4].read (t[10])
                - halfB[1].read (t[11]) - halfB[2].read (t[12]) - halfB[4].read (t[13]);
        left *= 0.6f;
        right *= 0.6f;
    }

private:
    static constexpr std::size_t sheetStages = 8;
    RUMINATION_IN static float sheet (std::array<float, sheetStages>& state, float y) noexcept
    {
        constexpr float c = -0.7f;
        for (auto& z : state)
        {
            const auto out = c * y + z;
            z = y - c * out;
            y = out;
        }
        return y;
    }
    std::array<float, sheetStages> sheetA {}, sheetB {};
    bool metal = false;

    // A shelf (RBJ's cookbook): gain at one end, unity at the other, so a band's gain is exact.
    struct Shelf
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;
        void set (bool low, double hz, double gain, double sampleRate) noexcept
        {
            const auto A = std::sqrt (std::max (gain, 1e-6)), w = 6.283185307179586 * hz / sampleRate, c = std::cos (w);
            const auto alpha = std::sin (w) / 2.0 * std::sqrt (2.0), r = 2.0 * std::sqrt (A) * alpha;
            double n0, n1, n2, d0, d1, d2;
            if (low)
            {
                n0 = A * ((A + 1) - (A - 1) * c + r); n1 = 2 * A * ((A - 1) - (A + 1) * c); n2 = A * ((A + 1) - (A - 1) * c - r);
                d0 = (A + 1) + (A - 1) * c + r; d1 = -2 * ((A - 1) + (A + 1) * c); d2 = (A + 1) + (A - 1) * c - r;
            }
            else
            {
                n0 = A * ((A + 1) + (A - 1) * c + r); n1 = -2 * A * ((A - 1) + (A + 1) * c); n2 = A * ((A + 1) + (A - 1) * c - r);
                d0 = (A + 1) - (A - 1) * c + r; d1 = 2 * ((A - 1) - (A + 1) * c); d2 = (A + 1) - (A - 1) * c - r;
            }
            b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
        }
        RUMINATION_IN float tick (float x) noexcept
        {
            const auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return static_cast<float> (y);
        }
    };
    // In each half: how long the lows, mids and highs ring. The mids' gain per trip through the half, and a low
    // shelf (250 Hz) and a high shelf (3 kHz) taking the lows and highs to theirs.
    struct Bands
    {
        Shelf low, high;
        RUMINATION_IN float tick (float x, float gm) noexcept { return gm * high.tick (low.tick (x)); }
    };

    // Lengths glide to whole samples, so at rest every read is exact (no dulling, the same at any rate) and a
    // change of Size slides rather than steps.
    RUMINATION_IN static float allpass (Line& line, float in, double length, float gain) noexcept
    {
        const auto delayed = line.read (std::max (1.0, length) - 1.0);
        const auto v = in + gain * delayed;
        line.write (v);
        return delayed - gain * v;
    }
    RUMINATION_IN static float delay (Line& line, float in, double length) noexcept
    {
        const auto out = line.read (std::max (1.0, length) - 1.0);
        line.write (in);
        return out;
    }
    static float safety (float x) noexcept
    {
        const auto size = std::abs (x);
        if (size <= 0.6f)
            return x;
        const auto bent = 0.6f + 0.4f * std::tanh ((size - 0.6f) / 0.4f);
        return x < 0.0f ? -bent : bent;
    }

    static constexpr std::size_t parts = 5, taps = 14;
    std::array<double, 4> inputWhole {};
    static constexpr int glideEvery = 16;
    int untilGlide = 0;
    double glideStep = 0.0;
    std::array<double, parts> byLengthA {}, byLengthB {};
    std::array<double, taps> byTap {};
    static constexpr std::array<double, 4> inputLength { 142.0, 107.0, 379.0, 277.0 };
    static constexpr std::array<float, 4> inputGainFull { 0.75f, 0.75f, 0.625f, 0.625f };
    // The paper's halves, with one more allpass (the fourth) in each.
    static constexpr std::array<double, parts> lengthA { 672.0, 4453.0, 1800.0, 557.0, 3720.0 };
    static constexpr std::array<double, parts> lengthB { 908.0, 4217.0, 2656.0, 431.0, 3163.0 };
    static constexpr std::array<double, taps> tapPaper { 266.0, 2974.0, 1913.0, 1996.0, 1990.0, 187.0, 1066.0,
                                                         353.0, 3627.0, 1228.0, 2673.0, 2111.0, 335.0, 121.0 };

    double rate = 48000.0, phase = 0.0, step = 0.0, glide = 0.0002;
    std::array<double, parts> wantA {}, wantB {}, nowA {}, nowB {};
    std::array<double, taps> wantTap {}, nowTap {};
    bool fresh = true;
    std::array<Line, 4> input, inputSide;
    std::array<Line, parts> halfA, halfB;
    Bands bandsA, bandsB;
    std::array<float, 4> inputGain {};
    float bandwidth = 0.0f, bandwidthSide = 0.0f, bw = 0.5f, outA = 0.0f, outB = 0.0f, flip = 1e-18f;
    float gLow = 0.5f, gMid = 0.5f, wantMid = 0.5f, gHigh = 0.5f;
    float diffusion1 = 0.7f, diffusion2 = 0.5f, wantDiffusion2 = 0.5f, excursion = 0.0f;
    bool hold = false;
    Octave octaveA, octaveB;
    float climb = 0.0f, climbCut = 0.01f, lowA = 0.0f, lowB = 0.0f;
    static constexpr int wobbleEvery = 32;
    int moving = 0, untilWobble = 0;
    bool drifting = false;
    float wobA = 0.0f, wobB = 0.0f, byA = 0.0f, byB = 0.0f;
};

// The walls: count reflections between from and to seconds, louder the earlier, alternately off the left and the
// right wall, each a little darker than the last. Fixed by a seed, so a space always sounds the same.
class Walls
{
public:
    static constexpr std::size_t most = 32;

    void prepare (double newRate)
    {
        rate = newRate;
        line.prepare (static_cast<std::size_t> (0.2 * rate * 2.0));
        lineSide.prepare (static_cast<std::size_t> (0.2 * rate * 2.0));
        glide = 1.0 - std::exp (-1.0 / (0.05 * rate));
    }
    void clear() noexcept
    {
        line.clear();
        lineSide.clear();
        dark = darkSide = 0.0f;
        fresh = true;
    }

    bool wipe (std::size_t& room) noexcept
    {
        const bool one = line.wipe (room);
        return lineSide.wipe (room) && one;
    }

    // Reflections come further apart at first and closer together later, as the walls' second and third
    // bounces arrive, until the tail takes over.
    void set (double level, double from, double to, int howMany, double size, double darkHz, double shape = 1.0 / 3.0) noexcept
    {
        n = static_cast<std::size_t> (std::clamp (howMany, 0, static_cast<int> (most)));
        const std::array<double, 5> now { level, from, to, static_cast<double> (n), shape };
        const bool same = now == placedFor; // only the size changed, so they are where they were, times that
        placedFor = now;
        std::uint32_t seed = 0x9e3779b9u;
        for (std::size_t i = 0; i < n; ++i)
        {
            if (same)
            {
                wantTap[i] = std::max (1.0, places[i] * size * rate);
                if (fresh)
                    taps[i] = wantTap[i];
                continue;
            }
            seed = seed * 1664525u + 1013904223u;
            const auto jitter = i == 0 ? 0.0 : (static_cast<double> (seed >> 8) / 16777216.0 - 0.5) * 0.6;
            const auto along = n < 2 ? 0.0 : std::clamp ((static_cast<double> (i) + jitter) / static_cast<double> (n - 1), 0.0, 1.0);
            places[i] = from + (to - from) * std::pow (along, shape);
            const auto t = places[i] * size;
            wantTap[i] = std::max (1.0, t * rate);
            if (fresh)
                taps[i] = wantTap[i];
            const auto g = static_cast<float> (level * std::pow (0.5, 2.0 * along) / std::sqrt (static_cast<double> (n) / 8.0));
            const auto side = (i % 2 == 0) ? 1.0f : 0.35f;
            gainL[i] = g * side;
            gainR[i] = g * (1.35f - side);
        }
        moving = fresh ? 0 : static_cast<int> (20.0 / glide); // twenty times the glide's own time: there, to the last thousandth of a sample
        glideStep = (1.0 - std::pow (1.0 - glide, glideEvery)) / glideEvery;
        untilGlide = 0;
        fresh = false;
        darkStep = onePole (darkHz, rate);
    }

    // The mid and the side in: each reflection of the side keeps its sign, so the near wall answers first.
    RUMINATION_FAST void tick (float in, float side, float& left, float& right) noexcept
    {
        dark += darkStep * (in - dark);
        line.write (dark);
        darkSide += darkStep * (side - darkSide);
        lineSide.write (darkSide);
        left = right = 0.0f;
        if (moving > 0)
        {
            // worked out every so often, with a straight line between
            const bool there = --moving == 0;
            if (untilGlide == 0)
            {
                untilGlide = glideEvery;
                for (std::size_t i = 0; i < n; ++i)
                    byTap[i] = (wantTap[i] - taps[i]) * glideStep;
            }
            --untilGlide;
            for (std::size_t i = 0; i < n; ++i)
                taps[i] = there ? wantTap[i] : taps[i] + byTap[i];
        }
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto v = line.read (taps[i]), s = lineSide.read (taps[i]);
            const auto g = 0.5f * (gainL[i] + gainR[i]);
            left += gainL[i] * v + g * s;
            right += gainR[i] * v - g * s;
        }
    }

private:
    double rate = 48000.0, glide = 0.001;
    Line line, lineSide;
    static constexpr int glideEvery = 16;
    int untilGlide = 0;
    double glideStep = 0.0;
    std::array<double, most> taps {}, wantTap {}, byTap {}, places {};
    std::array<double, 5> placedFor {};
    std::array<float, most> gainL {}, gainR {};
    std::size_t n = 0;
    float dark = 0.0f, darkSide = 0.0f, darkStep = 0.5f;
    int moving = 0;
    bool fresh = true;
};

// The library's Spring was here. It is too heavy for the module, and nothing in this firmware plays it.
}

// A space, from its preset, moved by the player's Size, Decay, Hi Cut and Pre-delay.
class Spaces
{
public:
    struct Settings
    {
        float size = 1.0f, decay = 1.0f;   // times the space's own
        float preDelayMs = -1.0f;          // below 0: the space's own
        float highCut = 0.5f;              // Bright: 0 muffled, 0.5 the space's own, 1 fully open with 12 dB of air
        float shimmer = 0.4f;              // the Shimmer space only
        int type = 3;
        bool freeze = false;
    };

    void prepare (double newRate)
    {
        rate = newRate;
        tank.prepare (rate);
        walls.prepare (rate);
        pre.prepare (static_cast<std::size_t> (0.2 * rate));
        preSide.prepare (static_cast<std::size_t> (0.2 * rate));
        tiltL.prepare (rate);
        tiltR.prepare (rate);
        cloud.prepare (rate);
        metal.prepare (rate);
        echoes.prepare (rate);
        cloudSide.prepare (rate);
        metalSide.prepare (rate);
        echoesSide.prepare (rate);
        quiet = std::numeric_limits<double>::max();
        glide = 1.0 - std::exp (-1.0 / (0.05 * rate));
        fadeStep = static_cast<float> (1.0 / (0.01 * rate));
        sounding = false;
        apply (settings);
    }

    // A change of type fades the old space out over 10 ms, clears it and fades the new one in, so no tail is
    // cut with a click.
    void set (const Settings& s) noexcept
    {
        const auto type = static_cast<std::size_t> (std::clamp (s.type, 1, static_cast<int> (spaces::count) - 1));
        if (sounding && type != current)
        {
            pending = s;
            switching = true;
            return;
        }
        if (switching)
        {
            pending = s;
            return;
        }
        apply (s);
    }

private:
    void apply (const Settings& s) noexcept
    {
        settings = s;
        const auto type = static_cast<std::size_t> (std::clamp (s.type, 1, static_cast<int> (spaces::count) - 1));
        if (type != current)
        {
            tank.clear();
            walls.clear();
            cloud.clear();
            metal.clear();
            echoes.clear();
            cloudSide.clear();
            metalSide.clear();
            echoesSide.clear();
            lowCut1 = lowCut2 = sideCut1 = sideCut2 = 0.0f;
            current = type;
        }
        space = own ? custom : spaces::spacePreset (type);
        const auto size = std::clamp (static_cast<double> (s.size), 0.5, 2.0);
        const auto decay = std::clamp (static_cast<double> (s.decay), 0.25, 4.0);
        // Bright: the middle is the space's own. Down, the top end closes to about 800 Hz and the highs die
        // quickly; up, it opens fully and the highs ring as long as the mids.
        const auto k = std::clamp (static_cast<double> (s.highCut), 0.0, 1.0);
        const auto toward = [k] (double mine, double dark, double open) {
            if (k == 0.5)
                return mine;
            return k < 0.5 ? mine * std::pow (dark / mine, 1.0 - 2.0 * k) : mine * std::pow (open / mine, 2.0 * k - 1.0);
        };
        const auto mid = space.midRt * decay;
        const auto high = std::min (toward (space.highRt * decay, 0.15 * mid, mid), mid * 1.05);
        tank.set (space.size * size, space.lowRt * decay, mid, high, std::min (toward (space.inputHz, 800.0, 20000.0), rate * 0.45), space.diffusion, space.wobble, s.freeze);
        walls.set (s.freeze ? 0.0 : space.early, space.earlyFrom, space.earlyTo, space.earlyCount, size,
                   std::min (toward (space.wallsHz, 1000.0, 18000.0), rate * 0.45), space.earlyShape);
        // And a tilt on what comes out: flat in the middle, 14 dB less above 2.5 kHz at the bottom, 12 dB more at
        // the top.
        const auto tilt = k < 0.5 ? -28.0 * (0.5 - k) : 24.0 * (k - 0.5);
        tiltL.set (tilt);
        tiltR.set (tilt);
        wantPreDelay = std::clamp ((s.preDelayMs < 0.0f ? space.preDelay : s.preDelayMs / 1000.0) * rate, 0.0, 0.19 * rate);
        tank.setWobbleRate (space.wobbleHz);
        tank.setMetal (space.metal > 0.0);
        lowCutStep = static_cast<float> (1.0 - std::exp (-6.283185307179586 * std::max (space.lowCutHz, 1.0) / rate));
        tank.setClimb (type == 6 ? 0.12f + 0.4f * std::clamp (s.shimmer, 0.0f, 1.0f) : 0.0f);   // more per trip sounds synthetic
        if (! sounding)
            preDelay = wantPreDelay;   // nothing heard yet: start where it should be
    }

public:
    // A pedal's own space in place of the type's (Settings still move it); none to go back to the types.
    void use (const spaces::Space* chosen) noexcept
    {
        own = chosen != nullptr;
        if (own)
            custom = *chosen;
        set (settings);
    }

    RUMINATION_FAST Frame tick (Frame in) noexcept
    {
        sounding = true;
        if (cleaning)
        {
            std::size_t room = 128;
            bool done = tank.wipe (room);
            done = walls.wipe (room) && done;
            for (auto* c : { &cloud, &cloudSide })
                done = c->wipe (room) && done;
            for (auto* e : { &echoes, &echoesSide })
                done = e->wipe (room) && done;
            cleaning = ! done;
            return {};
        }
        if (switching)
        {
            loudness -= fadeStep;
            if (loudness <= 0.0f)
            {
                loudness = 0.0f;
                switching = false;
                apply (pending);
                cleaning = true;
                return {};
            }
        }
        else if (loudness < 1.0f)
            loudness = std::min (1.0f, loudness + fadeStep);

        const auto mono = 0.5f * (in.left + in.right), sideIn = 0.5f * (in.left - in.right);
        pre.write (mono);
        preSide.write (sideIn);
        preDelay += glide * (wantPreDelay - preDelay);
        const auto late = preDelay >= 1.0 ? pre.read (preDelay - 1.0) : mono;
        auto lateSide = preDelay >= 1.0 ? preSide.read (preDelay - 1.0) : sideIn;
        float l = 0.0f, r = 0.0f;
        {
            float diffused = 0.0f, diffusedSide = 0.0f;
            auto feed = late;
            if (space.lowCutHz > 0.0)
            {
                lowCut1 += lowCutStep * (feed - lowCut1);   // two poles: no rumble in a long tank
                feed -= lowCut1;
                lowCut2 += lowCutStep * (feed - lowCut2);
                feed -= lowCut2;
            }
            if (space.lowCutHz > 0.0)
            {
                sideCut1 += lowCutStep * (lateSide - sideCut1);
                lateSide -= sideCut1;
                sideCut2 += lowCutStep * (lateSide - sideCut2);
                lateSide -= sideCut2;
            }
            feed = echoes.tick (feed, static_cast<float> (space.echoes));
            // The side as the mid, through its own echoes, cloud and sheet, so the two stay alike. Only while there
            // is a side: after 30 s with none (a mono or centred source), none of it runs, and the space is the mono one.
            quiet = lateSide != 0.0f ? 0.0 : quiet + 1.0;
            if (quiet < 30.0 * rate)
                lateSide = metalSide.tick (cloudSide.tick (echoesSide.tick (lateSide, static_cast<float> (space.echoes)), static_cast<float> (space.cloud)),
                                           static_cast<float> (space.metal));
            else
                lateSide = 0.0f;
            tank.tick (metal.tick (cloud.tick (feed, static_cast<float> (space.cloud)), static_cast<float> (space.metal)), lateSide, l, r, diffused, diffusedSide);
            const auto w = static_cast<float> (space.width);
            const auto mid = 0.5f * (l + r), side = 0.5f * (l - r) * w;
            l = static_cast<float> (space.tank) * (mid + side);
            r = static_cast<float> (space.tank) * (mid - side);
            float wl = 0.0f, wr = 0.0f;
            walls.tick (late, preDelay >= 1.0 ? preSide.read (preDelay - 1.0) : sideIn, wl, wr);
            const auto onset = static_cast<float> (space.onset) * diffused;
            const auto onsetSide = static_cast<float> (space.onset) * diffusedSide;
            l += wl + onset + onsetSide;
            r += wr - 0.6f * (onset - onsetSide);
        }
        const auto level = static_cast<float> (space.level) * loudness;
        return { level * tiltL.tick (l), level * tiltR.tick (r) };
    }

private:
    double rate = 48000.0, preDelay = 0.0, wantPreDelay = 0.0, glide = 0.001;
    Settings settings, pending;
    bool sounding = false, switching = false, cleaning = false;
    float loudness = 1.0f, fadeStep = 0.002f;
    spaces::Space space, custom;
    std::size_t current = 0;
    bool own = false;
    spaces::Tank tank;
    spaces::Walls walls;
    spaces::Line pre, preSide;
    spaces::Tilt tiltL, tiltR;
    spaces::Cloud cloud, cloudSide;
    spaces::Metal metal, metalSide;
    spaces::Echoes echoes, echoesSide;
    double quiet = 0.0;   // samples since the side was last heard
    float lowCut1 = 0.0f, lowCut2 = 0.0f, sideCut1 = 0.0f, sideCut2 = 0.0f, lowCutStep = 0.0f;

};
}
