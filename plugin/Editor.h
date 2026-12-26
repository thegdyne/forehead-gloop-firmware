// The window: the module's panel, and its screen again, bigger.
#pragma once
#include "Processor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff234a8c)); }

private:
    struct Face final : public juce::Component // drawn at one size, and scaled to the window
    {
        explicit Face (Processor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;

        enum Kind { nothing, knob, pot, record, clear, setup };
        struct Hit { Kind kind = nothing; int i = 0; };
        Hit find (juce::Point<float>) const;
        void drawPanel (juce::Graphics&) const;

        Processor& processor;
        Hit held;
        juce::Point<float> last;
        double far = 0, pressedAt = 0, quietUntil[4] = {};
        forehead::Panel::Knobful before {};
        juce::Image glass { juce::Image::RGB, forehead::Panel::W, forehead::Panel::H, true };
        juce::ComboBox boxes[5]; // the four jacks, and the MIDI channel
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> links[5];
    };
    void timerCallback() override;

    static constexpr int width = 1176, height = 768;
    Processor& processor;
    Face face;
    int shown = -1;
    float shownVolumes[4] = {};
    double shownAngles[4] = {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
