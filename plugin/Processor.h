// Runr as a plugin: sound in and out, MIDI, saving, the firmware that is in it, and the clock that the module's main loop would be.
#pragma once
#include "Signals.h"
#include "Unit.h"
#include <juce_audio_processors/juce_audio_processors.h>

// What a controller sends. Encoders send how far they moved: 1 to 63 is clockwise, 127 down to 65 is back. Buttons are over 63 while pressed.
namespace cc
{
constexpr int knob = 21, press = 111, pot = 51, record = 81, clear = 82, setup = 83; // the first four are 21 to 24, and so on
}

class Processor final : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Gloop Firmware RUNR"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3600; } // it may go on after the sound going in stops
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- for the window, on the message thread
    void tick (double ms); // everything the controls and the screen do. The timer calls it
    static double clock() { return juce::Time::getMillisecondCounterHiRes(); }
    template <typename Do> void with (Do&& f) // f (firmware), if there is one yet
    {
        const juce::ScopedLock hold (building);
        if (unit) f (*unit->firmware);
    }
    void log (const juce::String&); // only in a build for play tests
    juce::String drop (const juce::File&); // puts that firmware in, with nothing recorded. Says what went wrong, if it did
    void takeOut();                        // back to the one it came with
    juce::String firmwareName();
    bool hasSound() { const juce::ScopedLock hold (building); return unit != nullptr; } // it only runs when the DAW, or a sound card, asks for some
    bool isBuiltIn() { const juce::ScopedLock hold (building); return id.isEmpty(); }

    juce::AudioProcessorValueTreeState parameters;
    juce::RangedAudioParameter *pots[4] = {}, *jacks[4] = {};
    std::array<uint8_t, runr::kAcross * runr::kDown> screen {};
    runr::Lights lights;
    double angles[4] = {};
    juce::String trouble; // to show in the window

private:
    static constexpr int chunk = 512;

    void timerCallback() override { tick (clock()); }
    void obey (int number, int value, double ms);
    void fit (const Kind&, const juce::String& kept); // a new unit, in place of the one that is running

    juce::CriticalSection building;
    std::unique_ptr<Unit> unit;
    const Kind* kind;
    juce::String id, kept;          // which firmware, and its settings
    juce::String lostId, lostKept;  // a project's own, when its file isn't here: saved again as they were
    int unitRate = 0;
    float sent[4] = {};
    double lastPicture = -1e9, sampleRate = 48000;
    runr::Signals signals;
    std::atomic<float>*jackKinds[4] = {}, *channel = nullptr;
    float mono[chunk], outA[chunk], outB[chunk], jackValues[(chunk / runr::kJackEvery + 1) * 4];

    struct Message { uint8_t number, value; };
    juce::AbstractFifo incoming { 1024 };
    std::array<Message, 1024> messages {};

   #if RUNR_LOG
    std::unique_ptr<juce::FileLogger> logger;
    juce::String lastState;
   #endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
