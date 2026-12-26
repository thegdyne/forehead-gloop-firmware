// The plugin's shell round the looper in core/: sound in and out, MIDI, saving, and the clock that the module's main loop would be.
#pragma once
#include "../core/Knob.h"
#include "Signals.h"
#include <juce_audio_processors/juce_audio_processors.h>

// What a controller sends. Knobs send how far they moved: 1 to 63 is clockwise, 127 down to 65 is back. Buttons are over 63 while pressed.
namespace cc
{
constexpr int knob = 21, press = 111, volume = 51, record = 81, clear = 82, setup = 83; // the first four are 21 to 24, and so on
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
    const juce::String getName() const override { return "ForeHead Gloop"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3600; } // it goes on after the sound going in stops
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
    template <typename Do> void with (Do&& f) // f (panel), if there is one yet
    {
        const juce::ScopedLock hold (building);
        if (unit) f (unit->panel);
    }
    void log (const juce::String&); // only in a build for play tests

    juce::AudioProcessorValueTreeState parameters;
    juce::RangedAudioParameter *volumes[4] = {}, *jacks[4] = {};
    std::array<uint8_t, forehead::Panel::W * forehead::Panel::H> screen {};
    int pictures = 0; // goes up when the screen changes
    double angles[4] = {};
    bool lamps[4] = {}, recordLamp = false, inSetup = false;

private:
    struct Unit
    {
        std::vector<float> memory;
        forehead::Effects effects;
        forehead::Looper looper;
        forehead::Panel panel { looper };
        forehead::Knob knobs[4];
        float sent[4];
    };
    static constexpr int seconds = 300, chunk = 512;

    void timerCallback() override { tick (clock()); }
    void obey (int number, int value, double ms);

    juce::CriticalSection building;
    std::unique_ptr<Unit> unit;
    int unitRate = 0;
    double lastPicture = -1e9, sampleRate = 48000;
    forehead::Panel::Settings settings;
    forehead::Signals signals;
    std::atomic<float>*jackKinds[4] = {}, *channel = nullptr;
    float mono[chunk], outA[chunk], outB[chunk], jackValues[(chunk / forehead::Looper::kEvery + 1) * 4];

    struct Message { uint8_t number, value; };
    juce::AbstractFifo incoming { 1024 };
    std::array<Message, 1024> messages {};

   #if FOREHEAD_LOG
    std::unique_ptr<juce::FileLogger> logger;
    juce::String lastState;
   #endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
