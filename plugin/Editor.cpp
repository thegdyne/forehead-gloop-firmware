#include "Editor.h"

using juce::Colour, juce::Point, juce::Rectangle;

namespace
{
const Rectangle<float> module { 24, 24, 454.5f, 720 };
constexpr float columns[] = { 13, 38, 63, 88 };
const Colour ink (0xfff2f2ee), soft (0xffd3e0f7), deep (0xff193869), lit (0xfff3e53a);

Point<float> at (float x, float y) { return { module.getX() + module.getWidth() * x / 100, module.getY() + module.getHeight() * y / 100 }; }
Rectangle<float> round (Point<float> c, float size) { return Rectangle<float> (size, size).withCentre (c); }
float part (float percent) { return module.getWidth() * percent / 100; }
juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }

void label (juce::Graphics& g, const juce::String& s, Point<float> c)
{
    g.setColour (ink);
    g.setFont (font (15));
    g.drawText (s, Rectangle<float> (130, 20).withCentre (c), juce::Justification::centred, false);
}
}

Editor::Editor (Processor& p) : AudioProcessorEditor (p), processor (p), face (p)
{
    addAndMakeVisible (face);
    face.setBounds (0, 0, width, height);
    setResizable (true, true);
    setResizeLimits (width / 2, height / 2, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / height);
    setSize (width, height);
    startTimerHz (30);
}

void Editor::resized() { face.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) width)); }

void Editor::timerCallback()
{
    bool changed = shown != processor.pictures;
    shown = processor.pictures;
    for (int i = 0; i < 4; ++i)
    {
        const float v = processor.volumes[i]->getValue();
        changed = changed || ! juce::exactlyEqual (v, shownVolumes[i]) || ! juce::exactlyEqual (processor.angles[i], shownAngles[i]);
        shownVolumes[i] = v;
        shownAngles[i] = processor.angles[i];
    }
    if (changed) face.repaint();
}

Editor::Face::Face (Processor& p) : processor (p)
{
    for (int i = 0; i < 5; ++i)
    {
        const juce::String id = i < 4 ? "jack" + juce::String (i + 1) : "channel";
        addAndMakeVisible (boxes[i]);
        boxes[i].addItemList (p.parameters.getParameter (id)->getAllValueStrings(), 1);
        boxes[i].setColour (juce::ComboBox::backgroundColourId, deep);
        boxes[i].setColour (juce::ComboBox::outlineColourId, Colour (0xff7f9cce));
        boxes[i].setTitle (i < 4 ? "Test signal for jack " + juce::String (i + 1) : "MIDI channel");
        links[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.parameters, id, boxes[i]);
    }
}

void Editor::Face::resized()
{
    for (int i = 0; i < 4; ++i) boxes[i].setBounds (512 + (i % 2) * 324, 440 + (i / 2) * 68, 316, 36);
    boxes[4].setBounds (836, 567, 316, 36);
}

Editor::Face::Hit Editor::Face::find (Point<float> p) const
{
    const auto near = [&] (float x, float y, float size) { return p.getDistanceFrom (at (x, y)) <= part (size) / 2 + 4; };
    for (int i = 0; i < 4; ++i)
    {
        if (near (columns[i], 48.5f, 15)) return { knob, i };
        if (near (columns[i], 65.2f, 19.5f)) return { pot, i };
    }
    if (near (25.5f, 76, 12.5f)) return { record, 0 };
    if (near (75.5f, 76, 12.5f)) return { clear, 0 };
    if (near (14, 23, 8)) return { setup, 0 };
    return {};
}

void Editor::Face::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (find (e.position).kind == nothing ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void Editor::Face::mouseDown (const juce::MouseEvent& e)
{
    held = find (e.position);
    last = e.position;
    far = 0;
    pressedAt = Processor::clock();
    switch (held.kind)
    {
        case knob: processor.with ([&] (auto& panel) { before = panel.copy (held.i); }); break;
        case pot: processor.volumes[held.i]->beginChangeGesture(); break;
        case record: processor.with ([] (auto& panel) { panel.record(); }); processor.log ("mouse: Record"); break;
        case clear: processor.with ([&] (auto& panel) { panel.clear (true, pressedAt); }); processor.log ("mouse: Clear down"); break;
        case setup: processor.with ([] (auto& panel) { panel.setup (Processor::clock()); }); processor.log ("mouse: small button"); break;
        case nothing: break;
    }
    repaint();
}

void Editor::Face::mouseDrag (const juce::MouseEvent& e)
{
    const double by = (double) (last.y - e.position.y) + (double) (e.position.x - last.x), now = Processor::clock();
    last = e.position;
    far += std::abs (by);
    if (juce::approximatelyEqual (by, 0.)) return;
    if (held.kind == knob && far > 4 && now > quietUntil[held.i])
    {
        processor.with ([&] (auto& panel) { panel.turn (held.i, by, now); });
        processor.angles[held.i] += by * 3;
    }
    else if (held.kind == pot)
    {
        auto* v = processor.volumes[held.i];
        const float was = v->getValue();
        float n = was + (float) by * .007f;
        if ((was - .5f) * (n - .5f) < 0) n = .5f; // stops at straight up
        v->setValueNotifyingHost (juce::jlimit (0.f, 1.f, n));
    }
}

void Editor::Face::mouseUp (const juce::MouseEvent&)
{
    const double now = Processor::clock();
    if (held.kind == knob && (far <= 4 || (far < 16 && now - pressedAt < 250)))
    {
        processor.with ([&] (auto& panel) {
            if (far > 4) panel.restore (held.i, before);
            panel.click (held.i, now);
        });
        quietUntil[held.i] = now + 250;
        processor.log ("mouse: click " + juce::String (held.i + 1));
    }
    else if (held.kind == knob) processor.log ("mouse: turned " + juce::String (held.i + 1));
    else if (held.kind == pot) processor.volumes[held.i]->endChangeGesture();
    else if (held.kind == clear) processor.with ([&] (auto& panel) { panel.clear (false, now); });
    held = {};
    repaint();
}

void Editor::Face::drawPanel (juce::Graphics& g) const
{
    g.setColour (deep);
    g.fillRoundedRectangle (module.translated (0, 8), 3);
    g.setColour (Colour (0xff101312));
    g.fillRoundedRectangle (module, 3);
    g.setColour (Colour (0xff234a8c));
    for (float x : { 9.f, 91.f })
        for (float y : { 2.6f, 97.6f }) g.fillRoundedRectangle (Rectangle<float> (part (6), 13).withCentre (at (x, y)), 6.5f);

    const auto button = [&] (float x, float y, float size, Colour c, Colour edge, bool on, Colour glow, bool down) {
        const auto r = round (at (x, y), part (size) * (down ? .9f : 1.f));
        if (on)
        {
            g.setColour (glow);
            g.fillEllipse (r.expanded (5));
        }
        g.setColour (edge);
        g.fillEllipse (r);
        g.setColour (c);
        g.fillEllipse (r.reduced (2));
    };
    const Colour white (0xfff4f4f1), rim (0xffb9bbb6);
    button (14, 23, 8, white, rim, processor.inSetup, lit, held.kind == setup);
    label (g, "Jacks, Outs, FX", at (14.5f, 27.8f));
    button (25.5f, 76, 12.5f, Colour (0xffe2311d), Colour (0xff8d1a0d), processor.recordLamp, Colour (0xfff6a79d), held.kind == record);
    label (g, "Record", at (25.5f, 81.8f));
    button (75.5f, 76, 12.5f, white, rim, false, white, held.kind == clear);
    label (g, "Clear (hold)", at (75.5f, 81.8f));

    for (int i = 0; i < 4; ++i)
    {
        label (g, "Head " + juce::String (i + 1), at (columns[i], 41.5f));
        {
            const auto c = at (columns[i], 48.5f);
            const float r = part (15) / 2;
            const juce::Graphics::ScopedSaveState keep (g);
            g.addTransform (juce::AffineTransform::rotation ((float) juce::degreesToRadians (std::fmod (processor.angles[i], 360.)), c.x, c.y));
            g.setColour (Colour (0xff77797a));
            g.fillEllipse (round (c, r * 2));
            g.setGradientFill (juce::ColourGradient (Colour (0xfff7f8f7), c.translated (0, -r), Colour (0xffa4a7a7), c.translated (r, 0), true));
            g.fillEllipse (round (c, r * 1.7f));
            for (int k = 0; k < 4; ++k)
            {
                juce::Path wedge;
                const float a = juce::MathConstants<float>::halfPi * (float) k;
                wedge.addPieSegment (round (c, r * 1.7f), a - .34f, a + .34f, 0);
                g.setColour (k % 2 ? Colour (0xffa4a7a7) : Colour (0xfff7f8f7));
                g.fillPath (wedge);
            }
        }
        {
            const auto r = round (at (columns[i], 57.6f), part (3.6f));
            if (processor.lamps[i])
            {
                g.setColour (lit.withAlpha (.33f));
                g.fillEllipse (r.expanded (4));
            }
            g.setColour (processor.lamps[i] ? lit : Colour (0xff4b4a1c));
            g.fillEllipse (r);
        }
        {
            const auto c = at (columns[i], 65.2f);
            const float size = part (19.5f) / 100, turn = juce::degreesToRadians (-135 + 270 * processor.volumes[i]->getValue());
            juce::Path petals;
            for (int k = 0; k < 72; ++k)
            {
                const float t = (float) k * juce::MathConstants<float>::pi / 36, q = (44 + 3 * std::cos (9 * t)) * size;
                const Point<float> p { c.x + q * std::cos (t + turn), c.y + q * std::sin (t + turn) };
                if (k) petals.lineTo (p); else petals.startNewSubPath (p);
            }
            petals.closeSubPath();
            g.setColour (Colour (0xfff1f1ee));
            g.fillPath (petals);
            g.setColour (Colour (0xff111111));
            const Point<float> way { std::sin (turn), -std::cos (turn) };
            g.drawLine ({ c + way * 6.f * size, c + way * 38.f * size }, 4.5f);
        }
        label (g, juce::String (i + 1), at (columns[i], 72.4f));
    }

    static const char* const names[] = { "In", "Rec", "1", "2", "3", "4", "A", "B" };
    for (int i = 0; i < 8; ++i)
    {
        const float x = 8 + (float) i * 12.1f;
        const auto r = round (at (x, 87), part (8));
        g.setColour (Colour (0xffa9a493));
        g.fillEllipse (r);
        const bool patched = i > 1 && i < 6 && processor.jacks[i - 2]->getValue() > 0;
        g.setColour (patched ? Colour (0xffffb700) : i == 0 || i > 5 ? Colour (0xff2b9be8) : juce::Colours::black);
        g.fillEllipse (r.reduced (6));
        label (g, names[i], at (x, 92.4f));
    }
}

void Editor::Face::paint (juce::Graphics& g)
{
    drawPanel (g);
    {
        juce::Image::BitmapData to (glass, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < forehead::Panel::H; ++y)
            for (int x = 0; x < forehead::Panel::W; ++x)
                to.setPixelColour (x, y, processor.screen[(size_t) (y * forehead::Panel::W + x)] ? Colour (0xffbfe6ff) : Colour (0xff05080c));
    }
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    const float w = part (39);
    const auto own = Rectangle<float> (w, w / 2).withCentre (at (50.5f, 21.3f));
    g.setColour (Colour (0xff3a3f44));
    g.fillRect (own.expanded (2));
    g.drawImage (glass, own);
    const Rectangle<float> big { 512, 36, 640, 320 };
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (big.expanded (12), 6);
    g.drawImage (glass, big);

    g.setColour (juce::Colours::white);
    g.setFont (font (19, true));
    g.drawText ("Test signals for the jacks", 500, 386, 652, 26, juce::Justification::left);
    g.drawText ("Playing it from a controller", 500, 572, 330, 26, juce::Justification::left);
    g.setColour (soft);
    g.setFont (font (16));
    for (int i = 0; i < 4; ++i) g.drawText ("Jack " + juce::String (i + 1), 512 + (i % 2) * 324, 416 + (i / 2) * 68, 200, 22, juce::Justification::left);
    g.setFont (font (17));
    static const char* const rows[][2] = { { "Silver knobs", "CC 21 to 24, relative. Pressing them: 111 to 114" }, { "White pots", "CC 51 to 54" },
                                           { "Record, and the Rec jack", "CC 81" }, { "Clear", "CC 82, held for a second" }, { "Jacks, Outs, FX", "CC 83" } };
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (juce::Colours::white);
        g.drawText (rows[i][0], 500, 610 + i * 27, 210, 24, juce::Justification::left);
        g.setColour (soft);
        g.drawText (rows[i][1], 716, 610 + i * 27, 440, 24, juce::Justification::left);
    }
}
