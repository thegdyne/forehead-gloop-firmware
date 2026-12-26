// A Gloop: a Daisy Seed and what is wired to it. It runs the file you would flash to the real one.
// The wiring is from the pin list Cutlasses publish in github.com/cutlasses/GloopTest, and the parts are from ST's manual for the STM32H750 (RM0433).
// Only what a firmware can notice is here. A thing the real chip takes time over is mostly done at once.
#pragma once
#include "Chip.h"
#include "../Screen.h"
#include <array>
#include <atomic>
#include <cstdio>

namespace board
{
class Board final : public runr::Firmware, private Bus
{
public:
    static constexpr u32 kSdram = 64u << 20;

    // What a file for the Seed starts with: where the stack is, and where to begin
    static bool looksRight (const u8* file, size_t size)
    {
        if (size < 1024 || size > Chip::kFlashSize) return false;
        u32 stack, begin;
        std::memcpy (&stack, file, 4);
        std::memcpy (&begin, file + 4, 4);
        return (stack >> 24 == 0x20 || stack >> 24 == 0x24) && (begin & 1) && begin - Chip::kFlash < size;
    }

    Board (const u8* file, size_t size)
    {
        std::copy (file, file + std::min (size, flash.size()), flash.begin());
        for (auto& p : in) p = 0xffff; // nothing pressed
        in[3] &= ~(1u << 11);          // no trigger
        for (auto& p : pots) p = 0;
        for (auto& j : cv) j = 0;
        for (auto& w : wanted) w = 0;
        for (auto& d : shown) d = 0;
    }

    // ---- Runr's side
    size_t floatsNeeded (int) const override { return kSdram / sizeof (float); }
    void begin (int rate, float* memory, uint32_t) override
    {
        every = std::max (1, (int) std::lround (rate / 48000.)); // it only works at 48000, so at 96000 it does every other sample
        chip.memory (0x00000000, itcm.data(), (u32) itcm.size());
        chip.memory (0x08000000, flash.data(), (u32) flash.size());
        chip.memory (0x20000000, dtcm.data(), (u32) dtcm.size());
        chip.memory (0x24000000, axi.data(), (u32) axi.size());
        chip.memory (0x30000000, sram.data(), (u32) sram.size());
        chip.memory (0x38000000, backup.data(), (u32) backup.size());
        chip.memory (0x90000000, store.data(), (u32) store.size());
        for (u32 i = 0; i < 4; ++i) chip.memory (0xc0000000 + (i << 24), reinterpret_cast<u8*> (memory) + (i << 24), 1u << 24);
        chip.load (flash.data());
        u32 start;
        std::memcpy (&chip.r[13], flash.data(), 4);
        std::memcpy (&start, flash.data() + 4, 4);
        chip.start (start);
    }

    void play (const float* input, float* outA, float* outB, int n, const float* jacks) override
    {
        for (int i = 0; i < n; ++i)
        {
            if (jacks && i % runr::kJackEvery == 0)
                for (int k = 0; k < 4; ++k) cv[k] = jacks[i / runr::kJackEvery * 4 + k];
            sum += input[i];
            if (++turnOf == every)
            {
                lastA = nextA, lastB = nextB;
                sample (sum / (float) every, nextA, nextB);
                sum = 0, turnOf = 0;
            }
            const float way = (float) (turnOf + 1) / (float) every;
            outA[i] = lastA + (nextA - lastA) * way;
            outB[i] = lastB + (nextB - lastB) * way;
            if (turnOf == 0 && ++within == kSlice / 4)
            {
                within = 0;
                quarter();
            }
        }
    }

    void turn (int i, double by, double) override
    {
        part[i] += by / 6;
        const int steps = (int) part[i];
        part[i] -= steps;
        wanted[i] = std::clamp (wanted[i] + steps, -8, 8); // so it stops soon after the hand does
    }
    void click (int i, double) override { ++clicks[i]; }
    void pot (int i, float v) override { pots[i] = v; }
    void record (bool down, double) override { press (0, down); }
    void clear (bool down, double) override { press (1, down); }
    void setup (bool down, double) override { press (2, down); }

    void tick (double) override {}
    const uint8_t* draw (double) override
    {
        for (size_t i = 0; i < dots.size(); ++i) dots[i] = shown[i / 1024 * 128 + i % 128] >> (i / 128 % 8) & 1;
        if (chip.stopped)
        {
            char t[40];
            std::snprintf (t, sizeof (t), "STOPPED AT %08X", (unsigned) chip.stopped);
            screen.wipe();
            screen.text (t, 0, 0);
            return screen.dots;
        }
        return dots.data();
    }
    runr::Lights lights() const override
    {
        runr::Lights l;
        const u32 b = lit[0], c = lit[1];
        l.column[0] = b >> 6 & 1, l.column[1] = b >> 7 & 1, l.column[2] = c & 1, l.column[3] = c >> 4 & 1;
        return l;
    }

    // What the firmware has written to the board's own storage: each piece as where it goes and what it is
    void save (char* text, size_t size) const override
    {
        size_t used = 0;
        const auto add = [&] (const char* how, unsigned x) { used += (size_t) std::snprintf (text + used, size - used, how, x); };
        if (size) *text = 0;
        for (size_t at = 0; at < store.size(); at += 16)
        {
            if (std::all_of (store.begin() + (long) at, store.begin() + (long) at + 16, [] (u8 b) { return b == 255; })) continue;
            if (used + 48 > size) break;
            add ("%x ", (unsigned) at);
            for (size_t i = 0; i < 16; ++i) add ("%02x", store[at + i]);
            add (" ", 0);
        }
    }
    void load (const char* text) override
    {
        unsigned at;
        char bytes[33];
        int used = 0;
        for (; std::sscanf (text, "%x %32s%n", &at, bytes, &used) == 2; text += used)
        {
            if (std::strlen (bytes) != 32 || at + 16 > store.size()) return;
            for (size_t i = 0; i < 16; ++i)
            {
                unsigned b = 255;
                std::sscanf (bytes + i * 2, "%2x", &b);
                store[at + i] = (u8) b;
            }
        }
    }
    void describe (char* text, size_t size) const override
    {
        if (chip.stopped) std::snprintf (text, size, "the firmware stopped at %08x", (unsigned) chip.stopped);
        else if (size) *text = 0;
    }

    u64 steps() const { return chip.steps; }
    int budget = 60000; // steps for everything but the sound, each thousandth of a second. The real one has more, and spends it waiting

private:
    static constexpr int kSlice = 48; // samples in what the firmware takes for a thousandth of a second

    // ---- memory
    std::vector<u8> flash = std::vector<u8> (Chip::kFlashSize, 0xff), itcm = std::vector<u8> (1 << 16), dtcm = std::vector<u8> (1 << 17), axi = std::vector<u8> (1 << 19),
                    sram = std::vector<u8> (1 << 19), backup = std::vector<u8> (1 << 16), store = std::vector<u8> (8 << 20, 0xff);
    Chip chip { *this };

    // ---- the panel
    std::atomic<u32> in[9];                // each port's pins, as the outside sets them
    std::atomic<float> pots[4], cv[4];
    std::atomic<int> wanted[4], clicks[4] = {};
    double part[4] = {};
    struct Turning { int way = 0, at = 0, press = 0; } hands[4];
    std::atomic<int> downs[3] = {}, held[3] = {};
    int heldFor[3] = {};
    std::array<std::atomic<u8>, 1024> shown;
    std::array<u8, 1024> glass {};
    std::array<u8, 8192> dots {};
    std::atomic<u32> lit[2] = {};
    int page = 0, across = 0;
    struct Words : runr::Screen { using Screen::dots, Screen::wipe, Screen::text; } screen;

    void press (int which, bool down)
    {
        if (down) ++downs[which];
        held[which] = down;
    }
    void pin (int port, int n, bool high) { if (high) in[port] |= 1u << n; else in[port] &= ~(1u << n); }
    // Hands on the panel, once a millisecond. A quick press lasts long enough for the firmware to be sure of it
    void hands1ms()
    {
        static constexpr int buttons[] = { 2, 3, 0 }; // record, clear, menu: port A
        for (int i = 0; i < 3; ++i)
        {
            if (heldFor[i] > 0) --heldFor[i];
            else if (heldFor[i] < 0) ++heldFor[i];
            else if (downs[i] > 0) { --downs[i]; heldFor[i] = kPress; pin (0, buttons[i], false); }
            else if (! held[i] && ! (in[0] >> buttons[i] & 1)) { pin (0, buttons[i], true); heldFor[i] = -kPress; }
        }
        struct Pins { int port[3], n[3]; };
        static constexpr Pins pins[] = { { { 1, 1, 0 }, { 15, 14, 1 } }, { { 2, 2, 2 }, { 10, 9, 11 } }, { { 3, 2, 1 }, { 2, 8, 12 } }, { { 2, 0, 0 }, { 2, 5, 4 } } }; // a, b, press
        for (int i = 0; i < 4; ++i)
        {
            auto& h = hands[i];
            const auto& p = pins[i];
            if (! h.way && wanted[i])
            {
                h.way = wanted[i] > 0 ? 1 : -1;
                wanted[i] -= h.way;
                h.at = 0;
            }
            if (h.way) // one click of the knob: one contact closes, then the other, and they open in the same order
            {
                const int first = h.way > 0 ? 0 : 1, second = 1 - first, step = h.at / kContact;
                if (h.at % kContact == 0) pin (p.port[step & 1 ? second : first], p.n[step & 1 ? second : first], step > 1);
                if (++h.at == 4 * kContact) h.way = 0;
            }
            if (h.press > 0 && --h.press == kPress) pin (p.port[2], p.n[2], true);
            if (! h.press && clicks[i] > 0) { --clicks[i]; h.press = 2 * kPress; pin (p.port[2], p.n[2], false); }
        }
    }
    static constexpr int kPress = 30, kContact = 2;

    void oled (u8 b)
    {
        if (R (0x58020814) >> 12 & 1) // pin C12: it's a picture and not a command
        {
            const int x = across++ - 2;
            if (x >= 0 && x < 128) glass[(size_t) (page * 128 + x)] = b;
            if (x == 127) for (int i = 0; i < 128; ++i) shown[(size_t) (page * 128 + i)] = glass[(size_t) (page * 128 + i)];
        }
        else if ((b & 0xf8) == 0xb0) page = b & 7;
        else if (b < 16) across = (across & 0xf0) | b;
        else if (b < 24) across = (across & 15) | (b & 7) << 4;
    }
    u16 analogue() const // one pin, and eight things that take turns on it
    {
        const u32 a = get (0x58020014), b = get (0x58020414), c = get (0x58020814);
        static constexpr u8 what[] = { 0, 5, 4, 1, 6, 7, 2, 3 }; // 0 to 3 are pots, 4 to 7 jacks
        const u8 w = what[(a >> 7 & 1) | (b >> 1 & 1) << 1 | (c >> 1 & 1) << 2];
        const float v = w < 4 ? 1 - pots[w] : .5f - .5f * cv[w - 4]; // both are upside down on the board
        return (u16) (65535 * std::clamp (v, 0.f, 1.f));
    }

    // ---- registers
    std::vector<u32> regs = std::vector<u32> (6 * kSpan / 4), core = std::vector<u32> (0x10000 / 4);
    static constexpr u32 kSpan = 0x30000;
    static int span (u32 a)
    {
        switch (a >> 24) { case 0x40: return 0; case 0x48: return 1; case 0x50: return 2; case 0x51: return 3; case 0x52: return 4; case 0x58: return 5; default: return -1; }
    }
    static size_t index (u32 a) { const int k = span (a); return k < 0 || (a & 0xffffff) >= kSpan ? 0 : ((size_t) k * kSpan + (a & 0xffffff)) / 4; }
    u32& R (u32 a) { return regs[index (a)]; }
    u32 get (u32 a) const { return regs[index (a)]; }

    u8 pending[160] = {}, enabled[160] = {}, order[160] = {};
    bool sysTick = false, inside = false;
    u32 vectors = Chip::kFlash;
    double counter = 0; // of the 200 MHz timer
    u64 ms = 0;
    int within = 0, quarters = 0, every = 1, turnOf = 0;
    float sum = 0, lastA = 0, lastB = 0, nextA = 0, nextB = 0;
    u32 dice = 1;

    // DMA: things that copy by themselves. 16 of them, each with a number saying who it copies for
    u32 dmaFlags[16] = {}, dmaItems[16] = {};
    static u32 stream (int s) { return (s < 8 ? 0x40020010u : 0x40020410u) + 0x18u * (u32) (s & 7); }
    int served (u32 who, int direction) const // the one that is on, or -1
    {
        for (int s = 0; s < 16; ++s)
            if ((get (stream (s)) & 1) && (get (0x40020800 + 4 * (u32) s) & 127) == who && (direction < 0 || (int) (get (stream (s)) >> 6 & 3) == direction)) return s;
        return -1;
    }
    void reached (int s, bool end)
    {
        static constexpr u8 irq[] = { 11, 12, 13, 14, 15, 16, 17, 47, 56, 57, 58, 59, 60, 68, 69, 70 };
        dmaFlags[s] |= end ? 32 : 16;
        if (R (stream (s)) & (end ? 16 : 8)) pending[irq[s]] = 1;
    }
    void dmaBegan (int s)
    {
        const u32 a = stream (s);
        dmaItems[s] = R (a + 4);
        if ((R (0x40020800 + 4 * (u32) s) & 127) != 38) return; // 38 is the screen, and all of it goes at once
        for (u32 i = 0; i < dmaItems[s]; ++i) oled (chip.read<u8> (R (a + 12) + i));
        R (a) &= ~1u;
        R (a + 4) = 0;
        reached (s, false);
        reached (s, true);
    }

    // ---- sound: one sample out of what the firmware left, and one in for it to find
    int soundOut = -1, soundIn = -1;
    u32 soundAt = 0;
    void sample (float input, float& a, float& b)
    {
        a = b = 0;
        if (soundOut < 0) return;
        const u32 to = R (stream (soundOut) + 12) + soundAt * 8, from = R (stream (soundIn) + 12) + soundAt * 8, all = dmaItems[soundIn] / 2;
        const auto out = [&] (u32 at) { return (float) ((i32) (chip.read<u32> (at) << 8) >> 8) / 8388608.f; }; // 24 bits
        a = out (to);
        b = out (to + 4);
        const u32 x = (u32) (i32) (std::clamp (input, -1.f, 1.f) * 8388607.f) & 0xffffff;
        chip.write<u32> (from, x);
        chip.write<u32> (from + 4, x);
        ++soundAt;
        const bool end = soundAt == all;
        if (! end && soundAt != all / 2) return;
        if (end) soundAt = 0;
        reached (soundIn, end);
        reached (soundOut, end);
#ifdef CHIP_COST
        const u64 was = cost.spent;
#endif
        interrupts();
#ifdef CHIP_COST
        cost.most = std::max (cost.most, cost.spent - was);
#endif
    }

    // ---- time
    void quarter() // of a millisecond
    {
        if (chip.stopped) return;
        counter += 50000;
        if (++quarters == 4)
        {
            quarters = 0;
            ++ms;
            hands1ms();
            lit[0] = R (0x58020414);
            lit[1] = R (0x58020814);
            if (sysTick) tickDue = true;
            const int o = served (87, 1) >= 0 ? served (87, 1) : served (88, 1), i = served (87, 0) >= 0 ? served (87, 0) : served (88, 0);
            if ((o < 0 || i < 0) != (soundOut < 0)) soundAt = 0;
            soundOut = o < 0 || i < 0 || dmaItems[i] < 4 ? -1 : o;
            soundIn = i;
        }
        if (converting)
        {
            const int s = served (9, -1);
            if (s >= 0)
            {
                const u32 a = stream (s);
                for (u32 i = 0; i < dmaItems[s]; ++i) chip.write<u16> (R (a + 12) + 2 * i, analogue());
                if (! (R (a) >> 8 & 1)) // just the once
                {
                    R (a) &= ~1u;
                    R (0x40022008) &= ~4u;
                    converting = false;
                }
                reached (s, false);
                reached (s, true);
            }
        }
        interrupts();
        if (! chip.stopped) chip.run (budget / 4);
    }
    bool tickDue = false, converting = false;
    void interrupts()
    {
        if (chip.off || inside) return;
        inside = true;
        if (tickDue)
        {
            tickDue = false;
            chip.call (chip.read<u32> (vectors + 4 * 15));
        }
        while (! chip.stopped)
        {
            int next = -1;
            for (int i = 0; i < 160; ++i)
                if (pending[i] && enabled[i] && (next < 0 || order[i] < order[next])) next = i;
            if (next < 0) break;
            pending[next] = 0;
            chip.call (chip.read<u32> (vectors + 4 * (16 + (u32) next)));
        }
        inside = false;
    }

    // ---- what the firmware reads and writes
    static constexpr u32 kDmaShift[] = { 0, 6, 16, 22 };
    u32 read (u32 address, int bytes) override
    {
        const u32 w = address & ~3u;
        const u32 x = address >> 24 == 0xe0 ? readCore (w) : readPart (w);
        return bytes == 4 ? x : x >> (address & 3) * 8 & (bytes == 2 ? 0xffff : 0xff);
    }
    u32 readPart (u32 w)
    {
        u32 x = get (w);
        if ((w & 0xffffc3ff) == 0x58020010) return in[std::min (8u, w >> 10 & 15)];
        switch (w)
        {
            case 0x58024400: // clocks are ready as soon as they're on
            {
                static constexpr u8 pair[][2] = { { 0, 2 }, { 7, 8 }, { 12, 13 }, { 16, 17 }, { 24, 25 }, { 26, 27 }, { 28, 29 } };
                for (const auto& p : pair) x = (x & ~(1u << p[1])) | (x >> p[0] & 1) << p[1];
                return x | 3 << 14;
            }
            case 0x58024410: return (x & ~0x38u) | (x & 7) << 3;
            case 0x58024470: case 0x58024474: return (x & ~2u) | (x & 1) << 1;
            case 0x58024804: case 0x58024818: return x | 1 << 13;
            case 0x5802480c: return x | 1 << 16 | 1 << 26;
            case 0x52005008: return 14 | 16 << 8; // the storage is never busy
            case 0x52005020: return 0;
            case 0x52004158: return 0;
            case 0x40013014: return x | 1 << 12 | 11; // the screen always has room
            case 0x40000024: counter += 40; return (u32) (u64) counter;
            case 0x48021804: return 1;
            case 0x48021808: dice ^= dice << 13; dice ^= dice >> 17; return dice ^= dice << 5;
            case 0x40022000: return x | 1 | 1 << 12;
            case 0x40022040: return analogue();
            case 0x40005418: case 0x40005818: case 0x40005c18: case 0x58001c18: return x | 1;
            case 0x40020000: case 0x40020004: case 0x40020400: case 0x40020404:
            {
                x = 0;
                for (u32 i = 0; i < 4; ++i) x |= dmaFlags[(w >> 10 & 1) * 8 + (w >> 2 & 1) * 4 + i] << kDmaShift[i];
                return x;
            }
            default: return x;
        }
    }
    void write (u32 address, u32 value, int bytes) override
    {
        const u32 w = address & ~3u, shift = (address & 3) * 8, mask = bytes == 4 ? ~0u : ((1u << bytes * 8) - 1) << shift;
        if (address >> 24 == 0xe0) { writeCore (address, w, value, shift, mask, bytes); return; }
        if (w == 0x40013020) { for (int i = 0; i < bytes; ++i) oled ((u8) (value >> 8 * i)); return; }
        if (w == 0x52005020) { for (int i = 0; i < bytes; ++i) stored ((u8) (value >> 8 * i)); return; }
        if (span (address) < 0) return;
        const u32 was = R (w), x = (was & ~mask) | (value << shift & mask);
        if ((w & 0xffffc3ff) == 0x58020018) // sets some pins and clears others
        {
            u32& pins = R (w - 4);
            pins = (pins | (x & 0xffff)) & ~(x >> 16);
            return;
        }
        for (int k = 0; k < 4; ++k)
        {
            static constexpr u32 wires[] = { 0x40005400, 0x40005800, 0x40005c00, 0x58001c00 };
            static constexpr u8 irq[] = { 31, 33, 72, 95 };
            const u32 a = wires[k];
            if (w - a >= 0x2c) continue;
            if (w == a + 0x18) return;
            if (w == a + 0x1c) { R (a + 0x18) &= ~x; return; }
            R (w) = x;
            if (w == a && ! (x & 1)) R (a + 0x18) = 0;
            if (w == a + 4 && (x >> 13 & 1)) // calling another board. Nothing is plugged in, so nobody answers
            {
                R (w) &= ~(1u << 13);
                R (a + 0x18) |= 3 << 4;
            }
            if (R (a) & R (a + 0x18) & 3 << 4) pending[irq[k]] = 1;
            return;
        }
        switch (w)
        {
            case 0x40022000: R (w) = was & ~x; return;
            case 0x40022008: // the converter: calibrate, start, stop. Writing a 0 to on or start does nothing
            {
                u32 y = (x & ~(1u << 31)) | (was & 5);
                if ((y & 5) == 5) converting = true;
                if (y >> 4 & 1) { y &= ~20u; converting = false; }
                if (y >> 1 & 1) y &= ~3u;
                R (w) = y;
                return;
            }
            case 0x40020008: case 0x4002000c: case 0x40020408: case 0x4002040c:
                for (u32 i = 0; i < 4; ++i) dmaFlags[(w >> 10 & 1) * 8 + (w >> 2 & 1) * 4 + i] &= ~(x >> kDmaShift[i]);
                return;
            default: break;
        }
        R (w) = x;
        if (w == 0x52005014 || w == 0x52005018) storage (w == 0x52005018);
        for (int s = 0; s < 16; ++s)
            if (w == stream (s) && (x & 1) && ! (was & 1)) dmaBegan (s);
    }

    // The 8 MB storage beside the chip
    u32 storeAt = 0;
    void storage (bool address)
    {
        const u32 how = R (0x52005014), what = how & 255, a = R (0x52005018) & 0x7fffff;
        if ((how >> 26 & 3) || ! address) return;
        storeAt = a;
        const u32 size = what == 0x20 || what == 0xd7 ? 0x1000u : what == 0x52 ? 0x8000u : what == 0xd8 ? 0x10000u : 0;
        if (size) std::fill_n (store.begin() + (long) (a & ~(size - 1)), size, (u8) 255);
    }
    void stored (u8 b)
    {
        const u32 what = R (0x52005014) & 255;
        if (what != 0x02 && what != 0x32 && what != 0x38) return;
        store[storeAt & 0x7fffff] &= b;
        storeAt = (storeAt & ~255u) | ((storeAt + 1) & 255);
    }

    // The parts that belong to the processor itself
    u32 readCore (u32 w)
    {
        switch (w)
        {
            case 0xe000e010: return core[0xe010 / 4] | 1 << 16;
            case 0xe000ed00: return 0x411fc271;
            case 0xe000ed08: return vectors;
            case 0xe000ed80: return 0;
            case 0xe0001004: counter += 40; return (u32) (u64) (counter * 2.4);
            default: return core[(w & 0xffff) / 4];
        }
    }
    void writeCore (u32 address, u32 w, u32 value, u32 shift, u32 mask, int bytes)
    {
        const u32 at = address & 0xffff;
        const auto each = [&] (u32 first, u8* list, u8 to) {
            for (u32 i = 0; i < 32; ++i)
                if (value >> i & 1 && (at - first) * 8 + i < 160) list[(at - first) * 8 + i] = to;
        };
        if (at >= 0xe400 && at < 0xe4a0) { for (int i = 0; i < bytes; ++i) order[at - 0xe400 + (u32) i] = (u8) (value >> 8 * i); return; }
        if (at >= 0xe100 && at < 0xe120) return each (0xe100, enabled, 1);
        if (at >= 0xe180 && at < 0xe1a0) return each (0xe180, enabled, 0);
        if (at >= 0xe200 && at < 0xe220) return each (0xe200, pending, 1);
        if (at >= 0xe280 && at < 0xe2a0) return each (0xe280, pending, 0);
        u32& c = core[(w & 0xffff) / 4];
        c = (c & ~mask) | (value << shift & mask);
        if (w == 0xe000ed08) vectors = c;
        if (w == 0xe000e010) sysTick = (c & 3) == 3;
    }
};
} // namespace board
