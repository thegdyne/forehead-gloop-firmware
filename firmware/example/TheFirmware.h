// The smallest firmware there is: four tones, one for each column. Copy this folder to start your own.
// Encoder: turn for the note, press to go back to the first one. Pot: how loud. Jack: moves the note, a volt an octave.
// Record: starts and stops them all. Columns 1 and 3 come out of A, 2 and 4 out of B.
#pragma once
#include "../../runr/Screen.h"
#include <atomic>
#include <cstdio>

class TheFirmware final : public runr::Firmware
{
public:
    static constexpr const char* name = "FOUR TONES";

    size_t floatsNeeded (int) const override { return 0; } // nothing to record
    void begin (int newRate, float*, uint32_t) override { rate = (float) newRate; }

    void play (const float*, float* outA, float* outB, int n, const float* jacks) override
    {
        for (int i = 0; i < n; ++i)
        {
            float out[2] = {};
            for (int k = 0; k < runr::kColumns; ++k)
            {
                auto& t = tones[k];
                if (i % runr::kJackEvery == 0)
                {
                    const float volts = jacks ? jacks[i / runr::kJackEvery * runr::kColumns + k] * runr::kJackVolts : 0;
                    t.step = 110 * std::pow (2.f, (float) t.note.load() / 12 + volts) / rate;
                }
                t.phase += t.step;
                t.phase -= std::floor (t.phase);
                t.heard += ((on ? t.level.load() : 0) - t.heard) * .002f; // never at once, or it would click
                out[k % 2] += .3f * t.heard * std::sin (6.2831853f * t.phase);
            }
            outA[i] = out[0];
            outB[i] = out[1];
        }
    }

    void turn (int k, double by, double) override
    {
        auto& t = tones[k];
        t.turned += by / 6;
        const int steps = (int) t.turned;
        t.turned -= steps;
        t.note = std::clamp (t.note + steps, 0, 48);
    }
    void click (int k, double) override { tones[k].note = first[k]; }
    void pot (int k, float v) override { tones[k].level = v; }
    void record (bool down, double) override { if (down) on = ! on; }
    void clear (bool, double) override {}
    void setup (bool, double) override {}

    void tick (double) override {}
    const uint8_t* draw (double) override
    {
        screen.wipe();
        screen.text (on ? "FOUR TONES" : "STOPPED", 1, 0);
        screen.flip (0, 0, screen.W, 8);
        for (int k = 0; k < runr::kColumns; ++k)
        {
            char t[8];
            std::snprintf (t, sizeof (t), "%d", tones[k].note.load());
            screen.middle (t, k, 54);
            const float tall = 38 * tones[k].level;
            screen.box (k * 32 + 10, 50 - tall, 12, tall);
        }
        return screen.dots;
    }
    runr::Lights lights() const override
    {
        runr::Lights l;
        for (int k = 0; k < runr::kColumns; ++k) l.column[k] = on && tones[k].level > .01f;
        l.record = on;
        return l;
    }

private:
    static constexpr int first[] = { 0, 7, 12, 16 };
    struct Tone
    {
        std::atomic<int> note { 0 };      // set by the controls, read by the sound
        std::atomic<float> level { 0 };
        float phase = 0, step = 0, heard = 0;
        double turned = 0;
    };
    Tone tones[runr::kColumns] = { { { first[0] } }, { { first[1] } }, { { first[2] } }, { { first[3] } } };
    std::atomic<bool> on { true };
    float rate = 48000;
    runr::Screen screen;
};
