// What a firmware is, to Gloop Firmware Runr: everything that goes in from the panel, and everything that comes out.
// This stays as it is. The plugin is built round it, and so is the module, so a firmware that keeps to it runs in both.
//
// To make one: copy firmware/example, and write a TheFirmware that does what this one lists. Nothing else needs touching.
//
// Two things call it. The sound calls play(), and only that, and mustn't be kept waiting. The controls call the rest, one at a time,
// about 100 times a second. What a control changes gets to play() through std::atomic or a queue. On the module, both
// are the same processor and there is no memory to ask for: no new, no std::vector, no locks.
#pragma once
#include <cstddef>
#include <cstdint>

namespace runr
{
constexpr int kColumns = 4;                      // each has an encoder, a lamp, a pot and a jack
constexpr int kAcross = 128, kDown = 64;         // dots on the screen
constexpr int kJackEvery = 32;                   // samples between readings of the jacks
constexpr float kJackVolts = 5;                  // what a jack's 1 stands for

struct Lights
{
    bool column[kColumns] = {}, record = false, setup = false;
};

class Firmware
{
public:
    virtual ~Firmware() = default;

    // ---- starting. Each is called once, in this order, before the rest. Only load() may come sooner
    virtual size_t floatsNeeded (int rate) const = 0;               // the memory it wants, for recordings and long delays
    virtual void begin (int rate, float* memory, uint32_t seed) = 0; // the memory is all zero, and is its own from then on

    // ---- sound. in is mono. jacks has four values from -1 to 1 for every 32 samples. n is any size, up to 512
    virtual void play (const float* in, float* outA, float* outB, int n, const float* jacks) = 0;

    // ---- controls. ms is a clock in milliseconds that only goes up
    virtual void turn (int column, double by, double ms) = 0; // the encoder. 1 is the smallest step, 8 or more is a fast spin. Clockwise is more
    virtual void click (int column, double ms) = 0;           // the encoder, pressed
    virtual void pot (int column, float value) = 0;           // 0 to 1. Each is told once at the start, too
    virtual void record (bool down, double ms) = 0;
    virtual void trigger (double ms) { record (true, ms); record (false, ms); } // into the Rec jack. The same as a press, unless a firmware says otherwise
    virtual void clear (bool down, double ms) = 0;
    virtual void setup (bool down, double ms) = 0;
    virtual void patched (int, bool) {}                       // there is a cable in that jack. The module can't tell, so it never says

    // A press can nudge the encoder first. remember() comes before every turn that might be that, and putBack() undoes it.
    virtual void remember (int) {}
    virtual void putBack (int) {}

    // ---- about 100 times a second, then the screen, about 30 times: kAcross x kDown bytes, 1 is lit
    virtual void tick (double ms) = 0;
    virtual const uint8_t* draw (double ms) = 0;
    virtual Lights lights() const = 0;

    // ---- what is kept when the power is off, as a line of text. Whole numbers only: some countries write 0,5
    virtual void save (char* text, size_t size) const { if (size) *text = 0; }
    virtual void load (const char*) {}

    virtual void describe (char* text, size_t size) const { if (size) *text = 0; } // one line for the log of a play test
};
} // namespace runr
