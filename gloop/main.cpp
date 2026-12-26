// A firmware on the real module: this is what stands between runr::Firmware and the Gloop. The same firmware runs in Runr.
// The board is a Daisy Seed. The pin numbers are from the list Cutlasses publish in github.com/cutlasses/GloopTest.
// What a firmware asks to have kept goes in the last 4 KB of the board's 8 MB of storage. The original keeps its settings and
// calibration in the first 8 KB, and nothing here writes there.
//
// Hold Setup while it starts to see how hard the processor is working, in the bottom corner: the most in the last second, and the
// most since it started, in per cent of the time there is. Over 100 is a gap in the sound.
#include "TheFirmware.h"
#include "../runr/Knob.h"
#include "../runr/Screen.h"
#include "daisy_seed.h"
#include "dev/oled_ssd130x.h"
#include <atomic>
#include <cstdio>
#include <new>

using namespace daisy;

namespace
{
constexpr int kRate = 48000, kBlock = 48;
constexpr int kReads = (kBlock + runr::kJackEvery - 1) / runr::kJackEvery;

// ---- memory. Whatever a firmware asks for as it starts is handed out once and never given back
constexpr size_t kStore = 64u << 20, kQuick = 400u << 10;
alignas (32) uint8_t DSY_SDRAM_BSS store[kStore]; // big and slow: the recording and the long delays
alignas (32) uint8_t quick[kQuick];               // small and fast
size_t storeUsed = 0, quickUsed = 0;
volatile bool full = false;

// The chip keeps what it used last close by, in 4 KB, four deep. Delay lines all move along together, so if they began at matching places
// they would all want the same spot there, and push each other out. So each begins a little further along than the last.
size_t apart (const uint8_t* next)
{
    static size_t begins = 0;
    begins = (begins + 224) & 4095;
    return (begins - reinterpret_cast<size_t> (next)) & 4095;
}

void* hand (size_t bytes)
{
    bytes = (bytes + 31) & ~(size_t) 31;
    if (bytes >= 1024)
    {
        const size_t a = apart (quick + quickUsed), b = apart (store + storeUsed);
        if (bytes <= (64u << 10) && quickUsed + a + bytes <= kQuick) quickUsed += a;
        else if (storeUsed + b + bytes <= kStore) storeUsed += b;
    }
    if (bytes <= (64u << 10) && quickUsed + bytes <= kQuick)
    {
        quickUsed += bytes;
        return quick + quickUsed - bytes;
    }
    if (storeUsed + bytes > kStore)
    {
        full = true;
        while (true) {}
    }
    storeUsed += bytes;
    return store + storeUsed - bytes;
}

alignas (TheFirmware) uint8_t DTCM_MEM_SECTION place[sizeof (TheFirmware)]; // the fastest there is
TheFirmware* firmware = nullptr;
DaisySeed seed_;

// ---- the panel
struct Wires { Pin a, b, press; };
constexpr Wires wires[runr::kColumns] = { { seed::D30, seed::D29, seed::D24 }, { seed::D2, seed::D3, seed::D1 }, { seed::D5, seed::D4, seed::D0 }, { seed::D31, seed::D22, seed::D23 } };
constexpr Pin buttonPins[] = { seed::D28, seed::D16, seed::D25 }; // record, clear, setup
constexpr Pin lampPins[runr::kColumns] = { seed::D13, seed::D14, seed::D15, seed::D21 };
constexpr int potAt[runr::kColumns] = { 0, 3, 6, 7 }, jackAt[runr::kColumns] = { 2, 1, 4, 5 }; // which of the eight things on the one analogue pin

Encoder encoders[runr::kColumns];
Switch buttons[3];
GPIO lamps[runr::kColumns], trigger;

std::atomic<int> turned[runr::kColumns], presses[runr::kColumns], triggers;
std::atomic<uint32_t> turnedAt[runr::kColumns]; // the time between the last two clicks of the knob, in milliseconds
std::atomic<bool> held[3];
uint32_t lastClick[runr::kColumns];

float level (int k) { return std::clamp (1 - seed_.adc.GetMuxFloat (0, (uint8_t) k), 0.f, 1.f); } // they are upside down on the board

void hands() // a thousand times a second
{
    const uint32_t now = System::GetNow();
    for (int i = 0; i < runr::kColumns; ++i)
    {
        encoders[i].Debounce();
        if (const int by = (int) encoders[i].Increment())
        {
            turnedAt[i] = now - lastClick[i];
            lastClick[i] = now;
            turned[i] += by;
        }
        if (encoders[i].RisingEdge()) ++presses[i];
    }
    for (int i = 0; i < 3; ++i)
    {
        buttons[i].Debounce();
        held[i] = buttons[i].Pressed();
    }
    static bool was = true;
    const bool is = trigger.Read();
    if (is && ! was) ++triggers;
    was = is;
}

// ---- sound
std::atomic<uint32_t> worst; // ticks of the clock
uint32_t blockTicks = 1;

void sound (AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t n)
{
    const uint32_t began = DWT->CYCCNT;
    hands();
    float jacks[kReads * runr::kColumns];
    for (int k = 0; k < runr::kColumns; ++k)
    {
        float v = level (jackAt[k]) * 2 - 1;
        if (std::fabs (v) < .012f) v = 0; // an empty jack isn't quite nothing
        for (int r = 0; r < kReads; ++r) jacks[r * runr::kColumns + k] = v;
    }
    firmware->play (in[0], out[0], out[1], (int) n, jacks);
    const uint32_t took = DWT->CYCCNT - began;
    if (took > worst) worst = took;
}

// ---- the screen, an SH1106
class Glass
{
public:
    void begin()
    {
        SSD130x4WireSpiTransport::Config c;
        c.pin_config.dc = seed::D6;
        c.pin_config.reset = seed::D27;
        wire.Init (c);
        static constexpr uint8_t start[] = { 0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0x00, 0x40, 0xad, 0x8b, 0xa1, 0xc8, 0xda, 0x12, 0x81, 0x8f, 0xd9, 0x25, 0xdb, 0x34, 0xa4, 0xa6 };
        for (auto b : start) wire.SendCommand (b);
        for (int p = 0; p < 8; ++p) send (p); // black before it lights
        wire.SendCommand (0xaf);
    }
    void show (const uint8_t* dots) // only the rows that changed
    {
        for (int p = 0; p < 8; ++p)
        {
            uint8_t now[runr::kAcross] = {};
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < runr::kAcross; ++x)
                    if (dots[(p * 8 + y) * runr::kAcross + x]) now[x] |= (uint8_t) (1 << y);
            if (! std::memcmp (now, rows[p], sizeof (now))) continue;
            std::memcpy (rows[p], now, sizeof (now));
            send (p);
        }
    }

private:
    void send (int p)
    {
        wire.SendCommand ((uint8_t) (0xb0 + p));
        wire.SendCommand (0x02); // it has 132 across, and 128 show
        wire.SendCommand (0x10);
        wire.SendData (rows[p], runr::kAcross);
    }
    SSD130x4WireSpiTransport wire;
    uint8_t rows[8][runr::kAcross] = {};
};
// ---- what is kept when the power is off. A few seconds after it last changed, so turning a knob doesn't wear the storage out
class Kept
{
public:
    void load()
    {
        const auto* there = reinterpret_cast<const char*> (0x90000000 + kAt);
        if (std::memcmp (there, mark, sizeof (mark)) || there[sizeof (text) - 1]) return;
        std::memcpy (text, there, sizeof (text));
        if (const char* name = text + sizeof (mark); ! std::strcmp (name, TheFirmware::name)) firmware->load (name + std::strlen (name) + 1);
    }
    void look (uint32_t now) // twice a second
    {
        if (now - last < 500) return;
        last = now;
        char next[sizeof (text)] = {};
        std::memcpy (next, mark, sizeof (mark));
        const size_t from = sizeof (mark) + std::strlen (TheFirmware::name) + 1;
        std::strcpy (next + sizeof (mark), TheFirmware::name);
        firmware->save (next + from, sizeof (next) - from - 1);
        if (! known) // as it starts
        {
            std::memcpy (text, next, sizeof (text));
            known = true;
        }
        if (! std::memcmp (next, text, sizeof (text))) return;
        if (std::memcmp (next, seen, sizeof (seen)))
        {
            std::memcpy (seen, next, sizeof (seen));
            since = now;
        }
        else if (now - since >= 2000)
        {
            std::memcpy (text, next, sizeof (text));
            seed_.qspi.EraseSector (kAt);
            seed_.qspi.Write (kAt, sizeof (text), reinterpret_cast<uint8_t*> (text));
        }
    }

private:
    static constexpr uint32_t kAt = (8u << 20) - 4096;
    static constexpr char mark[8] = "RUNR 1 ";
    alignas (32) char text[512] = {}, seen[512] = {};
    uint32_t last = 0, since = 0;
    bool known = false;
};
Kept kept;
Glass glass;
runr::Screen words;

// How far one click of the knob goes. It has about 24 in a turn: two a second is the smallest step, and a spin covers ground
double stride (uint32_t between) { return std::clamp (500. / std::max (1u, (unsigned) between), 1., 8.); }
} // namespace

void* operator new (size_t n) { return hand (n); }
void* operator new[] (size_t n) { return hand (n); }
void operator delete (void*) noexcept {}
void operator delete[] (void*) noexcept {}
void operator delete (void*, size_t) noexcept {}
void operator delete[] (void*, size_t) noexcept {}

int main()
{
    seed_.Init (true); // 480 MHz
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xc5acce55;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    FPU->FPDSCR |= FPU_FPDSCR_FZ_Msk; // sounds too quiet to hear cost nothing: in the sound, and here
    __set_FPSCR (__get_FPSCR() | FPU_FPDSCR_FZ_Msk);
    blockTicks = System::GetSysClkFreq() / (kRate / kBlock);

    for (int i = 0; i < runr::kColumns; ++i)
    {
        encoders[i].Init (wires[i].b, wires[i].a, wires[i].press);
        lamps[i].Init (lampPins[i], GPIO::Mode::OUTPUT);
    }
    for (int i = 0; i < 3; ++i) buttons[i].Init (buttonPins[i]);
    trigger.Init (seed::D26, GPIO::Mode::INPUT, GPIO::Pull::NOPULL);
    AdcChannelConfig pin;
    pin.InitMux (seed::A4, 8, seed::D18, seed::D17, seed::D20);
    seed_.adc.Init (&pin, 1);
    seed_.adc.Start();
    glass.begin();

    std::memset (store, 0, sizeof (store));
    std::memset (place, 0, sizeof (place));
    firmware = new (place) TheFirmware;
    kept.load();
    auto* recording = static_cast<float*> (hand (firmware->floatsNeeded (kRate) * sizeof (float)));
    firmware->begin (kRate, recording, System::GetTick() ^ (uint32_t) seed_.adc.GetMux (0, 1) << 16);

    float pots[runr::kColumns];
    for (int i = 0; i < runr::kColumns; ++i) firmware->pot (i, pots[i] = level (potAt[i]));

    seed_.SetAudioSampleRate (SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed_.SetAudioBlockSize (kBlock);
    seed_.StartAudio (sound);

    System::Delay (50);
    const bool showLoad = held[2];
    bool down[3] = { false, false, held[2] };
    runr::Knob knobs[runr::kColumns];
    uint32_t lastTick = 0, lastDraw = 0, lastLoad = 0, most = 0, recent = 0;
    int triggersSeen = triggers;

    while (true)
    {
        const uint32_t now = System::GetNow();
        if (now - lastTick < 10) continue;
        lastTick = now;
        const double ms = now;

        for (int i = 0; i < runr::kColumns; ++i)
        {
            const float v = level (potAt[i]);
            pots[i] += (v - pots[i]) * .3f;
            firmware->pot (i, pots[i] < .004f ? 0 : pots[i] > .996f ? 1 : pots[i]);
            knobs[i].perCount = stride (turnedAt[i]);
            knobs[i].count (turned[i].exchange (0));
            for (int n = presses[i].exchange (0); n > 0; --n) knobs[i].press();
            knobs[i].tick (*firmware, i, ms);
        }
        for (; triggersSeen != triggers; ++triggersSeen)
            firmware->trigger (ms);
        for (int i = 0; i < 3; ++i)
        {
            const bool is = held[i];
            if (is == down[i]) continue;
            down[i] = is;
            if (i == 0) firmware->record (is, ms);
            else if (i == 1) firmware->clear (is, ms);
            else firmware->setup (is, ms);
        }
        firmware->tick (ms);
        kept.look (now);
        const auto lights = firmware->lights();
        for (int i = 0; i < runr::kColumns; ++i) lamps[i].Write (lights.column[i]);

        if (now - lastDraw < 33) continue;
        lastDraw = now;
        const uint8_t* dots = firmware->draw (ms);
        if (showLoad)
        {
            if (now - lastLoad > 1000)
            {
                lastLoad = now;
                recent = worst.exchange (0);
                most = std::max (most, recent);
            }
            char t[24];
            std::snprintf (t, sizeof (t), "%d %d", (int) (100ull * recent / blockTicks), (int) (100ull * most / blockTicks));
            words.wipe();
            std::memcpy (words.dots, dots, sizeof (words.dots));
            words.box (76, 55, 52, 9, false);
            words.text (t, 78, 56);
            dots = words.dots;
        }
        glass.show (dots);
    }
}
