// The window: the panel as it was rendered, once, and over it only what moves. Each thing is drawn again when it changes, and at no other time.
#pragma once
#include "Cutlasses.h"
#include "Processor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1; } // anything, so it can say what is wrong with it
    void fileDragEnter (const juce::StringArray&, int, int) override { hover (true); }
    void fileDragExit (const juce::StringArray&) override { hover (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

    int paints = 0; // for the check
    void timerCallback() override;

private:
    enum Kind { nothing, knob, light, pot, record, clear, setup, jack };
    struct Control { Kind kind; int i; juce::Point<float> at; float size; int part, frame; };
    struct Part { juce::Image whole; int frames; juce::Image small[60]; }; // small: as it is shown
    struct Look final : public juce::LookAndFeel_V4
    {
        void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Typeface::Ptr face;
    };

    const Control* find (juce::Point<float>) const;
    int frameOf (const Control&) const;
    void prepare (float dots); // the pictures, at as many dots to a point as this display and window size need
    void words (juce::Graphics&) const;
    const juce::Image& picture (const Control&);
    void drawScreen (int which, int from, int to); // rows of dots
    void hover (bool);
    void choose();
    void putIn (const juce::File&);
    void askCutlasses();
    void offer (const std::vector<cutlasses::Version>&);
    void say (const juce::String&);
    juce::Rectangle<int> area (juce::Rectangle<float>) const; // in the window, of something on the panel
    juce::Font font (float size, float spacing = 0) const;

    static constexpr int width = 1176, height = 768;
    Processor& processor;
    Look look;
    juce::Image front, shownFront, halo;
    Part parts[6];
    std::vector<Control> controls;
    struct Glass { juce::Rectangle<float> box; juce::Image image; } glass[2];
    std::array<uint8_t, runr::kAcross * runr::kDown> dots {};
    float sharp = 0; // dots to a point in what prepare() made

    const Control* held = nullptr;
    juce::Point<float> last;
    double far = 0, pressedAt = 0, quietUntil[4] = {}, saidAt = 0;
    bool hovering = false, sounding = false;
    juce::String said, name;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ComboBox boxes[5]; // the four jacks, and the MIDI channel
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> links[5];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
